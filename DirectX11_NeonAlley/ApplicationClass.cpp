////////////////////////////////////////////////////////////////////////////////
// Filename: ApplicationClass.cpp
////////////////////////////////////////////////////////////////////////////////
#include "ApplicationClass.h"

static const ApplicationClass::CamKey kCamPath[] =
{
	//  시간      위치(x, y, z)                    좌우     위아래(-가 위)
	{  0.0f, XMFLOAT3(0.0f, 1.7f, -15.0f),    0.0f,  0.0f },   // 골목 입구
	{  5.0f, XMFLOAT3(0.0f, 1.7f,  -9.0f),    8.0f,  0.0f },   // 오른쪽 가게 쪽으로 고개
	{ 10.0f, XMFLOAT3(0.0f, 1.7f,  -2.0f),   -6.0f,  0.0f },   // 왼쪽 간판 쪽으로 고개
	{ 15.0f, XMFLOAT3(0.0f, 1.7f,   5.0f),    0.0f, -4.0f },   // 골목 끝 큰 간판을 살짝 올려다봄
	{ 20.0f, XMFLOAT3(0.0f, 1.7f,  12.0f),    0.0f,  0.0f },   // 골목을 빠져나옴
	{ 23.5f, XMFLOAT3(2.5f, 1.7f,  16.8f),   55.0f,  0.0f },   // 차도로 내려서며 오른쪽으로
	{ 27.0f, XMFLOAT3(7.5f, 1.7f,  17.6f),   75.0f,  0.0f },   // 오른쪽 길을 따라 걷기
	{ 30.5f, XMFLOAT3(9.5f, 1.7f,  20.2f),    0.0f, -6.0f },   // 돌면서 길 건너 건물 올려다보기
	{ 34.0f, XMFLOAT3(6.5f, 1.5f,  21.6f),  -70.0f,  0.0f },   // 반대편으로 되돌아 걷기
	{ 38.0f, XMFLOAT3(1.0f, 1.2f,  21.4f), -110.0f,  0.0f },   // 왼쪽 길을 보며 횡단보도로
	{ 42.0f, XMFLOAT3(-3.8f, 1.4f,  18.0f),  -74.0f,  0.0f },   // 차를 보며 다가가기
	{ 47.0f, XMFLOAT3(-7.6f, 1.35f, 16.3f),  -43.0f,  0.0f },   // 마지막 구도: 왼쪽에 차, 오른쪽에 벽과 가로등
};
static const int kCamKeyCount = sizeof(kCamPath) / sizeof(kCamPath[0]);

ApplicationClass::ApplicationClass()
{
	// 기본
	m_Direct3D = 0;
	m_Camera = 0;
	m_Timer = 0;

	// HDR · 톤매핑 · 노출
	m_SceneRT = 0;
	m_ToneMapShader = 0;
	m_exposure = 1.0f;
	m_lastExposure = -1.0f;

	// 장면
	m_TextureShader = 0;
	m_Cube = 0;
	m_BrickCube = 0;
	m_FloorCube = 0;
	m_flatNormal = 0;
	for (int i = 0; i < kBuildingCount; i++)
		m_Buildings[i] = 0;
	for (int i = 0; i < PROP_COUNT; i++)
		m_Props[i] = 0;

	// 네온
	m_NeonShader = 0;
	m_SignBody = 0;

	// 반사 · 젖은 바닥
	m_FloorShader = 0;
	m_ReflectionRT = 0;
	m_puddleMask = 0;
	m_rippleNormal = 0;

	// 블룸
	m_BrightPassShader = 0;
	m_BrightRT = 0;
	m_BlurRT_A = 0;
	m_BlurRT_B = 0;
	m_BlurShader = 0;
	for (int i = 0; i < kBloomMipCount; i++)
		m_bloomMips[i] = nullptr;
	m_bloomDownShader = 0;
	m_bloomDownShader13 = 0;
	m_bloomDownShaderKaris = 0;
	m_bloomUpShader = 0;

	// 비
	m_RainShader = 0;
	m_RainInstancedShader = 0;
	m_RainQuad = 0;
	m_Rain = 0;

	// 안개
	m_FroxelFog = 0;
	m_FogCardShader = 0;
	m_VolumetricFogShader = 0;
	m_FogCard = 0;

	// 텍스트 UI
	m_FontShader = 0;
	m_Font = 0;
	m_Text = 0;
	m_FpsText = 0;
	m_BloomText = 0;
	m_FogText = 0;
	m_lastFps = -1;     // FPS는 0 이상이라 -1이면 첫 프레임에 무조건 갱신된다
}


ApplicationClass::ApplicationClass(const ApplicationClass& other)
{
}


ApplicationClass::~ApplicationClass()
{
}

void ApplicationClass::SampleCamPath(float t, XMFLOAT3& pos, float& yaw, float& pitch)
{
	const int last = kCamKeyCount - 1;

	// 키 하나를 지나는 순간의 속도 = (다음 키 - 이전 키) / 걸린 시간
	// 처음과 마지막 키는 0 → 스르륵 출발하고 스르륵 멈춘다
	auto slope = [last](int k, float prev, float next)
		{
			if (k == 0 || k == last) return 0.0f;
			return (next - prev) / (kCamPath[k + 1].t - kCamPath[k - 1].t);
		};

	for (int i = 0; i < last; i++)
	{
		if (kCamPath[i].t <= t && kCamPath[i + 1].t > t)
		{
			float length = kCamPath[i + 1].t - kCamPath[i].t;   // 이 구간의 길이(초)
			float s = (t - kCamPath[i].t) / length;             // 구간 안에서 0~1

			// a → b를 잇는 부드러운 곡선 (에르미트 곡선)
			// v0, v1 = a와 b를 지날 때의 속도
			auto curve = [s, length](float a, float v0, float b, float v1)
				{
					float s2 = s * s;
					float s3 = s2 * s;
					return (2.0f * s3 - 3.0f * s2 + 1.0f) * a
						+ (s3 - 2.0f * s2 + s) * length * v0
						+ (-2.0f * s3 + 3.0f * s2) * b
						+ (s3 - s2) * length * v1;
				};

			const CamKey& a = kCamPath[i];
			const CamKey& b = kCamPath[i + 1];
			const CamKey& before = kCamPath[(i > 0) ? i - 1 : 0];            // a의 앞 키
			const CamKey& after = kCamPath[(i + 2 <= last) ? i + 2 : last];  // b의 뒤 키

			pos.x = curve(a.pos.x, slope(i, before.pos.x, b.pos.x), b.pos.x, slope(i + 1, a.pos.x, after.pos.x));
			pos.y = curve(a.pos.y, slope(i, before.pos.y, b.pos.y), b.pos.y, slope(i + 1, a.pos.y, after.pos.y));
			pos.z = curve(a.pos.z, slope(i, before.pos.z, b.pos.z), b.pos.z, slope(i + 1, a.pos.z, after.pos.z));
			yaw = curve(a.yaw, slope(i, before.yaw, b.yaw), b.yaw, slope(i + 1, a.yaw, after.yaw));
			pitch = curve(a.pitch, slope(i, before.pitch, b.pitch), b.pitch, slope(i + 1, a.pitch, after.pitch));
			return;
		}
	}

	// 여기까지 왔으면 t가 마지막 키 이후 → 마지막 키 값 그대로
	const CamKey& end = kCamPath[last];
	pos = end.pos; yaw = end.yaw; pitch = end.pitch;
}

