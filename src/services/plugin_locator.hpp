#pragma once

#include <filesystem>
#include <unordered_set>
#include <vector>

#include "../util/config_loader.hpp"

namespace viewer {
    const auto kDbpfFileExtensions = std::unordered_set<std::string>{
        ".dat", ".sc4lot", ".sc4model", ".sc4desc"
    };

    template <typename Iter>
    void walk(Iter begin, Iter end, std::vector<std::filesystem::path>& out) {
        for (auto it = begin; it != end; ++it) {
            if (!it->is_regular_file()) continue;
            auto ext = it->path().extension().string();
            std::ranges::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
            if (kDbpfFileExtensions.contains(ext)) out.push_back(it->path());
        }
    }

    class PluginLocator {
    public:
        explicit PluginLocator(Configuration config);

        [[nodiscard]] std::vector<std::filesystem::path> listDbpfFiles() const;

    private:
        static void collectFiles_(const std::filesystem::path& root,
                                  bool recursive,
                                  std::vector<std::filesystem::path>& out);

    private:
        Configuration config_;
    };
} // namespace viewer
