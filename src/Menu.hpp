#pragma once

#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>

#include <string>

// Окно мод-меню с боковыми вкладками
class KKMenu : public geode::Popup {
protected:
    cocos2d::CCNode* m_content = nullptr;
    inline static int s_tab = 0;
    inline static int s_open = 0;

    ~KKMenu() override;
    bool init();
    void refresh();
    void addButton(
        std::string const& text, cocos2d::CCPoint position, cocos2d::CCSize size,
        bool active, geode::Function<void()> action, bool showSwitch = false
    );
    void addText(std::string const& text, cocos2d::CCPoint position, float scale, cocos2d::ccColor3B color = { 255, 255, 255 });

    void togglesTab();
    void speedTab();
    void botTab();

public:
    static KKMenu* create();
    static bool isOpen() { return s_open > 0; }
};
