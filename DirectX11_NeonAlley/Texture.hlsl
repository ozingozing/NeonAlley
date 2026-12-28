////////////////////////////////////////////////////////////////////////////////
// 설명: 텍스처 매핑을 지원하는 정점 및 픽셀 셰이더입니다.
////////////////////////////////////////////////////////////////////////////////

/////////////
// 전역 변수 //
/////////////
#define MAX_LIGHTS 32
#define MAX_SHADOWS 32 // TextureShaderClass.h와 같아야 한다
static const float SPEC_POWER = 64.0f; // 클수록 좁고 또렷하게 (젖음), 작을수록 넓고 흐릿하게 (마름)
static const float SPEC_STRENGTH = 3.0f; // 반짝임의 세기

// 행렬 버퍼: 월드, 뷰, 투영 행렬을 저장하여 정점의 위치를 변환하는 데 사용합니다.
cbuffer MatrixBuffer : register(b0)
{
    matrix worldMatrix;
    matrix viewMatrix;
    matrix projectionMatrix;
};

// 텍스처 리소스: 모델에 렌더링할 실제 이미지 데이터입니다.
Texture2D shaderTexture : register(t0);
Texture2D normalTexture : register(t1); // 노멀맵

// 샘플러 상태: 텍스처가 폴리곤 면에 그려질 때 픽셀을 어떻게 추출(샘플링)할지 결정합니다.
// 예를 들어 물체가 매우 멀리 있어 작게 보일 때 텍스처가 깨지지 않도록 픽셀을 조합하는 방식을 정의합니다.
SamplerState SampleType : register(s0);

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

// 정점 셰이더 입력 구조체
struct VertexInputType
{
    float4 position : POSITION;
    // 이전의 색상 대신 텍스처 좌표(UV)를 사용합니다. 
    // U, V 두 개의 부동 소수점을 가지므로 float2 타입을 사용하며 시맨틱은 TEXCOORD0입니다.
    float2 tex : TEXCOORD0;
    float3 normal : NORMAL;
    float3 tangent : TANGENT; // T: 벽을 따라 옆으로
    float3 binormal : BINORMAL; // B: 벽을 따라 위아래로
};

// 픽셀 셰이더 입력 구조체 (정점 셰이더 출력)
struct PixelInputType
{
    float4 position : SV_POSITION;
    float2 tex : TEXCOORD0;
    float3 worldPos : TEXCOORD1;
    float3 normal : NORMAL;
    float3 tangent : TANGENT; // T: 벽을 따라 옆으로
    float3 binormal : BINORMAL; // B: 벽을 따라 위아래로
};

// UV 버퍼: 오브젝트마다 텍스처를 몇 번 반복할지 (u 방향, v 방향)
cbuffer UvBuffer : register(b1)
{
    float2 uvTiling;
    float2 uvPadding; // 상수 버퍼는 16바이트 단위라서 채워 넣는 자리
};

struct PointLight
{
    float3 position; // 12 bytes
    float range; // 4 bytes  -> 합계 16 bytes (첫 번째 벡터 슬롯)
    float3 color; // 12 bytes
    float intensity; // 4 bytes  -> 합계 16 bytes (두 번째 벡터 슬롯)
    float3 halfExtent; // 중심에서 한쪽 끝까지의 벡터
    float padding; // 4 bytes  -> 합계 16 bytes (세 번째 벡터 슬롯)
};

cbuffer LightBufferType : register(b2)
{
    float3 ambientColor;
    int lightCount; // 4 bytes  -> 합계 16 bytes (정렬 완벽 일치)
    PointLight pointLights[MAX_LIGHTS];
};

cbuffer FogBufferType : register(b3)
{
    float3 cameraPos;
    float fogDensity;
    float3 fogColor;
    float emissive; // 스스로 내는 빛의 세기 (0이면 보통 표면)
};

cbuffer ShadowBufferType : register(b5)
{
    int shadowCount;
    float3 shadowPadding;
    ShadowBox shadows[MAX_SHADOWS];
};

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
    

    // 행렬 계산을 위해 위치 벡터의 w 성분을 1.0으로 설정합니다.
    input.position.w = 1.0f;

    // 정점 위치를 월드, 뷰, 투영 행렬과 곱하여 화면상의 좌표로 계산합니다.
    output.position = mul(input.position, worldMatrix);
    
    // 월드 좌표를 픽셀 셰이더로 전달합니다.
    output.worldPos = mul(input.position, worldMatrix).xyz;
    
    output.position = mul(output.position, viewMatrix);
    output.position = mul(output.position, projectionMatrix);

    // 입력받은 텍스처 좌표를 복사하여 픽셀 셰이더로 전달합니다.
    output.tex = input.tex * uvTiling;

    // 노멀은 "방향"이라 이동(4번째 줄)은 빼고 3x3(회전 + 크기)만 곱한다
    // 건물 scale이 (3, 6, 3)처럼 축마다 달라서 길이가 1이 아니게 되므로 다시 1로 맞춘다
    output.normal = normalize(mul(input.normal, (float3x3) worldMatrix));
    output.tangent = normalize(mul(input.tangent, (float3x3) worldMatrix));
    output.binormal = normalize(mul(input.binormal, (float3x3) worldMatrix));
    
    return output;
}


