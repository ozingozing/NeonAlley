Texture2D sceneTexture : register(t0);
SamplerState pointSampler : register(s0);

struct VSOut
{
    float4 pos : SV_POSITION;
    float2 uv : TEXCOORD0;
};

cbuffer ToneMapBufferType : register(b0)
{
    float exposure;
    float toneMapEnabled;
    float gammaEnabled; // 새로 추가 (padding 한 칸을 씀)
    float padding; // 남은 한 칸
};

VSOut FullscreenVS(uint id : SV_VertexID)
{
    VSOut output;
    
    output.uv = float2((id << 1) & 2, id & 2);
    output.pos = float4(output.uv * float2(2.0, -2.0) + float2(-1.0, 1.0), 0.0, 1.0);
    
    return output;
}

float4 ToneMapPS(VSOut input) : SV_TARGET
{
    float3 hdr = sceneTexture.Sample(pointSampler, input.uv).rgb * exposure;
    
    float3 mapped = (toneMapEnabled > 0.5) ? hdr / (1.0 + hdr) // 톤매핑
                                           : saturate(hdr); // 그냥 자르기
    
    // 선형(Linear) -> sRGB 감마 인코딩 (지수로 1.0 / 2.2 제곱)
    mapped = gammaEnabled > 0.5 ? pow(max(mapped, 0.0), 1.0 / 2.2) : mapped;
    
    return float4(mapped, 1.0);
}