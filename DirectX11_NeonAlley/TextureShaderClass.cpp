////////////////////////////////////////////////////////////////////////////////
// 파일명: textureshaderclass.cpp
////////////////////////////////////////////////////////////////////////////////
#include "textureshaderclass.h"


// 클래스 생성자는 모든 포인터 변수를 null로 초기화합니다.
TextureShaderClass::TextureShaderClass()
{
	m_vertexShader = 0;
	m_pixelShader = 0;
	m_layout = 0;
	m_matrixBuffer = 0;
	m_uvBuffer = 0;
	m_lightBuffer = 0;
	m_shadowBuffer = 0;
	m_fogBuffer = 0;
	// 새로운 샘플러 변수가 클래스 생성자에서 null로 설정됩니다.
	m_sampleState = 0;
}


TextureShaderClass::TextureShaderClass(const TextureShaderClass& other)
{
}


TextureShaderClass::~TextureShaderClass()
{
}


// Initialize 함수는 텍스처 셰이더를 초기화합니다.
bool TextureShaderClass::Initialize(ID3D11Device* device, HWND hwnd)
{
	bool result;
	wchar_t vsFilename[128];
	wchar_t psFilename[128];
	int error;
	// 새로운 texture.vs와 texture.ps HLSL 파일들이 이 셰이더를 위해 로드됩니다.
		// 버텍스 셰이더 파일명을 설정합니다.
	error = wcscpy_s(vsFilename, 128, L"Texture.hlsl");
	if (error != 0)
	{
		return false;
	}

	// 픽셀 셰이더 파일명을 설정합니다.
	error = wcscpy_s(psFilename, 128, L"Texture.hlsl");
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
// Shutdown 함수는 셰이더 변수들을 해제하는 함수를 호출합니다.
void TextureShaderClass::Shutdown()
{
	// 버텍스 및 픽셀 셰이더와 관련 객체들을 종료합니다.
	ShutdownShader();

	return;
}

// Render 함수는 이제 텍스처 리소스에 대한 포인터인 texture라는 새로운 매개변수를 받습니다.
// 이 포인터는 셰이더가 텍스처를 설정하고 렌더링에 사용할 수 있도록 SetShaderParameters 함수로 전달됩니다.
bool TextureShaderClass::Render(ID3D11DeviceContext* deviceContext, int indexCount, XMMATRIX worldMatrix, XMMATRIX viewMatrix,
	XMMATRIX projectionMatrix,
	ID3D11ShaderResourceView* texture,
	XMFLOAT2 uvTiling, XMFLOAT3 cameraPos,
	float fogDensity, XMFLOAT3 fogColor,
	unsigned int startIndex, float emissive,
	ID3D11ShaderResourceView* normalMap)
{
	bool result;

	// 렌더링에 사용할 셰이더 매개변수를 설정합니다.
	result = SetShaderParameters(
		deviceContext,
		worldMatrix,
		viewMatrix,
		projectionMatrix,
		texture, uvTiling,
		cameraPos, fogDensity, fogColor, emissive,
		normalMap);
	if (!result)
	{
		return false;
	}

	// 이제 셰이더를 사용하여 준비된 버퍼를 렌더링합니다.
	RenderShader(deviceContext, indexCount, startIndex);

	return true;
}

bool TextureShaderClass::SetLights(
	ID3D11DeviceContext* device,
	XMFLOAT3 ambient, const PointLight* lights, int count)
{
	HRESULT result;
	D3D11_MAPPED_SUBRESOURCE mappedResource;
	LightBufferType* lightDataPtr;

	// 배열 밖에 쓰지 않도록 0 ~ MAX_LIGHTS 사이로 제한합니다.
	if (count < 0) count = 0;
	if (count > MAX_LIGHTS) count = MAX_LIGHTS;
	if (count > 0 && lights == nullptr) return false;

	result = device->Map(m_lightBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mappedResource);
	if(FAILED(result))
	{
		return false;
	}

	lightDataPtr = (LightBufferType*)mappedResource.pData;
	lightDataPtr->ambientColor = ambient;
	lightDataPtr->lightCount = count;

	for(int i = 0; i < count; i++)
	{
		lightDataPtr->pointLights[i] = lights[i];
	}
	for(int i = count; i < MAX_LIGHTS; i++)
	{
		lightDataPtr->pointLights[i] = {};
	}

	device->Unmap(m_lightBuffer, 0);

	device->PSSetConstantBuffers(2, 1, &m_lightBuffer);
	device->CSSetConstantBuffers(2, 1, &m_lightBuffer);   // ← 추가: 안개 상자도 같은 조명을 읽는다
	return true;
}

bool TextureShaderClass::SetShadows(ID3D11DeviceContext* deviceContext, const ShadowBox* shadows, int count)
{
	D3D11_MAPPED_SUBRESOURCE mappedResource;

	// 배열 밖에 쓰지 않도록 0 ~ MAX_SHADOWS 사이로 제한한다
	if (count < 0) count = 0;
	if (count > MAX_SHADOWS) count = MAX_SHADOWS;
	if (count > 0 && shadows == nullptr) return false;

	HRESULT result = deviceContext->Map(m_shadowBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mappedResource);
	if (FAILED(result))
	{
		return false;
	}

	ShadowBufferType* dataPtr = (ShadowBufferType*)mappedResource.pData;
	dataPtr->shadowCount = count;
	dataPtr->padding = XMFLOAT3(0.0f, 0.0f, 0.0f);
	for (int i = 0; i < count; i++)
	{
		dataPtr->shadows[i] = shadows[i];
	}

	deviceContext->Unmap(m_shadowBuffer, 0);

	deviceContext->PSSetConstantBuffers(5, 1, &m_shadowBuffer);

	return true;
}

// InitializeShader 함수는 텍스처 셰이더를 설정합니다.
bool TextureShaderClass::InitializeShader(ID3D11Device* device, HWND hwnd, WCHAR* vsFilename, WCHAR* psFilename)
{
	HRESULT result;
	ID3D10Blob* errorMessage;
	ID3D10Blob* vertexShaderBuffer;
	ID3D10Blob* pixelShaderBuffer;
	D3D11_INPUT_ELEMENT_DESC polygonLayout[5];
	unsigned int numElements;
	D3D11_BUFFER_DESC matrixBufferDesc;
	D3D11_BUFFER_DESC uvBufferDesc;
	D3D11_BUFFER_DESC lightBufferDesc;
	D3D11_BUFFER_DESC fogBufferDesc;
	// 이 함수에서 설정될 텍스처 샘플러의 설명을 담을 새로운 변수입니다.
	D3D11_SAMPLER_DESC samplerDesc;

	// 이 함수에서 사용할 포인터들을 null로 초기화합니다.
	errorMessage = 0;
	vertexShaderBuffer = 0;
	pixelShaderBuffer = 0;
	// 새로운 텍스처 버텍스 및 픽셀 셰이더를 로드합니다.
		// 버텍스 셰이더 코드를 컴파일합니다.
	result = D3DCompileFromFile(vsFilename, NULL, NULL, "TextureVertexShader", "vs_5_0", D3D10_SHADER_ENABLE_STRICTNESS, 0,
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
	result = D3DCompileFromFile(psFilename, NULL, NULL, "TexturePixelShader", "ps_5_0", D3D10_SHADER_ENABLE_STRICTNESS, 0,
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

	// 이제 색상 대신 텍스처 요소를 가지므로 입력 레이아웃이 변경되었습니다.
	// 첫 번째 위치 요소는 변경되지 않았지만, 두 번째 요소의 SemanticName과 Format이 TEXCOORD와 DXGI_FORMAT_R32G32_FLOAT로 변경되었습니다.
	// 이 두 가지 변경으로 ModelClass 정의와 셰이더 파일의 typedefs에 있는 새로운 VertexType과 이 레이아웃이 일치하게 됩니다.
		// 버텍스 입력 레이아웃 설명을 생성합니다.
		// 이 설정은 ModelClass의 VertexType 구조체 및 셰이더의 구조체와 일치해야 합니다.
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
	// 노멀: 점광원 계산에서 "이 면이 빛을 정면으로 받는지"를 판단하는 데 쓴다
	polygonLayout[2].SemanticName = "NORMAL";							// HLSL의 float3 normal : NORMAL 과 이름으로 짝지어짐
	polygonLayout[2].SemanticIndex = 0;									// NORMAL0 (노멀이 하나뿐이라 0)
	polygonLayout[2].Format = DXGI_FORMAT_R32G32B32_FLOAT;				// float 3개 = XMFLOAT3 normal
	polygonLayout[2].InputSlot = 0;										// 위치, UV와 같은 정점 버퍼(0번 슬롯)에 들어 있음
	polygonLayout[2].AlignedByteOffset = D3D11_APPEND_ALIGNED_ELEMENT;	// UV 바로 뒤 (위치 12 + UV 8 = 20바이트 지점)
	polygonLayout[2].InputSlotClass = D3D11_INPUT_PER_VERTEX_DATA;		// 정점마다 다른 값 (인스턴스마다가 아님)
	polygonLayout[2].InstanceDataStepRate = 0;							// 정점 데이터라서 0

	// 탄젠트(T), 바이노멀(B): 노멀과 모양이 같고 이름만 다르다
	polygonLayout[3] = polygonLayout[2];
	polygonLayout[3].SemanticName = "TANGENT";

	polygonLayout[4] = polygonLayout[2];
	polygonLayout[4].SemanticName = "BINORMAL";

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

	// UV 반복 횟수 상수 버퍼. 행렬 버퍼와 같은 방식이고 크기만 다르다
	uvBufferDesc.Usage = D3D11_USAGE_DYNAMIC;               // 매 프레임 CPU가 값을 바꾼다
	uvBufferDesc.ByteWidth = sizeof(UvBufferType);          // 16바이트 (16의 배수가 아니면 CreateBuffer가 실패한다)
	uvBufferDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;    // 상수 버퍼로 쓴다
	uvBufferDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;   // CPU가 Map으로 써넣을 수 있게
	uvBufferDesc.MiscFlags = 0;
	uvBufferDesc.StructureByteStride = 0;

	result = device->CreateBuffer(&uvBufferDesc, NULL, &m_uvBuffer);
	if (FAILED(result))
	{
		return false;
	}

	// 주변광 상수 버퍼. 행렬 버퍼와 같은 방식이고 크기만 다르다
	lightBufferDesc.Usage = D3D11_USAGE_DYNAMIC;               // 매 프레임 CPU가 값을 바꾼다
	lightBufferDesc.ByteWidth = sizeof(LightBufferType);          // 16바이트 (16의 배수가 아니면 CreateBuffer가 실패한다)
	lightBufferDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;    // 상수 버퍼로 쓴다
	lightBufferDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;   // CPU가 Map으로 써넣을 수 있게
	lightBufferDesc.MiscFlags = 0;
	lightBufferDesc.StructureByteStride = 0;
	result = device->CreateBuffer(&lightBufferDesc, NULL, &m_lightBuffer);
	if (FAILED(result))
	{
		return false;
	}
	m_lightBuffer->SetPrivateData(WKPDID_D3DDebugObjectName, sizeof("LightBuffer") - 1, "LightBuffer");

	// 접촉 그림자 버퍼: 조명 버퍼와 설정이 같고 크기만 다르다
	lightBufferDesc.ByteWidth = sizeof(ShadowBufferType);   // 16 + 32 x 32 = 1040바이트
	result = device->CreateBuffer(&lightBufferDesc, NULL, &m_shadowBuffer);
	if (FAILED(result))
	{
		return false;
	}
	m_shadowBuffer->SetPrivateData(WKPDID_D3DDebugObjectName, sizeof("ShadowBuffer") - 1, "ShadowBuffer");

	fogBufferDesc.Usage = D3D11_USAGE_DYNAMIC;               // 매 프레임 CPU가 값을 바꾼다
	fogBufferDesc.ByteWidth = sizeof(FogBufferType);          // 32바이트 = 16바이트 × 2줄 (16의 배수가 아니면 CreateBuffer가 실패한다)
	fogBufferDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;    // 상수 버퍼로 쓴다
	fogBufferDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;   // CPU가 Map으로 써넣을 수 있게
	fogBufferDesc.MiscFlags = 0;
	fogBufferDesc.StructureByteStride = 0;
	result = device->CreateBuffer(&fogBufferDesc, NULL, &m_fogBuffer);
	if (FAILED(result))
	{
		return false;
	}

	// 여기서 샘플러 상태 설명을 설정한 후 픽셀 셰이더에 전달할 수 있습니다.
	// 텍스처 샘플러 설명에서 가장 중요한 요소는 Filter입니다. Filter는 폴리곤 면에 텍스처의 최종 모습을 만들기 위해 어떤 픽셀을 사용하거나 결합할지를 결정합니다.
	// 여기서는 비스듬한 면도 또렷하게 보이도록 D3D11_FILTER_ANISOTROPIC(비등방성 필터)을 사용합니다.
	// 선형 보간(MIN_MAG_MIP_LINEAR)은 비스듬한 면을 가로세로 똑같이 흐리게 해서 간판 글자가 뭉개졌습니다.
	// AddressU와 AddressV는 Wrap으로 설정되어 좌표가 0.0f와 1.0f 사이에 머무르도록 보장합니다. 이 범위를 벗어나는 값은 감싸져서 0.0f와 1.0f 사이에 위치하게 됩니다.
	// 샘플러 상태 설명의 다른 모든 설정은 기본값입니다.
		// 텍스처 샘플러 상태 설명을 생성합니다.
	samplerDesc.Filter = D3D11_FILTER_ANISOTROPIC;            // 비등방성: 비스듬한 면에서 납작해진 방향으로 여러 번 읽어 또렷하게
	samplerDesc.AddressU = D3D11_TEXTURE_ADDRESS_WRAP;        // U(가로) Wrap: 0~1을 넘으면 처음부터 다시 반복 (벽돌, 아스팔트를 이어 깔 때)
	samplerDesc.AddressV = D3D11_TEXTURE_ADDRESS_WRAP;        // V(세로) 위와 같음
	samplerDesc.AddressW = D3D11_TEXTURE_ADDRESS_WRAP;        // W(깊이) 3D 텍스처용이라 여기서는 안 쓰임
	samplerDesc.MipLODBias = 0.0f;                            // 밉맵 단계 조절. 0 = 그대로, +면 더 흐린 단계, -면 더 선명한 단계
	samplerDesc.MaxAnisotropy = 8;                            // 한 픽셀에 최대 몇 번 나눠 읽을지 (1~16). 클수록 또렷하지만 GPU 비용이 든다
	samplerDesc.ComparisonFunc = D3D11_COMPARISON_ALWAYS;     // 그림자 맵처럼 값을 비교하는 필터에서만 쓰임
	samplerDesc.BorderColor[0] = 0;                           // 0~1 밖을 채울 색 RGBA. 주소 모드가 BORDER일 때만 쓰임
	samplerDesc.BorderColor[1] = 0;
	samplerDesc.BorderColor[2] = 0;
	samplerDesc.BorderColor[3] = 0;
	samplerDesc.MinLOD = 0;                                   // 쓸 수 있는 가장 선명한 밉맵 단계 (0 = 원본 크기)
	samplerDesc.MaxLOD = D3D11_FLOAT32_MAX;                   // 쓸 수 있는 가장 흐린 밉맵 단계 (제한 없음)

	// 텍스처 샘플러 상태를 생성합니다.
	result = device->CreateSamplerState(&samplerDesc, &m_sampleState);
	if (FAILED(result))
	{
		return false;
	}

	return true;
}
// ShutdownShader 함수는 TextureShaderClass에서 사용된 모든 변수들을 해제합니다.
void TextureShaderClass::ShutdownShader()
{
	// ShutdownShader 함수는 이제 초기화 중에 생성된 새로운 샘플러 상태를 해제합니다.
		// 샘플러 상태를 해제합니다.
	if (m_sampleState)
	{
		m_sampleState->Release();
		m_sampleState = 0;
	}

	if (m_fogBuffer)
	{
		m_fogBuffer->Release();
		m_fogBuffer = 0;
	}

	if (m_shadowBuffer)
	{
		m_shadowBuffer->Release();
		m_shadowBuffer = 0;
	}

	// 주변광 상수 버퍼를 해제합니다.
	if (m_lightBuffer)
	{
		m_lightBuffer->Release();
		m_lightBuffer = 0;
	}

	// UV 상수 버퍼를 해제합니다.
	if (m_uvBuffer)
	{
		m_uvBuffer->Release();
		m_uvBuffer = 0;
	}

	// 행렬 상수 버퍼를 해제합니다.
	if (m_matrixBuffer)
	{
		m_matrixBuffer->Release();
		m_matrixBuffer = 0;
	}

	// 레이아웃을 해제합니다.
	if (m_layout)
	{
		m_layout->Release();
		m_layout = 0;
	}

	// 픽셀 셰이더를 해제합니다.
	if (m_pixelShader)
	{
		m_pixelShader->Release();
		m_pixelShader = 0;
	}

	// 버텍스 셰이더를 해제합니다.
	if (m_vertexShader)
	{
		m_vertexShader->Release();
		m_vertexShader = 0;
	}

	return;
}
// OutputShaderErrorMessage는 HLSL 셰이더를 로드할 수 없을 때 오류를 텍스트 파일에 기록합니다.
void TextureShaderClass::OutputShaderErrorMessage(ID3D10Blob* errorMessage, HWND hwnd, WCHAR* shaderFilename)
{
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
// SetShaderParameters 함수는 이제 텍스처 리소스에 대한 포인터를 입력으로 받아서,
// 새로운 텍스처 리소스 포인터를 사용하여 셰이더에 할당합니다.
// 버퍼 렌더링이 발생하기 전에 텍스처가 설정되어야 함에 유의하세요.
bool TextureShaderClass::SetShaderParameters(
	ID3D11DeviceContext* deviceContext,
	XMMATRIX worldMatrix,
	XMMATRIX viewMatrix,
	XMMATRIX projectionMatrix,
	ID3D11ShaderResourceView* texture,
	XMFLOAT2 uvTiling, XMFLOAT3 cameraPos,
	float fogDensity, XMFLOAT3 fogColor, float emissive,
	ID3D11ShaderResourceView* normalMap)
{
	HRESULT result;
	D3D11_MAPPED_SUBRESOURCE mappedResource;
	MatrixBufferType* dataPtr;
	FogBufferType* fogDataPtr;
	UvBufferType* uvDataPtr;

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

	// UV 상수 버퍼를 잠금합니다.
	result = deviceContext->Map(m_uvBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mappedResource);
	if (FAILED(result))
	{
		return false;
	}

	// UV 상수 버퍼의 데이터에 대한 포인터를 가져옵니다.
	uvDataPtr = (UvBufferType*)mappedResource.pData;

	// UV 반복 횟수를 상수 버퍼에 복사합니다.
	uvDataPtr->uvTiling = uvTiling;
	uvDataPtr->padding = XMFLOAT2(0.0f, 0.0f);

	// UV 상수 버퍼를 잠금 해제합니다.
	deviceContext->Unmap(m_uvBuffer, 0);

	// Fog 상수 버퍼를 잠금
	result = deviceContext->Map(m_fogBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mappedResource);
	if (FAILED(result))
	{
		return false;
	}

	// 안개 상수 버퍼의 데이터에 대한 포인터를 가져옵니다.
	fogDataPtr = (FogBufferType*)mappedResource.pData;

	// 카메라 위치, 안개 밀도, 안개색을 상수 버퍼에 복사합니다.
	fogDataPtr->cameraPos = cameraPos;
	fogDataPtr->fogColor = fogColor;
	fogDataPtr->fogDensity = fogDensity;
	fogDataPtr->emissive = emissive;

	// 안개 상수 버퍼를 잠금 해제합니다.
	deviceContext->Unmap(m_fogBuffer, 0);


	// 버텍스 셰이더에서 상수 버퍼의 위치를 설정합니다.
	bufferNumber = 0;

	// 최종적으로 업데이트된 값을 가진 상수 버퍼를 버텍스 셰이더에 설정합니다.
	deviceContext->VSSetConstantBuffers(bufferNumber, 1, &m_matrixBuffer);

	// UV 상수 버퍼를 버텍스 셰이더에 설정합니다.
	bufferNumber = 1;
	deviceContext->VSSetConstantBuffers(bufferNumber, 1, &m_uvBuffer);

	// Fog 상수 버퍼를 픽셀 셰이더에 설정합니다
	bufferNumber = 3;
	deviceContext->PSSetConstantBuffers(bufferNumber, 1, &m_fogBuffer);
	
	// SetShaderParameters 함수는 이제 픽셀 셰이더에 텍스처를 설정하는 기능을 포함하도록 이전 튜토리얼에서 수정되었습니다.
		// 픽셀 셰이더에 셰이더 텍스처 리소스를 설정합니다.
	deviceContext->PSSetShaderResources(0, 1, &texture);
	deviceContext->PSSetShaderResources(1, 1, &normalMap);   // t1: 노멀맵

	return true;
}
// RenderShader는 폴리곤을 렌더링하기 위해 셰이더 테크닉을 호출합니다.
void TextureShaderClass::RenderShader(ID3D11DeviceContext* deviceContext, int indexCount, unsigned int startIndex)
{
	// 버텍스 입력 레이아웃을 설정합니다.
	deviceContext->IASetInputLayout(m_layout);

	// 이 삼각형을 렌더링하는 데 사용될 버텍스 및 픽셀 셰이더를 설정합니다.
	deviceContext->VSSetShader(m_vertexShader, NULL, 0);
	deviceContext->PSSetShader(m_pixelShader, NULL, 0);
	// RenderShader 함수는 렌더링하기 전에 픽셀 셰이더에 샘플러 상태를 설정하는 기능이 추가되었습니다.
		// 픽셀 셰이더에 샘플러 상태를 설정합니다.
	deviceContext->PSSetSamplers(0, 1, &m_sampleState);

	// 삼각형을 렌더링합니다.
	deviceContext->DrawIndexed(indexCount, startIndex, 0);

	return;
}