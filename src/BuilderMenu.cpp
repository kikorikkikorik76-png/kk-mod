#include "BuilderMenu.hpp"
#include "Assets.hpp"
#include "Structures.hpp"
#include "Ui.hpp"

#include <Geode/binding/EditorUI.hpp>
#include <Geode/binding/GameObject.hpp>
#include <Geode/binding/LevelEditorLayer.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/file.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>

using namespace geode::prelude;

namespace {
    constexpr std::array<char const*, 9> CATEGORIES = {
        "Cube", "Ship", "Ball", "UFO", "Wave", "Robot", "Spider", "Swing", "Other"
    };
    constexpr int PER_PAGE = 4;
    constexpr float WIDTH = 450.f;
    constexpr float HEIGHT = 290.f;
}

BuilderMenu* BuilderMenu::create(EditorPauseLayer* pause) {
    auto popup = new BuilderMenu();
    if (popup->init(pause)) {
        popup->autorelease();
        return popup;
    }
    delete popup;
    return nullptr;
}

bool BuilderMenu::init(EditorPauseLayer* pause) {
    if (!Popup::init(WIDTH, HEIGHT)) return false;
    m_pause = pause;

    m_bgSprite->setVisible(false);
    m_mainLayer->addChild(ui::panel({ WIDTH, HEIGHT }, ui::BACKGROUND, ui::ACCENT, 1.5f), -1);

    auto sidebar = ui::panel({ 96.f, HEIGHT - 52.f }, ui::SURFACE, ui::SURFACE, 0.f);
    sidebar->setPosition({ 6.f, 6.f });
    m_mainLayer->addChild(sidebar, -1);

    this->setTitle("GAMEPLAY BUILDER", "bigFont.fnt", .55f, 23.f);

    m_content = CCNode::create();
    m_content->setContentSize(m_size);
    m_mainLayer->addChild(m_content, 1);

    this->refresh();
    return true;
}

void BuilderMenu::addButton(
    std::string const& text, CCPoint position, CCSize size,
    bool active, geode::Function<void()> action
) {
    auto node = ui::panel(
        size,
        active ? ui::ACCENT_DARK : ui::ITEM,
        active ? ui::ACCENT : ui::ITEM_BORDER,
        1.f
    );
    auto label = CCLabelBMFont::create(text.c_str(), "bigFont.fnt");
    label->limitLabelWidth(size.width - 10.f, .38f, .1f);
    label->setPosition({ size.width / 2.f, size.height / 2.f });
    node->addChild(label);

    auto shared = std::make_shared<geode::Function<void()>>(std::move(action));
    auto button = Button::createWithNode(
        node,
        [self = this, shared](Button*) {
            queueInMainThread([ref = Ref<BuilderMenu>(self), shared] {
                if (!ref->getParent()) return;
                (*shared)();
                if (ref->getParent()) ref->refresh();
            });
        }
    );
    button->setPosition(position);
    m_content->addChild(button);
}

void BuilderMenu::addText(std::string const& text, CCPoint position, float scale) {
    auto label = CCLabelBMFont::create(text.c_str(), "bigFont.fnt");
    label->setPosition(position);
    label->limitLabelWidth(WIDTH - 130.f, scale, .1f);
    m_content->addChild(label);
}

