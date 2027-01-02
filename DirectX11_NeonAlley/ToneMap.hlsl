struct VSOut
{
    float4 pos : SV_POSITION;
    float2 uv : TEXCOORD0;
};

cbuffer ToneMapBufferType : register(b0)
{
    float exposure;
    float toneMapEnabled;
    float gammaEnabled;     // 새로 추가 (padding 한 칸을 씀)
    float bloomStrength;    // bloom강도
    float blackPoint;       // 여기부터는 검정으로 본다 (0이면 그대로)
    float contrast;         // 대비 배수 (1이면 그대로)
    float saturation;       // 채도 배수 (1이면 그대로, 0이면 흑백)
    float gradePadding;
};

Texture2D sceneTexture : register(t0);
Texture2D bloomTexture : register(t1);

SamplerState pointSampler : register(s0);
SamplerState linearSampler : register(s1);

VSOut FullscreenVS(uint id : SV_VertexID)
{
    VSOut output;
    
    output.uv = float2((id << 1) & 2, id & 2);
    output.pos = float4(output.uv * float2(2.0, -2.0) + float2(-1.0, 1.0), 0.0, 1.0);
    
    return output;
}

float4 ToneMapPS(VSOut input) : SV_TARGET
{
    // 장면 (1600×900 그대로)
    float3 scene = sceneTexture.Sample(pointSampler, input.uv).rgb;
     // 블러 결과 (800×450을 linear로 늘려서)
    float3 bloom = bloomTexture.Sample(linearSampler, input.uv).rgb;
    // 톤맵 "전에" HDR끼리 더한다 → 톤맵 곡선이 장면과 블룸을 함께 부드럽게 누른다
    float3 hdr = (scene + bloom * bloomStrength) * exposure;
    
    float3 mapped = (toneMapEnabled > 0.5) ? hdr / (1.0 + hdr) // 톤매핑
                                           : saturate(hdr); // 그냥 자르기
    
    // 선형(Linear) -> sRGB 감마 인코딩 (지수로 1.0 / 2.2 제곱)
    mapped = gammaEnabled > 0.5 ? pow(max(mapped, 0.0), 1.0 / 2.2) : mapped;
    
    // 색감 조정 1: 검은 점 이하를 0으로 내리고, 흰색(1)은 그대로 1이 되게 늘린다
    mapped = max(mapped - blackPoint, 0.0) / (1.0 - blackPoint);
    
    // 색감 조정 2: 기준 밝기에서 떨어진 거리를 contrast배로 늘린다 (1이면 그대로)
    const float contrastPivot = 0.3; // 밤 장면이라 화면 대부분이 0.5보다 어두워서 기준을 낮췄다
    mapped = saturate(contrastPivot + (mapped - contrastPivot) * contrast);
    
    // 색감 조정 3: 그 색의 회색에서 떨어진 거리를 saturation배로 늘린다 (1이면 그대로, 0이면 흑백)
    float gray = dot(mapped, float3(0.2126, 0.7152, 0.0722));
    mapped = saturate(gray + (mapped - gray) * saturation);
    
    return float4(mapped, 1.0);
}