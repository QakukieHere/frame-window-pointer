#include <Geode/Geode.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>

#include "analyzer/AttemptStore.hpp"
#include "analyzer/WindowAnalyzer.hpp"
#include "tracker/FrameTracker.hpp"
#include "ui/FrameOverlay.hpp"

#include <algorithm>
#include <cstdlib>
#include <string>
#include <vector>

using namespace geode::prelude;

namespace {

enum class PlayMode {
    Live,
    Analyzing,
    Previewing,
};

constexpr int ATTEMPT_LABEL_TAG = 62001;

fwp::AttemptStore g_attempts;
fwp::WindowAnalyzer g_analyzer;
fwp::FrameTracker g_tracker;
fwp::FrameOverlay* g_overlay = nullptr;
std::vector<fwp::ShiftedInput> g_playbackInputs;
std::size_t g_playbackIndex = 0;
PlayMode g_mode = PlayMode::Live;
int g_recordFrame = 0;
int g_playbackFrame = 0;
int g_previewHorizon = 0;
int g_selectedAttempt = 0;
bool g_recording = false;
bool g_resetIssued = false;
bool g_trialDied = false;
bool g_trialCompleted = false;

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

std::vector<fwp::AttemptRecord> menuAttempts() {
    g_attempts.saveCurrentPreview(g_recordFrame);
    return g_attempts.attemptsForMenu(g_recordFrame);
}

fwp::FrameSnapshot displayedSnapshot() {
    if (g_mode == PlayMode::Analyzing || g_mode == PlayMode::Previewing ||
        g_analyzer.isComplete()) {
        return g_analyzer.snapshot();
    }
    return g_tracker.snapshot();
}

std::string displayedStatus() {
    if (g_mode == PlayMode::Analyzing) {
        return g_analyzer.statusText();
    }
    if (g_mode == PlayMode::Previewing) {
        return "Previewing selected attempt";
    }
    if (g_analyzer.isComplete()) {
        return g_analyzer.statusText();
    }
    return {};
}

bool analysisVisible() {
    return g_mode != PlayMode::Live;
}

void refreshInterface() {
    if (g_overlay) {
        g_overlay->refresh(
            displayedSnapshot(),
            displayedStatus(),
            analysisVisible()
        );
    }
}

void finishRecordedAttempt(bool completedLevel, bool died = false) {
    if (!g_recording) {
        return;
    }
    const bool hadInputs = g_attempts.hasCurrentInputs();
    g_attempts.finishAttempt(g_recordFrame, completedLevel, died);
    g_recording = false;
    const auto attempts = g_attempts.attemptsForMenu(g_recordFrame);
    if (hadInputs && !attempts.empty()) {
        g_selectedAttempt = static_cast<int>(attempts.size()) - 1;
        if (debugLoggingEnabled()) {
            geode::log::debug(
                "Frame Window Pointer: saved attempt {} at frame {}",
                attempts.back().id,
                g_recordFrame
            );
        }
    }
}

void prepareNextReplay(PlayLayer* layer) {
    if (!layer) {
        g_mode = PlayMode::Live;
        g_analyzer.reset();
        return;
    }

    g_trialDied = false;
    g_trialCompleted = false;
    g_playbackFrame = 0;
    g_playbackIndex = 0;

    if (g_analyzer.hasError()) {
        g_mode = PlayMode::Live;
        g_playbackInputs.clear();
        g_previewHorizon = 0;
        g_recording = true;
        g_recordFrame = 0;
        g_tracker.reset();
        g_attempts.beginAttempt();
        g_resetIssued = true;
        layer->resetLevelFromStart();
        g_resetIssued = false;
        return;
    }

    if (g_analyzer.isRunning()) {
        g_playbackInputs = g_analyzer.shiftedInputs();
    } else if (g_analyzer.isComplete()) {
        g_attempts.saveWindows(
            g_analyzer.source().id,
            g_analyzer.results()
        );
        g_mode = PlayMode::Previewing;
        g_previewHorizon = g_analyzer.horizonFrame();
        g_playbackInputs = g_analyzer.shiftedInputs();
    }

    g_resetIssued = true;
    layer->resetLevelFromStart();
    g_resetIssued = false;
}

void stopAnalysis(PlayLayer* layer) {
    g_mode = PlayMode::Live;
    g_analyzer.reset();
    g_playbackInputs.clear();
    g_playbackIndex = 0;
    g_trialDied = false;
    g_trialCompleted = false;
    g_recordFrame = 0;
    g_tracker.reset();
    if (layer) {
        g_attempts.discardCurrent();
        g_recording = true;
        g_attempts.beginAttempt();
        g_resetIssued = true;
        layer->resetLevelFromStart();
        g_resetIssued = false;
    }
}

void dispatchPlaybackInputs(PlayLayer* layer) {
    if (!layer) {
        return;
    }

    while (g_playbackIndex < g_playbackInputs.size() &&
           g_playbackInputs[g_playbackIndex].frame <= g_playbackFrame) {
        auto const& input = g_playbackInputs[g_playbackIndex++];
        // TODO: VERIFY BINDING: confirm handleButton argument order for 2.2091.
        layer->handleButton(input.down, input.button, true);
    }
}

void completeAnalysisTrial(PlayLayer* layer) {
    bool reachedHorizon = false;
    if (g_analyzer.isBaselineTrial()) {
        const int frameDifference =
            std::abs(g_playbackFrame - g_analyzer.horizonFrame());
        if (!g_analyzer.source().ended) {
            reachedHorizon =
                !g_trialDied &&
                g_playbackFrame >= g_analyzer.horizonFrame();
        } else if (g_analyzer.sourceWasCompleted()) {
            reachedHorizon = g_trialCompleted && frameDifference <= 1;
        } else if (g_analyzer.source().died) {
            reachedHorizon = g_trialDied && frameDifference <= 1;
        } else {
            reachedHorizon =
                !g_trialDied &&
                g_playbackFrame >= g_analyzer.horizonFrame();
        }
    } else {
        reachedHorizon =
            !g_trialDied &&
            (g_trialCompleted ||
             (!g_analyzer.sourceWasCompleted() &&
              g_playbackFrame >= g_analyzer.horizonFrame()));
    }
    g_analyzer.finishTrial(reachedHorizon);
    prepareNextReplay(layer);
}

void finishPreview(PlayLayer* layer) {
    g_mode = PlayMode::Live;
    g_playbackInputs.clear();
    g_playbackIndex = 0;
    g_recordFrame = 0;
    g_tracker.reset();
    g_previewHorizon = 0;
    g_attempts.discardCurrent();
    g_recording = true;
    g_attempts.beginAttempt();
    if (layer) {
        g_resetIssued = true;
        layer->resetLevelFromStart();
        g_resetIssued = false;
    }
}

void startPreview(PlayLayer* layer, fwp::AttemptRecord const& attempt) {
    if (!layer) {
        return;
    }
    if (g_analyzer.isComplete() && g_analyzer.source().id != attempt.id) {
        g_analyzer.reset();
    }

    g_mode = PlayMode::Previewing;
    g_recording = false;
    g_attempts.discardCurrent();
    g_trialDied = false;
    g_trialCompleted = false;
    g_playbackFrame = 0;
    g_previewHorizon = attempt.endFrame;
    g_playbackIndex = 0;
    g_playbackInputs.clear();
    g_playbackInputs.reserve(attempt.inputs.size());
    for (auto const& input : attempt.inputs) {
        g_playbackInputs.push_back({input.frame, input.button, input.down});
    }
    std::stable_sort(
        g_playbackInputs.begin(),
        g_playbackInputs.end(),
        [](fwp::ShiftedInput const& lhs, fwp::ShiftedInput const& rhs) {
            return lhs.frame < rhs.frame;
        }
    );

    g_resetIssued = true;
    layer->resetLevelFromStart();
    g_resetIssued = false;
}

std::string attemptDescription(fwp::AttemptRecord const& attempt) {
    const auto clicks = static_cast<std::size_t>(std::count_if(
        attempt.inputs.begin(),
        attempt.inputs.end(),
        [](fwp::AttemptInput const& input) { return input.down; }
    ));
    const char* ending = attempt.completedLevel
        ? "Complete"
        : (attempt.died ? "Died" : (attempt.ended ? "Reset" : "In progress"));
    return fmt::format(
        "Attempt {} | {} | {} clicks | {}f",
        attempt.id,
        ending,
        clicks,
        attempt.endFrame
    );
}

void refreshPauseAttemptLabel(PauseLayer* layer) {
    if (!layer) {
        return;
    }
    auto label = static_cast<CCLabelBMFont*>(
        layer->getChildByTag(ATTEMPT_LABEL_TAG)
    );
    if (!label) {
        return;
    }

    const auto attempts = menuAttempts();
    if (attempts.empty()) {
        label->setString("No recorded attempts yet");
        return;
    }

    g_selectedAttempt = std::clamp(
        g_selectedAttempt,
        0,
        static_cast<int>(attempts.size()) - 1
    );
    label->setString(
        attemptDescription(attempts[static_cast<std::size_t>(g_selectedAttempt)])
            .c_str()
    );
}

} // namespace

