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

cbuffer GaussianBlurBufferType : register(b1)
{
    float2 texelStep; // 한 칸 이동량: 가로 (1/800, 0), 세로 (0, 1/450)
    float2 blurPadding; // 16바이트
}

Texture2D sceneTexture : register(t0);
SamplerState linearSampler : register(s0);

// 가우시안 가중치 (σ = 2): 가운데, 1칸, 2칸, 3칸, 4칸 옆
// 0.204 + 2 × (0.180 + 0.124 + 0.066 + 0.028) = 1.000 
// → 블러해도 전체 밝기가 그대로
static const float weights[5] = { 0.204, 0.180, 0.124, 0.066, 0.028 };

float Luma(float3 c)
{
    return dot(c, float3(0.2126, 0.7152, 0.0722));
}

VSOut FullscreenVS(uint id : SV_VertexID)
{
    VSOut output;
    
    output.uv = float2((id << 1) & 2, id & 2);
    output.pos = float4(output.uv * float2(2.0, -2.0) + float2(-1.0, 1.0), 0.0, 1.0);
    
    return output;
}

float4 BrightPassPS(VSOut input) : SV_TARGET
{
    // 1. HDR 원본 읽기. 출력(800×450)의 한 픽셀 가운데는 원본(1600×900) 2×2 픽셀이 만나는 꼭짓점이라
    //    linear 샘플러면 네 픽셀의 평균이 읽힌다 (줄이면서 동시에 평균)
    float3 color = sceneTexture.Sample(linearSampler, input.uv).rgb;

    // 2. 휘도: 사람 눈 기준 밝기를 숫자 하나로 (가중치와의 내적 = 곱해서 더하기)
    float lum = dot(color, float3(0.2126, 0.7152, 0.0722));

    // 3. 임계값을 "넘친 비율" (넘치지 않으면 0). 분모의 max는 검정(lum = 0)일 때 0으로 나누기 방지
    float contribution = max(lum - threshold, 0.0) / max(lum, 1e-4);
    
    // 4. 색 전체에 비율을 곱한다 → 색(R:G:B 비율)은 그대로, 밝기만 "넘친 만큼"으로
    return float4(color * contribution, 1.0);
}


float4 GaussianBlurPS(VSOut input) : SV_TARGET
{
    float3 sum = 0;
  
    // -4칸부터 +4칸까지 9번 읽는다
    [unroll]
    for (int i = -4; i <= 4; i++)
    {
        // i칸 옆의 UV. texelStep이 (1/800, 0)이면 가로로, (0, 1/450)이면 세로로 이동한다
        float2 uv = input.uv + texelStep * i;
  
        // 그 칸의 색 × 그 칸의 가중치 (왼쪽 i칸과 오른쪽 i칸은 같은 가중치라 abs)
        sum += sceneTexture.Sample(linearSampler, uv).rgb * weights[abs(i)];
    }
  
    return float4(sum, 1.0);
}

// ===== 다운샘플: 입력을 절반 크기로 줄이면서 4x4 평균 =====
// texelStep(b1) = "입력" 텍스처 한 칸의 UV 크기 (1/입력가로, 1/입력세로)
float4 DownsamplePS(VSOut input) : SV_TARGET
{
    float2 d = texelStep;

    // 출력 픽셀 중심(input.uv)은 입력 2x2 칸의 꼭짓점.
    // 거기서 입력 1칸씩 대각선으로 가도 여전히 꼭짓점 → 탭 하나가 2x2 평균
    float3 a = sceneTexture.Sample(linearSampler, input.uv + float2(-d.x, -d.y)).rgb; // 왼쪽 위 2x2
    float3 b = sceneTexture.Sample(linearSampler, input.uv + float2(d.x, -d.y)).rgb; // 오른쪽 위 2x2
    float3 c = sceneTexture.Sample(linearSampler, input.uv + float2(-d.x, d.y)).rgb; // 왼쪽 아래 2x2
    float3 e = sceneTexture.Sample(linearSampler, input.uv + float2(d.x, d.y)).rgb; // 오른쪽 아래 2x2

    // 2x2 평균 4개를 다시 평균 → 4x4 = 16칸 평균 (읽기는 4번)
    float3 color = (a + b + c + e) * 0.25;
    
    return float4(color, 1.0);
}