// The model initialization now takes
// in the filename of the model file it is loading.
// In this tutorial we will use the cube.txt file
// so this model loads in a 3D cube object for rendering.
bool ApplicationClass::Initialize(int screenWidth, int screenHeight, HWND hwnd)
{
	char modelFilename[128], textureFilename1[128];
	bool result;


	// ============== 기본: Direct3D, 카메라 ==============
	// Create and initialize the Direct3D object.
	m_Direct3D = new D3DClass;

	result = m_Direct3D->Initialize(screenWidth, screenHeight, VSYNC_ENABLED, hwnd, FULL_SCREEN, SCREEN_DEPTH, SCREEN_NEAR);
	if (!result)
	{
		MessageBox(hwnd, L"Could not initialize Direct3D", L"Error", MB_OK);
		return false;
	}

	// "평소와 마찬가지로 카메라 객체를 생성합니다. 하지만 카메라가 회전할 때마다 뷰(View) 매트릭스가 수정되므로,
	// 시작할 때 뷰 매트릭스의 복사본을 미리 만들어 둡니다.
	// 매 프레임마다 동일한 위치에 텍스트를 렌더링하려면 이 수정되지 않은 뷰 매트릭스가 필요합니다."
	m_Camera = new CameraClass;

	m_camPos = XMFLOAT3(0.0f, 1.7f, -15.0f);  // 골목 입구 바깥, 눈높이 1.7m

	// 텍스트용 기준 뷰 행렬: 정면을 바라보는 위치에서 한 번만 만들어 저장
	m_Camera->SetPosition(m_camPos.x, m_camPos.y, m_camPos.z);
	m_Camera->SetRotation(0.0f, 0.0f, 0.0f);
	m_Camera->Render();
	m_Camera->GetViewMatrix(m_baseViewMatrix);

	// 그다음 실제 장면용 카메라 위치로
	m_Camera->SetPosition(m_camPos.x, m_camPos.y, m_camPos.z);
	m_Camera->SetRotation(0.0f, 0.0f, 0.0f);
	m_yaw = 0.0f;     // +z 방향(골목 안쪽)을 바라봄
	m_pitch = 0.0f;


	// ============== 텍스트 UI: 폰트, 노출·FPS·블룸 글자 ==============
	// Create and initialize the font shader object.
	m_FontShader = new FontShaderClass;

	result = m_FontShader->Initialize(m_Direct3D->GetDevice(), hwnd);
	if (!result)
	{
		MessageBox(hwnd, L"Could not initialize the font shader object.", L"Error", MB_OK);
		return false;
	}

	// Create and initialize the font object.
	m_Font = new FontClass;

	result = m_Font->Initialize(m_Direct3D->GetDevice(), m_Direct3D->GetDeviceContext(), 0);
	if (!result)
	{
		return false;
	}

	sprintf_s(m_exposureText, "Exposure: %.2f", m_exposure);
	m_Text = new TextClass;
	result = m_Text->Initialize(m_Direct3D->GetDevice(), m_Direct3D->GetDeviceContext(),
		screenWidth, screenHeight, 32, m_Font, m_exposureText, 10, 10, 1.0f, 1.0f, 1.0f);
	if (!result)
	{
		MessageBox(hwnd, L"Could not initialize the text object.", L"Error", MB_OK);
		return false;
	}

	sprintf_s(m_fpsText, "FPS: 0");   // 처음 1초는 아직 셀 게 없으니까 0
	m_FpsText = new TextClass;
	result = m_FpsText->Initialize(m_Direct3D->GetDevice(), m_Direct3D->GetDeviceContext(),
		screenWidth, screenHeight, 32, m_Font, m_fpsText, 10, 40, 1.0f, 1.0f, 0.0f);
	//                                                  ↑ y=40: Exposure(10) 아래 줄   ↑ 노란색: 구분하기 쉽게
	if (!result)
	{
		MessageBox(hwnd, L"Could not initialize the FPS text object.", L"Error", MB_OK);
		return false;
	}

	// Create and initialize the bloom text object.
	// 모드 이름: 체인이면 "Chain", 블러면 "Blur3"처럼 횟수까지
	char modeName[8];
	if (m_bloomUseChain) sprintf_s(modeName, "Chain");
	else                 sprintf_s(modeName, "Blur%d", m_bloomBlurCount);

	const char* tapName = !m_bloomUseChain ? ""
		: m_bloomUseKaris ? (m_bloomUse13Tap ? " D13K" : " D4K")
		: (m_bloomUse13Tap ? " D13" : " D4");
#if NEONALLEY_DEBUG_KEYS
	sprintf_s(m_bloomText, "Bloom %s %s%s S %.2f T %.2f R %.2f",
		m_bloomEnabled ? "ON " : "OFF", modeName, tapName,
		m_bloomUseChain ? m_bloomStrengthChain : m_bloomStrength, m_bloomThreshold, m_reflectionStrength);
#else
	// 포트폴리오 화면: 바꿀 수 없는 모드 이름과 반사 세기는 빼고 표시
	sprintf_s(m_bloomText, "Bloom %s S %.2f T %.2f",
		m_bloomEnabled ? "ON " : "OFF",
		m_bloomUseChain ? m_bloomStrengthChain : m_bloomStrength, m_bloomThreshold);
#endif

	m_BloomText = new TextClass;
	result = m_BloomText->Initialize(m_Direct3D->GetDevice(), m_Direct3D->GetDeviceContext(),
		screenWidth, screenHeight, 48, m_Font, m_bloomText, 10, 70, 0.4f, 1.0f, 1.0f);
	if (!result)
	{
		MessageBox(hwnd, L"Could not initialize the bloom text object.", L"Error", MB_OK);
		return false;
	}

	// 안개 상태 글자 (블룸 아래 줄). 내용은 Frame에서 m_fogTextDirty일 때 채운다
	sprintf_s(m_fogText, "Fog");
	m_FogText = new TextClass;
	result = m_FogText->Initialize(m_Direct3D->GetDevice(), m_Direct3D->GetDeviceContext(),
		screenWidth, screenHeight, 64, m_Font, m_fogText, 10, 100, 0.7f, 0.8f, 1.0f);
	if (!result)
	{
		MessageBox(hwnd, L"Could not initialize the fog text object.", L"Error", MB_OK);
		return false;
	}


	// ============== HDR · 톤매핑 ==============
	// 장면을 그릴 HDR 텍스처 (화면 크기). 1을 넘는 값을 그대로 담는다
	m_SceneRT = new RenderTextureClass;
	result = m_SceneRT->Initialize(m_Direct3D->GetDevice(), screenWidth, screenHeight, SCREEN_DEPTH, SCREEN_NEAR, RenderTextureFormat::RT_FORMAT_HDR);
	if (!result)
	{
		MessageBox(hwnd, L"Could not initialize the scene HDR render texture (800x600).", L"Error", MB_OK);
		return false;
	}

	// Create and initialize the tone map shader object.
	m_ToneMapShader = new ToneMapShaderClass;
	result = m_ToneMapShader->Initialize(m_Direct3D->GetDevice(), hwnd);
	if (!result)
	{
		MessageBox(hwnd, L"Could not initialize the tone map shader object.", L"Error", MB_OK);
		return false;
	}


	// ============== 장면: 건물·바닥 모델과 배치 ==============
	// Create and initialize the texture shader object.
	m_TextureShader = new TextureShaderClass;

	result = m_TextureShader->Initialize(m_Direct3D->GetDevice(), hwnd);
	if (!result)
	{
		MessageBox(hwnd, L"Could not initialize the texture shader object.", L"Error", MB_OK);
		return false;
	}

	// Set the filenames for the cube model object.
	strcpy_s(modelFilename, "../Resource/cube.txt");
	strcpy_s(textureFilename1, "../Resource/stone01.tga");

	// Create and initialize the cube model object.
	m_Cube = new ModelClass;
	result = m_Cube->Initialize(m_Direct3D->GetDevice(), m_Direct3D->GetDeviceContext(), modelFilename, textureFilename1);
	if (!result)
	{
		MessageBox(hwnd, L"Could not initialize the cube model object.", L"Error", MB_OK);
		return false;
	}

	//////////////// 0번 = 색, 1번 = 노멀맵 (Initialize에 넣은 순서) ////////////////
	// 벽돌 상자: 모양은 cube.txt 그대로, 텍스처만 벽돌
	strcpy_s(textureFilename1, "../Resource/NeonAlleyProject/textures/brick_wall_10_diff_2k.jpg");
	m_BrickCube = new ModelClass;
	result = m_BrickCube->Initialize(m_Direct3D->GetDevice(), m_Direct3D->GetDeviceContext(), modelFilename, textureFilename1);
	if (!result)
	{
		MessageBox(hwnd, L"Could not initialize the brick cube model object.", L"Error", MB_OK);
		return false;
	}

	// 바닥 상자: 모양은 cube.txt 그대로, 텍스처만 아스팔트
	strcpy_s(modelFilename, "../Resource/cube.txt");
	strcpy_s(textureFilename1, "../Resource/NeonAlleyProject/textures/asphalt_02_diff_2k.jpg");
	char floorNormalFilename[] = "../Resource/NeonAlleyProject/textures/asphalt_02_nor_dx_2k.png";
	m_FloorCube = new ModelClass;
	result = m_FloorCube->Initialize(m_Direct3D->GetDevice(), m_Direct3D->GetDeviceContext(), modelFilename, textureFilename1, floorNormalFilename);
	if (!result)
	{
		MessageBox(hwnd, L"Could not initialize the floor cube model object.", L"Error", MB_OK);
		return false;
	}

	// 평평한 노멀: (0.5, 0.5, 1) 한 픽셀 → 방향 (0, 0, 1)
	const unsigned char flat[4] = { 128, 128, 255, 255 };
	m_flatNormal = new TextureClass;
	result = m_flatNormal->InitializeFromRawRGBA(m_Direct3D->GetDevice(), m_Direct3D->GetDeviceContext(), flat, 1, 1);
	if (!result)
	{
		MessageBox(hwnd, L"Could not initialize the flat normal texture object.", L"Error", MB_OK);
		return false;
	}

	// 건물 앞면 A~G: 재질이 여러 개인 모델
	auto loadStart = std::chrono::high_resolution_clock::now();
	for (int i = 0; i < kBuildingCount; i++)
	{
		sprintf_s(modelFilename, "../Resource/NeonAlleyProject/buildings/building_%c.obj", 'A' + i);
		m_Buildings[i] = new ModelClass;
		result = m_Buildings[i]->Initialize(m_Direct3D->GetDevice(), m_Direct3D->GetDeviceContext(), modelFilename);
		if (!result)
		{
			MessageBox(hwnd, L"Could not initialize a building model object.", L"Error", MB_OK);
			return false;
		}
	}
	double loadSec = std::chrono::duration<double>(std::chrono::high_resolution_clock::now() - loadStart).count();
	char loadText[64];
	sprintf_s(loadText, "[Load] buildings: %.2f s\n", loadSec);
	OutputDebugStringA(loadText);

	// 소품: 순서는 PropType과 똑같아야 한다
	const char* propFiles[PROP_COUNT] =
	{
		"trashbag/trashbag.obj",
		"Barrel_01/barrel_green.obj",
		"Barrel_01/barrel_grey.obj",
		"exterior_aircon_unit/aircon.obj",
		"exterior_aircon_unit/aircon_rusted.obj",
		"street_lamp_01/street_lamp.obj",
		"buildings/street.obj",
		"dumpster/dumpster.obj",
		"cars/vaz2107.obj",
		"cars/cadillac.obj",
	};
	for (int i = 0; i < PROP_COUNT; i++)
	{
		sprintf_s(modelFilename, "../Resource/NeonAlleyProject/%s", propFiles[i]);
		m_Props[i] = new ModelClass;
		result = m_Props[i]->Initialize(m_Direct3D->GetDevice(), m_Direct3D->GetDeviceContext(), modelFilename);
		if (!result)
		{
			MessageBox(hwnd, L"Could not initialize a prop model object.", L"Error", MB_OK);
			return false;
		}
	}

	// ===== 골목 배치 (청사진: neonalley_layout.png) =====
	// 골목은 z = -12 ~ 12 (길이 24m), 폭 6m. 건물 안쪽 면이 x = ±3
	// 범위를 SceneObject로 바꾸는 공식:  위치 = (최소 + 최대) / 2,  크기 = (최대 - 최소) / 2
	// 건물 깊이는 6m로 통일: 왼쪽 x = -9 ~ -3 (중심 -6), 오른쪽 x = 3 ~ 9 (중심 6)
	//                         모델     위치(x, y, z)                       크기(절반값)                      Y회전
	m_sceneObjects.push_back({ m_FloorCube, XMFLOAT3(0.0f, -0.05f,   7.0f),  XMFLOAT3(30.0f, 0.05f, 21.0f), 0.0f, XMFLOAT2(20.0f, 14.0f) });
	// 건물 몸통: 창문이 들어갈 자리만큼 벽보다 0.5 m 뒤로
	m_sceneObjects.push_back({ m_BrickCube, XMFLOAT3(-6.5f,  6.0f, -9.0f), XMFLOAT3(3.0f,  6.0f, 3.0f), 0.0f, XMFLOAT2(3.0f,  6.0f) });	// A
	m_sceneObjects.push_back({ m_BrickCube, XMFLOAT3(-6.5f,  9.0f, -3.0f), XMFLOAT3(3.0f,  9.0f, 3.0f), 0.0f, XMFLOAT2(3.0f,  9.0f) });	// B
	m_sceneObjects.push_back({ m_BrickCube, XMFLOAT3(-6.5f,  4.5f,  3.0f), XMFLOAT3(3.0f,  4.5f, 3.0f), 0.0f, XMFLOAT2(3.0f,  4.5f) });	// C
	m_sceneObjects.push_back({ m_BrickCube, XMFLOAT3(-6.5f,  7.5f,  8.75f), XMFLOAT3(3.0f,  7.5f, 2.75f), 0.0f, XMFLOAT2(3.0f,  7.5f) });	// D
	m_sceneObjects.push_back({ m_BrickCube, XMFLOAT3(6.5f,  7.5f, -7.5f), XMFLOAT3(3.0f,  7.5f, 4.5f), 0.0f, XMFLOAT2(4.5f,  7.5f) });	// E
	m_sceneObjects.push_back({ m_BrickCube, XMFLOAT3(6.5f,  4.5f,  0.0f), XMFLOAT3(3.0f,  4.5f, 3.0f), 0.0f, XMFLOAT2(3.0f,  4.5f) });	// F
	m_sceneObjects.push_back({ m_BrickCube, XMFLOAT3(6.5f, 10.5f,  7.25f), XMFLOAT3(3.0f, 10.5f, 4.25f), 0.0f, XMFLOAT2(4.5f, 10.5f) });	// G

	// 건물 앞면: 원점이 "벽면 · 바닥 · 가운데"라서 벽이 설 자리에 그대로 놓는다
	const XMFLOAT3 buildingPos[kBuildingCount] =
	{
		XMFLOAT3(-3.0f, 0.0f, -9.0f),   // A
		XMFLOAT3(-3.0f, 0.0f, -3.0f),   // B
		XMFLOAT3(-3.0f, 0.0f,  3.0f),   // C
		XMFLOAT3(-3.0f, 0.0f,  9.0f),   // D
		XMFLOAT3(3.0f, 0.0f, -7.5f),	// E
		XMFLOAT3(3.0f, 0.0f,  0.0f),	// F
		XMFLOAT3(3.0f, 0.0f,  7.5f),	// G
	};
	for (int i = 0; i < kBuildingCount; i++)
	{
		m_sceneObjects.push_back({ m_Buildings[i], buildingPos[i], XMFLOAT3(1.0f, 1.0f, 1.0f), 0.0f, XMFLOAT2(1.0f, 1.0f) });
	}

	m_sceneObjects.push_back({ m_BrickCube, XMFLOAT3(-19.5f, 7.5f,    6.5f),  XMFLOAT3(10.5f, 7.5f,  5.0f),  0.0f, XMFLOAT2(10.5f, 7.5f) });	// 큰길 이쪽 왼쪽
	m_sceneObjects.push_back({ m_BrickCube, XMFLOAT3(19.5f, 8.0f,    7.0f),  XMFLOAT3(10.5f, 8.0f,  4.5f),  0.0f, XMFLOAT2(10.5f, 8.0f) });	// 큰길 이쪽 오른쪽

	// 길 건너 건물: 골목의 건물 앞면(0=A ~ 6=G)을 돌려서 다시 쓴다. 벽면은 z = 26
	struct StreetBuilding { int index; float x, halfW, halfH; };
	const StreetBuilding street[] =
	{
		{ 5, -19.5f, 3.0f,  4.5f },	// F
		{ 0, -13.5f, 3.0f,  6.0f },	// A
		{ 1,  -7.5f, 3.0f,  9.0f },	// B
		{ 6,   0.0f, 4.5f, 10.5f },	// G: 골목 정면
		{ 3,   7.5f, 3.0f,  7.5f },	// D
		{ 4,  15.0f, 4.5f,  7.5f },	// E
		{ 2,  22.5f, 3.0f,  4.5f },	// C
		{ 0,  28.5f, 3.0f,  6.0f },	// A
		{ 3, -25.5f, 3.0f,  7.5f },	// D
	};
	for (const StreetBuilding& b : street)
	{
		// A~D는 앞면이 +x, E~G는 -x를 본다. 둘 다 골목 쪽(-z)을 보게 돌린다
		float rotationY = (b.index < 4) ? 90.0f : -90.0f;
		m_sceneObjects.push_back({ m_BrickCube, XMFLOAT3(b.x, b.halfH, 29.5f), XMFLOAT3(b.halfW, b.halfH, 3.0f), 0.0f, XMFLOAT2(b.halfW, b.halfH) });
		m_sceneObjects.push_back({ m_Buildings[b.index], XMFLOAT3(b.x, 0.0f, 26.0f), XMFLOAT3(1.0f, 1.0f, 1.0f), rotationY, XMFLOAT2(1.0f, 1.0f) });
	}

	// 골목 쪽 건물: 벽면 z = 12. 길 건너와 반대로 큰길(+z)을 보게 돌린다
	struct NearBuilding { int index; float x; };
	const NearBuilding nearSide[] =
	{
		{ 3, -27.0f },	// D
		{ 0, -21.0f },	// A
		{ 4, -13.5f },	// E
		{ 3,  -6.0f },	// D: 골목 왼쪽 모서리
		{ 4,   7.5f },	// E: 골목 오른쪽 모서리
		{ 3,  15.0f },	// D
		{ 0,  21.0f },	// A
		{ 3,  27.0f },	// D
	};
	for (const NearBuilding& b : nearSide)
	{
		float rotationY = (b.index < 4) ? -90.0f : 90.0f;
		m_sceneObjects.push_back({ m_Buildings[b.index], XMFLOAT3(b.x, 0.0f, 12.0f), XMFLOAT3(1.0f, 1.0f, 1.0f), rotationY, XMFLOAT2(1.0f, 1.0f) });
	}

	// 큰길 양 끝을 막는 건물: 벽면 x = -30, 30. 앞면이 원래 길 쪽을 보고 있어서 안 돌린다
	struct EndBuilding { int index; float x, z, halfW, halfH; };
	const EndBuilding ends[] =
	{
		{ 1, -30.0f, 15.0f, 3.0f,  9.0f },	// B
		{ 3, -30.0f, 21.0f, 3.0f,  7.5f },	// D
		{ 0, -30.0f, 27.0f, 3.0f,  6.0f },	// A
		{ 6,  30.0f, 15.5f, 4.5f, 10.5f },	// G: z 11 ~ 20
		{ 5,  30.0f, 23.0f, 3.0f,  4.5f },	// F: z 20 ~ 26 (26부터는 길 건너 건물)
	};
	for (const EndBuilding& b : ends)
	{
		float bodyX = (b.x > 0.0f) ? b.x + 3.5f : b.x - 3.5f;   // 몸통은 벽보다 0.5 m 뒤
		m_sceneObjects.push_back({ m_BrickCube, XMFLOAT3(bodyX, b.halfH, b.z), XMFLOAT3(3.0f, b.halfH, b.halfW), 0.0f, XMFLOAT2(b.halfW, b.halfH) });
		m_sceneObjects.push_back({ m_Buildings[b.index], XMFLOAT3(b.x, 0.0f, b.z), XMFLOAT3(1.0f, 1.0f, 1.0f), 0.0f, XMFLOAT2(1.0f, 1.0f) });
	}

	// 큰길: 인도(양쪽 3 m, 높이 0.14 m)와 차선, 횡단보도. 차도 바닥은 기존 아스팔트 그대로
	m_sceneObjects.push_back({ m_Props[PROP_STREET], XMFLOAT3(0.0f, 0.0f, 0.0f), XMFLOAT3(1.0f, 1.0f, 1.0f), 0.0f, XMFLOAT2(1.0f, 1.0f) });

	// 가로등: 양쪽 인도의 차도 쪽 끝 (빛은 ApplicationClass.h의 kLights)
	for (float x : { -20.0f, -12.0f, -4.5f, 4.5f, 12.0f, 20.0f })
	{
		m_sceneObjects.push_back({ m_Props[PROP_STREET_LAMP], XMFLOAT3(x, 0.14f, 14.4f), XMFLOAT3(1.25f, 1.25f, 1.25f), 0.0f, XMFLOAT2(1.0f, 1.0f) });
		m_sceneObjects.push_back({ m_Props[PROP_STREET_LAMP], XMFLOAT3(x, 0.14f, 23.6f), XMFLOAT3(1.25f, 1.25f, 1.25f), 0.0f, XMFLOAT2(1.0f, 1.0f) });
	}

	// 초록 쓰레기통: 길 건너 벽 앞, 문 왼쪽. 인도 높이가 0.14 m
	m_sceneObjects.push_back({ m_Props[PROP_DUMPSTER], XMFLOAT3(6.6f,  0.14f, 25.15f), XMFLOAT3(1.0f, 1.0f, 1.0f),   4.0f, XMFLOAT2(1.0f, 1.0f) });
	m_sceneObjects.push_back({ m_Props[PROP_TRASHBAG], XMFLOAT3(5.1f,  0.14f, 25.2f),  XMFLOAT3(1.6f, 1.6f, 1.6f),  40.0f, XMFLOAT2(1.0f, 1.0f) });	// 옆에 쌓인 봉투
	m_sceneObjects.push_back({ m_Props[PROP_TRASHBAG], XMFLOAT3(4.75f, 0.14f, 24.7f),  XMFLOAT3(1.3f, 1.3f, 1.3f), 200.0f, XMFLOAT2(1.0f, 1.0f) });
	
	// 주차된 차: 골목 쪽 길가. 둘 다 앞이 카메라를 보게 세운다
	m_sceneObjects.push_back({ m_Props[PROP_CAR_RED],      XMFLOAT3(-17.0f, 0.0f, 20.2f), XMFLOAT3(1.0f, 1.0f, 1.0f), -88.0f, XMFLOAT2(1.0f, 1.0f) });	// 빨간 차: 마지막 장면
	m_sceneObjects.push_back({ m_Props[PROP_CAR_CADILLAC], XMFLOAT3(14.5f, 0.0f, 16.2f), XMFLOAT3(1.0f, 1.0f, 1.0f),  90.0f, XMFLOAT2(1.0f, 1.0f) });	// 캐딜락: 오른쪽 길
	// 쓰레기봉투 묶음: 크기와 각도를 조금씩 다르게
	m_sceneObjects.push_back({ m_Props[PROP_TRASHBAG], XMFLOAT3(-2.5f,  0.0f, -9.3f),  XMFLOAT3(1.6f,  1.6f,  1.6f),   20.0f, XMFLOAT2(1.0f, 1.0f) });	// A: 문 옆
	m_sceneObjects.push_back({ m_Props[PROP_TRASHBAG], XMFLOAT3(-2.6f,  0.0f, -8.6f),  XMFLOAT3(1.35f, 1.35f, 1.35f), 130.0f, XMFLOAT2(1.0f, 1.0f) });
	m_sceneObjects.push_back({ m_Props[PROP_TRASHBAG], XMFLOAT3(-1.95f, 0.0f, -8.9f),  XMFLOAT3(1.2f,  1.2f,  1.2f),  250.0f, XMFLOAT2(1.0f, 1.0f) });

	// 드럼통 묶음: BAR 간판 옆, 셔터와 문 사이 벽
	m_sceneObjects.push_back({ m_Props[PROP_BARREL_GREEN], XMFLOAT3(2.65f, 0.0f, 0.95f), XMFLOAT3(1.0f, 1.0f, 1.0f),  15.0f, XMFLOAT2(1.0f, 1.0f) });
	m_sceneObjects.push_back({ m_Props[PROP_BARREL_GREY],  XMFLOAT3(2.1f,  0.0f, 1.2f),  XMFLOAT3(1.0f, 1.0f, 1.0f), 140.0f, XMFLOAT2(1.0f, 1.0f) });
	m_sceneObjects.push_back({ m_Props[PROP_TRASHBAG],     XMFLOAT3(2.2f,  0.0f, 0.55f), XMFLOAT3(1.1f, 1.1f, 1.1f),  70.0f, XMFLOAT2(1.0f, 1.0f) });

	// 에어컨: 왼쪽 벽이라 -90도 돌려 앞면이 골목(+x)을 보게 한다
	m_sceneObjects.push_back({ m_Props[PROP_AIRCON_RUSTED], XMFLOAT3(-2.75f, 3.7f, -3.0f), XMFLOAT3(1.15f, 1.15f, 1.15f), -90.0f, XMFLOAT2(1.0f, 1.0f) });	// B: 창문 사이, 분홍 네온 바로 위
	m_sceneObjects.push_back({ m_Props[PROP_AIRCON],        XMFLOAT3(-2.6f,  0.0f,  3.2f),  XMFLOAT3(1.35f, 1.35f, 1.35f), -90.0f, XMFLOAT2(1.0f, 1.0f) });	// C: 문 옆 바닥
	m_sceneObjects.push_back({ m_Props[PROP_AIRCON_RUSTED], XMFLOAT3(-2.55f, 0.0f,  4.45f), XMFLOAT3(1.35f, 1.35f, 1.35f), -86.0f, XMFLOAT2(1.0f, 1.0f) });

	// 안쪽 쓰레기봉투: 멀리 있는 네온 앞에 까만 윤곽
	m_sceneObjects.push_back({ m_Props[PROP_TRASHBAG], XMFLOAT3(-2.5f,  0.0f, 6.1f), XMFLOAT3(1.75f, 1.75f, 1.75f), 300.0f, XMFLOAT2(1.0f, 1.0f) });
	m_sceneObjects.push_back({ m_Props[PROP_TRASHBAG], XMFLOAT3(-2.55f, 0.0f, 6.9f), XMFLOAT3(1.5f,  1.5f,  1.5f),   80.0f, XMFLOAT2(1.0f, 1.0f) });
	m_sceneObjects.push_back({ m_Props[PROP_TRASHBAG], XMFLOAT3(-1.9f,  0.0f, 6.5f), XMFLOAT3(1.3f,  1.3f,  1.3f),  190.0f, XMFLOAT2(1.0f, 1.0f) });

	// ===== 접촉 그림자: 위에서 놓은 소품의 자리와 각도를 그대로 가져온다 (소품을 옮기면 그림자도 따라간다) =====
	struct PropShadow { float halfX, halfZ, fade; };   // 절반 크기(옆, 앞뒤), 사라지는 폭. 단위 m
	const PropShadow propShadows[PROP_COUNT] =         // 순서는 PropType과 똑같아야 한다
	{
		{ 0.25f, 0.25f, 0.6f },   // 쓰레기봉투
		{ 0.28f, 0.28f, 0.6f },   // 드럼통 초록 (반지름 0.28)
		{ 0.28f, 0.28f, 0.6f },   // 드럼통 회색
		{ 0.41f, 0.20f, 0.4f },   // 실외기
		{ 0.41f, 0.20f, 0.4f },   // 실외기 (녹슨 것)
		{ 0.12f, 0.12f, 0.3f },   // 가로등 발
		{ 0.0f,  0.0f,  0.0f },   // 도로: 그림자 없음
		{ 1.00f, 0.60f, 0.7f },   // 초록 쓰레기통
		{ 0.89f, 2.08f, 1.0f },   // 빨간 차
		{ 0.92f, 2.83f, 1.0f },   // 캐딜락
	};
	for (const SceneObject& object : m_sceneObjects)
	{
		if (object.position.y > 0.5f) continue;   // 벽에 매단 실외기는 바닥에 닿지 않는다

		for (int i = 0; i < PROP_COUNT; i++)
		{
			if (object.model != m_Props[i] || propShadows[i].fade <= 0.0f) continue;

			TextureShaderClass::ShadowBox shadow;
			shadow.position = object.position;
			shadow.fade = propShadows[i].fade;
			shadow.halfSize = XMFLOAT2(propShadows[i].halfX * object.scale.x, propShadows[i].halfZ * object.scale.z);
			shadow.angleSin = sinf(XMConvertToRadians(object.rotationY));
			shadow.angleCos = cosf(XMConvertToRadians(object.rotationY));
			m_shadows.push_back(shadow);
		}
	}

	// 바닥은 벽돌타일을 깔자
	const float wallTiling = 0.4f;
	m_sceneObjects[0].uvTiling.x *= wallTiling;
	m_sceneObjects[0].uvTiling.y *= wallTiling;

	// ============== 네온: 셰이더, 마스크 텍스처, 네온 배치 ==============
	m_NeonShader = new NeonShaderClass;
	result = m_NeonShader->Initialize(m_Direct3D->GetDevice(), hwnd);
	if (!result)
	{
		MessageBox(hwnd, L"Could not initialize the neon shader object.", L"Error", MB_OK);
		return false;
	}

	// ===== 네온간판 =====
	// 뒤판: cube.txt 모양에 어두운 그림
	strcpy_s(modelFilename, "../Resource/cube.txt");
	strcpy_s(textureFilename1, "../Resource/NeonAlleyProject/textures/glass_dark.png");
	m_SignBody = new ModelClass;
	result = m_SignBody->Initialize(m_Direct3D->GetDevice(), m_Direct3D->GetDeviceContext(), modelFilename, textureFilename1);
	if (!result)
	{
		MessageBox(hwnd, L"Could not initialize the sign body model object.", L"Error", MB_OK);
		return false;
	}

	for (const SignDef& sign : kSigns)
	{
		sprintf_s(textureFilename1, "../Resource/%s", sign.file);
		TextureClass* texture = new TextureClass;
		m_signTextures.push_back(texture);
		result = texture->Initialize(m_Direct3D->GetDevice(), m_Direct3D->GetDeviceContext(), textureFilename1);
		if (!result)
		{
			MessageBox(hwnd, L"Could not initialize a sign texture object.", L"Error", MB_OK);
			return false;
		}

		// 빛나는 면: 색은 그림에 있으니 여기서는 흰색을 곱한다
		m_neonObjects.push_back({
			sign.position,
			XMFLOAT3(sign.halfW, sign.halfH, 0.01f),
			sign.rotationY,
			XMFLOAT3(1.0f, 1.0f, 1.0f),
			sign.intensity,
			texture->GetTexture() 
		});

		// 뒤판: 간판이 보는 방향(front)의 반대쪽으로 7cm
		if (sign.body)
		{
			float angle = XMConvertToRadians(sign.rotationY);
			XMFLOAT3 front(-sinf(angle), 0.0f, -cosf(angle));
			m_sceneObjects.push_back({ 
				m_SignBody,
				XMFLOAT3(sign.position.x - front.x * 0.07f, sign.position.y, sign.position.z - front.z * 0.07f),
				XMFLOAT3(sign.halfW + 0.03f, sign.halfH + 0.03f, 0.05f),
				sign.rotationY,
				XMFLOAT2(1.0f, 1.0f) 
			});
		}
	}

	// ============== 반사 · 젖은 바닥: FloorShader, 반사 텍스처, 웅덩이 마스크, 물결 노멀맵 ==============
	m_FloorShader = new FloorShaderClass;

	result = m_FloorShader->Initialize(m_Direct3D->GetDevice(), hwnd);
	if (!result)
	{
		MessageBox(hwnd, L"Could not initialize the floor shader object.", L"Error", MB_OK);
		return false;
	}

	// ===== 물웅덩이 반사용 텍스처: HDR (1600x900) =====
	m_ReflectionRT = new RenderTextureClass;
	result = m_ReflectionRT->Initialize(m_Direct3D->GetDevice(), screenWidth, screenHeight, SCREEN_DEPTH, SCREEN_NEAR, RenderTextureFormat::RT_FORMAT_HDR);
	if (!result)
	{
		MessageBox(hwnd, L"Could not initialize the reflection render texture (800x600).", L"Error", MB_OK);
		return false;
	}

	strcpy_s(textureFilename1, "../Resource/puddle_mask.png");
	m_puddleMask = new TextureClass;
	result = m_puddleMask->Initialize(m_Direct3D->GetDevice(), m_Direct3D->GetDeviceContext(), textureFilename1);
	if (!result)
	{
		MessageBox(hwnd, L"Could not initialize the puddle texture object.", L"Error", MB_OK);
		return false;
	}

	strcpy_s(textureFilename1, "../Resource/water01.tga");
	m_rippleNormal = new TextureClass;
	result = m_rippleNormal->Initialize(m_Direct3D->GetDevice(), m_Direct3D->GetDeviceContext(), textureFilename1);
	if (!result)
	{
		MessageBox(hwnd, L"Could not initialize the ripple normal texture object.", L"Error", MB_OK);
		return false;
	}


	// ============== 블룸: 브라이트 패스, 다운/업 체인, 가우시안 블러 ==============
	m_BrightPassShader = new BrightPassShaderClass;
	result = m_BrightPassShader->Initialize(m_Direct3D->GetDevice(), hwnd);
	if (!result)
	{
		MessageBox(hwnd, L"Could not initialize the bright shader object.", L"Error", MB_OK);
		return false;
	}

	// ===== 블룸용 텍스처: 전부 절반 크기 HDR (800x450) =====
	// Bright: 밝은 부분만 추출한 결과
	m_BrightRT = new RenderTextureClass;
	result = m_BrightRT->Initialize(m_Direct3D->GetDevice(), screenWidth / 2, screenHeight / 2, SCREEN_DEPTH, SCREEN_NEAR, RenderTextureFormat::RT_FORMAT_HDR);
	if (!result)
	{
		MessageBox(hwnd, L"Could not initialize the bright render texture (400x300).", L"Error", MB_OK);
		return false;
	}

	// 다운체인: mip1 200x150 → mip2 100x75 → mip3 50x37 (mip0은 m_BrightRT)
	for (int i = 0; i < kBloomMipCount; i++)
	{
		int mipW = (screenWidth / 2) >> (i + 1);   // 정수로 먼저 확정 (450>>3 = 56)
		int mipH = (screenHeight / 2) >> (i + 1);

		m_bloomMips[i] = new RenderTextureClass;
		result = m_bloomMips[i]->Initialize(m_Direct3D->GetDevice(), mipW, mipH, SCREEN_DEPTH, SCREEN_NEAR, RenderTextureFormat::RT_FORMAT_HDR);
		if (!result)
		{
			wchar_t msg[128];
			swprintf_s(msg, L"Could not initialize bloom mip %d render texture (%dx%d).", i + 1, mipW, mipH);
			MessageBox(hwnd, msg, L"Error", MB_OK);
			return false;
		}

		// 실제 정수 크기로 나눠야 함 (37.5가 아니라 37)
		m_bloomMipTexel[i] = XMFLOAT2(1.0f / mipW, 1.0f / mipH);
	}

	// 다운샘플링 셰이더 (Bloom.hlsl의 DownsamplePS)
	m_bloomDownShader = new DownsampleShaderClass;
	result = m_bloomDownShader->Initialize(m_Direct3D->GetDevice(), hwnd, "DownsamplePS");
	if (!result)
	{
		MessageBox(hwnd, L"Could not initialize the downsample shader object.", L"Error", MB_OK);
		return false;
	}
	m_bloomDownShader13 = new DownsampleShaderClass;
	result = m_bloomDownShader13->Initialize(m_Direct3D->GetDevice(), hwnd, "Downsample13PS");
	if (!result)
	{
		MessageBox(hwnd, L"Could not initialize the 13-tap downsample shader object.", L"Error", MB_OK);
		return false;
	}
	// Karis 다운샘플 셰이더 (Bloom.hlsl의 Downsample13KarisPS) - 첫 단계 전용
	m_bloomDownShaderKaris = new DownsampleShaderClass;
	result = m_bloomDownShaderKaris->Initialize(m_Direct3D->GetDevice(), hwnd, "Downsample13KarisPS");
	if (!result)
	{
		MessageBox(hwnd, L"Could not initialize the Karis downsample shader object.", L"Error", MB_OK);
		return false;
	}

	// 업샘플링 셰이더 (Bloom.hlsl의 UpsamplePS)
	m_bloomUpShader = new UpsampleShaderClass;
	result = m_bloomUpShader->Initialize(m_Direct3D->GetDevice(), hwnd);
	if (!result)
	{
		MessageBox(hwnd, L"Could not initialize the upsample shader object.", L"Error", MB_OK);
		return false;
	}

	// Blur A, B: 가로/세로 블러를 번갈아 쓰는 핑퐁용 두 장
	m_BlurRT_A = new RenderTextureClass;
	result = m_BlurRT_A->Initialize(m_Direct3D->GetDevice(), screenWidth / 2, screenHeight / 2, SCREEN_DEPTH, SCREEN_NEAR, RenderTextureFormat::RT_FORMAT_HDR);
	if (!result)
	{
		MessageBox(hwnd, L"Could not initialize the blur A render texture (400x300).", L"Error", MB_OK);
		return false;
	}

	m_BlurRT_B = new RenderTextureClass;
	result = m_BlurRT_B->Initialize(m_Direct3D->GetDevice(), screenWidth / 2, screenHeight / 2, SCREEN_DEPTH, SCREEN_NEAR, RenderTextureFormat::RT_FORMAT_HDR);
	if (!result)
	{
		MessageBox(hwnd, L"Could not initialize the blur B render texture (400x300).", L"Error", MB_OK);
		return false;
	}

	// 블룸 텍스처 한 칸 = UV로 1/800, 1/450. 블러 패스에서 "한 칸 옆"을 읽을 때 쓴다
	m_bloomTexel = XMFLOAT2(1.0f / (screenWidth / 2), 1.0f / (screenHeight / 2));

	// 가우시안 블러 셰이더 (Bloom.hlsl의 GaussianBlurPS)
	m_BlurShader = new BlurShaderClass;
	result = m_BlurShader->Initialize(m_Direct3D->GetDevice(), hwnd);
	if (!result)
	{
		MessageBox(hwnd, L"Could not initialize the blur shader object.", L"Error", MB_OK);
		return false;
	}


	// ============== 비: 빗줄기 셰이더, 사각형 모델 ==============
	m_RainShader = new RainShaderClass;
	result = m_RainShader->Initialize(m_Direct3D->GetDevice(), hwnd);
	if (!result)
	{
		MessageBox(hwnd, L"Could not initialize the rain shader object.", L"Error", MB_OK);
		return false;
	}

	m_RainInstancedShader = new RainInstancedShaderClass;
	result = m_RainInstancedShader->Initialize(m_Direct3D->GetDevice(), hwnd);
	if (!result)
	{
		MessageBox(hwnd, L"Could not initialize the rain instanced shader object.", L"Error", MB_OK);
		return false;
	}

	// 빗줄기 모델: square.txt = 2×2 사각형(x, y −1~+1), 노멀 (0,0,−1) → −Z를 봄. 텍스처는 7-5에서 가장자리용으로 쓸 수도 있어 미리 넣음
	strcpy_s(modelFilename, "../Resource/square.txt");
	strcpy_s(textureFilename1, "../Resource/neon_tube.tga");

	m_RainQuad = new ModelClass;
	result = m_RainQuad->Initialize(m_Direct3D->GetDevice(), m_Direct3D->GetDeviceContext(), modelFilename, textureFilename1);
	if (!result)
	{
		MessageBox(hwnd, L"Could not initialize the quad model object.", L"Error", MB_OK);
		return false;
	}

	m_Rain = new RainClass;
	result = m_Rain->Initialize(m_Direct3D->GetDevice(), 3500, 2026);
	if (!result)
	{
		MessageBox(hwnd, L"Could not initialize the rain object.", L"Error", MB_OK);
		return false;
	}

	// ===== 안개 쉐이더 =====
	m_FogCardShader = new FogCardShaderClass;
	result = m_FogCardShader->Initialize(m_Direct3D->GetDevice(), hwnd);
	if (!result)
	{
		MessageBox(hwnd, L"Could not initialize the fog card shader object.", L"Error", MB_OK);
		return false;
	}

	m_FogCard = new FogCardClass;
	result = m_FogCard->Initialize(m_Direct3D->GetDevice(), 60, 2026);   // 60장, 시드 2026
	if (!result)
	{
		MessageBox(hwnd, L"Could not initialize the fog card object.", L"Error", MB_OK);
		return false;
	}

	m_VolumetricFogShader = new VolumetricFogShaderClass;
	result = m_VolumetricFogShader->Initialize(m_Direct3D->GetDevice(), hwnd);
	if (!result)
	{
		MessageBox(hwnd, L"Could not initialize the volumetric fog shader object.", L"Error", MB_OK);
		return false;
	}

	m_FroxelFog = new FroxelFogClass;
	result = m_FroxelFog->Initialize(m_Direct3D->GetDevice(), hwnd);
	if (!result)
	{
		MessageBox(hwnd, L"Could not initialize the froxel fog object.", L"Error", MB_OK);
		return false;
	}

	// ============== 시간: 타이머, FPS (Frame 첫 경과 시간이 짧도록 맨 마지막에 시작) ==============
	// Create and initialize the timer object.
	m_Timer = new TimerClass;
	m_Timer->Initialize();

	m_Fps = new FpsClass;
	m_Fps->Initialize();   // 반환값이 void라서 if 검사가 없다. 시작 시각을 기록한다

	return true;
}