class $modify(FrameWindowPlayLayer, PlayLayer) {
    // TODO: VERIFY BINDING: confirm init signature against Geode 6.2.0.
    bool init(GJGameLevel* level, bool dontCreateObjects) {
        if (!PlayLayer::init(level, dontCreateObjects)) {
            return false;
        }

        removeOverlay();
        g_attempts.reset();
        g_analyzer.reset();
        g_tracker.reset();
        g_recordFrame = 0;
        g_playbackFrame = 0;
        g_previewHorizon = 0;
        g_selectedAttempt = 0;
        g_mode = PlayMode::Live;
        g_recording = true;
        g_attempts.beginAttempt();

        auto overlay = fwp::FrameOverlay::create();
        if (overlay && this->m_uiLayer) {
            g_overlay = overlay;
            this->m_uiLayer->addChild(g_overlay, 9999);
            refreshInterface();
        } else if (debugLoggingEnabled()) {
            geode::log::debug(
                "Frame Window Pointer: overlay or PlayLayer UI layer unavailable"
            );
        }
        return true;
    }

    // TODO: VERIFY BINDING: confirm update timing against 2.2091 physics.
    void update(float dt) {
        if (g_mode == PlayMode::Analyzing || g_mode == PlayMode::Previewing) {
            dispatchPlaybackInputs(this);
        }
        PlayLayer::update(dt);
    }

