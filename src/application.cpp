#include "application.hpp"

#include <print>

#include "events.hpp"
#include "scenes/loading_scene.hpp"
#include "scenes/puzzle_pieces_scene.hpp"
#include "scenes/puzzle_piece_preview_scene.hpp"

namespace viewer {
    namespace {
        const std::filesystem::path kDefaultPluginsDir = R"(C:\Users\caspe\Documents\SimCity 4Real\Plugins)";
    }

    PuzzlePieceApplication::PuzzlePieceApplication(rlge::Runtime& r)
        : runtime_(r)
          , pluginScanner_(kDefaultPluginsDir) {
        subscribeToEvents_();
    }

    PuzzlePieceApplication::~PuzzlePieceApplication() {
        unsubscribeFromEvents_();
        pluginScanner_.shutdown();
    }

    void PuzzlePieceApplication::start() {
        if (pluginScanner_.isRunning()) {
            return;
        }
        pluginScanner_.start();
        runtime_.pushScene<LoadingScene>(this);
    }

    LoadProgress PuzzlePieceApplication::snapshot() const {
        return pluginScanner_.snapshot();
    }

    void PuzzlePieceApplication::subscribeToEvents_() {
        loadingCompleteSubscription_ = runtime_.services().gameEvents().subscribe<LoadingComplete>(
            [this](const LoadingComplete& evt) { handleLoadingComplete_(evt); }
        );
        viewPieceSubscription_ = runtime_.services().gameEvents().subscribe<ViewPiece3D>(
            [this](const ViewPiece3D& evt) {
                handleViewPiece3D_(evt);
            }
        );
    }

    void PuzzlePieceApplication::unsubscribeFromEvents_() {
        unsubscribeLoadingEvent_();
        if (viewPieceSubscription_ != 0) {
            runtime_.services().gameEvents().unsubscribe<ViewPiece3D>(viewPieceSubscription_);
            viewPieceSubscription_ = 0;
        }
    }

    void PuzzlePieceApplication::unsubscribeLoadingEvent_() {
        if (loadingCompleteSubscription_ != 0) {
            runtime_.services().gameEvents().unsubscribe<LoadingComplete>(loadingCompleteSubscription_);
            loadingCompleteSubscription_ = 0;
        }
    }
    void PuzzlePieceApplication::handleLoadingComplete_(const LoadingComplete& evt) {
        std::println("Loading complete: {} (E: {}) (F: {})", evt.numEntries, evt.numErrors, evt.numFiles);
        unsubscribeLoadingEvent_();
        runtime_.clearScenes();
        runtime_.pushScene<PuzzlePiecesScene>(this);
    }

    void PuzzlePieceApplication::handleViewPiece3D_(const ViewPiece3D& evt) {
        runtime_.pushScene<PuzzlePiecePreviewScene>(this, evt.piece, evt.sourceFile);
    }
} // namespace viewer