void ApplicationClass::Shutdown()
{
	// Initialize와 반대 순서로 해제한다 (나중에 만든 것부터)

	// ============== 시간 ==============
	if (m_Fps)
	{
		delete m_Fps;
		m_Fps = 0;
	}

	// Release the timer object.
	if (m_Timer)
	{
		delete m_Timer;
		m_Timer = 0;
	}

	// ============== 안개 ==============
	if (m_FroxelFog)
	{
		m_FroxelFog->Shutdown();
		delete m_FroxelFog;
		m_FroxelFog = 0;
	}

	if (m_VolumetricFogShader)
	{
		m_VolumetricFogShader->Shutdown();
		delete m_VolumetricFogShader;
		m_VolumetricFogShader = 0;
	}

	if (m_FogCard)
	{
		m_FogCard->Shutdown();
		delete m_FogCard;
		m_FogCard = 0;
	}

	if (m_FogCardShader)
	{
		m_FogCardShader->Shutdown();
		delete m_FogCardShader;
		m_FogCardShader = 0;
	}

	// ============== 비 ==============
	if (m_Rain)
	{
		m_Rain->Shutdown();
		delete m_Rain;
		m_Rain = 0;
	}

	if (m_RainQuad)
	{
		m_RainQuad->Shutdown();
		delete m_RainQuad;
		m_RainQuad = 0;
	}

	if (m_RainInstancedShader)
	{
		m_RainInstancedShader->Shutdown();
		delete m_RainInstancedShader;
		m_RainInstancedShader = 0;
	}

	if (m_RainShader)
	{
		m_RainShader->Shutdown();
		delete m_RainShader;
		m_RainShader = 0;
	}


	// ============== 블룸 ==============
	if (m_BlurShader)
	{
		m_BlurShader->Shutdown();
		delete m_BlurShader;
		m_BlurShader = 0;
	}

	if (m_BlurRT_B)
	{
		m_BlurRT_B->Shutdown();
		delete m_BlurRT_B;
		m_BlurRT_B = 0;
	}

	if (m_BlurRT_A)
	{
		m_BlurRT_A->Shutdown();
		delete m_BlurRT_A;
		m_BlurRT_A = 0;
	}

	if (m_bloomUpShader)
	{
		m_bloomUpShader->Shutdown();
		delete m_bloomUpShader;
		m_bloomUpShader = 0;
	}

	if (m_bloomDownShaderKaris)
	{
		m_bloomDownShaderKaris->Shutdown();
		delete m_bloomDownShaderKaris;
		m_bloomDownShaderKaris = 0;
	}

	if (m_bloomDownShader13)
	{
		m_bloomDownShader13->Shutdown();
		delete m_bloomDownShader13;
		m_bloomDownShader13 = 0;
	}

	if (m_bloomDownShader)
	{
		m_bloomDownShader->Shutdown();
		delete m_bloomDownShader;
		m_bloomDownShader = 0;
	}

	for (int i = 0; i < kBloomMipCount; i++)
	{
		if (m_bloomMips[i])
		{
			m_bloomMips[i]->Shutdown();
			delete m_bloomMips[i];
			m_bloomMips[i] = 0;
		}
	}

	if (m_BrightRT)
	{
		m_BrightRT->Shutdown();
		delete m_BrightRT;
		m_BrightRT = 0;
	}

	if (m_BrightPassShader)
	{
		m_BrightPassShader->Shutdown();
		delete m_BrightPassShader;
		m_BrightPassShader = 0;
	}


	// ============== 반사 · 젖은 바닥 ==============
	if (m_rippleNormal)
	{
		m_rippleNormal->Shutdown();
		delete m_rippleNormal;
		m_rippleNormal = 0;
	}

	if (m_puddleMask)
	{
		m_puddleMask->Shutdown();
		delete m_puddleMask;
		m_puddleMask = 0;
	}

	if (m_ReflectionRT)
	{
		m_ReflectionRT->Shutdown();
		delete m_ReflectionRT;
		m_ReflectionRT = 0;
	}

	if (m_FloorShader)
	{
		m_FloorShader->Shutdown();
		delete m_FloorShader;
		m_FloorShader = 0;
	}


	// ============== 네온 ==============
	for (TextureClass* texture : m_signTextures)
	{
		texture->Shutdown();
		delete texture;
	}
	m_signTextures.clear();

	if (m_SignBody)
	{
		m_SignBody->Shutdown();
		delete m_SignBody;
		m_SignBody = 0;
	}

	if (m_NeonShader)
	{
		m_NeonShader->Shutdown();
		delete m_NeonShader;
		m_NeonShader = 0;
	}


	// ============== 장면 ==============
	if (m_flatNormal)
	{
		m_flatNormal->Shutdown();
		delete m_flatNormal;
		m_flatNormal = 0;
	}

	if (m_FloorCube)
	{
		m_FloorCube->Shutdown();
		delete m_FloorCube;
		m_FloorCube = 0;
	}

	for (int i = 0; i < kBuildingCount; i++)
	{
		if (m_Buildings[i])
		{
			m_Buildings[i]->Shutdown();
			delete m_Buildings[i];
			m_Buildings[i] = 0;
		}
	}

	for (int i = 0; i < PROP_COUNT; i++)
	{
		if (m_Props[i])
		{
			m_Props[i]->Shutdown();
			delete m_Props[i];
			m_Props[i] = 0;
		}
	}

	if (m_BrickCube)
	{
		m_BrickCube->Shutdown();
		delete m_BrickCube;
		m_BrickCube = 0;
	}

	if (m_Cube)
	{
		m_Cube->Shutdown();
		delete m_Cube;
		m_Cube = 0;
	}

	// Release the texture shader object.
	if (m_TextureShader)
	{
		m_TextureShader->Shutdown();
		delete m_TextureShader;
		m_TextureShader = 0;
	}


	// ============== HDR · 톤매핑 ==============
	if (m_ToneMapShader)
	{
		m_ToneMapShader->Shutdown();
		delete m_ToneMapShader;
		m_ToneMapShader = 0;
	}

	if (m_SceneRT)
	{
		m_SceneRT->Shutdown();
		delete m_SceneRT;
		m_SceneRT = 0;
	}


	// ============== 텍스트 UI (글자 객체를 먼저, 폰트는 나중에) ==============
	if (m_BloomText)
	{
		m_BloomText->Shutdown();
		delete m_BloomText;
		m_BloomText = 0;
	}
	if (m_FogText)
	{
		m_FogText->Shutdown();
		delete m_FogText;
		m_FogText = 0;
	}

	if (m_FpsText)
	{
		m_FpsText->Shutdown();
		delete m_FpsText;
		m_FpsText = 0;
	}

	// Release the text object.
	if (m_Text)
	{
		m_Text->Shutdown();
		delete m_Text;
		m_Text = 0;
	}

	// Release the font object.
	if (m_Font)
	{
		m_Font->Shutdown();
		delete m_Font;
		m_Font = 0;
	}

	// Release the font shader object.
	if (m_FontShader)
	{
		m_FontShader->Shutdown();
		delete m_FontShader;
		m_FontShader = 0;
	}


	// ============== 기본 ==============
	// Release the camera object.
	if (m_Camera)
	{
		delete m_Camera;
		m_Camera = 0;
	}

	// Release the Direct3D object.
	if (m_Direct3D)
	{
		m_Direct3D->Shutdown();
		delete m_Direct3D;
		m_Direct3D = 0;
	}

	return;
}


