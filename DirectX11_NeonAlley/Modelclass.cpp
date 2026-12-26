////////////////////////////////////////////////////////////////////////////////
// filename: modelclass.cpp
////////////////////////////////////////////////////////////////////////////////
#include "modelclass.h"

#define CIRCLE_SEGMENTS 30

std::map<std::string, std::weak_ptr<TextureClass>> ModelClass::s_textureCache;

// 클래스 생성자는 정점 및 인덱스 버퍼 포인터를 null로 초기화합니다.
ModelClass::ModelClass()
{
	textureCount = 0;

	m_vertexBuffer = 0;
	m_indexBuffer = 0;

	m_model = 0;
	m_modelIndices = 0;
	m_indexCount = 0;
	m_vertexCount = 0;

	m_hasEmbeddedTexture = false;
	m_embeddedCompressed = false;
	m_embeddedWidth = 0;
	m_embeddedHeight = 0;
	m_texturePath = "";
}


ModelClass::ModelClass(const ModelClass& other)
{
}


ModelClass::~ModelClass()
{
}

// Shutdown 함수는 정점 및 인덱스 버퍼 종료 함수를 호출합니다.
void ModelClass::Shutdown()
{
	// Release the model texture.
	ReleaseTexture();
	/*
	* Shutdown 함수는 이제 초기화 중에 로드되었던 텍스처 객체를
	* 해제하기 위해 새로운 비공개(private) 함수를 호출합니다.
	*/
	ReleaseModel();
	// 정점 및 인덱스 버퍼를 종료합니다.
	ShutdownBuffers();

	return;
}

// Render 함수는 ApplicationClass::Render 함수에서 호출됩니다.
// 이 함수는 RenderBuffers를 호출하여 정점 및 인덱스 버퍼를 그래픽 파이프라인에 배치하고,
// 컬러 셰이더가 이들을 렌더링할 수 있도록 준비합니다.
void ModelClass::Render(ID3D11DeviceContext* deviceContext)
{
	// 정점 및 인덱스 버퍼를 그래픽 파이프라인에 배치하여 그리기를 준비합니다.
	RenderBuffers(deviceContext);

	return;
}

// GetIndexCount는 모델의 인덱스 수를 반환합니다.
// 컬러 셰이더는 이 모델을 그리기 위해 이 정보가 필요합니다.
int ModelClass::GetIndexCount()
{
	return m_indexCount;
}

/*
* GetTexture는 모델의 텍스처 리소스를 반환하는 새로운 함수입니다.
* 텍스처 셰이더는 이 모델을 렌더링하기 위해 이 텍스처에 접근해야 합니다.
*/
ID3D11ShaderResourceView* ModelClass::GetTexture(int index)
{
	if (index < 0) return nullptr;   // 노멀맵이 없는 재질
	return m_Textures[index]->GetTexture();
}

ID3D11ShaderResourceView* ModelClass::GetTexture()
{
	return m_Textures[0]->GetTexture();
}

int ModelClass::GetSubMeshCount()
{
	return (int)m_subMeshes.size();
}

const ModelClass::SubMesh& ModelClass::GetSubMesh(int index)
{
	return m_subMeshes[index];
}

bool ModelClass::InitializeModel(ID3D11Device* device, ID3D11DeviceContext* deviceContext, char* modelFilename)
{
	bool result;

	std::string fileName = modelFilename;
	std::string ext;

	size_t dotPos = fileName.find_last_of('.');
	if (dotPos != std::string::npos)
	{
		ext = fileName.substr(dotPos);
		for (char& c : ext)
			c = static_cast<char>(tolower(c));
	}

	if (ext == ".txt")
	{
		result = LoadModel_txt(modelFilename);
		if (!result)
			return false;

		// Calculate the tangent and binormal vectors for the model.
		CalculateModelVectors();

		result = InitializeBuffers_txt(device);
		if (!result)
			return false;
	}
	else if (ext == ".fbx" || ext == ".obj")
	{
		result = LoadModel_fbx(modelFilename);
		if (!result)
			return false;

		result = InitializeBuffers_fbx(device);
		if (!result)
			return false;
	}
	else
	{
		return false;
	}

	return true;
}

