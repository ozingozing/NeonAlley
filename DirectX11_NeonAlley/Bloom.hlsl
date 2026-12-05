struct VSOut
{
    float4 pos : SV_POSITION;
    float2 uv : TEXCOORD0;
};

cbuffer BrightPassBufferType : register(b0)
{
    float threshold;
    float3 padding;
}

Texture2D sceneTexture : register(t0);
SamplerState linearSampler : register(s0);

VSOut FullscreenVS(uint id : SV_VertexID)
{
    VSOut output;
    
    output.uv = float2((id << 1) & 2, id & 2);
    output.pos = float4(output.uv * float2(2.0, -2.0) + float2(-1.0, 1.0), 0.0, 1.0);
    
    return output;
}

float4 BrightPassPS(VSOut input) : SV_TARGET
{
    // 1. HDR 원본 읽기. 출력(400×300)의 한 픽셀 가운데는 원본(800×600) 2×2 픽셀이 만나는 꼭짓점이라
    //    linear 샘플러면 네 픽셀의 평균이 읽힌다 (줄이면서 동시에 평균)
    float3 color = sceneTexture.Sample(linearSampler, input.uv).rgb;

    // 2. 휘도: 사람 눈 기준 밝기를 숫자 하나로 (가중치와의 내적 = 곱해서 더하기)
    float lum = dot(color, float3(0.2126, 0.7152, 0.0722));

    // 3. 임계값을 "넘친 비율" (넘치지 않으면 0). 분모의 max는 검정(lum = 0)일 때 0으로 나누기 방지
    float contribution = max(lum - threshold, 0.0) / max(lum, 1e-4);
    
    // 4. 색 전체에 비율을 곱한다 → 색(R:G:B 비율)은 그대로, 밝기만 "넘친 만큼"으로
    return float4(color * contribution, 1.0);
}