bool ApplicationClass::Frame(InputClass* Input)
{
	const float moveSpeed = 0.05f;
	bool result;

	// Check if the user pressed escape and wants to exit the application.
	if (Input->IsEscapePressed())
	{
		return false;
	}

	// 지난 프레임 이후 흐른 시간(초)을 잰다. 아래 m_Timer->GetTime()이 이 값을 돌려준다
	// (8-5: UpdateCamera의 카메라 경로 재생이 이번 프레임 dt를 쓰므로 먼저 잰다)
	m_Timer->Frame();

	UpdateCamera(Input);

	// 매 프레임 한 번씩 센다. 1초가 지나면 FpsClass가 그 개수를 FPS로 확정한다
	m_Fps->Frame();

	int fps = m_Fps->GetFps();
	if (fps != m_lastFps)          // FPS는 1초에 한 번만 바뀐다 → 글자도 1초에 한 번만 다시 만든다
	{                              // (UpdateText도 안에서 Map/Unmap을 해서, 매 프레임 부르면 측정이 오염된다)
		float ms = (fps > 0) ? 1000.0f / fps : 0.0f;   // 처음 1초는 fps가 0 → 0으로 나누기 방지
		sprintf_s(m_fpsText, "FPS: %d (%.3fms)", fps, ms);
		result = m_FpsText->UpdateText(m_Direct3D->GetDeviceContext(), m_Font, m_fpsText,
			10, 40, 1.0f, 1.0f, 0.0f);
		if (!result)
		{
			return false;
		}
		m_lastFps = fps;
	}
	if (m_bloomTextDirty)
	{
		// 모드 이름: 체인이면 "Chain", 블러면 "Blur3"처럼 횟수까지
		char modeName[8];
		if (m_bloomUseChain) sprintf_s(modeName, "Chain");
		else                 sprintf_s(modeName, "Blur%d", m_bloomBlurCount);

		// 체인 모드일 때만 다운샘플 탭 수 표시 (블러 모드에선 의미 없음)
		const char* tapName = !m_bloomUseChain ? ""
			: m_bloomUseKaris ? (m_bloomUse13Tap ? " D13K" : " D4K")
			: (m_bloomUse13Tap ? " D13" : " D4");

#if NEONALLEY_DEBUG_KEYS
		sprintf_s(m_bloomText, "Bloom %s %s%s S %.2f T %.2f R %.2f",
			m_bloomEnabled ? "ON " : "OFF", modeName, tapName,
			m_bloomUseChain ? m_bloomStrengthChain : m_bloomStrength, m_bloomThreshold, m_reflectionStrength);
#else
		// 포트폴리오 화면: 바꿀 수 없는 모드 이름과 반사 세기는 빼고 표시
		sprintf_s(m_bloomText, "Bloom %s S %.2f T %.2f",
			m_bloomEnabled ? "ON " : "OFF",
			m_bloomUseChain ? m_bloomStrengthChain : m_bloomStrength, m_bloomThreshold);
#endif

		result = m_BloomText->UpdateText(m_Direct3D->GetDeviceContext(), m_Font, m_bloomText,
			10, 70, 0.4f, 1.0f, 1.0f);
		if (!result)
		{
			return false;
		}
		m_bloomTextDirty = false;
	}

	if (m_fogTextDirty)
	{
		const char* fogName = "OFF";
		if (m_fogMode == FogMode::Distance)
			fogName = "A  ";
		else if (m_fogMode == FogMode::Volume)
			fogName = "RAY";
		else if (m_fogMode == FogMode::Froxel)
			fogName = "BOX";

		sprintf_s(m_fogText, "Fog %s D %.3f B %.2f K %.2f S %.2f", fogName, m_fogDensity,
			m_gradeEnabled ? m_blackPoint : 0.0f,
			m_gradeEnabled ? m_contrast : 1.0f,
			m_gradeEnabled ? m_saturation : 1.0f);
		result = m_FogText->UpdateText(m_Direct3D->GetDeviceContext(), m_Font, m_fogText,
			10, 100, 0.7f, 0.8f, 1.0f);
		
		if (!result)
		{
			return false;
		}
		
		m_fogTextDirty = false;
	}

	if (m_exposure != m_lastExposure)
	{
		sprintf_s(m_exposureText, "Exposure: %.2f", m_exposure);
		result = m_Text->UpdateText(m_Direct3D->GetDeviceContext(), m_Font, m_exposureText,
			10, 10, 1.0f, 1.0f, 1.0f);
		if (!result)
		{
			return false;
		}
		m_lastExposure = m_exposure;
	}

	// 물결 시간: 지난 프레임 이후 흐른 초를 더한다 (FPS와 상관없는 속도). float 정밀도를 위해 1000초마다 되돌림
	m_rippleTime += m_Timer->GetTime();
	if (m_rippleTime > 1000.f) m_rippleTime -= 1000;

	m_Rain->Frame(m_Timer->GetTime());

	// 빛은 프레임마다 한 번만 보낸다 (#12). 반사 패스와 장면 패스가 같이 쓴다
	result = m_TextureShader->SetLights(m_Direct3D->GetDeviceContext(), kAmbientNight, kLights, kLightCount);
	if (!result)
	{
		return false;
	}

	// 접촉 그림자 목록도 한 번만 보낸다. 바닥(Floor)과 도로·인도(Texture)가 같이 읽는다
	result = m_TextureShader->SetShadows(m_Direct3D->GetDeviceContext(), m_shadows.data(), (int)m_shadows.size());
	if (!result)
	{
		return false;
	}

	// Render Reflect
	result = RenderReflectionToTexture();
	if (!result)
	{
		return false;
	}
	// Render the graphics scene.
	result = Render();
	if (!result)
	{
		return false;
	}
	return true;
}

