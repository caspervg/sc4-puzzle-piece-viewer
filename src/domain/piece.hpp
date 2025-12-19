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

    struct LayoutSampleView {
        char cell = RUL0::kEmptyLayoutCell;
        char cons = RUL0::kEmptyLayoutCell;
        bool hasCell = false;
        bool hasCons = false;
        int checkTypeIndex = -1;
    };

    struct PieceView {
        uint32_t id = 0;
        std::string shortDescription;
        std::string fullDetail;
        std::vector<std::string> cellLayout;
        std::vector<std::string> consLayout;
        uint32_t copyFrom = 0;
        RUL0::TransformSpec requestedTransform{};
        RUL0::TransformSpec appliedTransform{};
        size_t layoutRows = 0;
        size_t layoutCols = 0;
        std::vector<CheckTypeView> checkTypes;
        std::vector<LayoutSampleView> layoutSamples;
        uint32_t autoTileBase = 0xFFFFFFFF;
        bool originFound = false;
        size_t originRow = 0;
        size_t originCol = 0;
    };

    struct PuzzlePieceEntry {
        std::filesystem::path sourceFile;
        PieceView view;
    };
} // namespace viewer
