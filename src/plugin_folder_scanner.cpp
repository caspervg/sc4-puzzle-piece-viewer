#include "plugin_folder_scanner.hpp"

#include <algorithm>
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

        if (filesCopy.empty()) {
            setCurrentFile_(std::string{});
            done_ = true;
            running_ = false;
            return;
        }

        const unsigned int hwThreads = std::thread::hardware_concurrency();
        const unsigned int workerCount = std::max(1u, std::min(hwThreads == 0 ? 4u : hwThreads, 8u));

        std::atomic_size_t nextIndex{0};
        struct ThreadResult {
            std::unordered_map<DBPF::Tgi, std::vector<std::filesystem::path>, DBPF::TgiHash> tgiToFiles;
            std::unordered_map<uint64_t, std::vector<DBPF::Tgi>> typeInstanceToTgis;
            std::vector<std::string> errors;
        };

        std::vector<ThreadResult> results(workerCount);
        std::vector<std::thread> workers;
        workers.reserve(workerCount);

        for (unsigned int i = 0; i < workerCount; ++i) {
            workers.emplace_back([this, &filesCopy, &nextIndex, &results, i]() {
                DBPF::Reader reader;
                auto& local = results[i];
                std::unordered_set<DBPF::Tgi, DBPF::TgiHash> uniqueTgis;

                while (!stop_.load()) {
                    const size_t idx = nextIndex.fetch_add(1);
                    if (idx >= filesCopy.size()) {
                        break;
                    }

                    const auto& file = filesCopy[idx];
                    setCurrentFile_(file.string());

                    if (!reader.LoadFile(file)) {
                        local.errors.push_back(std::string("Failed to load DBPF file: ") + file.string());
                        ++processedFiles_;
                        continue;
                    }

                    const auto& index = reader.GetIndex();
                    entriesIndexed_.fetch_add(index.size());

                    uniqueTgis.clear();
                    uniqueTgis.reserve(index.size());
                    for (const auto& entry : index) {
                        uniqueTgis.insert(entry.tgi);
                    }

                    for (const auto& tgi : uniqueTgis) {
                        local.tgiToFiles[tgi].push_back(file);
                        const uint64_t key = (static_cast<uint64_t>(tgi.type) << 32u) | static_cast<uint64_t>(tgi.instance);
                        local.typeInstanceToTgis[key].push_back(tgi);
                    }

                    ++processedFiles_;
                }
            });
        }

        for (auto& worker : workers) {
            if (worker.joinable()) {
                worker.join();
            }
        }

        size_t tgiReserve = 0;
        size_t typeInstReserve = 0;
        for (const auto& res : results) {
            tgiReserve += res.tgiToFiles.size();
            typeInstReserve += res.typeInstanceToTgis.size();
        }
        tgiToFiles_.reserve(tgiToFiles_.size() + tgiReserve);
        typeInstanceToTgis_.reserve(typeInstanceToTgis_.size() + typeInstReserve);

        for (auto& res : results) {
            for (auto& [tgi, paths] : res.tgiToFiles) {
                auto& dest = tgiToFiles_[tgi];
                dest.reserve(dest.size() + paths.size());
                dest.insert(dest.end(), paths.begin(), paths.end());
            }
            for (auto& [key, tgis] : res.typeInstanceToTgis) {
                auto& dest = typeInstanceToTgis_[key];
                dest.reserve(dest.size() + tgis.size());
                dest.insert(dest.end(), tgis.begin(), tgis.end());
            }
            for (auto& err : res.errors) {
                errors_.push_back(std::move(err));
            }
        }

        for (auto& [tgi, paths] : tgiToFiles_) {
            std::sort(paths.begin(), paths.end());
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
