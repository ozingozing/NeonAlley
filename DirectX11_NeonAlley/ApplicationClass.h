#pragma once
////////////////////////////////////////////////////////////////////////////////
// Filename: applicationclass.h
////////////////////////////////////////////////////////////////////////////////
#ifndef _APPLICATIONCLASS_H_
#define _APPLICATIONCLASS_H_

// ===== 실험용 키 스위치 =====
// 1: 블룸 실험 키(5 블러 횟수, 6 체인/블러, 7 4탭/13탭, 8 Karis)와 반사 세기 키(9 줄이기, 0 늘리기)가 켜지고,
//    화면의 Bloom 글자에 모드(Chain D4 등)와 반사 세기(R)가 함께 나온다.
// 0: 포트폴리오 화면용. 위 키가 빠지고 글자는 "Bloom ON S 0.80 T 1.50"만 나온다. 값은 아래 기본값으로 고정.
// 블로그 #20, #21의 블룸 실험을 다시 하거나 4-3에서 반사 세기를 정할 때 1로 바꿔서 빌드한다.
#define NEONALLEY_DEBUG_KEYS 0

///////////////////////
// MY CLASS INCLUDES //
///////////////////////
#include <chrono>
#include "D3DClass.h"
#include "InputClass.h"
#include "CameraClass.h"
#include "ToneMapShaderClass.h"
#include "ModelClass.h"
#include "TextureShaderClass.h"
#include "RenderTextureClass.h"
#include "PositionClass.h"
#include "TimerClass.h"
#include "FpsClass.h"
#include "FontClass.h"
#include "FontShaderClass.h"
#include "TextClass.h"
#include "NeonShaderClass.h"
#include "BrightPassShaderClass.h"

#include <vector>
#include "BlurShaderClass.h"
#include "DownsampleShaderClass.h"
#include "UpsampleShaderClass.h"
#include "FloorShaderClass.h"
#include "RainShaderClass.h"
#include "RainInstancedShaderClass.h"
#include "RainClass.h"
#include "FogCardShaderClass.h"
#include "FogCardClass.h"

/////////////
// GLOBALS //
/////////////
const bool FULL_SCREEN = false;
const bool VSYNC_ENABLED = true;
const float SCREEN_DEPTH = 1000.0f;
const float SCREEN_NEAR = 0.3f;

// ===== 장면 설정: 색 팔레트 =====
// 분위기를 바꿀 땐 여기만 고친다
namespace
{
	const XMFLOAT3 kAmbientNight(0.03f, 0.03f, 0.05f);   // 밤 주변광 (살짝 푸르게)

	const XMFLOAT3 kNeonPink(1.0f, 0.2f, 0.6f);
	const XMFLOAT3 kNeonCyan(0.2f, 0.8f, 1.0f);
	const XMFLOAT3 kNeonOrange(1.0f, 0.45f, 0.1f);

	// ===== 점광원 =====
	// 네온마다 골목 쪽으로 40cm 띄운 점광원 (오른쪽 벽은 x가 +)
	//   위치                               반경   색             세기
	const TextureShaderClass::PointLight kLights[] =
	{
		{ XMFLOAT3(-2.5f, 3.0f, -3.25f),	8.0f, kNeonPink,	8.0f, XMFLOAT3(0.0f, 0.0f, 1.75f), 0.0f },   // B
		{ XMFLOAT3(-2.5f, 4.0f, 9.0f),		8.0f, kNeonCyan,	8.0f, XMFLOAT3(0.0f, 0.0f, 2.0f), 0.0f },   // D
		{ XMFLOAT3(2.5f, 3.5f, -8.0f),		8.0f, kNeonCyan,	8.0f, XMFLOAT3(0.0f, 0.0f, 3.0f), 0.0f },   // E
		{ XMFLOAT3(2.5f, 5.0f, 7.5f),		8.0f, kNeonPink,	8.0f, XMFLOAT3(0.0f, 0.0f, 3.5f), 0.0f },   // G
		{ XMFLOAT3(2.2f, 3.2f, -1.5f),		8.0f, kNeonOrange,	8.0f, XMFLOAT3(0.0f, 0.0f, 0.0f), 0.0f },   // F 간판
	};
	const int kLightCount = sizeof(kLights) / sizeof(kLights[0]);   // 줄을 추가하면 개수가 자동으로 맞는다
}


////////////////////////////////////////////////////////////////////////////////
// Class name: ApplicationClass
////////////////////////////////////////////////////////////////////////////////
class ApplicationClass
{
public:
	// 장면에 놓을 물체 하나. 모양(model)은 공유하고, 놓는 방법만 각자 가진다
	struct SceneObject
	{
		ModelClass* model;     // 어떤 모양을 그릴지 (여러 오브젝트가 같은 모델을 가리켜도 됨)
		XMFLOAT3    position;  // 놓을 위치
		XMFLOAT3    scale;     // 크기 (Cube.txt는 -1~1이라 "원하는 크기의 절반"을 넣는다)
		float       rotationY; // Y축 회전, 도(degree) 단위
		XMFLOAT2    uvTiling;  // UV 반복 횟수
	};

