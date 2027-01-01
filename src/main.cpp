#include <Geode/Geode.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>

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
            "Frame Window Pointer: input window={}f frame={}",
            result.window,
            result.frameTick
        );
    } else {
        geode::log::debug(
            "Frame Window Pointer: first input frame={}",
            result.frameTick
        );
    }
}

} // namespace

class $modify(FrameWindowPlayLayer, PlayLayer) {
    // TODO: VERIFY BINDING: confirm hook signature against the Geode 6.2.0 bindings.
    void onEnterTransitionDidFinish() {
        PlayLayer::onEnterTransitionDidFinish();
        removeOverlay();
        g_tracker.reset();
        g_tracking = true;

        auto overlay = fwp::FrameOverlay::create();
        if (overlay && this->m_uiLayer) {
            g_overlay = overlay;
            this->m_uiLayer->addChild(g_overlay, 9999);
            g_overlay->refresh(g_tracker.snapshot());
        } else if (debugLoggingEnabled()) {
            geode::log::debug(
                "Frame Window Pointer: overlay or PlayLayer UI layer unavailable"
            );
        }
    }

    // TODO: VERIFY BINDING: confirm hook signature and frame timing against the target bindings.
    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);
        if (!g_tracking) {
            return;
        }

        g_tracker.onFrameTick();
        if (g_overlay) {
            g_overlay->refresh(g_tracker.snapshot());
        }
    }

    // TODO: VERIFY BINDING: confirm resetLevel signature and practice-reset behavior.
    void resetLevel() {
        PlayLayer::resetLevel();

        auto mod = Mod::get();
        if (this->m_isPracticeMode ||
            (mod && mod->getSettingValue<bool>("reset-on-attempt"))) {
            g_tracker.reset();
        }
        if (g_overlay) {
            g_overlay->refresh(g_tracker.snapshot());
        }
    }

    // TODO: VERIFY BINDING: confirm onExit signature and lifecycle dispatch.
    void onExit() {
        removeOverlay();
        g_tracker.reset();
        g_tracking = false;
        PlayLayer::onExit();
    }
};

class $modify(FrameWindowBaseGameLayer, GJBaseGameLayer) {
    // TODO: VERIFY BINDING: confirm handleButton(bool, int, bool) signature.
    void handleButton(bool pushed, int button, bool player1) {
        GJBaseGameLayer::handleButton(pushed, button, player1);

        auto playLayer = PlayLayer::get();
        if (pushed && player1 && g_tracking && playLayer &&
            static_cast<GJBaseGameLayer*>(playLayer) == this) {
            logInput(g_tracker.onInput());
        }
    }
};

$on_mod(Loaded) {
    geode::log::info("Frame Window Pointer loaded (draft)");
}
