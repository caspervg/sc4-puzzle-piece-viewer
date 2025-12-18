#pragma once

#include <optional>
#include <unordered_map>
#include <vector>

#include "runtime.hpp"
#include "../app/events.hpp"
#include "../domain/rul0_repository.hpp"
#include "../services/dbpf_index_service.hpp"
#include "../services/dbpf_reader_cache.hpp"
#include "../services/model_factory.hpp"
#include "../services/plugin_locator.hpp"

namespace viewer {
    class PuzzlePieceApplication {
    public:
        explicit PuzzlePieceApplication(rlge::Runtime& runtime, Configuration& config);
        ~PuzzlePieceApplication();

        void start();

        [[nodiscard]] const std::unordered_map<DBPF::Tgi, std::vector<std::filesystem::path>, DBPF::TgiHash>&
        tgiIndex() const { return indexService_.tgiIndex(); }

        [[nodiscard]] const std::unordered_map<uint64_t, std::vector<DBPF::Tgi>>& typeInstanceIndex() const {
            return indexService_.typeInstanceIndex();
        }

        [[nodiscard]] const std::vector<std::filesystem::path>& files() const { return indexService_.files(); }
        [[nodiscard]] const std::optional<Rul0LoadResult>& loadedPieces() const { return loadedPieces_; }
        [[nodiscard]] DbpfReaderCache& readers() { return readerCache_; }
        [[nodiscard]] DbpfIndexService& indexService() { return indexService_; }
        [[nodiscard]] const DbpfIndexService& indexService() const { return indexService_; }
        [[nodiscard]] ModelFactory& models() { return modelFactory_; }

    private:
        void subscribe_();
        void unsubscribe_();
        void handleScanFinished_(const ScanFinished& evt);
        void handlePreviewRequested_(const PreviewRequested& evt);

    private:
        rlge::Runtime& runtime_;
        PluginLocator locator_;
        DbpfIndexService indexService_;
        DbpfReaderCache readerCache_;
        Rul0Repository rul0Repo_;
        ModelFactory modelFactory_;

        std::optional<Rul0LoadResult> loadedPieces_;

        rlge::EventBus::SubscriptionId scanFinishedSub_{0};
        rlge::EventBus::SubscriptionId previewSub_{0};
    };
} // namespace viewer