    // TODO: VERIFY BINDING: confirm postUpdate timing against 2.2091 physics.
    void postUpdate(float dt) {
        if (g_mode == PlayMode::Analyzing) {
            PlayLayer::postUpdate(dt);
            ++g_playbackFrame;
            if (g_trialDied || g_trialCompleted ||
                g_playbackFrame >= g_analyzer.horizonFrame()) {
                completeAnalysisTrial(this);
            }
        } else if (g_mode == PlayMode::Previewing) {
            PlayLayer::postUpdate(dt);
            ++g_playbackFrame;
            if (g_trialDied || g_trialCompleted ||
                g_playbackFrame >= g_previewHorizon) {
                finishPreview(this);
            }
        } else {
            PlayLayer::postUpdate(dt);
            ++g_recordFrame;
            g_tracker.onFrameTick();
        }

        refreshInterface();
    }

    // TODO: VERIFY BINDING: confirm resetLevel and resetLevelFromStart interaction.
    void resetLevel() {
        if (g_mode != PlayMode::Live && !g_resetIssued) {
            return;
        }

        if (g_mode == PlayMode::Live && g_recording) {
            finishRecordedAttempt(false);
        }
        if (g_mode == PlayMode::Live && !g_resetIssued) {
            auto mod = Mod::get();
            if (mod && mod->getSettingValue<bool>("reset-on-attempt")) {
                g_analyzer.reset();
            }
        }

        PlayLayer::resetLevel();
        g_tracker.reset();
        g_recordFrame = 0;
        if (g_mode == PlayMode::Live) {
            g_recording = true;
            g_attempts.beginAttempt();
        } else {
            g_playbackFrame = 0;
        }
    }