bool ModelClass::ProcessTextures(ID3D11Device* device, ID3D11DeviceContext* deviceContext, const std::vector<char*>& filenames)
{
	// 모델 파일에 적힌 텍스처가 있으면 그것을, 없으면 인자로 받은 파일을 쓴다
	std::vector<std::string> paths;
	for (const TempTextureData& data : m_tempTextureList)
		paths.push_back(data.path);
	if (paths.empty())
		paths.assign(filenames.begin(), filenames.end());

	for (const std::string& path : paths)
	{
		// 다른 모델이 이미 읽은 텍스처면 같이 쓴다
		std::shared_ptr<TextureClass> texture = s_textureCache[path].lock();
		if (!texture)
		{
			// 마지막으로 쓰던 모델이 놓는 순간 Shutdown까지 저절로 된다
			texture = std::shared_ptr<TextureClass>
				(new TextureClass, [](TextureClass* t) {
					t->Shutdown(); delete t;
				}
			);
			if (!texture->Initialize(device, deviceContext, const_cast<char*>(path.c_str())))
				return false;
			s_textureCache[path] = texture;
		}
		m_Textures.push_back(texture);
	}

	return true;
}

// InitializeBuffers 함수는 정점 및 인덱스 버퍼를 생성하는 곳입니다.
// 일반적으로는 모델 파일에서 데이터를 읽어와 버퍼를 생성하지만,
// 이 튜토리얼에서는 단일 삼각형이므로 정점 및 인덱스 데이터를 수동으로 설정합니다.
bool ModelClass::InitializeBuffers_fbx(ID3D11Device* device)
{
	VertexType* vertices;
	unsigned long* indices;
	D3D11_BUFFER_DESC vertexBufferDesc, indexBufferDesc;
	D3D11_SUBRESOURCE_DATA vertexData, indexData;
	HRESULT result;
	int i;

	// Create the vertex array
	vertices = new VertexType[m_vertexCount];
	// Create the index array
	indices = new unsigned long[m_indexCount];
	// Load rhe vertex and index array with data.
	for (i = 0; i < m_vertexCount; i++)
	{
		vertices[i].position = XMFLOAT3(m_model[i].x, m_model[i].y, m_model[i].z);
		vertices[i].texture = XMFLOAT2(m_model[i].tu, m_model[i].tv);
		vertices[i].normal = XMFLOAT3(m_model[i].nx, m_model[i].ny, m_model[i].nz);
		vertices[i].tangent = XMFLOAT3(m_model[i].tx, m_model[i].ty, m_model[i].tz);
		vertices[i].binormal = XMFLOAT3(m_model[i].bx, m_model[i].by, m_model[i].bz);
	}
	for (int i = 0; i < m_indexCount; i++)
	{
		indices[i] = m_modelIndices[i];
	}

	// 정점 및 인덱스 배열이 채워졌으므로 이제 이를 사용하여 정점 버퍼와 인덱스 버퍼를 생성할 수 있습니다.
	// 두 버퍼를 생성하는 방식은 동일합니다. 먼저 버퍼에 대한 설명(description)을 채웁니다.
	// 설명에서 ByteWidth(버퍼의 크기)와 BindFlags(버퍼의 타입)가 올바르게 채워졌는지 확인해야 합니다.
	// 설명이 채워진 후에는 이전에 생성한 정점 또는 인덱스 배열을 가리킬 서브리소스 포인터도 채워야 합니다.
	// 설명과 서브리소스 포인터를 사용하여 D3D 장치를 이용해 CreateBuffer를 호출하면 새 버퍼에 대한 포인터가 반환됩니다.
	// 정적 정점 버퍼의 설명을 설정합니다.
	vertexBufferDesc.Usage = D3D11_USAGE_DEFAULT;
	vertexBufferDesc.ByteWidth = sizeof(VertexType) * m_vertexCount;
	vertexBufferDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
	vertexBufferDesc.CPUAccessFlags = 0;
	vertexBufferDesc.MiscFlags = 0;
	vertexBufferDesc.StructureByteStride = 0;

	// 서브리소스 구조체에 정점 데이터에 대한 포인터를 제공합니다.
	vertexData.pSysMem = vertices;
	vertexData.SysMemPitch = 0;
	vertexData.SysMemSlicePitch = 0;

	// 이제 정점 버퍼를 생성합니다.
	result = device->CreateBuffer(&vertexBufferDesc, &vertexData, &m_vertexBuffer);
	if (FAILED(result))
	{
		return false;
	}

	// 정적 인덱스 버퍼의 설명을 설정합니다.
	indexBufferDesc.Usage = D3D11_USAGE_DEFAULT;
	indexBufferDesc.ByteWidth = sizeof(unsigned long) * m_indexCount;
	indexBufferDesc.BindFlags = D3D11_BIND_INDEX_BUFFER;
	indexBufferDesc.CPUAccessFlags = 0;
	indexBufferDesc.MiscFlags = 0;
	indexBufferDesc.StructureByteStride = 0;

	// 서브리소스 구조체에 인덱스 데이터에 대한 포인터를 제공합니다.
	indexData.pSysMem = indices;
	indexData.SysMemPitch = 0;
	indexData.SysMemSlicePitch = 0;

	// 인덱스 버퍼를 생성합니다.
	result = device->CreateBuffer(&indexBufferDesc, &indexData, &m_indexBuffer);
	if (FAILED(result))
	{
		return false;
	}

	// 정점 버퍼와 인덱스 버퍼가 생성되고 로드되었으므로, 더 이상 필요하지 않은 정점 및 인덱스 배열을 해제합니다.
	// 데이터가 버퍼에 복사되었기 때문입니다.
	// 이제 정점 및 인덱스 배열을 해제합니다.
	delete[] vertices;
	vertices = 0;

	delete[] indices;
	indices = 0;

	return true;
}

