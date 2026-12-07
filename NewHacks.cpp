// The smaller Mega Hack-style hacks. Each one is a small hook into the game.
#include "NewHacks.hpp"
#include "Config.hpp"
#include "Hacks.hpp"
#include "Overlay.hpp"

#include <Geode/Geode.hpp>
#include <Geode/modify/CCTextInputNode.hpp>
#include <Geode/modify/DrawGridLayer.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/modify/FMODAudioEngine.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/GameObject.hpp>
#include <Geode/modify/GameStatsManager.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>
#include <Geode/modify/UILayer.hpp>

#include <cmath>
#include <string>

using namespace geode::prelude;

namespace newhacks {

void onReset(PlayLayer* pl) {
    auto const& c = cfg();
    if (c.forcePlatformer && !pl->m_isPlatformer) {
        pl->m_isPlatformer = true;
        if (pl->m_player1) pl->m_player1->togglePlatformerMode(true);
        if (pl->m_player2) pl->m_player2->togglePlatformerMode(true);
        if (pl->m_uiLayer) pl->m_uiLayer->togglePlatformerMode(true);
    }
}

void postUpdate(PlayLayer* pl) {
    auto const& c = cfg();
    // Hide Pause Button
    static bool s_hidBtn = false;
    if (pl->m_uiLayer && pl->m_uiLayer->m_pauseBtn) {
        if (c.hidePauseBtn) {
            pl->m_uiLayer->m_pauseBtn->setVisible(false);
            s_hidBtn = true;
        } else if (s_hidBtn) {
            pl->m_uiLayer->m_pauseBtn->setVisible(true);
            s_hidBtn = false;
        }
    }
    // Always Show Trail
    if (c.alwaysTrail && !c.noTrail) {
        for (auto p : {pl->m_player1, pl->m_player2})
            if (p && p->m_regularTrail && !p->m_isDead) p->m_regularTrail->resumeStroke();
    }
}

bool blocksDeath(GameObject* by) {
    if (!by || !cfg().noSpikes) return false;
    return by->m_objectType == GameObjectType::Hazard;
}

void instantComplete() {
    auto pl = hacks::playLayer();
    if (!pl) {
        overlay::toast("Open a level first.", overlay::Warn);
        return;
    }
    if (pl->m_isPlatformer) {
        overlay::toast("Instant Complete doesn't work on platformer levels.", overlay::Warn);
        return;
    }
    // counts as a cheat: this attempt never saves
    hacks::flagAttempt();
    pl->playEndAnimationToPos(pl->getEndPosition());
    overlay::toast("Instant Complete (nothing gets saved)", overlay::Info);
}

}  // namespace newhacks

// ---------------------------------------------------------------------------
//  Player
// ---------------------------------------------------------------------------
class $modify(TBPlayerHacks, PlayerObject) {
    // Freeze Player: the player stops moving (the level keeps going)
    void update(float dt) {
        if (cfg().freezePlayer && hacks::playLayer() && !m_isDead) return;
        PlayerObject::update(dt);
    }

    // No Orb Ring: no circle when you click an orb
    void spawnCircle() {
        if (cfg().noOrbRing) return;
        PlayerObject::spawnCircle();
    }
};

// Hitbox Multiplier: bigger or smaller hitboxes (player / spikes / blocks)
class $modify(TBObjectRect, GameObject) {
    // No Glow: objects in levels are made without their glow
    void addGlow(std::string frame) {
        if (cfg().noGlow && (hacks::g_inInit || hacks::playLayer())) return;
        GameObject::addGlow(frame);
    }

    cocos2d::CCRect const& getObjectRect() {
        auto const& orig = GameObject::getObjectRect();
        auto const& c = cfg();
        if (!c.hitboxMult) return orig;
        auto pl = hacks::playLayer();
        if (!pl) return orig;
        float sx = 1.f, sy = 1.f;
        GameObject* self = this;
        if (self == pl->m_player1 || self == pl->m_player2) {
            sx = c.hmPlayerW;
            sy = c.hmPlayerH;
        } else if (m_objectType == GameObjectType::Hazard) {
            sx = c.hmHazardW;
            sy = c.hmHazardH;
        } else if (m_objectType == GameObjectType::Solid) {
            sx = c.hmSolidW;
            sy = c.hmSolidH;
        } else {
            return orig;
        }
        if (sx == 1.f && sy == 1.f) return orig;
        // the game reads the result right away, so a small ring of copies is enough
        static thread_local CCRect s_ring[64];
        static thread_local unsigned s_i = 0;
        CCRect& r = s_ring[s_i++ & 63u];
        float w = orig.size.width * sx, h = orig.size.height * sy;
        r = CCRect(orig.getMidX() - w * 0.5f, orig.getMidY() - h * 0.5f, w, h);
        return r;
    }
};

// ---------------------------------------------------------------------------
//  Level
// ---------------------------------------------------------------------------
class $modify(TBLevelHacks, GJBaseGameLayer) {
    // No Mirror: mirror portals do nothing
    void toggleFlipped(bool flip, bool noEffects) {
        if (cfg().noMirror) return;
        GJBaseGameLayer::toggleFlipped(flip, noEffects);
    }

