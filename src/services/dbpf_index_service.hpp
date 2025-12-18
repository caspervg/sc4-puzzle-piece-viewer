#pragma once

#include <atomic>
#include <filesystem>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <vector>

#include "DBPFReader.h"
#include "plugin_locator.hpp"
#include "runtime.hpp"
#include "../app/events.hpp"

namespace viewer {
    class DbpfIndexService {
    public:
        DbpfIndexService(PluginLocator locator, rlge::Runtime& runtime);
        ~DbpfIndexService();

        void start();
        void shutdown();

        [[nodiscard]] bool isRunning() const { return running_.load(); }
        [[nodiscard]] ScanProgress snapshot() const;

        [[nodiscard]] const std::unordered_map<DBPF::Tgi, std::vector<std::filesystem::path>, DBPF::TgiHash>&
        tgiIndex() const { return tgiToFiles_; }

        [[nodiscard]] const std::unordered_map<uint64_t, std::vector<DBPF::Tgi>>& typeInstanceIndex() const {
            return typeInstanceToTgis_;
        }

        [[nodiscard]] const std::vector<std::filesystem::path>& files() const { return files_; }
        [[nodiscard]] const PluginLocator& locator() const { return locator_; }

    private:
        void worker_();
        void publishProgress_();

    private:
        PluginLocator locator_;
        rlge::Runtime& runtime_;

        std::thread workerThread_;
        std::atomic_bool running_{false};
        std::atomic_bool stop_{false};
        std::atomic_bool done_{false};
        std::atomic<size_t> totalFiles_{0};
        std::atomic<size_t> processedFiles_{0};
        std::atomic<size_t> entriesIndexed_{0};
        std::atomic<size_t> errorCount_{0};

        mutable std::mutex mutex_;
        std::string currentFile_;
        std::vector<std::filesystem::path> files_;
        std::unordered_map<DBPF::Tgi, std::vector<std::filesystem::path>, DBPF::TgiHash> tgiToFiles_;
        std::unordered_map<uint64_t, std::vector<DBPF::Tgi>> typeInstanceToTgis_;
    };
} // namespace viewer
