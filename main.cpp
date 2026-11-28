#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/modify/GameManager.hpp>
#include <Geode/modify/GameStatsManager.hpp>
#include <algorithm>
#include <cmath>
#include <ctime>
#include <string>
#include <vector>

using namespace geode::prelude;

// ===================== Опції (ключ, значення за замовчуванням) =====================
#define JKL_OPTS(X) \
    X(noclip, 0) X(noclip_p1, 0) X(noclip_p2, 0) X(no_spikes, 0) X(no_solids, 0) X(np_only, 0) \
    X(start_practice, 0) X(auto_cp, 0) X(cp_interval, 5) \
    X(speed_on, 0) X(speed, 1) X(speed_level, 0) \
    X(rainbow, 0) X(rainbow2, 0) X(rainbow_speed, 1) X(hide_p1, 0) X(hide_p2, 0) \
    X(hitbox, 0) X(hitbox_death, 0) X(hitbox_trail, 0) X(hitbox_fill, 1) X(hitbox_thick, 0) X(hitbox_alpha, 0.3f) \
    X(lbl_percent, 0) X(lbl_time, 0) X(lbl_attempt, 0) X(lbl_deaths, 0) X(lbl_noclip, 0) \
    X(lbl_x, 0) X(lbl_y, 0) X(lbl_clock, 0) X(lbl_name, 0) X(lbl_mode, 0) X(lbl_mark, 0) \
    X(hud_alpha, 0.8f) X(hud_scale, 1) X(hud_bottom, 0) X(show_fps, 0) \
    X(unlock_icons, 0) X(unlock_colors, 0) X(unlock_items, 0)

enum Opt {
#define X(n, d) O_##n,
    JKL_OPTS(X)
#undef X
    O_COUNT
};

static char const* const KEY[O_COUNT] = {
#define X(n, d) #n,
    JKL_OPTS(X)
#undef X
};

static float const DEF[O_COUNT] = {
#define X(n, d) static_cast<float>(d),
    JKL_OPTS(X)
#undef X
};

static float g_val[O_COUNT] = {};
static bool g_loaded = false;

static std::string keyOf(int o) { return std::string("jkl_") + KEY[o]; }

static void ensureLoaded() {
    if (g_loaded) return;
    g_loaded = true;
    for (int i = 0; i < O_COUNT; i++) {
        g_val[i] = Mod::get()->getSavedValue<float>(keyOf(i), DEF[i]);
    }
}

static void setOpt(int o, float v) {
    g_val[o] = v;
    Mod::get()->setSavedValue<float>(keyOf(o), v);
}

static bool on(int o) { return g_val[o] > 0.5f; }

// ===================== Допоміжні функції =====================
static void applySpeed() {
    float s = 1.f;
    if (on(O_speed_on) && (!on(O_speed_level) || PlayLayer::get() != nullptr)) {
        s = std::max(0.05f, g_val[O_speed]);
    }
    CCDirector::get()->getScheduler()->setTimeScale(s);
}

static void applyStats() {
    CCDirector::get()->setDisplayStats(on(O_show_fps));
}

static void afterChange(int opt) {
    if (opt == O_speed_on || opt == O_speed || opt == O_speed_level) applySpeed();
    if (opt == O_show_fps) applyStats();
}

static ccColor3B hsv(float h) {
    float r, g, b;
    int i = static_cast<int>(h * 6.f);
    float f = h * 6.f - static_cast<float>(i);
    float q = 1.f - f;
    switch (i % 6) {
        case 0: r = 1.f; g = f;   b = 0.f; break;
        case 1: r = q;   g = 1.f; b = 0.f; break;
        case 2: r = 0.f; g = 1.f; b = f;   break;
        case 3: r = 0.f; g = q;   b = 1.f; break;
        case 4: r = f;   g = 0.f; b = 1.f; break;
        default: r = 1.f; g = 0.f; b = q;  break;
    }
    return ccc3(static_cast<GLubyte>(r * 255.f),
                static_cast<GLubyte>(g * 255.f),
                static_cast<GLubyte>(b * 255.f));
}

