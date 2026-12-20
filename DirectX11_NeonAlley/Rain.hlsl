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
    float fade : TEXCOORD1;
};

cbuffer RainBuffer : register(b1)
{
    float3 rainColor;
    float intensity;
};

cbuffer RainVSBuffer : register(b2)
{
    float3 cameraPos; float fallOffset; // 16: 카메라 위치(빌보드 방향, 비 상자 중심), 지금까지 떨어진 거리(m, RainClass::Frame이 0~상자 높이로 되돌림)
    float3 boxSize; float fogDensity; // 16: 카메라 중심 비 상자 크기 (x, y, z) m
    float2 rainSize; float2 padding1; // 16: 사각형 반폭, 반높이 = (0.02, 0.3)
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
    float3 p = input.instancePos;
    p.y -= fallOffset; // 떨어지기
    float3 pos = cameraPos + (frac((p - cameraPos) / boxSize + 0.5f) - 0.5f) * boxSize; // x, y, z 한 번에
    
    float3 toCam = pos - cameraPos;
    float fadeNear = saturate((length(toCam) - 0.5f) / 1.5f);
    float3 l = toCam / boxSize; // 상자 안 위치 (−0.5 ~ 0.5)
    float edge = max(abs(l.x), max(abs(l.y), abs(l.z)));
    float fadeEdge = saturate((0.5f - edge) / 0.1f);
    
    // 안개 투과율 (가산이라 색 × T만)
    float T = exp(-length(toCam) * fogDensity);
    output.fade = fadeNear * fadeEdge * T;
    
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
    output.fade = 1.0f;
    
    return output;
}


////////////////////////////////////////////////////////////////////////////////
// 픽셀 셰이더 (Pixel Shader)
////////////////////////////////////////////////////////////////////////////////
float4 RainPixelShader(PixelInputType input) : SV_TARGET
{
    float across = 1.0f - abs(input.tex.x * 2.0f - 1.0f); // 폭: 가장자리 0, 가운데 1
    float along = 1.0f - abs(input.tex.y * 2.0f - 1.0f); // 길이: 양 끝 0, 가운데 1
    
    return float4(rainColor * intensity * input.fade * across * along, 1.0f);
}