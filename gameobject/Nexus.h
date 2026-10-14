#pragma once

#include "Structure.h"

class Nexus : public Structure
{
public:
    Nexus(IScene* scene);

    ~Nexus() override = default;

    void init() override;
    void update(uint64_t delta) override;
    void draw(uint64_t delta) override;
    void dispose() override;

    // ƒ‚ƒfƒ‹‚Ì–¼‘OŽæ“¾
    const char* GetModelName() const override
    {
        return "nexus.obj";
    }

private:
    void OnDestroy() override;
};