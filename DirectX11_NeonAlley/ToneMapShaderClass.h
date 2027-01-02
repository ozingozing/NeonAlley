#pragma once

#ifndef _TONEMAPSHADERCLASS_H_
#define _TONEMAPSHADERCLASS_H_

#include <d3d11.h>
#include <d3dcompiler.h>
#include <directxmath.h>
#include <fstream>

using namespace DirectX;
using namespace std;

class ToneMapShaderClass
{
public:
    struct ToneMapBufferType
    {
		float exposure;
		float toneMapEnable;    
        float gammaEnable;      // HLSL과 같은 순서
        float bloomStrength;
        float blackPoint;       // 색감 조정: 여기부터는 검정으로 본다
        float contrast;         // 색감 조정: 대비 배수 (1이면 그대로)
		float saturation;       // 색감 조정: 채도 배수 (1이면 그대로)
		float gradePadding;          // 16바이트 정렬을 위한 자리
    };

    ToneMapShaderClass();
	ToneMapShaderClass(const ToneMapShaderClass&);
	~ToneMapShaderClass();

    bool Initialize(ID3D11Device* device, HWND hwnd);
    void Shutdown();
    bool Render(
        ID3D11DeviceContext* context,
        float exposure, bool exposureEnable, bool gammaEnable,
        ID3D11ShaderResourceView* sceneTexture,
        ID3D11ShaderResourceView* bloomTexture,
        float bloomStrength, float blackPoint, float contrast, float saturation);

private:
    bool InitializeShader(ID3D11Device*, HWND, WCHAR* vsFilename, WCHAR* psFilename);
    void ShutdownShader();
    void OutputShaderErrorMessage(ID3D10Blob* errorMessage, HWND hwnd, WCHAR* shaderFilename);

    // 셰이더에 매개변수를 설정하는 함수
    bool SetShaderParameters(
        ID3D11DeviceContext*,
        float, bool, bool,
        ID3D11ShaderResourceView*, ID3D11ShaderResourceView*,
        float, float, float, float);
    // 셰이더를 사용하여 렌더링하는 함수
    void RenderShader(ID3D11DeviceContext*);

private:
    ID3D11VertexShader* m_vertexShader;
    ID3D11PixelShader* m_pixelShader;
    ID3D11SamplerState* m_sampleState;
    ID3D11SamplerState* m_linearSampleState;

	ID3D11Buffer* m_toneMapBuffer;
};

#endif