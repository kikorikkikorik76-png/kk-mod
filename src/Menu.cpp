#include "Menu.hpp"
#include "Bot.hpp"
#include "State.hpp"
#include "Ui.hpp"

#include <array>
#include <memory>
#include <vector>

using namespace geode::prelude;

namespace {
    struct Feature {
        int tab;
        char const* key;
        char const* name;
    };

    constexpr std::array<char const*, 6> TABS = { "Player", "Visual", "HUD", "Level", "Speed", "Bot" };

    constexpr Feature FEATURES[] = {
        { 0, "noclip", "Noclip" },
        { 0, "instant-retry", "Instant Retry" },
        { 0, "no-death-effect", "No Death Effect" },
        { 0, "no-spawn-effect", "No Respawn Blink" },
        { 0, "no-circles", "No Circle Effects" },
        { 0, "no-win-effect", "No Win Effect" },
        { 0, "rainbow", "Rainbow Icon" },
        { 0, "hide-player", "Hide Player" },

        { 1, "hitboxes", "Show Hitboxes" },
        { 1, "no-trail", "No Trail" },
        { 1, "no-wave-trail", "No Wave Trail" },
        { 1, "solid-wave", "Solid Wave Trail" },
        { 1, "thin-wave", "Thin Wave Trail" },
        { 1, "no-shake", "No Camera Shake" },
        { 1, "no-lightning", "No Lightning" },
        { 1, "no-glitter", "No Glitter" },
        { 1, "hide-attempts", "Hide Attempt Text" },
        { 1, "hide-progress", "Hide Progress Bar" },
        { 1, "hide-pause", "Hide Pause Button" },

        { 2, "hud-cheat", "Cheat Indicator" },
        { 2, "hud-fps", "FPS" },
        { 2, "hud-cps", "CPS / Clicks" },
        { 2, "hud-attempts", "Attempts" },
        { 2, "hud-jumps", "Jumps" },
        { 2, "hud-percent", "Exact Percent" },
        { 2, "hud-clock", "Clock" },
        { 2, "hud-session", "Session Time" },
        { 2, "hud-noclip", "Noclip Accuracy" },
        { 2, "hud-bot", "Bot Status" },

        { 3, "auto-practice", "Auto Practice" },
        { 3, "no-new-best", "No New Best Popup" },
        { 3, "confirm-quit", "Confirm Quit" },
        { 3, "button-in-level", "KK Button In Level" },
    };

    constexpr float WIDTH = 450.f;
    constexpr float HEIGHT = 290.f;
}

KKMenu* KKMenu::create() {
    auto popup = new KKMenu();
    if (popup->init()) {
        popup->autorelease();
        return popup;
    }
    delete popup;
    return nullptr;
}

KKMenu::~KKMenu() {
    if (m_content) s_open--;
}

bool KKMenu::init() {
    if (!Popup::init(WIDTH, HEIGHT)) return false;

    // Свой тёмный фон поверх стандартной рамки
    m_bgSprite->setVisible(false);
    auto background = ui::panel({ WIDTH, HEIGHT }, ui::BACKGROUND, ui::ACCENT, 1.5f);
    m_mainLayer->addChild(background, -1);

    auto header = ui::panel({ WIDTH - 12.f, 34.f }, ui::SURFACE, ui::SURFACE, 0.f);
    header->setPosition({ 6.f, HEIGHT - 40.f });
    m_mainLayer->addChild(header, -1);

    auto sidebar = ui::panel({ 96.f, HEIGHT - 52.f }, ui::SURFACE, ui::SURFACE, 0.f);
    sidebar->setPosition({ 6.f, 6.f });
    m_mainLayer->addChild(sidebar, -1);

    this->setTitle("KK MOD", "bigFont.fnt", .65f, 23.f);
    m_title->setZOrder(1);
    m_closeBtn->setZOrder(2);

    m_content = CCNode::create();
    m_content->setContentSize(m_size);
    m_mainLayer->addChild(m_content, 1);
    s_open++;

    this->refresh();
    return true;
}

void KKMenu::addButton(
    std::string const& text, CCPoint position, CCSize size,
    bool active, geode::Function<void()> action, bool showSwitch
) {
    auto node = ui::panel(
        size,
        active && !showSwitch ? ui::ACCENT_DARK : ui::ITEM,
        active ? ui::ACCENT : ui::ITEM_BORDER,
        1.f
    );
    node->setAnchorPoint({ .5f, .5f });
    node->ignoreAnchorPointForPosition(false);

    auto label = CCLabelBMFont::create(text.c_str(), "bigFont.fnt");
    float textWidth = size.width - (showSwitch ? 40.f : 10.f);
    label->limitLabelWidth(textWidth, .38f, .1f);
    if (showSwitch) {
        label->setAnchorPoint({ 0.f, .5f });
        label->setPosition({ 7.f, size.height / 2.f });

        auto knob = CCDrawNode::create();
        float x = size.width - 28.f;
        float y = size.height / 2.f;
        auto color = active ? ui::ACCENT : ui::OFF;
        ui::circle(knob, { x + 6.f, y }, 6.f, color);
        ui::circle(knob, { x + 16.f, y }, 6.f, color);
        cocos2d::CCPoint bar[4] = { { x + 6.f, y - 6.f }, { x + 16.f, y - 6.f }, { x + 16.f, y + 6.f }, { x + 6.f, y + 6.f } };
        knob->drawPolygon(bar, 4, color, 0.f, color);
        ui::circle(knob, { active ? x + 16.f : x + 6.f, y }, 4.5f, { 1.f, 1.f, 1.f, 1.f });
        node->addChild(knob);
    }
    else {
        label->setPosition({ size.width / 2.f, size.height / 2.f });
    }
    node->addChild(label);

    auto shared = std::make_shared<geode::Function<void()>>(std::move(action));
    auto button = Button::createWithNode(
        node,
        [self = this, shared](Button*) {
            // Меняем меню на следующем кадре: нельзя удалять кнопку внутри её же нажатия
            queueInMainThread([ref = Ref<KKMenu>(self), shared] {
                (*shared)();
                if (ref->getParent()) ref->refresh();
            });
        }
    );
    button->setPosition(position);
    m_content->addChild(button);
}

