#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
using namespace geode::prelude;

// ---------- Noclip ----------
class $modify(PlayLayer) {
    void destroyPlayer(PlayerObject* p, GameObject* o) {
        if (Mod::get()->getSavedValue<bool>("noclip")) return;
        PlayLayer::destroyPlayer(p, o);
    }
};

// ---------- Menu ----------
class ModPopup : public Popup {
protected:
    CCLabelBMFont* m_labels[4] = {};

    static float speed() { return Mod::get()->getSavedValue<float>("speed", 1.f); }
    static int   c1()    { return Mod::get()->getSavedValue<int>("c1", 0); }
    static int   c2()    { return Mod::get()->getSavedValue<int>("c2", 3); }
    static int   trail() { return Mod::get()->getSavedValue<int>("trail", 1); }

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
        m_mainLayer->addChildAtPosition(m_labels[row], Anchor::Center, {0.f, y});

        for (int dir = 0; dir < 2; dir++) {
            auto spr = CCSprite::createWithSpriteFrameName(
                dir ? "edit_rightBtn_001.png" : "edit_leftBtn_001.png");
            spr->setScale(0.8f);
            auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(ModPopup::onStep));
            btn->setTag(row * 2 + dir);
            m_buttonMenu->addChildAtPosition(btn, Anchor::Center, {dir ? 100.f : -100.f, y});
        }
    }

    void onStep(CCObject* s) {
        int tag = static_cast<CCNode*>(s)->getTag();
        int row = tag / 2;
        int d = (tag % 2) ? 1 : -1;
        auto mod = Mod::get();
        switch (row) {
            case 0: mod->setSavedValue<float>("speed", std::clamp(speed() + 0.25f * d, 0.25f, 5.f)); break;
            case 1: mod->setSavedValue<int>("c1", std::clamp(c1() + d, 0, 106)); break;
            case 2: mod->setSavedValue<int>("c2", std::clamp(c2() + d, 0, 106)); break;
            case 3: mod->setSavedValue<int>("trail", std::clamp(trail() + d, 1, 7)); break;
        }
        refresh();
    }

    void onNoclip(CCObject* s) {
        bool on = !static_cast<CCMenuItemToggler*>(s)->isToggled();
        Mod::get()->setSavedValue<bool>("noclip", on);
    }

    bool init() {
        if (!Popup::init(280.f, 220.f)) return false;
        this->setTitle("Mod Menu");

        auto noclipLbl = CCLabelBMFont::create("Noclip", "bigFont.fnt");
        noclipLbl->setScale(0.5f);
        m_mainLayer->addChildAtPosition(noclipLbl, Anchor::Center, {-20.f, 65.f});
        auto t = CCMenuItemToggler::createWithStandardSprites(
            this, menu_selector(ModPopup::onNoclip), 0.6f);
        t->toggle(Mod::get()->getSavedValue<bool>("noclip"));
        m_buttonMenu->addChildAtPosition(t, Anchor::Center, {40.f, 65.f});

        addRow(0, 35.f);
        addRow(1, 5.f);
        addRow(2, -25.f);
        addRow(3, -55.f);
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
