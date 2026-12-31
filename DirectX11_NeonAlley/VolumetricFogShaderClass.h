#pragma once
#ifndef _VOLUMETRICFOGSHADERCLASS_H_
#define _VOLUMETRICFOGSHADERCLASS_H_

#include <d3d11.h>
#include <d3dcompiler.h>
#include <directxmath.h>
#include <fstream>
using namespace DirectX;
using namespace std;

// 볼류메트릭 안개 (D-2): 화면 전체에 레이 마칭 셰이더를 한 번 그린다
class VolumetricFogShaderClass
{
	// VolumetricFog.hlsl의 cbuffer VolumetricFogBuffer(b1)와 같은 모양
	struct VolumetricFogBufferType
	{
		XMFLOAT3 cameraPos;   // 눈의 위치
		float density;        // 안개 짙기 σ

		XMFLOAT3 fogColor;    // 네온 빛이 없는 곳의 안개 색
		float scatter;        // 네온 빛을 얼마나 받을까

		XMFLOAT3 camRight;    // 카메라의 오른쪽
		float tanHalfFov;     // 맨 위 픽셀의 기울기

		XMFLOAT3 camUp;       // 카메라의 위
		float aspect;         // 화면 가로 / 세로

		XMFLOAT3 camForward;  // 카메라의 앞
		float maxDistance;    // 앞으로 최대 몇 m까지 걸을까

		float nearZ;          // 카메라 near
		float farZ;           // 카메라 far
		XMFLOAT2 padding0;
	};
	static_assert(sizeof(VolumetricFogBufferType) == 96, "VolumetricFogBufferType must be 96 bytes");

public:
	VolumetricFogShaderClass();
	VolumetricFogShaderClass(const VolumetricFogShaderClass&);
	~VolumetricFogShaderClass();

	bool Initialize(ID3D11Device*, HWND);
	void Shutdown();
	bool Render(ID3D11DeviceContext* deviceContext,
		XMMATRIX viewMatrix, XMMATRIX projectionMatrix, XMFLOAT3 cameraPos,
		XMFLOAT3 fogColor, float density, float scatter, float maxDistance,
		float nearZ, float farZ, ID3D11ShaderResourceView* depthSRV,
		ID3D11ShaderResourceView* froxelSRV);   // nullptr이면 레이 마칭, 있으면 안개 상자를 읽는다

private:
	bool InitializeShader(ID3D11Device*, HWND, const WCHAR*);
	void ShutdownShader();
	void OutputShaderErrorMessage(ID3D10Blob*, HWND, const WCHAR*);
	bool SetShaderParameters(ID3D11DeviceContext* deviceContext,
		XMMATRIX viewMatrix, XMMATRIX projectionMatrix, XMFLOAT3 cameraPos,
		XMFLOAT3 fogColor, float density, float scatter, float maxDistance,
		float nearZ, float farZ, ID3D11ShaderResourceView* depthSRV);
	void RenderShader(ID3D11DeviceContext*, ID3D11ShaderResourceView*);

private:
	ID3D11VertexShader* m_vertexShader;
	ID3D11PixelShader* m_pixelShader;
	ID3D11PixelShader* m_froxelPixelShader;   // 안개 상자 읽기
	ID3D11SamplerState* m_linearSampler;
	ID3D11Buffer* m_fogBuffer;
};

#endif