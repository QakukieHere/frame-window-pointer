#include "FrameTracker.hpp"

#include <algorithm>

namespace fwp {

void FrameTracker::reset() {
    m_state = {};
    m_previousInputFrame = 0;
    m_hasPreviousInput = false;
}

void FrameTracker::onFrameTick() {
    ++m_state.frameTick;
}

InputResult FrameTracker::onInput() {
    InputResult result;
    result.frameTick = m_state.frameTick;
    ++m_state.inputCount;

    if (!m_hasPreviousInput) {
        m_previousInputFrame = m_state.frameTick;
        m_hasPreviousInput = true;
        return result;
    }

    const auto elapsedFrames = m_state.frameTick - m_previousInputFrame;
    const auto window = static_cast<std::uint32_t>(
        std::min<std::uint64_t>(elapsedFrames, 4)
    );

    ++m_state.bucketCounts[window];
    m_state.lastWindow = window;
    if (!m_state.hasWindow || window < m_state.bestWindow) {
        m_state.bestWindow = window;
    }
    m_state.hasWindow = true;
    m_previousInputFrame = m_state.frameTick;

    result.hasWindow = true;
    result.window = window;
    return result;
}

FrameSnapshot FrameTracker::snapshot() const {
    return m_state;
}

} // namespace fwp
