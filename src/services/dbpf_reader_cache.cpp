#include "dbpf_reader_cache.hpp"

#include <utility>

namespace viewer {
    DbpfReaderCache::DbpfReaderCache(const size_t capacity)
        : capacity_(capacity) {}

    DBPF::Reader* DbpfReaderCache::get(const std::filesystem::path& path) {
        if (const auto it = readers_.find(path); it != readers_.end()) {
            touch_(path);
            return it->second.get();
        }

        auto reader = std::make_unique<DBPF::Reader>();
        if (!reader->LoadFile(path)) {
            return nullptr;
        }

        auto* ptr = reader.get();
        readers_.emplace(path, std::move(reader));
        touch_(path);
        evictIfNeeded_();
        return ptr;
    }

    void DbpfReaderCache::touch_(const std::filesystem::path& path) {
        lru_.remove(path);
        lru_.push_front(path);
    }

    void DbpfReaderCache::evictIfNeeded_() {
        while (readers_.size() > capacity_ && !lru_.empty()) {
            const auto victim = lru_.back();
            lru_.pop_back();
            readers_.erase(victim);
        }
    }
} // namespace viewer
