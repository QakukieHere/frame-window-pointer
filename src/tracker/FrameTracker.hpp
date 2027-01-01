#pragma once

#include <array>
#include <cstdint>

namespace fwp {

struct FrameSnapshot {
    std::array<std::uint64_t, 5> bucketCounts{};
    std::uint64_t frameTick = 0;
    std::uint64_t inputCount = 0;
    std::uint32_t lastWindow = 0;
    std::uint32_t bestWindow = 0;
    bool hasWindow = false;
};

class FrameTracker {
public:
    void reset();
    void onFrameTick();
    FrameSnapshot snapshot() const;

private:
    FrameSnapshot m_state;
};

} // namespace fwp
