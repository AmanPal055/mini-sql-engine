#include "minisql/database.hpp"
#include <stdexcept>
#include "minisql/query.hpp"

int main() {
    minisql::Database db;
    db.execute("create TABLE t (id INT, label TEXT);");
    const auto* table = db.execute("SELECT * FROM t;");
    if (!table || !table->rows().empty()) return 1;
    db.execute("INSERT INTO t VALUES (-4, 'Two, Words');");
    db.execute("INSERT INTO t VALUES (0, '');");
    const std::vector<minisql::Row> expected{
        {std::int64_t{-4}, std::string("Two, Words")},
        {std::int64_t{0}, std::string("")}
    };
    if (db.execute("select * from t;")->rows() != expected) return 2;
    for (auto sql : {
        "CREATE TABLE t (x INT);", "CREATE TABLE bad (x INT, x TEXT);",
        "SELECT * FROM T;", "INSERT INTO missing VALUES (0);",
        "INSERT INTO t VALUES (1);", "INSERT INTO t VALUES (1, 'x', 3);",
        "INSERT INTO t VALUES ('1', 'x');", "INSERT INTO t VALUES (1, 2);",
        "INSERT INTO t VALUES (9223372036854775808, 'x');",
        "INSERT INTO t VALUES (1, 'x'); extra", "INSERT INTO t VALUES (1, 'x);",
        "INSERT INTO t VALUES (1, 'x')", "SELECT * FROM t WHERE id = ;",
        "CREATE TABLE bad (id INT); extra", "SELECT * FROM bad;", "'SELECT' * FROM t;"
    }) {
        try {
            db.execute(sql);
            throw std::runtime_error(sql);
        } catch (const std::invalid_argument&) {
            if (db.execute("SELECT * FROM t;")->rows() != expected) return 3;
        }
    }
    auto q = minisql::parse("UPDATE t SET label = 'it''s' WHERE id >= 0;");
    if (q.op != ">=" || std::get<1>(q.values.front()) != "it's") return 4;
    db.execute("UPDATE t SET label = 'it''s' WHERE id >= 0;");
    auto result = db.execute("SELECT label FROM t WHERE id = 0;");
    if (result->rows() != std::vector<minisql::Row>{{std::string("it's")}}) return 5;
    db.execute("DELETE FROM t WHERE id < 0;");
    if (db.execute("SELECT * FROM t;")->rows().size()!=1) return 6;
}
