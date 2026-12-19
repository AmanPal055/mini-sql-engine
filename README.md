# MiniSQL

Educational C++20 relational engine with typed SQL, disk snapshots, unique integer indexes, joins and grouped queries. With no file argument data is lost on exit.

## Build and test

Use CMake 3.20 or newer, Ninja and a C++20 compiler. Run from this repository.

```sh
cmake -S . -B build-local -G "Ninja Multi-Config"
cmake --build build-local --config Debug
ctest --test-dir build-local -C Debug --output-on-failure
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

PowerShell in a Visual Studio developer shell

```powershell
Get-Content examples/demo.sql | .\build-local\Debug\minisql_cli.exe
```

For single-configuration builds configure with -B build and omit the generator above. Then use `build/minisql_cli` and redirect standard input from `examples/demo.sql`. On Windows use the .exe suffix.

Verified demo output

```text
OK
OK
OK
1 | Aman
2 | Roy, Maya
```

## Extended demo

Run `Get-Content examples/advanced.sql | .\build-local\Release\minisql_cli.exe scores.db` after building Release. Use a fresh path. Reopen the same file to read the saved tables. The example prints an index plan and a total of 22.

Use doubled quotes inside strings. WHERE accepts one column compared to a literal with =, <>, <, <=, > or >=. UPDATE sets one column. DELETE and UPDATE accept optional WHERE. CREATE INDEX ON t(id) installs one unique INT index per table. Add SCAN after the table to bypass it. Compare these statements after the example.

```sql
CREATE TABLE names (key INT, label TEXT);
INSERT INTO names VALUES (1, 'Sam');
SELECT label, points FROM scores JOIN names ON scores.id=names.key;
SELECT label, points FROM scores NESTED JOIN names ON scores.id=names.key;
EXPLAIN SELECT id FROM scores SCAN WHERE id=1;
SELECT team, COUNT(*), SUM(points) FROM scores GROUP BY team ORDER BY team DESC LIMIT 5;
BEGIN;
DELETE FROM scores WHERE id=1;
ROLLBACK;
```

ORDER BY names a projected column. COUNT(*) and integer SUM return zero for an empty ungrouped input. Use one equijoin and one grouping column. Reserve COUNT and SUM in projections.

The working set stays in RAM. Rows and catalog records must fit one page. Use one database owner per file. Recovery tests cover interrupted file states and abrupt subprocess exit. No power-loss guarantee or cross-process locking. Next step is incremental page updates and index deletion.

See [local measurements](benchmarks/README.md). Read the [architecture](docs/ARCHITECTURE.md), [milestones](docs/ROADMAP.md) and [verification log](docs/PROGRESS.md).
