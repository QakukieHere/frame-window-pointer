#pragma once

#include <Geode/Geode.hpp>

#include "../tracker/FrameTracker.hpp"

#include <string>

namespace fwp {

class FrameOverlay final : public cocos2d::CCNode {
public:
    static FrameOverlay* create();
    bool init() override;
    void refresh(
        FrameSnapshot const& snapshot,
        std::string const& status = {},
        bool analysisVisible = false
    );

private:
    void applySettings(bool analysisVisible);
    void updateText(FrameSnapshot const& snapshot, std::string const& status);

    cocos2d::CCLayerColor* m_background = nullptr;
    cocos2d::CCLabelBMFont* m_readout = nullptr;
    cocos2d::CCLabelBMFont* m_buckets = nullptr;
};

} // namespace fwp
