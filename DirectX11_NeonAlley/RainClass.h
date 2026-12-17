#pragma once

#ifndef _RAINCLASS_H_
#define  _RAINCLASS_H_

//////////////
// INCLUDES //
//////////////
#include <d3d11.h>
#include <d3dcompiler.h>
#include <directxmath.h>
#include <fstream>
#include <vector>
using namespace DirectX;
using namespace std;

class RainClass
{
public:
    RainClass();
    RainClass(const RainClass&);
    ~RainClass();

    bool Initialize(ID3D11Device* device, int count, unsigned int seed);  // 위치 생성 + 위치 버퍼 만들기
    void Shutdown();                                                      // 위치 버퍼 Release
    void Render(ID3D11DeviceContext* ctx);                                // 슬롯 1에 위치 버퍼 꽂기
    int GetCount();
    const std::vector<XMFLOAT3>& GetPositions();                         // 7-2 비교 경로(for 루프)용

private:
    std::vector<XMFLOAT3> m_positions;
    ID3D11Buffer* m_instanceBuffer;
};

#endif