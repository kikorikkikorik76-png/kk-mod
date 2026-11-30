#pragma once

#include <Geode/Geode.hpp>

// Цвета и простые элементы оформления мода
namespace ui {
    inline cocos2d::ccColor4F const BACKGROUND = { .055f, .065f, .10f, .98f };
    inline cocos2d::ccColor4F const SURFACE = { .095f, .11f, .165f, 1.f };
    inline cocos2d::ccColor4F const ITEM = { .135f, .155f, .225f, 1.f };
    inline cocos2d::ccColor4F const ITEM_BORDER = { .22f, .25f, .35f, 1.f };
    inline cocos2d::ccColor4F const ACCENT = { .20f, .82f, 1.f, 1.f };
    inline cocos2d::ccColor4F const ACCENT_DARK = { .07f, .38f, .55f, 1.f };
    inline cocos2d::ccColor4F const OFF = { .32f, .34f, .42f, 1.f };

    // Прямоугольник со срезанными углами
    inline cocos2d::CCDrawNode* panel(
        cocos2d::CCSize size, cocos2d::ccColor4F fill, cocos2d::ccColor4F border, float borderWidth
    ) {
        auto node = cocos2d::CCDrawNode::create();
        float w = size.width;
        float h = size.height;
        float c = 5.f;
        cocos2d::CCPoint points[8] = {
            { c, 0.f }, { w - c, 0.f }, { w, c }, { w, h - c },
            { w - c, h }, { c, h }, { 0.f, h - c }, { 0.f, c }
        };
        node->drawPolygon(points, 8, fill, borderWidth, border);
        node->setContentSize(size);
        return node;
    }
}
