#include "plugin_locator.hpp"

#include <algorithm>
#include <filesystem>
#include <vector>

namespace viewer {
    PluginLocator::PluginLocator(Configuration config)
        : config_(std::move(config)) {}

    std::vector<std::filesystem::path> PluginLocator::listDbpfFiles() const {
        std::vector<std::filesystem::path> files;
        collectFiles_(config_.gameRoot, false, files);
        collectFiles_(config_.gamePluginsRoot, true, files);
        collectFiles_(config_.userPluginsRoot, true, files);

        return files;
    }

    void PluginLocator::collectFiles_(const std::filesystem::path& root, const bool recursive,
                                      std::vector<std::filesystem::path>& out) {
        if (root.empty()) return;
        std::error_code ec;

        if (!std::filesystem::exists(root, ec)) return;

        constexpr auto opts = std::filesystem::directory_options::skip_permission_denied;
        if (recursive) {
            walk(std::filesystem::recursive_directory_iterator(root, opts, ec),
                 std::filesystem::recursive_directory_iterator(), out);
        }
        else {
            walk(std::filesystem::directory_iterator(root, opts, ec),
                 std::filesystem::directory_iterator(), out);
        }
    }
} // namespace viewer