bool ApplicationClass::RenderReflectionToTexture()
{
	XMMATRIX worldMatrix, reflectionViewMatrix, projectionMatrix;
	ID3D11DeviceContext* ctx = m_Direct3D->GetDeviceContext();
	bool result;

	// ① 목적지를 반사 텍스처로 + 지우기
	m_ReflectionRT->SetRenderTarget(ctx);
	m_ReflectionRT->ClearRenderTarget(ctx, m_fogColor.x, m_fogColor.y, m_fogColor.z, 1.0f);

	// ② 반사 카메라 만들기 + 그 뷰 행렬 받기
	//    바닥 윗면 y = 0. 기본값(= true)은 Cameraclass.cpp 정의에만 있고 헤더엔 없어서 인자 두 개를 다 넘긴다
	m_Camera->RenderReflection(0.0f, true);                  // 계산: m_reflectionViewMatrix에 저장
	m_Camera->GetReflectionViewMatrix(reflectionViewMatrix); // 꺼내기

	// ③ 투영 행렬: 장면 패스와 같은 것 (바닥이 반사 텍스처를 읽을 때도 같은 투영을 써야 위치가 맞는다)
	m_Direct3D->GetProjectionMatrix(projectionMatrix);

	// ④ 장면 오브젝트를 그린다. 0번(바닥)은 뺀다: 반사 카메라가 바닥 아래에서 보면 바닥 밑면이 화면을 가린다
	// 장면 오브젝트를 하나씩 그리기
	for (size_t i = 1; i < m_sceneObjects.size(); i++)
	{
		XMMATRIX scaleMatrix = XMMatrixScaling(m_sceneObjects[i].scale.x, m_sceneObjects[i].scale.y, m_sceneObjects[i].scale.z);
		XMMATRIX rotationMatrix = XMMatrixRotationY(XMConvertToRadians(m_sceneObjects[i].rotationY));
		XMMATRIX moveMatrix = XMMatrixTranslation(m_sceneObjects[i].position.x, m_sceneObjects[i].position.y, m_sceneObjects[i].position.z);
		worldMatrix = scaleMatrix * rotationMatrix * moveMatrix;

		m_sceneObjects[i].model->Render(m_Direct3D->GetDeviceContext());
		// 재질마다 나눠 그린다
		for (int s = 0; s < m_sceneObjects[i].model->GetSubMeshCount(); s++)   
		{
			const auto& sub = m_sceneObjects[i].model->GetSubMesh(s);
			// 여기서 normalMap을 만든다. 노멀맵이 없는 재질이거나 N키로 껐으면 평평한 노멀
			ID3D11ShaderResourceView* normalMap = m_sceneObjects[i].model->GetTexture(sub.normalIndex);
			if (!normalMap || !m_normalMapEnabled) normalMap = m_flatNormal->GetTexture();

			result = m_TextureShader->Render(m_Direct3D->GetDeviceContext(),
				sub.indexCount,
				worldMatrix, reflectionViewMatrix, projectionMatrix,
				m_sceneObjects[i].model->GetTexture(sub.textureIndex), m_sceneObjects[i].uvTiling,
				XMFLOAT3(m_camPos.x, -m_camPos.y, m_camPos.z),
				(m_fogMode == FogMode::Off) ? 0.0f : m_fogDensity, m_fogColor,
				sub.startIndex, sub.emissive, normalMap);
			if (!result)
			{
				return false;
			}
		}
	}


	// ⑤ 네온도 그린다 (뷰 행렬은 반사 뷰 행렬)
	// ===== 네온: 같은 HDR 텍스처에, 깊이 버퍼 켠 상태로 (건물에 가려질 땐 가려지게) =====
	// 가산 블렌드: 결과 = 네온 색 + 이미 그려진 벽 색. 마스크가 0인 곳은 벽 그대로 남는다
	m_Direct3D->EnableAdditiveBlending();

	m_Cube->Render(m_Direct3D->GetDeviceContext());   // 전부 m_Cube라서 버퍼는 한 번만 올려도 됨
	for (const NeonObject& neon : m_neonObjects)
	{
		XMMATRIX scaleMatrix = XMMatrixScaling(neon.scale.x, neon.scale.y, neon.scale.z);
		XMMATRIX rotationMatrix = XMMatrixRotationY(XMConvertToRadians(neon.rotationY));
		XMMATRIX moveMatrix = XMMatrixTranslation(neon.position.x, neon.position.y, neon.position.z);
		worldMatrix = scaleMatrix * rotationMatrix * moveMatrix;   // S × R × T

		result = m_NeonShader->Render(m_Direct3D->GetDeviceContext(),
			m_Cube->GetIndexCount(),
			worldMatrix, reflectionViewMatrix, projectionMatrix,
			neon.mask,                 // 네온 모양 마스크 (Neon.hlsl t0 maskTexture)
			neon.color, neon.intensity,
			XMFLOAT3(m_camPos.x, -m_camPos.y, m_camPos.z), m_fogColor,
			(m_fogMode == FogMode::Off) ? 0.0f : m_fogDensity);
		if (!result)
		{
			return false;
		}
	}
	// 블렌드 상태는 바꿀 때까지 남는다 → 반드시 끄기 (안 끄면 다음 장면 패스의 벽까지 가산으로 그려짐)
	m_Direct3D->DisableAdditiveBlending();

	return true;
}