static void drawRect(CCDrawNode* n, CCRect const& r, float cr, float cg, float cb,
                     float fillA, bool fill, float bw) {
    CCPoint v[4] = {
        ccp(r.origin.x, r.origin.y),
        ccp(r.origin.x + r.size.width, r.origin.y),
        ccp(r.origin.x + r.size.width, r.origin.y + r.size.height),
        ccp(r.origin.x, r.origin.y + r.size.height)
    };
    n->drawPolygon(v, 4, ccc4f(cr, cg, cb, fill ? fillA : 0.f), bw, ccc4f(cr, cg, cb, 1.f));
}

static void hidePlayer(PlayerObject* p, bool want, bool& state) {
    if (!p) return;
    if (want) {
        p->setVisible(false);
        state = true;
    } else if (state) {
        p->setVisible(true);
        state = false;
    }
}

static void openProfile() {
    int id = GJAccountManager::get()->m_accountID;
    if (id <= 0) {
        FLAlertLayer::create("JklMOD", "You are not logged in to a GD account.", "OK")->show();
        return;
    }
    ProfilePage::create(id, true)->show();
}

static void notInLevel() {
    Notification::create("Use this inside a level (pause menu)", NotificationIcon::Error)->show();
}

// ===================== Список функцій для меню =====================
enum Act { ACT_RESTART, ACT_PRACTICE, ACT_PROFILE, ACT_SPEED, ACT_UNLOCK_ALL, ACT_LOCK_ALL, ACT_RESET, ACT_TEXT };

struct Entry {
    int tab = 0;
    int opt = -1;
    char const* label = "";
    char const* info = nullptr;
    int setOpt = -1;
    char const* setName = nullptr;
    float mn = 0.f, mx = 0.f, st = 0.f;
    int act = -1;
};

static Entry mkTog(int tab, int opt, char const* label, char const* info = nullptr,
                   int setOpt = -1, char const* setName = nullptr,
                   float mn = 0.f, float mx = 0.f, float st = 0.f) {
    Entry e;
    e.tab = tab; e.opt = opt; e.label = label; e.info = info;
    e.setOpt = setOpt; e.setName = setName; e.mn = mn; e.mx = mx; e.st = st;
    return e;
}

static Entry mkAct(int tab, int act, char const* label, float arg = 0.f) {
    Entry e;
    e.tab = tab; e.act = act; e.label = label; e.mn = arg;
    return e;
}

static char const* const TAB_NAMES[7] = {
    "Level", "Speedhack", "Visual", "Labels", "Bypass", "Misc", "Settings"
};

