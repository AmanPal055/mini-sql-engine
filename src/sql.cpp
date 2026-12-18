#include "minisql/database.hpp"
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
    Row values() {
        Row row;
        expect("(");
        do {
            if (current.kind == Kind::Text) {
                row.emplace_back(std::string(current.value));
            } else if (current.kind == Kind::Number) {
                std::int64_t number{};
                auto begin = current.value.data();
                auto end = begin + current.value.size();
                auto result = std::from_chars(begin, end, number);
                if (result.ec != std::errc{} || result.ptr != end)
                    throw std::invalid_argument("invalid INT");
                row.emplace_back(number);
            } else throw std::invalid_argument("expected literal");
            advance();
        } while (take(","));
        expect(")");
        return row;
    }
    void finish() {
        expect(";");
        if (current.kind != Kind::End) throw std::invalid_argument("trailing input");
    }
};
}

const Table* Database::execute(std::string_view sql) {
    Parser parser(sql);
    if (parser.take("CREATE")) {
        parser.expect("TABLE");
        auto name = parser.name();
        auto columns = parser.schema();
        parser.finish();
        if (!tables_.try_emplace(name, std::move(columns)).second)
            throw std::invalid_argument("duplicate table");
        return nullptr;
    }

    bool inserting = parser.take("INSERT");
    if (inserting) parser.expect("INTO");
    else {
        parser.expect("SELECT");
        parser.expect("*");
        parser.expect("FROM");
    }
    auto table = tables_.find(parser.name());
    if (table == tables_.end()) throw std::invalid_argument("unknown table");
    if (inserting) {
        parser.expect("VALUES");
        auto row = parser.values();
        parser.finish();
        table->second.insert(std::move(row));
        return nullptr;
    }
    parser.finish();
    return &table->second;
}
}
