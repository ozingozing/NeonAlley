// 안개 카드 셰이더 (C-2): 카메라를 바라보는 반투명 사각형
cbuffer MatrixBuffer : register(b0)
{
    matrix worldMatrix;
    matrix viewMatrix;
    matrix projectionMatrix;
};

cbuffer FogCardBuffer : register(b1) // VS와 PS가 같이 읽는다. 16 × 4 = 64바이트
{
    float3 cameraPos; // 카메라 위치
    float opacity; // 가장 진한 곳의 불투명도
    
    float3 cardColor; // 카드 색
    float time; // 흐른 시간(초). 노이즈를 미는 데 쓴다
    
    float fadeDistance; // 뒤 물체까지 몇 m 남았을 때부터 흐려질지
    float nearZ; // 카메라 near (0.3)
    float farZ; // 카메라 far (1000)
    float padding0;
};

struct VertexInputType
{
    float4 position : POSITION;
    float2 tex : TEXCOORD0;
    // 여기부터 카드마다 하나씩 (FogCardClass::InstanceType, 정점 버퍼 1번 칸)
    float3 cardPos : TEXCOORD1;
    float seed : TEXCOORD2;
    float2 cardSize : TEXCOORD3;
};

struct PixelInputType
{
    float4 position : SV_POSITION;
    float2 tex : TEXCOORD0;
    float viewZ : TEXCOORD1;
    float2 meters : TEXCOORD2;
    nointerpolation float seed : TEXCOORD3; // 카드 안에서는 어디나 같은 값
};

Texture2D<float> depthTexture : register(t0); // 장면 깊이 (C-1의 깊이 SRV)

static const float NOISE_SCALE = 2.5f; // 1 m 안에 들어가는 칸 수 (클수록 덩어리가 작다)
static const float2 NOISE_WIND = float2(0.15f, 0.05f); // 1초에 무늬를 미는 양 (칸)

// 해시: 칸 번호를 넣으면 항상 같은 0~1 값 (Floor.hlsl과 같은 함수)
float Hash21(float2 c)
{
    return frac(sin(dot(c, float2(12.9898f, 78.233f))) * 43758.5453f);
}

// 1~3단계: 모서리마다 무작위 값 → 사이를 부드럽게 잇기
float ValueNoise(float2 p)
{
    float2 cell = floor(p); // 몇 번째 칸
    float2 t = frac(p); // 칸 안의 위치 (0~1)
    t = t * t * (3.0f - 2.0f * t); // 칸 경계에서 완만하게

    float topLeft = Hash21(cell);
    float topRight = Hash21(cell + float2(1.0f, 0.0f));
    float bottomLeft = Hash21(cell + float2(0.0f, 1.0f));
    float bottomRight = Hash21(cell + float2(1.0f, 1.0f));

    float top = lerp(topLeft, topRight, t.x); // 위쪽 가로로 잇기
    float bottom = lerp(bottomLeft, bottomRight, t.x); // 아래쪽 가로로 잇기
    return lerp(top, bottom, t.y); // 둘을 세로로 잇기
}

// 4단계: 촘촘함은 2배씩, 세기는 절반씩 네 겹 더하기
// fBM(Fractal Brownian Motion, 프랙탈 브라운 운동)은
// 그래픽스/셰이더에서 구름, 안개, 지형(산맥), 물결, 연기, 녹슨 표면 같은
// 자연스러운 디테일을 만들 때 쓰는 가장 대표적인 노이즈 합성 기법입니다.
float Fbm(float2 p)
{
    float sum = 0.0f;
    float strength = 0.5f;
    for (int i = 0; i < 4; i++)
    {
        sum += ValueNoise(p) * strength;
        p = p * 2.0f + float2(17.3f, 9.1f); // 2배 촘촘하게, 겹마다 자리도 옮긴다
        strength *= 0.5f;
    }
    return sum / 0.9375f; // 세기 합(0.5 + 0.25 + 0.125 + 0.0625)으로 나눠 0~1로
}

PixelInputType FogCardVertexShader(VertexInputType input)
{
    PixelInputType output;

    // 카메라 쪽으로 돌려 세우기 (Rain.hlsl의 빌보드와 같은 계산)
    float3 d = input.cardPos - cameraPos;
    float3 right = normalize(float3(d.z, 0.0f, -d.x));
    float3 up = float3(0.0f, 1.0f, 0.0f);
    float3 worldPos = input.cardPos + right * (input.position.x * input.cardSize.x)
                                    + up * (input.position.y * input.cardSize.y);

    output.position = mul(float4(worldPos, 1.0f), viewMatrix);
    output.position = mul(output.position, projectionMatrix);
    output.viewZ = output.position.w; // 투영 뒤 w = 카메라에서 잰 카드 z (m)
    output.tex = input.tex;
    
    output.meters = (input.tex * 2.0f - 1.0f) * input.cardSize; // 카드 중심에서 몇 m 떨어졌나
    output.seed = input.seed;
    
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
    
      // 노이즈 (C-2b-1): 구름 무늬를 곱해서 덩어리로 만들기
    float2 seedOffset = input.seed * float2(1.0f, 1.7f); // 카드마다 무늬의 다른 자리를 읽는다
    float noise = Fbm(input.meters * NOISE_SCALE + time * NOISE_WIND + seedOffset);
    a *= smoothstep(0.3f, 0.7f, noise); // 0.3 이하는 구멍, 0.7 이상은 꽉 참
    
    return float4(cardColor * a, a); // 색에도 a를 직접 곱한다 (프리멀티플라이드 알파)
}