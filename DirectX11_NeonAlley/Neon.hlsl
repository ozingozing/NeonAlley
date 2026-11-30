////////////////////////////////////////////////////////////////////////////////
// 설명: 텍스처 매핑을 지원하는 정점 및 픽셀 셰이더입니다.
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
struct VertexInputType
{
    float4 position : POSITION;
    // 이전의 색상 대신 텍스처 좌표(UV)를 사용합니다. 
    // U, V 두 개의 부동 소수점을 가지므로 float2 타입을 사용하며 시맨틱은 TEXCOORD0입니다.
    float2 tex : TEXCOORD0;
};

// 픽셀 셰이더 입력 구조체 (정점 셰이더 출력)
struct PixelInputType
{
    float4 position : SV_POSITION;
};

cbuffer NeonBuffer : register(b1)
{
    float3 neonColor;
    float intensity;
};

////////////////////////////////////////////////////////////////////////////////
// 정점 셰이더 (Vertex Shader)
////////////////////////////////////////////////////////////////////////////////
PixelInputType NeonVertexShader(VertexInputType input)
{
    PixelInputType output;
    

    // 행렬 계산을 위해 위치 벡터의 w 성분을 1.0으로 설정합니다.
    input.position.w = 1.0f;

    // 정점 위치를 월드, 뷰, 투영 행렬과 곱하여 화면상의 좌표로 계산합니다.
    output.position = mul(input.position, worldMatrix);
    output.position = mul(output.position, viewMatrix);
    output.position = mul(output.position, projectionMatrix);

    return output;
}


////////////////////////////////////////////////////////////////////////////////
// 픽셀 셰이더 (Pixel Shader)
////////////////////////////////////////////////////////////////////////////////
float4 NeonPixelShader(PixelInputType input) : SV_TARGET
{
    return float4(neonColor * intensity, 1.0f);
}