static std::vector<Entry> const& entries() {
    static std::vector<Entry> v = {
        // ---- 0: Level ----
        mkTog(0, O_noclip, "Noclip", "Player does not die from hazards or blocks."),
        mkTog(0, O_noclip_p1, "Noclip P1", "Noclip for player 1 only."),
        mkTog(0, O_noclip_p2, "Noclip P2", "Noclip for player 2 only (dual mode)."),
        mkTog(0, O_no_spikes, "No Spikes", "Spikes and other hazards do not kill you."),
        mkTog(0, O_no_solids, "No Solids", "Touching blocks does not kill you."),
        mkTog(0, O_np_only, "Practice Only", "Noclip options work only in practice mode."),
        mkTog(0, O_start_practice, "Start Practice", "Levels start in practice mode."),
        mkTog(0, O_auto_cp, "Auto Checkpoint", "Places checkpoints automatically in practice mode.",
              O_cp_interval, "Interval (sec)", 1.f, 30.f, 1.f),

        // ---- 1: Speedhack ----
        mkTog(1, O_speed_on, "Speedhack", "Changes the game speed. Use + to set the value.",
              O_speed, "Speed", 0.1f, 10.f, 0.1f),
        mkTog(1, O_speed_level, "Only In Levels", "Speed is applied only while playing a level."),
        mkAct(1, ACT_SPEED, "Speed 0.25x", 0.25f),
        mkAct(1, ACT_SPEED, "Speed 0.5x", 0.5f),
        mkAct(1, ACT_SPEED, "Speed 0.75x", 0.75f),
        mkAct(1, ACT_SPEED, "Speed 1.0x", 1.f),
        mkAct(1, ACT_SPEED, "Speed 1.5x", 1.5f),
        mkAct(1, ACT_SPEED, "Speed 2.0x", 2.f),
        mkAct(1, ACT_SPEED, "Speed 3.0x", 3.f),
        mkAct(1, ACT_SPEED, "Speed 4.0x", 4.f),

        // ---- 2: Visual ----
        mkTog(2, O_rainbow, "Rainbow Icon", "Cycles the primary icon color.",
              O_rainbow_speed, "Rainbow Speed", 0.1f, 5.f, 0.1f),
        mkTog(2, O_rainbow2, "Rainbow Color 2", "Cycles the secondary icon color."),
        mkTog(2, O_hide_p1, "Hide Player 1", "Hides the first player icon."),
        mkTog(2, O_hide_p2, "Hide Player 2", "Hides the second player icon."),
        mkTog(2, O_hitbox, "Hitboxes", "Shows hitboxes of objects and players (approximate).",
              O_hitbox_alpha, "Fill Opacity", 0.f, 1.f, 0.05f),
        mkTog(2, O_hitbox_death, "Hitbox On Death", "Shows hitboxes only after you die."),
        mkTog(2, O_hitbox_trail, "Hitbox Trail", "Draws the path of the player hitbox."),
        mkTog(2, O_hitbox_fill, "Hitbox Fill", "Fills hitboxes with color."),
        mkTog(2, O_hitbox_thick, "Thick Outline", "Makes the hitbox outline thicker."),

        // ---- 3: Labels ----
        mkTog(3, O_lbl_percent, "Percent", "Shows the exact percentage.",
              O_hud_alpha, "Label Opacity", 0.1f, 1.f, 0.1f),
        mkTog(3, O_lbl_time, "Attempt Time", "Time since the attempt started.",
              O_hud_scale, "Label Size", 0.5f, 2.5f, 0.1f),
        mkTog(3, O_lbl_attempt, "Attempts", "Attempts in this session."),
        mkTog(3, O_lbl_deaths, "Deaths", "Deaths in this session."),
        mkTog(3, O_lbl_noclip, "Noclip Hits", "Counts how many deaths were blocked."),
        mkTog(3, O_lbl_x, "Position X", "Player X position."),
        mkTog(3, O_lbl_y, "Position Y", "Player Y position."),
        mkTog(3, O_lbl_clock, "Clock", "Current time."),
        mkTog(3, O_lbl_name, "Level Name", "Name of the current level."),
        mkTog(3, O_lbl_mode, "Mode", "Practice or Normal mode."),
        mkTog(3, O_lbl_mark, "Watermark", "Shows JklMOD."),
        mkTog(3, O_hud_bottom, "Bottom Left", "Moves labels to the bottom-left corner."),

        // ---- 4: Bypass ----
        mkTog(4, O_unlock_icons, "Unlock Icons", "All icons are shown as unlocked. Local only."),
        mkTog(4, O_unlock_colors, "Unlock Colors", "All colors are shown as unlocked. Local only."),
        mkTog(4, O_unlock_items, "Unlock Items", "Shop items, trails and effects are shown as unlocked. Local only."),
        mkAct(4, ACT_UNLOCK_ALL, "Enable All"),
        mkAct(4, ACT_LOCK_ALL, "Disable All"),

        // ---- 5: Misc ----
        mkTog(5, O_show_fps, "FPS Counter", "Shows FPS and draw calls."),
        mkAct(5, ACT_PROFILE, "Open Profile"),
        mkAct(5, ACT_RESTART, "Restart Level"),
        mkAct(5, ACT_PRACTICE, "Toggle Practice"),

        // ---- 6: Settings ----
        mkAct(6, ACT_TEXT, "JklMOD v1.0.0"),
        mkAct(6, ACT_TEXT, "Developer: Claude"),
        mkAct(6, ACT_TEXT, "Geode mod for GD 2.2081"),
        mkAct(6, ACT_TEXT, "Platform: Android64"),
        mkAct(6, ACT_RESET, "Reset All Settings"),
        mkAct(6, ACT_PROFILE, "Open Profile"),
    };
    return v;
}

