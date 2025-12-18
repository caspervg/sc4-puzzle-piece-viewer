#pragma once
#include <cstdlib>
#include <filesystem>
#include <optional>
#include <vector>

namespace viewer {
    inline std::optional<std::filesystem::path> envPath(const char* name) {
        if (const char* v = std::getenv(name); v && *v) {
            return std::filesystem::path{v};
        }
        return std::nullopt;
    }

    inline std::filesystem::path defaultUserPluginsDir() {
        if (const auto user = envPath("USERPROFILE")) {
            return *user / R"(Documents\SimCity 4\Plugins)";
        }
        // fallback: empty path
        return {};
    }

    constexpr auto kConfigFileName = "config.toml";

    const auto kDefaultGameDir = std::filesystem::path(R"(C:\Program Files (x86)\SimCity 4 Deluxe Edition)");
    const auto kDefaultGamePluginsDir = kDefaultGameDir / R"(Plugins)";
    const auto kDefaultUserPluginsDir = defaultUserPluginsDir();

    struct Configuration {
        std::filesystem::path gameRoot;
        std::filesystem::path gamePluginsRoot;
        std::filesystem::path userPluginsRoot;
    };

    class ConfigurationLoader {
    public:
        explicit ConfigurationLoader();
        ~ConfigurationLoader() = default;

        Configuration load() const;

    private:
        [[nodiscard]] std::vector<std::filesystem::path> findCandidates_() const;
        std::optional<Configuration> load_(const std::filesystem::path& path) const;
        void create_(const std::filesystem::path& path, const Configuration& config) const;
        void save_(const std::filesystem::path& path, const Configuration& config) const;

        static Configuration defaults_();

    private:
        bool tryLocal_{true};
        bool tryAppData_{true};
    };
}
