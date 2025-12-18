#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "DBPFReader.h"
#include "RUL0.h"
#include "../domain/piece.hpp"
#include "../services/dbpf_reader_cache.hpp"

namespace viewer {
    struct Rul0LoadResult {
        std::filesystem::path sourceFile;
        std::vector<PuzzlePieceEntry> pieces;
        std::vector<std::string> errors;
    };

    class Rul0Repository {
    public:
        explicit Rul0Repository(DbpfReaderCache& cache);

        std::optional<Rul0LoadResult> loadLatest(
            const std::unordered_map<DBPF::Tgi, std::vector<std::filesystem::path>, DBPF::TgiHash>& tgiIndex) const;

    private:
        static std::vector<PuzzlePieceEntry> buildViews_(const RUL0::Record& data, const std::filesystem::path& source);
        static std::string describeParseError_(int resultCode);

    private:
        DbpfReaderCache& readerCache_;
    };
} // namespace viewer
