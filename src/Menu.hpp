#pragma once

#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>

// Окно мод-меню с вкладками
class KKMenu : public geode::Popup {
protected:
    cocos2d::CCNode* m_content = nullptr;
    int m_tab = 0;

    bool init();
    void refresh();
    void addButton(
        std::string const& text, float x, float y, bool active,
        geode::Function<void()> action, float scale = .6f
    );
    void addText(std::string const& text, float y, float scale = .45f);

    void botTab();
    void playerTab();
    void speedTab();

public:
    static KKMenu* create();
};
