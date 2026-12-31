#include "FroxelFogClass.h"

FroxelFogClass::FroxelFogClass()
{
	m_computeShader = 0;
	m_accumulateShader = 0;
	m_buffer = 0;
	m_texture = 0;
	m_uav = 0;
	m_srv = 0;
	m_accumulateTexture = 0;
	m_accumulateUAV = 0;
	m_accumulateSRV = 0;
}

FroxelFogClass::FroxelFogClass(const FroxelFogClass&)
{
}

FroxelFogClass::~FroxelFogClass()
{
}

bool FroxelFogClass::Initialize(ID3D11Device* device, HWND hwnd)
{
	// 두 셰이더가 한 파일에 들어 있다. 진입점 이름만 다르다
	if (!InitializeShader(device, hwnd, L"FroxelFog.hlsl", "FroxelFogCS", &m_computeShader))
		return false;
	if (!InitializeShader(device, hwnd, L"FroxelFog.hlsl", "FroxelAccumulateCS", &m_accumulateShader))
		return false;

	// 같은 크기의 상자 묶음을 두 벌 만든다
	if (!InitializeTexture(device, &m_texture, &m_uav, &m_srv))
		return false;
	if (!InitializeTexture(device, &m_accumulateTexture, &m_accumulateUAV, &m_accumulateSRV))
		return false;

	return InitializeBuffer(device);
}

void FroxelFogClass::Shutdown()
{
	if (m_accumulateSRV) { m_accumulateSRV->Release(); m_accumulateSRV = 0; }
	if (m_accumulateUAV) { m_accumulateUAV->Release(); m_accumulateUAV = 0; }
	if (m_accumulateTexture) { m_accumulateTexture->Release(); m_accumulateTexture = 0; }
	if (m_srv) { m_srv->Release(); m_srv = 0; }
	if (m_uav) { m_uav->Release(); m_uav = 0; }
	if (m_texture) { m_texture->Release(); m_texture = 0; }
	if (m_buffer) { m_buffer->Release(); m_buffer = 0; }
	if (m_accumulateShader) { m_accumulateShader->Release(); m_accumulateShader = 0; }
	if (m_computeShader) { m_computeShader->Release(); m_computeShader = 0; }
}

bool FroxelFogClass::Compute(ID3D11DeviceContext* deviceContext,
	XMMATRIX viewMatrix, XMMATRIX projectionMatrix,
	XMFLOAT3 cameraPos, float maxDistance,
	XMFLOAT3 fogColor, float density, float scatter)
{
	HRESULT result;
	D3D11_MAPPED_SUBRESOURCE mappedResource;
	FroxelBufferType* dataPtr;
	XMFLOAT4X4 cameraToWorld;
	XMFLOAT4X4 projection;

	// 카메라의 방향과 기울기 꺼내기 (VolumetricFogShaderClass와 같은 방법)
	XMStoreFloat4x4(&cameraToWorld, XMMatrixInverse(nullptr, viewMatrix));
	XMStoreFloat4x4(&projection, projectionMatrix);

	result = deviceContext->Map(m_buffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mappedResource);
	if (FAILED(result))
	{
		return false;
	}

	dataPtr = (FroxelBufferType*)mappedResource.pData;
	dataPtr->cameraPos = cameraPos;
	dataPtr->tanHalfFov = 1.0f / projection._22;
	dataPtr->camRight = XMFLOAT3(cameraToWorld._11, cameraToWorld._12, cameraToWorld._13);
	dataPtr->aspect = projection._22 / projection._11;
	dataPtr->camUp = XMFLOAT3(cameraToWorld._21, cameraToWorld._22, cameraToWorld._23);
	dataPtr->maxDistance = maxDistance;
	dataPtr->camForward = XMFLOAT3(cameraToWorld._31, cameraToWorld._32, cameraToWorld._33);
	dataPtr->scatter = scatter;
	dataPtr->fogColor = fogColor;
	dataPtr->density = density;

	deviceContext->Unmap(m_buffer, 0);

	ID3D11UnorderedAccessView* nullUAV = nullptr;
	ID3D11ShaderResourceView* nullSRV = nullptr;

	// ===== 1단계: 상자마다 자기 것 담기. 일꾼 한 명이 상자 하나 =====
	deviceContext->CSSetShader(m_computeShader, nullptr, 0);
	deviceContext->CSSetConstantBuffers(0, 1, &m_buffer);
	deviceContext->CSSetUnorderedAccessViews(0, 1, &m_uav, nullptr);
	deviceContext->Dispatch(GRID_X / GROUP_SIZE, GRID_Y / GROUP_SIZE, GRID_Z);   // (20, 11, 64)
	deviceContext->CSSetUnorderedAccessViews(0, 1, &nullUAV, nullptr);           // 쓰기용 자리 비우기

	// ===== 2단계: 앞에서부터 더하기. 일꾼 한 명이 한 줄(64겹) =====
	deviceContext->CSSetShader(m_accumulateShader, nullptr, 0);
	deviceContext->CSSetShaderResources(0, 1, &m_srv);                           // 1단계의 결과를 읽는다 (CS t0)
	deviceContext->CSSetUnorderedAccessViews(0, 1, &m_accumulateUAV, nullptr);
	deviceContext->Dispatch(GRID_X / GROUP_SIZE, GRID_Y / GROUP_SIZE, 1);        // (20, 11, 1)
	deviceContext->CSSetUnorderedAccessViews(0, 1, &nullUAV, nullptr);
	deviceContext->CSSetShaderResources(0, 1, &nullSRV);                         // 읽기용 자리도 비우기

	return true;
}

