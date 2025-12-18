#pragma once

#include <filesystem>
#include <string>

#include "../domain/piece.hpp"

namespace viewer {
    struct ScanProgress {
        size_t totalFiles = 0;
        size_t processedFiles = 0;
        size_t entriesIndexed = 0;
        size_t errorCount = 0;
        std::string currentFile;
        bool done = false;
    };

    struct ScanFinished {
        size_t totalFiles = 0;
        size_t entriesIndexed = 0;
        size_t errorCount = 0;
    };

    struct PreviewRequested {
        std::filesystem::path sourceFile;
        PieceView piece;
    };
} // namespace viewer
