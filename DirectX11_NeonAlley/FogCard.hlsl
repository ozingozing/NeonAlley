// 안개 카드 셰이더 (C-2): 카메라를 바라보는 반투명 사각형
cbuffer MatrixBuffer : register(b0)
{
    matrix worldMatrix;
    matrix viewMatrix;
    matrix projectionMatrix;
};

cbuffer FogCardBuffer : register(b1) // VS와 PS가 같이 읽는다. 16 × 4 = 64바이트
{
    float3 cameraPos;
    float opacity; // 카메라 위치, 가장 진한 곳의 불투명도
    
    float3 cardPos;
    float fadeDistance; // 뒤 물체까지 몇 m 남았을 때부터 흐려질지
    
    float3 cardColor;
    float padding1; // 카드 색
    
    float2 cardSize;
    float nearZ; // 카메라 near (0.3)
    float farZ; // 카메라 far (1000)
};

struct VertexInputType
{
    float4 position : POSITION;
    float2 tex : TEXCOORD0;
};

struct PixelInputType
{
    float4 position : SV_POSITION;
    float2 tex : TEXCOORD0;
    float viewZ : TEXCOORD1;
};

Texture2D<float> depthTexture : register(t0); // 장면 깊이 (C-1의 깊이 SRV)

PixelInputType FogCardVertexShader(VertexInputType input)
{
    PixelInputType output;

    // 카메라 쪽으로 돌려 세우기 (Rain.hlsl의 빌보드와 같은 계산)
    float3 d = cardPos - cameraPos;
    float3 right = normalize(float3(d.z, 0.0f, -d.x));
    float3 up = float3(0.0f, 1.0f, 0.0f);
    float3 worldPos = cardPos + right * (input.position.x * cardSize.x)
                              + up * (input.position.y * cardSize.y);

    output.position = mul(float4(worldPos, 1.0f), viewMatrix);
    output.position = mul(output.position, projectionMatrix);
    output.viewZ = output.position.w; // 투영 뒤 w = 카메라에서 잰 카드 z (m)
    output.tex = input.tex;
    return output;
}

float4 FogCardPixelShader(PixelInputType input) : SV_TARGET
{
    float r = length(input.tex * 2.0f - 1.0f); // 카드 중심 0, 변의 가운데 1
    float shape = saturate(1.0f - r); // 중심 1, 가장자리 0
    float a = opacity * shape * shape; // 이 픽셀의 불투명도

    // 소프트 파티클 (C-3): 뒤 물체에 가까울수록 투명하게
    float depth = depthTexture.Load(int3(input.position.xy, 0)); // 이 픽셀 뒤 물체의 깊이 값 (0~1)
    float sceneZ = nearZ * farZ / (farZ - depth * (farZ - nearZ)); // 깊이 값 → 미터
    float fade = saturate((sceneZ - input.viewZ) / fadeDistance); // 닿으면 0, fadeDistance 이상 떨어지면 1
    a *= fade;
    
    return float4(cardColor * a, a); // 색에도 a를 직접 곱한다 (프리멀티플라이드 알파)
}