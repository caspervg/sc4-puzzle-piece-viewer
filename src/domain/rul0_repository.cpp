#include "rul0_repository.hpp"

#include <algorithm>
#include <format>
#include <ranges>
#include <string>
#include <utility>

namespace viewer {
    Rul0Repository::Rul0Repository(DbpfReaderCache& cache)
        : readerCache_(cache) {}

    std::optional<Rul0LoadResult> Rul0Repository::loadLatest(
        const std::unordered_map<DBPF::Tgi, std::vector<std::filesystem::path>, DBPF::TgiHash>& tgiIndex) const {
        const auto it = tgiIndex.find(DBPF::kRul0Tgi);
        if (it == tgiIndex.end() || it->second.empty()) {
            return std::nullopt;
        }

        // Use the last (latest in load order)
        const auto& path = it->second.back();
        DBPF::Reader* reader = readerCache_.get(path);
        if (!reader) {
            Rul0LoadResult res;
            res.sourceFile = path;
            res.errors.push_back(std::format("Failed to load DBPF file: {}", path.string()));
            return res;
        }

        auto record = reader->LoadRUL0();
        Rul0LoadResult result;
        result.sourceFile = path;
        if (!record.has_value()) {
            result.errors.push_back(
                std::format("Failed to parse RUL0 in {}: {}", path.string(), record.error().message));
            return result;
        }

        result.pieces = buildViews_(*record, path);
        return result;
    }

    std::vector<PuzzlePieceEntry> Rul0Repository::buildViews_(const RUL0::Record& data,
                                                              const std::filesystem::path& source) {
        std::vector<PuzzlePieceEntry> views;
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
            view.cellLayout = piece.NormalizedCellLayout();
            view.consLayout = piece.NormalizedConsLayout();
            view.copyFrom = piece.copyFrom;
            view.requestedTransform = piece.requestedTransform;
            view.appliedTransform = piece.appliedTransform;
            view.layoutRows = view.cellLayout.size();
            view.layoutCols = view.layoutRows > 0 ? view.cellLayout.front().size() : 0;
            view.autoTileBase = piece.autoTileBase;

            const auto isMandatoryCheckType = [](const CheckTypeView& check) {
                return std::ranges::any_of(check.networks, [](const CheckTypeNetworkView& net) {
                    return !net.optional && !net.check;
                });
            };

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

            if (view.layoutRows > 0 && view.layoutCols > 0) {
                view.layoutSamples.reserve(view.layoutRows * view.layoutCols);
                size_t minRow = view.layoutRows;
                size_t minCol = view.layoutCols;
                for (size_t row = 0; row < view.layoutRows; ++row) {
                    for (size_t col = 0; col < view.layoutCols; ++col) {
                        const auto sample = piece.SampleLayout(row, col);
                        int checkTypeIndex = -1;
                        if (sample.checkType && !piece.checkTypes.empty()) {
                            checkTypeIndex = static_cast<int>(sample.checkType - piece.checkTypes.data());
                        }
                        view.layoutSamples.push_back(LayoutSampleView{
                            .cell = sample.cell,
                            .cons = sample.cons,
                            .hasCell = sample.hasCell,
                            .hasCons = sample.hasCons,
                            .checkTypeIndex = checkTypeIndex
                        });

                        if (checkTypeIndex >= 0 &&
                            static_cast<size_t>(checkTypeIndex) < view.checkTypes.size()) {
                            const auto& checkView = view.checkTypes[static_cast<size_t>(checkTypeIndex)];
                            if (isMandatoryCheckType(checkView)) {
                                view.originFound = true;
                                minRow = std::min(minRow, row);
                                minCol = std::min(minCol, col);
                            }
                        }
                    }
                }
                if (view.originFound) {
                    view.originRow = minRow;
                    view.originCol = minCol;
                }
            }
            views.push_back(PuzzlePieceEntry{
                .sourceFile = source,
                .view = std::move(view)
            });
        }

        std::ranges::sort(views, [](const PuzzlePieceEntry& a, const PuzzlePieceEntry& b) {
            if (a.view.id == b.view.id) {
                return a.sourceFile < b.sourceFile;
            }
            return a.view.id < b.view.id;
        });

        return views;
    }

    std::string Rul0Repository::describeParseError_(const int resultCode) {
        switch (resultCode) {
        case -1:
            return "failed to open the file";
        case -2:
            return "parsing error occurred";
        default:
            return "unknown error";
        }
    }
} // namespace viewer