bool ModelClass::InitializeBuffers_txt(ID3D11Device* device)
{
	VertexType* vertices;
	unsigned long* indices;
	D3D11_BUFFER_DESC vertexBufferDesc, indexBufferDesc;
	D3D11_SUBRESOURCE_DATA vertexData, indexData;
	HRESULT result;
	int i;

	// Create the vertex array
	vertices = new VertexType[m_vertexCount];
	// Create the index array
	indices = new unsigned long[m_indexCount];
	// Load rhe vertex and index array with data.
	for (i = 0; i < m_vertexCount; i++)
	{
		vertices[i].position = XMFLOAT3(m_model[i].x, m_model[i].y, m_model[i].z);
		vertices[i].texture = XMFLOAT2(m_model[i].tu, m_model[i].tv);
		vertices[i].normal = XMFLOAT3(m_model[i].nx, m_model[i].ny, m_model[i].nz);
		vertices[i].tangent = XMFLOAT3(m_model[i].tx, m_model[i].ty, m_model[i].tz);
		vertices[i].binormal = XMFLOAT3(m_model[i].bx, m_model[i].by, m_model[i].bz);

		indices[i] = i;
	}

	// 정점 및 인덱스 배열이 채워졌으므로 이제 이를 사용하여 정점 버퍼와 인덱스 버퍼를 생성할 수 있습니다.
	// 두 버퍼를 생성하는 방식은 동일합니다. 먼저 버퍼에 대한 설명(description)을 채웁니다.
	// 설명에서 ByteWidth(버퍼의 크기)와 BindFlags(버퍼의 타입)가 올바르게 채워졌는지 확인해야 합니다.
	// 설명이 채워진 후에는 이전에 생성한 정점 또는 인덱스 배열을 가리킬 서브리소스 포인터도 채워야 합니다.
	// 설명과 서브리소스 포인터를 사용하여 D3D 장치를 이용해 CreateBuffer를 호출하면 새 버퍼에 대한 포인터가 반환됩니다.
	// 정적 정점 버퍼의 설명을 설정합니다.
	vertexBufferDesc.Usage = D3D11_USAGE_DEFAULT;
	vertexBufferDesc.ByteWidth = sizeof(VertexType) * m_vertexCount;
	vertexBufferDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
	vertexBufferDesc.CPUAccessFlags = 0;
	vertexBufferDesc.MiscFlags = 0;
	vertexBufferDesc.StructureByteStride = 0;

	// 서브리소스 구조체에 정점 데이터에 대한 포인터를 제공합니다.
	vertexData.pSysMem = vertices;
	vertexData.SysMemPitch = 0;
	vertexData.SysMemSlicePitch = 0;

	// 이제 정점 버퍼를 생성합니다.
	result = device->CreateBuffer(&vertexBufferDesc, &vertexData, &m_vertexBuffer);
	if (FAILED(result))
	{
		return false;
	}

	// 정적 인덱스 버퍼의 설명을 설정합니다.
	indexBufferDesc.Usage = D3D11_USAGE_DEFAULT;
	indexBufferDesc.ByteWidth = sizeof(unsigned long) * m_indexCount;
	indexBufferDesc.BindFlags = D3D11_BIND_INDEX_BUFFER;
	indexBufferDesc.CPUAccessFlags = 0;
	indexBufferDesc.MiscFlags = 0;
	indexBufferDesc.StructureByteStride = 0;

	// 서브리소스 구조체에 인덱스 데이터에 대한 포인터를 제공합니다.
	indexData.pSysMem = indices;
	indexData.SysMemPitch = 0;
	indexData.SysMemSlicePitch = 0;

	// 인덱스 버퍼를 생성합니다.
	result = device->CreateBuffer(&indexBufferDesc, &indexData, &m_indexBuffer);
	if (FAILED(result))
	{
		return false;
	}

	// 정점 버퍼와 인덱스 버퍼가 생성되고 로드되었으므로, 더 이상 필요하지 않은 정점 및 인덱스 배열을 해제합니다.
	// 데이터가 버퍼에 복사되었기 때문입니다.
	// 이제 정점 및 인덱스 배열을 해제합니다.
	delete[] vertices;
	vertices = 0;

	delete[] indices;
	indices = 0;

	return true;
}

