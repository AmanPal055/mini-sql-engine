#include "minisql/database.hpp"
#include <iostream>
#include <stdexcept>

int main() {
    minisql::Database db;
    std::string line;
    while (std::getline(std::cin, line) && line != ".exit") {
        if (line.empty()) continue;
        try {
            const auto* table = db.execute(line);
            if (!table) {
                std::cout << "OK\n";
                continue;
            }
            for (const auto& row : table->rows()) {
                const char* separator = "";
                for (const auto& cell : row) {
                    std::cout << separator;
                    std::visit([](const auto& value) { std::cout << value; }, cell);
                    separator = " | ";
                }
                std::cout << '\n';
            }
        } catch (const std::invalid_argument& error) {
            std::cout << "ERROR " << error.what() << '\n';
        }
    }
}