void KKMenu::addText(std::string const& text, CCPoint position, float scale, ccColor3B color) {
    auto label = CCLabelBMFont::create(text.c_str(), "bigFont.fnt");
    label->setPosition(position);
    label->setColor(color);
    label->limitLabelWidth(WIDTH - 130.f, scale, .1f);
    m_content->addChild(label);
}

void KKMenu::refresh() {
    m_content->removeAllChildren();

    for (int i = 0; i < static_cast<int>(TABS.size()); i++) {
        this->addButton(TABS[i], { 54.f, HEIGHT - 66.f - i * 34.f }, { 84.f, 28.f }, s_tab == i,
            [i] { s_tab = i; });
    }

    switch (s_tab) {
        case 4: this->speedTab(); break;
        case 5: this->botTab(); break;
        default: this->togglesTab(); break;
    }

    this->addText("Safe mode: cheated attempts are not saved", { 276.f, 15.f }, .27f, { 140, 150, 170 });
}

void KKMenu::togglesTab() {
    int index = 0;
    for (auto const& feature : FEATURES) {
        if (feature.tab != s_tab) continue;

        float x = 191.f + (index % 2) * 170.f;
        float y = HEIGHT - 63.f - (index / 2) * 29.f;
        std::string key = feature.key;
        bool value = cheats::on(key);
        this->addButton(feature.name, { x, y }, { 164.f, 25.f }, value,
            [key, value] { cheats::set(key, !value); }, true);
        index++;
    }
}

void KKMenu::speedTab() {
    bool enabled = cheats::on("speedhack");
    bool audio = cheats::on("speed-audio");

    this->addButton("Speedhack", { 191.f, 227.f }, { 164.f, 28.f }, enabled,
        [enabled] { cheats::set("speedhack", !enabled); }, true);
    this->addButton("Speed Music", { 361.f, 227.f }, { 164.f, 28.f }, audio,
        [audio] { cheats::set("speed-audio", !audio); }, true);

    this->addText(fmt::format("{:.2f}x", cheats::speed()), { 276.f, 182.f }, 1.1f, { 90, 220, 255 });

    std::array<std::pair<char const*, double>, 4> steps = { {
        { "-0.25", -0.25 }, { "-0.05", -0.05 }, { "+0.05", 0.05 }, { "+0.25", 0.25 }
    } };
    for (int i = 0; i < 4; i++) {
        double delta = steps[i].second;
        this->addButton(steps[i].first, { 150.f + i * 84.f, 135.f }, { 74.f, 28.f }, false,
            [delta] { cheats::setSpeed(cheats::speed() + delta); });
    }

    this->addText("Presets", { 276.f, 103.f }, .35f);
    std::array<double, 6> presets = { 0.25, 0.5, 0.75, 1.0, 1.5, 2.0 };
    for (int i = 0; i < 6; i++) {
        double value = presets[i];
        this->addButton(fmt::format("{}x", value), { 136.f + i * 56.f, 72.f }, { 50.f, 26.f },
            std::abs(cheats::speed() - value) < 0.001, [value] { cheats::setSpeed(value); });
    }
}

void KKMenu::botTab() {
    auto mode = bot::mode();
    std::array<std::pair<char const*, bot::Mode>, 3> modes = { {
        { "Disabled", bot::Mode::Disabled }, { "Record", bot::Mode::Record }, { "Playback", bot::Mode::Playback }
    } };
    for (int i = 0; i < 3; i++) {
        auto value = modes[i].second;
        this->addButton(modes[i].first, { 163.f + i * 113.f, 223.f }, { 104.f, 30.f }, mode == value,
            [value] { bot::setMode(value); });
    }

    auto names = bot::list();
    auto name = bot::selected();
    this->addText(fmt::format("Selected bot ({} saved)", names.size()), { 276.f, 175.f }, .35f);
    this->addText(name.empty() ? "no bots yet" : name, { 276.f, 145.f }, .6f, { 90, 220, 255 });

    this->addButton("<", { 150.f, 95.f }, { 60.f, 30.f }, false, [] { bot::selectOffset(-1); });
    this->addButton("Delete", { 276.f, 95.f }, { 110.f, 30.f }, false, [] {
        if (bot::selected().empty()) return;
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
    this->addButton(">", { 402.f, 95.f }, { 60.f, 30.f }, false, [] { bot::selectOffset(1); });

    this->addText("Record and playback start from the beginning of a level", { 276.f, 52.f }, .27f);
}
