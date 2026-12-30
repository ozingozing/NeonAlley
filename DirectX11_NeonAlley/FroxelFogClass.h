#pragma once
#ifndef _FROXELFOGCLASS_H_
#define _FROXELFOGCLASS_H_

#include <d3d11.h>
#include <d3dcompiler.h>
#include <directxmath.h>
#include <fstream>
using namespace DirectX;
using namespace std;

// 안개 상자 (D-3): 컴퓨트 셰이더로 표를 채우고, 픽셀 셰이더가 읽을 수 있게 내준다
class FroxelFogClass
{
	static const int GRID_X = 160;     // 가로 칸 수
	static const int GRID_Y = 88;      // 세로 칸 수
	static const int GRID_Z = 64;      // 겹 수
	static const int GROUP_SIZE = 8;   // FroxelFog.hlsl의 numthreads와 같은 수

	// FroxelFog.hlsl의 cbuffer FroxelBuffer(b0)와 같은 모양
	struct FroxelBufferType
	{
		XMFLOAT3 cameraPos;   // 눈의 위치
		float tanHalfFov;     // 맨 위 픽셀의 기울기

		XMFLOAT3 camRight;    // 카메라의 오른쪽
		float aspect;         // 화면 가로 / 세로

		XMFLOAT3 camUp;       // 카메라의 위
		float maxDistance;    // 가장 먼 겹까지의 거리 (m)

		XMFLOAT3 camForward;  // 카메라의 앞
		float scatter;        // 네온 빛을 얼마나 받을까

		XMFLOAT3 fogColor;    // 네온 빛이 없는 곳의 안개 색
		float density;        // 안개 짙기 σ
	};
	static_assert(sizeof(FroxelBufferType) == 80, "FroxelBufferType must be 80 bytes");

public:
	FroxelFogClass();
	FroxelFogClass(const FroxelFogClass&);
	~FroxelFogClass();

	bool Initialize(ID3D11Device*, HWND);
	void Shutdown();
	// 상자 채우기: 뷰, 투영, 카메라 위치, 가장 먼 거리
	bool Compute(ID3D11DeviceContext*, XMMATRIX, XMMATRIX, XMFLOAT3, float, XMFLOAT3, float, float);
	ID3D11ShaderResourceView* GetSRV();            // 채운 상자들을 읽기용으로 꺼내기

private:
	bool InitializeShader(ID3D11Device*, HWND, const WCHAR*);
	bool InitializeTexture(ID3D11Device*);
	void OutputShaderErrorMessage(ID3D10Blob*, HWND, const WCHAR*);

private:
	ID3D11ComputeShader* m_computeShader;
	ID3D11Buffer* m_buffer;                        // 상수 버퍼 (CS b0)
	ID3D11Texture3D* m_texture;                    // 상자들 (가로 × 세로 × 겹)
	ID3D11UnorderedAccessView* m_uav;              // 쓰기용 문
	ID3D11ShaderResourceView* m_srv;               // 읽기용 문
};

#endif