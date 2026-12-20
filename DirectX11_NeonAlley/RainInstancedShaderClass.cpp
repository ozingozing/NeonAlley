#include "RainInstancedShaderClass.h"

RainInstancedShaderClass::RainInstancedShaderClass()
{
	m_vertexShader = 0;
	m_rainVSBuffer = 0;
	m_pixelShader = 0;
	m_layout = 0;
	m_matrixBuffer = 0;
	m_rainBuffer = 0;
	m_sampleState = 0;
}

RainInstancedShaderClass::RainInstancedShaderClass(const RainInstancedShaderClass&)
{
}

RainInstancedShaderClass::~RainInstancedShaderClass()
{
}

bool RainInstancedShaderClass::Initialize(ID3D11Device* device, HWND hwnd)
{
	// 셰이더 초기화 코드 작성
	bool result;
	wchar_t vsFilename[128];
	wchar_t psFilename[128];
	int error;
	// 새로운 texture.vs와 texture.ps HLSL 파일들이 이 셰이더를 위해 로드됩니다.
		// 버텍스 셰이더 파일명을 설정합니다.
	error = wcscpy_s(vsFilename, 128, L"Rain.hlsl");
	if (error != 0)
	{
		return false;
	}

	// 픽셀 셰이더 파일명을 설정합니다.
	error = wcscpy_s(psFilename, 128, L"Rain.hlsl");
	if (error != 0)
	{
		return false;
	}

	// 버텍스 및 픽셀 셰이더를 초기화합니다.
	result = InitializeShader(device, hwnd, vsFilename, psFilename);
	if (!result)
	{
		return false;
	}

	return true;
}

void RainInstancedShaderClass::Shutdown()
{
	// 셰이더 종료 코드 작성
	ShutdownShader();
}

bool RainInstancedShaderClass::Render(ID3D11DeviceContext* deviceContext,
	int indexCount,
	int instanceCount,
	XMMATRIX worldMatrix,
	XMMATRIX viewMatrix,
	XMMATRIX projectionMatrix,
	ID3D11ShaderResourceView* texture,
	XMFLOAT3 neonColor, float intensity,
	XMFLOAT3 cameraPos, XMFLOAT2 rainSize,
	float fallOffset, XMFLOAT3 boxSize, float fogDensity)
{
	// 셰이더 렌더링 코드 작성

	bool result;

	// 셰이더 매개변수를 설정합니다.
	result = SetShaderParameters(
		deviceContext,
		worldMatrix, viewMatrix, projectionMatrix,
		texture, neonColor, intensity,
		cameraPos, rainSize,
		fallOffset, boxSize, fogDensity);
	if (!result)
	{
		return false;
	}

	// 셰이더를 사용하여 준비된 버퍼를 렌더링합니다.
	RenderShader(deviceContext, indexCount, instanceCount);

	return true;
}

