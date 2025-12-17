#pragma once

#include "events.hpp"
#include "plugin_folder_scanner.hpp"
#include "runtime.hpp"

namespace viewer {

class PuzzlePieceApplication {
public:
    explicit PuzzlePieceApplication(rlge::Runtime& r);
    ~PuzzlePieceApplication();

    void start();

    [[nodiscard]] LoadProgress snapshot() const;
    [[nodiscard]] const std::unordered_map<DBPF::Tgi, std::vector<std::filesystem::path>, DBPF::TgiHash>& tgiIndex() const { return pluginScanner_.tgiIndex(); }
    [[nodiscard]] const std::unordered_map<uint64_t, std::vector<DBPF::Tgi>>& typeInstanceIndex() const { return pluginScanner_.typeInstanceIndex(); }
    [[nodiscard]] const std::vector<std::filesystem::path>& files() const { return pluginScanner_.files(); }

private:
    void subscribeToEvents_();
    void unsubscribeFromEvents_();
    void unsubscribeLoadingEvent_();

    void handleLoadingComplete_(const LoadingComplete& evt);
    void handleViewPiece3D_(const ViewPiece3D& evt);
    void dumpIndexToFile_() const;

private:
    rlge::Runtime& runtime_;
    PluginFolderScanner pluginScanner_;

    rlge::EventBus::SubscriptionId loadingCompleteSubscription_{0};
    rlge::EventBus::SubscriptionId viewPieceSubscription_{0};
};

} // namespace viewer
