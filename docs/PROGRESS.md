# MiniSQL progress

## 18 December 2026 — M0

Create a table, insert typed rows and read them back with SELECT *. Data is lost on exit.

Tests passed for typed rows, quoted commas, overflow, duplicates, unknown tables, malformed statements and unchanged state.

### Verification

Windows x64, MSVC 19.52.37032, CMake 4.3.1 and Ninja Multi-Config. Both core and demo passed in Debug and Release (2/2 per configuration). The standalone CLI matched tests/demo.out in both builds. Run in a Visual Studio developer shell with Ninja on PATH.

```powershell
cmake -S . -B build-day1 -G "Ninja Multi-Config"
cmake --build build-day1 --config Debug
ctest --test-dir build-day1 -C Debug --output-on-failure
Get-Content examples/demo.sql | .\build-day1\Debug\minisql_cli.exe
```

No embedded quotes, filters, updates, deletes, joins, indexes or persistence.

Next milestone M1 — Harden parsing and test a typed syntax tree before adding projection, WHERE, UPDATE and DELETE.

Repeat the build, test and demo commands with Release in place of Debug.

### Interview practice

- Why separate token kind from spelling?
- Where could an invalid insert mutate state?
- What does a borrowed table pointer let a caller observe?

## 19 December 2026

M1 through M6 implemented. M7 includes snapshot redo, rollback and serialized batches. Educational C++20 relational engine with typed SQL, disk snapshots, unique integer indexes, joins and grouped queries. With no file argument data is lost on exit.

Run the README build, CTest and demo in both Debug and Release. Both builds passed core, advanced, recovery and demo on Windows x64 with MSVC 19.52.37032. The standalone original demos also ran in both configurations. See [benchmark](../benchmarks/README.md) for the Release experiment.

The working set stays in RAM. Rows and catalog records must fit one page. Use one database owner per file. Recovery tests cover simulated interrupted files and abrupt subprocess exit with an uncommitted deletion. No power-loss guarantee or cross-process locking. Next step is incremental page updates and index deletion.

### Interview practice

- Why recheck a strict range endpoint?
- When does a page become evictable?
- Which rename commits a transaction?
- Why can an index lose to a scan?