// ShutdownBuffers 함수는 InitializeBuffers 함수에서 생성된 정점 및 인덱스 버퍼를 단순히 해제합니다.
void ModelClass::ShutdownBuffers()
{
	// 인덱스 버퍼를 해제합니다.
	if (m_indexBuffer)
	{
		m_indexBuffer->Release();
		m_indexBuffer = 0;
	}

	// 정점 버퍼를 해제합니다.
	if (m_vertexBuffer)
	{
		m_vertexBuffer->Release();
		m_vertexBuffer = 0;
	}

	return;
}

// RenderBuffers는 Render 함수에서 호출됩니다.
// 이 함수의 목적은 정점 및 인덱스 버퍼를 GPU의 입력 어셈블러에 활성화하는 것입니다.
// GPU에 활성 정점 버퍼가 있으면 셰이더를 사용하여 해당 버퍼를 렌더링할 수 있습니다.
// 이 함수는 또한 버퍼를 어떻게 그릴지(예: 삼각형, 선, 팬 등) 정의합니다.
// 이 튜토리얼에서는 정점 및 인덱스 버퍼를 입력 어셈블러에 활성화하고,
// IASetPrimitiveTopology DirectX 함수를 사용하여 버퍼가 삼각형으로 그려져야 함을 GPU에 알려줍니다.
void ModelClass::RenderBuffers(ID3D11DeviceContext* deviceContext)
{
	unsigned int stride;
	unsigned int offset;


	// 정점 버퍼의 스트라이드와 오프셋을 설정합니다.
	stride = sizeof(VertexType);
	offset = 0;

	// 렌더링할 수 있도록 정점 버퍼를 입력 어셈블러에 활성화합니다.
	deviceContext->IASetVertexBuffers(0, 1, &m_vertexBuffer, &stride, &offset);

	// 렌더링할 수 있도록 인덱스 버퍼를 입력 어셈블러에 활성화합니다.
	deviceContext->IASetIndexBuffer(m_indexBuffer, DXGI_FORMAT_R32_UINT, 0);

	// 이 정점 버퍼에서 렌더링되어야 할 기본 도형의 타입을 설정합니다. 이 경우 삼각형입니다.
	deviceContext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

	return;
}

//The ReleaseTexture function will release the texture object that was created and loaded during the LoadTexture function.
void ModelClass::ReleaseTexture()
{
	m_Textures.clear();   // 마지막으로 쓰던 모델이면 여기서 텍스처가 지워진다
	return;
}

