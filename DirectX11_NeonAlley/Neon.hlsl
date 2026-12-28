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
    float2 tex : TEXCOORD0;
    float3 worldPos : TEXCOORD1;
};

cbuffer NeonBuffer : register(b1)
{
    float3 neonColor;
    float intensity;
};

cbuffer FogBufferType : register(b3)
{
    float3 cameraPos;
    float fogDensity;
    float3 fogColor;
    float fogPadding;
};

Texture2D maskTexture : register(t0);
SamplerState SampleType : register(s0);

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

    output.worldPos = mul(input.position, worldMatrix).xyz;
    
    output.tex = input.tex;
    
    return output;
}


////////////////////////////////////////////////////////////////////////////////
// 픽셀 셰이더 (Pixel Shader)
////////////////////////////////////////////////////////////////////////////////
float4 NeonPixelShader(PixelInputType input) : SV_TARGET
{
    // 픽셀마다 다른 값 → 텍스처에서 읽는다. 간판마다 여러 색이 있어서 rgb를 모두 쓴다
    // 간판 그림은 처음부터 선형 값으로 만들어서 pow 2.2 디코드는 하지 않는다
    float3 mask = maskTexture.Sample(SampleType, input.tex).rgb;
    
    float d = length(input.worldPos - cameraPos);
    // 반사 화면을 그릴 때(눈이 바닥 아래)는 물건 → 바닥 구간의 안개만. 나머지 구간은 바닥을 그릴 때 더해진다
    if (cameraPos.y < 0.0f)
        d *= saturate(input.worldPos.y / (input.worldPos.y - cameraPos.y)); // p / (p + h)
    float T = exp(-d * fogDensity);
    
    return float4(neonColor * intensity * mask * T, 1.0f);
}