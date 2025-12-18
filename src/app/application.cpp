#include "application.hpp"

#include <filesystem>

#include "../ui/scenes/loading_scene.hpp"
#include "../ui/scenes/puzzle_pieces_scene.hpp"
#include "../ui/scenes/puzzle_piece_preview_scene.hpp"

namespace viewer {

    PuzzlePieceApplication::PuzzlePieceApplication(rlge::Runtime& runtime, Configuration& config)
        : runtime_(runtime)
        , locator_(config)
        , indexService_(locator_, runtime)
        , readerCache_(8)
        , rul0Repo_(readerCache_) {
        subscribe_();
    }

    PuzzlePieceApplication::~PuzzlePieceApplication() {
        unsubscribe_();
        indexService_.shutdown();
    }

    void PuzzlePieceApplication::start() {
        if (indexService_.isRunning()) {
            return;
        }
        indexService_.start();
        runtime_.pushScene<LoadingScene>(this);
    }

    void PuzzlePieceApplication::subscribe_() {
        scanFinishedSub_ = runtime_.services().gameEvents().subscribe<ScanFinished>(
            [this](const ScanFinished& evt) { handleScanFinished_(evt); });
        previewSub_ = runtime_.services().gameEvents().subscribe<PreviewRequested>(
            [this](const PreviewRequested& evt) { handlePreviewRequested_(evt); });
    }

    void PuzzlePieceApplication::unsubscribe_() {
        if (scanFinishedSub_ != 0) {
            runtime_.services().gameEvents().unsubscribe<ScanFinished>(scanFinishedSub_);
            scanFinishedSub_ = 0;
        }
        if (previewSub_ != 0) {
            runtime_.services().gameEvents().unsubscribe<PreviewRequested>(previewSub_);
            previewSub_ = 0;
        }
    }

    void PuzzlePieceApplication::handleScanFinished_(const ScanFinished&) {
        loadedPieces_ = rul0Repo_.loadLatest(indexService_.tgiIndex());
        runtime_.clearScenes();
        runtime_.pushScene<PuzzlePiecesScene>(this);
    }

    void PuzzlePieceApplication::handlePreviewRequested_(const PreviewRequested& evt) {
        runtime_.pushScene<PuzzlePiecePreviewScene>(this, evt.piece, evt.sourceFile);
    }
} // namespace viewer