// 이 함수는 텍스트 파일에서 모델 데이터를
// m_model 배열 변수로 불러오는 기능을 담당하는
// 새로운 LoadModel 함수입니다.
// 먼저 텍스트 파일을 열고 정점 개수를 읽어옵니다.
// 정점 개수를 읽어온 후에는 ModelType 배열을 생성하고
// 각 행을 배열에 읽어들입니다.
// 이제 이 함수에서 정점 개수와 인덱스 개수가 모두 설정됩니다.
bool ModelClass::LoadModel_fbx(char* filename)
{
	Assimp::Importer importer;
	const aiScene* pScene = importer.ReadFile(filename,
		aiProcess_Triangulate |            // 모든 폴리곤을 삼각형으로 변환
		aiProcess_ConvertToLeftHanded |    // DX11의 왼손 좌표계로 변환
		aiProcess_GenSmoothNormals |       // 법선이 없으면 생성
		aiProcess_CalcTangentSpace |       // 탄젠트 공간 계산 (노멀맵용)
		aiProcess_JoinIdenticalVertices    // 똑같은 정점은 하나로 합치기
	);

	if (!pScene || pScene->mFlags & AI_SCENE_FLAGS_INCOMPLETE || !pScene->mRootNode)
	{
		return false;
	}

	// 모델 파일이 있는 폴더. 텍스처 경로는 이 폴더 기준으로 적혀 있다
	// 1. 전체 경로를 받는다
	// EX) folder = "../Resource/buildings/building_A.obj"
	std::string folder = filename;
	// 2. 마지막 /가 몇 번째 글자인지 찾는다
	// EX) ../Resource/buildings/building_A.obj
	size_t slash = folder.find_last_of("/\\");
	// 3. 처음부터 거기까지만 남긴다
	// EX) "../Resource/buildings/"
	folder = (slash == std::string::npos) ? "" : folder.substr(0, slash + 1);

	// 1. 메시(재질별 조각)를 모두 더해 전체 크기를 구한다
	m_vertexCount = 0;
	m_indexCount = 0;
	for (unsigned int m = 0; m < pScene->mNumMeshes; m++)
	{
		m_vertexCount += pScene->mMeshes[m]->mNumVertices;
		m_indexCount += pScene->mMeshes[m]->mNumFaces * 3;
	}

	m_model = new ModelType[m_vertexCount]();
	m_modelIndices = new unsigned long[m_indexCount];
	m_tempTextureList.clear();
	m_subMeshes.clear();

	// 2. 메시를 하나씩 이어 붙이면서 목차(SubMesh)를 적는다
	unsigned int vertexStart = 0;
	unsigned int indexStart = 0;
	for (unsigned int m = 0; m < pScene->mNumMeshes; m++)
	{
		const aiMesh* mesh = pScene->mMeshes[m];

		for (unsigned int i = 0; i < mesh->mNumVertices; i++)
		{
			ModelType& v = m_model[vertexStart + i];
			v.x = mesh->mVertices[i].x;
			v.y = mesh->mVertices[i].y;
			v.z = mesh->mVertices[i].z;

			if (mesh->HasTextureCoords(0))
			{
				v.tu = mesh->mTextureCoords[0][i].x;
				v.tv = mesh->mTextureCoords[0][i].y;
			}
			if (mesh->HasNormals())
			{
				v.nx = mesh->mNormals[i].x;
				v.ny = mesh->mNormals[i].y;
				v.nz = mesh->mNormals[i].z;
			}
			if (mesh->HasTangentsAndBitangents())
			{
				v.tx = mesh->mTangents[i].x;
				v.ty = mesh->mTangents[i].y;
				v.tz = mesh->mTangents[i].z;
				// B는 텍스처에서 아래(+v)를 향해야 DX 노멀맵과 맞는다.
				// Assimp 6은 반대로 주므로 뒤집는다
				v.bx = -mesh->mBitangents[i].x;
				v.by = -mesh->mBitangents[i].y;
				v.bz = -mesh->mBitangents[i].z;
			}
		}

		// 정점을 이어 붙였으니, 정점 번호도 앞에 있는 개수만큼 밀어 준다
		unsigned int count = 0;
		for (unsigned int f = 0; f < mesh->mNumFaces; f++)
		{
			const aiFace& face = mesh->mFaces[f];
			if (face.mNumIndices != 3) continue;

			for (int k = 0; k < 3; k++)
			{
				m_modelIndices[indexStart + count] = vertexStart + face.mIndices[k];
				count++;
			}
		}

		// 이 재질의 색 텍스처
		aiString texPath;
		const aiMaterial* material = pScene->mMaterials[mesh->mMaterialIndex];
		if (material->GetTexture(aiTextureType_DIFFUSE, 0, &texPath) != AI_SUCCESS)
		{
			return false;   // 색 텍스처가 없는 재질은 아직 지원하지 않는다
		}

		TempTextureData tempData = {};
		tempData.isEmbedded = false;
		tempData.path = folder + texPath.C_Str();
		m_tempTextureList.push_back(tempData);

		// 목차 한 줄: 몇 번부터, 몇 개, 몇 번 텍스처
		SubMesh subMesh;
		subMesh.startIndex = indexStart;
		subMesh.indexCount = count;
		subMesh.textureIndex = (int)m_tempTextureList.size() - 1;

		aiString matName;
		material->Get(AI_MATKEY_NAME, matName);
		// 스스로 빛나는 재질: 창문은 은은하게, 가로등은 번질 만큼 밝게
		std::string materialName = matName.C_Str();
		subMesh.emissive = 0.0f;
		if (materialName == "glass_lit") subMesh.emissive = 3.0f;
		if (materialName == "lamp_lit")  subMesh.emissive = 8.0f;

		// 노멀맵: 색 텍스처와 이름이 짝이다 (..._diff_2k.jpg ↔ ..._nor_dx_2k.png)
		subMesh.normalIndex = -1;
		size_t suffix = tempData.path.rfind("_diff_2k.jpg");
		if (suffix != std::string::npos)
		{
			tempData.path.replace(suffix, std::string::npos, "_nor_dx_2k.png");
			m_tempTextureList.push_back(tempData);
			subMesh.normalIndex = (int)m_tempTextureList.size() - 1;
		}

		m_subMeshes.push_back(subMesh);

		vertexStart += mesh->mNumVertices;
		indexStart += count;   // 다음 재질의 시작 번호
	}
	m_indexCount = indexStart;

	return true;
}

