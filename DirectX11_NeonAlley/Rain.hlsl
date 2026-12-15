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
    float2 tex : TEXCOORD0;
};

cbuffer RainBuffer : register(b1)
{
    float3 rainColor;
    float intensity;
};

Texture2D maskTexture : register(t0);
SamplerState SampleType : register(s0);

////////////////////////////////////////////////////////////////////////////////
// 정점 셰이더 (Vertex Shader)
////////////////////////////////////////////////////////////////////////////////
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