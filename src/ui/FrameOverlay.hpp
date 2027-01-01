#pragma once

#include <Geode/Geode.hpp>

#include "../tracker/FrameTracker.hpp"

namespace fwp {

class FrameOverlay final : public cocos2d::CCNode {
public:
    static FrameOverlay* create();
    bool init() override;
    void refresh(FrameSnapshot const& snapshot);

private:
    void applySettings();
    void updateText(FrameSnapshot const& snapshot);

    cocos2d::CCLayerColor* m_background = nullptr;
    cocos2d::CCLabelBMFont* m_readout = nullptr;
    cocos2d::CCLabelBMFont* m_buckets = nullptr;
};

} // namespace fwp
