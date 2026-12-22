////////////////////////////////////////////////////////////////////////////////
// 파일명: RenderTextureClass.cpp
////////////////////////////////////////////////////////////////////////////////
#include "RenderTextureClass.h"

// 클래스 생성자는 비공개 포인터들을 null로 초기화합니다.
RenderTextureClass::RenderTextureClass()
{
	m_renderTargetTexture = 0;
	m_renderTargetView = 0;
	m_shaderResourceView = 0;
	m_depthStencilBuffer = 0;
	m_depthStencilView = 0;
	m_readOnlyDepthStencilView = 0;
	m_depthSRV = 0;
}

RenderTextureClass::RenderTextureClass(const RenderTextureClass& other)
{
}

RenderTextureClass::~RenderTextureClass()
{
}

// Initialize 함수는 렌더 텍스처 객체를 설정합니다.
// 이 함수는 먼저 텍스처의 설명을 설정한 다음 해당 텍스처를 생성하여 렌더 타겟 텍스처를 만듭니다.
// 그런 다음 해당 텍스처를 사용하여 렌더 타겟 뷰를 설정하므로,
// 텍스처에 렌더 타겟으로 드로잉할 수 있게 됩니다.
// 세 번째 작업은 렌더링된 데이터를 호출하는 객체에 제공할 수 있도록
// 해당 텍스처의 셰이더 리소스 뷰를 생성하는 것입니다.
// 
// 또한 이 함수는 렌더 텍스처의 크기가 다를 수 있으므로 렌더 텍스처의 올바른
// 원근 렌더링을 위해 투영(Projection) 및 직교(Ortho) 매트릭스를 생성합니다.
// 텍스처가 사용될 곳의 종횡비(가로세로 비율)와 이 렌더 투 텍스처의 종횡비를 항상 일치시켜야
// 함을 유념하세요. 그렇지 않으면 크기 왜곡이 발생할 수 있습니다.
bool RenderTextureClass::Initialize(ID3D11Device* device, int textureWidth, int textureHeight, float screenDepth, float screenNear, RenderTextureFormat format)
{
	D3D11_TEXTURE2D_DESC textureDesc;
	HRESULT result;
	D3D11_RENDER_TARGET_VIEW_DESC renderTargetViewDesc;
	D3D11_SHADER_RESOURCE_VIEW_DESC shaderResourceViewDesc;
	D3D11_TEXTURE2D_DESC depthBufferDesc;
	D3D11_DEPTH_STENCIL_VIEW_DESC depthStencilViewDesc;
	DXGI_FORMAT textureFormat;

	// 1. 렌더 타겟(색상) 텍스처의 포맷을 결정합니다.
	switch (format)
	{
		case RT_FORMAT_LDR:
		{
			// 일반 8비트(0.0 ~ 1.0 범위 고정) 색상 포맷
			textureFormat = DXGI_FORMAT_R8G8B8A8_UNORM;
			break;
		}
		case RT_FORMAT_HDR:
		{
			// 16비트 부동소수점 포맷: 1.0을 넘는 밝은 값(HDR)을 잘림 없이 저장 (Bloom, ToneMapping 등에 사용)
			textureFormat = DXGI_FORMAT_R16G16B16A16_FLOAT;
			break;
		}
		default:
		{
			textureFormat = DXGI_FORMAT_R8G8B8A8_UNORM;
			break;
		}
	}

	// 나중에 뷰포트나 외부 클래스에서 참조할 수 있도록 해상도를 저장합니다.
	m_textureWidth = textureWidth;
	m_textureHeight = textureHeight;

	// ------------------------------------------------------------------------
	// 2. 색상 버퍼(Render Target Texture) 생성
	//    백버퍼 대신 오프스크린으로 씬을 그릴 "도화지" 역할을 합니다.
	// ------------------------------------------------------------------------
	ZeroMemory(&textureDesc, sizeof(textureDesc));

	textureDesc.Width = textureWidth;
	textureDesc.Height = textureHeight;
	textureDesc.MipLevels = 1;                    // 밉맵 미사용 (원본 해상도 1장만 생성)
	textureDesc.ArraySize = 1;                    // 단일 텍스처
	textureDesc.Format = textureFormat;           // 위에서 선택한 LDR 또는 HDR 포맷
	textureDesc.SampleDesc.Count = 1;             // 멀티샘플링(MSAA) 미사용
	textureDesc.Usage = D3D11_USAGE_DEFAULT;      // GPU가 직접 읽고 쓰는 기본 메모리 영역에 할당
	// D3D11_BIND_RENDER_TARGET : OM 단계에서 그림을 그리는 출력 대상(RTV)으로 사용
	// D3D11_BIND_SHADER_RESOURCE : 이후 패스의 셰이더에서 텍스처로 샘플링(SRV)하기 위해 사용
	textureDesc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
	textureDesc.CPUAccessFlags = 0;               // CPU에서 직접 접근하지 않음
	textureDesc.MiscFlags = 0;

	result = device->CreateTexture2D(&textureDesc, NULL, &m_renderTargetTexture);
	if (FAILED(result))
	{
		return false;
	}

	// ------------------------------------------------------------------------
	// 3. 렌더 타겟 뷰(RTV) 생성
	//    m_renderTargetTexture에 픽셀을 "출력(쓰기)"할 수 있게 OMSetRenderTargets에 연결하는 뷰입니다.
	// ------------------------------------------------------------------------
	renderTargetViewDesc.Format = textureDesc.Format;
	renderTargetViewDesc.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
	renderTargetViewDesc.Texture2D.MipSlice = 0;  // 0번(원본) 밉 레벨에 렌더링

	result = device->CreateRenderTargetView(m_renderTargetTexture, &renderTargetViewDesc, &m_renderTargetView);
	if (FAILED(result))
	{
		return false;
	}

	// ------------------------------------------------------------------------
	// 4. 셰이더 리소스 뷰(SRV) 생성
	//    그려진 m_renderTargetTexture를 다음 패스 셰이더에서 "입력(읽기)"으로 쓸 수 있게 해주는 뷰입니다.
	// ------------------------------------------------------------------------
	shaderResourceViewDesc.Format = textureDesc.Format;
	shaderResourceViewDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
	shaderResourceViewDesc.Texture2D.MostDetailedMip = 0; // 가장 고해상도인 0번 레벨부터 사용
	shaderResourceViewDesc.Texture2D.MipLevels = 1;       // 1개 레벨만 사용

	result = device->CreateShaderResourceView(m_renderTargetTexture, &shaderResourceViewDesc, &m_shaderResourceView);
	if (FAILED(result))
	{
		return false;
	}

	// ------------------------------------------------------------------------
	// 5. 깊이/스텐실 버퍼(Depth-Stencil Buffer) 텍스처 생성
	//    오프스크린 렌더링 시 앞뒤 가림(깊이 테스트)을 판정하기 위해 색상 버퍼와 같은 크기로 생성합니다.
	// ------------------------------------------------------------------------
	ZeroMemory(&depthBufferDesc, sizeof(depthBufferDesc));

	depthBufferDesc.Width = textureWidth;
	depthBufferDesc.Height = textureHeight;
	depthBufferDesc.MipLevels = 1;
	depthBufferDesc.ArraySize = 1;
	// R24G8_TYPELESS: 24비트/8비트 공간만 확보하고 해석 방식은 뷰(DSV/SRV)가 결정하도록 비워둠
	//                 (나중에 셰이더에서 깊이 값을 SRV로 읽기 위해 D24_UNORM_S8_UINT 대신 TYPELESS 사용)
	depthBufferDesc.Format = DXGI_FORMAT_R24G8_TYPELESS;
	depthBufferDesc.SampleDesc.Count = 1;
	depthBufferDesc.SampleDesc.Quality = 0;
	depthBufferDesc.Usage = D3D11_USAGE_DEFAULT;
	// DSV(깊이 쓰기)뿐만 아니라, 추후 셰이더에서 깊이 텍스처로 읽을(SRV) 수 있도록 두 플래그를 함께 지정
	// (이 설정 덕분에 나중에 안개(Fog), 피사계 심도(DoF), SSAO, 그림자 맵, 반사/굴절 등의
	// 포스트 프로세싱을 할 때 이 깊이 버퍼를 셰이더에 넘겨서 픽셀별 깊이 값을 읽을 수 있습니다.)
	depthBufferDesc.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;
	depthBufferDesc.CPUAccessFlags = 0;
	depthBufferDesc.MiscFlags = 0;

	result = device->CreateTexture2D(&depthBufferDesc, NULL, &m_depthStencilBuffer);
	if (FAILED(result))
	{
		return false;
	}

	// ------------------------------------------------------------------------
	// 6. 깊이/스텐실 뷰(DSV) 생성
	//    TYPELESS로 만든 깊이 버퍼를 "깊이(24비트 정규화) + 스텐실(8비트 정수)"로 해석해 GPU에 연결합니다.
	// ------------------------------------------------------------------------
	ZeroMemory(&depthStencilViewDesc, sizeof(depthStencilViewDesc));

	depthStencilViewDesc.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
	depthStencilViewDesc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
	depthStencilViewDesc.Texture2D.MipSlice = 0;  // 0번(원본) 밉 레벨 사용

	result = device->CreateDepthStencilView(m_depthStencilBuffer, &depthStencilViewDesc, &m_depthStencilView);
	if (FAILED(result))
	{
		return false;
	}

	// 읽기 전용 깊이 뷰: 위의 desc를 그대로 쓰고 Flags만 추가
	depthStencilViewDesc.Flags = D3D11_DSV_READ_ONLY_DEPTH | D3D11_DSV_READ_ONLY_STENCIL;
	result = device->CreateDepthStencilView(m_depthStencilBuffer, &depthStencilViewDesc, &m_readOnlyDepthStencilView);
	if (FAILED(result)) { return false; }

	// 깊이 SRV: 24비트 깊이만 r 채널로 읽기
	shaderResourceViewDesc.Format = DXGI_FORMAT_R24_UNORM_X8_TYPELESS;
	result = device->CreateShaderResourceView(m_depthStencilBuffer, &shaderResourceViewDesc, &m_depthSRV);
	if (FAILED(result)) { return false; }

	// ------------------------------------------------------------------------
	// 7. 뷰포트 설정
	//    이 렌더 타겟에 그릴 때 NDC(-1 ~ 1) 좌표를 텍스처 픽셀 영역(0 ~ Width/Height)으로 매핑합니다.
	// ------------------------------------------------------------------------
	m_viewport.Width = (float)textureWidth;
	m_viewport.Height = (float)textureHeight;
	m_viewport.MinDepth = 0.0f;                   // 가장 가까운 깊이 (Near)
	m_viewport.MaxDepth = 1.0f;                   // 가장 먼 깊이 (Far)
	m_viewport.TopLeftX = 0;
	m_viewport.TopLeftY = 0;

	// ------------------------------------------------------------------------
	// 8. 투영 행렬(Projection Matrix) 설정
	//    텍스처의 종횡비(width/height)에 맞춘 3D 원근 투영 행렬 (FOV 45도)
	// ------------------------------------------------------------------------
	m_projectionMatrix = XMMatrixPerspectiveFovLH((3.141592654f / 4.0f), ((float)textureWidth / (float)textureHeight), screenNear, screenDepth);

	// ------------------------------------------------------------------------
	// 9. 직교 투영 행렬(Orthographic Matrix) 설정
	//    포스트 프로세싱, UI, 풀스크린 쿼드 등 2D 렌더링 시 사용할 직교 투영 행렬
	// ------------------------------------------------------------------------
	m_orthoMatrix = XMMatrixOrthographicLH((float)textureWidth, (float)textureHeight, screenNear, screenDepth);

	return true;
}

