#include "minisql/query.hpp"
#include <charconv>
#include <cctype>
#include <stdexcept>
#include <utility>

namespace minisql {
namespace {
enum class Kind { Word, Number, Text, Symbol, End };
struct Token {
    Kind kind;
    std::string_view value;
};

Token next(std::string_view& input) {
    while (!input.empty() && std::isspace(static_cast<unsigned char>(input.front())))
        input.remove_prefix(1);
    if (input.empty()) return {Kind::End, {}};

    const char first = input.front();
    if (first == '\'') {
        auto end = input.find('\'', 1);
        if (end == input.npos) throw std::invalid_argument("unterminated string");
        while (end + 1 < input.size() && input[end+1] == '\'') {
            end = input.find('\'', end+2);
            if (end == input.npos) throw std::invalid_argument("unterminated string");
        }
        auto text = input.substr(1, end - 1);
        input.remove_prefix(end + 1);
        return {Kind::Text, text};
    }

    Kind kind = Kind::Symbol;
    std::size_t length = 1;
    auto letter = [](char c) {
        return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_';
    };
    auto digit = [](char c) { return c >= '0' && c <= '9'; };
    if (letter(first)) {
        kind = Kind::Word;
        while (length < input.size() && (letter(input[length]) || digit(input[length])))
            ++length;
    } else if (digit(first) || first == '-') {
        kind = Kind::Number;
        while (length < input.size() && digit(input[length])) ++length;
    }
    auto value = input.substr(0, length);
    input.remove_prefix(length);
    return {kind, value};
}

class Parser {
    std::string_view rest;
    Token current;
    void advance() { current = next(rest); }
public:
    explicit Parser(std::string_view sql) : rest(sql), current(next(rest)) {}

    bool take(std::string_view expected) {
        if (current.kind != Kind::Word && current.kind != Kind::Symbol) return false;
        if (current.value.size() != expected.size()) return false;
        for (std::size_t i = 0; i < expected.size(); ++i) {
            if (std::toupper(static_cast<unsigned char>(current.value[i])) != expected[i])
                return false;
        }
        advance();
        return true;
    }
    void expect(std::string_view expected) {
        if (!take(expected)) throw std::invalid_argument("expected " + std::string(expected));
    }
    std::string name() {
        if (current.kind != Kind::Word) throw std::invalid_argument("expected identifier");
        std::string result(current.value);
        advance();
        return result;
    }
    Schema schema() {
        Schema columns;
        expect("(");
        do {
            auto column = name();
            if (take("INT")) columns.push_back({column, Type::Integer});
            else if (take("TEXT")) columns.push_back({column, Type::Text});
            else throw std::invalid_argument("expected INT or TEXT");
        } while (take(","));
        expect(")");
        return columns;
    }
    Value literal() {
        Value value;
        if (current.kind == Kind::Text) {
            std::string text;
            for (std::size_t i=0; i<current.value.size(); ++i) {
                text += current.value[i];
                if (current.value[i]=='\'') ++i;
            }
            value = std::move(text);
        } else if (current.kind == Kind::Number) {
            std::int64_t number{};
            auto begin = current.value.data();
            auto end = begin + current.value.size();
            auto result = std::from_chars(begin, end, number);
            if (result.ec != std::errc{} || result.ptr != end)
                throw std::invalid_argument("invalid INT");
            value = number;
        } else throw std::invalid_argument("expected literal");
        advance();
        return value;
    }
    Row values() {
        Row row;
        expect("(");
        do { row.push_back(literal()); } while (take(","));
        expect(")");
        return row;
    }
    void finish() {
        expect(";");
        if (current.kind != Kind::End) throw std::invalid_argument("trailing input");
    }
};
}

Statement parse(std::string_view sql) {
    Parser p(sql);
    Statement q;
    auto field = [&] {
        auto n = p.name();
        if (p.take(".")) n += "." + p.name();
        return n;
    };
    if (p.take("BEGIN")) q.action = Action::Begin;
    else if (p.take("COMMIT")) q.action = Action::Commit;
    else if (p.take("ROLLBACK")) q.action = Action::Rollback;
    else if (p.take("CREATE")) {
        if (p.take("INDEX")) {
            q.action = Action::Index;
            p.expect("ON");
            q.table = p.name();
            p.expect("(");
            q.column = p.name();
            p.expect(")");
        } else {
            q.action = Action::Create;
            p.expect("TABLE");
            q.table = p.name();
            q.schema = p.schema();
        }
    } else if (p.take("INSERT")) {
        q.action = Action::Insert;
        p.expect("INTO");
        q.table = p.name();
        p.expect("VALUES");
        q.values = p.values();
    } else {
        if (p.take("UPDATE")) {
            q.action = Action::Update;
            q.table = p.name();
            p.expect("SET");
            q.column = p.name();
            p.expect("=");
            q.values.push_back(p.literal());
        } else if (p.take("DELETE")) {
            q.action = Action::Delete;
            p.expect("FROM");
            q.table = p.name();
        } else {
            q.explain = p.take("EXPLAIN");
            p.expect("SELECT");
            if (!p.take("*")) do {
                if (p.take("COUNT")) {
                    p.expect("("); p.expect("*"); p.expect(")");
                    q.projection.push_back("COUNT(*)");
                } else if (p.take("SUM")) {
                    p.expect("(");
                    q.projection.push_back("SUM(" + field() + ")");
                    p.expect(")");
                } else q.projection.push_back(field());
            } while (p.take(","));
            p.expect("FROM");
            q.table = p.name();
            q.scan = p.take("SCAN");
            q.nested = p.take("NESTED");
            if (q.nested || p.take("JOIN")) {
                if (q.nested) p.expect("JOIN");
                q.join = p.name();
                p.expect("ON");
                q.left = field();
                p.expect("=");
                q.right = field();
            }
        }
        if (p.take("WHERE")) {
            q.filter = field();
            if (p.take("=")) q.op = "=";
            else if (p.take("<")) q.op = p.take("=") ? "<=" : p.take(">") ? "<>" : "<";
            else if (p.take(">")) q.op = p.take("=") ? ">=" : ">";
            else throw std::invalid_argument("expected comparison");
            q.literal = p.literal();
        }
        if (q.action == Action::Select) {
            if (p.take("GROUP")) { p.expect("BY"); q.group = field(); }
            if (p.take("ORDER")) {
                p.expect("BY");
                q.order = field();
                q.descending = p.take("DESC");
                if (!q.descending) p.take("ASC");
            }
            if (p.take("LIMIT")) {
                auto n = p.literal();
                if (n.index() || std::get<0>(n)<0) throw std::invalid_argument("invalid LIMIT");
                q.limit = static_cast<std::size_t>(std::get<0>(n));
            }
        }
    }
    p.finish();
    return q;
}
}
