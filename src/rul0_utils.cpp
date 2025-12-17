#include "rul0_utils.hpp"

#include <algorithm>
#include <format>
#include <string>
#include <utility>

#include "ini.h"

namespace viewer {

std::vector<PieceView> BuildPieceViews(const RUL0::Record& data) {
    std::vector<PieceView> views;
    views.reserve(data.puzzlePieces.size());

    for (const auto& [id, piece] : data.puzzlePieces) {
        PieceView view;
        view.id = id;
        if (!piece.effect.name.empty()) {
            view.shortDescription = std::format("0x{:08X} - {}", id, piece.effect.name);
        }
        else {
            view.shortDescription = std::format("0x{:08X}", id);
        }
        view.fullDetail = piece.ToString();
        view.cellLayout = piece.cellLayout;
        view.autoTileBase = piece.autoTileBase;

        view.checkTypes.reserve(piece.checkTypes.size());
        for (const auto& check : piece.checkTypes) {
            CheckTypeView checkView;
            checkView.symbol = check.symbol;
            checkView.networks.reserve(check.networks.size());
            for (const auto& network : check.networks) {
                checkView.networks.push_back(CheckTypeNetworkView{
                    .networkType = network.networkType,
                    .ruleFlagByte = network.ruleFlagByte,
                    .hexMask = network.hexMask,
                    .optional = network.optional,
                    .check = network.check
                });
            }
            view.checkTypes.push_back(std::move(checkView));
        }
        views.push_back(std::move(view));
    }

    std::sort(views.begin(), views.end(), [](const PieceView& a, const PieceView& b) {
        return a.id < b.id;
    });

    return views;
}

std::string DescribeParseError(int resultCode) {
    switch (resultCode) {
    case -1:
        return "failed to open the file";
    case -2:
        return "parsing error occurred";
    default:
        return "unknown error";
    }
}

bool TryLoadData(std::string_view filePath, RUL0::Record& data, std::string& errorMessage) {
    const int result = ini_parse(std::string(filePath).c_str(), RUL0::IniHandler, &data);
    if (result < 0) {
        errorMessage = DescribeParseError(result);
        return false;
    }

    RUL0::BuildNavigationIndices(data);
    return true;
}

} // namespace viewer
