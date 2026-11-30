#include "Menu.hpp"
#include "Bot.hpp"
#include "State.hpp"

#include <algorithm>
#include <array>
#include <memory>

using namespace geode::prelude;

KKMenu* KKMenu::create() {
    auto popup = new KKMenu();
    if (popup->init()) {
        popup->autorelease();
        return popup;
    }
    delete popup;
    return nullptr;
}

bool KKMenu::init() {
    if (!Popup::init(380.f, 260.f)) return false;
    this->setTitle("KK Mod");

    m_content = CCNode::create();
    m_content->setContentSize(m_size);
    m_mainLayer->addChild(m_content);

    this->refresh();
    return true;
}

void KKMenu::addButton(
    std::string const& text, float x, float y, bool active,
    geode::Function<void()> action, float scale
) {
    auto sprite = ButtonSprite::create(
        text.c_str(), "bigFont.fnt", active ? "GJ_button_01.png" : "GJ_button_04.png", .8f
    );
    sprite->setScale(scale);

    auto shared = std::make_shared<geode::Function<void()>>(std::move(action));
    auto button = Button::createWithNode(
        sprite,
        [self = this, shared](Button*) {
            // Меняем меню на следующем кадре: нельзя удалять кнопку внутри её же нажатия
            queueInMainThread([ref = Ref<KKMenu>(self), shared] {
                (*shared)();
                if (ref->getParent()) ref->refresh();
            });
        }
    );
    button->setPosition({ x, y });
    m_content->addChild(button);
}

void KKMenu::addText(std::string const& text, float y, float scale) {
    auto label = CCLabelBMFont::create(text.c_str(), "bigFont.fnt");
    label->setPosition({ m_size.width / 2.f, y });
    label->limitLabelWidth(m_size.width - 40.f, scale, .1f);
    m_content->addChild(label);
}

void KKMenu::refresh() {
    m_content->removeAllChildren();

    std::array<char const*, 3> tabs = { "Bot", "Player", "Speed" };
    for (int i = 0; i < static_cast<int>(tabs.size()); i++) {
        this->addButton(tabs[i], 90.f + i * 100.f, 205.f, m_tab == i, [this, i] { m_tab = i; });
    }

    switch (m_tab) {
        case 0: this->botTab(); break;
        case 1: this->playerTab(); break;
        default: this->speedTab(); break;
    }

    this->addText("Safe mode: cheated attempts are not saved", 18.f, .3f);
}

void KKMenu::botTab() {
    auto mode = bot::mode();
    this->addButton("Disabled", 80.f, 155.f, mode == bot::Mode::Disabled, [] { bot::setMode(bot::Mode::Disabled); });
    this->addButton("Record", 190.f, 155.f, mode == bot::Mode::Record, [] { bot::setMode(bot::Mode::Record); });
    this->addButton("Playback", 300.f, 155.f, mode == bot::Mode::Playback, [] { bot::setMode(bot::Mode::Playback); });

    auto name = bot::selected();
    this->addText("Selected bot:", 115.f, .35f);
    this->addText(name.empty() ? "no bots yet" : name, 90.f, .5f);

    this->addButton("<", 70.f, 55.f, true, [] { bot::selectOffset(-1); });
    this->addButton("Delete", 190.f, 55.f, false, [] {
        auto target = bot::selected();
        if (target.empty()) return;
        createQuickPopup(
            "Delete bot", "Delete the selected bot?", "Cancel", "Delete",
            [](FLAlertLayer*, bool yes) {
                if (yes) {
                    bot::removeSelected();
                    Notification::create("Bot deleted", NotificationIcon::Success)->show();
                }
            }
        );
    });
    this->addButton(">", 310.f, 55.f, true, [] { bot::selectOffset(1); });
}

void KKMenu::playerTab() {
    bool noclip = cheats::noclip();
    bool retry = cheats::instantRetry();

    this->addButton(noclip ? "Noclip: ON" : "Noclip: OFF", 190.f, 140.f, noclip,
        [noclip] { cheats::set("noclip", !noclip); }, .75f);
    this->addButton(retry ? "Instant Retry: ON" : "Instant Retry: OFF", 190.f, 85.f, retry,
        [retry] { cheats::set("instant-retry", !retry); }, .75f);
}

void KKMenu::speedTab() {
    bool on = cheats::speedhack();
    double speed = cheats::speed();

    this->addButton(on ? "Speedhack: ON" : "Speedhack: OFF", 190.f, 155.f, on,
        [on] { cheats::set("speedhack", !on); }, .75f);
    this->addText(fmt::format("Speed: {:.2f}x", speed), 110.f, .6f);

    auto change = [this](float x, char const* text, double delta) {
        this->addButton(text, x, 65.f, true, [delta] {
            cheats::setSpeed(std::clamp(cheats::speed() + delta, 0.05, 5.0));
        });
    };
    change(60.f, "-0.25", -0.25);
    change(140.f, "-0.05", -0.05);
    change(240.f, "+0.05", 0.05);
    change(320.f, "+0.25", 0.25);
}