ID3D11ShaderResourceView* FroxelFogClass::GetSRV()
{
	return m_accumulateSRV;   // 픽셀 셰이더는 다 더한 결과를 읽는다
}

bool FroxelFogClass::InitializeTexture(ID3D11Device* device,
	ID3D11Texture3D** texture, ID3D11UnorderedAccessView** uav, ID3D11ShaderResourceView** srv)
{
	HRESULT result;
	D3D11_TEXTURE3D_DESC textureDesc = {};

	// 상자들 만들기: 쓰기용 문과 읽기용 문을 둘 다 낼 것이라고 적는다
	textureDesc.Width = GRID_X;
	textureDesc.Height = GRID_Y;
	textureDesc.Depth = GRID_Z;
	textureDesc.MipLevels = 1;
	textureDesc.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
	textureDesc.Usage = D3D11_USAGE_DEFAULT;
	textureDesc.BindFlags = D3D11_BIND_UNORDERED_ACCESS | D3D11_BIND_SHADER_RESOURCE;

	result = device->CreateTexture3D(&textureDesc, NULL, texture);
	if (FAILED(result)) return false;
	
	// 쓰기용 문 (UAV). NULL을 넘기면 텍스처의 형식을 그대로 따른다
	result = device->CreateUnorderedAccessView(*texture, NULL, uav);
	if (FAILED(result)) return false;

	// 읽기용 문 (SRV)
	result = device->CreateShaderResourceView(*texture, NULL, srv);
	return SUCCEEDED(result);
}

bool FroxelFogClass::InitializeBuffer(ID3D11Device* device)
{
	D3D11_BUFFER_DESC bufferDesc = {};

	// 상수 버퍼 (CS b0): 프레임마다 CPU가 카메라 값을 새로 쓴다
	bufferDesc.Usage = D3D11_USAGE_DYNAMIC;
	bufferDesc.ByteWidth = sizeof(FroxelBufferType);
	bufferDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
	bufferDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;

	return SUCCEEDED(device->CreateBuffer(&bufferDesc, NULL, &m_buffer));
}

bool FroxelFogClass::InitializeShader(ID3D11Device* device, HWND hwnd, const WCHAR* filename,
	const char* entryPoint, ID3D11ComputeShader** shader)
{
	HRESULT result;
	ID3D10Blob* errorMessage = 0;
	ID3D10Blob* shaderBuffer = 0;

	// 컴퓨트 셰이더 컴파일 (cs_5_0)
	result = D3DCompileFromFile(filename, NULL, NULL, entryPoint, "cs_5_0", D3D10_SHADER_ENABLE_STRICTNESS, 0,
		&shaderBuffer, &errorMessage);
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

	result = device->CreateComputeShader(shaderBuffer->GetBufferPointer(), shaderBuffer->GetBufferSize(), NULL, shader);
	shaderBuffer->Release();
	shaderBuffer = 0;

	return SUCCEEDED(result);
}

void FroxelFogClass::OutputShaderErrorMessage(ID3D10Blob* errorMessage, HWND hwnd, const WCHAR* shaderFilename)
{
	ofstream fout;

	fout.open("shader-error.txt");
	fout.write((char*)errorMessage->GetBufferPointer(), errorMessage->GetBufferSize());
	fout.close();

	errorMessage->Release();
	errorMessage = 0;

	MessageBox(hwnd, L"Error compiling shader.  Check shader-error.txt for message.", shaderFilename, MB_OK);
}