#pragma once

#include <filesystem>
#include <list>
#include <memory>
#include <unordered_map>

#include "DBPFReader.h"

namespace viewer {
    class DbpfReaderCache {
    public:
        explicit DbpfReaderCache(size_t capacity = 8);
        DBPF::Reader* get(const std::filesystem::path& path);

    private:
        void touch_(const std::filesystem::path& path);
        void evictIfNeeded_();

    private:
        size_t capacity_;
        std::unordered_map<std::filesystem::path, std::unique_ptr<DBPF::Reader>> readers_;
        std::list<std::filesystem::path> lru_;
    };
} // namespace viewer
