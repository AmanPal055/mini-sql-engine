#include "minisql/database.hpp"
#include <cstdlib>
#include <filesystem>

int main(int argc, char**) {
    if (argc==1) {
        std::filesystem::remove("crash.db");
        std::filesystem::remove("crash.db.wal");
        minisql::Database db("crash.db");
        db.execute("BEGIN;");
        db.execute("CREATE TABLE t (id INT);");
        db.execute("INSERT INTO t VALUES (5);");
        db.execute("COMMIT;");
        db.execute("BEGIN;");
        db.execute("DELETE FROM t;");
        std::_Exit(42); // bypass destructors with an uncommitted deletion
    }
    minisql::Database db("crash.db");
    auto& rows = db.execute("SELECT * FROM t;")->rows();
    return rows.size()==1 && std::get<0>(rows[0][0])==5 ? 0 : 1;
}
