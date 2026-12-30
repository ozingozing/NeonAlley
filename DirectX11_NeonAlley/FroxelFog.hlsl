// 안개 상자 (D-3b): 카메라 앞 공간을 160 × 88 × 64개의 상자로 나누고, 상자마다 골목의 자리를 구한다
static const float3 GRID = float3(160.0f, 88.0f, 64.0f); // 가로, 세로, 겹 (FroxelFogClass.h와 같은 수)

cbuffer FroxelBuffer : register(b0) // CS b0. 16 × 4 = 64바이트
{
    float3 cameraPos; // 눈의 위치
    float tanHalfFov; // 맨 위 픽셀의 기울기 (0.414)

    float3 camRight; // 카메라의 오른쪽
    float aspect; // 화면 가로 / 세로 (1.78)

    float3 camUp; // 카메라의 위
    float maxDistance; // 가장 먼 겹까지의 거리 (40 m)

    float3 camForward; // 카메라의 앞
    float padding0;
};

RWTexture3D<float4> result : register(u0); // 결과를 적을 상자들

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

    // [임시] 자리가 맞는지 보려고 골목을 2 m 크기의 체크무늬로 칠한다
    int3 cell = int3(floor((worldPos + 0.5f) / 2.0f));
    bool odd = ((cell.x + cell.y + cell.z) & 1) != 0;
    result[id] = odd ? float4(1.0f, 0.4f, 0.1f, 1.0f) : float4(0.1f, 0.3f, 1.0f, 1.0f);
}