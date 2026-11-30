#include "Bot.hpp"

#include <Geode/utils/file.hpp>

#include <algorithm>
#include <filesystem>
#include <map>
#include <sstream>

using namespace geode::prelude;

namespace {
    struct Session {
        PlayLayer* layer = nullptr;
        std::string levelName;
        int levelID = 0;

        // Запись
        bool recording = false;
        std::string recordName;
        std::vector<bot::Input> recorded;

        // Воспроизведение
        std::string loadedName;
        std::vector<bot::Input> macro;
        size_t next = 0;

        bool resetting = false;
        bool injecting = false;
    };

    Session s;
    bot::Mode s_mode = bot::Mode::Disabled;

    asp::fs::Path botDir() {
        auto dir = Mod::get()->getSaveDir().join("bots");
        (void) file::createDirectoryAll(dir);
        return dir;
    }

    asp::fs::Path botPath(std::string const& name) {
        return botDir().join(name + ".kkbot");
    }

    // Имя бота = название уровня; если такой уже есть, добавляем номер
    std::string freeName(std::string base) {
        for (auto& c : base) {
            if (std::string_view("/\\:*?\"<>|.").find(c) != std::string_view::npos || static_cast<unsigned char>(c) < 32) {
                c = '_';
            }
        }
        if (base.empty()) base = "Level";

        auto names = bot::list();
        auto taken = [&](std::string const& n) {
            return std::find(names.begin(), names.end(), n) != names.end();
        };

        auto name = base;
        for (int i = 2; taken(name); i++) {
            name = fmt::format("{} {}", base, i);
        }
        return name;
    }

    void save() {
        if (!s.recording || s.recorded.empty()) return;

        std::string data;
        for (auto const& in : s.recorded) {
            data += fmt::format("{} {} {} {}\n", in.tick, in.button, in.player1 ? 1 : 0, in.down ? 1 : 0);
        }

        if (file::writeString(botPath(s.recordName), data).isErr()) {
            Notification::create("Bot: save failed", NotificationIcon::Error)->show();
            return;
        }

        bot::select(s.recordName);
        // Чтобы playback перечитал файл
        s.loadedName.clear();
        Notification::create(fmt::format("Bot saved: {}", s.recordName), NotificationIcon::Success)->show();
    }

    void loadSelected() {
        auto name = bot::selected();
        if (name == s.loadedName) return;

        s.macro.clear();
        s.next = 0;
        s.loadedName = name;
        if (name.empty()) return;

        auto result = file::readString(botPath(name));
        if (result.isErr()) return;

        std::istringstream stream(result.unwrap());
        bot::Input in {};
        int player1 = 0;
        int down = 0;
        while (stream >> in.tick >> in.button >> player1 >> down) {
            in.player1 = player1 != 0;
            in.down = down != 0;
            s.macro.push_back(in);
        }
    }

    void inject(GJBaseGameLayer* layer, bool down, int button, bool player1) {
        bool before = s.injecting;
        s.injecting = true;
        layer->handleButton(down, button, player1);
        s.injecting = before;
    }

    // Какие кнопки остаются зажатыми после всех нажатий до указанного тика
    std::map<std::pair<int, bool>, bool> heldAt(std::vector<bot::Input> const& inputs, unsigned int tick) {
        std::map<std::pair<int, bool>, bool> held;
        for (auto const& in : inputs) {
            if (in.tick >= tick) break;
            held[{ in.button, in.player1 }] = in.down;
        }
        return held;
    }
}

namespace bot {
    Mode mode() {
        return s_mode;
    }

    void setMode(Mode mode) {
        if (mode == s_mode) return;

        if (s_mode == Mode::Record) {
            save();
            s.recording = false;
            s.recorded.clear();
        }
        if (s_mode == Mode::Playback && s.layer) {
            for (int button = 1; button <= 3; button++) {
                inject(s.layer, false, button, true);
                inject(s.layer, false, button, false);
            }
        }

        s_mode = mode;

        if (s.layer && mode != Mode::Disabled) {
            Notification::create("Restart the level from the beginning", NotificationIcon::Info)->show();
        }
        // Playback начнётся только после перезапуска с начала
        s.loadedName.clear();
        s.macro.clear();
        s.next = 0;
    }

