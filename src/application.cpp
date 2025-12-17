#include "application.hpp"

#include <fstream>
#include <print>

#include "events.hpp"
#include "scenes/loading_scene.hpp"
#include "scenes/puzzle_pieces_scene.hpp"
#include "scenes/puzzle_piece_preview_scene.hpp"

namespace viewer {
    namespace {
        const std::filesystem::path kDefaultGameDir = R"(C:\Program Files (x86)\SimCity 4 Deluxe Edition)";
        const std::filesystem::path kDefaultUserPluginsDir = R"(C:\Users\caspe\Documents\SimCity 4Real\Plugins)";
    }

    PuzzlePieceApplication::PuzzlePieceApplication(rlge::Runtime& r)
        : runtime_(r)
        , pluginScanner_(kDefaultGameDir, kDefaultUserPluginsDir) {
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
        dumpIndexToFile_();
        unsubscribeLoadingEvent_();
        runtime_.clearScenes();
        runtime_.pushScene<PuzzlePiecesScene>(this);
    }

    void PuzzlePieceApplication::handleViewPiece3D_(const ViewPiece3D& evt) {
        runtime_.pushScene<PuzzlePiecePreviewScene>(this, evt.piece, evt.sourceFile);
    }

    void PuzzlePieceApplication::dumpIndexToFile_() const {
        return;

        const auto& index = pluginScanner_.tgiIndex();
        const auto dumpPath = std::filesystem::current_path() / "tgi_index_dump.txt";
        std::ofstream out(dumpPath);
        if (!out.is_open()) {
            std::println("Failed to open TGI dump file at {}", dumpPath.string());
            return;
        }
        out << "TGI index dump (" << index.size() << " entries):\n";
        for (const auto& [tgi, files] : index) {
            out << "  " << std::format("{:08X}:{:08X}:{:08X}", tgi.type, tgi.group, tgi.instance) << " ->";
            for (const auto& path : files) {
                out << " " << path.string();
            }
            out << "\n";
        }

        const auto& fast = pluginScanner_.typeInstanceIndex();
        out << "\nType/Instance index (" << fast.size() << " keys):\n";
        for (const auto& [key, tgilist] : fast) {
            const uint32_t type = static_cast<uint32_t>(key >> 32);
            const uint32_t inst = static_cast<uint32_t>(key & 0xFFFFFFFFu);
            out << "  " << std::format("{:08X}:*:{:08X} ->", type, inst);
            for (const auto& t : tgilist) {
                out << " " << std::format("{:08X}:{:08X}:{:08X}", t.type, t.group, t.instance);
            }
            out << "\n";
        }
        std::println("Wrote TGI index dump to {}", dumpPath.string());
    }
} // namespace viewer
