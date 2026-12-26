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

	// 큰길 범위 (m). 인도와 차도는 z = 12 ~ 26, 길은 x 방향으로 뻗는다
	const float xMin = -24.0f, xMax = 24.0f;
	const float yMin = 0.3f, yMax = 2.0f;
	const float zMin = 14.0f, zMax = 24.0f;

	for (int i = 0; i < count; i++)
	{
		InstanceType card;

		// x는 길을 count칸으로 나눠 칸마다 한 장씩 → 한곳에 몰리거나 텅 비지 않는다
		float x01 = (i + rand01(rng)) / count;

		card.position.x = xMin + (xMax - xMin) * x01;
		float height01 = rand01(rng);
		card.position.y = yMin + (yMax - yMin) * height01 * height01;   // 제곱: 아래쪽에 더 많이 모인다
		card.position.z = zMin + (zMax - zMin) * rand01(rng);
		card.seed = rand01(rng) * 100.0f;
		card.halfSize.x = 4.0f + 2.0f * rand01(rng);   // 반폭 4 ~ 6 m: 옆 카드와 겹쳐서 빈틈이 없게
		card.halfSize.y = 1.8f + 1.0f * rand01(rng);   // 반높이 1.8 ~ 2.8 m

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