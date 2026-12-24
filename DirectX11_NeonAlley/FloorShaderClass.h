#pragma once
////////////////////////////////////////////////////////////////////////////////
// Filename: FloorShaderClass.h
////////////////////////////////////////////////////////////////////////////////
#ifndef _FLOORSHADERCLASS_H_
#define _FLOORSHADERCLASS_H_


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
// Class name: FloorShaderClass
////////////////////////////////////////////////////////////////////////////////

class FloorShaderClass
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

	struct ReflectionBufferType
	{
		XMMATRIX reflectionViewMatrix;   // 0~63
		float    reflectionStrength;     // 64~67
		float rippleTime;               // 68~71 물결 경과 시간(초)
		float rippleScale;              // 72~75 반사 UV를 미는 세기
		float padding;                  // 76~79 (16바이트 배수 맞추기)
	};

	struct FogBufferType
	{
		XMFLOAT3 cameraPos;
		float fogDensity;
		XMFLOAT3 fogColor;
		float fogPadding;
	};

public:
	// 생성자, 복사 생성자, 소멸자
	FloorShaderClass();
	FloorShaderClass(const FloorShaderClass&);
	~FloorShaderClass();

	// 셰이더를 초기화하는 함수
	bool Initialize(ID3D11Device*, HWND);
	// 셰이더 관련 리소스를 해제하는 함수
	void Shutdown();
	// 바닥을 그리는 함수 (바닥 텍스처 + 반사 텍스처)
	bool Render(ID3D11DeviceContext*, int,
		XMMATRIX, XMMATRIX, XMMATRIX,
		ID3D11ShaderResourceView*,
		XMFLOAT2,
		XMMATRIX, ID3D11ShaderResourceView*,
		ID3D11ShaderResourceView* ,
		ID3D11ShaderResourceView*,
		float, float, float,
		XMFLOAT3, float, XMFLOAT3,
		ID3D11ShaderResourceView* normalMap);
private:
	// 셰이더 파일을 초기화하는 함수
	bool InitializeShader(ID3D11Device*, HWND, WCHAR*, WCHAR*);
	// 셰이더를 종료하는 함수
	void ShutdownShader();
	// 셰이더 컴파일 오류 메시지를 출력하는 함수
	void OutputShaderErrorMessage(ID3D10Blob*, HWND, WCHAR*);

	// 셰이더에 매개변수를 설정하는 함수
	bool SetShaderParameters(ID3D11DeviceContext*,
		XMMATRIX, XMMATRIX, XMMATRIX,
		ID3D11ShaderResourceView*, XMFLOAT2,
		XMMATRIX, ID3D11ShaderResourceView*,
		ID3D11ShaderResourceView*,
		ID3D11ShaderResourceView*,
		float, float, float,
		XMFLOAT3, float, XMFLOAT3,
		ID3D11ShaderResourceView* normalMap);
	// 셰이더를 사용하여 렌더링하는 함수
	void RenderShader(ID3D11DeviceContext*, int);

private:
	// 셰이더 객체에 대한 포인터들
	ID3D11VertexShader* m_vertexShader;
	ID3D11PixelShader* m_pixelShader;
	ID3D11InputLayout* m_layout;
	ID3D11Buffer* m_matrixBuffer;
	ID3D11Buffer* m_uvBuffer;
	ID3D11Buffer* m_reflectionBuffer;
	ID3D11Buffer* m_fogBuffer;

	// 샘플러 상태 두 개
	// m_sampleState: 바닥 텍스처용 (Wrap, s0) / m_clampSampleState: 반사 텍스처용 (Clamp, s1)
	ID3D11SamplerState* m_sampleState;
	ID3D11SamplerState* m_clampSampleState;
};
#endif