bool RainInstancedShaderClass::InitializeShader(ID3D11Device* device, HWND hwnd, WCHAR* vsFilename, WCHAR* psFilename)
{
	// 셰이더 초기화 코드 작성
	HRESULT result;
	ID3D10Blob* errorMessage;
	ID3D10Blob* vertexShaderBuffer;
	ID3D10Blob* pixelShaderBuffer;
	D3D11_INPUT_ELEMENT_DESC polygonLayout[3];
	unsigned int numElements;
	D3D11_BUFFER_DESC matrixBufferDesc;
	D3D11_BUFFER_DESC rainBufferDesc;
	D3D11_SAMPLER_DESC samplerDesc;

	// 이 함수에서 사용할 포인터들을 null로 초기화합니다.
	errorMessage = 0;
	vertexShaderBuffer = 0;
	pixelShaderBuffer = 0;
	// 새로운 텍스처 버텍스 및 픽셀 셰이더를 로드합니다.
		// 버텍스 셰이더 코드를 컴파일합니다.
	result = D3DCompileFromFile(vsFilename, NULL, NULL, "RainInstancedVertexShader", "vs_5_0", D3D10_SHADER_ENABLE_STRICTNESS, 0,
		&vertexShaderBuffer, &errorMessage);
	if (FAILED(result))
	{
		// 셰이더 컴파일에 실패하면 오류 메시지가 작성되었을 것입니다.
		if (errorMessage)
		{
			OutputShaderErrorMessage(errorMessage, hwnd, vsFilename);
		}
		// 오류 메시지가 없으면 셰이더 파일을 찾지 못한 것입니다.
		else
		{
			MessageBox(hwnd, vsFilename, L"Missing Shader File", MB_OK);
		}

		return false;
	}

	// 픽셀 셰이더 코드를 컴파일합니다.
	result = D3DCompileFromFile(psFilename, NULL, NULL, "RainPixelShader", "ps_5_0", D3D10_SHADER_ENABLE_STRICTNESS, 0,
		&pixelShaderBuffer, &errorMessage);
	if (FAILED(result))
	{
		// 셰이더 컴파일에 실패하면 오류 메시지가 작성되었을 것입니다.
		if (errorMessage)
		{
			OutputShaderErrorMessage(errorMessage, hwnd, psFilename);
		}
		// 오류 메시지가 없으면 파일을 찾지 못한 것입니다.
		else
		{
			MessageBox(hwnd, psFilename, L"Missing Shader File", MB_OK);
		}

		return false;
	}

	// 버퍼로부터 버텍스 셰이더를 생성합니다.
	result = device->CreateVertexShader(vertexShaderBuffer->GetBufferPointer(), vertexShaderBuffer->GetBufferSize(), NULL, &m_vertexShader);
	if (FAILED(result))
	{
		return false;
	}

	// 버퍼로부터 픽셀 셰이더를 생성합니다.
	result = device->CreatePixelShader(pixelShaderBuffer->GetBufferPointer(), pixelShaderBuffer->GetBufferSize(), NULL, &m_pixelShader);
	if (FAILED(result))
	{
		return false;
	}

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

	polygonLayout[2].SemanticName = "TEXCOORD";
	polygonLayout[2].SemanticIndex = 1;                          // TEXCOORD1
	polygonLayout[2].Format = DXGI_FORMAT_R32G32B32_FLOAT;       // float3 → R32G32B32
	polygonLayout[2].InputSlot = 1;                              // 벨트 1
	polygonLayout[2].AlignedByteOffset = 0;                      // 벨트 1에서 첫 번째 항목
	polygonLayout[2].InputSlotClass = D3D11_INPUT_PER_INSTANCE_DATA;
	polygonLayout[2].InstanceDataStepRate = 1;                   // 빗줄기 1개마다 다음 위치

	// 레이아웃의 요소 개수를 얻습니다.
	numElements = sizeof(polygonLayout) / sizeof(polygonLayout[0]);

	// 버텍스 입력 레이아웃을 생성합니다.
	result = device->CreateInputLayout(polygonLayout, numElements, vertexShaderBuffer->GetBufferPointer(),
		vertexShaderBuffer->GetBufferSize(), &m_layout);
	if (FAILED(result))
	{
		return false;
	}

	// 더 이상 필요하지 않으므로 버텍스 셰이더 버퍼와 픽셀 셰이더 버퍼를 해제합니다.
	vertexShaderBuffer->Release();
	vertexShaderBuffer = 0;

	pixelShaderBuffer->Release();
	pixelShaderBuffer = 0;

	// 버텍스 셰이더에 있는 동적 행렬 상수 버퍼의 설명을 설정합니다.
	matrixBufferDesc.Usage = D3D11_USAGE_DYNAMIC;
	matrixBufferDesc.ByteWidth = sizeof(MatrixBufferType);
	matrixBufferDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
	matrixBufferDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
	matrixBufferDesc.MiscFlags = 0;
	matrixBufferDesc.StructureByteStride = 0;

	// 이 클래스 내에서 버텍스 셰이더의 상수 버퍼에 접근할 수 있도록 상수 버퍼 포인터를 생성합니다.
	result = device->CreateBuffer(&matrixBufferDesc, NULL, &m_matrixBuffer);
	if (FAILED(result))
	{
		return false;
	}

	// 빗줄기 상수 버퍼(RainBuffer)의 설명을 설정합니다.
	rainBufferDesc.Usage = D3D11_USAGE_DYNAMIC;
	rainBufferDesc.ByteWidth = sizeof(RainBuffer);
	rainBufferDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
	rainBufferDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
	rainBufferDesc.MiscFlags = 0;
	rainBufferDesc.StructureByteStride = 0;

	// 이 클래스 내에서 픽셀 셰이더의 상수 버퍼에 접근할 수 있도록 상수 버퍼 포인터를 생성합니다.
	result = device->CreateBuffer(&rainBufferDesc, NULL, &m_rainBuffer);
	if (FAILED(result))
	{
		return false;
	}

	rainBufferDesc.Usage = D3D11_USAGE_DYNAMIC;
	rainBufferDesc.ByteWidth = sizeof(RainVSBuffer);   // desc는 재사용 (48바이트)
	rainBufferDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
	rainBufferDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
	rainBufferDesc.MiscFlags = 0;
	rainBufferDesc.StructureByteStride = 0;

	// 버텍스 셰이더 b2 상수 버퍼(RainVSBuffer: 카메라 위치, 빗줄기 크기)를 생성합니다.
	result = device->CreateBuffer(&rainBufferDesc, NULL, &m_rainVSBuffer);
	if (FAILED(result))
	{
		return false;
	}

	samplerDesc.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
	samplerDesc.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
	samplerDesc.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
	samplerDesc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
	samplerDesc.MipLODBias = 0.0f;
	samplerDesc.MaxAnisotropy = 1;
	samplerDesc.ComparisonFunc = D3D11_COMPARISON_ALWAYS;
	samplerDesc.BorderColor[0] = 0;
	samplerDesc.BorderColor[1] = 0;
	samplerDesc.BorderColor[2] = 0;
	samplerDesc.BorderColor[3] = 0;
	samplerDesc.MinLOD = 0;
	samplerDesc.MaxLOD = D3D11_FLOAT32_MAX;

	// 텍스처 샘플러 상태를 생성합니다.
	result = device->CreateSamplerState(&samplerDesc, &m_sampleState);
	if (FAILED(result))
	{
		return false;
	}

	return true;
}

