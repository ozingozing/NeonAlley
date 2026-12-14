////////////////////////////////////////////////////////////////////////////////
// 설명: 텍스처 매핑, 선형 네온 광원(Tube Light), 평면 반사를 지원하는 정점/픽셀 셰이더
////////////////////////////////////////////////////////////////////////////////

/////////////
// 전역 변수 //
/////////////
#define MAX_LIGHTS 8

// 변환 행렬 버퍼
cbuffer MatrixBuffer : register(b0)
{
    matrix worldMatrix;
    matrix viewMatrix;
    matrix projectionMatrix;
};

// 기본 텍스처 및 샘플러
Texture2D shaderTexture : register(t0);
SamplerState SampleType : register(s0);

// 평면 반사 텍스처 및 샘플러 (경계면 왜곡 방지를 위해 Clamp 사용)
Texture2D reflectionTexture : register(t1);
Texture2D puddleMask : register(t2);
Texture2D rippleNormal : register(t3);

SamplerState ClampSampler : register(s1);

//////////////
// 타입 정의 //
//////////////

struct VertexInputType
{
    float4 position : POSITION;
    float2 tex : TEXCOORD0;
    float3 normal : NORMAL;
};

struct PixelInputType
{
    float4 position : SV_POSITION;
    float2 tex : TEXCOORD0;
    float3 worldPos : TEXCOORD1;
    float3 normal : NORMAL;
    float4 reflectionPosition : TEXCOORD2;
    float2 maskUV : TEXCOORD3;
};

// UV 타일링 버퍼 (16바이트 정렬 패딩 포함)
cbuffer UvBuffer : register(b1)
{
    float2 uvTiling;
    float2 uvPadding;
};

// 선형 점광원(네온관) 데이터 구조체 (16바이트 단위 3슬롯 정렬)
struct PointLight
{
    float3 position; // 광원 중심 좌표
    float range; // 최대 영향 반경
    float3 color; // 광원 색상
    float intensity; // 광원 세기
    float3 halfExtent; // 중심에서 광원 양 끝까지의 반길이 벡터
    float padding;
};

// 조명 버퍼
cbuffer LightBufferType : register(b2)
{
    float3 ambientColor;
    int lightCount;
    PointLight pointLights[MAX_LIGHTS];
};

// 반사 버퍼: 반사 뷰 행렬은 정점 셰이더가, 반사 세기는 픽셀 셰이더가 읽는다 (C++에서 VS b3, PS b3 둘 다에 꽂아야 함)
cbuffer ReflectionBufferType : register(b3)
{
    matrix reflectionViewMatrix;
    float reflectionStrength;
    float rippleTime; // 오프셋 68: 경과 시간(초)
    float rippleScale; // 오프셋 72: 반사 UV를 미는 세기
    float padding; // 오프셋 76
};

// 빗방울 고리 하나의 높이 (6주차)
// d = 칸 중심까지 거리(칸 단위, 0.5 = 칸 경계), t = 고리 나이(1초 동안 0 → 1)
// 높이 1번 + 기울기 2번(d ± e), 같은 계산을 여러 번 써서 함수로 뺐다
float RainHeight(float d, float t)
{
    float r = t * 0.4f;     // 고리 반지름: 0 → 0.4칸(20cm). 칸 경계(0.5)에 닿아 잘리기 전에 멈춤
    float x = d - r;        // 이 점이 고리선에서 떨어진 거리 (+ 바깥, − 안쪽)
    
    // 고리 근처만 남기는 모자(삼각형): 고리선 위 1, ±0.05칸(2.5cm)에서 0 → 끝이 끊기지 않음
    float band = saturate(1 - abs(x) / 0.05f);
    // 물결 높이: sin 주기 2π/60 ≈ 0.105칸(5.2cm)
    // (1 - t)로 퍼질수록 약해지고, t = 1에서 0이라 다음 고리로 넘어갈 때 끊기지 않음
    float h = sin(x * 60.0f) * band * (1 - t);
    
    return h;
}

////////////////////////////////////////////////////////////////////////////////
// 정점 셰이더 (Vertex Shader)
////////////////////////////////////////////////////////////////////////////////
PixelInputType TextureVertexShader(VertexInputType input)
{
    PixelInputType output;

    input.position.w = 1.0f;

    // 월드 좌표 계산 및 투영 공간 변환 (WVP)
    output.position = mul(input.position, worldMatrix);
    output.worldPos = mul(input.position, worldMatrix).xyz;
    output.position = mul(output.position, viewMatrix);
    output.position = mul(output.position, projectionMatrix);

    output.maskUV = input.tex;
    // UV 타일링 적용
    output.tex = input.tex * uvTiling;
    
    // 월드 공간 노멀 계산 (비균등 스케일 보정을 위해 정규화)
    output.normal = normalize(mul(input.normal, (float3x3) worldMatrix));
    
    // 반사 카메라 기준 클립 공간 좌표 계산
    output.reflectionPosition = mul(float4(output.worldPos, 1.0f), reflectionViewMatrix);
    output.reflectionPosition = mul(output.reflectionPosition, projectionMatrix);
    
    return output;
}

