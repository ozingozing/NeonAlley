////////////////////////////////////////////////////////////////////////////////
// 설명: 텍스처 매핑, 선형 네온 광원(Tube Light), 평면 반사를 지원하는 정점/픽셀 셰이더
////////////////////////////////////////////////////////////////////////////////

/////////////
// 전역 변수 //
/////////////
#define MAX_LIGHTS 32
#define MAX_SHADOWS 32 // TextureShaderClass.h와 같아야 한다
static const float SPEC_POWER = 64.0f; // 클수록 좁고 또렷하게 (젖음), 작을수록 넓고 흐릿하게 (마름)
static const float SPEC_STRENGTH = 3.0f; // 반짝임의 세기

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
Texture2D normalTexture : register(t4); // 노멀맵

SamplerState ClampSampler : register(s1);

//////////////
// 타입 정의 //
//////////////

// 접촉 그림자 하나 (물건을 위에서 본 네모). C++ ShadowBox와 같은 모양, 32바이트
struct ShadowBox
{
    float3 position; // 물건이 바닥에 닿는 자리
    float fade; // 그림자가 사라지는 폭 (m)
    float2 halfSize; // 절반 크기 (옆, 앞뒤)
    float angleSin; // 물건 각도의 sin, cos (C++에서 미리 구한다)
    float angleCos;
};

struct VertexInputType
{
    float4 position : POSITION;
    float2 tex : TEXCOORD0;
    float3 normal : NORMAL;
    float3 tangent : TANGENT; // T: 벽을 따라 옆으로
    float3 binormal : BINORMAL; // B: 벽을 따라 위아래로
};

