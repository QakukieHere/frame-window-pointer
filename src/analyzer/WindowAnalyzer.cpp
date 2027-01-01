#include "WindowAnalyzer.hpp"

#include <algorithm>
#include <sstream>
#include <unordered_set>

namespace fwp {

void WindowAnalyzer::reset() {
    m_source = {};
    m_results.clear();
    m_clickIds.clear();
    m_clickIndex = 0;
    m_direction = -1;
    m_magnitude = 1;
    m_currentOffset = 0;
    m_leftOpen = false;
    m_rightOpen = false;
    m_hasTrial = false;
    m_running = false;
    m_complete = false;
    m_baselinePending = false;
    m_failed = false;
}

bool WindowAnalyzer::start(AttemptRecord const& attempt) {
    this->reset();
    m_source = attempt;

    std::unordered_set<int> seen;
    for (auto const& input : attempt.inputs) {
        if (input.down && input.clickId >= 0 && seen.insert(input.clickId).second) {
            m_clickIds.push_back(input.clickId);
            m_results.push_back({input.clickId, 0, 0, 0, false});
        }
    }

    if (m_clickIds.empty()) {
        m_running = false;
        return false;
    }

    m_clickIndex = 0;
    m_direction = -1;
    m_magnitude = 1;
    m_currentOffset = 0;
    m_leftOpen = true;
    m_rightOpen = true;
    m_hasTrial = true;
    m_running = true;
    m_complete = false;
    m_baselinePending = true;
    m_failed = false;
    return true;
}

bool WindowAnalyzer::isRunning() const {
    return m_running;
}

bool WindowAnalyzer::isComplete() const {
    return m_complete;
}

bool WindowAnalyzer::hasError() const {
    return m_failed;
}

bool WindowAnalyzer::isBaselineTrial() const {
    return m_baselinePending;
}

bool WindowAnalyzer::hasTrial() const {
    return m_running && m_hasTrial;
}

bool WindowAnalyzer::sourceWasCompleted() const {
    return m_source.completedLevel;
}

int WindowAnalyzer::horizonFrame() const {
    return m_source.endFrame;
}

int WindowAnalyzer::targetClickId() const {
    if (m_baselinePending) {
        return -1;
    }
    return m_clickIndex < m_clickIds.size() ? m_clickIds[m_clickIndex] : -1;
}

int WindowAnalyzer::targetOffset() const {
    return m_currentOffset;
}

std::size_t WindowAnalyzer::clickCount() const {
    return m_clickIds.size();
}

std::size_t WindowAnalyzer::completedClickCount() const {
    return static_cast<std::size_t>(std::count_if(
        m_results.begin(),
        m_results.end(),
        [](ClickWindow const& result) { return result.complete; }
    ));
}

AttemptRecord const& WindowAnalyzer::source() const {
    return m_source;
}

std::string WindowAnalyzer::statusText() const {
    if (m_failed) {
        return "Replay mismatch - no windows recorded";
    }
    if (m_baselinePending) {
        return "Checking saved attempt replay";
    }
    if (m_running && m_hasTrial) {
        std::ostringstream text;
        text << "Testing click " << (m_clickIndex + 1) << "/"
             << m_clickIds.size() << " at "
             << (m_currentOffset > 0 ? "+" : "")
             << m_currentOffset << "f";
        return text.str();
    }
    if (m_complete) {
        return "Analysis complete";
    }
    return {};
}

std::vector<ShiftedInput> WindowAnalyzer::shiftedInputs() const {
    std::vector<ShiftedInput> inputs;
    inputs.reserve(m_source.inputs.size());

    const int clickId = this->targetClickId();
    for (auto const& input : m_source.inputs) {
        const int frame = input.frame +
            (input.clickId == clickId ? m_currentOffset : 0);
        inputs.push_back({std::max(0, frame), input.button, input.down});
    }

    std::stable_sort(
        inputs.begin(),
        inputs.end(),
        [](ShiftedInput const& lhs, ShiftedInput const& rhs) {
            return lhs.frame < rhs.frame;
        }
    );
    return inputs;
}

std::vector<ClickWindow> WindowAnalyzer::results() const {
    return m_results;
}

FrameSnapshot WindowAnalyzer::snapshot() const {
    FrameSnapshot snapshot;
    snapshot.inputCount = m_clickIds.size();

    for (auto const& result : m_results) {
        if (!result.complete) {
            continue;
        }
        ++snapshot.bucketCounts[std::min(result.bucket, 4)];
        if (!snapshot.hasWindow ||
            result.bucket < static_cast<int>(snapshot.bestWindow)) {
            snapshot.bestWindow = static_cast<std::uint32_t>(result.bucket);
        }
        snapshot.hasWindow = true;
        snapshot.lastWindow = static_cast<std::uint32_t>(result.bucket);
    }
    return snapshot;
}

void WindowAnalyzer::finishTrial(bool reachedHorizon) {
    if (!this->hasTrial()) {
        return;
    }

    if (m_baselinePending) {
        m_baselinePending = false;
        m_hasTrial = false;
        if (!reachedHorizon) {
            m_running = false;
            m_complete = true;
            m_failed = true;
            return;
        }
        this->advanceDirection();
        return;
    }

    auto& result = m_results[m_clickIndex];
    if (m_direction < 0) {
        if (reachedHorizon) {
            ++result.earlierFrames;
            if (m_magnitude == MaxShift) {
                m_leftOpen = false;
            } else {
                ++m_magnitude;
            }
        } else {
            m_leftOpen = false;
        }
    } else {
        if (reachedHorizon) {
            ++result.laterFrames;
            if (m_magnitude == MaxShift) {
                m_rightOpen = false;
            } else {
                ++m_magnitude;
            }
        } else {
            m_rightOpen = false;
        }
    }

    m_hasTrial = false;
    this->advanceDirection();
}

void WindowAnalyzer::advanceToNextClick() {
    auto& result = m_results[m_clickIndex];
    result.bucket = std::min(result.earlierFrames, result.laterFrames);
    result.complete = true;

    ++m_clickIndex;
    if (m_clickIndex >= m_clickIds.size()) {
        m_running = false;
        m_complete = true;
        return;
    }

    m_direction = -1;
    m_magnitude = 1;
    m_leftOpen = true;
    m_rightOpen = true;
}

void WindowAnalyzer::advanceDirection() {
    while (m_running && !m_hasTrial) {
        if (m_direction < 0) {
            if (m_leftOpen) {
                m_currentOffset = -m_magnitude;
                m_hasTrial = true;
                return;
            }
            m_direction = 1;
            m_magnitude = 1;
            continue;
        }

        if (m_rightOpen) {
            m_currentOffset = m_magnitude;
            m_hasTrial = true;
            return;
        }

        this->advanceToNextClick();
    }
}

} // namespace fwp
