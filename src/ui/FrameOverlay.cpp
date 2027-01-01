#include "FrameOverlay.hpp"

#include <algorithm>
#include <sstream>
#include <string>

using namespace geode::prelude;

namespace fwp {

FrameOverlay* FrameOverlay::create() {
    auto overlay = new FrameOverlay();
    if (overlay && overlay->init()) {
        overlay->autorelease();
        return overlay;
    }
    CC_SAFE_DELETE(overlay);
    return nullptr;
}

bool FrameOverlay::init() {
    if (!CCNode::init()) {
        return false;
    }

    m_readout = CCLabelBMFont::create("", "bigFont.fnt");
    m_buckets = CCLabelBMFont::create("", "bigFont.fnt");
    if (!m_readout || !m_buckets) {
        return false;
    }

    m_readout->setAnchorPoint({0.0f, 0.0f});
    m_buckets->setAnchorPoint({0.0f, 0.0f});
    m_readout->setPosition({0.0f, 18.0f});
    m_buckets->setPosition({0.0f, 0.0f});
    this->addChild(m_readout);
    this->addChild(m_buckets);

    this->applySettings();
    return true;
}

void FrameOverlay::refresh(FrameSnapshot const& snapshot) {
    this->applySettings();
    this->updateText(snapshot);
}

void FrameOverlay::applySettings() {
    auto mod = Mod::get();
    if (!mod) {
        this->setVisible(false);
        return;
    }

    const bool enabled = mod->getSettingValue<bool>("enabled");
    const float x = mod->getSettingValue<float>("hud-x");
    const float y = mod->getSettingValue<float>("hud-y");
    const float scale = mod->getSettingValue<float>("scale");
    const float opacity = std::clamp(
        mod->getSettingValue<float>("opacity"),
        0.0f,
        1.0f
    );
    const bool detailed =
        mod->getSettingValue<std::string>("display-mode") == "detailed";
    const GLubyte alpha = static_cast<GLubyte>(opacity * 255.0f);

    this->setVisible(enabled);
    this->setPosition({x, y});
    this->setScale(scale);
    m_readout->setScale(detailed ? 0.55f : 0.7f);
    m_buckets->setScale(detailed ? 0.48f : 0.55f);
    m_readout->setOpacity(alpha);
    m_buckets->setOpacity(alpha);
}

void FrameOverlay::updateText(FrameSnapshot const& snapshot) {
    auto mod = Mod::get();
    if (!mod || !m_readout || !m_buckets) {
        return;
    }

    const bool detailed =
        mod->getSettingValue<std::string>("display-mode") == "detailed";
    const bool showLast = mod->getSettingValue<bool>("show-last-window");
    const bool showBuckets = mod->getSettingValue<bool>("show-bucket-counts");

    std::ostringstream readout;
    if (showLast) {
        readout << (detailed ? "Last: " : "L ")
                << (snapshot.hasWindow
                    ? std::to_string(snapshot.lastWindow) + "f"
                    : "--");
    }
    if (snapshot.hasWindow) {
        if (showLast) {
            readout << (detailed ? " | " : "  ");
        }
        readout << (detailed ? "Tightest: " : "B ")
                << snapshot.bestWindow << "f";
    }
    if (detailed) {
        if (showLast || snapshot.hasWindow) {
            readout << " | ";
        }
        readout << "Inputs: " << snapshot.inputCount;
    }

    std::ostringstream buckets;
    buckets << (detailed ? "Buckets: " : "0/JF ");
    if (!detailed) {
        buckets << snapshot.bucketCounts[0] << "  1f "
                << snapshot.bucketCounts[1] << "  2f "
                << snapshot.bucketCounts[2] << "  3f "
                << snapshot.bucketCounts[3] << "  4f+ "
                << snapshot.bucketCounts[4];
    } else {
        buckets << "0f/JF=" << snapshot.bucketCounts[0]
                << "  1f=" << snapshot.bucketCounts[1]
                << "  2f=" << snapshot.bucketCounts[2]
                << "  3f=" << snapshot.bucketCounts[3]
                << "  4f+=" << snapshot.bucketCounts[4];
    }

    m_readout->setString(readout.str().c_str());
    m_buckets->setString(buckets.str().c_str());
    m_readout->setVisible(showLast || snapshot.hasWindow || detailed);
    m_buckets->setVisible(showBuckets);
}

} // namespace fwp
