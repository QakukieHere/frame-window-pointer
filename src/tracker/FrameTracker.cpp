#include "FrameTracker.hpp"

namespace fwp {

void FrameTracker::reset() {
    m_state = {};
}

void FrameTracker::onFrameTick() {
    ++m_state.frameTick;
}

FrameSnapshot FrameTracker::snapshot() const {
    return m_state;
}

} // namespace fwp
