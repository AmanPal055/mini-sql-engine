# MiniSQL architecture

The lexer separates quoted tokens from keywords. parse builds an owning Statement and consumes the terminator and EOF. Database::execute resolves columns before iteration. Plain SELECT * borrows the table, computed results last until the next computed query. Rollback invalidates table pointers.

The pull cursor scans rows or reads inclusive key bounds from a B+ tree. Leaf links cover ranges in O(log N + H) for H hits. Sorting row positions restores insertion order in O(H log H). Strict predicates recheck endpoints. Updates and deletes construct a replacement and rebuild its index before swapping. The tree maps keys to in-memory row positions within one table generation. Page and slot IDs identify records only within a disk snapshot.

Filters run on the relevant input before a join. The hash join builds right-side buckets in insertion order with expected O(L+R+matches) work. NESTED JOIN compares all pairs. Projection folds groups in an ordered map, checks signed sum overflow and materializes results for stable sorting and limit.

Storage writes little-endian length-prefixed records to checksummed 4096-byte pages with a descending slot directory. The catalog precedes each table. Three shared frames use least-recently-used eviction among unpinned pages. Releasing a handle unpins it. Explicit flush writes dirty frames before closing.

BEGIN copies the catalog and rows. COMMIT flushes a new image to .tmp then publishes a full-image redo log by renaming to .wal. That rename commits. Installation replaces the database. Reopen validates and installs pending redo, ignoring incomplete temporary writes. Reserve these suffixes. The CLI saves on clean exit and rolls back open transactions. Library callers use save() outside transactions. SerializedDatabase locks a complete batch and returns owned results.

The working set stays in RAM. Rows and catalog records must fit one page. Use one database owner per file. Recovery tests cover interrupted file states and abrupt subprocess exit. No power-loss guarantee or cross-process locking. Next step is incremental page updates and index deletion.