	// 네온 하나. 모델은 항상 m_Cube라서 넣지 않고, 대신 색과 밝기를 가진다
	struct NeonObject
	{
		XMFLOAT3 position;   // 중심
		XMFLOAT3 scale;      // 절반 크기
		float    rotationY;  // 도 단위 (나중에 비스듬한 간판용)
		XMFLOAT3 color;      // 0~1 선형 색 (코드에 쓰는 숫자라 디코드 안 함)
		float    intensity;  // 밝기 배율. 1보다 크면 HDR 텍스처에 1을 넘는 값이 들어간다
		ID3D11ShaderResourceView* mask; // 네온 모양 마스크 텍스처 (튜브, 간판 등)
	};

	// 키프레임 하나
	struct CamKey { float t; XMFLOAT3 pos; float yaw; float pitch; };

public:
	ApplicationClass();
	ApplicationClass(const ApplicationClass&);
	~ApplicationClass();

	// 카메라 워크
	void SampleCamPath(float t, XMFLOAT3& pos, float& yaw, float& pitch);

	bool Initialize(int, int, HWND);
	void Shutdown();
	bool Frame(InputClass*);

	bool RenderReflectionToTexture();

private:
	bool IsKeyDown(unsigned char key);
	bool Render();
	void UpdateCamera(InputClass* Input);

private:
	XMFLOAT3 m_camPos;
	float m_yaw, m_pitch;     // 도(degree) 단위

private:
	/////// 기본 ///////
	D3DClass* m_Direct3D;
	CameraClass* m_Camera;
	TimerClass* m_Timer;
	FpsClass* m_Fps;

	//////// 카메라 워크 ////////
	bool  m_camPathPlaying = false;   // P로 켜고 끔. 켜져 있으면 kCamPath가 카메라를 움직인다
	float m_camPathTime = 0.0f;       // 재생 시작 후 흐른 초
	bool  m_prevCamPathKey = false;   // P키 "누른 순간" 판단용

	/////// HDR · 톤매핑 ///////
	RenderTextureClass* m_SceneRT;
	ToneMapShaderClass* m_ToneMapShader;

	/////// Exposure · 톤매핑/감마 토글 ///////
	char  m_exposureText[32];
	float m_lastExposure;      // 값이 바뀌었는지 확인용
	float m_exposure;
	bool  m_toneMapEnabled = true;    // 톤매핑 켜짐 여부 (시작은 켠 상태)
	bool  m_prevToggleKey = false;   // 이전 프레임에 T가 눌려 있었는지
	bool  m_gammaEnabled = true;      // 감마 보정 켜짐 여부 (시작은 켠 상태)
	bool  m_prevGammaKey = false;    // 이전 프레임에 G가 눌려 있었는지

	/////// 장면: 건물·바닥 ///////
	TextureShaderClass* m_TextureShader;
	ModelClass* m_Cube;
	ModelClass* m_BrickCube;   // 벽돌을 입힌 상자 (건물 벽)
	ModelClass* m_FloorCube;   // 아스팔트를 입힌 바닥
	static const int kBuildingCount = 7;
	ModelClass* m_Buildings[kBuildingCount];   // 건물 앞면 A~G
	enum PropType { PROP_TRASHBAG, PROP_BARREL_GREEN, PROP_BARREL_GREY, PROP_AIRCON, PROP_AIRCON_RUSTED, PROP_COUNT };
	ModelClass* m_Props[PROP_COUNT];
	std::vector<SceneObject> m_sceneObjects;   // 골목에 놓을 물체 목록
	TextureClass* m_flatNormal;            // 평평한 노멀 (1x1 연보라). 노멀맵이 없거나 껐을 때 쓴다
	bool m_normalMapEnabled = true;        // N 키로 켜고 끔
	bool m_prevNormalKey = false;

	/////// 네온 ///////
	NeonShaderClass* m_NeonShader;
	std::vector<NeonObject>  m_neonObjects;    // 네온 목록 (NeonShader로 따로 그림)
	TextureClass* m_neonTubeTexture;	// 네온 튜브 텍스처
	TextureClass* m_neonSignTexture;	// 네온 간판 텍스처

	/////// 반사 · 젖은 바닥 (FloorShader, 웅덩이, 바람 물결) ///////
	FloorShaderClass* m_FloorShader;
	RenderTextureClass* m_ReflectionRT;
	float m_reflectionStrength = 0.7;   // 웅덩이(puddle_mask 흰색)에 더하는 반사의 세기, 마른 곳은 0 (Floor.hlsl b3 reflectionStrength). 9/0 키는 NEONALLEY_DEBUG_KEYS가 1일 때만
	TextureClass* m_puddleMask;
	TextureClass* m_rippleNormal;
	float m_rippleTime = 0;
	float m_rippleScale = 0.03f;