    // TODO: VERIFY BINDING: confirm destroyPlayer signature and player death timing.
    void destroyPlayer(PlayerObject* player, GameObject* object) {
        PlayLayer::destroyPlayer(player, object);
        if (player != this->m_player1) {
            return;
        }

        if (g_mode == PlayMode::Analyzing || g_mode == PlayMode::Previewing) {
            g_trialDied = true;
        } else {
            finishRecordedAttempt(false, true);
        }
    }

    // TODO: VERIFY BINDING: confirm levelComplete signature and completion timing.
    void levelComplete() {
        PlayLayer::levelComplete();
        if (g_mode == PlayMode::Analyzing || g_mode == PlayMode::Previewing) {
            g_trialCompleted = true;
        } else {
            finishRecordedAttempt(true);
        }
    }

    // TODO: VERIFY BINDING: confirm onExit lifecycle dispatch.
    void onExit() {
        removeOverlay();
        g_attempts.reset();
        g_analyzer.reset();
        g_tracker.reset();
        g_mode = PlayMode::Live;
        g_recording = false;
        g_playbackInputs.clear();
        g_previewHorizon = 0;
        PlayLayer::onExit();
    }

};

class $modify(FrameWindowBaseGameLayer, GJBaseGameLayer) {
    // TODO: VERIFY BINDING: confirm queueButton signature for Geode 6.2.0.
    void queueButton(int button, bool push, bool isPlayer2, double timestamp) {
        if (g_mode != PlayMode::Live) {
            return;
        }

        auto playLayer = PlayLayer::get();
        if (playLayer && static_cast<GJBaseGameLayer*>(playLayer) == this &&
            !isPlayer2 && g_recording) {
            g_attempts.recordInput(g_recordFrame, button, push);
        }

        GJBaseGameLayer::queueButton(button, push, isPlayer2, timestamp);
    }
};

class $modify(FrameWindowPauseLayer, PauseLayer) {
    // TODO: VERIFY BINDING: confirm customSetup signature against 2.2091.
    void customSetup() {
        PauseLayer::customSetup();
        g_attempts.saveCurrentPreview(g_recordFrame);

        if (auto oldLabel = this->getChildByTag(ATTEMPT_LABEL_TAG)) {
            oldLabel->removeFromParentAndCleanup(true);
        }

        auto director = CCDirector::sharedDirector();
        if (!director) {
            return;
        }
        const auto screenSize = director->getWinSize();
        auto label = CCLabelBMFont::create("", "bigFont.fnt");
        if (label) {
            label->setTag(ATTEMPT_LABEL_TAG);
            label->setScale(0.42f);
            label->setPosition({screenSize.width / 2.0f, screenSize.height * 0.20f});
            this->addChild(label, 10001);
        }

        auto menu = CCMenu::create();
        if (!menu) {
            return;
        }
        menu->setPosition({screenSize.width / 2.0f, screenSize.height * 0.15f});
        auto previousSprite = ButtonSprite::create("Prev");
        auto nextSprite = ButtonSprite::create("Next");
        auto previewSprite = ButtonSprite::create("Preview");
        auto analyzeSprite =
            ButtonSprite::create(g_mode == PlayMode::Live ? "Analyze" : "Stop");
        auto previous = previousSprite
            ? CCMenuItemSpriteExtra::create(
                  previousSprite,
                  this,
                  menu_selector(FrameWindowPauseLayer::onFwpPrevious)
              )
            : nullptr;
        auto next = nextSprite
            ? CCMenuItemSpriteExtra::create(
                  nextSprite,
                  this,
                  menu_selector(FrameWindowPauseLayer::onFwpNext)
              )
            : nullptr;
        auto preview = previewSprite
            ? CCMenuItemSpriteExtra::create(
                  previewSprite,
                  this,
                  menu_selector(FrameWindowPauseLayer::onFwpPreview)
              )
            : nullptr;
        auto analyze = analyzeSprite
            ? CCMenuItemSpriteExtra::create(
                  analyzeSprite,
                  this,
                  menu_selector(FrameWindowPauseLayer::onFwpAnalyze)
              )
            : nullptr;
        if (previous && next && preview && analyze) {
            previous->setPosition({-165.0f, 0.0f});
            next->setPosition({-55.0f, 0.0f});
            preview->setPosition({55.0f, 0.0f});
            analyze->setPosition({165.0f, 0.0f});
            menu->addChild(previous);
            menu->addChild(next);
            menu->addChild(preview);
            menu->addChild(analyze);
            this->addChild(menu, 10001);
        }
        refreshPauseAttemptLabel(this);
    }

