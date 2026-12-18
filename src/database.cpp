#include "minisql/database.hpp"
#include <set>
#include <stdexcept>
#include <utility>

namespace minisql {
Table::Table(Schema schema) : schema_(std::move(schema)) {
    if (schema_.empty()) throw std::invalid_argument("empty schema");
    std::set<std::string> names;
    for (const auto& column : schema_) {
        if (column.name.empty() || !names.insert(column.name).second)
            throw std::invalid_argument("empty or duplicate column");
    }
}

void Table::insert(Row row) {
    if (row.size() != schema_.size()) throw std::invalid_argument("wrong value count");
    for (std::size_t i = 0; i < row.size(); ++i) {
        bool integer = std::holds_alternative<std::int64_t>(row[i]);
        if (integer != (schema_[i].type == Type::Integer))
            throw std::invalid_argument("wrong type for " + schema_[i].name);
    }
    rows_.push_back(std::move(row));
}
}