void ApplicationClass::UpdateCamera(InputClass* Input)
{
	const float lookSpeed = 0.1f;
	const float moveSpeed = Input->IsKeyDown(DIK_LSHIFT) ? 0.3f : 0.1f;

	// 1.마우스 -> 각도
	int dx, dy;
	Input->GetMouseDelta(dx, dy);
	m_yaw += dx * lookSpeed;
	m_pitch += dy * lookSpeed;
	if (m_pitch > 89.0f) m_pitch = 89.0f;
	if (m_pitch < -89.0f) m_pitch = -89.0f;
	if (m_yaw > 360.0f) m_yaw -= 360.0f;
	if (m_yaw < 0.0f) m_yaw += 360.0f;

	// 2.각도 -> 앞/오른쪽 방향
	float yaw = XMConvertToRadians(m_yaw);
	float pitch = XMConvertToRadians(m_pitch);
	XMFLOAT3 foward(cosf(pitch) * sinf(yaw), -sinf(pitch), cosf(pitch) * cosf(yaw));
	XMFLOAT3 right(cosf(yaw), 0.0f, -sinf(yaw));

	// 3.키보드 -> 이동
	if (Input->IsKeyDown(DIK_W)) m_camPos.x += foward.x * moveSpeed, m_camPos.y += foward.y * moveSpeed, m_camPos.z += foward.z * moveSpeed;
	if (Input->IsKeyDown(DIK_S)) m_camPos.x -= foward.x * moveSpeed, m_camPos.y -= foward.y * moveSpeed, m_camPos.z -= foward.z * moveSpeed;
	if (Input->IsKeyDown(DIK_A)) m_camPos.x -= right.x * moveSpeed, m_camPos.z -= right.z * moveSpeed;
	if (Input->IsKeyDown(DIK_D)) m_camPos.x += right.x * moveSpeed, m_camPos.z += right.z * moveSpeed;
	if (Input->IsKeyDown(DIK_SPACE)) m_camPos.y += moveSpeed;
	if (Input->IsKeyDown(DIK_LCONTROL)) m_camPos.y -= moveSpeed;
	if (Input->IsKeyDown(DIK_Q)) m_exposure -= 0.01f;
	if (Input->IsKeyDown(DIK_E)) m_exposure += 0.01f;
	if (m_exposure < 0.0f) m_exposure = 0.0f;

	bool toggleKey = Input->IsKeyDown(DIK_T);
	if (toggleKey && !m_prevToggleKey)
	{
		m_toneMapEnabled = !m_toneMapEnabled;
	}
	m_prevToggleKey = toggleKey;

	bool gammaKey = Input->IsKeyDown(DIK_G);
	if (gammaKey && !m_prevGammaKey)
	{
		m_gammaEnabled = !m_gammaEnabled;
	}
	m_prevGammaKey = gammaKey;

	bool normalKey = Input->IsKeyDown(DIK_N);
	if (normalKey && !m_prevNormalKey)
	{
		m_normalMapEnabled = !m_normalMapEnabled;
	}
	m_prevNormalKey = normalKey;

	bool bloomKey = Input->IsKeyDown(DIK_B);
	if (bloomKey && !m_prevBloomKey)
	{
		m_bloomEnabled = !m_bloomEnabled;
		m_bloomTextDirty = true;
	}
	m_prevBloomKey = bloomKey;

	// ===== 블룸 튜닝 키 =====
	// 1/2: 세기(지금 모드의 것), 3/4: 임계값 (누르고 있는 동안 계속 바뀜)
	float& strength = m_bloomUseChain ? m_bloomStrengthChain : m_bloomStrength;   // 지금 모드의 세기를 가리키는 별명
	if (Input->IsKeyDown(DIK_1)) { strength -= 0.01f;  m_bloomTextDirty = true; }
	if (Input->IsKeyDown(DIK_2)) { strength += 0.01f;  m_bloomTextDirty = true; }
	if (Input->IsKeyDown(DIK_3)) { m_bloomThreshold -= 0.005f; m_bloomTextDirty = true; }
	if (Input->IsKeyDown(DIK_4)) { m_bloomThreshold += 0.005f; m_bloomTextDirty = true; }

	// 범위 묶기: 음수 세기는 화면을 어둡게, 음수 임계값은 장면 전체를 번지게 만든다
	if (strength < 0.0f) strength = 0.0f;
	if (strength > 5.0f) strength = 5.0f;
	if (m_bloomThreshold < 0.0f) m_bloomThreshold = 0.0f;
	if (m_bloomThreshold > 5.0f) m_bloomThreshold = 5.0f;

	// ===== 안개 키 (8-4) =====
	// F: 안개 모드 바꾸기 (OFF ↔ A 거리 안개). 나중에 C(카드), D(볼류메트릭)를 여기에 이어 붙인다
	bool fogKey = Input->IsKeyDown(DIK_F);
	if (fogKey && !m_prevFogKey)
	{
		if (m_fogMode == FogMode::Off)
			m_fogMode = FogMode::Distance;
		else if (m_fogMode == FogMode::Distance)
			m_fogMode = FogMode::Volume;
		else if (m_fogMode == FogMode::Volume)
			m_fogMode = FogMode::Froxel;
		else
			m_fogMode = FogMode::Off;
		m_fogTextDirty = true;
	}
	m_prevFogKey = fogKey;
	// [ / ]: 안개 밀도 σ (누르고 있는 동안 계속 바뀜). 0이면 T = 1이라 안개 없음과 같다
	if (Input->IsKeyDown(DIK_LBRACKET)) { m_fogDensity -= 0.001f; m_fogTextDirty = true; }
	if (Input->IsKeyDown(DIK_RBRACKET)) { m_fogDensity += 0.001f; m_fogTextDirty = true; }
	if (m_fogDensity < 0.0f) m_fogDensity = 0.0f;
	if (m_fogDensity > 0.5f) m_fogDensity = 0.5f;

	// ===== 색감 조정 키 =====
	// C: 색감 조정 끄고 켜기 (전/후 비교용)
	bool gradeKey = Input->IsKeyDown(DIK_C);
	if (gradeKey && !m_prevGradeKey)
	{
		m_gradeEnabled = !m_gradeEnabled;
		m_fogTextDirty = true;
	}
	m_prevGradeKey = gradeKey;
	// Z / X: 검은 점 내리기 / 올리기
	if (Input->IsKeyDown(DIK_Z)) { m_blackPoint -= 0.002f; m_fogTextDirty = true; }
	if (Input->IsKeyDown(DIK_X)) { m_blackPoint += 0.002f; m_fogTextDirty = true; }
	if (m_blackPoint < 0.0f) m_blackPoint = 0.0f;
	if (m_blackPoint > 0.4f) m_blackPoint = 0.4f;
	// K / L: 대비 내리기 / 올리기
	if (Input->IsKeyDown(DIK_K)) { m_contrast -= 0.005f; m_fogTextDirty = true; }
	if (Input->IsKeyDown(DIK_L)) { m_contrast += 0.005f; m_fogTextDirty = true; }
	if (m_contrast < 0.5f) m_contrast = 0.5f;
	if (m_contrast > 2.0f) m_contrast = 2.0f;
	// U / I: 채도 내리기 / 올리기
	if (Input->IsKeyDown(DIK_U)) { m_saturation -= 0.005f; m_fogTextDirty = true; }
	if (Input->IsKeyDown(DIK_I)) { m_saturation += 0.005f; m_fogTextDirty = true; }
	if (m_saturation < 0.0f) m_saturation = 0.0f;
	if (m_saturation > 2.0f) m_saturation = 2.0f;

#if NEONALLEY_DEBUG_KEYS
	// ===== 실험용 키 (NEONALLEY_DEBUG_KEYS가 1일 때만. ApplicationClass.h 맨 위 참고) =====
	// 5: 블러 횟수 0 → 1 → 2 → 3 → 4 → 0 (한 번 누를 때 한 칸. 누르고 있어도 한 칸만)
	bool blurKey = Input->IsKeyDown(DIK_5);
	if (blurKey && !m_prevBlurKey)
	{
		m_bloomBlurCount = (m_bloomBlurCount + 1) % 5;
		m_bloomTextDirty = true;
	}
	m_prevBlurKey = blurKey;

	// 6: 블룸 방식 전환 (체인 ↔ 가우시안 핑퐁). 누른 순간 한 번만
	bool chainKey = Input->IsKeyDown(DIK_6);
	if (chainKey && !m_prevChainKey)
	{
		m_bloomUseChain = !m_bloomUseChain;
		m_bloomTextDirty = true;   // 글자에 모드와 그 모드의 세기를 다시 표시
	}
	m_prevChainKey = chainKey;

	// 7: 다운샘플 방식 전환 (4탭 ↔ 13탭). 누른 순간 한 번만
	bool tapKey = Input->IsKeyDown(DIK_7);
	if (tapKey && !m_prevTapKey)
	{
		m_bloomUse13Tap = !m_bloomUse13Tap;
		m_bloomTextDirty = true;
	}
	m_prevTapKey = tapKey;

	// 8: 첫 다운샘플을 Karis 평균으로 (켜기/끄기). 누른 순간 한 번만
	bool karisKey = Input->IsKeyDown(DIK_8);
	if (karisKey && !m_prevKarisKey)
	{
		m_bloomUseKaris = !m_bloomUseKaris;
		m_bloomTextDirty = true;   // 글자에 D13K 표시를 다시 만들기
	}
	m_prevKarisKey = karisKey;

	// 9/0: 반사 세기 (누르고 있는 동안 계속 바뀜). 4-3에서 값을 정할 때만 쓴다
	if (Input->IsKeyDown(DIK_9)) { m_reflectionStrength -= 0.01f; m_bloomTextDirty = true; }
	if (Input->IsKeyDown(DIK_0)) { m_reflectionStrength += 0.01f; m_bloomTextDirty = true; }
	// 범위 묶기: 0이면 반사 없음, 1을 넘으면 비친 빛이 비추는 빛보다 밝아진다
	if (m_reflectionStrength < 0.0f) m_reflectionStrength = 0.0f;
	if (m_reflectionStrength > 1.0f) m_reflectionStrength = 1.0f;
#endif

	// 4. 카메라 경로 재생 (8-5). P: 처음부터 재생 / 멈춤
	//    재생 중에는 경로가 위치·각도를 덮어쓰고, 끝나면 마지막 키 자리에서 다시 손으로 움직인다
	bool camPathKey = Input->IsKeyDown(DIK_P);
	if (camPathKey && !m_prevCamPathKey)
	{
		m_camPathPlaying = !m_camPathPlaying;
		m_camPathTime = 0.0f;
	}
	m_prevCamPathKey = camPathKey;
	if (m_camPathPlaying)
	{
		m_camPathTime += m_Timer->GetTime();   // 실제 흐른 초 (FPS가 달라도 "몇 초에 어디"는 같다)
		SampleCamPath(m_camPathTime, m_camPos, m_yaw, m_pitch);
		if (m_camPathTime >= kCamPath[kCamKeyCount - 1].t) m_camPathPlaying = false;
	}

	// 5. 카메라에 적용
	m_Camera->SetPosition(m_camPos.x, m_camPos.y, m_camPos.z);
	m_Camera->SetRotation(m_pitch, m_yaw, 0.0f);
	m_Camera->Render();
}

