#include "minisql/database.hpp"
#include <set>
#include "minisql/query.hpp"
#include <algorithm>
#include <limits>
#include <unordered_map>
#include <stdexcept>
#include <utility>

namespace minisql {
Table::Table(Schema schema) : schema_(std::move(schema)) {
    if (schema_.empty()) throw std::invalid_argument("empty schema");
    std::set<std::string> names;
    std::size_t bytes = 32;
    for (const auto& column : schema_) {
        bytes += 16 + column.name.size();
        if (bytes>4076) throw std::invalid_argument("schema exceeds page");
        if (column.name.empty() || !names.insert(column.name).second)
            throw std::invalid_argument("empty or duplicate column");
    }
}

void Table::validate(const Row& row) const {
    if (row.size() != schema_.size()) throw std::invalid_argument("wrong value count");
    std::size_t bytes = row.size()*8;
    for (std::size_t i = 0; i < row.size(); ++i) {
        bool integer = std::holds_alternative<std::int64_t>(row[i]);
        if (!integer) bytes += std::get<1>(row[i]).size();
        if (bytes>4076) throw std::invalid_argument("row exceeds page");
        if (integer != (schema_[i].type == Type::Integer))
            throw std::invalid_argument("wrong type for " + schema_[i].name);
    }
}

void Table::insert(Row row) {
    validate(row);
    rows_.push_back(std::move(row));
}

namespace {
using namespace std;
void require(bool ok, const string& message) {
    if (!ok) throw invalid_argument(message);
}
size_t resolve(const Schema& schema, const string& name) {
    size_t found = schema.size();
    for (size_t i=0; i<schema.size(); ++i) {
        auto& key = schema[i].name;
        if (key==name || key.substr(key.find('.')+1)==name) {
            require(found==schema.size(),"ambiguous column " + name);
            found = i;
        }
    }
    require(found<schema.size(),"unknown column " + name);
    return found;
}
bool compare(const Value& a, const string& op, const Value& b) {
    if (op=="=") return a==b;
    if (op=="<>") return a!=b;
    if (op=="<") return a<b;
    if (op=="<=") return a<=b;
    if (op==">") return a>b;
    return a>=b;
}
void check(const Column& c, const Value& value) {
    require((c.type==Type::Integer)==(value.index()==0),"type mismatch for " + c.name);
}
}

namespace {
Index build(const Table& t, const string& key) {
    auto i = resolve(t.schema(),key);
    require(t.schema()[i].type==Type::Integer,"index needs INT");
    Index index;
    size_t row = 0;
    for (auto& r : t.rows()) index.insert(get<0>(r[i]),row++);
    return index;
}
}
void Database::rebuild() {
    indexes_.clear();
    for (auto& [name,key] : keys_) indexes_[name] = build(tables_.at(name),key);
}

const Table* Database::execute(std::string_view sql) {
    auto q = parse(sql);
    if (q.action==Action::Begin) {
        require(!active(),"transaction already open");
        before_.emplace(Snapshot{tables_,keys_});
        return nullptr;
    }
    if (q.action==Action::Commit || q.action==Action::Rollback) {
        require(active(),"no open transaction");
        if (q.action==Action::Commit) checkpoint();
        else {
            tables_ = std::move(before_->tables);
            keys_ = std::move(before_->keys);
            rebuild();
        }
        before_.reset();
        return nullptr;
    }
    if (q.action==Action::Create) {
        size_t bytes = 32+q.table.size();
        for (auto& column : q.schema) bytes += 16+column.name.size();
        require(bytes<=4076,"catalog exceeds page");
        require(tables_.try_emplace(q.table,q.schema).second,"duplicate table");
        return nullptr;
    }
    require(tables_.contains(q.table),"unknown table");
    auto& t = tables_.at(q.table);
    if (q.action==Action::Insert) {
        if (keys_.contains(q.table)) {
            t.validate(q.values);
            auto i = resolve(t.schema(),keys_.at(q.table));
            indexes_.at(q.table).insert(get<0>(q.values[i]),t.rows().size());
        }
        t.insert(std::move(q.values));
        return nullptr;
    }
    if (q.action==Action::Index) {
        require(!keys_.contains(q.table),"already indexed");
        size_t bytes = 32+q.table.size()+q.column.size();
        for (auto& column : t.schema()) bytes += 16+column.name.size();
        require(bytes<=4076,"catalog exceeds page");
        indexes_[q.table] = build(t,q.column);
        keys_[q.table] = q.column;
        return nullptr;
    }
    Schema schema = t.schema();
    for (auto& c : schema) c.name = q.table+"."+c.name;
    const Table* other = nullptr;
    const size_t width = schema.size();
    size_t left = 0, right = 0;
    if (!q.join.empty()) {
        require(tables_.contains(q.join) && q.join!=q.table,"invalid join table");
        other = &tables_.at(q.join);
        for (auto c : other->schema()) schema.push_back({q.join+"."+c.name,c.type});
        left = resolve(schema,q.left);
        right = resolve(schema,q.right);
        if (left>=width) swap(left,right);
        require(left<width && right>=width && schema[left].type==schema[right].type,"invalid join keys");
        right -= width;
    }
    size_t filter = 0;
    if (!q.filter.empty()) {
        filter = resolve(schema,q.filter);
        check(schema[filter],q.literal);
    }
    auto matches = [&](const Row& r) {
        return q.filter.empty() || compare(r[filter],q.op,q.literal);
    };
    if (q.action==Action::Update || q.action==Action::Delete) {
        Table replacement(t.schema());
        size_t col = 0;
        if (q.action==Action::Update) {
            col = resolve(schema,q.column);
            check(schema[col],q.values[0]);
        }
        for (auto r : t.rows()) {
            if (matches(r)) {
                if (q.action==Action::Delete) continue;
                r[col] = q.values[0];
            }
            replacement.insert(std::move(r));
        }
        if (keys_.contains(q.table)) indexes_[q.table] = build(replacement,keys_.at(q.table));
        t = std::move(replacement);
        return nullptr;
    }
    require(q.action==Action::Select,"unsupported operation");
    if (q.projection.empty() && q.filter.empty() && q.order.empty() && q.group.empty()
        && q.join.empty() && !q.explain && q.limit==std::numeric_limits<size_t>::max()) return &t;
    Schema output;
    vector<size_t> fields;
    if (q.projection.empty()) for (auto& c : schema) q.projection.push_back(c.name);
    bool aggregate = !q.group.empty();
    auto group = q.group.empty() ? schema.size() : resolve(schema,q.group);
    for (auto& name : q.projection) {
        if (name=="COUNT(*)") {
            fields.push_back(schema.size());
            output.push_back({name,Type::Integer});
            aggregate = true;
        } else if (name.starts_with("SUM(")) {
            auto i = resolve(schema,name.substr(4,name.size()-5));
            require(schema[i].type==Type::Integer,"SUM needs INT");
            fields.push_back(i);
            output.push_back({name,Type::Integer});
            aggregate = true;
        } else {
            auto i = resolve(schema,name);
            fields.push_back(i);
            output.push_back(schema[i]);
        }
    }
    if (aggregate) for (size_t i=0;i<fields.size();++i)
        require(output[i].name.find('(')!=string::npos || fields[i]==group,"ungrouped field");
    Table result(output);
    size_t sortKey = q.order.empty() ? 0 : resolve(output,q.order);
    bool indexed = !q.scan && !q.filter.empty() && filter<width && q.op!="<>" &&
        keys_.contains(q.table) && keys_.at(q.table)==t.schema()[filter].name;
    if (q.explain) {
        string plan = indexed ? "IndexScan" : "TableScan";
        if (!q.filter.empty()) plan += filter<width ? " Filter(left)" : " Filter(right)";
        if (other) plan += q.nested ? " NestedLoop" : " HashJoin";
        if (aggregate) plan += " Aggregate";
        if (!q.order.empty()) plan += " Sort";
        if (q.limit!=numeric_limits<size_t>::max()) plan += " Limit";
        result_.emplace(Schema{{"plan",Type::Text}});
        result_->insert({plan});
        return &*result_;
    }
    vector<size_t> ids;
    if (indexed) {
        auto key = get<0>(q.literal);
        auto lo = q.op.front()=='<' ? INT64_MIN : key;
        auto hi = q.op.front()=='>' ? INT64_MAX : key;
        ids = indexes_.at(q.table).range(lo,hi);
        sort(ids.begin(),ids.end()); // preserve scan order for LIMIT and ties
    }
    vector<Row> rows;
    map<Value,Row> groups;
    if (aggregate && q.group.empty()) groups[Value{}] = Row(fields.size(),Value{});
    auto project = [&](const Row& row) {
        if (!aggregate) {
            Row r;
            for (auto i : fields) r.push_back(row[i]);
            rows.push_back(std::move(r));
            return;
        }
        auto& r = groups[q.group.empty() ? Value{} : row[group]];
        if (r.empty()) r.resize(fields.size());
        for (size_t j=0;j<fields.size();++j) {
            auto i = fields[j];
            if (output[j].name.find('(')==string::npos) r[j]=row[i];
            else {
                auto delta = i==schema.size() ? int64_t{1} : get<0>(row[i]);
                auto& sum = get<0>(r[j]);
                require(delta>0 ? sum<=INT64_MAX-delta : sum>=INT64_MIN-delta,"aggregate overflow");
                sum += delta;
            }
        }
    };
    auto eligible = [&](const Row& r) {
        return filter<width || compare(r[filter-width],q.op,q.literal);
    };
    unordered_map<Value,vector<const Row*>> buckets;
    if (other && !q.nested) for (auto& r : other->rows())
        if (eligible(r)) buckets[r[right]].push_back(&r);
    // Pull one candidate at a time from the selected access path.
    size_t cursor = 0;
    auto next = [&]() -> const Row* {
        while (cursor < (indexed ? ids.size() : t.rows().size())) {
            auto& r = t.rows()[indexed ? ids[cursor] : cursor];
            ++cursor;
            if (filter>=width || matches(r)) return &r;
        }
        return nullptr;
    };
    while (auto r = next()) {
        auto combine = [&](const Row& b) {
            Row pair = *r;
            pair.insert(pair.end(),b.begin(),b.end());
            project(pair);
        };
        if (!other) project(*r);
        else if (q.nested) {
            for (auto& b : other->rows()) if (eligible(b) && b[right]==(*r)[left]) combine(b);
        } else if (auto it=buckets.find((*r)[left]); it!=buckets.end())
            for (auto b : it->second) combine(*b);
    }
    for (auto& entry : groups) rows.push_back(std::move(entry.second));
    if (!q.order.empty()) stable_sort(rows.begin(),rows.end(),[&](const Row& a,const Row& b) {
        return q.descending ? a[sortKey]>b[sortKey] : a[sortKey]<b[sortKey];
    });
    for (size_t i=0;i<min(rows.size(),q.limit);++i) result.insert(std::move(rows[i]));
    result_ = std::move(result);
    return &*result_;
}

vector<Table> SerializedDatabase::transaction(const vector<string>& statements) {
    lock_guard guard(lock);
    db.execute("BEGIN;");
    vector<Table> results;
    try {
        for (auto& sql : statements) {
            auto a = parse(sql).action;
            require(a!=Action::Begin && a!=Action::Commit && a!=Action::Rollback,"nested control");
            if (auto t = db.execute(sql)) results.push_back(*t);
        }
        db.execute("COMMIT;");
        return results;
    } catch (...) {
        db.execute("ROLLBACK;");
        throw;
    }
}
}
