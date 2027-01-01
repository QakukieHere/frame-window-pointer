#pragma once

#include <array>
#include <cstdint>

namespace fwp {

struct FrameSnapshot {
    std::array<std::uint64_t, 5> bucketCounts{};
    std::uint64_t physicsTick = 0;
    std::uint64_t inputCount = 0;
    std::uint32_t lastWindow = 0;
    std::uint32_t bestWindow = 0;
    bool hasWindow = false;
};

struct InputResult {
    bool hasWindow = false;
    std::uint32_t window = 0;
    std::uint64_t physicsTick = 0;
};

class FrameTracker {
public:
    void reset();
    void onPhysicsTick();
    InputResult onInput();
    FrameSnapshot snapshot() const;

private:
    FrameSnapshot m_state;
    std::uint64_t m_previousInputTick = 0;
    bool m_hasPreviousInput = false;
};

} // namespace fwp
