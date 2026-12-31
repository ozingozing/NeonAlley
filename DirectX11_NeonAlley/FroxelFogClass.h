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
	// 상자 채우기: 뷰, 투영, 카메라 위치, 가장 먼 거리, 안개 색, 짙기, scatter
	bool Compute(ID3D11DeviceContext*, XMMATRIX, XMMATRIX, XMFLOAT3, float, XMFLOAT3, float, float);
	ID3D11ShaderResourceView* GetSRV();            // 다 더한 상자들을 읽기용으로 꺼내기

private:
	bool InitializeShader(ID3D11Device*, HWND, const WCHAR*, const char*, ID3D11ComputeShader**);
	bool InitializeTexture(ID3D11Device*, ID3D11Texture3D**, ID3D11UnorderedAccessView**, ID3D11ShaderResourceView**);
	bool InitializeBuffer(ID3D11Device*);
	void OutputShaderErrorMessage(ID3D10Blob*, HWND, const WCHAR*);

private:
	ID3D11ComputeShader* m_computeShader;          // 1단계: 상자마다 자기 것 담기
	ID3D11ComputeShader* m_accumulateShader;       // 2단계: 앞에서부터 더하기
	ID3D11Buffer* m_buffer;                        // 상수 버퍼 (CS b0)

	// 1단계의 결과: 상자마다 자기 것 (빛, 통과 비율)
	ID3D11Texture3D* m_texture;
	ID3D11UnorderedAccessView* m_uav;
	ID3D11ShaderResourceView* m_srv;

	// 2단계의 결과: 눈에서 여기까지의 합 (모은 빛, 남은 비율)
	ID3D11Texture3D* m_accumulateTexture;
	ID3D11UnorderedAccessView* m_accumulateUAV;
	ID3D11ShaderResourceView* m_accumulateSRV;
};

#endif