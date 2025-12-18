#include "dbpf_index_service.hpp"

#include <algorithm>
#include <unordered_set>

namespace viewer {
    DbpfIndexService::DbpfIndexService(PluginLocator locator, rlge::Runtime& runtime)
        : locator_(std::move(locator))
          , runtime_(runtime) {}

    DbpfIndexService::~DbpfIndexService() {
        shutdown();
    }

    void DbpfIndexService::start() {
        if (running_) {
            return;
        }
        stop_ = false;
        done_ = false;
        totalFiles_ = 0;
        processedFiles_ = 0;
        entriesIndexed_ = 0;
        errorCount_ = 0;
        {
            std::lock_guard lock(mutex_);
            currentFile_.clear();
            files_.clear();
            tgiToFiles_.clear();
            typeInstanceToTgis_.clear();
        }

        running_ = true;
        workerThread_ = std::thread([this] { worker_(); });
    }

    void DbpfIndexService::shutdown() {
        stop_ = true;
        if (workerThread_.joinable()) {
            workerThread_.join();
        }
        running_ = false;
    }

    ScanProgress DbpfIndexService::snapshot() const {
        ScanProgress p;
        p.totalFiles = totalFiles_.load();
        p.processedFiles = processedFiles_.load();
        p.entriesIndexed = entriesIndexed_.load();
        p.errorCount = errorCount_.load();
        p.done = done_.load();
        {
            std::lock_guard lock(mutex_);
            p.currentFile = currentFile_;
        }
        return p;
    }

    void DbpfIndexService::worker_() {
        std::vector<std::filesystem::path> files = locator_.listDbpfFiles();
        {
            std::lock_guard lock(mutex_);
            files_ = files;
        }
        totalFiles_ = files.size();

        if (files.empty()) {
            done_ = true;
            running_ = false;
            publishProgress_();
            runtime_.services().gameEvents().enqueue(ScanFinished{0, 0, 0});
            return;
        }

        const unsigned int hwThreads = std::thread::hardware_concurrency();
        const unsigned int workerCount = std::max(1u, std::min(hwThreads == 0 ? 4u : hwThreads, 8u));

        std::atomic_size_t nextIndex{0};
        struct ThreadResult {
            std::unordered_map<DBPF::Tgi, std::vector<std::filesystem::path>, DBPF::TgiHash> tgiToFiles;
            std::unordered_map<uint64_t, std::vector<DBPF::Tgi>> typeInstanceToTgis;
            size_t entriesIndexed{0};
            size_t errors{0};
        };

        std::vector<ThreadResult> results(workerCount);
        std::vector<std::thread> workers;
        workers.reserve(workerCount);

        for (unsigned int i = 0; i < workerCount; ++i) {
            workers.emplace_back([this, &files, &nextIndex, &results, i]() {
                DBPF::Reader reader;
                auto& local = results[i];
                std::unordered_set<DBPF::Tgi, DBPF::TgiHash> uniqueTgis;

                while (!stop_.load()) {
                    const size_t idx = nextIndex.fetch_add(1);
                    if (idx >= files.size()) {
                        break;
                    }

                    const auto& file = files[idx];
                    {
                        std::lock_guard lock(mutex_);
                        currentFile_ = file.string();
                    }

                    if (!reader.LoadFile(file)) {
                        ++local.errors;
                        ++processedFiles_;
                        publishProgress_();
                        continue;
                    }

                    const auto& index = reader.GetIndex();
                    local.entriesIndexed += index.size();

                    uniqueTgis.clear();
                    uniqueTgis.reserve(index.size());
                    for (const auto& entry : index) {
                        uniqueTgis.insert(entry.tgi);
                    }

                    for (const auto& tgi : uniqueTgis) {
                        local.tgiToFiles[tgi].push_back(file);
                        const uint64_t key = (static_cast<uint64_t>(tgi.type) << 32u) | static_cast<uint64_t>(tgi.
                            instance);
                        local.typeInstanceToTgis[key].push_back(tgi);
                    }

                    ++processedFiles_;
                    publishProgress_();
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
        size_t totalEntries = 0;
        size_t totalErrors = 0;
        for (const auto& res : results) {
            tgiReserve += res.tgiToFiles.size();
            typeInstReserve += res.typeInstanceToTgis.size();
            totalEntries += res.entriesIndexed;
            totalErrors += res.errors;
        }
        entriesIndexed_ = totalEntries;
        errorCount_ = totalErrors;

        tgiToFiles_.reserve(tgiToFiles_.size() + tgiReserve);
        typeInstanceToTgis_.reserve(typeInstanceToTgis_.size() + typeInstReserve);

        for (auto& res : results) {
            for (auto& [tgi, paths] : res.tgiToFiles) {
                auto& dest = tgiToFiles_[tgi];
                dest.insert(dest.end(), paths.begin(), paths.end());
            }
            for (auto& [key, tgis] : res.typeInstanceToTgis) {
                auto& dest = typeInstanceToTgis_[key];
                dest.insert(dest.end(), tgis.begin(), tgis.end());
            }
        }

        for (auto& [tgi, paths] : tgiToFiles_) {
            std::sort(paths.begin(), paths.end());
        }

        done_ = true;
        running_ = false;
        publishProgress_();
        runtime_.services().gameEvents().enqueue(ScanFinished{
            totalFiles_.load(),
            entriesIndexed_.load(),
            errorCount_.load()
        });
    }

    void DbpfIndexService::publishProgress_() {
        runtime_.services().gameEvents().enqueue(snapshot());
    }
} // namespace viewer
