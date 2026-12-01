#include "Assets.hpp"

#include "Generator.hpp"

#include <Geode/utils/file.hpp>

#include <algorithm>
#include <array>
#include <sstream>

using namespace geode::prelude;

namespace {
    // Формат файла: категория <TAB> имя <TAB> объекты [<TAB> sx,sy,ex,ey], по ассету в строке
    void read(asp::fs::Path const& path, bool builtIn, std::vector<assets::Asset>& out) {
        auto result = file::readString(path);
        if (result.isErr()) return;

        std::istringstream stream(result.unwrap());
        std::string line;
        while (std::getline(stream, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.empty() || line.front() == '#') continue;

            auto first = line.find('\t');
            if (first == std::string::npos) continue;
            auto second = line.find('\t', first + 1);
            if (second == std::string::npos || second + 1 >= line.size()) continue;

            auto third = line.find('\t', second + 1);
            assets::Asset asset {
                line.substr(0, first),
                line.substr(first + 1, second - first - 1),
                line.substr(second + 1, third == std::string::npos ? std::string::npos : third - second - 1),
                builtIn,
                std::nullopt
            };
            if (third != std::string::npos) {
                std::istringstream numbers(line.substr(third + 1));
                assets::Marks m;
                char comma;
                if (numbers >> m.start.x >> comma >> m.start.y >> comma >> m.stop.x >> comma >> m.stop.y) {
                    asset.marks = m;
                    int level;
                    if (numbers >> comma >> level) asset.difficulty = level;
                }
            }
            out.push_back(std::move(asset));
        }
    }

    asp::fs::Path userPath() {
        return Mod::get()->getSaveDir().join("gameplay.kkassets");
    }

    std::vector<assets::Asset> userAssets() {
        std::vector<assets::Asset> list;
        read(userPath(), false, list);
        return list;
    }

    std::string serialize(std::vector<assets::Asset> const& list) {
        std::string text;
        for (auto const& a : list) {
            text += fmt::format("{}\t{}\t{}", a.category, a.name, a.objects);
            if (a.marks) {
                auto const& m = *a.marks;
                text += fmt::format("\t{},{},{},{}", m.start.x, m.start.y, m.stop.x, m.stop.y);
                if (a.difficulty >= 0) text += fmt::format(",{}", a.difficulty);
            }
            text += "\n";
        }
        return text;
    }

    bool write(std::vector<assets::Asset> const& list) {
        // Сначала во временный файл, чтобы не потерять библиотеку при сбое
        return file::writeStringSafe(userPath(), serialize(list)).isOk();
    }
}

namespace assets {
    std::vector<Asset> load() {
        std::vector<Asset> list;
        read(Mod::get()->getResourcesDir().join("default.kkassets"), true, list);
        for (auto& asset : userAssets()) list.push_back(std::move(asset));
        return list;
    }

    int difficulty() {
        return std::clamp(Mod::get()->getSavedValue<int>("difficulty", 0), 0, 9);
    }

    void setDifficulty(int value) {
        Mod::get()->setSavedValue<int>("difficulty", std::clamp(value, 0, 9));
    }

    std::vector<Asset> forSelection(std::string const& category, int difficulty) {
        constexpr std::array<char const*, generator::MODES> MODES = {
            "Cube", "Ship", "Ball", "UFO", "Wave", "Robot", "Spider", "Swing"
        };
        int level = std::clamp(difficulty, 0, 9);

        std::vector<Asset> list;
        for (auto& asset : load()) {
            if (asset.category == category && (asset.difficulty < 0 || asset.difficulty == level)) {
                list.push_back(std::move(asset));
            }
        }
        for (int mode = 0; mode < generator::MODES; mode++) {
            if (category != MODES[mode]) continue;
            for (int i = 0; i < generator::PER_DIFFICULTY; i++) {
                auto piece = generator::make(mode, level, i);
                list.push_back({
                    category, fmt::format("{} {}", DIFFICULTY_NAMES[level], i + 1), piece.objects, true,
                    Marks { cocos2d::CCPoint(piece.startX, piece.startY), cocos2d::CCPoint(piece.stopX, piece.stopY) },
                    level
                });
            }
        }
        return list;
    }

    std::string add(std::string const& category, std::string const& objects, Marks marks, int difficulty) {
        if (objects.empty()) return "";

        // Не перезаписываем библиотеку, если существующий файл не читается
        if (userPath().exists() && file::readString(userPath()).isErr()) return "";

        auto all = load();
        std::string name;
        for (int i = 1; ; i++) {
            name = fmt::format("{} {}", category, i);
            bool taken = std::any_of(all.begin(), all.end(), [&](Asset const& a) { return a.name == name; });
            if (!taken) break;
        }

        auto list = userAssets();
        list.push_back({ category, name, objects, false, marks, difficulty });
        return write(list) ? name : "";
    }

    bool remove(std::string const& category, std::string const& name) {
        auto list = userAssets();
        auto count = std::erase_if(list, [&](Asset const& a) {
            return a.category == category && a.name == name;
        });
        return count > 0 && write(list);
    }

    std::string exportText() {
        return serialize(load());
    }
}
