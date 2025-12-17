#pragma once

#include <atomic>
#include <filesystem>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#include "DBPFReader.h"

namespace viewer {

struct LoadProgress {
    size_t totalFiles = 0;
    size_t processedFiles = 0;
    size_t entriesIndexed = 0;
    size_t errorCount = 0;
    std::string currentFile;
    bool done = false;
};

class PluginFolderScanner {
public:
    explicit PluginFolderScanner(std::filesystem::path pluginsRoot);
    ~PluginFolderScanner();

    void start();
    void shutdown();

    [[nodiscard]] bool isRunning() const { return running_.load(); }
    [[nodiscard]] LoadProgress snapshot() const;
    [[nodiscard]] const std::unordered_map<DBPF::Tgi, std::vector<std::filesystem::path>, DBPF::TgiHash>& tgiIndex() const { return tgiToFiles_; }
    // Faster lookup when group is unknown: key = (type << 32) | instance
    [[nodiscard]] const std::unordered_map<uint64_t, std::vector<DBPF::Tgi>>& typeInstanceIndex() const { return typeInstanceToTgis_; }
    [[nodiscard]] const std::vector<std::filesystem::path>& files() const { return files_; }

private:
    void worker_();
    void scanFiles_();
    void setCurrentFile_(std::string path);
    void addError_(std::string message);

    std::filesystem::path pluginsRoot_;

    std::thread workerThread_;
    std::atomic_bool running_{false};
    std::atomic_bool stop_{false};
    std::atomic_bool done_{false};
    std::atomic<size_t> totalFiles_{0};
    std::atomic<size_t> processedFiles_{0};
    std::atomic<size_t> entriesIndexed_{0};

    mutable std::mutex mutex_;
    std::string currentFile_;
    std::vector<std::string> errors_;
    std::vector<std::filesystem::path> files_;
    std::unordered_map<DBPF::Tgi, std::vector<std::filesystem::path>, DBPF::TgiHash> tgiToFiles_;
    std::unordered_map<uint64_t, std::vector<DBPF::Tgi>> typeInstanceToTgis_;
};

} // namespace viewer
