#include "minisql/pages.hpp"
#include <algorithm>
#include <stdexcept>

namespace minisql {
using namespace std;
unsigned Page::get(unsigned off) const {
    unsigned value = 0;
    for (unsigned i=0; i<4; ++i) value |= unsigned((unsigned char)bytes.at(off+i)) << (8*i);
    return value;
}
void Page::put(unsigned off, unsigned value) {
    for (unsigned i=0; i<4; ++i) bytes.at(off+i) = char(value >> (8*i));
    dirty = true;
}
unsigned Page::checksum() const {
    unsigned hash = 2166136261u;
    for (size_t i=4; i<bytes.size(); ++i) hash = (hash ^ (unsigned char)bytes[i])*16777619u;
    return hash;
}
// Header: checksum, format, page number, slot count. Directory holds descending start offsets.
bool Page::append(const string& data) {
    unsigned count = get(12);
    unsigned end = count ? get(12+count*4) : 4096;
    if (end < 20+count*4 || data.size()>end-(20+count*4)) return false;
    auto start = end-static_cast<unsigned>(data.size());
    copy(data.begin(),data.end(),bytes.begin()+start);
    put(16+count*4,start);
    put(12,count+1);
    return true;
}
string Page::record(unsigned slot) const {
    auto count = get(12);
    if (count>1020 || slot>=count) throw runtime_error("bad slot");
    auto end = slot ? get(12+slot*4) : 4096;
    auto start = get(16+slot*4);
    if (start<16+count*4 || start>=end || end>4096) throw runtime_error("bad offsets");
    return string(bytes.data()+start,end-start);
}
Pool::Pool(const string& path, size_t count, bool create)
    : capacity(count), file(path,ios::binary | ios::in | (create ? ios::out|ios::trunc : ios::openmode{})) {
    if (!file || !count) throw runtime_error("cannot open page file");
    file.exceptions(ios::badbit|ios::failbit);
}
void Pool::write(unsigned id, Page& p) {
    if (!p.dirty) return;
    p.put(0,p.checksum());
    file.seekp(streamoff(id)*4096);
    file.write(p.bytes.data(),4096);
    p.dirty = false;
}
void Pool::flush() {
    for (auto& [id,f] : frames) write(id,*f.page);
    file.flush();
}
shared_ptr<Page> Pool::pin(unsigned id, bool fresh) {
    if (frames.contains(id)) {
        auto& f = frames.at(id);
        f.last = ++clock;
        return f.page;
    }
    if (frames.size()==capacity) {
        auto victim = frames.end();
        for (auto it=frames.begin(); it!=frames.end(); ++it)
            if (it->second.page.use_count()==1 &&
                (victim==frames.end() || it->second.last<victim->second.last)) victim=it;
        if (victim==frames.end()) throw runtime_error("all pages pinned");
        write(victim->first,*victim->second.page);
        frames.erase(victim);
    }
    auto p = make_shared<Page>();
    if (fresh) {
        p->put(4,0x314c5153);
        p->put(8,id);
    } else {
        file.seekg(streamoff(id)*4096);
        file.read(p->bytes.data(),4096);
        if (p->get(0)!=p->checksum() || p->get(4)!=0x314c5153 || p->get(8)!=id ||
            p->get(12)>1020) throw runtime_error("invalid database page");
    }
    frames.emplace(id,Frame{p,++clock});
    return p;
}
}
