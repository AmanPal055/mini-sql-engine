# MiniSQL architecture

The CLI owns a Database. In src/sql.cpp the lexer takes a view of the input line. It consumes a quoted literal as a single token, so the comma inside 'Roy, Maya' never reaches the list parser. The parser copies names and text before the line can disappear. It requires a semicolon and end of input before any mutation.

Database::execute returns a borrowed pointer for a read and nullptr for a write. The map owns each Table until the database is destroyed. A read observes subsequent inserts. No SQL operation exposes a vector offset as an identity.

In src/database.cpp a Schema orders named Columns. Table construction rejects duplicate names. Each Row contains variant Values. Table::insert compares the row width and each variant with the declared type before appending. A bad last field therefore leaves the entire table unchanged. Errors use std::invalid_argument and the shell continues.

For T tables, C columns and R rows, lookup costs O(log T) key comparisons. Validation costs O(C) per insert, and printing visits O(RC) cells plus output bytes. The design keeps all rows in RAM. Later milestones can separate parsing from execution before introducing pages.

## Interview walkthrough

Trace a failed insert with (7, 99) into (id INT, name TEXT). The parser accepts two literals. Table::insert rejects the second variant before push_back, so even a failure at the final column appends nothing. A semicolon followed by another statement fails even earlier in Parser::finish.

## File guide

- `include/minisql/database.hpp` declares the public types and operations.
- `src/database.cpp`, `src/sql.cpp` implement the library.
- `apps/minisql_cli.cpp` handles the demonstration and formatting.
- `examples/demo.sql` records the small demonstration input.
- `tests/core.cpp` exercises typed rows, quoted commas, overflow, duplicates, unknown tables, malformed statements and unchanged state.
- `tests/demo.cmake` compares the CLI with `tests/demo.out` and checks the exit code.
- `CMakeLists.txt` builds the library, CLI and tests separately. See benchmarks/ for future measurement requirements.