void BuilderMenu::refresh() {
    m_content->removeAllChildren();

    for (int i = 0; i < static_cast<int>(CATEGORIES.size()); i++) {
        this->addButton(CATEGORIES[i], { 54.f, HEIGHT - 60.f - i * 26.f }, { 84.f, 22.f }, s_category == i,
            [this, i] { s_category = i; m_page = 0; });
    }

    std::vector<assets::Asset> list;
    for (auto& asset : assets::load()) {
        if (asset.category == CATEGORIES[s_category]) list.push_back(std::move(asset));
    }

    int pages = std::max(1, (static_cast<int>(list.size()) + PER_PAGE - 1) / PER_PAGE);
    m_page = std::clamp(m_page, 0, pages - 1);

    if (assets::ADMIN) {
        this->addButton("Upload selected", { 221.f, 232.f }, { 220.f, 26.f }, true,
            [this] { this->saveSelection(); });
        this->addButton("Export file", { 391.f, 232.f }, { 104.f, 26.f }, false,
            [this] { this->exportFile(); });
    }

    this->addButton("+ START", { 149.f, 201.f }, { 76.f, 26.f }, false, [this] { this->addMarker(true); });
    this->addButton("+ STOP", { 231.f, 201.f }, { 76.f, 26.f }, false, [this] { this->addMarker(false); });
    this->addButton("Auto x1", { 313.f, 201.f }, { 76.f, 26.f }, true, [this] { this->autoBuild(1); });
    this->addButton("Auto x5", { 395.f, 201.f }, { 76.f, 26.f }, true, [this] { this->autoBuild(5); });

    if (list.empty()) {
        this->addText("No structures here yet", { 276.f, 125.f }, .45f);
    }

    for (int row = 0; row < PER_PAGE; row++) {
        size_t index = m_page * PER_PAGE + row;
        if (index >= list.size()) break;

        auto asset = list[index];
        float y = 167.f - row * 31.f;
        bool removable = assets::ADMIN && !asset.builtIn;
        auto count = std::count(asset.objects.begin(), asset.objects.end(), ';');
        this->addButton(
            fmt::format("{} ({} obj){}", asset.name, std::max<long>(1, count), asset.marks ? "" : " - no START/STOP"),
            { removable ? 255.f : 276.f, y },
            { removable ? 290.f : 332.f, 27.f }, false,
            [this, asset] { this->insert(asset); }
        );
        if (removable) {
            this->addButton("X", { 424.f, y }, { 36.f, 27.f }, false,
                [this, category = asset.category, name = asset.name] {
                    createQuickPopup(
                        "Delete structure", fmt::format("Delete {}?", name), "Cancel", "Delete",
                        [ref = Ref<BuilderMenu>(this), category, name](FLAlertLayer*, bool yes) {
                            if (!yes) return;
                            assets::remove(category, name);
                            if (ref->getParent()) ref->refresh();
                        }
                    );
                });
        }
    }

    this->addButton("<", { 200.f, 36.f }, { 50.f, 24.f }, false, [this] { m_page--; });
    this->addText(fmt::format("{} / {}", m_page + 1, pages), { 276.f, 36.f }, .35f);
    this->addButton(">", { 352.f, 36.f }, { 50.f, 24.f }, false, [this] { m_page++; });
    this->addText("A structure's START connects to the last STOP in the level", { 276.f, 15.f }, .27f);
}

void BuilderMenu::saveSelection() {
    auto editor = m_pause->m_editorLayer;
    if (!editor || !editor->m_editorUI) return;

    auto result = structures::upload(editor, CATEGORIES[s_category]);
    if (result.isErr()) {
        Notification::create(result.unwrapErr(), NotificationIcon::Warning)->show();
        return;
    }
    m_page = 100000;
    Notification::create(fmt::format("Uploaded: {}", result.unwrap()), NotificationIcon::Success)->show();
}

void BuilderMenu::addMarker(bool start) {
    auto editor = m_pause->m_editorLayer;
    if (!editor || !editor->m_editorUI) return;

    auto objects = CCArray::create();
    if (auto marker = structures::addMarkerAtCenter(editor, start)) objects->addObject(marker);
    this->finish(objects);
}

void BuilderMenu::insert(assets::Asset const& asset) {
    auto editor = m_pause->m_editorLayer;
    if (!editor || !editor->m_editorUI) return;

    auto pasted = structures::insert(editor, asset);
    if (!pasted) {
        Notification::create("Could not insert the structure", NotificationIcon::Error)->show();
        return;
    }
    this->finish(pasted);
}

void BuilderMenu::autoBuild(int count) {
    auto editor = m_pause->m_editorLayer;
    if (!editor || !editor->m_editorUI) return;

    auto all = CCArray::create();
    std::string last;
    for (int i = 0; i < count; i++) {
        auto result = structures::buildNext(editor, all, last);
        if (result.isErr()) {
            Notification::create(result.unwrapErr(), NotificationIcon::Warning)->show();
            break;
        }
    }
    if (all->count() > 0) this->finish(all);
}

void BuilderMenu::finish(CCArray* objects) {
    auto editorUI = m_pause->m_editorLayer->m_editorUI;
    editorUI->deselectAll();
    if (objects->count() > 0) editorUI->selectObjects(objects, true);
    editorUI->updateButtons();
    editorUI->updateObjectInfoLabel();

    // Закрываем окно и возвращаемся в редактор
    Ref<EditorPauseLayer> pause = m_pause;
    this->onClose(nullptr);
    pause->onResume(nullptr);
}

void BuilderMenu::exportFile() {
    auto text = assets::exportText();
    if (text.empty()) {
        Notification::create("Nothing to export yet", NotificationIcon::Warning)->show();
        return;
    }

    async::spawn(
        file::pick(file::PickMode::SaveFile, file::FilePickOptions {
            .defaultPath = Mod::get()->getSaveDir().join("kk-gameplay.txt")
        }),
        [text](Result<std::optional<asp::fs::Path>> result) {
            if (result.isErr() || !result.unwrap().has_value()) {
                if (result.isErr()) {
                    Notification::create("Export failed", NotificationIcon::Error)->show();
                }
                return;
            }
            auto path = std::move(result).unwrap().value();
            bool ok = file::writeString(path, text).isOk();
            Notification::create(
                ok ? "Library exported" : "Export failed",
                ok ? NotificationIcon::Success : NotificationIcon::Error
            )->show();
        }
    );
}
