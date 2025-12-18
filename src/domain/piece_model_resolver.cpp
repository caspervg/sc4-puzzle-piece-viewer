#include "piece_model_resolver.hpp"

#include <format>
#include <optional>
#include <ranges>
#include <utility>

namespace viewer {
    PieceModelResolver::PieceModelResolver(
        const std::unordered_map<DBPF::Tgi, std::vector<std::filesystem::path>, DBPF::TgiHash>& tgiIndex,
        const std::unordered_map<uint64_t, std::vector<DBPF::Tgi>>& typeInstanceIndex,
        DbpfReaderCache& readers)
        : tgiIndex_(tgiIndex)
          , typeInstanceIndex_(typeInstanceIndex)
          , readers_(readers) {}

    std::optional<DBPF::Tgi> PieceModelResolver::resolveModel(const PieceView& piece,
                                                              const size_t row,
                                                              const size_t col,
                                                              std::vector<std::string>& warnings) const {
        if (piece.autoTileBase == 0xFFFFFFFF) {
            warnings.push_back("AutoTileBase missing; cannot resolve tile models.");
            return std::nullopt;
        }

        const uint32_t instance = piece.autoTileBase +
            static_cast<uint32_t>(col) * 0x100u +
            static_cast<uint32_t>(row) * 0x10u;
        constexpr auto exemplarType = 0x6534284Au;
        const uint64_t fastKey = (static_cast<uint64_t>(exemplarType) << 32u) | static_cast<uint64_t>(instance);

        const auto fastIt = typeInstanceIndex_.find(fastKey);
        if (fastIt == typeInstanceIndex_.end()) {
            return std::nullopt;
        }

        const auto& candidates = fastIt->second;
        for (const auto& matchedTgi : candidates) {
            if (matchedTgi.group == 0x89ac5643u) {
                continue;
            }

            auto mapIt = tgiIndex_.find(matchedTgi);
            if (mapIt == tgiIndex_.end()) {
                continue;
            }

            for (const auto& path : mapIt->second) {
                DBPF::Reader* reader = readers_.get(path);
                if (!reader) {
                    continue;
                }

                auto exemplar = reader->LoadExemplar(matchedTgi);
                if (!exemplar.has_value()) {
                    warnings.push_back(
                        std::format("Failed exemplar 0x{:08X} in {}", matchedTgi.instance, path.string()));
                    continue;
                }

                if (const Exemplar::Property* rkt0 = exemplar->FindProperty(0x27812820u)) {
                    if (rkt0->isList && rkt0->type == Exemplar::ValueType::UInt32 && rkt0->values.size() >= 3) {
                        uint32_t vals[3]{};
                        auto ok = true;
                        for (size_t i = 0; i < 3; ++i) {
                            if (const auto val = std::get_if<uint32_t>(&rkt0->values[i])) {
                                vals[i] = *val;
                            }
                            else {
                                ok = false;
                                break;
                            }
                        }
                        if (ok) {
                            return DBPF::Tgi{vals[0], vals[1], vals[2]};
                        }
                        warnings.push_back(std::format("Exemplar 0x{:08X} has malformed RKT0", instance));
                    }
                }

                if (const Exemplar::Property* rkt3 = exemplar->FindProperty(0x27812823u)) {
                    if (rkt3->isList && rkt3->type == Exemplar::ValueType::UInt32 && rkt3->values.size() > 6) {
                        const auto* t = std::get_if<uint32_t>(&rkt3->values[0]);
                        const auto* g = std::get_if<uint32_t>(&rkt3->values[1]);
                        const auto* i6 = std::get_if<uint32_t>(&rkt3->values[6]);
                        if (t && g && i6) {
                            return DBPF::Tgi{*t, *g, *i6};
                        }
                        warnings.push_back(std::format("Exemplar 0x{:08X} 0x{:08X} has malformed RKT3",
                                                       matchedTgi.group,
                                                       instance));
                    }
                }

                warnings.push_back(std::format("Exemplar 0x{:08X} 0x{:08X} missing RKT0/RKT3", matchedTgi.group,
                                               instance));
            }
        }

        warnings.push_back(std::format("Could not resolve S3D for tile ({}, {})", row, col));
        return std::nullopt;
    }
} // namespace viewer
