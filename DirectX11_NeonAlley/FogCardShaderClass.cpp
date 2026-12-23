#include "FogCardShaderClass.h"

FogCardShaderClass::FogCardShaderClass()
{
	m_vertexShader = 0;
	m_pixelShader = 0;
	m_layout = 0;
	m_matrixBuffer = 0;
	m_fogCardBuffer = 0;
}

FogCardShaderClass::FogCardShaderClass(const FogCardShaderClass&)
{
}

FogCardShaderClass::~FogCardShaderClass()
{
}

bool FogCardShaderClass::Initialize(ID3D11Device* device, HWND hwnd)
{
	wchar_t vsFilename[128];
	wchar_t psFilename[128];

	// VS와 PS가 같은 파일에 들어 있다
	if (wcscpy_s(vsFilename, 128, L"FogCard.hlsl") != 0)
	{
		return false;
	}

	if (wcscpy_s(psFilename, 128, L"FogCard.hlsl") != 0)
	{
		return false;
	}

	return InitializeShader(device, hwnd, vsFilename, psFilename);
}

void FogCardShaderClass::Shutdown()
{
	ShutdownShader();
}

bool FogCardShaderClass::Render(ID3D11DeviceContext* deviceContext, int indexCount, int instanceCount,
	XMMATRIX viewMatrix, XMMATRIX projectionMatrix,
	XMFLOAT3 cameraPos, XMFLOAT3 cardColor, float opacity, 
	float fadeDistance, float nearZ, float farZ, float time,
	ID3D11ShaderResourceView* depthSRV)
{
	bool result;

	result = SetShaderParameters(
		deviceContext, viewMatrix, projectionMatrix,
		cameraPos, cardColor, opacity,
		fadeDistance, nearZ, farZ, time, depthSRV);
	if (!result)
	{
		return false;
	}

	RenderShader(deviceContext, indexCount, instanceCount);

	return true;
}

