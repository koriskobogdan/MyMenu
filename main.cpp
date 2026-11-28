#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/GameStatsManager.hpp>
#include <Geode/modify/GameManager.hpp>
using namespace geode::prelude;

// ---------- Noclip ----------
class $modify(PlayLayer) {
    void destroyPlayer(PlayerObject* p, GameObject* o) {
        if (Mod::get()->getSavedValue<bool>("noclip")) return;
        PlayLayer::destroyPlayer(p, o);
    }
};

// ---------- Unlock All ----------
class $modify(GameStatsManager) {
    bool isItemUnlocked(UnlockType type, int id) {
        if (Mod::get()->getSavedValue<bool>("unlock")) return true;
        return GameStatsManager::isItemUnlocked(type, id);
    }
};

class $modify(GameManager) {
    bool isIconUnlocked(int id, IconType type) {
        if (Mod::get()->getSavedValue<bool>("unlock")) return true;
        return GameManager::isIconUnlocked(id, type);
    }
    bool isColorUnlocked(int id, UnlockType type) {
        if (Mod::get()->getSavedValue<bool>("unlock")) return true;
        return GameManager::isColorUnlocked(id, type);
    }
};

// ---------- Menu ----------
class ModPopup : public Popup {
protected:
    CCLabelBMFont* m_labels[4] = {};

    static constexpr char const* KEYS[2] = {"noclip", "unlock"};

    static float speed() { return Mod::get()->getSavedValue<float>("speed", 1.f); }
    static int c1()      { return Mod::get()->getSavedValue<int>("c1", 0); }
    static int c2()      { return Mod::get()->getSavedValue<int>("c2", 3); }
    static int trail()   { return Mod::get()->getSavedValue<int>("trail", 1); }

    void refresh() {
        m_labels[0]->setString(fmt::format("Speed: {:.2f}", speed()).c_str());
        m_labels[1]->setString(fmt::format("Color 1: {}", c1()).c_str());
        m_labels[2]->setString(fmt::format("Color 2: {}", c2()).c_str());
        m_labels[3]->setString(fmt::format("Trail: {}", trail()).c_str());

        CCDirector::get()->getScheduler()->setTimeScale(speed());
        auto gm = GameManager::get();
        gm->setPlayerColor(c1());
        gm->setPlayerColor2(c2());
        gm->setPlayerStreak(trail());
    }

    void addRow(int row, float y) {
        m_labels[row] = CCLabelBMFont::create("", "bigFont.fnt");
        m_labels[row]->setScale(0.5f);
        m_mainLayer->addChildAtPosition(m_labels[row], Anchor::Center, {-20.f, y});

        for (int dir = 0; dir < 2; dir++) {
            auto spr = CCSprite::createWithSpriteFrameName(
                dir ? "edit_rightBtn_001.png" : "edit_leftBtn_001.png");
            spr->setScale(0.8f);
            auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(ModPopup::onStep));
            btn->setTag(row * 2 + dir);
            m_buttonMenu->addChildAtPosition(btn, Anchor::Center, {dir ? 110.f : -110.f, y});
        }
    }

    void onStep(CCObject* s) {
        int tag = static_cast<CCNode*>(s)->getTag();
        int row = tag / 2;
        int d = (tag % 2) ? 1 : -1;
        auto mod = Mod::get();
        switch (row) {
            case 0: mod->setSavedValue<float>("speed", std::clamp(speed() + d * 0.1f, 0.1f, 5.f)); break;
            case 1: mod->setSavedValue<int>("c1", std::clamp(c1() + d, 0, 106)); break;
            case 2: mod->setSavedValue<int>("c2", std::clamp(c2() + d, 0, 106)); break;
            case 3: mod->setSavedValue<int>("trail", std::clamp(trail() + d, 1, 7)); break;
        }
        refresh();
    }

    void onToggle(CCObject* s) {
        auto t = static_cast<CCMenuItemToggler*>(s);
        Mod::get()->setSavedValue<bool>(KEYS[t->getTag()], !t->isToggled());
    }

    void addToggle(char const* text, int idx, float y) {
        auto lbl = CCLabelBMFont::create(text, "bigFont.fnt");
        lbl->setScale(0.5f);
        lbl->setAnchorPoint({0.f, 0.5f});
        m_mainLayer->addChildAtPosition(lbl, Anchor::Center, {-110.f, y});

        auto t = CCMenuItemToggler::createWithStandardSprites(
            this, menu_selector(ModPopup::onToggle), 0.6f);
        t->setTag(idx);
        t->toggle(Mod::get()->getSavedValue<bool>(KEYS[idx]));
        m_buttonMenu->addChildAtPosition(t, Anchor::Center, {100.f, y});
    }

    bool init() {
        if (!Popup::init(280.f, 260.f)) return false;
        this->setTitle("Mod Menu");

        addToggle("Noclip", 0, 90.f);
        addToggle("Unlock All", 1, 60.f);

        addRow(0, 30.f);
        addRow(1, 0.f);
        addRow(2, -30.f);
        addRow(3, -60.f);
        refresh();
        return true;
    }

public:
    static ModPopup* create() {
        auto ret = new ModPopup();
        if (ret->init()) { ret->autorelease(); return ret; }
        delete ret;
        return nullptr;
    }
};

class $modify(MyMenu, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;
        auto btn = CCMenuItemSpriteExtra::create(
            ButtonSprite::create("Mods"), this, menu_selector(MyMenu::onOpen));
        auto menu = this->getChildByID("bottom-menu");
        menu->addChild(btn);
        menu->updateLayout();
        return true;
    }
    void onOpen(CCObject*) { ModPopup::create()->show(); }
};
