#pragma once

#include "../../gameplay/world/Structure.h"

class Nexus : public Structure
{
public:
    Nexus(IScene* scene);

    ~Nexus() override = default;

    void init() override;
    void update(uint64_t delta) override;
    void draw(uint64_t delta) override;
    void dispose() override;

    // モデルの名前取得
    const char* GetModelName() const override
    {
        return "nexus.obj";
    }

private:
    void OnDestroy() override;
};