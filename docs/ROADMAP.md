# MiniSQL milestones

M1 through M6 implemented. M7 includes snapshot redo, rollback and serialized batches. See [verification and limits](PROGRESS.md).

| ID | Scope | Acceptance test |
|---|---|---|
| M0 | Typed in-memory engine + minimal SQL | Return both rows in examples/demo.sql and pass CLI and unit tests |
| M1 | Expand lexer/parser, WHERE, column projection, DELETE/UPDATE | AST and invalid syntax tests; expressions typed; correct row filtering and mutation |
| M2 | Disk format, page I/O, slotted pages, table heap + catalog | Reopen DB and recover committed data after normal shutdown; invalid page detection |
| M3 | Buffer pool + eviction | Read/write dirty pages, all-pinned policy, eviction with a tiny cache |
| M4 | B+ tree integer index | Splits, lookup and ordered range scans; compare with std::map; add deletion tests before claiming delete |
| M5 | Executor separation and joins/aggregation/sort/limit | Nested-loop and hash equijoin; grouped COUNT/SUM; compare known results |
| M6 | Planner, predicate pushdown, index scan, EXPLAIN | Indexed and scan answers identical; demonstrate plan changes and benchmark |
| M7 | Stretch: WAL, transactions, concurrency | Specify durability and isolation before implementation; crash-injection tests |
