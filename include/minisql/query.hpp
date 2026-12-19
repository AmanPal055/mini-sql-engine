#pragma once
#include "database.hpp"
#include <limits>

namespace minisql {
enum class Action { Create, Insert, Select, Update, Delete, Index, Begin, Commit, Rollback };
struct Statement {
    Action action = Action::Select;
    std::string table, column, filter, op, join, left, right, group, order;
    Schema schema;
    Row values;
    std::vector<std::string> projection;
    Value literal;
    bool nested = false, descending = false, explain = false, scan = false;
    std::size_t limit = std::numeric_limits<std::size_t>::max();
};
Statement parse(std::string_view sql);
}
