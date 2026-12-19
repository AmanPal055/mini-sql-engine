#pragma once
#include <array>
#include <fstream>
#include <memory>
#include <map>
#include <cstdint>
#include <string>

namespace minisql {
struct RecordId {
    std::uint32_t page, slot;
};
struct Page {
    std::array<char,4096> bytes{};
    bool dirty = false;
    unsigned get(unsigned offset) const;
    void put(unsigned offset, unsigned value);
    bool append(const std::string& record);
    std::string record(unsigned slot) const;
    unsigned checksum() const;
};
class Pool {
    struct Frame { std::shared_ptr<Page> page; std::uint64_t last; };
    std::map<unsigned,Frame> frames;
    std::uint64_t clock = 0;
    std::size_t capacity;
    std::fstream file;
    void write(unsigned id, Page& page);
public:
    // A shared handle pins a frame. Release all handles before closing the pool.
    Pool(const std::string& path, std::size_t count, bool create);
    std::shared_ptr<Page> pin(unsigned id, bool fresh=false);
    void flush();
};
}
