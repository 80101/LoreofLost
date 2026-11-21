#pragma once

#include "../../gameplay/world/Structure.h"

class Tower : public Structure
{
public:
    Tower(IScene* scene);

    ~Tower() override = default;

    void init() override;
    void update(uint64_t delta) override;
    void draw(uint64_t delta) override;
    void dispose() override;

    // モデルの名前取得
    const char* GetModelName() const override
    {
        return "tower.obj";
    }

private:
    void OnDestroy() override;
};