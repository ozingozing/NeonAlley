#include "VolumetricFogShaderClass.h"

VolumetricFogShaderClass::VolumetricFogShaderClass()
{
	m_vertexShader = 0;
	m_pixelShader = 0;
	m_froxelPixelShader = 0;
	m_linearSampler = 0;
	m_fogBuffer = 0;
}

VolumetricFogShaderClass::VolumetricFogShaderClass(const VolumetricFogShaderClass&)
{
}

VolumetricFogShaderClass::~VolumetricFogShaderClass()
{
}

bool VolumetricFogShaderClass::Initialize(ID3D11Device* device, HWND hwnd)
{
	return InitializeShader(device, hwnd, L"VolumetricFog.hlsl");   // VS와 PS가 같은 파일에 들어 있다
}

void VolumetricFogShaderClass::Shutdown()
{
	ShutdownShader();
}

bool VolumetricFogShaderClass::Render(ID3D11DeviceContext* deviceContext,
	XMMATRIX viewMatrix, XMMATRIX projectionMatrix, XMFLOAT3 cameraPos,
	XMFLOAT3 fogColor, float density, float scatter, float maxDistance,
	float nearZ, float farZ, ID3D11ShaderResourceView* depthSRV,
	ID3D11ShaderResourceView* froxelSRV)
{
	bool result;

	result = SetShaderParameters(deviceContext, viewMatrix, projectionMatrix, cameraPos,
		fogColor, density, scatter, maxDistance, nearZ, farZ, depthSRV);
	if (!result)
	{
		return false;
	}

	RenderShader(deviceContext, froxelSRV);

	return true;
}

bool VolumetricFogShaderClass::InitializeShader(ID3D11Device* device, HWND hwnd, const WCHAR* filename)
{
	HRESULT result;
	ID3D10Blob* errorMessage = 0;
	ID3D10Blob* vertexShaderBuffer = 0;
	ID3D10Blob* pixelShaderBuffer = 0;
	D3D11_BUFFER_DESC fogBufferDesc;

	// 정점 셰이더 컴파일
	result = D3DCompileFromFile(filename, NULL, NULL, "FullscreenVS", "vs_5_0", D3D10_SHADER_ENABLE_STRICTNESS, 0,
		&vertexShaderBuffer, &errorMessage);
	if (FAILED(result))
	{
		if (errorMessage)
		{
			OutputShaderErrorMessage(errorMessage, hwnd, filename);
		}
		else
		{
			MessageBox(hwnd, filename, L"Missing Shader File", MB_OK);
		}

		return false;
	}

	// 픽셀 셰이더 컴파일
	result = D3DCompileFromFile(filename, NULL, NULL, "VolumetricFogPS", "ps_5_0", D3D10_SHADER_ENABLE_STRICTNESS, 0,
		&pixelShaderBuffer, &errorMessage);
	if (FAILED(result))
	{
		if (errorMessage)
		{
			OutputShaderErrorMessage(errorMessage, hwnd, filename);
		}
		else
		{
			MessageBox(hwnd, filename, L"Missing Shader File", MB_OK);
		}

		return false;
	}

	result = device->CreateVertexShader(vertexShaderBuffer->GetBufferPointer(), vertexShaderBuffer->GetBufferSize(), NULL, &m_vertexShader);
	if (FAILED(result))
	{
		return false;
	}

	result = device->CreatePixelShader(pixelShaderBuffer->GetBufferPointer(), pixelShaderBuffer->GetBufferSize(), NULL, &m_pixelShader);
	if (FAILED(result))
	{
		return false;
	}

	vertexShaderBuffer->Release();
	vertexShaderBuffer = 0;

	pixelShaderBuffer->Release();
	pixelShaderBuffer = 0;

	// 안개 상자를 읽는 픽셀 셰이더 (같은 파일의 다른 진입점)
	result = D3DCompileFromFile(filename, NULL, NULL, "FroxelFogPS", "ps_5_0", D3D10_SHADER_ENABLE_STRICTNESS, 0,
		&pixelShaderBuffer, &errorMessage);
	if (FAILED(result))
	{
		if (errorMessage)
		{
			OutputShaderErrorMessage(errorMessage, hwnd, filename);
		}
		return false;
	}

	result = device->CreatePixelShader(pixelShaderBuffer->GetBufferPointer(), pixelShaderBuffer->GetBufferSize(), NULL, &m_froxelPixelShader);
	pixelShaderBuffer->Release();
	pixelShaderBuffer = 0;
	if (FAILED(result))
	{
		return false;
	}

	// 이웃한 상자 사이를 이어서 읽는 샘플러. 바깥으로 나가면 맨 끝 상자를 읽는다
	D3D11_SAMPLER_DESC samplerDesc = {};
	samplerDesc.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
	samplerDesc.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
	samplerDesc.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
	samplerDesc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
	samplerDesc.ComparisonFunc = D3D11_COMPARISON_ALWAYS;
	samplerDesc.MaxLOD = D3D11_FLOAT32_MAX;

	result = device->CreateSamplerState(&samplerDesc, &m_linearSampler);
	if (FAILED(result))
	{
		return false;
	}

	// 상수 버퍼 (b1): 프레임마다 CPU가 값을 새로 쓴다
	fogBufferDesc.Usage = D3D11_USAGE_DYNAMIC;
	fogBufferDesc.ByteWidth = sizeof(VolumetricFogBufferType);
	fogBufferDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
	fogBufferDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
	fogBufferDesc.MiscFlags = 0;
	fogBufferDesc.StructureByteStride = 0;

	result = device->CreateBuffer(&fogBufferDesc, NULL, &m_fogBuffer);
	if (FAILED(result))
	{
		return false;
	}

	return true;
}

