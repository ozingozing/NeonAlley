#pragma once
#ifndef _FOGCARDCLASS_H_
#define _FOGCARDCLASS_H_

//////////////
// INCLUDES //
//////////////
#include <d3d11.h>
#include <directxmath.h>
#include <vector>
using namespace DirectX;

// 안개 카드 여러 장의 위치·크기·seed를 만들고 인스턴스 버퍼에 담는다 (비의 RainClass와 같은 역할)
class FogCardClass
{
public:
	// 카드 한 장의 정보 (12 + 4 + 8 = 24바이트). 정점 버퍼 1번 칸에서 카드마다 하나씩 읽는다
	struct InstanceType
	{
		XMFLOAT3 position;   // 카드 중심
		float seed;          // 노이즈 무늬를 읽는 자리를 옮기는 값
		XMFLOAT2 halfSize;   // 반폭, 반높이 (m)
	};

	FogCardClass();
	FogCardClass(const FogCardClass&);
	~FogCardClass();

	bool Initialize(ID3D11Device* device, int count, unsigned int seed);   // 카드 정보 만들기 + 버퍼 만들기
	void Shutdown();
	void Render(ID3D11DeviceContext* deviceContext);                       // 1번 칸에 버퍼 꽂기
	int GetCount();

private:
	std::vector<InstanceType> m_instances;
	ID3D11Buffer* m_instanceBuffer;
};

#endif