float4 Downsample13PS(VSOut input) : SV_TARGET
{
    float2 ts = texelStep; // 입력 텍셀 한 칸 (g는 가운데 탭 이름으로 쓸 거라 피함)
    float2 uv = input.uv;

    // 중심
    float3 g = sceneTexture.Sample(linearSampler, uv + float2(0, 0) * ts).rgb;
    
    // ── 가운데 묶음: ±1칸 대각선 (지금 4탭과 같은 위치) ──
    float3 d = sceneTexture.Sample(linearSampler, uv + float2(-1, -1) * ts).rgb;
    float3 e = sceneTexture.Sample(linearSampler, uv + float2(1, -1) * ts).rgb;
    float3 i = sceneTexture.Sample(linearSampler, uv + float2(-1, 1) * ts).rgb;
    float3 j = sceneTexture.Sample(linearSampler, uv + float2(1, 1) * ts).rgb;
    // ── ±2칸 격자 9개 ──
    float3 a = sceneTexture.Sample(linearSampler, uv + float2(-2, -2) * ts).rgb;
    float3 b = sceneTexture.Sample(linearSampler, uv + float2(0, -2) * ts).rgb;
    float3 c = sceneTexture.Sample(linearSampler, uv + float2(2, -2) * ts).rgb;
    float3 f = sceneTexture.Sample(linearSampler, uv + float2(-2, 0) * ts).rgb;
    float3 h = sceneTexture.Sample(linearSampler, uv + float2(2, 0) * ts).rgb;
    float3 k = sceneTexture.Sample(linearSampler, uv + float2(-2, 2) * ts).rgb;
    float3 l = sceneTexture.Sample(linearSampler, uv + float2(0, 2) * ts).rgb;
    float3 m = sceneTexture.Sample(linearSampler, uv + float2(2, 2) * ts).rgb;
    
    
    // ── 가중치: 같은 값끼리 묶어서 한 번에 ──
    float3 color = (d + e + i + j) * 0.125 // 가운데 묶음 (탭당 0.125)
                 + g * 0.125 // 귀퉁이 묶음 4개에 다 들어감
                 + (b + f + h + l) * 0.0625 // 귀퉁이 묶음 2개에 들어감
                 + (a + c + k + m) * 0.03125; // 귀퉁이 묶음 1개에만 들어감
    
    return float4(color, 1.0);
}

