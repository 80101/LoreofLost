#pragma once

#include <cstdint>

class HitStop
{
public:
    void Start(int frames);
    void Update(uint64_t delta);

    bool IsActive() const;
	void Reset() { m_remainingFrames = 0; m_frameTimer = 0; }

private:
    int m_remainingFrames = 0;
    uint64_t m_frameTimer = 0;
};
