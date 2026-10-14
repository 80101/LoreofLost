#pragma once

#include <cstdint>
#include "../system/SceneClassFactory.h"
#include "../system/IScene.h"
#include "../system/CSprite.h"
#include "../gameobject/MouseCursor.h"

class ResultScene : public IScene
{
public:
    explicit ResultScene() = default;
    ~ResultScene() override = default;

    void update(uint64_t deltatime) override;
    void draw(uint64_t deltatime) override;
    void init() override;
    void dispose() override;

    // マウスカーソルを取得
    void SetMouseCursor(MouseCursor* cursor) override
    {
        m_mouseCursor = cursor;
    }

private:
    std::unique_ptr<CSprite> m_resultSprite;

    MouseCursor* m_mouseCursor = nullptr; // マウスカーソル
};