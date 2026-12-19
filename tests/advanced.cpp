#include <thread>
#include "minisql/database.hpp"
#include "minisql/pages.hpp"
#include <filesystem>
#include <random>
#include <numeric>
#include <stdexcept>
using namespace minisql;
void test(bool ok) { if (!ok) throw std::runtime_error("check failed"); }
template<class F> void rejects(F f) {
    try { f(); } catch (const std::exception&) { return; }
    throw std::runtime_error("expected rejection");
}
int main() {
    {
        Pool pool("pool.tmp",1,true);
        auto guard = pool.pin(0,true);
        test(guard->append("hello"));
        rejects([&]{pool.pin(1,true);});
        guard.reset();
        pool.pin(1,true);
        test(pool.pin(0)->record(0)=="hello");
        pool.flush();
    }
    std::filesystem::remove("test.db");
    Database d("test.db");
    d.execute("CREATE TABLE t (id INT, label TEXT);");
    for (int i=0;i<500;++i)
        d.execute("INSERT INTO t VALUES ("+std::to_string(i)+", 'a longer string');");
    Index index;
    std::map<int,size_t> reference;
    std::vector<int> keys(3000);
    std::iota(keys.begin(),keys.end(),0);
    std::shuffle(keys.begin(),keys.end(),std::mt19937(42));
    for (size_t i=0;i<keys.size();++i) {
        index.insert(keys[i],i);
        reference[keys[i]]=i;
    }
    for (int low=0;low<3000;low+=17) {
        std::vector<size_t> expected;
        for (auto it=reference.lower_bound(low);it!=reference.upper_bound(low+77);++it)
            expected.push_back(it->second);
        test(index.range(low,low+77)==expected);
        test(index.range(low,low)==std::vector<size_t>{reference.at(low)});
    }
    d.execute("CREATE INDEX ON t(id);");
    auto before = d.execute("SELECT * FROM t;")->rows();
    rejects([&]{d.execute("INSERT INTO t VALUES (0, 'duplicate');");});
    test(before==d.execute("SELECT * FROM t;")->rows());
    rejects([&]{d.execute("INSERT INTO t VALUES (555, '"+std::string(4100,'x')+"');");});
    test(before==d.execute("SELECT * FROM t;")->rows());
    d.save();
    Database copy("test.db");
    test(copy.execute("SELECT * FROM t;")->rows()==d.execute("SELECT * FROM t;")->rows());
    std::fstream("test.db",std::ios::binary|std::ios::out|std::ios::in).put('!');
    rejects([]{Database bad("test.db");});
    for (auto op : {"=", "<", "<=", ">", ">="}) {
        auto clause = std::string(" WHERE id ")+op+" 251;";
        auto rows = copy.execute("SELECT id FROM t"+clause)->rows();
        test(rows==copy.execute("SELECT id FROM t SCAN"+clause)->rows());
    }
    copy.execute("CREATE TABLE u (k INT, tag TEXT);");
    copy.execute("INSERT INTO u VALUES (2, 'foo');");
    copy.execute("INSERT INTO u VALUES (3, 'foo');");
    copy.execute("INSERT INTO u VALUES (4, 'bar');");
    std::string query = "SELECT tag, COUNT(*), SUM(id) FROM t ";
    std::string tail = "JOIN u ON t.id=u.k WHERE id>=2 GROUP BY tag ORDER BY tag DESC LIMIT 1;";
    auto rows = copy.execute(query+tail)->rows();
    test(rows==copy.execute(query+"NESTED "+tail)->rows());
    test(rows==std::vector<Row>{{std::string("foo"),int64_t{2},int64_t{5}}});
    test(std::get<1>(copy.execute("EXPLAIN "+query+tail)->rows()[0][0]).starts_with("IndexScan"));
    rejects([&]{copy.execute("UPDATE t SET id=2 WHERE id=1;");});
    copy.execute("DELETE FROM t WHERE id=2;");
    test(copy.execute("SELECT * FROM t WHERE id=2;")->rows().empty());
    auto unchanged = copy.execute("SELECT * FROM t;")->rows();
    for (auto sql : {"UPDATE t SET label=1;", "UPDATE t SET label='a'; trailing",
                     "DELETE FROM t WHERE id='x';", "DELETE FROM t; extra",
                     "SELECT SUM(label) FROM t;", "SELECT label, COUNT(*) FROM t;",
                     "SELECT id FROM t LIMIT -1;", "SELECT missing FROM t;"}) {
        rejects([&]{copy.execute(sql);});
        test(unchanged==copy.execute("SELECT * FROM t;")->rows());
    }
    copy.execute("CREATE TABLE totals (v INT);");
    copy.execute("INSERT INTO totals VALUES (9223372036854775807);");
    copy.execute("INSERT INTO totals VALUES (1);");
    rejects([&]{copy.execute("SELECT SUM(v) FROM totals;");});
    copy.execute("BEGIN;");
    copy.execute("DELETE FROM t;");
    copy.execute("ROLLBACK;");
    test(copy.execute("SELECT * FROM t;")->rows().size()==499);
    copy.execute("BEGIN;");
    copy.execute("INSERT INTO t VALUES (777, 'new');");
    copy.execute("COMMIT;");
    // Simulate interruption after publishing redo and before installing the image.
    std::filesystem::rename("test.db","test.db.wal");
    std::ofstream("test.db")<<"partial";
    Database recovered("test.db");
    test(recovered.execute("SELECT id FROM t WHERE id=777;")->rows().size()==1);
    std::ofstream("test.db.tmp")<<"partial";
    Database intact("test.db");
    test(intact.execute("SELECT * FROM t;")->rows().size()==500);
    SerializedDatabase shared;
    shared.transaction({"CREATE TABLE x (id INT);"});
    auto writer = [&]{for (int i=0;i<20;++i) shared.transaction({"INSERT INTO x VALUES (1);"});};
    std::thread a(writer), b(writer);
    a.join();
    b.join();
    rejects([&]{shared.transaction({"DELETE FROM x;","BOGUS;"});});
    test(shared.transaction({"SELECT * FROM x;"})[0].rows().size()==40);
}
