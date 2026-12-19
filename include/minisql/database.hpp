#pragma once
#include <cstdint>
#include <map>
#include "index.hpp"
#include <optional>
#include <mutex>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace minisql {
using Value = std::variant<std::int64_t, std::string>;
using Row = std::vector<Value>;
enum class Type { Integer, Text };
struct Column {
    std::string name;
    Type type;
};
using Schema = std::vector<Column>;

class Table {
public:
    explicit Table(Schema schema);
    void validate(const Row& row) const;
    void insert(Row row);
    const Schema& schema() const { return schema_; }
    const std::vector<Row>& rows() const { return rows_; }
private:
    Schema schema_;
    std::vector<Row> rows_;
};

class Database {
public:
    explicit Database(std::string file = {});
    void save() const;
    bool active() const { return before_.has_value(); }
    // Returns the selected table, or nullptr for a successful write.
    const Table* execute(std::string_view statement);
private:
    struct Snapshot {
        std::map<std::string,Table> tables;
        std::map<std::string,std::string> keys;
    };
    std::optional<Snapshot> before_;
    void checkpoint() const;
    std::string path_;
    std::map<std::string,std::string> keys_;
    std::map<std::string,Index> indexes_;
    void rebuild();
    std::optional<Table> result_;
    std::map<std::string, Table> tables_;
};

class SerializedDatabase {
    Database db;
    std::mutex lock;
public:
    explicit SerializedDatabase(std::string path = {}) : db(path) {}
    std::vector<Table> transaction(const std::vector<std::string>& statements);
};
}
