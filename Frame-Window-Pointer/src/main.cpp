#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>

#include "tracker/FrameTracker.hpp"
#include "ui/FrameOverlay.hpp"

using namespace geode::prelude;

namespace {

fwp::FrameTracker g_tracker;
fwp::FrameOverlay* g_overlay = nullptr;
bool g_tracking = false;

bool debugLoggingEnabled() {
    auto mod = Mod::get();
    return mod && mod->getSettingValue<bool>("debug-logging");
}

void removeOverlay() {
    if (g_overlay) {
        g_overlay->removeFromParentAndCleanup(true);
        g_overlay = nullptr;
    }
}

void logInput(fwp::InputResult const& result) {
    if (!debugLoggingEnabled()) {
        return;
    }

    if (result.hasWindow) {
        geode::log::debug(
            "Frame Window Pointer: input window={}f tick={}",
            result.window,
            result.physicsTick
        );
    } else {
        geode::log::debug(
            "Frame Window Pointer: first input tick={}",
            result.physicsTick
        );
    }
}

} // namespace

// TODO: VERIFY BINDING: confirm PlayLayer hook names and signatures against the target Geode SDK.
class $modify(FrameWindowPlayLayer, PlayLayer) {
    // TODO: VERIFY BINDING: confirm PlayLayer::onEnter signature.
    void onEnter() {
        PlayLayer::onEnter();

        removeOverlay();
        g_tracker.reset();
        g_tracking = true;

        auto overlay = fwp::FrameOverlay::create();
        if (overlay) {
            g_overlay = overlay;
            this->addChild(g_overlay, 9999);
        } else if (debugLoggingEnabled()) {
            geode::log::debug("Frame Window Pointer: overlay creation failed");
        }
    }

    // TODO: VERIFY BINDING: confirm PlayLayer::postUpdate(float) signature and tick timing.
    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);
        if (!g_tracking) {
            return;
        }

        g_tracker.onPhysicsTick();
        if (g_overlay) {
            g_overlay->refresh(g_tracker.snapshot());
        }
    }

    // TODO: VERIFY BINDING: confirm PlayLayer::resetLevel signature and practice-reset behavior.
    void resetLevel() {
        PlayLayer::resetLevel();

        const bool practiceMode = this->m_isPracticeMode;
        const bool resetOnAttempt =
            Mod::get()->getSettingValue<bool>("reset-on-attempt");
        if (practiceMode || resetOnAttempt) {
            g_tracker.reset();
        }
        if (g_overlay) {
            g_overlay->refresh(g_tracker.snapshot());
        }
    }

    // TODO: VERIFY BINDING: confirm PlayLayer::onQuit signature covers all level-exit paths.
    void onQuit() {
        removeOverlay();
        g_tracker.reset();
        g_tracking = false;
        PlayLayer::onQuit();
    }
};

// TODO: VERIFY BINDING: confirm PlayerObject::pushButton(PlayerButton) signature and enum type.
class $modify(FrameWindowPlayerObject, PlayerObject) {
    // TODO: VERIFY BINDING: confirm PlayerObject::pushButton(PlayerButton) signature.
    void pushButton(PlayerButton button) {
        if (g_tracking) {
            logInput(g_tracker.onInput());
        }
        PlayerObject::pushButton(button);
    }
};

$on_mod(Loaded) {
    geode::log::info("Frame Window Pointer loaded (draft)");
}
