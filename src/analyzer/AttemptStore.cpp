#include "AttemptStore.hpp"

#include <algorithm>
#include <utility>

namespace fwp {

void AttemptStore::reset() {
    m_attempts.clear();
    m_current = {};
    m_heldClickIds.clear();
    m_nextAttemptId = 1;
    m_nextClickId = 1;
}

void AttemptStore::beginAttempt() {
    if (m_current.id != 0) {
        return;
    }

    m_current = {};
    m_current.id = m_nextAttemptId++;
    m_heldClickIds.clear();
}

void AttemptStore::discardCurrent() {
    m_current = {};
    m_heldClickIds.clear();
}

void AttemptStore::recordInput(int frame, int button, bool down) {
    if (m_current.id == 0) {
        this->beginAttempt();
    }

    int clickId = -1;
    if (down) {
        clickId = m_nextClickId++;
        m_heldClickIds[button] = clickId;
    } else if (auto it = m_heldClickIds.find(button); it != m_heldClickIds.end()) {
        clickId = it->second;
        m_heldClickIds.erase(it);
    }

    m_current.inputs.push_back({frame, button, clickId, down});
}

void AttemptStore::finishAttempt(int endFrame, bool completedLevel, bool died) {
    if (m_current.id == 0 || m_current.inputs.empty()) {
        m_current = {};
        m_heldClickIds.clear();
        return;
    }

    m_current.endFrame = std::max(0, endFrame);
    m_current.completedLevel = completedLevel;
    m_current.ended = true;
    m_current.died = died;
    this->store(std::move(m_current));
    m_current = {};
    m_heldClickIds.clear();
}

void AttemptStore::saveCurrentPreview(int frame) {
    if (m_current.id == 0 || m_current.inputs.empty()) {
        return;
    }

    auto preview = m_current;
    preview.endFrame = std::max(0, frame);
    preview.completedLevel = false;
    preview.ended = false;
    preview.died = false;
    this->store(std::move(preview));
}

void AttemptStore::saveWindows(
    std::uint64_t attemptId,
    std::vector<ClickWindow> windows
) {
    for (auto& attempt : m_attempts) {
        if (attempt.id == attemptId) {
            attempt.windows = windows;
        }
    }
    if (m_current.id == attemptId) {
        m_current.windows = std::move(windows);
    }
}

std::vector<AttemptRecord> AttemptStore::attemptsForMenu(int currentFrame) const {
    auto attempts = std::vector<AttemptRecord>(m_attempts.begin(), m_attempts.end());
    if (m_current.id != 0 && !m_current.inputs.empty()) {
        auto preview = m_current;
        preview.endFrame = std::max(0, currentFrame);
        preview.completedLevel = false;
        preview.ended = false;
        preview.died = false;
        auto existing = std::find_if(
            attempts.begin(),
            attempts.end(),
            [&preview](AttemptRecord const& saved) {
                return saved.id == preview.id;
            }
        );
        if (existing == attempts.end()) {
            attempts.push_back(std::move(preview));
        } else {
            *existing = std::move(preview);
        }
    }
    return attempts;
}

bool AttemptStore::hasCurrentInputs() const {
    return m_current.id != 0 && !m_current.inputs.empty();
}

bool AttemptStore::hasAttempts() const {
    return !m_attempts.empty() || this->hasCurrentInputs();
}

void AttemptStore::store(AttemptRecord attempt) {
    auto existing = std::find_if(
        m_attempts.begin(),
        m_attempts.end(),
        [&attempt](AttemptRecord const& saved) {
            return saved.id == attempt.id;
        }
    );
    if (existing != m_attempts.end()) {
        *existing = std::move(attempt);
    } else {
        m_attempts.push_back(std::move(attempt));
    }

    while (m_attempts.size() > MaxAttempts) {
        m_attempts.pop_front();
    }
}

} // namespace fwp
