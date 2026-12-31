// 볼류메트릭 안개 (D-2): 픽셀마다 시선을 따라 걸으며 네온 빛을 줍는다 (레이 마칭)
#define MAX_LIGHTS 32

static const int STEP_COUNT = 32; // 시선 하나를 몇 상자로 나눌까

struct PointLight
{
    float3 position;
    float range;
    float3 color;
    float intensity;
    float3 halfExtent; // 중심에서 한쪽 끝까지의 벡터
    float padding;
};

cbuffer VolumetricFogBuffer : register(b1) // 16 × 6 = 96바이트
{
    float3 cameraPos; // 눈의 위치
    float density; // 안개 짙기 σ (1 m당 잃는 비율)

    float3 fogColor; // 네온 빛이 없는 곳의 안개 색
    float scatter; // 네온 빛을 얼마나 받을까

    float3 camRight; // 카메라의 오른쪽
    float tanHalfFov; // 맨 위 픽셀의 기울기 (0.414)

    float3 camUp; // 카메라의 위
    float aspect; // 화면 가로 / 세로 (1.78)

    float3 camForward; // 카메라의 앞
    float maxDistance; // 앞으로 최대 몇 m까지 걸을까

    float nearZ; // 카메라 near (0.3)
    float farZ; // 카메라 far (1000)
    float2 padding0;
};

// 공용 조명 (PS b2). TextureShaderClass::SetLights가 프레임마다 한 번 꽂는다. 여기서는 읽기만 한다
cbuffer LightBufferType : register(b2)
{
    float3 ambientColor;
    int lightCount;
    PointLight pointLights[MAX_LIGHTS];
};

Texture2D<float> depthTexture : register(t0); // 장면 깊이
Texture3D froxelTexture : register(t1); // 컴퓨트 셰이더가 채운 상자들

SamplerState linearSampler : register(s0); // 이웃한 상자 사이를 이어서 읽는다

struct VSOut
{
    float4 pos : SV_POSITION;
    float2 uv : TEXCOORD0;
};

// 화면을 덮는 큰 삼각형 하나 (ToneMap.hlsl과 같은 함수)
VSOut FullscreenVS(uint id : SV_VertexID)
{
    VSOut output;

    output.uv = float2((id << 1) & 2, id & 2);
    output.pos = float4(output.uv * float2(2.0f, -2.0f) + float2(-1.0f, 1.0f), 0.0f, 1.0f);

    return output;
}

// 이 자리의 공기에 닿는 네온 빛의 합 (FogCard.hlsl과 같은 함수)
float3 FogLight(float3 worldPos)
{
    float3 light = float3(0.0f, 0.0f, 0.0f);

    for (int i = 0; i < min(lightCount, MAX_LIGHTS); i++)
    {
        // 네온관(막대) 위에서 가장 가까운 점까지의 거리 d
        float3 A = pointLights[i].position - pointLights[i].halfExtent;
        float3 B = pointLights[i].position + pointLights[i].halfExtent;
        float3 AB = B - A;
        float t = saturate(dot(worldPos - A, AB) / max(dot(AB, AB), 1e-4f));
        float d = length(A + t * AB - worldPos);

        // 거리 감쇠: 퍼지는 빛 1 / (d² + 1), 반경 끝에서 window로 0
        float x = d / pointLights[i].range;
        float x2 = x * x;
        float window = saturate(1.0f - x2 * x2);
        window = window * window;
        float atten = window / (d * d + 1.0f);

        light += pointLights[i].color * pointLights[i].intensity * atten;
    }
    return light;
}

float4 VolumetricFogPS(VSOut input) : SV_TARGET
{
    // 1. 나는 어느 픽셀이지? (가운데 0, 맨 위 1, 맨 오른쪽 1)
    float2 ndc = float2(input.uv.x * 2.0f - 1.0f, 1.0f - input.uv.y * 2.0f);

    // 2. 어느 방향을 보지? (앞으로 1 m 갈 때 오른쪽, 위로 가는 양)
    float slopeX = ndc.x * tanHalfFov * aspect;
    float slopeY = ndc.y * tanHalfFov;
    float3 viewDir = camRight * slopeX + camUp * slopeY + camForward;

    // 3. 벽까지 앞으로 몇 m지? 그만큼만 걷는다
    float depth = depthTexture.Load(int3(input.pos.xy, 0)); // 깊이 값 (0~1)
    float sceneZ = nearZ * farZ / (farZ - depth * (farZ - nearZ)); // 깊이 값 → 미터
    float stepZ = min(sceneZ, maxDistance) / STEP_COUNT; // 상자 하나에 앞으로 가는 거리

    // $T = e^{-\sigma d}$를 그대로 옮긴 거야.
    //density: 안개 짙기 $\sigma$ (0.075)
    //stepLength: 상자의 길이 $d$
    //passRatio : 통과하는비율 $T$
    // 4. 상자 하나가 통과시키는 비율 e^(−σd). 비스듬한 시선은 상자를 더 길게 지난다
    float stepLength = stepZ * length(viewDir);
    float passRatio = exp(-density * stepLength);

    // 5. 걸어가며 빛을 줍는다
    float3 fogSum = float3(0.0f, 0.0f, 0.0f); // 지금까지 모은 안개 빛
    float remain = 1.0f; // 여기까지 오며 남은 비율

    for (int i = 0; i < STEP_COUNT; i++)
    {
        float3 pos = cameraPos + viewDir * ((i + 0.5f) * stepZ); // 상자 한가운데
        float3 light = fogColor + FogLight(pos) * scatter; // 상자의 밝기

        fogSum += light * (1.0f - passRatio) * remain; // 밝기 × 튕기는 비율 × 남은 비율
        remain *= passRatio; // 다음 상자는 한 번 더 줄어든다
    }

    // 블렌딩이 "fogSum + 뒤 색 × remain"을 해 준다 (1 − a = remain)
    return float4(fogSum, 1.0f - remain);
}

// D-3e: 걷지 않고, 다 더해 둔 상자를 한 번 읽는다
float4 FroxelFogPS(VSOut input) : SV_TARGET
{
    // 1. 벽까지 앞으로 몇 m지?
    float depth = depthTexture.Load(int3(input.pos.xy, 0)); // 깊이 값 (0~1)
    float sceneZ = nearZ * farZ / (farZ - depth * (farZ - nearZ)); // 깊이 값 → 미터

    // 2. 몇 m 앞 → 상자 묶음의 어디쯤 (0~1). 상자에는 뒷면까지의 합이 들어 있어서 반 칸 당긴다
    float w = sqrt(saturate(sceneZ / maxDistance)) - 0.5f / 64.0f;

    // 3. 가로, 세로, 깊이로 이웃한 상자 사이를 이어서 읽는다
    float4 fog = froxelTexture.SampleLevel(linearSampler, float3(input.uv, w), 0);

    return float4(fog.rgb, 1.0f - fog.a); // 화면 = 모은 안개 빛 + 뒤 색 × 남은 비율
}