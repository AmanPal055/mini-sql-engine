# MiniSQL local experiment

19 December 2026, Windows x64, AMD Ryzen 7 4700U, MSVC 19.52.37032, CMake Release /O2 /DNDEBUG, steady clock. From the developer shell after configuring as in the README run

```powershell
cmake --build build-local --config Release
.\build-local\Release\bench.exe
```

20,000 sequential integer rows. One warm-up per path followed by 1,000 parsed lookups for key 17421 including result checks. Full scan took 83.0185 ms and index lookup took 3.11 ms. Index construction and disk I/O are excluded.

One local run. Scheduling, build options and workload affect these numbers.
