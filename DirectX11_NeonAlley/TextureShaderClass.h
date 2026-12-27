#pragma once
////////////////////////////////////////////////////////////////////////////////
// Filename: textureshaderclass.h
////////////////////////////////////////////////////////////////////////////////
#ifndef _TEXTURESHADERCLASS_H_
#define _TEXTURESHADERCLASS_H_


//////////////
// INCLUDES //
//////////////
#include <d3d11.h>
#include <d3dcompiler.h>
#include <directxmath.h>
#include <fstream>
using namespace DirectX;
using namespace std;


////////////////////////////////////////////////////////////////////////////////
// Class name: TextureShaderClass
////////////////////////////////////////////////////////////////////////////////

static const int MAX_LIGHTS = 32;
static const int MAX_SHADOWS = 32;   // Floor.hlsl, Texture.hlsl의 MAX_SHADOWS와 같아야 한다

class TextureShaderClass
{
public:
	// 외부에서 사용할 수 있는 점광원 구조체입니다.
	struct PointLight
	{
		XMFLOAT3 position;
		float range;
		XMFLOAT3 color;
		float intensity;

		XMFLOAT3 halfExtent; // 중심에서 한쪽 끝까지의 벡터
		float padding;       // 16바이트 정렬을 위한 패딩
	};

	// 접촉 그림자 하나 (물건을 위에서 본 네모). 16 x 2 = 32바이트
	struct ShadowBox
	{
		XMFLOAT3 position;   // 물건이 바닥에 닿는 자리
		float    fade;       // 그림자가 사라지는 폭 (m)
		XMFLOAT2 halfSize;   // 절반 크기 (옆, 앞뒤)
		float    angleSin;   // 물건 각도의 sin, cos. 픽셀마다 구하지 않게 미리 구해 둔다
		float    angleCos;
	};

private:
	// 셰이더에 전달될 행렬 데이터를 위한 구조체입니다.
	struct MatrixBufferType
	{
		XMMATRIX world;      // 월드 행렬
		XMMATRIX view;       // 뷰 행렬
		XMMATRIX projection; // 투영 행렬
	};

	// Texture.hlsl의 cbuffer UvBuffer와 같은 모양 (8 + 8 = 16바이트)
	struct UvBufferType
	{
		XMFLOAT2 uvTiling;   // 텍스처 반복 횟수 (u, v)
		XMFLOAT2 padding;    // 16바이트를 맞추기 위한 자리
	};

	struct LightBufferType
	{
		XMFLOAT3	ambientColor;   // 주변광 색상
		int			lightCount;
		PointLight	pointLights[MAX_LIGHTS]; // 최대 32개의 점광원
	};
	static_assert(sizeof(LightBufferType) % 16 == 0, "상수 버퍼는 16바이트 배수여야 한다");

	struct ShadowBufferType
	{
		int       shadowCount;
		XMFLOAT3  padding;                 // 배열이 16바이트 자리에서 시작하게
		ShadowBox shadows[MAX_SHADOWS];
	};
	static_assert(sizeof(ShadowBufferType) % 16 == 0, "상수 버퍼는 16바이트 배수여야 한다");

	struct FogBufferType
	{
		XMFLOAT3 cameraPos;
		float fogDensity;
		XMFLOAT3 fogColor;
		float emissive;
	};
	static_assert(sizeof(FogBufferType) % 16 == 0, "상수 버퍼는 16바이트 배수여야 한다");

public:
	// 생성자, 복사 생성자, 소멸자
	TextureShaderClass();
	TextureShaderClass(const TextureShaderClass&);
	~TextureShaderClass();

	// 셰이더를 초기화하는 함수
	bool Initialize(ID3D11Device*, HWND);
	// 셰이더 관련 리소스를 해제하는 함수
	void Shutdown();
	// 모델의 텍스처를 렌더링하는 함수
	bool Render(
		ID3D11DeviceContext*, int,
		XMMATRIX, XMMATRIX, XMMATRIX,
		ID3D11ShaderResourceView*, XMFLOAT2,
		XMFLOAT3, float, XMFLOAT3,
		unsigned int startIndex = 0, float emissive = 0.0,
		ID3D11ShaderResourceView* normalMap = nullptr);

	bool SetLights(ID3D11DeviceContext*, XMFLOAT3 ambient, const PointLight* lights, int count);
	bool SetShadows(ID3D11DeviceContext*, const ShadowBox* shadows, int count);
private:
	// 셰이더 파일을 초기화하는 함수
	bool InitializeShader(ID3D11Device*, HWND, WCHAR*, WCHAR*);
	// 셰이더를 종료하는 함수
	void ShutdownShader();
	// 셰이더 컴파일 오류 메시지를 출력하는 함수
	void OutputShaderErrorMessage(ID3D10Blob*, HWND, WCHAR*);

	// 셰이더에 매개변수를 설정하는 함수
	bool SetShaderParameters(
		ID3D11DeviceContext*,
		XMMATRIX, XMMATRIX, XMMATRIX,
		ID3D11ShaderResourceView*, XMFLOAT2,
		XMFLOAT3, float, XMFLOAT3, float,
		ID3D11ShaderResourceView*);
	// 셰이더를 사용하여 렌더링하는 함수
	void RenderShader(ID3D11DeviceContext* deviceContext, int indexCount, unsigned int startIndex);

private:
	// 셰이더 객체에 대한 포인터들
	ID3D11VertexShader* m_vertexShader;
	ID3D11PixelShader* m_pixelShader;
	ID3D11InputLayout* m_layout;
	ID3D11Buffer* m_matrixBuffer;
	ID3D11Buffer* m_uvBuffer;
	ID3D11Buffer* m_lightBuffer;
	ID3D11Buffer* m_shadowBuffer;
	ID3D11Buffer* m_fogBuffer;

	// 샘플러 상태 포인터를 위한 새로운 private 변수입니다.
	// 이 포인터는 텍스처 셰이더와 상호 작용하는 데 사용됩니다.
	ID3D11SamplerState* m_sampleState;
};
#endif