// Shutdown은 RenderTextureClass가 사용하는 인터페이스들을 해제합니다.
void RenderTextureClass::Shutdown()
{
	if (m_depthSRV)
	{
		m_depthSRV->Release();
		m_depthSRV = 0;
	}

	if (m_readOnlyDepthStencilView)
	{
		m_readOnlyDepthStencilView->Release();
		m_readOnlyDepthStencilView = 0;
	}

	if (m_depthStencilView)
	{
		m_depthStencilView->Release();
		m_depthStencilView = 0;
	}

	if (m_depthStencilBuffer)
	{
		m_depthStencilBuffer->Release();
		m_depthStencilBuffer = 0;
	}

	if (m_shaderResourceView)
	{
		m_shaderResourceView->Release();
		m_shaderResourceView = 0;
	}

	if (m_renderTargetView)
	{
		m_renderTargetView->Release();
		m_renderTargetView = 0;
	}

	if (m_renderTargetTexture)
	{
		m_renderTargetTexture->Release();
		m_renderTargetTexture = 0;
	}

	return;
}

// SetRenderTarget 함수는 현재 렌더링 중인 대상 위치를 변경합니다. 
// 보통은 백 버퍼(또는 다른 렌더 텍스처)에 렌더링하지만, 이 함수를 호출하면 이제 이 렌더 텍스처에 렌더링하게 됩니다.
// 이 함수의 호출 전 렌더링하던 곳이나 백 버퍼와 크기가 다를 수 있으므로, 이 렌더 텍스처용 뷰포트도 함께 설정해야 한다는 점에 유의하세요.
void RenderTextureClass::SetRenderTarget(ID3D11DeviceContext* deviceContext)
{
	// 렌더 타겟 뷰와 깊이 스텐실 버퍼를 출력 렌더 파이프라인에 바인딩합니다.
	deviceContext->OMSetRenderTargets(1, &m_renderTargetView, m_depthStencilView);

	// 뷰포트를 설정합니다.
	deviceContext->RSSetViewports(1, &m_viewport);

	return;
}