// ===================== Хуки гри =====================
class $modify(JklPlay, PlayLayer) {
    struct Fields {
        CCDrawNode* boxes = nullptr;
        CCDrawNode* trail = nullptr;
        CCLabelBMFont* hud = nullptr;
        float time = 0.f;
        float cpTimer = 0.f;
        float hue = 0.f;
        int attempts = 0;
        int deaths = 0;
        int hits = 0;
        int trailFrames = 0;
        bool deathBoxes = false;
        bool hid1 = false;
        bool hid2 = false;
    };

    CCDrawNode* getNode(CCDrawNode*& slot) {
        if (!slot) {
            slot = CCDrawNode::create();
            m_objectLayer->addChild(slot, 2000);
        }
        return slot;
    }

    void setupHasCompleted() {
        PlayLayer::setupHasCompleted();
        ensureLoaded();

        auto hud = CCLabelBMFont::create("", "chatFont.fnt");
        hud->setAnchorPoint({0.f, 1.f});
        this->addChild(hud, 1000);
        m_fields->hud = hud;

        applySpeed();
        applyStats();
        if (on(O_start_practice)) this->togglePracticeMode(true);
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        m_fields->attempts++;
        m_fields->time = 0.f;
        m_fields->cpTimer = 0.f;
        m_fields->trailFrames = 0;
        m_fields->deathBoxes = false;
        if (m_fields->boxes) m_fields->boxes->clear();
        if (m_fields->trail) m_fields->trail->clear();
    }

    void onQuit() {
        PlayLayer::onQuit();
        if (on(O_speed_level)) CCDirector::get()->getScheduler()->setTimeScale(1.f);
    }

    void destroyPlayer(PlayerObject* p, GameObject* o) {
        bool allowed = !on(O_np_only) || m_isPracticeMode;
        if (allowed) {
            bool skip = false;
            if (on(O_noclip)) skip = true;
            if (p == m_player1 && on(O_noclip_p1)) skip = true;
            if (p == m_player2 && on(O_noclip_p2)) skip = true;
            if (o) {
                if (on(O_no_spikes) && o->m_objectType == GameObjectType::Hazard) skip = true;
                if (on(O_no_solids) && o->m_objectType == GameObjectType::Solid) skip = true;
            }
            if (skip) {
                m_fields->hits++;
                return;
            }
        }
        m_fields->deaths++;
        if (on(O_hitbox_death)) {
            this->drawBoxes();
            m_fields->deathBoxes = true;
        }
        PlayLayer::destroyPlayer(p, o);
    }

    void drawBoxes() {
        auto node = this->getNode(m_fields->boxes);
        node->clear();
        float a = g_val[O_hitbox_alpha];
        bool fill = on(O_hitbox_fill);
        float bw = on(O_hitbox_thick) ? 1.5f : 0.6f;
        float px = m_player1 ? m_player1->getPositionX() : 0.f;

        for (auto obj : CCArrayExt<GameObject*>(m_objects)) {
            if (!obj) continue;
            if (std::abs(obj->getPositionX() - px) > 420.f) continue;
            auto t = obj->m_objectType;
            if (t == GameObjectType::Decoration) continue;
            float r = 0.f, g = 1.f, b = 0.f;
            if (t == GameObjectType::Hazard) { r = 1.f; g = 0.f; b = 0.f; }
            else if (t == GameObjectType::Solid) { r = 0.f; g = 0.4f; b = 1.f; }
            drawRect(node, obj->getObjectRect(), r, g, b, a, fill, bw);
        }
        if (m_player1) drawRect(node, m_player1->getObjectRect(), 1.f, 1.f, 0.f, a, fill, bw);
        if (m_player2) drawRect(node, m_player2->getObjectRect(), 1.f, 0.6f, 0.f, a, fill, bw);
    }

