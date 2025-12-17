#pragma once

#include <filesystem>

#include "rul0_utils.hpp"

struct LoadingComplete {
    size_t numEntries;
    size_t numErrors;
    size_t numFiles;
};

struct ViewPiece3D {
    std::filesystem::path sourceFile;
    viewer::PieceView piece;
};
