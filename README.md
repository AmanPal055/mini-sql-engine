# MiniSQL

Create a table, insert typed rows and read them back with SELECT *. Data is lost on exit.

Educational C++20 project. M0 passed the core and CLI tests in Debug and Release on Windows with MSVC.

## Build and test

Use CMake 3.20 or newer and a C++20 compiler. Run from this repository.

```sh
cmake -S . -B build
cmake --build build --config Debug
ctest --test-dir build -C Debug --output-on-failure
```

## Demo

Enter one statement per line with a terminating semicolon. Keywords ignore case. Identifiers are case-sensitive ASCII words starting with a letter or underscore. INT is signed 64-bit. Single-quoted TEXT keeps spaces and commas. End with `.exit` or EOF.

```text
CREATE TABLE students (id INT, name TEXT);
INSERT INTO students VALUES (1, 'Aman');
INSERT INTO students VALUES (2, 'Roy, Maya');
SELECT * FROM students;
.exit
```

PowerShell with a Visual Studio generator

```powershell
Get-Content examples/demo.sql | .\build\Debug\minisql_cli.exe
```

With a single-configuration generator use `build/minisql_cli` and redirect standard input from `examples/demo.sql`. On Windows use the .exe suffix.

Verified demo output

```text
OK
OK
OK
1 | Aman
2 | Roy, Maya
```

## Scope

No embedded quotes, filters, updates, deletes, joins, indexes or persistence.

Read the [architecture](docs/ARCHITECTURE.md), [milestones](docs/ROADMAP.md) and [verification log](docs/PROGRESS.md).
