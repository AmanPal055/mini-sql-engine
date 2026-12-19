#include "minisql/database.hpp"
#include "minisql/pages.hpp"
#include <bit>
#include <filesystem>
#include <stdexcept>

namespace minisql {
namespace {
using namespace std;
struct Record {
    string data;
    size_t pos = 0;
    void number(uint64_t n) {
        for (int i=0; i<8; ++i) data += char(n>>(8*i));
    }
    void text(const string& s) { number(s.size()); data += s; }
    uint64_t read() {
        uint64_t n = 0;
        for (int i=0; i<8; ++i) n |= uint64_t((unsigned char)data.at(pos++))<<(8*i);
        return n;
    }
    string text() {
        auto len = read();
        if (len>data.size()-pos) throw runtime_error("invalid field length");
        auto s = data.substr(pos,static_cast<size_t>(len));
        pos += static_cast<size_t>(len);
        return s;
    }
    void finish() const {
        if (pos!=data.size()) throw runtime_error("extra bytes");
    }
};
}
void Database::save() const {
    if (active()) throw invalid_argument("transaction open");
    checkpoint();
}
void Database::checkpoint() const {
    if (path_.empty()) return;
    auto tmp = path_+".tmp";
    {
        Pool pool(tmp,3,true);
        unsigned id = 0;
        auto page = pool.pin(id,true);
        auto emit = [&](const Record& record) {
            if (!page->append(record.data)) {
                page = pool.pin(++id,true);
                if (!page->append(record.data)) throw invalid_argument("record exceeds page");
            }
        };
        Record header;
        header.number(tables_.size());
        emit(header);
        for (auto& [name,t] : tables_) {
            Record catalog;
            catalog.text(name);
            catalog.text(keys_.contains(name) ? keys_.at(name) : "");
            catalog.number(t.schema().size());
            for (auto& c : t.schema()) {
                catalog.text(c.name);
                catalog.number(c.type==Type::Text);
            }
            catalog.number(t.rows().size());
            emit(catalog);
            for (auto& row : t.rows()) {
                Record r;
                for (auto& v : row) {
                    if (v.index()) r.text(get<1>(v));
                    else r.number(bit_cast<uint64_t>(get<0>(v)));
                }
                emit(r);
            }
        }
        pool.flush();
    }
    filesystem::rename(tmp,path_+".wal");
    // Publication is the commit point. Failed installation leaves redo for reopen.
    error_code deferred;
    filesystem::rename(path_+".wal",path_,deferred);
}
Database::Database(string path) : path_(std::move(path)) {
    if (path_.empty()) return;
    bool redo = filesystem::exists(path_+".wal");
    string source = redo ? path_+".wal" : path_;
    if (!filesystem::exists(source)) return;
    auto bytes = filesystem::file_size(source);
    if (!bytes || bytes%4096) throw runtime_error("truncated database");
    {
        Pool pool(source,3,false);
        RecordId rid{};
        auto page = pool.pin(0);
        auto next = [&] {
            if (rid.slot==page->get(12)) {
                page = pool.pin(++rid.page);
                rid.slot = 0;
            }
            return Record{page->record(rid.slot++)};
        };
        auto header = next();
        auto count = header.read();
        header.finish();
        while (count--) {
            auto catalog = next();
            auto name = catalog.text();
            auto key = catalog.text();
            Schema schema;
            auto width = catalog.read();
            while (width--) {
                auto field = catalog.text();
                auto type = catalog.read();
                if (type>1) throw runtime_error("bad type");
                schema.push_back({field,type ? Type::Text : Type::Integer});
            }
            Table t(schema);
            auto rows = catalog.read();
            catalog.finish();
            while (rows--) {
                auto record = next();
                Row row;
                for (auto& c : schema) {
                    if (c.type==Type::Text) row.emplace_back(record.text());
                    else row.emplace_back(bit_cast<int64_t>(record.read()));
                }
                record.finish();
                t.insert(std::move(row));
            }
            if (!tables_.emplace(name,std::move(t)).second) throw runtime_error("duplicate table");
            if (!key.empty()) keys_[name]=key;
        }
        if (rid.slot!=page->get(12) || bytes/4096!=rid.page+1) throw runtime_error("extra records");
    }
    rebuild();
    if (redo) filesystem::rename(source,path_);
}
}
