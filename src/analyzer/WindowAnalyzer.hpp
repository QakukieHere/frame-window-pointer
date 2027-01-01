#pragma once

#include "AttemptStore.hpp"
#include "../tracker/FrameTracker.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace fwp {

struct ShiftedInput {
    int frame = 0;
    int button = 0;
    bool down = false;
};

class WindowAnalyzer {
public:
    static constexpr int MaxShift = 4;

    bool start(AttemptRecord const& attempt);
    void reset();
    bool isRunning() const;
    bool isComplete() const;
    bool hasError() const;
    bool isBaselineTrial() const;
    bool hasTrial() const;
    bool sourceWasCompleted() const;
    int horizonFrame() const;
    int targetClickId() const;
    int targetOffset() const;
    std::size_t clickCount() const;
    std::size_t completedClickCount() const;
    AttemptRecord const& source() const;
    std::string statusText() const;
    std::vector<ShiftedInput> shiftedInputs() const;
    std::vector<ClickWindow> results() const;
    FrameSnapshot snapshot() const;

    void finishTrial(bool reachedHorizon);

private:
    void advanceToNextClick();
    void advanceDirection();

    AttemptRecord m_source;
    std::vector<ClickWindow> m_results;
    std::vector<int> m_clickIds;
    std::size_t m_clickIndex = 0;
    int m_direction = -1;
    int m_magnitude = 1;
    int m_currentOffset = 0;
    bool m_leftOpen = true;
    bool m_rightOpen = true;
    bool m_hasTrial = false;
    bool m_running = false;
    bool m_complete = false;
    bool m_baselinePending = false;
    bool m_failed = false;
};

} // namespace fwp
