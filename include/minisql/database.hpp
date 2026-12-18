#pragma once
#include <cstdint>
#include <map>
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
    void insert(Row row);
    const Schema& schema() const { return schema_; }
    const std::vector<Row>& rows() const { return rows_; }
private:
    Schema schema_;
    std::vector<Row> rows_;
};

class Database {
public:
    // Returns the selected table, or nullptr for a successful write.
    const Table* execute(std::string_view statement);
private:
    std::map<std::string, Table> tables_;
};
}
