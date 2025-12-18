#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "DBPFReader.h"
#include "ExemplarStructures.h"
#include "piece.hpp"
#include "../services/dbpf_reader_cache.hpp"

namespace viewer {

class PieceModelResolver {
public:
    PieceModelResolver(const std::unordered_map<DBPF::Tgi, std::vector<std::filesystem::path>, DBPF::TgiHash>& tgiIndex,
                       const std::unordered_map<uint64_t, std::vector<DBPF::Tgi>>& typeInstanceIndex,
                       DbpfReaderCache& readers);

    std::optional<DBPF::Tgi> resolveModel(const PieceView& piece,
                                          size_t row,
                                          size_t col,
                                          std::vector<std::string>& warnings) const;

private:
    const std::unordered_map<DBPF::Tgi, std::vector<std::filesystem::path>, DBPF::TgiHash>& tgiIndex_;
    const std::unordered_map<uint64_t, std::vector<DBPF::Tgi>>& typeInstanceIndex_;
    DbpfReaderCache& readers_;
};

} // namespace viewer