// ClearRenderTarget 함수는 텍스처와 깊이 버퍼의 이전 내용을 지우기 위해 이 렌더 텍스처에 렌더링하기 직전에 호출됩니다.
void RenderTextureClass::ClearRenderTarget(ID3D11DeviceContext* deviceContext, float red, float green, float blue, float alpha)
{
	float color[4];

	// 버퍼를 지울 색상을 설정합니다.
	color[0] = red;
	color[1] = green;
	color[2] = blue;
	color[3] = alpha;

	// 백 버퍼를 지웁니다. (역주: 렌더 타겟 뷰를 지정된 색상으로 초기화합니다)
	deviceContext->ClearRenderTargetView(m_renderTargetView, color);

	// 깊이 버퍼를 지웁니다.
	deviceContext->ClearDepthStencilView(m_depthStencilView, D3D11_CLEAR_DEPTH, 1.0f, 0);

	return;
}

// GetShaderResourceView 함수는 이 렌더 텍스처 객체의 텍스처에 대한 접근 권한을 제공합니다. 
// 렌더 텍스처에 렌더링이 완료되면, 이 텍스처의 데이터는 다른 일반 TextureClass 객체와 마찬가지로 셰이더 텍스처 리소스로 사용할 수 있게 됩니다.
ID3D11ShaderResourceView* RenderTextureClass::GetShaderResourceView()
{
	return m_shaderResourceView;
}

ID3D11ShaderResourceView* RenderTextureClass::GetDepthSRV()
{
	return m_depthSRV;
}

void RenderTextureClass::SetRenderTargetReadOnlyDepth(ID3D11DeviceContext* deviceContext)
{
	deviceContext->OMSetRenderTargets(1, &m_renderTargetView, m_readOnlyDepthStencilView);
	deviceContext->RSSetViewports(1, &m_viewport);
}

// 다음 4개의 도우미 함수는 이 렌더 텍스처 객체의 크기, 투영 매트릭스, 직교 매트릭스를 반환합니다.
void RenderTextureClass::GetProjectionMatrix(XMMATRIX& projectionMatrix)
{
	projectionMatrix = m_projectionMatrix;
	return;
}

void RenderTextureClass::GetOrthoMatrix(XMMATRIX& orthoMatrix)
{
	orthoMatrix = m_orthoMatrix;
	return;
}

int RenderTextureClass::GetTextureWidth()
{
	return m_textureWidth;
}

int RenderTextureClass::GetTextureHeight()
{
	return m_textureHeight;
}