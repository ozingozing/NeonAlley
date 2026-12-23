#pragma once
#ifndef  _FOGCARDSHADERCLASS_H_
#define  _FOGCARDSHADERCLASS_H_

//////////////
// INCLUDES //
//////////////
#include <d3d11.h>
#include <d3dcompiler.h>
#include <directxmath.h>
#include <fstream>
using namespace DirectX;
using namespace std;

class FogCardShaderClass
{
	// FogCard.hlsl의 cbuffer MatrixBuffer(b0)와 같은 모양
	struct MatrixBufferType
	{
		XMMATRIX world;      // 월드 행렬 (셰이더가 아직 안 씀)
		XMMATRIX view;       // 뷰 행렬
		XMMATRIX projection; // 투영 행렬
	};

	// FogCard.hlsl의 cbuffer FogCardBuffer(b1)와 같은 모양 (16 × 4 = 64바이트)
	struct FogCardBufferType
	{
		XMFLOAT3 cameraPos;  // 카메라 위치
		float opacity;       // 가장 진한 곳의 불투명도
		
		XMFLOAT3 cardPos;    // 카드 중심
		float fadeDistance;  // 뒤 물체까지 몇 m 남았을 때부터 흐려질지
		
		XMFLOAT3 cardColor;  // 카드 색
		float time;
		
		XMFLOAT2 cardSize;   // 반폭, 반높이 (m)
		float nearZ;         // 카메라 near
		float farZ;          // 카메라 far
	};
	static_assert(sizeof(FogCardBufferType) == 64, "FogCardBufferType must be 64 bytes");

public:
	FogCardShaderClass();
	FogCardShaderClass(const FogCardShaderClass&);
	~FogCardShaderClass();
	bool Initialize(ID3D11Device*, HWND);
	void Shutdown();
	// 인덱스 수, 뷰, 투영, 카메라 위치, 카드 위치, 카드 반크기, 카드 색, 불투명도,
	// fadeDistance, near, far, 장면 깊이 SRV
	bool Render(ID3D11DeviceContext*, int, XMMATRIX, XMMATRIX, XMFLOAT3, XMFLOAT3, XMFLOAT2, XMFLOAT3, float,
		float, float, float, float, ID3D11ShaderResourceView*);
private:
	bool InitializeShader(ID3D11Device*, HWND, WCHAR*, WCHAR*);
	void ShutdownShader();
	void OutputShaderErrorMessage(ID3D10Blob*, HWND, WCHAR*);
	bool SetShaderParameters(ID3D11DeviceContext*, XMMATRIX, XMMATRIX, XMFLOAT3, XMFLOAT3, XMFLOAT2, XMFLOAT3, float,
		float, float, float, float, ID3D11ShaderResourceView*);
	void RenderShader(ID3D11DeviceContext*, int);

private:
	ID3D11VertexShader* m_vertexShader;
	ID3D11PixelShader* m_pixelShader;
	ID3D11InputLayout* m_layout;
	ID3D11Buffer* m_matrixBuffer;
	ID3D11Buffer* m_fogCardBuffer;
};

#endif