float4 Downsample13KarisPS(VSOut input) : SV_TARGET
{
    
    float2 ts = texelStep; // 입력 텍셀 한 칸 (g는 가운데 탭 이름으로 쓸 거라 피함)
    float2 uv = input.uv;

    // 중심
    float3 g = sceneTexture.Sample(linearSampler, uv + float2(0, 0) * ts).rgb;
    
    // ── 가운데 묶음: ±1칸 대각선 (지금 4탭과 같은 위치) ──
    float3 d = sceneTexture.Sample(linearSampler, uv + float2(-1, -1) * ts).rgb;
    float3 e = sceneTexture.Sample(linearSampler, uv + float2(1, -1) * ts).rgb;
    float3 i = sceneTexture.Sample(linearSampler, uv + float2(-1, 1) * ts).rgb;
    float3 j = sceneTexture.Sample(linearSampler, uv + float2(1, 1) * ts).rgb;
    // ── ±2칸 격자 9개 ──
    float3 a = sceneTexture.Sample(linearSampler, uv + float2(-2, -2) * ts).rgb;
    float3 b = sceneTexture.Sample(linearSampler, uv + float2(0, -2) * ts).rgb;
    float3 c = sceneTexture.Sample(linearSampler, uv + float2(2, -2) * ts).rgb;
    float3 f = sceneTexture.Sample(linearSampler, uv + float2(-2, 0) * ts).rgb;
    float3 h = sceneTexture.Sample(linearSampler, uv + float2(2, 0) * ts).rgb;
    float3 k = sceneTexture.Sample(linearSampler, uv + float2(-2, 2) * ts).rgb;
    float3 l = sceneTexture.Sample(linearSampler, uv + float2(0, 2) * ts).rgb;
    float3 m = sceneTexture.Sample(linearSampler, uv + float2(2, 2) * ts).rgb;
    
    
    // ── 1. 2×2 묶음 5개의 평균 ──
    float3 c0 = (d + e + i + j) * 0.25; // 가운데
    float3 c1 = (a + b + f + g) * 0.25; // 왼쪽 위
    float3 c2 = (b + c + g + h) * 0.25; // 오른쪽 위
    float3 c3 = (f + g + k + l) * 0.25; // 왼쪽 아래
    float3 c4 = (g + h + l + m) * 0.25; // 오른쪽 아래
    
    // ── 2. 묶음 가중치 × 1/(1+밝기): 묶음 하나하나를 따로 눌러 준다 ──
    float w0 = 0.5   / (1.0 + Luma(c0));   // 밝기는 숫자 하나라 float
    float w1 = 0.125 / (1.0 + Luma(c1));
    float w2 = 0.125 / (1.0 + Luma(c2));
    float w3 = 0.125 / (1.0 + Luma(c3));
    float w4 = 0.125 / (1.0 + Luma(c4));
    
    // ── 3. 그냥 더한다. 가중치 합으로 나누면 같이 줄어든 만큼 다시 커져서 효과가 사라짐 (#21 10장) ──
    float3 color = (c0 * w0 + c1 * w1 + c2 * w2 + c3 * w3 + c4 * w4);
    
    return float4(color, 1.0);
}

// ===== 업샘플: 작은 레벨을 한 단계 큰 레벨 크기로 키우면서 3x3 텐트로 부드럽게 =====
// texelStep(b1) = "입력"(작은 레벨) 한 칸의 UV 크기
// 출력 = 키운 값만. "기존 값에 더하기"는 C++에서 켠 Additive 블렌드(ONE+ONE)가 OM 단계에서 한다
float4 UpsamplePS(VSOut input) : SV_TARGET
{
    float2 d = texelStep;
    float2 uv = input.uv;

    // 가중치 4: 가운데
    float3 color = sceneTexture.Sample(linearSampler, uv).rgb * 4.0;

    // 가중치 2: 상하좌우 (십자)
    color += sceneTexture.Sample(linearSampler, uv + float2(-d.x, 0.0)).rgb * 2.0;
    color += sceneTexture.Sample(linearSampler, uv + float2(d.x, 0.0)).rgb * 2.0;
    color += sceneTexture.Sample(linearSampler, uv + float2(0.0, -d.y)).rgb * 2.0;
    color += sceneTexture.Sample(linearSampler, uv + float2(0.0, d.y)).rgb * 2.0;

    // 가중치 1: 대각선 네 귀퉁이
    color += sceneTexture.Sample(linearSampler, uv + float2(-d.x, -d.y)).rgb;
    color += sceneTexture.Sample(linearSampler, uv + float2(d.x, -d.y)).rgb;
    color += sceneTexture.Sample(linearSampler, uv + float2(-d.x, d.y)).rgb;
    color += sceneTexture.Sample(linearSampler, uv + float2(d.x, d.y)).rgb;

    // 가중치 합 = 4 + 2×4 + 1×4 = 16 → 나눠서 밝기 보존
    color /= 16.0;

    return float4(color, 1.0);
}