    void drawTrail() {
        auto node = this->getNode(m_fields->trail);
        if (++m_fields->trailFrames > 3000) {
            node->clear();
            m_fields->trailFrames = 0;
        }
        if (m_player1) drawRect(node, m_player1->getObjectRect(), 1.f, 1.f, 0.f, 0.f, false, 0.5f);
        if (m_player2) drawRect(node, m_player2->getObjectRect(), 1.f, 0.6f, 0.f, 0.f, false, 0.5f);
    }

    void updateHud() {
        auto hud = m_fields->hud;
        if (!hud) return;

        std::string t;
        auto add = [&t](std::string const& s) { t += s; t += '\n'; };

        if (on(O_lbl_mark)) add("JklMOD");
        if (on(O_lbl_name)) add(m_level->m_levelName.c_str());
        if (on(O_lbl_percent)) add(fmt::format("{:.2f}%", this->getCurrentPercent()));
        if (on(O_lbl_time)) add(fmt::format("Time: {:.2f}s", m_fields->time));
        if (on(O_lbl_attempt)) add(fmt::format("Attempt: {}", m_fields->attempts));
        if (on(O_lbl_deaths)) add(fmt::format("Deaths: {}", m_fields->deaths));
        if (on(O_lbl_noclip)) add(fmt::format("Noclip Hits: {}", m_fields->hits));
        if (on(O_lbl_x) && m_player1) add(fmt::format("X: {:.1f}", m_player1->getPositionX()));
        if (on(O_lbl_y) && m_player1) add(fmt::format("Y: {:.1f}", m_player1->getPositionY()));
        if (on(O_lbl_mode)) add(m_isPracticeMode ? "Mode: Practice" : "Mode: Normal");
        if (on(O_lbl_clock)) {
            std::time_t now = std::time(nullptr);
            std::tm* lt = std::localtime(&now);
            if (lt) add(fmt::format("{:02}:{:02}:{:02}", lt->tm_hour, lt->tm_min, lt->tm_sec));
        }

        hud->setString(t.c_str());
        hud->setScale(0.5f * g_val[O_hud_scale]);
        hud->setOpacity(static_cast<GLubyte>(std::clamp(g_val[O_hud_alpha], 0.f, 1.f) * 255.f));

        auto win = CCDirector::get()->getWinSize();
        if (on(O_hud_bottom)) {
            hud->setAnchorPoint({0.f, 0.f});
            hud->setPosition({6.f, 6.f});
        } else {
            hud->setAnchorPoint({0.f, 1.f});
            hud->setPosition({6.f, win.height - 36.f});
        }
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);
        m_fields->time += dt;

        if (m_player1) {
            // веселка
            bool r1 = on(O_rainbow);
            bool r2 = on(O_rainbow2);
            if (r1 || r2) {
                m_fields->hue = std::fmod(m_fields->hue + dt * g_val[O_rainbow_speed] * 0.25f, 1.f);
                if (r1) {
                    auto c = hsv(m_fields->hue);
                    m_player1->setColor(c);
                    if (m_player2) m_player2->setColor(c);
                }
                if (r2) {
                    auto c = hsv(std::fmod(m_fields->hue + 0.5f, 1.f));
                    m_player1->setSecondColor(c);
                    if (m_player2) m_player2->setSecondColor(c);
                }
            }
            hidePlayer(m_player1, on(O_hide_p1), m_fields->hid1);
            hidePlayer(m_player2, on(O_hide_p2), m_fields->hid2);
        }

        // хітбокси
        if (on(O_hitbox)) {
            this->drawBoxes();
        } else if (!m_fields->deathBoxes && m_fields->boxes) {
            m_fields->boxes->clear();
        }
        if (on(O_hitbox_trail)) this->drawTrail();

        // авто-чекпоінти
        if (on(O_auto_cp) && m_isPracticeMode) {
            m_fields->cpTimer += dt;
            if (m_fields->cpTimer >= g_val[O_cp_interval]) {
                m_fields->cpTimer = 0.f;
                this->createCheckpoint();
            }
        }