bool ModelClass::LoadModel_txt(char* filename)
{
	ifstream fin;
	char input;
	int i;

	// Open the model file.
	fin.open(filename);

	// if it could not open the file then exit.
	if (fin.fail())
	{
		return false;
	}

	// Read up to the value of vertex count.
	fin.get(input);
	while (input != ':')
	{
		fin.get(input);
	}

	// Read in the vertex count.
	fin >> m_vertexCount;

	// Set the number of indices to be the same as the vertex count.
	m_indexCount = m_vertexCount;
	m_modelIndices = new unsigned long[m_indexCount];
	if (!m_modelIndices) return false;

	// Create the model using the vertex count that was read in.
	m_model = new ModelType[m_vertexCount];

	// Read up to the beginning of the data.
	fin.get(input);
	while (input != ':')
	{
		fin.get(input);
	}
	fin.get(input);
	fin.get(input);

	// Read in the vertex data.
	for (i = 0; i < m_vertexCount; i++)
	{
		fin >> m_model[i].x >> m_model[i].y >> m_model[i].z;
		fin >> m_model[i].tu >> m_model[i].tv;
		fin >> m_model[i].nx >> m_model[i].ny >> m_model[i].nz;
	}

	// Close the model file.
	fin.close();

	// 텍스트 모델은 재질이 하나라 목차도 한 줄
	m_subMeshes.clear();
	m_subMeshes.push_back({ 0, (unsigned int)m_indexCount, 0, 0.0f, -1 });

	return true;
}

// The ReleaseModel function handles
// deleting the model data array.
void ModelClass::ReleaseModel()
{
	// Release the model data.
	if (m_model)
	{
		delete[] m_model;
		m_model = 0;
	}
	return;
}

