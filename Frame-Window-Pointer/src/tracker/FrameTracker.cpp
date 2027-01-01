#include "FrameTracker.hpp"

#include <algorithm>

namespace fwp {

void FrameTracker::reset() {
    m_state = {};
    m_previousInputTick = 0;
    m_hasPreviousInput = false;
}

void FrameTracker::onPhysicsTick() {
    ++m_state.physicsTick;
}

InputResult FrameTracker::onInput() {
    InputResult result;
    result.physicsTick = m_state.physicsTick;
    ++m_state.inputCount;

    if (!m_hasPreviousInput) {
        m_previousInputTick = m_state.physicsTick;
        m_hasPreviousInput = true;
        return result;
    }

    const auto elapsedTicks = m_state.physicsTick - m_previousInputTick;
    const auto window = static_cast<std::uint32_t>(
        std::min<std::uint64_t>(elapsedTicks, 4)
    );

    ++m_state.bucketCounts[window];
    m_state.lastWindow = window;
    if (!m_state.hasWindow || window < m_state.bestWindow) {
        m_state.bestWindow = window;
    }
    m_state.hasWindow = true;
    m_previousInputTick = m_state.physicsTick;

    result.hasWindow = true;
    result.window = window;
    return result;
}

FrameSnapshot FrameTracker::snapshot() const {
    return m_state;
}

} // namespace fwp