struct PixelInputType
{
    float4 position : SV_POSITION;
    float2 tex : TEXCOORD0;
    float3 worldPos : TEXCOORD1;
    float3 normal : NORMAL;
    float3 tangent : TANGENT; // T: 벽을 따라 옆으로
    float3 binormal : BINORMAL; // B: 벽을 따라 위아래로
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

cbuffer FogBufferType : register(b4)
{
    float3 cameraPos;
    float fogDensity;
    float3 fogColor;
    float fogPadding;
};

cbuffer ShadowBufferType : register(b5)
{
    int shadowCount;
    float3 shadowPadding;
    ShadowBox shadows[MAX_SHADOWS];
};

// 빗방울 고리 하나의 높이 (6주차)
// d = 고리 중심까지 거리(칸 단위, 칸 반폭 = 0.5), t = 고리 나이(1초 동안 0 → 1)
// 높이 1번 + 기울기 2번(d ± e), 같은 계산을 여러 번 써서 함수로 뺐다
float RainHeight(float d, float t)
{
    float r = t * 0.3f;     // 고리 반지름: 0 → 0.3칸 (0.7m 칸 21cm, 0.52m 칸 약 16cm). 중심 이동 0.15 + 반지름 0.3 + band 0.05 = 0.5 → 칸 경계에서 안 잘림
    float x = d - r;        // 이 점이 고리선에서 떨어진 거리 (+ 바깥, − 안쪽)
    
    // 고리 근처만 남기는 모자(삼각형): 고리선 위 1, ±0.05칸(0.7m 칸 3.5cm)에서 0 → 끝이 끊기지 않음
    float band = saturate(1 - abs(x) / 0.05f);
    // 물결 높이: sin 주기 2π/60 ≈ 0.105칸 (0.7m 칸 약 7.3cm)
    // (1 - t)로 퍼질수록 약해지고, t = 1에서 0이라 다음 고리로 넘어갈 때 끊기지 않음
    float h = sin(x * 60.0f) * band * (1 - t);
    
    return h;
}

// 해시: 칸 번호를 넣으면 항상 같은 0~1 값 (셰이더엔 난수 함수가 없음). 널리 쓰이는 한 줄 해시
float Hash21(float2 c)
{
    return frac(sin(dot(c, float2(12.9898f, 78.233f))) * 43758.5453f);
}

// 해시 두 개짜리: dot의 섞는 상수를 두 벌로 써서 서로 다른 0~1 값 두 개 (고리 중심 x, y용)
float2 Hash22(float2 c)
{
    float2 q = float2(dot(c, float2(127.1f, 311.7f)), dot(c, float2(269.5f, 183.3f)));
    return frac(sin(q) * 43758.5453f);
}

// 빗방울 한 층: 바닥 좌표(미터)를 cellSize 칸으로 나눠 기울기 화살표(rain)를 돌려준다
float2 RainLayer(float2 meters, float cellSize, float2 seed)
{
    float2 p = meters / cellSize;                // 미터 → 칸 번호 (이 층의 칸 크기)
    float2 cell = floor(p) + seed; // seed: 층마다 다른 해시 값을 쓰려고 칸 번호를 밀어 둠
    
    float phase = rippleTime + Hash21(cell);    // 칸마다 시작을 밀어 둔 시간
    float n = floor(phase);                     // 몇 번째 빗방울인지 (정수 부분)
    float t = frac(phase);                      // 그 빗방울의 나이 (소수 부분, 1초 동안 0 → 1)
    
    // 고리 중심: 빗방울(n)마다 칸 안의 새 자리, x·y 각각 −0.15 ~ +0.15칸 → 같은 자리 1초 반복이 사라짐
    // n에 정수가 아닌 작은 수를 곱해 섞음: 다른 칸 번호와 안 겹치고, sin 해시 입력도 작게 유지
    float2 center = (Hash22(cell + n * float2(0.73f, 0.41f)) - 0.5f) * 0.3f;
    float2 local = frac(p) - 0.5f - center; // 고리 중심 기준 좌표: frac로 0~1, −0.5로 칸 중심, −center로 고리 중심 = (0,0)
    float d = length(local); // 고리 중심까지 거리
    float2 dir = local / max(d, 0.0001f); // 고리 중심에서 바깥쪽 방향(길이 1). 정중앙에서 0으로 나누지 않게 max
    
    float h = RainHeight(d, t); // 높이 (지금은 안 씀. 6-1 디버그 출력용)
    
    // 기울기 = 아주 가까운 두 점(d ± e)의 높이 차 ÷ 거리 (e = 0.001칸, 1mm 미만)
    // 반사를 옮기는 건 높이가 아니라 기울기 (꼭대기·바닥은 0, 비탈에서 최대 약 ±60)
    float e = 0.001f;
    float slope = (RainHeight(d + e, t) - RainHeight(d - e, t)) / (2.0f * e);
    
    // 빗방울마다 30% 확률로 쉼: 해시가 0.3보다 작으면 0, 아니면 1
    float alive = step(0.3f, Hash21(cell + n * float2(0.29f, 0.87f)));
    return dir * (slope / 60.0f) * alive;
}

// 접촉 그림자: 바닥의 점이 물건에 가까울수록 1, 멀면 0. 여러 개가 겹치면 가장 진한 것을 쓴다
float ContactShadow(float3 worldPos)
{
    float darkest = 0.0f;
    for (int i = 0; i < min(shadowCount, MAX_SHADOWS); i++)
    {
        if (abs(worldPos.y - shadows[i].position.y) > 0.05f)
            continue; // 물건이 놓인 바닥과 높이가 다르면 (차도와 인도) 건너뛴다

        float2 d = worldPos.xz - shadows[i].position.xz; // 1. 물건 중심에서 점까지 (x, z)
        float s = shadows[i].angleSin;
        float c = shadows[i].angleCos;
        
        float2 local = float2(d.x * c - d.y * s, d.x * s + d.y * c); // 2. 물건이 볼 때 (옆, 앞뒤)
        float r = min(min(shadows[i].halfSize.x, shadows[i].halfSize.y), 0.3f); // 모서리를 둥글릴 반지름. 작은 물건은 원이 된다
        float2 over = max(abs(local) - (shadows[i].halfSize - r), 0.0f); // 3. r만큼 줄인 네모에서 벗어난 거리
        
        float dist = max(length(over) - r, 0.0f); // 4. 두 거리를 하나로 (피타고라스), 줄였던 r만큼 다시 빼기
        float shadow = 1.0f - saturate(dist / shadows[i].fade); // 5. 폭으로 나누고 뒤집기

        darkest = max(darkest, shadow * shadow); // 제곱: 끝을 부드럽게
    }
    return darkest;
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
    output.tangent = normalize(mul(input.tangent, (float3x3) worldMatrix));
    output.binormal = normalize(mul(input.binormal, (float3x3) worldMatrix));
    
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
    
    // 1. 노멀맵 색(0~1)을 읽어서 방향(-1~1)으로 되돌린다
    float3 n = normalTexture.Sample(SampleType, input.tex).xyz * 2.0f - 1.0f;
    // 2. 벽에 붙은 화살표 세 개(T, B, N)로 진짜 방향을 만든다
    float3 N = normalize(n.x * input.tangent + n.y * input.binormal + n.z * input.normal);
    float3 lighting = ambientColor;
    float3 specular = float3(0.0f, 0.0f, 0.0f); // 반짝임도 빛마다 더한다
    float3 V = normalize(cameraPos - input.worldPos); // 이 픽셀에서 내 눈으로 가는 방향
    
    // 선형 점광원(네온관) 누적 계산
    for (int i = 0; i < min(lightCount, MAX_LIGHTS); i++)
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
        
        // 젖은 반짝임
        float3 H = normalize(L + V); // 1. 빛 방향과 눈 방향의 한가운데
        float spec = pow(max(dot(N, H), 0.0f), SPEC_POWER); // 2. 얼마나 같은 방향인지, 여러 번 곱하기
        if (NdotL <= 0.0f)
            spec = 0.0f; // 빛을 등진 면은 반짝이지 않는다
        specular += pointLights[i].color * pointLights[i].intensity * spec * atten;
    }
    
