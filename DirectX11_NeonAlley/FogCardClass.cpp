#include "FogCardClass.h"
#include <random>

FogCardClass::FogCardClass()
{
	m_instanceBuffer = 0;
}

FogCardClass::FogCardClass(const FogCardClass&)
{
}

FogCardClass::~FogCardClass()
{
}

bool FogCardClass::Initialize(ID3D11Device* device, int count, unsigned int seed)
{
	std::mt19937 rng(seed);   // 시드 고정: 실행할 때마다 같은 자리 → 전/후 비교가 공정하다
	std::uniform_real_distribution<float> rand01(0.0f, 1.0f);

	// 골목 안쪽 범위 (m). 벽은 x = -3, 3
	const float xMin = -2.2f, xMax = 2.2f;
	const float yMin = 0.3f, yMax = 0.8f;
	const float zMin = -11.0f, zMax = 11.0f;

	for (int i = 0; i < count; i++)
	{
		InstanceType card;

		// z는 골목을 count칸으로 나눠 칸마다 한 장씩 → 한곳에 몰리거나 텅 비지 않는다
		float z01 = (i + rand01(rng)) / count;

		card.position.x = xMin + (xMax - xMin) * rand01(rng);
		card.position.y = yMin + (yMax - yMin) * rand01(rng);
		card.position.z = zMin + (zMax - zMin) * z01;
		card.seed = rand01(rng) * 100.0f;
		card.halfSize.x = 1.4f + 0.8f * rand01(rng);   // 반폭 1.4 ~ 2.2 m
		card.halfSize.y = 0.8f + 0.5f * rand01(rng);   // 반높이 0.8 ~ 1.3 m

		m_instances.push_back(card);
	}

	D3D11_BUFFER_DESC bufferDesc = {};
	bufferDesc.Usage = D3D11_USAGE_DEFAULT;
	bufferDesc.ByteWidth = sizeof(InstanceType) * (UINT)m_instances.size();   // 24바이트 × 장수
	bufferDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;

	D3D11_SUBRESOURCE_DATA bufferData = {};
	bufferData.pSysMem = m_instances.data();

	HRESULT result = device->CreateBuffer(&bufferDesc, &bufferData, &m_instanceBuffer);
	if (FAILED(result))
	{
		return false;
	}

	return true;
}

void FogCardClass::Shutdown()
{
	if (m_instanceBuffer)
	{
		m_instanceBuffer->Release();
		m_instanceBuffer = 0;
	}
}

void FogCardClass::Render(ID3D11DeviceContext* deviceContext)
{
	UINT stride = sizeof(InstanceType);   // 카드 한 장 = 24바이트
	UINT offset = 0;
	deviceContext->IASetVertexBuffers(1, 1, &m_instanceBuffer, &stride, &offset);
}

int FogCardClass::GetCount()
{
	return (int)m_instances.size();
}