// 안개 상자 (D-3c): 카메라 앞 공간을 160 × 88 × 64개의 상자로 나누고, 상자마다 네온 빛을 담는다
#define MAX_LIGHTS 32

static const float3 GRID = float3(160.0f, 88.0f, 64.0f); // 가로, 세로, 겹 (FroxelFogClass.h와 같은 수)

struct PointLight
{
    float3 position;
    float range;
    float3 color;
    float intensity;
    float3 halfExtent; // 중심에서 한쪽 끝까지의 벡터
    float padding;
};

cbuffer FroxelBuffer : register(b0) // CS b0. 16 × 5 = 80바이트
{
    float3 cameraPos; // 눈의 위치
    float tanHalfFov; // 맨 위 픽셀의 기울기 (0.414)

    float3 camRight; // 카메라의 오른쪽
    float aspect; // 화면 가로 / 세로 (1.78)

    float3 camUp; // 카메라의 위
    float maxDistance; // 가장 먼 겹까지의 거리 (40 m)

    float3 camForward; // 카메라의 앞
    float scatter; // 네온 빛을 얼마나 받을까

    float3 fogColor; // 네온 빛이 없는 곳의 안개 색
    float density; // 안개 짙기 σ (1 m당 잃는 비율)
};

// 공용 조명 (CS b2). TextureShaderClass::SetLights가 PS와 CS에 함께 꽂는다
cbuffer LightBufferType : register(b2)
{
    float3 ambientColor;
    int lightCount;
    PointLight pointLights[MAX_LIGHTS];
};

RWTexture3D<float4> result : register(u0); // 결과를 적을 상자들
Texture3D<float4> boxes : register(t0); // 상자마다 자기 것만 담은 표 (D-3d에서 읽는다)

// 이 자리의 공기에 닿는 네온 빛의 합 (VolumetricFog.hlsl과 같은 함수)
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

[numthreads(8, 8, 1)] // 한 조 = 가로 8명 × 세로 8명 × 1겹
void FroxelFogCS(uint3 id : SV_DispatchThreadID)
{
    // 1. 번호 → 0~1 (0.5를 더해 상자 한가운데)
    float3 ratio = (id + 0.5f) / GRID;

    // 2. 0~1 → 픽셀 위치 (가운데 0, 맨 위 1, 맨 오른쪽 1)
    float2 ndc = float2(ratio.x * 2.0f - 1.0f, 1.0f - ratio.y * 2.0f);

    // 3. 어느 방향을 보지? (VolumetricFog.hlsl과 같은 계산)
    float slopeX = ndc.x * tanHalfFov * aspect;
    float slopeY = ndc.y * tanHalfFov;
    float3 viewDir = camRight * slopeX + camUp * slopeY + camForward;

    // 4. 겹 번호 → 앞으로 몇 m (제곱: 가까운 겹은 얇게, 먼 겹은 두껍게)
    float z = ratio.z * ratio.z * maxDistance;

    // 5. 이 상자의 골목 속 자리
    float3 worldPos = cameraPos + viewDir * z;

    // 6. 이 상자의 두께: 뒷면까지의 거리 − 앞면까지의 거리
    float front = id.z / GRID.z;
    float back = (id.z + 1) / GRID.z;
    float stepLength = (back * back - front * front) * maxDistance * length(viewDir);

    // 7. 통과시키는 비율과 상자의 밝기 (VolumetricFog.hlsl의 for문과 같은 계산)
    float passRatio = exp(-density * stepLength);
    float3 light = fogColor + FogLight(worldPos) * scatter;

    // 자기 상자만 보고 구할 수 있는 두 가지를 적는다
    result[id] = float4(light * (1.0f - passRatio), passRatio);
}

// D-3d: 일꾼 한 명이 앞에서 뒤까지 한 줄(64겹)을 맡아, 여기까지의 합으로 바꿔 적는다
[numthreads(8, 8, 1)]
void FroxelAccumulateCS(uint3 id : SV_DispatchThreadID)
{
    float3 fogSum = float3(0.0f, 0.0f, 0.0f); // 지금까지 모은 안개 빛
    float remain = 1.0f; // 여기까지 오며 남은 비율

    for (int k = 0; k < (int) GRID.z; k++)
    {
        float4 box = boxes.Load(int4(id.xy, k, 0)); // rgb: 눈 쪽으로 튕기는 빛, a: 통과시키는 비율

        fogSum += box.rgb * remain; // 앞 상자들을 지나며 남은 만큼만 더한다
        remain *= box.a; // 다음 상자는 한 번 더 줄어든다

        result[uint3(id.xy, k)] = float4(fogSum, remain);
    }
}