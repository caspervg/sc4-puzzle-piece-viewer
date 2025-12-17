#include "model_catalog.hpp"

#include <stdexcept>
#include <string>

namespace viewer {

bool ModelCatalog::Reload(DBPF::Reader& reader, std::string_view dbpfPath) {
    entries.clear();
    baseEntries.clear();
    familyCounts.clear();

    if (!reader.LoadFile(std::string(dbpfPath).c_str())) {
        throw std::runtime_error("Failed to load DBPF file");
    }

    entries = reader.FindEntries("S3D");
    // Build base entries: rotation nibble == 0, minimal zoom byte per family.
    // Family key: (type, group, instance_high16, instance_low4)
    struct FamVal {
        const DBPF::IndexEntry* entry;
        uint32_t zoomByte;
    };
    std::map<FamKey, FamVal> bases;
    for (const auto* e : entries) {
        const uint32_t inst = e->tgi.instance;
        // Only consider rotation 0 variants
        if ((inst & 0xF0u) != 0u)
            continue;
        const FamKey key{
            e->tgi.type,
            e->tgi.group,
            inst & 0xFFFF0000u,
            static_cast<uint8_t>(inst & 0x0Fu)
        };
        const uint32_t zoomByte = inst & 0x0000FF00u;
        auto it = bases.find(key);
        if (it == bases.end() || zoomByte < it->second.zoomByte) {
            bases[key] = FamVal{e, zoomByte};
        }
        // Track full family size (all entries sharing key but any rot/zoom)
        // Count all matching entries irrespective of rot/zoom
        familyCounts[key]++;
    }
    baseEntries.reserve(bases.size());
    for (const auto& kv : bases) {
        baseEntries.push_back(kv.second.entry);
    }
    return true;
}

} // namespace viewer