bool FogCardShaderClass::InitializeShader(ID3D11Device* device, HWND hwnd, WCHAR* vsFilename, WCHAR* psFilename)
{
	HRESULT result;
	ID3D10Blob* errorMessage = 0;
	ID3D10Blob* vertexShaderBuffer = 0;
	ID3D10Blob* pixelShaderBuffer = 0;
	D3D11_INPUT_ELEMENT_DESC polygonLayout[5];
	unsigned int numElements;
	D3D11_BUFFER_DESC matrixBufferDesc;
	D3D11_BUFFER_DESC fogCardBufferDesc;

	// 정점 셰이더 컴파일
	result = D3DCompileFromFile(vsFilename, NULL, NULL, "FogCardVertexShader", "vs_5_0", D3D10_SHADER_ENABLE_STRICTNESS, 0,
		&vertexShaderBuffer, &errorMessage);
	if (FAILED(result))
	{
		if (errorMessage)
		{
			OutputShaderErrorMessage(errorMessage, hwnd, vsFilename);
		}
		else
		{
			MessageBox(hwnd, vsFilename, L"Missing Shader File", MB_OK);
		}

		return false;
	}

	// 픽셀 셰이더 컴파일
	result = D3DCompileFromFile(psFilename, NULL, NULL, "FogCardPixelShader", "ps_5_0", D3D10_SHADER_ENABLE_STRICTNESS, 0,
		&pixelShaderBuffer, &errorMessage);
	if (FAILED(result))
	{
		if (errorMessage)
		{
			OutputShaderErrorMessage(errorMessage, hwnd, psFilename);
		}
		else
		{
			MessageBox(hwnd, psFilename, L"Missing Shader File", MB_OK);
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

	// 정점 레이아웃: FogCard.hlsl의 VertexInputType과 같은 순서
	polygonLayout[0].SemanticName = "POSITION";
	polygonLayout[0].SemanticIndex = 0;
	polygonLayout[0].Format = DXGI_FORMAT_R32G32B32_FLOAT;
	polygonLayout[0].InputSlot = 0;
	polygonLayout[0].AlignedByteOffset = 0;
	polygonLayout[0].InputSlotClass = D3D11_INPUT_PER_VERTEX_DATA;
	polygonLayout[0].InstanceDataStepRate = 0;

	polygonLayout[1].SemanticName = "TEXCOORD";
	polygonLayout[1].SemanticIndex = 0;
	polygonLayout[1].Format = DXGI_FORMAT_R32G32_FLOAT;
	polygonLayout[1].InputSlot = 0;
	polygonLayout[1].AlignedByteOffset = D3D11_APPEND_ALIGNED_ELEMENT;
	polygonLayout[1].InputSlotClass = D3D11_INPUT_PER_VERTEX_DATA;
	polygonLayout[1].InstanceDataStepRate = 0;

	// 여기부터 1번 슬롯: 카드 한 장마다 하나씩 (FogCardClass::InstanceType과 같은 순서)
	polygonLayout[2].SemanticName = "TEXCOORD";                   // cardPos
	polygonLayout[2].SemanticIndex = 1;
	polygonLayout[2].Format = DXGI_FORMAT_R32G32B32_FLOAT;
	polygonLayout[2].InputSlot = 1;
	polygonLayout[2].AlignedByteOffset = 0;
	polygonLayout[2].InputSlotClass = D3D11_INPUT_PER_INSTANCE_DATA;
	polygonLayout[2].InstanceDataStepRate = 1;

	polygonLayout[3].SemanticName = "TEXCOORD";                   // seed
	polygonLayout[3].SemanticIndex = 2;
	polygonLayout[3].Format = DXGI_FORMAT_R32_FLOAT;
	polygonLayout[3].InputSlot = 1;
	polygonLayout[3].AlignedByteOffset = D3D11_APPEND_ALIGNED_ELEMENT;
	polygonLayout[3].InputSlotClass = D3D11_INPUT_PER_INSTANCE_DATA;
	polygonLayout[3].InstanceDataStepRate = 1;

	polygonLayout[4].SemanticName = "TEXCOORD";                   // cardSize
	polygonLayout[4].SemanticIndex = 3;
	polygonLayout[4].Format = DXGI_FORMAT_R32G32_FLOAT;
	polygonLayout[4].InputSlot = 1;
	polygonLayout[4].AlignedByteOffset = D3D11_APPEND_ALIGNED_ELEMENT;
	polygonLayout[4].InputSlotClass = D3D11_INPUT_PER_INSTANCE_DATA;
	polygonLayout[4].InstanceDataStepRate = 1;

	numElements = sizeof(polygonLayout) / sizeof(polygonLayout[0]);

	result = device->CreateInputLayout(polygonLayout, numElements, vertexShaderBuffer->GetBufferPointer(),
		vertexShaderBuffer->GetBufferSize(), &m_layout);
	if (FAILED(result))
	{
		return false;
	}

	vertexShaderBuffer->Release();
	vertexShaderBuffer = 0;

	pixelShaderBuffer->Release();
	pixelShaderBuffer = 0;

	// b0: 행렬 버퍼 (VS)
	matrixBufferDesc.Usage = D3D11_USAGE_DYNAMIC;
	matrixBufferDesc.ByteWidth = sizeof(MatrixBufferType);
	matrixBufferDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
	matrixBufferDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
	matrixBufferDesc.MiscFlags = 0;
	matrixBufferDesc.StructureByteStride = 0;

	result = device->CreateBuffer(&matrixBufferDesc, NULL, &m_matrixBuffer);
	if (FAILED(result))
	{
		return false;
	}

	// b1: 안개 카드 버퍼 (VS와 PS)
	fogCardBufferDesc.Usage = D3D11_USAGE_DYNAMIC;
	fogCardBufferDesc.ByteWidth = sizeof(FogCardBufferType);
	fogCardBufferDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
	fogCardBufferDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
	fogCardBufferDesc.MiscFlags = 0;
	fogCardBufferDesc.StructureByteStride = 0;

	result = device->CreateBuffer(&fogCardBufferDesc, NULL, &m_fogCardBuffer);
	if (FAILED(result))
	{
		return false;
	}

	return true;
}

void FogCardShaderClass::ShutdownShader()
{
	if (m_fogCardBuffer)
	{
		m_fogCardBuffer->Release();
		m_fogCardBuffer = 0;
	}

	if (m_matrixBuffer)
	{
		m_matrixBuffer->Release();
		m_matrixBuffer = 0;
	}

	if (m_layout)
	{
		m_layout->Release();
		m_layout = 0;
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

void FogCardShaderClass::OutputShaderErrorMessage(ID3D10Blob* errorMessage, HWND hwnd, WCHAR* shaderFilename)
{
	char* compileErrors;
	unsigned long long bufferSize, i;
	ofstream fout;

	compileErrors = (char*)(errorMessage->GetBufferPointer());
	bufferSize = errorMessage->GetBufferSize();

	fout.open("shader-error.txt");
	for (i = 0; i < bufferSize; i++)
	{
		fout << compileErrors[i];
	}
	fout.close();

	errorMessage->Release();
	errorMessage = 0;

	MessageBox(hwnd, L"Error compiling shader.  Check shader-error.txt for message.", shaderFilename, MB_OK);
}

bool FogCardShaderClass::SetShaderParameters(ID3D11DeviceContext* deviceContext,
	XMMATRIX viewMatrix, XMMATRIX projectionMatrix,
	XMFLOAT3 cameraPos, XMFLOAT3 cardColor, float opacity,
	float fadeDistance, float nearZ, float farZ, float time,
	ID3D11ShaderResourceView* depthSRV)
{
	HRESULT result;
	D3D11_MAPPED_SUBRESOURCE mappedResource;
	MatrixBufferType* matrixPtr;
	FogCardBufferType* cardPtr;

	// b0: 행렬 (셰이더에 넘기기 전에 전치)
	result = deviceContext->Map(m_matrixBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mappedResource);
	if (FAILED(result))
	{
		return false;
	}

	matrixPtr = (MatrixBufferType*)mappedResource.pData;
	matrixPtr->world = XMMatrixIdentity();   // 셰이더가 안 쓴다. 쓰레기 값이 남지 않게 채움
	matrixPtr->view = XMMatrixTranspose(viewMatrix);
	matrixPtr->projection = XMMatrixTranspose(projectionMatrix);

	deviceContext->Unmap(m_matrixBuffer, 0);

	// b1: 안개 카드
	result = deviceContext->Map(m_fogCardBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mappedResource);
	if (FAILED(result))
	{
		return false;
	}

	cardPtr = (FogCardBufferType*)mappedResource.pData;
	cardPtr->cameraPos = cameraPos;
	cardPtr->opacity = opacity;
	cardPtr->cardColor = cardColor;
	cardPtr->time = time;
	cardPtr->fadeDistance = fadeDistance;
	cardPtr->nearZ = nearZ;
	cardPtr->farZ = farZ;
	cardPtr->padding0 = 0.0f;

	deviceContext->Unmap(m_fogCardBuffer, 0);

	// VS는 b0 행렬과 b1 카드, PS는 b1 카드. PS b2(공용 조명)는 건드리지 않는다
	deviceContext->VSSetConstantBuffers(0, 1, &m_matrixBuffer);
	deviceContext->VSSetConstantBuffers(1, 1, &m_fogCardBuffer);
	deviceContext->PSSetConstantBuffers(1, 1, &m_fogCardBuffer);

	// t0: 장면 깊이 (FogCard.hlsl의 depthTexture)
	deviceContext->PSSetShaderResources(0, 1, &depthSRV);

	return true;
}

void FogCardShaderClass::RenderShader(ID3D11DeviceContext* deviceContext, int indexCount, int instanceCount)
{
	deviceContext->IASetInputLayout(m_layout);
	deviceContext->VSSetShader(m_vertexShader, NULL, 0);
	deviceContext->PSSetShader(m_pixelShader, NULL, 0);
	deviceContext->DrawIndexedInstanced(indexCount, instanceCount, 0, 0, 0);   // 사각형 하나를 장수만큼

	// 다 그렸으면 t0를 비운다. 이 깊이 텍스처는 곧 다시 깊이 "쓰기"용으로 꽂힌다
	ID3D11ShaderResourceView* nullSRV = nullptr;
	deviceContext->PSSetShaderResources(0, 1, &nullSRV);
}