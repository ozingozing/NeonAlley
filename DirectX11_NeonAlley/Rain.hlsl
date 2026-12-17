////////////////////////////////////////////////////////////////////////////////
// 설명: 빗줄기 셰이더 (7주차). Neon.hlsl을 본떠 만듦: 스스로 빛나는 사각형을 색 × 세기로 그린다
////////////////////////////////////////////////////////////////////////////////

/////////////
// 전역 변수 //
/////////////

// 행렬 버퍼: 월드, 뷰, 투영 행렬을 저장하여 정점의 위치를 변환하는 데 사용합니다.
cbuffer MatrixBuffer : register(b0)
{
    matrix worldMatrix;
    matrix viewMatrix;
    matrix projectionMatrix;
};

//////////////
// 타입 정의 //
//////////////
 
// 정점 셰이더 입력 구조체
struct VertexInputType            // 7-2용: 정점 데이터만 (위치는 월드 행렬로)
{
    float4 position : POSITION;
    float2 tex : TEXCOORD0;
};

struct InstancedVertexInputType   // 7-3용
{
    float4 position : POSITION;
    float2 tex : TEXCOORD0;
    float3 instancePos : TEXCOORD1;
};

// 픽셀 셰이더 입력 구조체 (정점 셰이더 출력)
struct PixelInputType
{
    float4 position : SV_POSITION;
    float2 tex : TEXCOORD0;
};

cbuffer RainBuffer : register(b1)
{
    float3 rainColor;
    float intensity;
};

cbuffer RainVSBuffer : register(b2)
{
    float3 cameraPos; // 빌보드 방향 계산용
    float fallOffset;     // 지금까지 떨어진 거리(m), RainClass::Frame이 0~높이로 되돌려서 보냄
    float2 rainSize; // 사각형 반폭, 반높이 = (0.02, 0.3), 지금 Scaling과 같음
    float2 rainYRange;    // 빗줄기 높이 범위 (바닥, 높이) = (0, 6)
};

Texture2D maskTexture : register(t0);
SamplerState SampleType : register(s0);

////////////////////////////////////////////////////////////////////////////////
// 정점 셰이더 (Vertex Shader)
////////////////////////////////////////////////////////////////////////////////
PixelInputType RainInstancedVertexShader(InstancedVertexInputType input)
{
    PixelInputType output;
    
    // 떨어지기: 떨어진 만큼 내리고, 바닥 밑으로 가면 맨 위로 되돌린다 (에스컬레이터)
    float y = input.instancePos.y - fallOffset;
    y = rainYRange.x + frac((y - rainYRange.x) / rainYRange.y) * rainYRange.y;
    float3 pos = float3(input.instancePos.x, y, input.instancePos.z);
    
    // 빌보드: 카메라→빗줄기 수평 방향 d에 수직인 방향이 사각형의 "오른쪽"
    float3 d = pos - cameraPos; // (dx, dy, dz), dy는 안 씀
    float3 right = normalize(float3(d.z, 0.0f, -d.x)); // (dz, 0, -dx), 지금 RotationY와 같은 방향
    

    float3 worldPos = pos
                + right * (input.position.x * rainSize.x)
                + float3(0.0f, 1.0f, 0.0f) * (input.position.y * rainSize.y);

    output.position = mul(float4(worldPos, 1.0f), viewMatrix);
    output.position = mul(output.position, projectionMatrix);
    output.tex = input.tex;
    
    return output;
}

PixelInputType RainVertexShader(VertexInputType input)
{
    PixelInputType output;
    

    // 행렬 계산을 위해 위치 벡터의 w 성분을 1.0으로 설정합니다.
    input.position.w = 1.0f;

    // 정점 위치를 월드, 뷰, 투영 행렬과 곱하여 화면상의 좌표로 계산합니다.
    output.position = mul(input.position, worldMatrix);
    output.position = mul(output.position, viewMatrix);
    output.position = mul(output.position, projectionMatrix);

    output.tex = input.tex;
    
    return output;
}


////////////////////////////////////////////////////////////////////////////////
// 픽셀 셰이더 (Pixel Shader)
////////////////////////////////////////////////////////////////////////////////
float4 RainPixelShader(PixelInputType input) : SV_TARGET
{
    return float4(rainColor * intensity, 1.0f);
}