void RainInstancedShaderClass::ShutdownShader()
{
	if (m_sampleState)
	{
		m_sampleState->Release();
		m_sampleState = 0;
	}

	if (m_rainVSBuffer)
	{
		m_rainVSBuffer->Release();
		m_rainVSBuffer = 0;
	}

	// 셰이더 종료 코드 작성
	// 빗줄기 상수 버퍼를 해제합니다.
	if (m_rainBuffer)
	{
		m_rainBuffer->Release();
		m_rainBuffer = 0;
	}

	if (m_matrixBuffer)
	{
		m_matrixBuffer->Release();
		m_matrixBuffer = 0;
	}

	// 버텍스 입력 레이아웃을 해제합니다.
	if (m_layout)
	{
		m_layout->Release();
		m_layout = 0;
	}

	// 버텍스 셰이더를 해제합니다.
	if (m_vertexShader)
	{
		m_vertexShader->Release();
		m_vertexShader = 0;
	}

	// 픽셀 셰이더를 해제합니다.
	if (m_pixelShader)
	{
		m_pixelShader->Release();
		m_pixelShader = 0;
	}
}

void RainInstancedShaderClass::OutputShaderErrorMessage(ID3D10Blob* errorMessage, HWND hwnd, WCHAR* shaderFilename)
{
	// 셰이더 오류 메시지 출력 코드 작성
	char* compileErrors;
	unsigned long long bufferSize, i;
	ofstream fout;


	// 오류 메시지 텍스트 버퍼에 대한 포인터를 가져옵니다.
	compileErrors = (char*)(errorMessage->GetBufferPointer());

	// 메시지의 길이를 가져옵니다.
	bufferSize = errorMessage->GetBufferSize();

	// 오류 메시지를 기록할 파일을 엽니다.
	fout.open("shader-error.txt");

	// 오류 메시지를 기록합니다.
	for (i = 0; i < bufferSize; i++)
	{
		fout << compileErrors[i];
	}

	// 파일을 닫습니다.
	fout.close();

	// 오류 메시지를 해제합니다.
	errorMessage->Release();
	errorMessage = 0;

	// 사용자에게 컴파일 오류를 확인하도록 텍스트 파일 확인을 알리는 메시지 창을 띄웁니다.
	MessageBox(hwnd, L"Error compiling shader.  Check shader-error.txt for message.", shaderFilename, MB_OK);

	return;
}

