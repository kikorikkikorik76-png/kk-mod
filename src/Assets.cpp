#include "Assets.hpp"

#include <Geode/utils/file.hpp>

#include <algorithm>
#include <sstream>

using namespace geode::prelude;

namespace {
    // Формат файла: категория <TAB> имя <TAB> объекты, по одному ассету в строке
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

            out.push_back({
                line.substr(0, first),
                line.substr(first + 1, second - first - 1),
                line.substr(second + 1),
                builtIn
            });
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
            text += fmt::format("{}\t{}\t{}\n", a.category, a.name, a.objects);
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

    std::string add(std::string const& category, std::string const& objects) {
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
        list.push_back({ category, name, objects, false });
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