////////////////////////////////////////////////////////////////////////////////
// 픽셀 셰이더 (Pixel Shader)
////////////////////////////////////////////////////////////////////////////////
float4 TexturePixelShader(PixelInputType input) : SV_TARGET
{
    float4 textureColor;
    
    // HLSL의 Sample 함수를 사용하여 텍스처의 색상을 결정합니다.
    // 설정된 샘플러 상태(SampleType)와 정점 셰이더에서 넘어온 UV 좌표(input.tex)를 사용하여
    // 폴리곤 면의 해당 위치에 표시될 최종 픽셀 값을 추출합니다.
    textureColor = shaderTexture.Sample(SampleType, input.tex);

    // 선형 디코드
    textureColor.rgb = pow(textureColor.rgb, 2.2);
    
    // == 점광원 계산 ==
    // 보간되며 짧아졌을 수 있는 노멀을 다시 길이 1로 (빛과 상관없으니 반복문 밖에서 한 번만)
    // 1. 노멀맵 색(0~1)을 읽어서 방향(-1~1)으로 되돌린다
    float3 n = normalTexture.Sample(SampleType, input.tex).xyz * 2.0f - 1.0f;

    // 2. 벽에 붙은 화살표 세 개(T, B, N)로 진짜 방향을 만든다
    float3 N = normalize(n.x * input.tangent + n.y * input.binormal + n.z * input.normal);
    float3 lighting = ambientColor; // 주변광에서 시작해서 빛마다 더한다
    float3 specular = float3(0.0f, 0.0f, 0.0f); // 반짝임도 빛마다 더한다
    float3 V = normalize(cameraPos - input.worldPos); // 이 픽셀에서 내 눈으로 가는 방향
    
    for (int i = 0; i < min(lightCount, MAX_LIGHTS); i++)
    {
        // 막대(네온관)는 빛의 것: 빛 중심 ± 반쪽 길이
        float3 A = pointLights[i].position - pointLights[i].halfExtent; // 한쪽 끝
        float3 B = pointLights[i].position + pointLights[i].halfExtent; // 다른 끝
        float3 AB = B - A; // A → B 방향과 길이
        
        // P(이 픽셀)를 막대 위에 내린 위치: 0이면 A, 1이면 B
        float t = saturate(dot(input.worldPos - A, AB) / max(dot(AB, AB), 1e-4));
        float3 C = A + t * AB; // 막대 위에서 이 픽셀과 가장 가까운 점
        
        float3 L = C - input.worldPos; // 이 픽셀에서 빛까지 (방향 + 거리)
        float d = length(L); // 거리
        L = L / d; // 방향만 남김
    
        // Lambertian 반사 (확산광) 계산 정면이면 1, 비스듬하면 작게, 등지면 0
        float NdotL = max(dot(N, L), 0.0f);
 
        float x = d / pointLights[i].range; // 반경 대비 거리 (0 = 빛 위치, 1 = 반경 끝)
        float x2 = x * x;
        float x4 = x2 * x2; // pow(x, 4) 대신 곱셈 두 번
        float window = saturate(1.0f - x4);
        window = window * window; // 반경 끝에서 부드럽게 0으로
        float atten = window / (d * d + 1.0f); // +1: 빛 바로 옆이 무한대로 튀지 않게 (Karis 원래 식)
    
        lighting += pointLights[i].color * pointLights[i].intensity * NdotL * atten;
        
        // 젖은 반짝임
        float3 H = normalize(L + V); // 1. 빛 방향과 눈 방향의 한가운데
        float spec = pow(max(dot(N, H), 0.0f), SPEC_POWER); // 2. 얼마나 같은 방향인지, 여러 번 곱하기
        if (NdotL <= 0.0f)
            spec = 0.0f; // 빛을 등진 면은 반짝이지 않는다
        specular += pointLights[i].color * pointLights[i].intensity * spec * atten;
    }
    
    // 주변광과 점광원은 더해진다 (빛은 서로 더해짐). 표면 색에 곱한다
    textureColor.rgb *= lighting + emissive; // 받은 빛 + 스스로 내는 빛
    textureColor.rgb += specular * SPEC_STRENGTH; // 물에 튕긴 빛은 벽돌 색과 상관없이 그대로 더한다
    
    // 접촉 그림자: 위를 보는 면(인도, 도로의 선)에만. 벽과 차 옆면은 건너뛴다
    if (input.normal.y > 0.9f)
        textureColor.rgb *= 1.0f - ContactShadow(input.worldPos) * 0.95f;
    
    float d = length(input.worldPos - cameraPos);
    // 반사 화면을 그릴 때(눈이 바닥 아래)는 물건 → 바닥 구간의 안개만. 나머지 구간은 바닥을 그릴 때 더해진다
    if (cameraPos.y < 0.0f)
        d *= saturate(input.worldPos.y / (input.worldPos.y - cameraPos.y)); // p / (p + h)
    float f = exp(-d * fogDensity);
    textureColor.rgb = f * textureColor.rgb + (1 - f) * fogColor;
    
    return textureColor;
}