    std::vector<std::string> list() {
        std::vector<std::string> names;
        auto result = file::readDirectory(botDir());
        if (result.isErr()) return names;

        for (auto const& path : result.unwrap()) {
            auto ext = path.extension();
            auto stem = path.stem();
            if (ext && stem && *ext == "kkbot") names.emplace_back(*stem);
        }
        std::sort(names.begin(), names.end());
        return names;
    }

    std::string selected() {
        auto name = Mod::get()->getSavedValue<std::string>("selected-bot", "");
        auto names = list();
        if (std::find(names.begin(), names.end(), name) != names.end()) return name;
        return names.empty() ? "" : names.front();
    }

    void select(std::string const& name) {
        Mod::get()->setSavedValue<std::string>("selected-bot", name);
        // Запоминаем, какой бот выбран для этого уровня
        if (s.layer && s.levelID > 0) {
            Mod::get()->setSavedValue<std::string>(fmt::format("level-bot-{}", s.levelID), name);
        }
    }

    void selectOffset(int offset) {
        auto names = list();
        if (names.empty()) return;

        auto it = std::find(names.begin(), names.end(), selected());
        int size = static_cast<int>(names.size());
        int index = it == names.end() ? 0 : static_cast<int>(it - names.begin());
        select(names[((index + offset) % size + size) % size]);
    }

    void removeSelected() {
        auto name = selected();
        if (name.empty()) return;

        std::error_code ec;
        std::filesystem::remove(std::filesystem::path(botPath(name).native()), ec);
        s.loadedName.clear();
        s.macro.clear();
        s.next = 0;
    }

    void onLevelStart(PlayLayer* layer, GJGameLevel* level) {
        s = Session {};
        s.layer = layer;
        s.levelName = std::string(level->m_levelName);
        s.levelID = level->m_levelID.value();

        if (s.levelID > 0) {
            auto name = Mod::get()->getSavedValue<std::string>(fmt::format("level-bot-{}", s.levelID), "");
            if (!name.empty()) Mod::get()->setSavedValue<std::string>("selected-bot", name);
        }
    }

    void onReset(PlayLayer* layer) {
        if (layer != s.layer) return;
        unsigned int now = layer->m_gameState.m_currentProgress;

        if (s_mode == Mode::Record) {
            if (!s.recording) {
                // Начинаем только с самого начала уровня
                if (now != 0) return;
                s.recording = true;
                s.recordName = freeName(s.levelName);
                s.recorded.clear();
            }

            // Выкидываем всё после чекпоинта: остаётся только последняя попытка
            std::erase_if(s.recorded, [now](Input const& in) { return in.tick >= now; });

            for (auto const& [key, down] : heldAt(s.recorded, now)) {
                if (!down) continue;
                s.recorded.push_back({ now, key.first, key.second, false });
                inject(layer, false, key.first, key.second);
            }
        }
        else if (s_mode == Mode::Playback) {
            if (now == 0) loadSelected();

            for (int button = 1; button <= 3; button++) {
                inject(layer, false, button, true);
                inject(layer, false, button, false);
            }
            for (auto const& [key, down] : heldAt(s.macro, now)) {
                if (down) inject(layer, true, key.first, key.second);
            }

            s.next = 0;
            while (s.next < s.macro.size() && s.macro[s.next].tick < now) s.next++;
        }
    }

    void onComplete() {
        if (s_mode == Mode::Record && s.recording) {
            // Сохраняем и выключаем бота, чтобы повторный запуск не начал новую запись
            setMode(Mode::Disabled);
        }
    }

    void onQuit() {
        save();
        s = Session {};
    }

    bool onButton(GJBaseGameLayer* layer, bool down, int button, bool player1) {
        if (layer != s.layer || s.injecting || s.resetting) return true;

        // Во время playback нажатия игрока не мешают боту
        if (isPlaying()) return false;

        if (s_mode == Mode::Record && s.recording) {
            s.recorded.push_back({ layer->m_gameState.m_currentProgress, button, player1, down });
        }
        return true;
    }

    void onTick(GJBaseGameLayer* layer) {
        if (layer != s.layer || s.resetting || !isPlaying()) return;

        unsigned int now = layer->m_gameState.m_currentProgress;
        while (s.next < s.macro.size() && s.macro[s.next].tick <= now) {
            auto in = s.macro[s.next++];
            inject(layer, in.down, in.button, in.player1);
        }
    }

    void setResetting(bool value) {
        s.resetting = value;
    }

    bool isPlaying() {
        return s_mode == Mode::Playback && s.layer && !s.macro.empty();
    }
}