void VolumetricFogShaderClass::ShutdownShader()
{
	if (m_fogBuffer)
	{
		m_fogBuffer->Release();
		m_fogBuffer = 0;
	}

	if (m_linearSampler)
	{
		m_linearSampler->Release();
		m_linearSampler = 0;
	}

	if (m_froxelPixelShader)
	{
		m_froxelPixelShader->Release();
		m_froxelPixelShader = 0;
	}

	if (m_pixelShader)
	{
		m_pixelShader->Release();
		m_pixelShader = 0;
	}

	if (m_vertexShader)
	{
		m_vertexShader->Release();
		m_vertexShader = 0;
	}
}

void VolumetricFogShaderClass::OutputShaderErrorMessage(ID3D10Blob* errorMessage, HWND hwnd, const WCHAR* shaderFilename)
{
	ofstream fout;

	fout.open("shader-error.txt");
	fout.write((char*)errorMessage->GetBufferPointer(), errorMessage->GetBufferSize());
	fout.close();

	errorMessage->Release();
	errorMessage = 0;

	MessageBox(hwnd, L"Error compiling shader.  Check shader-error.txt for message.", shaderFilename, MB_OK);
}

bool VolumetricFogShaderClass::SetShaderParameters(ID3D11DeviceContext* deviceContext,
	XMMATRIX viewMatrix, XMMATRIX projectionMatrix, XMFLOAT3 cameraPos,
	XMFLOAT3 fogColor, float density, float scatter, float maxDistance,
	float nearZ, float farZ, ID3D11ShaderResourceView* depthSRV)
{
	HRESULT result;
	D3D11_MAPPED_SUBRESOURCE mappedResource;
	VolumetricFogBufferType* fogPtr;
	XMFLOAT4X4 cameraToWorld;
	XMFLOAT4X4 projection;

	// 뷰 행렬은 월드 → 카메라. 거꾸로 뒤집으면 카메라 → 월드
	XMStoreFloat4x4(&cameraToWorld, XMMatrixInverse(nullptr, viewMatrix));
	XMStoreFloat4x4(&projection, projectionMatrix);

	result = deviceContext->Map(m_fogBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mappedResource);
	if (FAILED(result))
	{
		return false;
	}

	fogPtr = (VolumetricFogBufferType*)mappedResource.pData;
	fogPtr->cameraPos = cameraPos;
	fogPtr->density = density;
	fogPtr->fogColor = fogColor;
	fogPtr->scatter = scatter;

	// 카메라 → 월드 행렬의 1, 2, 3번째 줄 = 카메라의 오른쪽, 위, 앞
	fogPtr->camRight = XMFLOAT3(cameraToWorld._11, cameraToWorld._12, cameraToWorld._13);
	fogPtr->camUp = XMFLOAT3(cameraToWorld._21, cameraToWorld._22, cameraToWorld._23);
	fogPtr->camForward = XMFLOAT3(cameraToWorld._31, cameraToWorld._32, cameraToWorld._33);

	// 투영 행렬: _22 = 1 / tan(시야각 절반), _11 = _22 / 화면 비율
	fogPtr->tanHalfFov = 1.0f / projection._22;
	fogPtr->aspect = projection._22 / projection._11;

	fogPtr->maxDistance = maxDistance;
	fogPtr->nearZ = nearZ;
	fogPtr->farZ = farZ;
	fogPtr->padding0 = XMFLOAT2(0.0f, 0.0f);

	deviceContext->Unmap(m_fogBuffer, 0);

	// PS b1만 쓴다. PS b2(공용 조명)는 건드리지 않는다
	deviceContext->PSSetConstantBuffers(1, 1, &m_fogBuffer);

	// t0: 장면 깊이
	deviceContext->PSSetShaderResources(0, 1, &depthSRV);

	return true;
}

void VolumetricFogShaderClass::RenderShader(ID3D11DeviceContext* deviceContext, ID3D11ShaderResourceView* froxelSRV)
{
	// 정점 버퍼 없이 삼각형 하나로 화면을 덮는다 (ToneMapShaderClass와 같은 방식)
	deviceContext->IASetInputLayout(nullptr);
	deviceContext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	deviceContext->VSSetShader(m_vertexShader, NULL, 0);

	if (froxelSRV)
	{
		// 안개 상자: 다 더해 둔 값을 읽는다
		deviceContext->PSSetShader(m_froxelPixelShader, NULL, 0);
		deviceContext->PSSetShaderResources(1, 1, &froxelSRV);   // t1
		deviceContext->PSSetSamplers(0, 1, &m_linearSampler);    // s0
	}
	else
	{
		// 레이 마칭: 픽셀마다 걷는다
		deviceContext->PSSetShader(m_pixelShader, NULL, 0);
	}

	deviceContext->Draw(3, 0);

	// 다 그렸으면 t0(깊이)와 t1(안개 상자)을 비운다. 둘 다 곧 다시 "쓰기"용으로 꽂힌다
	ID3D11ShaderResourceView* nullSRVs[2] = { nullptr, nullptr };
	deviceContext->PSSetShaderResources(0, 2, nullSRVs);
}