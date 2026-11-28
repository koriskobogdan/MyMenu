#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <algorithm>
#include <cmath>
using namespace geode::prelude;

// ---------- Общие функции ----------
static float getSpeed() { return Mod::get()->getSavedValue<float>("speed", 1.f); }
static void applySpeed() { CCDirector::get()->getScheduler()->setTimeScale(getSpeed()); }
static void applyFps() { CCDirector::get()->setDisplayStats(Mod::get()->getSavedValue<bool>("fps", false)); }

// ---------- Noclip ----------
class $modify(PlayLayer) {
    void destroyPlayer(PlayerObject* p, GameObject* o) {
        if (Mod::get()->getSavedValue<bool>("noclip")) return;
        PlayLayer::destroyPlayer(p, o);
    }
};

// ---------- Меню JklMOD ----------
class JklPopup : public Popup {
protected:
    static constexpr int PAGES = 4;
    static constexpr char const* KEYS[2] = {"noclip", "fps"};

    std::vector<CCNode*> m_pages[PAGES];
    ButtonSprite* m_tabs[PAGES] = {};
    CCMenuItemToggler* m_noclipT = nullptr;
    CCMenuItemToggler* m_fpsT = nullptr;
    CCLabelBMFont* m_speedLbl = nullptr;

    // ----- помощники -----
    CCLabelBMFont* addLabel(int page, char const* text, CCPoint pos, bool left, float scale = 1.f) {
        auto l = CCLabelBMFont::create(text, "chatFont.fnt");
        l->setScale(scale);
        if (left) l->setAnchorPoint({0.f, 0.5f});
        m_mainLayer->addChildAtPosition(l, Anchor::Center, pos);
        m_pages[page].push_back(l);
        return l;
    }

    CCMenuItemToggler* addToggle(int page, char const* text, int idx, float y) {
        addLabel(page, text, {-150.f, y}, true);
        auto t = CCMenuItemToggler::createWithStandardSprites(
            this, menu_selector(JklPopup::onToggle), 0.7f);
        t->setTag(idx);
        t->toggle(Mod::get()->getSavedValue<bool>(KEYS[idx]));
        m_buttonMenu->addChildAtPosition(t, Anchor::Center, {140.f, y});
        m_pages[page].push_back(t);
        return t;
    }

    void addButton(int page, char const* text, SEL_MenuHandler cb, CCPoint pos, int width) {
        auto spr = ButtonSprite::create(text, width, true, "chatFont.fnt", "GJ_button_01.png", 30.f, 0.8f);
        auto btn = CCMenuItemSpriteExtra::create(spr, this, cb);
        m_buttonMenu->addChildAtPosition(btn, Anchor::Center, pos);
        m_pages[page].push_back(btn);
    }

