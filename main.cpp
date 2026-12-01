// Curved Alter Spam - Geode hooks.
// All decision logic lives in src/core (plain C++, unit-tested on desktop). This file only:
//   1. intercepts GJBaseGameLayer::handleButton for the Wave (jump button),
//   2. hands the event to the per-player PlayerAssist,
//   3. forwards due events back into the game, once per frame, from PlayLayer::update.
#include <Geode/Geode.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>

#include "Settings.hpp"
#include "core/PlayerAssist.hpp"

#include <chrono>

using namespace geode::prelude;

namespace {

cas::PlayerAssist g_assist[2];     // [0] = player 1, [1] = player 2
bool              g_forwarding = false;   // true while WE call handleButton (bypass our own hook)
std::uint64_t     g_frame = 0;

cas::PlayerAssist& assistFor(bool isPlayer1) { return g_assist[isPlayer1 ? 0 : 1]; }

double nowSec() {
    using clock = std::chrono::steady_clock;
    return std::chrono::duration<double>(clock::now().time_since_epoch()).count();
}

bool isWave(GJBaseGameLayer* gl, bool isPlayer1) {
    PlayerObject* p = isPlayer1 ? gl->m_player1 : gl->m_player2;
    return p && p->m_isDart;   // "dart" is the internal name of the Wave
}

void sendToGame(GJBaseGameLayer* gl, bool isPlayer1, bool down, int button) {
    g_forwarding = true;
    gl->handleButton(down, button, isPlayer1);   // goes through the hook, which passes it on untouched
    g_forwarding = false;
}

void drainPlayer(GJBaseGameLayer* gl, bool isPlayer1) {
    auto& a = assistFor(isPlayer1);
    if (!a.hasPending()) return;
    auto send = [&](bool down, int button) { sendToGame(gl, isPlayer1, down, button); };
    if (!cas::config().active() || !isWave(gl, isPlayer1)) {
        a.flush(send);      // never leave an input stuck in the buffer
        return;
    }
    a.drain(nowSec(), g_frame, send);
}

} // namespace

class $modify(CASGameLayer, GJBaseGameLayer) {
    void handleButton(bool down, int button, bool isPlayer1) {
        if (g_forwarding) {
            GJBaseGameLayer::handleButton(down, button, isPlayer1);
            return;
        }

        auto& a   = assistFor(isPlayer1);
        auto& cfg = cas::config();
        auto* pl  = PlayLayer::get();

        const bool eligible = pl
            && static_cast<GJBaseGameLayer*>(pl) == this   // real levels only, not the editor
            && button == 1                                  // jump button only (not platformer L/R)
            && cfg.active()
            && isWave(this, isPlayer1);

        if (!eligible) {
            if (a.hasPending()) {
                a.flush([&](bool d, int b) { sendToGame(this, isPlayer1, d, b); });
            }
            if (button == 1) a.syncRawState(down);
            GJBaseGameLayer::handleButton(down, button, isPlayer1);
            return;
        }

        const double t = nowSec();
        a.push(down, button, t, cfg);
        a.drain(t, g_frame, [&](bool d, int b) { sendToGame(this, isPlayer1, d, b); });
    }
};

class $modify(CASPlayLayer, PlayLayer) {
    bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
        g_assist[0].reset();
        g_assist[1].reset();
        return PlayLayer::init(level, useReplay, dontCreateObjects);
    }

    void resetLevel() {
        g_assist[0].reset();
        g_assist[1].reset();
        PlayLayer::resetLevel();
    }

    void update(float dt) {
        ++g_frame;
        g_assist[0].setFrameTime(dt);
        g_assist[1].setFrameTime(dt);
        drainPlayer(this, true);    // forward events that became due, before the physics steps run
        drainPlayer(this, false);
        PlayLayer::update(dt);
    }
};