// Render 함수는 씬을 백 버퍼(Back Buffer)에 렌더링하고,
// 반사 및 굴절 렌더 투 텍스처(Render to Texture)를 사용하여 물을 렌더링하는 곳입니다.
bool ApplicationClass::Render()
{
	XMMATRIX worldMatrix, viewMatrix, projectionMatrix, orthoMatrix;
	bool result;

	// Clear the buffers to begin the scene.
	m_Direct3D->BeginScene(0.0f, 0.0f, 0.0f, 1.0f);

	// 장면을 HDR 텍스처에 그린다
	m_SceneRT->SetRenderTarget(m_Direct3D->GetDeviceContext());
	m_SceneRT->ClearRenderTarget(m_Direct3D->GetDeviceContext(), m_fogColor.x, m_fogColor.y, m_fogColor.z, 1.0f);

	// Get the world, view, and projection matrices from the camera and d3d objects.
	m_Direct3D->GetWorldMatrix(worldMatrix);
	m_Camera->GetViewMatrix(viewMatrix);
	m_Direct3D->GetProjectionMatrix(projectionMatrix);

	XMMATRIX reflectionViewMatrix;
	m_Camera->GetReflectionViewMatrix(reflectionViewMatrix);   // 반사 패스에서 이번 프레임에 계산된 행렬 꺼내기

	// 장면 오브젝트를 하나씩 그리기
	for (size_t i = 0; i < m_sceneObjects.size(); i++)
	{
		XMMATRIX scaleMatrix = XMMatrixScaling(m_sceneObjects[i].scale.x, m_sceneObjects[i].scale.y, m_sceneObjects[i].scale.z);
		XMMATRIX rotationMatrix = XMMatrixRotationY(XMConvertToRadians(m_sceneObjects[i].rotationY));
		XMMATRIX moveMatrix = XMMatrixTranslation(m_sceneObjects[i].position.x, m_sceneObjects[i].position.y, m_sceneObjects[i].position.z);
		worldMatrix = scaleMatrix * rotationMatrix * moveMatrix;

		m_sceneObjects[i].model->Render(m_Direct3D->GetDeviceContext());

		if (i == 0)
		{
			result = m_FloorShader->Render(m_Direct3D->GetDeviceContext(),
				m_sceneObjects[i].model->GetIndexCount(),
				worldMatrix, viewMatrix, projectionMatrix,
				m_sceneObjects[i].model->GetTexture(), m_sceneObjects[i].uvTiling,
				reflectionViewMatrix,
				m_ReflectionRT->GetShaderResourceView(),
				m_puddleMask->GetTexture(),
				m_rippleNormal->GetTexture(),
				m_rippleTime, m_rippleScale,
				m_reflectionStrength, m_camPos,
				GetDrawFogDensity(), m_fogColor,
				m_normalMapEnabled ? m_sceneObjects[i].model->GetTexture(1) : m_flatNormal->GetTexture());
				// 반사 세기 (Floor.hlsl PS b3), 카메라 위치·안개 밀도·안개색 (PS b4)

			// t1 풀기: 다음 프레임 반사 패스가 m_ReflectionRT를 렌더 타깃으로 쓸 때 SRV로 꽂혀 있으면 안 됨
			ID3D11ShaderResourceView* nullSRV = nullptr;
			m_Direct3D->GetDeviceContext()->PSSetShaderResources(1, 1, &nullSRV);
		}
		else
		{
			for (int s = 0; s < m_sceneObjects[i].model->GetSubMeshCount(); s++)   // 재질마다 나눠 그린다
			{
				const auto& sub = m_sceneObjects[i].model->GetSubMesh(s);
				// 여기서 normalMap을 만든다. 노멀맵이 없는 재질이거나 N키로 껐으면 평평한 노멀
				ID3D11ShaderResourceView* normalMap = m_sceneObjects[i].model->GetTexture(sub.normalIndex);
				if (!normalMap || !m_normalMapEnabled) normalMap = m_flatNormal->GetTexture();

				result = m_TextureShader->Render(m_Direct3D->GetDeviceContext(),
					sub.indexCount,
					worldMatrix, viewMatrix, projectionMatrix,
					m_sceneObjects[i].model->GetTexture(sub.textureIndex), m_sceneObjects[i].uvTiling,
					m_camPos, GetDrawFogDensity(), m_fogColor,
					sub.startIndex, sub.emissive,
					normalMap);
				if (!result)
				{
					return false;
				}
			}
		}

		if (!result)
		{
			return false;
		}
	}

	// ===== 네온: 같은 HDR 텍스처에, 깊이 버퍼 켠 상태로 (건물에 가려질 땐 가려지게) =====
	// 가산 블렌드: 결과 = 네온 색 + 이미 그려진 벽 색. 마스크가 0인 곳은 벽 그대로 남는다
	m_Direct3D->EnableAdditiveBlending();

	m_Cube->Render(m_Direct3D->GetDeviceContext());   // 전부 m_Cube라서 버퍼는 한 번만 올려도 됨
	for (const NeonObject& neon : m_neonObjects)
	{
		XMMATRIX scaleMatrix = XMMatrixScaling(neon.scale.x, neon.scale.y, neon.scale.z);
		XMMATRIX rotationMatrix = XMMatrixRotationY(XMConvertToRadians(neon.rotationY));
		XMMATRIX moveMatrix = XMMatrixTranslation(neon.position.x, neon.position.y, neon.position.z);
		worldMatrix = scaleMatrix * rotationMatrix * moveMatrix;   // S × R × T

		result = m_NeonShader->Render(m_Direct3D->GetDeviceContext(),
			m_Cube->GetIndexCount(),
			worldMatrix, viewMatrix, projectionMatrix,
			neon.mask,                 // 네온 모양 마스크 (Neon.hlsl t0 maskTexture)
			neon.color, neon.intensity,
			m_camPos, m_fogColor, GetDrawFogDensity());
		if (!result)
		{
			return false;
		}
	}

	// 블렌드 상태도 마지막에 설정한 그대로 남는다 → 반드시 끄기 (안 끄면 톤맵 패스까지 더해짐)
	m_Direct3D->DisableAdditiveBlending();

	// 전체 화면 삼각형 패스들(블룸, 톤맵)은 가림 판단이 필요 없으므로 깊이 버퍼를 끕니다.
	m_Direct3D->TurnZBufferOff();

	const bool kUseFogCards = true;
	if (kUseFogCards && m_fogMode != FogMode::Volume && m_fogMode != FogMode::Froxel)
	{
		// ===== 안개 카드 (C-2a): 한 장 =====
		m_Direct3D->EnableAlphaBlending();      // 화면 = 카드색 × a + 뒤 색 × (1 − a)
		m_Direct3D->TurnZBufferReadOnly();      // 벽에는 가려지고, 깊이는 안 쓴다
		m_SceneRT->SetRenderTargetReadOnlyDepth(m_Direct3D->GetDeviceContext());   // 깊이를 셰이더에서 읽는 동안 출력 쪽은 읽기 전용으로

		m_RainQuad->Render(m_Direct3D->GetDeviceContext());   // square.txt 사각형을 같이 쓴다

		m_FogCard->Render(m_Direct3D->GetDeviceContext());    // 1번 슬롯: 카드마다 위치·seed·크기

		result = m_FogCardShader->Render(m_Direct3D->GetDeviceContext(),
			m_RainQuad->GetIndexCount(), m_FogCard->GetCount(),
			viewMatrix, projectionMatrix,
			m_camPos,
			XMFLOAT3(0.30f, 0.36f, 0.48f),      // 카드 색
			0.18f,                              // 가장 진한 곳의 불투명도
			2.0f,                               // fadeDistance: 2 m 남았을 때부터 흐려진다
			SCREEN_NEAR, SCREEN_DEPTH,			// near 0.3, far 1000
			m_rippleTime,						// 프레임 흐른 초를 더하고 있어서 그대로 빌려씀
			m_SceneRT->GetDepthSRV());          // 장면 깊이 (C-1)

		// 성공하든 실패하든 상태는 되돌린다
		m_Direct3D->TurnZBufferOff();
		m_Direct3D->DisableAlphaBlending();
		m_SceneRT->SetRenderTarget(m_Direct3D->GetDeviceContext());   // 원래 깊이 뷰로 되돌린다
		if (!result)
		{
			return false;
		}
	}

	if (m_fogMode == FogMode::Volume || m_fogMode == FogMode::Froxel)
	{
		// ===== 안개 상자 (D-3): 컴퓨트 셰이더로 채운다. 레이 마칭 모드면 건너뛴다 =====
		ID3D11ShaderResourceView* froxelSRV = nullptr;
		if (m_fogMode == FogMode::Froxel)
		{
			result = m_FroxelFog->Compute(
				m_Direct3D->GetDeviceContext(),
				viewMatrix, projectionMatrix,
				m_camPos, 40.0f,
				m_fogColor, m_fogDensity, 0.25f);
			if (!result)
			{
				return false;
			}
			froxelSRV = m_FroxelFog->GetSRV();
		}

		// ===== 볼류메트릭 안개: 레이 마칭(D-2) 또는 안개 상자 읽기(D-3) =====
		m_Direct3D->GetDeviceContext()->PSSetShaderResources(1, 1, &froxelSRV);
		// ===== 픽셀마다 시선을 따라 걸으며 빛을 줍는다 =====
		m_Direct3D->EnableAlphaBlending();      // 화면 = 안개 빛 + 뒤 색 × 남은 비율
		m_SceneRT->SetRenderTargetReadOnlyDepth(m_Direct3D->GetDeviceContext());   // 깊이를 셰이더에서 읽는 동안 출력 쪽은 읽기 전용으로

		result = m_VolumetricFogShader->Render(m_Direct3D->GetDeviceContext(),
			viewMatrix, projectionMatrix, m_camPos,
			m_fogColor, m_fogDensity,
			0.25f,                               // scatter: 네온 빛을 얼마나 받을까 (0.4는 어두운 곳까지 뿌옇게 떠서 낮췄다)
			40.0f,                              // maxDistance: 앞으로 최대 40 m까지 걷는다
			SCREEN_NEAR, SCREEN_DEPTH,          // near 0.3, far 1000
			m_SceneRT->GetDepthSRV(),           // 장면 깊이
			froxelSRV);                         // 안개 상자 (nullptr이면 레이 마칭)

		ID3D11ShaderResourceView* nullFroxelSRV = nullptr;
		m_Direct3D->GetDeviceContext()->PSSetShaderResources(1, 1, &nullFroxelSRV);   // t1 비우기

		// 성공하든 실패하든 상태는 되돌린다
		m_Direct3D->DisableAlphaBlending();
		m_SceneRT->SetRenderTarget(m_Direct3D->GetDeviceContext());   // 원래 깊이 뷰로 되돌린다
		if (!result)
		{
			return false;
		}
	}

	// ===== 비 그려보기 =====
	m_Direct3D->EnableAdditiveBlending();
	m_Direct3D->TurnZBufferReadOnly();

	m_RainQuad->Render(m_Direct3D->GetDeviceContext());

	if (kUseInstancing)
	{
		UINT stride = sizeof(XMFLOAT3);   // 빗줄기 하나 = 12바이트
		UINT offset = 0;
		m_Rain->Render(m_Direct3D->GetDeviceContext());   // 벨트 1

		result = m_RainInstancedShader->Render(m_Direct3D->GetDeviceContext(),
			m_RainQuad->GetIndexCount(), (int)m_Rain->GetCount(),
			XMMatrixIdentity(), viewMatrix, projectionMatrix,
			m_RainQuad->GetTexture(), XMFLOAT3(0.6f, 0.7f, 1.0f), 1.0f,
			m_camPos, XMFLOAT2(0.002f, 0.3f),
			m_Rain->GetFallOffset(), m_Rain->GetBoxSize(),
			(m_fogMode == FogMode::Off) ? 0.0f : m_fogDensity);
		if (!result)
		{
			m_Direct3D->TurnZBufferOff();          // 실패해도 상태는 되돌려 둔다 (블룸 3-A와 같은 방식)
			m_Direct3D->DisableAdditiveBlending();
			return false;
		}
	}
	else
	{

		for (const XMFLOAT3& pos : m_Rain->GetPositions())
		{
			// 빌보드: 사각형 앞면(−Z)이 카메라를 보도록 Y축으로만 돌린다 (33장)
			float angle = atan2f(pos.x - m_camPos.x, pos.z - m_camPos.z);   // 라디안

			XMMATRIX scaleMatrix = XMMatrixScaling(0.02f, 0.3f, 1.0f);   // 2×2 사각형 → 폭 4cm, 길이 60cm (확인용으로 굵게)
			XMMATRIX rotationMatrix = XMMatrixRotationY(angle);           // atan2 결과가 라디안이라 XMConvertToRadians 필요 없음
			XMMATRIX moveMatrix = XMMatrixTranslation(pos.x, pos.y, pos.z);
			worldMatrix = scaleMatrix * rotationMatrix * moveMatrix;      // S × R × T (네온과 같은 순서)

			result = m_RainShader->Render(m_Direct3D->GetDeviceContext(),
				m_RainQuad->GetIndexCount(),
				worldMatrix, viewMatrix, projectionMatrix,
				m_RainQuad->GetTexture(),          // 지금은 셰이더가 안 씀 (7-5용)
				XMFLOAT3(0.6f, 0.7f, 1.0f), 1.0f); // 살짝 푸른 흰색, 세기 1
			if (!result)
			{
				m_Direct3D->TurnZBufferOff();          // 실패해도 상태는 되돌려 둔다 (블룸 3-A와 같은 방식)
				m_Direct3D->DisableAdditiveBlending();
				return false;
			}
		}
	}

	m_Direct3D->TurnZBufferOff();
	m_Direct3D->DisableAdditiveBlending();

	// ===== 블룸 (켰을 때만): 밝은 부분 추출 → 다운샘플 → 블러 =====
	// input = 톤맵 t1에 넘길 최종 블룸 결과. 블룸을 끄면 nullptr 그대로
	ID3D11ShaderResourceView* nullSRV = nullptr;
	ID3D11ShaderResourceView* input = nullptr;   // 첫 입력

	if (m_bloomEnabled)   // 끄면 Bright + 블러 패스를 통째로 건너뛴다 → 끔/켬의 FPS 차이 = 블룸의 진짜 비용
	{
		// ===== 블룸 1: 밝은 부분 추출 (두 방식 공통) =====
		// HDR 텍스처(1600x900) -> Bright(800x450). 출력과 뷰포트가 800x450으로 바뀐다
		m_BrightRT->SetRenderTarget(m_Direct3D->GetDeviceContext());
		result = m_BrightPassShader->Render(
			m_Direct3D->GetDeviceContext(),
			m_bloomThreshold, m_SceneRT->GetShaderResourceView());
		if (!result) return false;

		if (m_bloomUseChain)
		{
			// ===== 블룸 2-A: 다운샘플 체인 =====
			// Bright(800x450) → mip[0](400x225) → mip[1](200x112) → ... → mip[4](25x14)
			ID3D11ShaderResourceView* downSrc = m_BrightRT->GetShaderResourceView();
			XMFLOAT2 downTexel = m_bloomTexel;
			// 7번 키로 고른 다운샘플 셰이더 (둘 다 같은 클래스, 엔트리 이름만 다름)
			DownsampleShaderClass* downShader = m_bloomUse13Tap ? m_bloomDownShader13 : m_bloomDownShader;

			for (int i = 0; i < kBloomMipCount; i++)
			{
				m_bloomMips[i]->SetRenderTarget(m_Direct3D->GetDeviceContext());
				// 첫 단계(Bright → mip[0])만 Karis로: 튀는 픽셀은 해상도 높은 여기서 생긴다
				DownsampleShaderClass* shader = (i == 0 && m_bloomUseKaris) ? m_bloomDownShaderKaris : downShader;
				result = shader->Render(m_Direct3D->GetDeviceContext(), downTexel, downSrc);
				if (!result) return false;

				downSrc = m_bloomMips[i]->GetShaderResourceView();
				downTexel = m_bloomMipTexel[i];
			}

			// ===== 블룸 3-A: 업샘플 + 더하기 =====
			// mip[2] → mip[1] → mip[0] → Bright 순서로, 작은 레벨을 키워서 한 단계 큰 레벨에 "더한다"
			// 더하기는 OM 단계의 Additive 블렌드(ONE + ONE)가 한다 → 출력 RT는 Clear하면 안 됨
			m_Direct3D->EnableAdditiveBlending();

			for (int i = kBloomMipCount - 1; i >= 0; i--)
			{
				// 출력: 한 단계 큰 레벨. 맨 위(i == 0)의 한 단계 위는 Bright
				RenderTextureClass* upDst = (i > 0) ? m_bloomMips[i - 1] : m_BrightRT;
				upDst->SetRenderTarget(m_Direct3D->GetDeviceContext());

				// 입력: mip[i], texel도 입력(mip[i]) 기준
				result = m_bloomUpShader->Render(m_Direct3D->GetDeviceContext(),
					m_bloomMipTexel[i], m_bloomMips[i]->GetShaderResourceView());
				if (!result)
				{
					m_Direct3D->DisableAdditiveBlending();   // 실패해도 블렌드는 되돌려 둔다
					return false;
				}
			}

			// 블렌드 상태는 바꿀 때까지 남는다 → 반드시 끄기 (안 끄면 톤맵이 백버퍼에 더해짐)
			m_Direct3D->DisableAdditiveBlending();

			// 모든 레벨이 더해진 Bright가 최종 블룸 결과
			input = m_BrightRT->GetShaderResourceView();
		}
		else
		{
			// ===== 블룸 2-B: 가우시안 블러 (핑퐁) — 3-4 방식 그대로 =====
			input = m_BrightRT->GetShaderResourceView();

			for (int i = 0; i < m_bloomBlurCount; i++)
			{
				// 가로: input → A
				m_Direct3D->GetDeviceContext()->PSSetShaderResources(0, 1, &nullSRV);
				m_BlurRT_A->SetRenderTarget(m_Direct3D->GetDeviceContext());
				result = m_BlurShader->Render(m_Direct3D->GetDeviceContext(), XMFLOAT2(m_bloomTexel.x, 0.0f), input);
				if (!result) return false;

				// 세로: A → B
				m_Direct3D->GetDeviceContext()->PSSetShaderResources(0, 1, &nullSRV);
				m_BlurRT_B->SetRenderTarget(m_Direct3D->GetDeviceContext());
				result = m_BlurShader->Render(m_Direct3D->GetDeviceContext(), XMFLOAT2(0.0f, m_bloomTexel.y), m_BlurRT_A->GetShaderResourceView());
				if (!result) return false;

				input = m_BlurRT_B->GetShaderResourceView();
			}
		}
	}

	// ===== 전체 화면 패스: HDR 텍스처 → 백버퍼 =====
	// 그릴 곳을 다시 백버퍼로 되돌리고 뷰포트도 화면 크기로 되돌립니다.
	m_Direct3D->SetBackBufferRenderTarget();
	m_Direct3D->ResetViewport();

	// Tone map the rendered scene.
	result = m_ToneMapShader->Render(
		m_Direct3D->GetDeviceContext(),
		m_exposure,
		m_toneMapEnabled,
		m_gammaEnabled,
		m_SceneRT->GetShaderResourceView(), // t0: 장면 (1600×900)
		input, // t1: 블룸 결과 (800×450)
		m_bloomEnabled ? (m_bloomUseChain ? m_bloomStrengthChain : m_bloomStrength) : 0.0f, // 블룸 세기: 끄면 0
		m_gradeEnabled ? m_blackPoint : 0.0f,    // 검은 점: 색감 조정을 끄면 0
		m_gradeEnabled ? m_contrast : 1.0f,      // 대비: 색감 조정을 끄면 1
		m_gradeEnabled ? m_saturation : 1.0f);   // 채도: 색감 조정을 끄면 1
	if (!result)
	{
		return false;
	}

	m_Direct3D->GetWorldMatrix(worldMatrix);    // 빌보드 행렬 → 단위 행렬로 되돌리기
	m_Direct3D->GetOrthoMatrix(orthoMatrix);

	m_Direct3D->EnableAlphaBlending();

	m_Text->Render(m_Direct3D->GetDeviceContext());
	result = m_FontShader->Render(m_Direct3D->GetDeviceContext(), m_Text->GetIndexCount(),
		worldMatrix, m_baseViewMatrix, orthoMatrix,
		m_Font->GetTexture(), m_Text->GetPixelColor());
	if (!result)
	{
		return false;
	}

	// FPS 글자: Exposure와 똑같이 그리고, 글자 객체만 m_FpsText로 바꾼다
	m_FpsText->Render(m_Direct3D->GetDeviceContext());   // 이 글자의 정점/인덱스 버퍼를 파이프라인에 꽂고
	result = m_FontShader->Render(m_Direct3D->GetDeviceContext(), m_FpsText->GetIndexCount(),
		worldMatrix, m_baseViewMatrix, orthoMatrix,
		m_Font->GetTexture(), m_FpsText->GetPixelColor());   // 폰트 텍스처는 같이 쓰고, 색은 이 글자의 색
	if (!result)
	{
		return false;
	}
	// 블룸 상태 글자
	m_BloomText->Render(m_Direct3D->GetDeviceContext());
	result = m_FontShader->Render(m_Direct3D->GetDeviceContext(), m_BloomText->GetIndexCount(),
		worldMatrix, m_baseViewMatrix, orthoMatrix,
		m_Font->GetTexture(), m_BloomText->GetPixelColor());
	if (!result)
	{
		return false;
	}
	// 안개 상태 글자
	m_FogText->Render(m_Direct3D->GetDeviceContext());
	result = m_FontShader->Render(m_Direct3D->GetDeviceContext(), m_FogText->GetIndexCount(),
		worldMatrix, m_baseViewMatrix, orthoMatrix,
		m_Font->GetTexture(), m_FogText->GetPixelColor());
	if (!result)
	{
		return false;
	}

	m_Direct3D->DisableAlphaBlending();  // 텍스트용으로 켠 블렌딩을 되돌림
	m_Direct3D->TurnZBufferOn();

	// Present the rendered scene to the screen.
	m_Direct3D->EndScene();

	return true;
}