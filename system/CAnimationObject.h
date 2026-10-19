#pragma once

#include "commontypes.h"
#include "BoneCombMatrix.h"
#include "CAnimationMeshBlender.h"

class CAnimationObject
{
    BoneCombMatrix m_BoneCombMatrix{};
    CAnimationMeshBlender* m_AnimMesh = nullptr;
    double m_CurrentTimeSeconds = 0.0;

public:
    void Init();
    void Update(float dt);
    void BlendUpdate(float dt);
    void Draw();
    void SetAnimationMesh(CAnimationMeshBlender* animmesh) { m_AnimMesh = animmesh; }
};