    // 알베도 색상에 최종 조명 적용
    textureColor.rgb *= lighting;
    
    // 투영 반사 텍스처 UV 변환 (NDC [-1, 1] -> UV [0, 1], Y축 반전)
    float2 reflUV;
    reflUV.x = input.reflectionPosition.x / input.reflectionPosition.w * 0.5f + 0.5f;
    reflUV.y = -input.reflectionPosition.y / input.reflectionPosition.w * 0.5f + 0.5f;
    
    // ── 빗방울 물결 (6주차): 칸마다 조금씩 다른 자리·시각에 동심원. 칸 크기가 다른 2층(0.7m, 0.52m)을 더해 격자를 숨긴다. 빗방울마다 30%는 쉼 ──
    float2 m = input.maskUV * float2(60, 42);                 // 바닥 좌표(미터): 60m × 42m
    float2 rain = RainLayer(m, 0.7f, float2(0, 0))
            + RainLayer(m, 0.52f, float2(37.2f, 91.7f)); // 두 번째 층: 0.52m 칸(0.7과 나눠떨어지지 않게, 비율 약 0.74), 다른 해시. 더하기라 고리 하나의 세기는 그대로
    
    // 웅덩이 마스크: 흰색(1) = 웅덩이, 검정(0) = 마른 바닥. 타일링 전 UV 그대로. 아래 두 물결 모두 wet을 씀
    float wet = puddleMask.Sample(ClampSampler, input.maskUV).r;
    textureColor.rgb *= lerp(1.0f, 0.4f, wet); // 물이 고인 아스팔트는 색이 어두워진다 (마른 곳 1배, 웅덩이 0.4배)
    textureColor.rgb += specular * SPEC_STRENGTH * (1.0f - wet); // 물에 튕긴 빛은 벽돌 색과 상관없이 그대로 더한다
    // 접촉 그림자: 위를 보는 면(인도, 도로의 선)에만. 벽과 차 옆면은 건너뛴다
    if (input.normal.y > 0.9f)
        textureColor.rgb *= 1.0f - ContactShadow(input.worldPos) * 0.95f;
    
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
    //textureColor.rgb += reflection * reflWeight;
    
    float3 frontT = exp(-length(input.worldPos - cameraPos) * fogDensity);
    textureColor.rgb += reflection * reflWeight; // 바닥 색 + 비친 색
    textureColor.rgb = frontT * textureColor.rgb + (1 - frontT) * fogColor; // 둘 다 바닥 → 눈 안개를 지난다
    
    
    return textureColor;
}