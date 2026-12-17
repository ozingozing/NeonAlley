#include "RainClass.h"
#include <random>

RainClass::RainClass()
{
	m_instanceBuffer = 0;
}

RainClass::RainClass(const RainClass&)
{
}

RainClass::~RainClass()
{
}

bool RainClass::Initialize(ID3D11Device* device, int count, unsigned int seed)
{
	std::mt19937 rng(seed);   // 시드 고정: 실행할 때마다 같은 위치 → FPS 비교가 공정해짐
	std::uniform_real_distribution<float> rx(-2.8f, 2.8f), ry(m_bottom, m_bottom + m_height), rz(-14.0f, 12.0f);
	for (int i = 0; i < count; i++)
		m_positions.push_back(XMFLOAT3(rx(rng), ry(rng), rz(rng)));

	D3D11_BUFFER_DESC instDesc = {};
	instDesc.Usage = D3D11_USAGE_DEFAULT;
	instDesc.ByteWidth = sizeof(XMFLOAT3) * (UINT)m_positions.size();  // 12바이트 × 개수
	instDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;                        // "정점 벨트에 올릴 버퍼"

	D3D11_SUBRESOURCE_DATA instData = {};
	instData.pSysMem = m_positions.data();                            // 처음 내용 = 위치 배열

	HRESULT result = device->CreateBuffer(&instDesc, &instData, &m_instanceBuffer);
	if (FAILED(result))
	{
		return false;
	}

	return true;
}

void RainClass::Shutdown()
{
	if (m_instanceBuffer)
	{
		m_instanceBuffer->Release();
		m_instanceBuffer = 0;
	}
}

void RainClass::Render(ID3D11DeviceContext* ctx)
{
	UINT stride = sizeof(XMFLOAT3);   // 빗줄기 하나 = 12바이트
	UINT offset = 0;
	ctx->IASetVertexBuffers(1, 1, &m_instanceBuffer, &stride, &offset);   // 벨트 1
}

int RainClass::GetCount()
{
	return (int)m_positions.size();
}

const std::vector<XMFLOAT3>& RainClass::GetPositions()
{
	return m_positions;
}

void RainClass::Frame(float dt)
{
	m_fallOffset += m_fallSpeed * dt;                          // 8 m/s × 지난 프레임 시간
	if (m_fallOffset >= m_height) 
		m_fallOffset -= m_height;    // 한 바퀴(6 m)마다 되돌림 (frac 결과는 같음)
}

float RainClass::GetFallOffset()
{
	return m_fallOffset;
}

XMFLOAT2 RainClass::GetYRange()
{
	return XMFLOAT2(m_bottom, m_height);
}
