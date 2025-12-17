#pragma once

#include <map>
#include <string_view>
#include <tuple>
#include <vector>

#include "DBPFReader.h"

namespace viewer {

using FamKey = std::tuple<uint32_t, uint32_t, uint32_t, uint8_t>;

struct ModelCatalog {
    std::vector<const DBPF::IndexEntry*> entries{};
    std::vector<const DBPF::IndexEntry*> baseEntries{};
    std::map<FamKey, size_t> familyCounts{};

    bool Reload(DBPF::Reader& reader, std::string_view dbpfPath);
};

} // namespace viewer
