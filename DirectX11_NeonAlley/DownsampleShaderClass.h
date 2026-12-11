#pragma once

#ifndef _DOWNSAMPLESHADERCLASS_H_
#define _DOWNSAMPLESHADERCLASS_H_


//////////////
// 포함 파일 //
//////////////
#include <d3d11.h>
#include <d3dcompiler.h>
#include <directxmath.h>
#include <fstream>
using namespace DirectX;
using namespace std;

class DownsampleShaderClass
{
public:
    struct GaussianBlurBufferType
    {
        XMFLOAT2 texelStep;
        XMFLOAT2 blurPadding;
    };
    static_assert(sizeof(GaussianBlurBufferType) == 16, "Bloom.hlsl의 GaussianBlurBufferType(16바이트)과 같아야 한다");

    DownsampleShaderClass();
    DownsampleShaderClass(const DownsampleShaderClass&);
    ~DownsampleShaderClass();

    bool Initialize(ID3D11Device* device, HWND hwnd, const char* psEntry);
    void Shutdown();
    bool Render(ID3D11DeviceContext* deviceContext, XMFLOAT2 texelStep, ID3D11ShaderResourceView* sceneTexture);

private:
    bool InitializeShader(ID3D11Device*, HWND, WCHAR* vsFilename, WCHAR* psFilename, const char* psEntry);
    void ShutdownShader();
    void OutputShaderErrorMessage(ID3D10Blob* errorMessage, HWND hwnd, WCHAR* shaderFilename);

    // 셰이더에 매개변수를 설정하는 함수
    bool SetShaderParameters(ID3D11DeviceContext*, XMFLOAT2, ID3D11ShaderResourceView*);
    // 셰이더를 사용하여 렌더링하는 함수
    void RenderShader(ID3D11DeviceContext*);

private:
    ID3D11VertexShader* m_vertexShader;
    ID3D11PixelShader* m_pixelShader;
    ID3D11SamplerState* m_sampleState;

    ID3D11Buffer* m_downsampleBuffer;
};

#endif	