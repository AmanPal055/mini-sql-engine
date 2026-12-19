#include "minisql/database.hpp"
#include <chrono>
#include <iostream>
int main() {
    minisql::Database d;
    d.execute("CREATE TABLE t (id INT);");
    for (int i=0;i<20000;++i) d.execute("INSERT INTO t VALUES ("+std::to_string(i)+");");
    d.execute("CREATE INDEX ON t(id);");
    for (auto mode : {"SCAN",""}) {
        auto query = std::string("SELECT id FROM t ")+mode+" WHERE id=17421;";
        auto result = d.execute(query)->rows();
        if (result.size()!=1 || std::get<0>(result[0][0])!=17421) return 1;
        auto start = std::chrono::steady_clock::now();
        for (int i=0;i<1000;++i) if (result!=d.execute(query)->rows()) return 2;
        std::cout << (*mode ? "scan " : "index ")
                  << std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count()
                  << " ms\n";
    }
}
