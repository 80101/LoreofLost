#pragma once

#include <cstdint>
#include "../system/SceneClassFactory.h"
#include "../system/IScene.h"
#include "../system/CSprite.h"
#include "../gameobject/MouseCursor.h"

class TitleScene : public IScene
{
public:
    explicit TitleScene() = default;
    ~TitleScene() override = default;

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
    std::unique_ptr<CSprite> m_titleSprite;

    MouseCursor* m_mouseCursor = nullptr; // マウスカーソル
};