    void addSpeedRow(int page, float y) {
        addLabel(page, "Скорость игры", {-150.f, y}, true);
        for (int dir = 0; dir < 2; dir++) {
            auto spr = CCSprite::createWithSpriteFrameName(
                dir ? "edit_rightBtn_001.png" : "edit_leftBtn_001.png");
            spr->setScale(0.8f);
            auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(JklPopup::onSpeed));
            btn->setTag(dir ? 1 : -1);
            m_buttonMenu->addChildAtPosition(btn, Anchor::Center, {dir ? 140.f : 50.f, y});
            m_pages[page].push_back(btn);
        }
        m_speedLbl = addLabel(page, "", {95.f, y}, false);
        updateSpeedLabel();
    }

    void updateSpeedLabel() {
        m_speedLbl->setString(fmt::format("{:.1f}x", getSpeed()).c_str());
    }

    // ----- вкладки -----
    void showPage(int cur) {
        for (int i = 0; i < PAGES; i++) {
            for (auto n : m_pages[i]) n->setVisible(i == cur);
            m_tabs[i]->updateBGImage(i == cur ? "GJ_button_01.png" : "GJ_button_04.png");
        }
    }

    void onTab(CCObject* s) {
        showPage(static_cast<CCNode*>(s)->getTag());
    }

    // ----- действия -----
    void onToggle(CCObject* s) {
        auto t = static_cast<CCMenuItemToggler*>(s);
        Mod::get()->setSavedValue<bool>(KEYS[t->getTag()], !t->isToggled());
        if (t->getTag() == 1) applyFps();
    }

    void onSpeed(CCObject* s) {
        int d = static_cast<CCNode*>(s)->getTag();
        float v = std::clamp(getSpeed() + d * 0.1f, 0.1f, 5.f);
        v = std::round(v * 10.f) / 10.f;
        Mod::get()->setSavedValue<float>("speed", v);
        applySpeed();
        updateSpeedLabel();
    }

    void onResetSpeed(CCObject*) {
        Mod::get()->setSavedValue<float>("speed", 1.f);
        applySpeed();
        updateSpeedLabel();
    }

    void onResetAll(CCObject*) {
        auto m = Mod::get();
        m->setSavedValue<bool>("noclip", false);
        m->setSavedValue<bool>("fps", false);
        m->setSavedValue<float>("speed", 1.f);
        applySpeed();
        applyFps();
        m_noclipT->toggle(false);
        m_fpsT->toggle(false);
        updateSpeedLabel();
    }

    void onProfile(CCObject*) {
        int id = GJAccountManager::get()->m_accountID;
        if (id <= 0) {
            FLAlertLayer::create("JklMOD", "Вы не вошли в аккаунт GD", "OK")->show();
            return;
        }
        ProfilePage::create(id, true)->show();
    }

    // ----- профиль игрока (справа сверху) -----
    void addProfile() {
        auto gm = GameManager::get();
        auto icon = SimplePlayer::create(gm->getPlayerFrame());
        icon->setColor(gm->colorForIdx(gm->getPlayerColor()));
        icon->setSecondColor(gm->colorForIdx(gm->getPlayerColor2()));
        icon->setScale(0.9f);

        auto holder = CCNode::create();
        holder->setContentSize({40.f, 40.f});
        icon->setPosition({20.f, 20.f});
        holder->addChild(icon);

        auto btn = CCMenuItemSpriteExtra::create(holder, this, menu_selector(JklPopup::onProfile));
        m_buttonMenu->addChildAtPosition(btn, Anchor::TopRight, {-30.f, -32.f});

        std::string name = GJAccountManager::get()->m_username;
        if (name.empty()) name = "Гость";
        auto lbl = CCLabelBMFont::create(name.c_str(), "chatFont.fnt");
        lbl->setScale(0.6f);
        if (lbl->getContentSize().width * 0.6f > 70.f) {
            lbl->setScale(70.f / lbl->getContentSize().width);
        }
        m_mainLayer->addChildAtPosition(lbl, Anchor::TopRight, {-30.f, -58.f});
    }

    bool init() {
        if (!Popup::init(360.f, 280.f)) return false;
        this->setTitle("JklMOD");

        // вкладки
        char const* names[PAGES] = {"Основное", "Прочее", "Визуал", "Настройки мода"};
        for (int i = 0; i < PAGES; i++) {
            m_tabs[i] = ButtonSprite::create(names[i], 82, true, "chatFont.fnt", "GJ_button_04.png", 26.f, 0.8f);
            auto btn = CCMenuItemSpriteExtra::create(m_tabs[i], this, menu_selector(JklPopup::onTab));
            btn->setTag(i);
            m_buttonMenu->addChildAtPosition(btn, Anchor::Center, {-129.f + i * 86.f, 65.f});
        }

        // 0: Основное
        m_noclipT = addToggle(0, "Noclip (бессмертие)", 0, 25.f);
        addSpeedRow(0, -10.f);
        addLabel(0, "Скорость меняет всю игру", {0.f, -60.f}, false, 0.7f);

        // 1: Прочее
        addButton(1, "Сбросить скорость", menu_selector(JklPopup::onResetSpeed), {0.f, 10.f}, 200);

        // 2: Визуал
        m_fpsT = addToggle(2, "Показывать FPS", 1, 25.f);

        // 3: Настройки мода
        addLabel(3, "JklMOD v1.0.0", {0.f, 25.f}, false);
        addLabel(3, "Настройки сохраняются сами", {0.f, -5.f}, false, 0.8f);
        addButton(3, "Сбросить все настройки", menu_selector(JklPopup::onResetAll), {0.f, -45.f}, 220);

        addProfile();
        showPage(0);
        return true;
    }

public:
    static JklPopup* create() {
        auto ret = new JklPopup();
        if (ret->init()) { ret->autorelease(); return ret; }
        delete ret;
        return nullptr;
    }
};

// ---------- Кнопка в главном меню ----------
class $modify(JklMenu, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;
        applySpeed();
        applyFps();
        auto btn = CCMenuItemSpriteExtra::create(
            ButtonSprite::create("JklMOD"), this, menu_selector(JklMenu::onOpen));
        auto menu = this->getChildByID("bottom-menu");
        menu->addChild(btn);
        menu->updateLayout();
        return true;
    }
    void onOpen(CCObject*) { JklPopup::create()->show(); }
};

// ---------- Кнопка в меню паузы ----------
class $modify(JklPause, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();
        auto spr = ButtonSprite::create("JklMOD", 70, true, "bigFont.fnt", "GJ_button_01.png", 30.f, 0.6f);
        auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(JklPause::onJkl));
        auto menu = this->getChildByID("right-button-menu");
        if (menu) {
            menu->addChild(btn);
            menu->updateLayout();
        } else {
            auto win = CCDirector::get()->getWinSize();
            auto m = CCMenu::create();
            m->setPosition({win.width - 50.f, win.height / 2.f});
            m->addChild(btn);
            this->addChild(m);
        }
    }
    void onJkl(CCObject*) { JklPopup::create()->show(); }
};