    // No Camera Shake
    void shakeCamera(float duration, float strength, float interval) {
        if (cfg().noShake) return;
        GJBaseGameLayer::shakeCamera(duration, strength, interval);
    }

    // No Portal Lightning
    void lightningFlash(CCPoint from, CCPoint to, ccColor3B color, float lineWidth, float duration, int displacement,
                        bool flash, float opacity) {
        if (cfg().noLightning) return;
        GJBaseGameLayer::lightningFlash(from, to, color, lineWidth, duration, displacement, flash, opacity);
    }
};

class $modify(TBPlayLayerHacks, PlayLayer) {
    // No Glow: objects are built without their glow
    void addObject(GameObject* object) {
        if (cfg().noGlow && object) object->m_hasNoGlow = true;
        PlayLayer::addObject(object);
    }
};

// No Death Sound
class $modify(TBSound, FMODAudioEngine) {
    static bool isDeathSound(std::string const& path) {
        return path.find("explode_11") != std::string::npos;
    }
    int playEffect(std::string path, float speed, float unknown, float volume) {
        if (cfg().noDeathSound && hacks::playLayer() && isDeathSound(path)) return 0;
        return FMODAudioEngine::playEffect(path, speed, unknown, volume);
    }
    int playEffect(std::string path) {
        if (cfg().noDeathSound && hacks::playLayer() && isDeathSound(path)) return 0;
        return FMODAudioEngine::playEffect(path);
    }
};

// Ignore ESC: Esc doesn't pause the level
class $modify(TBUILayer, UILayer) {
    void keyDown(enumKeyCodes key, double timestamp) {
        if (cfg().ignoreEsc && key == KEY_Escape) return;
        UILayer::keyDown(key, timestamp);
    }
};

class $modify(TBPause, PauseLayer) {
    // Hide Pause Menu: the game pauses, but you don't see the menu
    void customSetup() {
        PauseLayer::customSetup();
        if (cfg().hidePauseMenu) this->setVisible(false);
    }

    // Confirm Exit: "Are you sure?" before leaving a level
    void onQuit(CCObject* sender) {
        static bool s_sure = false;  // the player said "Leave": let it through this time
        if (!cfg().confirmExit || s_sure) {
            s_sure = false;
            PauseLayer::onQuit(sender);
            return;
        }
        Ref<PauseLayer> self = this;
        createQuickPopup("Leave level?", "Do you really want to <cy>leave</c> this level?", "Stay", "Leave",
                         [self](auto, bool leave) {
                             if (!leave) return;
                             s_sure = true;
                             self->onQuit(nullptr);
                         });
    }
};

// Practice Music Hack: the song plays normally in practice mode
class $modify(TBStats, GameStatsManager) {
    bool isItemUnlocked(UnlockType type, int id) {
        if (cfg().practiceMusic && type == UnlockType::GJItem && id == 17) return true;
        return GameStatsManager::isItemUnlocked(type, id);
    }
};

// ---------------------------------------------------------------------------
//  Bypass
// ---------------------------------------------------------------------------
class $modify(TBTextInput, CCTextInputNode) {
    // Text Length + Character Filter: type anything, as long as you want
    bool onTextFieldInsertText(CCTextFieldTTF* field, char const* text, int len, enumKeyCodes key) {
        auto const& c = cfg();
        if (!c.textLength && !c.charFilter) return CCTextInputNode::onTextFieldInsertText(field, text, len, key);
        int oldMax = m_maxLabelLength;
        std::string oldChars = m_allowedChars;
        if (c.textLength) m_maxLabelLength = 100000;
        if (c.charFilter) {
            static std::string const all = [] {
                std::string s;
                for (int ch = 32; ch < 127; ch++) s += static_cast<char>(ch);
                return s;
            }();
            m_allowedChars = all;
        }
        bool r = CCTextInputNode::onTextFieldInsertText(field, text, len, key);
        if (c.textLength) m_maxLabelLength = oldMax;
        if (c.charFilter) m_allowedChars = oldChars;
        return r;
    }
};

// ---------------------------------------------------------------------------
//  Creator
// ---------------------------------------------------------------------------
class $modify(TBEditorUI, EditorUI) {
    // Free Scroll: the editor doesn't stop you at the edges
    void constrainGameLayerPosition(float x, float y) {
        if (cfg().freeScroll) return;
        EditorUI::constrainGameLayerPosition(x, y);
    }

    // Zoom Bypass: zoom further in and out than the game allows
    void updateZoom(float zoom) {
        EditorUI::updateZoom(zoom);
        if (!cfg().zoomBypass || !m_editorLayer || !m_editorLayer->m_objectLayer) return;
        float z = zoom < 0.02f ? 0.02f : (zoom > 50.f ? 50.f : zoom);
        if (std::fabs(m_editorLayer->m_objectLayer->getScale() - z) > 0.0001f) m_editorLayer->m_objectLayer->setScale(z);
    }
};

class $modify(TBGrid, DrawGridLayer) {
    // Hide Grid
    void draw() {
        if (cfg().hideGrid) return;
        DrawGridLayer::draw();
    }
};
