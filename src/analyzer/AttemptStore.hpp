#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <unordered_map>
#include <vector>

namespace fwp {

struct AttemptInput {
    int frame = 0;
    int button = 0;
    int clickId = -1;
    bool down = false;
};

struct ClickWindow {
    int clickId = -1;
    int earlierFrames = 0;
    int laterFrames = 0;
    int bucket = 0;
    bool complete = false;
};

struct AttemptRecord {
    std::uint64_t id = 0;
    std::vector<AttemptInput> inputs;
    std::vector<ClickWindow> windows;
    int endFrame = 0;
    bool completedLevel = false;
    bool ended = false;
    bool died = false;
};

class AttemptStore {
public:
    static constexpr std::size_t MaxAttempts = 5;

    void reset();
    void beginAttempt();
    void discardCurrent();
    void recordInput(int frame, int button, bool down);
    void finishAttempt(int endFrame, bool completedLevel, bool died);
    void saveCurrentPreview(int frame);
    void saveWindows(std::uint64_t attemptId, std::vector<ClickWindow> windows);

    std::vector<AttemptRecord> attemptsForMenu(int currentFrame) const;
    bool hasCurrentInputs() const;
    bool hasAttempts() const;

private:
    void store(AttemptRecord attempt);

    std::deque<AttemptRecord> m_attempts;
    AttemptRecord m_current;
    std::unordered_map<int, int> m_heldClickIds;
    std::uint64_t m_nextAttemptId = 1;
    int m_nextClickId = 1;
};

} // namespace fwp
