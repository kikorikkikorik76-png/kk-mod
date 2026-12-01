#pragma once

#include "Assets.hpp"

#include <Geode/Geode.hpp>
#include <Geode/binding/EditorPauseLayer.hpp>
#include <Geode/ui/Popup.hpp>

#include <string>

// Окно Gameplay Builder в редакторе
class BuilderMenu : public geode::Popup {
protected:
    geode::Ref<EditorPauseLayer> m_pause;
    cocos2d::CCNode* m_content = nullptr;
    inline static int s_category = 0;
    int m_page = 0;

    bool init(EditorPauseLayer* pause);
    void refresh();
    void addButton(
        std::string const& text, cocos2d::CCPoint position, cocos2d::CCSize size,
        bool active, geode::Function<void()> action
    );
    void addText(std::string const& text, cocos2d::CCPoint position, float scale);

    void saveSelection();
    void addMarker(bool start);
    void insert(assets::Asset const& asset);
    void autoBuild(int count);
    void finish(cocos2d::CCArray* objects);
    void exportFile();

public:
    static BuilderMenu* create(EditorPauseLayer* pause);
};