	/////// 블룸 (공통 설정 + 가우시안 핑퐁) ///////
	BrightPassShaderClass* m_BrightPassShader;
	RenderTextureClass* m_BrightRT;
	RenderTextureClass* m_BlurRT_A, * m_BlurRT_B;
	BlurShaderClass* m_BlurShader;
	float m_bloomThreshold = 1.5f;
	int m_bloomBlurCount = 3;
	XMFLOAT2 m_bloomTexel;   // 블룸 텍스처(절반 크기) 한 칸의 UV 크기 = (1/가로, 1/세로)
	bool m_bloomEnabled = true;
	bool m_prevBloomKey = false;
	float m_bloomStrength = 3.0f;

	/////// 블룸 - 다운/업 체인 ///////
	bool  m_bloomUseChain = true;        // true: 다운/업 체인, false: 가우시안 핑퐁
	float m_bloomStrengthChain = 0.8f;   // 체인 방식의 세기 (레벨 4개를 더해 총 밝기가 약 4배라 블러보다 작게)
	bool  m_prevChainKey = false;        // 6번 키 "누른 순간" 판단용
	static const int kBloomMipCount = 4;   // 블룸 다운체인 단계 수

	bool m_bloomUse13Tap = true;   // false: 4탭 다운샘플, true: 13탭 다운샘플
	bool m_prevTapKey = false;      // 7번 키 "누른 순간" 판단용
	bool m_bloomUseKaris = false;   // true: 첫 다운샘플만 Karis 평균 (반딧불 억제)
	bool m_prevKarisKey = false;    // 8번 키 "누른 순간" 판단용

	RenderTextureClass* m_bloomMips[kBloomMipCount];   // 다운체인용 렌더타겟
	XMFLOAT2 m_bloomMipTexel[kBloomMipCount];          // 레벨마다 한 칸의 UV 크기 (1/w, 1/h)
	DownsampleShaderClass* m_bloomDownShader;   // 다운샘플링용 셰이더
	DownsampleShaderClass* m_bloomDownShader13;
	DownsampleShaderClass* m_bloomDownShaderKaris;   // 같은 클래스, 엔트리만 Downsample13KarisPS
	UpsampleShaderClass* m_bloomUpShader;   // 업샘플링용 셰이더

	/////// 비 ///////
	RainShaderClass* m_RainShader;
	RainInstancedShaderClass* m_RainInstancedShader;
	ModelClass* m_RainQuad;
	RainClass* m_Rain;
	static const bool kUseInstancing = true;

	/////// 안개 ///////
	FogCardShaderClass* m_FogCardShader;
	FogCardClass* m_FogCard;
	XMFLOAT3 m_fogColor = XMFLOAT3(0.02f, 0.025f, 0.04f);
	float m_fogDensity = 0.075f;
	enum class FogMode { Off, Distance };   // 안개 그리는 방식. 나중에 Card(C), Volume(D)를 추가
	FogMode m_fogMode = FogMode::Distance;
	bool    m_prevFogKey = false;           // F키 "누른 순간" 판단용
	// 셰이더에 넘길 밀도: A 모드일 때만 m_fogDensity, OFF면 0 (T = e^0 = 1 → 안개 없음, 셰이더는 그대로)
	float GetDrawFogDensity() const { return (m_fogMode == FogMode::Distance) ? m_fogDensity : 0.0f; }
	char       m_fogText[32];              // "Fog OFF D 0.050" (15글자) + 여유
	TextClass* m_FogText;
	bool       m_fogTextDirty = true;      // 값이 바뀌었을 때만 글자를 다시 만든다 (처음엔 꼭 한 번)

	/////// 텍스트 렌더링용 객체들 ///////
	FontShaderClass* m_FontShader;
	FontClass* m_Font;
	TextClass* m_Text;
	XMMATRIX m_baseViewMatrix;    // 텍스트용 고정 뷰 행렬

	/////// FPS 글자 ///////
	char  m_fpsText[32];       // "FPS: 1234 (0.81ms)" 문자열을 담을 칸 (TextClass 최대 길이 32와 맞춤)
	int   m_lastFps;           // 지난번에 표시한 FPS. 바뀔 때만 글자를 다시 만들기 위해
	TextClass* m_FpsText;      // FPS 텍스트 객체

	/////// 블룸 상태 글자 (FPS 아래 줄) ///////
	char       m_bloomText[48];   // 가장 긴 글자 "Bloom OFF Chain D13K S 5.00 T 5.00 R 1.00" (41글자) + 여유
	TextClass* m_BloomText;
	bool       m_bloomTextDirty = true; // 값이 바뀌었을 때만 글자를 다시 만든다 (처음엔 꼭 한 번)
	bool       m_prevBlurKey = false;   // 5번 키 "누른 순간" 판단용
};
#endif