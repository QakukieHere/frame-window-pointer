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

    this->setAnchorPoint({0.0f, 1.0f});
    m_background = CCLayerColor::create({0, 0, 0, 160});
    m_readout = CCLabelBMFont::create("", "bigFont.fnt");
    m_buckets = CCLabelBMFont::create("", "bigFont.fnt");
    if (!m_background || !m_readout || !m_buckets) {
        return false;
    }

    m_readout->setAnchorPoint({0.0f, 1.0f});
    m_buckets->setAnchorPoint({0.0f, 1.0f});
    m_readout->setPosition({8.0f, -6.0f});
    m_buckets->setPosition({8.0f, -27.0f});
    m_background->setAnchorPoint({0.0f, 1.0f});
    m_background->setPosition({0.0f, 0.0f});
    m_readout->setColor({255, 255, 255});
    m_buckets->setColor({255, 210, 90});
    this->addChild(m_background, -1);
    this->addChild(m_readout);
    this->addChild(m_buckets);

    this->applySettings(false);
    return true;
}

void FrameOverlay::refresh(
    FrameSnapshot const& snapshot,
    std::string const& status,
    bool analysisVisible
) {
    this->applySettings(analysisVisible);
    this->updateText(snapshot, status);
}

void FrameOverlay::applySettings(bool analysisVisible) {
    auto mod = Mod::get();
    if (!mod) {
        this->setVisible(false);
        return;
    }

    const bool enabled = mod->getSettingValue<bool>("enabled");
    const float scale = mod->getSettingValue<float>("scale");
    const float opacity = std::clamp(
        mod->getSettingValue<float>("opacity"),
        0.0f,
        1.0f
    );
    const bool detailed =
        mod->getSettingValue<std::string>("display-mode") == "detailed";
    const GLubyte alpha = static_cast<GLubyte>(opacity * 255.0f);

    this->setVisible(enabled && analysisVisible);
    this->setScale(scale);
    m_readout->setScale(detailed ? 0.52f : 0.58f);
    m_buckets->setScale(detailed ? 0.48f : 0.54f);
    m_readout->setOpacity(alpha);
    m_buckets->setOpacity(alpha);
    m_background->setOpacity(alpha);
}

void FrameOverlay::updateText(
    FrameSnapshot const& snapshot,
    std::string const& status
) {
    auto mod = Mod::get();
    if (!mod || !m_readout || !m_buckets) {
        return;
    }

    const bool detailed =
        mod->getSettingValue<std::string>("display-mode") == "detailed";
    const bool showLast = mod->getSettingValue<bool>("show-last-window");
    const bool showBuckets = mod->getSettingValue<bool>("show-bucket-counts");

    std::ostringstream readout;
    if (!status.empty()) {
        readout << status;
        if (snapshot.hasWindow) {
            readout << " | Tightest: " << snapshot.bestWindow << "f";
        }
    } else if (showLast) {
        readout << (detailed ? "Last: " : "L ")
                << (snapshot.hasWindow
                    ? std::to_string(snapshot.lastWindow) + "f"
                    : "--");
    }
    if (status.empty() && snapshot.hasWindow) {
        if (showLast) {
            readout << (detailed ? " | " : "  ");
        }
        readout << (detailed ? "Tightest: " : "B ")
                << snapshot.bestWindow << "f";
    }
    if (status.empty() && detailed) {
        if (showLast || snapshot.hasWindow) {
            readout << " | ";
        }
        readout << "Inputs: " << snapshot.inputCount;
    }

    std::ostringstream buckets;
    if (detailed) {
        buckets << "Windows  JF/0f " << snapshot.bucketCounts[0]
                << " | 1f " << snapshot.bucketCounts[1]
                << " | 2f " << snapshot.bucketCounts[2]
                << " | 3f " << snapshot.bucketCounts[3]
                << " | 4f+ " << snapshot.bucketCounts[4];
    } else {
        buckets << "JF " << snapshot.bucketCounts[0]
                << "  1 " << snapshot.bucketCounts[1]
                << "  2 " << snapshot.bucketCounts[2]
                << "  3 " << snapshot.bucketCounts[3]
                << "  4+ " << snapshot.bucketCounts[4];
    }

    m_readout->setString(readout.str().c_str());
    m_buckets->setString(buckets.str().c_str());
    m_readout->setVisible(
        !status.empty() || showLast || snapshot.hasWindow || detailed
    );
    m_buckets->setVisible(showBuckets);
    m_buckets->setPosition({8.0f, m_readout->isVisible() ? -27.0f : -6.0f});

    const float readoutWidth =
        m_readout->isVisible()
            ? m_readout->getContentSize().width * m_readout->getScale()
            : 0.0f;
    const float bucketsWidth =
        m_buckets->isVisible()
            ? m_buckets->getContentSize().width * m_buckets->getScale()
            : 0.0f;
    const float width = std::max(readoutWidth, bucketsWidth) + 16.0f;
    const float height =
        (m_readout->isVisible() ? 21.0f : 0.0f) +
        (m_buckets->isVisible() ? 21.0f : 0.0f) + 12.0f;
    m_background->setContentSize({width, height});
    this->setContentSize({width, height});
    const bool hasVisibleText = m_readout->isVisible() || m_buckets->isVisible();
    this->setVisible(
        mod->getSettingValue<bool>("enabled") &&
        analysisVisible &&
        hasVisibleText
    );

    auto director = CCDirector::sharedDirector();
    if (!director) {
        this->setVisible(false);
        return;
    }
    const auto screenSize = director->getWinSize();
    const float scale = this->getScale();
    const float maxX = std::max(0.0f, screenSize.width - width * scale);
    const float maxTopMargin = std::max(0.0f, screenSize.height - height * scale);
    const float x = std::clamp(
        mod->getSettingValue<float>("hud-x"),
        0.0f,
        maxX
    );
    const float topMargin = std::clamp(
        mod->getSettingValue<float>("hud-y"),
        0.0f,
        maxTopMargin
    );
    this->setPosition({x, screenSize.height - topMargin});
}

} // namespace fwp
