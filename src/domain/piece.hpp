#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "RUL0.h"

namespace viewer {
    struct CheckTypeNetworkView {
        RUL0::NetworkType networkType = RUL0::NetworkType::NONE;
        uint32_t ruleFlagByte = 0xFFFFFFFF;
        uint32_t hexMask = 0xFFFFFFFF;
        bool optional = false;
        bool check = false;
    };

    struct CheckTypeView {
        char symbol = ' ';
        std::vector<CheckTypeNetworkView> networks;
    };

    struct PieceView {
        uint32_t id = 0;
        std::string shortDescription;
        std::string fullDetail;
        std::vector<std::string> cellLayout;
        std::vector<CheckTypeView> checkTypes;
        uint32_t autoTileBase = 0xFFFFFFFF;
    };

    struct PuzzlePieceEntry {
        std::filesystem::path sourceFile;
        PieceView view;
    };
} // namespace viewer
