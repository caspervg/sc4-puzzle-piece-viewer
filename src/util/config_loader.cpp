#include "config_loader.hpp"

#include <fstream>
#include <iostream>
#include <toml++/toml.hpp>

namespace viewer {
    ConfigurationLoader::ConfigurationLoader() {
    }

    Configuration ConfigurationLoader::load() const {
        Configuration ret = defaults_();
        const auto candidates = findCandidates_();
        auto found = false;

        for (const auto& path : candidates) {
            if (auto retOpt = load_(path)) {
                auto [gameRoot, gamePluginsRoot, userPluginsRoot] = *retOpt;
                ret.gameRoot = gameRoot.empty() ? ret.gameRoot : gameRoot;
                ret.gamePluginsRoot = gamePluginsRoot.empty() ? ret.gamePluginsRoot : gamePluginsRoot;
                ret.userPluginsRoot = userPluginsRoot.empty() ? ret.userPluginsRoot : userPluginsRoot;
                found = true;
            }
        }
        if (!found && !candidates.empty()) {
            const auto& target = candidates.front();
            const auto parent = target.parent_path();
            std::error_code ec;
            if (!parent.empty()) {
                std::filesystem::create_directories(parent, ec);
            }
            try {
                create_(target, ret);
                std::cout << "Created config file at " << target.string() << std::endl;
            } catch (const std::exception& err) {
                std::cerr << "Failed to create config file at " << target.string() << ": " << err.what() << std::endl;
            }
        }

        return ret;
    }

    std::vector<std::filesystem::path> ConfigurationLoader::findCandidates_() const {
        std::vector<std::filesystem::path> paths;
        std::error_code ec;
        const auto cwd = std::filesystem::current_path(ec);
        if (tryLocal_ && !ec) {
            paths.emplace_back(cwd / kConfigFileName);
        }
        auto appDataPath = envPath("APPDATA");
        if (tryAppData_ && appDataPath.has_value()) {
            paths.emplace_back(*appDataPath / "SC4PuzzlePieceViewer" / kConfigFileName);
        }

        return paths;
    }

    std::optional<Configuration> ConfigurationLoader::load_(const std::filesystem::path& path) const {
        if (std::error_code ec; !std::filesystem::exists(path, ec)) {
            return std::nullopt;
        }
        try {
            Configuration ret;
            const toml::table cfg = toml::parse_file(path.string());
            if (const auto val = cfg["paths"]["game"].value<std::string>()) {
                ret.gameRoot = *val;
            }
            if (const auto val = cfg["paths"]["game_plugins"].value<std::string>()) {
                ret.gamePluginsRoot = *val;
            }
            if (const auto val = cfg["paths"]["user_plugins"].value<std::string>()) {
                ret.userPluginsRoot = *val;
            }

            return ret;
        }
        catch (const toml::parse_error& err) {
            std::cerr << "Failed to parse config file at " << path.string() << ": " << err.what() << std::endl;
            return std::nullopt;
        }
    }

    void ConfigurationLoader::create_(const std::filesystem::path& path, const Configuration& config) const {
        const auto tbl = toml::table{
            {
                "paths", toml::table{
                    {"game", config.gameRoot.string()},
                    {"game_plugins", config.gamePluginsRoot.string()},
                    {"user_plugins", config.userPluginsRoot.string()}
                }
            }
        };
        std::ofstream ofs(path);
        if (!ofs) throw std::runtime_error("Failed to open config file at " + path.string() + " for writing");
        ofs << tbl << "\n";
    }

    void ConfigurationLoader::save_(const std::filesystem::path& path, const Configuration& config) const {
        const auto loadOpt = load_(path);
        if (!loadOpt) {
            create_(path, config);
        }
        else {
            auto loadVal = *loadOpt;
            loadVal.gameRoot = config.gameRoot.empty() ? loadVal.gameRoot : config.gameRoot;
            loadVal.gamePluginsRoot = config.gamePluginsRoot.empty() ? loadVal.gamePluginsRoot : config.gamePluginsRoot;
            loadVal.userPluginsRoot = config.userPluginsRoot.empty() ? loadVal.userPluginsRoot : config.userPluginsRoot;
            create_(path, loadVal);
        }
    }

    Configuration ConfigurationLoader::defaults_() {
        return Configuration{
            .gameRoot = kDefaultGameDir,
            .gamePluginsRoot = kDefaultGamePluginsDir,
            .userPluginsRoot = kDefaultUserPluginsDir
        };
    }
}
