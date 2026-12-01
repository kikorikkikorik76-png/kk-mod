#pragma once

#include "Gameplay.hpp"

#include <Geode/Geode.hpp>
#include <Geode/binding/EditorPauseLayer.hpp>
#include <Geode/ui/Popup.hpp>

// Окно Gameplay Builder в редакторе
class BuilderMenu : public geode::Popup {
protected:
    geode::Ref<EditorPauseLayer> m_pause;
    cocos2d::CCNode* m_content = nullptr;

    bool init(EditorPauseLayer* pause);
    void refresh();
    void addButton(
        std::string const& text, cocos2d::CCPoint position, float width,
        char const* background, geode::Function<void()> action
    );
    void addText(std::string const& text, cocos2d::CCPoint position, float scale);
    void build();

public:
    static BuilderMenu* create(EditorPauseLayer* pause);
};