    void onFwpPrevious(CCObject*) {
        const auto attempts = menuAttempts();
        if (attempts.empty()) {
            return;
        }
        g_selectedAttempt =
            (g_selectedAttempt + static_cast<int>(attempts.size()) - 1) %
            static_cast<int>(attempts.size());
        refreshPauseAttemptLabel(this);
    }

    void onFwpNext(CCObject*) {
        const auto attempts = menuAttempts();
        if (attempts.empty()) {
            return;
        }
        g_selectedAttempt =
            (g_selectedAttempt + 1) % static_cast<int>(attempts.size());
        refreshPauseAttemptLabel(this);
    }

    void onFwpPreview(CCObject* sender) {
        const auto attempts = menuAttempts();
        if (attempts.empty()) {
            Notification::create("No saved attempts to preview")->show();
            return;
        }
        auto layer = PlayLayer::get();
        if (!layer) {
            Notification::create("PlayLayer is unavailable")->show();
            return;
        }
        g_selectedAttempt = std::clamp(
            g_selectedAttempt,
            0,
            static_cast<int>(attempts.size()) - 1
        );
        startPreview(
            layer,
            attempts[static_cast<std::size_t>(g_selectedAttempt)]
        );
        // TODO: VERIFY BINDING: confirm PauseLayer::onResume(CCObject*) binding.
        PauseLayer::onResume(sender);
    }

    void onFwpAnalyze(CCObject* sender) {
        if (g_mode != PlayMode::Live) {
            auto layer = PlayLayer::get();
            if (layer) {
                stopAnalysis(layer);
            }
            // TODO: VERIFY BINDING: confirm PauseLayer::onResume(CCObject*) binding.
            PauseLayer::onResume(sender);
            return;
        }

        const auto attempts = menuAttempts();
        if (attempts.empty()) {
            Notification::create("No saved attempts to analyze")->show();
            return;
        }

        auto layer = PlayLayer::get();
        if (!layer) {
            Notification::create("PlayLayer is unavailable")->show();
            return;
        }
        g_selectedAttempt = std::clamp(
            g_selectedAttempt,
            0,
            static_cast<int>(attempts.size()) - 1
        );
        const bool started = g_analyzer.start(
            attempts[static_cast<std::size_t>(g_selectedAttempt)]
        );
        if (!started) {
            Notification::create("Selected attempt has no recorded clicks")->show();
            return;
        }

        g_mode = PlayMode::Analyzing;
        g_recording = false;
        g_attempts.discardCurrent();
        // TODO: VERIFY BINDING: confirm PauseLayer::onResume(CCObject*) binding.
        PauseLayer::onResume(sender);
        prepareNextReplay(layer);
    }
};

$on_mod(Loaded) {
    geode::log::info("Frame Window Pointer loaded (attempt replay analyzer draft)");
}
