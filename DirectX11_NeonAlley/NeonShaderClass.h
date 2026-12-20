#pragma once

#ifndef _NEONSHADERCLASS_H_
#define _NEONSHADERCLASS_H_


//////////////
// INCLUDES //
//////////////
#include <d3d11.h>
#include <d3dcompiler.h>
#include <directxmath.h>
#include <fstream>
using namespace DirectX;
using namespace std;

class NeonShaderClass
{
	// 셰이더에 전달될 행렬 데이터를 위한 구조체입니다.
	struct MatrixBufferType
	{
		XMMATRIX world;      // 월드 행렬
		XMMATRIX view;       // 뷰 행렬
		XMMATRIX projection; // 투영 행렬
	};

	// Texture.hlsl의 cbuffer UvBuffer와 같은 모양 (8 + 8 = 16바이트)
	struct NeonBuffer
	{
		XMFLOAT3 neonColor;   // 네온 색상 (r, g, b)
		float intensity;      // 네온 강도
	};

	struct FogBufferType
	{
		XMFLOAT3 cameraPos;
		float fogDensity;
		XMFLOAT3 fogColor;
		float fogPadding;
	};

public:
	NeonShaderClass();
	NeonShaderClass(const NeonShaderClass&);
	~NeonShaderClass();
	bool Initialize(ID3D11Device*, HWND);
	void Shutdown();
	bool Render(ID3D11DeviceContext*, int,
		XMMATRIX, XMMATRIX, XMMATRIX,
		ID3D11ShaderResourceView*, XMFLOAT3, float,
		XMFLOAT3, XMFLOAT3, float);

private:
	bool InitializeShader(ID3D11Device*, HWND, WCHAR*, WCHAR*);
	void ShutdownShader();
	void OutputShaderErrorMessage(ID3D10Blob*, HWND, WCHAR*);
	bool SetShaderParameters(
		ID3D11DeviceContext*,
		XMMATRIX, XMMATRIX, XMMATRIX,
		ID3D11ShaderResourceView*, XMFLOAT3, float,
		XMFLOAT3, XMFLOAT3, float);
	void RenderShader(ID3D11DeviceContext*, int);
	
private:
	ID3D11VertexShader* m_vertexShader;
	ID3D11PixelShader* m_pixelShader;
	ID3D11InputLayout* m_layout;
	ID3D11Buffer* m_matrixBuffer;
	ID3D11Buffer* m_neonBuffer;
	ID3D11Buffer* m_fogBuffer;

	// 샘플러 상태 포인터를 위한 새로운 private 변수입니다.
	// 이 포인터는 텍스처 셰이더와 상호 작용하는 데 사용됩니다.
	ID3D11SamplerState* m_sampleState;
	
};

#endif