bool RainInstancedShaderClass::SetShaderParameters(
	ID3D11DeviceContext* deviceContext,
	XMMATRIX worldMatrix,
	XMMATRIX viewMatrix,
	XMMATRIX projectionMatrix,
	ID3D11ShaderResourceView* texture,
	XMFLOAT3 neonColor, float intensity,
	XMFLOAT3 cameraPos, XMFLOAT2 rainSize,
	float fallOffset, XMFLOAT3 boxSize, float fogDensity)
{
	// 셰이더 매개변수 설정 코드 작성
	HRESULT result;
	D3D11_MAPPED_SUBRESOURCE mappedResource;
	MatrixBufferType* dataPtr;
	RainBuffer* rainPtr;
	RainVSBuffer* rainVSPtr;
	unsigned int bufferNumber;

	// 셰이더를 준비하기 위해 행렬들을 전치(Transpose)합니다.
	worldMatrix = XMMatrixTranspose(worldMatrix);
	viewMatrix = XMMatrixTranspose(viewMatrix);
	projectionMatrix = XMMatrixTranspose(projectionMatrix);

	// 쓰기 가능하도록 상수 버퍼를 잠급니다.
	result = deviceContext->Map(m_matrixBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mappedResource);
	if (FAILED(result))
	{
		return false;
	}

	// 상수 버퍼의 데이터에 대한 포인터를 가져옵니다.
	dataPtr = (MatrixBufferType*)mappedResource.pData;

	// 행렬들을 상수 버퍼에 복사합니다.
	dataPtr->world = worldMatrix;
	dataPtr->view = viewMatrix;
	dataPtr->projection = projectionMatrix;

	// 상수 버퍼를 잠금 해제합니다.
	deviceContext->Unmap(m_matrixBuffer, 0);

	// 빗줄기 상수 버퍼를 픽셀 셰이더에 설정합니다.
	// 쓰기 가능하도록 상수 버퍼를 잠급니다.
	result = deviceContext->Map(m_rainBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mappedResource);
	if (FAILED(result))
	{
		return false;
	}

	rainPtr = (RainBuffer*)mappedResource.pData;
	rainPtr->rainColor = neonColor;
	rainPtr->intensity = intensity;

	// 상수 버퍼를 잠금 해제합니다.
	deviceContext->Unmap(m_rainBuffer, 0);

	// 상수 버퍼(b2)에 카메라 위치(빌보드), 빗줄기 크기, 떨어진 거리, 상자 크기(카메라 중심 되돌리기)를 씁니다.
	result = deviceContext->Map(m_rainVSBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mappedResource);
	if (FAILED(result))
	{
		return false;
	}

	rainVSPtr = (RainVSBuffer*)mappedResource.pData;
	rainVSPtr->cameraPos = cameraPos;
	rainVSPtr->fallOffset = fallOffset;
	
	rainVSPtr->boxSize = boxSize;
	rainVSPtr->fogDensity = fogDensity;
	
	rainVSPtr->rainSize = rainSize;
	rainVSPtr->padding1 = XMFLOAT2(0.f, 0.f);

	// 상수 버퍼를 잠금 해제합니다.
	deviceContext->Unmap(m_rainVSBuffer, 0);

	// 버텍스 셰이더에 상수 버퍼를 설정합니다.
	bufferNumber = 0;
	deviceContext->VSSetConstantBuffers(bufferNumber, 1, &m_matrixBuffer);

	// 픽셀 셰이더에 상수 버퍼를 설정합니다.
	bufferNumber = 1;
	deviceContext->PSSetConstantBuffers(bufferNumber, 1, &m_rainBuffer);

	// 버텍스 셰이더에 b2 상수 버퍼를 설정합니다.
	bufferNumber = 2;
	deviceContext->VSSetConstantBuffers(bufferNumber, 1, &m_rainVSBuffer);

	// 픽셀 셰이더에 텍스처와 마스크를 설정합니다.
	deviceContext->PSSetShaderResources(0, 1, &texture);

	return true;
}

void RainInstancedShaderClass::RenderShader(ID3D11DeviceContext* deviceContext, int indexCount, int instanceCount)
{
	// 셰이더 렌더링 코드 작성

	deviceContext->IASetInputLayout(m_layout);
	deviceContext->VSSetShader(m_vertexShader, NULL, 0);
	deviceContext->PSSetShader(m_pixelShader, NULL, 0);
	deviceContext->PSSetSamplers(0, 1, &m_sampleState);
	//deviceContext->DrawIndexed(indexCount, 0, 0);
	deviceContext->DrawIndexedInstanced(indexCount, instanceCount, 0, 0, 0);
}