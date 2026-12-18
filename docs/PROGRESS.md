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