        this->updateHud();
    }
};

class $modify(JklGM, GameManager) {
    bool isIconUnlocked(int id, IconType type) {
        if (on(O_unlock_icons)) return true;
        return GameManager::isIconUnlocked(id, type);
    }
    bool isColorUnlocked(int id, UnlockType type) {
        if (on(O_unlock_colors)) return true;
        return GameManager::isColorUnlocked(id, type);
    }
};

class $modify(JklStats, GameStatsManager) {
    bool isItemUnlocked(UnlockType type, int id) {
        if (on(O_unlock_items)) return true;
        return GameStatsManager::isItemUnlocked(type, id);
    }
};

// Кнопки в головному меню НЕМАЄ, тільки застосовуємо збережені налаштування
class $modify(JklMenu, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;
        ensureLoaded();
        applySpeed();
        applyStats();
        return true;
    }
};

// ===================== Вікно налаштування числа (кнопка +) =====================
class JklValuePopup : public Popup {
protected:
    int m_opt = 0;
    float m_mn = 0.f, m_mx = 1.f, m_st = 1.f;
    CCLabelBMFont* m_lbl = nullptr;

    void refresh() {
        m_lbl->setString(fmt::format("{:g}", g_val[m_opt]).c_str());
    }

    void onDelta(CCObject* s) {
        int m = static_cast<CCNode*>(s)->getTag();
        float v = std::clamp(g_val[m_opt] + static_cast<float>(m) * m_st, m_mn, m_mx);
        v = std::round(v * 1000.f) / 1000.f;
        setOpt(m_opt, v);
        afterChange(m_opt);
        refresh();
    }

    void onDefault(CCObject*) {
        setOpt(m_opt, DEF[m_opt]);
        afterChange(m_opt);
        refresh();
    }

    bool init2(int opt, char const* name, float mn, float mx, float st) {
        if (!Popup::init(270.f, 150.f)) return false;
        m_opt = opt; m_mn = mn; m_mx = mx; m_st = st;
        this->setTitle(name);

        int mult[4] = {-5, -1, 1, 5};
        char const* txt[4] = {"-5", "-1", "+1", "+5"};
        float xs[4] = {-100.f, -58.f, 58.f, 100.f};
        for (int i = 0; i < 4; i++) {
            auto spr = ButtonSprite::create(txt[i], 36, true, "bigFont.fnt", "GJ_button_01.png", 24.f, 0.6f);
            auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(JklValuePopup::onDelta));
            btn->setTag(mult[i]);
            m_buttonMenu->addChildAtPosition(btn, Anchor::Center, {xs[i], 15.f});
        }

        m_lbl = CCLabelBMFont::create("", "bigFont.fnt");
        m_lbl->setScale(0.8f);
        m_mainLayer->addChildAtPosition(m_lbl, Anchor::Center, {0.f, 15.f});

        auto stepLbl = CCLabelBMFont::create(fmt::format("Step: {:g}", st).c_str(), "chatFont.fnt");
        stepLbl->setScale(0.7f);
        m_mainLayer->addChildAtPosition(stepLbl, Anchor::Center, {0.f, -12.f});

        auto dspr = ButtonSprite::create("Default", 80, true, "chatFont.fnt", "GJ_button_04.png", 24.f, 0.8f);
        auto dbtn = CCMenuItemSpriteExtra::create(dspr, this, menu_selector(JklValuePopup::onDefault));
        m_buttonMenu->addChildAtPosition(dbtn, Anchor::Center, {0.f, -42.f});

        refresh();
        return true;
    }

public:
    static JKLValuePopup* create(int opt, char const* name, float mn, float mx, float st);
};

JKLValuePopup* JKLValuePopup::create(int opt, char const* name, float mn, float mx, float st) {
    auto ret = new JKLValuePopup();
    if (ret && ret->init2(opt, name, mn, mx, st)) {
        ret->autorelease();
        return ret;
    }
    CC_SAFE_DELETE(ret);
    return nullptr;
}