////////////////////////////////////////////////////////////////////////////////
// 픽셀 셰이더 (Pixel Shader)
////////////////////////////////////////////////////////////////////////////////
float4 TexturePixelShader(PixelInputType input) : SV_TARGET
{
    // 텍스처 샘플링 및 감마 -> 리니어 색공간 변환
    float4 textureColor = shaderTexture.Sample(SampleType, input.tex);
    textureColor.rgb = pow(textureColor.rgb, 2.2);
    
    // 보간된 노멀 재정규화 및 환경광 초기화
    float3 N = normalize(input.normal);
    float3 lighting = ambientColor;
    
    // 선형 점광원(네온관) 누적 계산
    for (int i = 0; i < lightCount; i++)
    {
        // 광원 선분의 양 끝점(A, B) 및 방향 벡터 계산
        float3 A = pointLights[i].position - pointLights[i].halfExtent;
        float3 B = pointLights[i].position + pointLights[i].halfExtent;
        float3 AB = B - A;
        
        // 현재 픽셀에서 광원 선분 위의 가장 가까운 지점(C) 투영
        float t = saturate(dot(input.worldPos - A, AB) / max(dot(AB, AB), 1e-4));
        float3 C = A + t * AB;
        
        // 픽셀에서 광원 최단점까지의 방향(L)과 거리(d)
        float3 L = C - input.worldPos;
        float d = length(L);
        L = L / d;
    
        // 확산광(Lambertian) 계수
        float NdotL = max(dot(N, L), 0.0f);
 
        // 거리 감쇠 (Karis 감쇠 모델 + 반경 윈도우 함수)
        float x = d / pointLights[i].range;
        float x2 = x * x;
        float x4 = x2 * x2;
        float window = saturate(1.0f - x4);
        window = window * window;
        float atten = window / (d * d + 1.0f);
    
        lighting += pointLights[i].color * pointLights[i].intensity * NdotL * atten;
    }
    
    // 알베도 색상에 최종 조명 적용
    textureColor.rgb *= lighting;
    
    // 투영 반사 텍스처 UV 변환 (NDC [-1, 1] -> UV [0, 1], Y축 반전)
    float2 reflUV;
    reflUV.x = input.reflectionPosition.x / input.reflectionPosition.w * 0.5f + 0.5f;
    reflUV.y = -input.reflectionPosition.y / input.reflectionPosition.w * 0.5f + 0.5f;
    
    // ── 빗방울 물결 (6주차): 바닥을 0.5m 칸으로 나눠, 칸마다 가운데서 동심원이 퍼진다 ──
    float2 p = input.maskUV * float2(60, 42) / 0.5f;    // 바닥 60m × 42m(maskUV 0~1) → 0.5m 칸 번호
    float2 local = frac(p) - 0.5f;                      // 칸 안 좌표: frac로 0~1, −0.5로 칸 중심 = (0,0)
    float d = length(local);                            // 칸 중심까지 거리
    float2 dir = local / max(d, 0.0001f);               // 칸 중심에서 바깥쪽 방향(길이 1). 정중앙에서 0으로 나누지 않게 max
    
    float t = frac(rippleTime);                         // 고리 나이: 1초마다 0 → 1 반복
    float h = RainHeight(d, t);                         // 높이 (지금은 안 씀. 6-1 디버그 출력용)
    
    // 기울기 = 아주 가까운 두 점(d ± e)의 높이 차 ÷ 거리 (e = 0.001칸 = 0.5mm)
    // 반사를 옮기는 건 높이가 아니라 기울기 (꼭대기·바닥은 0, 비탈에서 최대 약 ±60)
    float e = 0.001f;
    float slope = (RainHeight(d + e, t) - RainHeight(d - e, t)) / (2.0f * e);
    
    // 이 점이 어느 쪽으로 얼마나 기울었나 = 바깥쪽 방향 × 기울기. ÷60으로 가장 가파른 곳(고리선 위)이 1
    float2 rain = dir * (slope / 60.0f);
    
    // 웅덩이 마스크: 흰색(1) = 웅덩이, 검정(0) = 마른 바닥. 타일링 전 UV 그대로. 아래 두 물결 모두 wet을 씀
    float wet = puddleMask.Sample(ClampSampler, input.maskUV).r;
    
    // 바람 물결 (5주차): 같은 노멀맵을 크기·방향이 다른 두 장으로 읽어 평균 → 한쪽으로 흐르지 않고 제자리에서 일렁임
    // 반복돼야 하므로 Wrap 샘플러(SampleType, s0)
    float3 rippleA = rippleNormal.Sample(SampleType, input.maskUV * 20.0f + rippleTime * float2(0.03f, 0.02f)).xyz * 2.0f - 1.0f;
    float3 rippleB = rippleNormal.Sample(SampleType, input.maskUV * 33.0f + rippleTime * float2(-0.02f, 0.035f)).xyz * 2.0f - 1.0f;
    float3 ripple = (rippleA + rippleB) * 0.5f;
    
    // 반사 UV를 물결 기울기만큼 민다. 웅덩이에서만(wet). 바람 물결 세기 = rippleScale(0.03)
    reflUV += ripple.xy * rippleScale * wet;
    // 빗방울 물결: 기울기 방향으로 민다. 세기 0.03 (실험: 0.015는 거의 안 보이고 0.05는 격자가 눈에 띔 → 중간값으로 결정)
    // ⚠ dir은 바닥 기준 방향, reflUV는 화면 기준이라 원근 때문에 방향이 정확히 같지는 않음 (5주차 노멀맵 물결과 같은 근사)
    reflUV += rain * 0.03f * wet;
    // 두 물결만큼 민 UV로 반사 읽기 (반드시 UV를 민 다음에 읽어야 물결이 반영됨)
    float3 reflection = reflectionTexture.Sample(ClampSampler, reflUV).rgb;
    
    // 마른 곳은 반사 없음(0), 웅덩이는 reflectionStrength(0.7, ApplicationClass.h)
    float reflWeight = lerp(0.0f, reflectionStrength, wet);
    textureColor.rgb += reflection * reflWeight;
    
    return textureColor;
}