void ModelClass::CalculateModelVectors()
{
	int faceCount, i, index;
	TempVertexType vertex1, vertex2, vertex3;
	VectorType tangent, binormal;


	// Calculate the number of faces in the model.
	faceCount = m_vertexCount / 3;

	// Initialize the index to the model data.
	index = 0;

	// Go through all the faces and calculate the the tangent and binormal vectors.
	for (i = 0; i < faceCount; i++)
	{
		// Get the three vertices for this face from the model.
		vertex1.x = m_model[index].x;
		vertex1.y = m_model[index].y;
		vertex1.z = m_model[index].z;
		vertex1.tu = m_model[index].tu;
		vertex1.tv = m_model[index].tv;
		index++;

		vertex2.x = m_model[index].x;
		vertex2.y = m_model[index].y;
		vertex2.z = m_model[index].z;
		vertex2.tu = m_model[index].tu;
		vertex2.tv = m_model[index].tv;
		index++;

		vertex3.x = m_model[index].x;
		vertex3.y = m_model[index].y;
		vertex3.z = m_model[index].z;
		vertex3.tu = m_model[index].tu;
		vertex3.tv = m_model[index].tv;
		index++;

		// Calculate the tangent and binormal of that face.
		CalculateTangentBinormal(vertex1, vertex2, vertex3, tangent, binormal);

		// Store the tangent and binormal for this face back in the model structure.
		m_model[index - 1].tx = tangent.x;
		m_model[index - 1].ty = tangent.y;
		m_model[index - 1].tz = tangent.z;
		m_model[index - 1].bx = binormal.x;
		m_model[index - 1].by = binormal.y;
		m_model[index - 1].bz = binormal.z;

		m_model[index - 2].tx = tangent.x;
		m_model[index - 2].ty = tangent.y;
		m_model[index - 2].tz = tangent.z;
		m_model[index - 2].bx = binormal.x;
		m_model[index - 2].by = binormal.y;
		m_model[index - 2].bz = binormal.z;

		m_model[index - 3].tx = tangent.x;
		m_model[index - 3].ty = tangent.y;
		m_model[index - 3].tz = tangent.z;
		m_model[index - 3].bx = binormal.x;
		m_model[index - 3].by = binormal.y;
		m_model[index - 3].bz = binormal.z;
	}

	return;
}

void ModelClass::CalculateTangentBinormal(TempVertexType vertex1, TempVertexType vertex2, TempVertexType vertex3, VectorType& tangent, VectorType& binormal)
{
	float vector1[3], vector2[3];
	float tuVector[2], tvVector[2];
	float den;
	float length;


	// Calculate the two vectors for this face.
	vector1[0] = vertex2.x - vertex1.x;
	vector1[1] = vertex2.y - vertex1.y;
	vector1[2] = vertex2.z - vertex1.z;

	vector2[0] = vertex3.x - vertex1.x;
	vector2[1] = vertex3.y - vertex1.y;
	vector2[2] = vertex3.z - vertex1.z;

	// Calculate the tu and tv texture space vectors.
	tuVector[0] = vertex2.tu - vertex1.tu;
	tvVector[0] = vertex2.tv - vertex1.tv;

	tuVector[1] = vertex3.tu - vertex1.tu;
	tvVector[1] = vertex3.tv - vertex1.tv;

	// Calculate the denominator of the tangent/binormal equation.
	den = 1.0f / (tuVector[0] * tvVector[1] - tuVector[1] * tvVector[0]);

	// Calculate the cross products and multiply by the coefficient to get the tangent and binormal.
	tangent.x = (tvVector[1] * vector1[0] - tvVector[0] * vector2[0]) * den;
	tangent.y = (tvVector[1] * vector1[1] - tvVector[0] * vector2[1]) * den;
	tangent.z = (tvVector[1] * vector1[2] - tvVector[0] * vector2[2]) * den;

	binormal.x = (tuVector[0] * vector2[0] - tuVector[1] * vector1[0]) * den;
	binormal.y = (tuVector[0] * vector2[1] - tuVector[1] * vector1[1]) * den;
	binormal.z = (tuVector[0] * vector2[2] - tuVector[1] * vector1[2]) * den;

	// Calculate the length of this normal.
	length = sqrt((tangent.x * tangent.x) + (tangent.y * tangent.y) + (tangent.z * tangent.z));

	// Normalize the normal and then store it
	tangent.x = tangent.x / length;
	tangent.y = tangent.y / length;
	tangent.z = tangent.z / length;

	// Calculate the length of this normal.
	length = sqrt((binormal.x * binormal.x) + (binormal.y * binormal.y) + (binormal.z * binormal.z));

	// Normalize the normal and then store it
	binormal.x = binormal.x / length;
	binormal.y = binormal.y / length;
	binormal.z = binormal.z / length;

	return;
}