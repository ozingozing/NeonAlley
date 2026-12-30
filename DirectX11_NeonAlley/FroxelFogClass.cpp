#include "FroxelFogClass.h"

FroxelFogClass::FroxelFogClass()
{
	m_computeShader = 0;
	m_buffer = 0;
	m_texture = 0;
	m_uav = 0;
	m_srv = 0;
}

FroxelFogClass::FroxelFogClass(const FroxelFogClass&)
{
}

FroxelFogClass::~FroxelFogClass()
{
}

bool FroxelFogClass::Initialize(ID3D11Device* device, HWND hwnd)
{
	if (!InitializeShader(device, hwnd, L"FroxelFog.hlsl"))
	{
		return false;
	}

	return InitializeTexture(device);
}

void FroxelFogClass::Shutdown()
{
	if (m_buffer)
	{
		m_buffer->Release();
		m_buffer = 0;
	}

	if (m_srv)
	{
		m_srv->Release();
		m_srv = 0;
	}

	if (m_uav)
	{
		m_uav->Release();
		m_uav = 0;
	}

	if (m_texture)
	{
		m_texture->Release();
		m_texture = 0;
	}

	if (m_computeShader)
	{
		m_computeShader->Release();
		m_computeShader = 0;
	}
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

	// 1. 돌릴 셰이더  2. 카메라 값과 결과를 적을 상자들
	deviceContext->CSSetShader(m_computeShader, nullptr, 0);
	deviceContext->CSSetConstantBuffers(0, 1, &m_buffer);
	deviceContext->CSSetUnorderedAccessViews(0, 1, &m_uav, nullptr);

	// 3. 부르기: 칸 수 ÷ 한 조의 인원 = 조의 수 (20, 11). 겹은 한 조가 한 겹씩이라 64
	deviceContext->Dispatch(GRID_X / GROUP_SIZE, GRID_Y / GROUP_SIZE, GRID_Z);

	// 4. 다 썼으면 쓰기용 자리를 비운다. 안 비우면 픽셀 셰이더에 꽂을 때 거절당한다
	ID3D11UnorderedAccessView* nullUAV = nullptr;
	deviceContext->CSSetUnorderedAccessViews(0, 1, &nullUAV, nullptr);

	return true;
}

ID3D11ShaderResourceView* FroxelFogClass::GetSRV()
{
	return m_srv;
}

bool FroxelFogClass::InitializeTexture(ID3D11Device* device)
{
	HRESULT result;
	D3D11_TEXTURE3D_DESC textureDesc = {};
	D3D11_BUFFER_DESC bufferDesc = {};

	// 상자들 만들기: 쓰기용 문과 읽기용 문을 둘 다 낼 것이라고 적는다
	textureDesc.Width = GRID_X;
	textureDesc.Height = GRID_Y;
	textureDesc.Depth = GRID_Z;
	textureDesc.MipLevels = 1;
	textureDesc.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
	textureDesc.Usage = D3D11_USAGE_DEFAULT;
	textureDesc.BindFlags = D3D11_BIND_UNORDERED_ACCESS | D3D11_BIND_SHADER_RESOURCE;

	result = device->CreateTexture3D(&textureDesc, NULL, &m_texture);
	if (FAILED(result))
	{
		return false;
	}

	// 쓰기용 문 (UAV). NULL을 넘기면 텍스처의 형식을 그대로 따른다
	result = device->CreateUnorderedAccessView(m_texture, NULL, &m_uav);
	if (FAILED(result))
	{
		return false;
	}

	// 읽기용 문 (SRV)
	result = device->CreateShaderResourceView(m_texture, NULL, &m_srv);
	if (FAILED(result))
	{
		return false;
	}

	// 상수 버퍼 (CS b0): 프레임마다 CPU가 카메라 값을 새로 쓴다
	bufferDesc.Usage = D3D11_USAGE_DYNAMIC;
	bufferDesc.ByteWidth = sizeof(FroxelBufferType);
	bufferDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
	bufferDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;

	result = device->CreateBuffer(&bufferDesc, NULL, &m_buffer);
	if (FAILED(result))
	{
		return false;
	}

	return true;
}


bool FroxelFogClass::InitializeShader(ID3D11Device* device, HWND hwnd, const WCHAR* filename)
{
	HRESULT result;
	ID3D10Blob* errorMessage = 0;
	ID3D10Blob* shaderBuffer = 0;

	// 컴퓨트 셰이더 컴파일 (cs_5_0)
	result = D3DCompileFromFile(filename, NULL, NULL, "FroxelFogCS", "cs_5_0", D3D10_SHADER_ENABLE_STRICTNESS, 0,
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

	result = device->CreateComputeShader(shaderBuffer->GetBufferPointer(), shaderBuffer->GetBufferSize(), NULL, &m_computeShader);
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