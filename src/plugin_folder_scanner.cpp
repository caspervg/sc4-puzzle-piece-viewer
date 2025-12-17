#include "plugin_folder_scanner.hpp"

#include <print>
#include <unordered_set>
#include <utility>

namespace viewer {
    PluginFolderScanner::PluginFolderScanner(std::filesystem::path gameRoot, std::filesystem::path pluginsRoot)
        : gameRoot_(std::move(gameRoot))
          , pluginsRoot_(std::move(pluginsRoot)) {}

    PluginFolderScanner::~PluginFolderScanner() {
        shutdown();
    }

    void PluginFolderScanner::start() {
        if (running_) {
            return;
        }
        stop_ = false;
        done_ = false;
        totalFiles_ = 0;
        processedFiles_ = 0;
        entriesIndexed_ = 0;
        {
            std::lock_guard lock(mutex_);
            currentFile_.clear();
            errors_.clear();
            files_.clear();
            tgiToFiles_.clear();
            typeInstanceToTgis_.clear();
        }
        running_ = true;
        workerThread_ = std::thread([this] { worker_(); });
    }

    void PluginFolderScanner::shutdown() {
        stop_ = true;
        if (workerThread_.joinable()) {
            workerThread_.join();
        }
        running_ = false;
    }

    LoadProgress PluginFolderScanner::snapshot() const {
        LoadProgress p;
        p.totalFiles = totalFiles_.load();
        p.processedFiles = processedFiles_.load();
        p.entriesIndexed = entriesIndexed_.load();
        p.done = done_.load();
        {
            std::lock_guard lock(mutex_);
            p.currentFile = currentFile_;
            p.errorCount = errors_.size();
        }
        return p;
    }

    void PluginFolderScanner::worker_() {
        scanFiles_();

        std::vector<std::filesystem::path> filesCopy;
        {
            std::lock_guard lock(mutex_);
            filesCopy = files_;
        }
        totalFiles_ = filesCopy.size();

        DBPF::Reader reader;
        for (const auto& file : filesCopy) {
            if (stop_) {
                break;
            }
            setCurrentFile_(file.string());
            if (!reader.LoadFile(file)) {
                addError_(std::string("Failed to load DBPF file: ") + file.string());
                ++processedFiles_;
                continue;
            }

            std::println("Loaded DBPF file: {}", file.string());

            const auto& index = reader.GetIndex();
            entriesIndexed_ += index.size();

            std::unordered_set<DBPF::Tgi, DBPF::TgiHash> uniqueTgis;
            uniqueTgis.reserve(index.size());
            for (const auto& entry : index) {
                uniqueTgis.insert(entry.tgi);
            }

            {
                std::lock_guard lock(mutex_);
                for (const auto& tgi : uniqueTgis) {
                    tgiToFiles_[tgi].push_back(file);
                    const uint64_t key = (static_cast<uint64_t>(tgi.type) << 32u) | static_cast<uint64_t>(tgi.instance);
                    auto& vec = typeInstanceToTgis_[key];
                    if (std::find(vec.begin(), vec.end(), tgi) == vec.end()) {
                        vec.push_back(tgi);
                    }
                }
            }

            ++processedFiles_;
        }

        setCurrentFile_(std::string{});
        done_ = true;
        running_ = false;
    }

    void PluginFolderScanner::scanFiles_() {
        std::vector<std::filesystem::path> files;
        std::error_code ec;
        if (!std::filesystem::exists(pluginsRoot_, ec) && !std::filesystem::exists(gameRoot_)) {
            done_ = true;
            return;
        }
        for (auto it = std::filesystem::directory_iterator(
                 gameRoot_, std::filesystem::directory_options::skip_permission_denied, ec);
             it != std::filesystem::directory_iterator(); ++it) {
            if (it->is_regular_file()) {
                const auto ext = it->path().extension().string();
                if (ext == ".dat" || ext == ".DAT") {
                    files.push_back(it->path());
                }
            }
        }
        for (auto it = std::filesystem::recursive_directory_iterator(
                 pluginsRoot_, std::filesystem::directory_options::skip_permission_denied, ec);
             it != std::filesystem::recursive_directory_iterator(); ++it) {
            if (it->is_regular_file()) {
                const auto ext = it->path().extension().string();
                if (ext == ".dat" || ext == ".DAT") {
                    files.push_back(it->path());
                }
            }
        }
        {
            std::lock_guard lock(mutex_);
            files_ = std::move(files);
        }
    }

    void PluginFolderScanner::setCurrentFile_(std::string path) {
        std::lock_guard lock(mutex_);
        currentFile_ = std::move(path);
    }

    void PluginFolderScanner::addError_(std::string message) {
        std::lock_guard lock(mutex_);
        errors_.push_back(std::move(message));
    }
} // namespace viewer
