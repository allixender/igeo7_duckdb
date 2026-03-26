# Extension Roadmap: DGGRID Binding and Database Analogues

Two planned streams for extending the IGEO7/Z7 DuckDB extension.

---

## Stream 1: DGGRID C++ Binding for DuckDB

**Feasibility: High.** The pattern is identical to the existing Z7 extension — static-link a
C++ library, register scalar functions, ship one `.duckdb_extension` file.

### Value-add over the current Z7 extension

Z7 only does bit manipulation (index encoding/decoding, traversal). DGGRID adds the geographic
layer:

- lat/lon → cell ID (encoding)
- cell ID → centroid lat/lon (decoding)
- cell ID → boundary polygon (WKT/WKB)

The boundary polygon output pairs naturally with the **DuckDB spatial extension**
(`ST_GeomFromWKB`, `ST_Intersects`, etc.), enabling spatial joins directly inside DuckDB queries.

### Considerations to resolve

1. **Which DGGRID functions to expose** — the Julia C++ binding will identify the exact API
   surface. The key question is whether only cell↔geo encoding is needed, or also grid
   construction/iteration (more stateful, harder to model as pure scalar functions).

2. **DGGRID build dependencies** — newer DGGRID versions are fairly self-contained, but confirm
   whether PROJ or GDAL are required. If they are, static linking becomes complex. If not, the
   build is straightforward (same pattern as Z7).

3. **Return type for cell boundaries** — DuckDB spatial uses `GEOMETRY` (WKB blob). Options:
   - Return raw WKB as `BLOB` — integrates with the spatial extension
   - Return WKT as `VARCHAR` — simplest, most portable, no spatial extension dependency
   - WKT is the recommended starting point; WKB can be added later

4. **Grid system parameterisation** — DGGRID supports ISEA3H, ISEA4H, ISEA43H, FULLER, etc.
   These are runtime parameters, not compile-time. Some functions will need a "grid spec"
   argument (aperture, topology, projection). Decide whether to hardcode ISEA7H (the Z7 grid)
   or expose it as a parameter.

### Suggested scope for a first version

- lat/lon + resolution → Z7 cell ID (encoding)
- cell ID → centroid lat/lon (decoding)
- cell ID → boundary as WKT (second step, after encoding/decoding works)

---

## Stream 2: PostgreSQL / ClickHouse Analogue

### PostgreSQL

**Feasibility: High.** PostgreSQL's C extension API is mature and well-documented.

- The Z7 C++ library links as a shared library; thin `PG_FUNCTION_INFO_V1` wrappers expose each
  function
- Memory allocation must use `palloc`/`pfree` instead of `new`/`delete` — one careful pass over
  the wrapper code
- NULL handling is explicit via `PG_ARGISNULL` / `PG_RETURN_NULL()`
- Packaging via `CREATE EXTENSION` with a `.control` file and a SQL install script
- `igeo7_get_neighbours` returns an array — PostgreSQL `ArrayType *` handles this, with more
  boilerplate than DuckDB's `LIST` type
- Pairs well with **PostGIS**: return neighbour cell IDs and join against geometry tables

### ClickHouse

**Feasibility: Medium.** Two approaches with very different tradeoffs:

| Approach | Effort | Performance | Maintenance |
|---|---|---|---|
| Binary UDF (subprocess, stdin/stdout) | Low | Poor — per-row IPC overhead | Easy |
| Native C++ function (compile against CH source) | High — needs CH source tree | Excellent | Hard — tight version coupling |

The binary UDF approach is unsuitable for millions of rows. The native C++ approach is the
correct one for performance but requires compiling against the ClickHouse source tree and
tracking an API that changes more aggressively between versions than DuckDB's.

**Honest assessment:** If the goal is analytical queries over spatial data at scale, DuckDB is
the better investment. PostgreSQL makes sense if there is an existing PostGIS or transactional
stack. ClickHouse native functions are only justified if ClickHouse is already in production and
sub-second latency on billion-row spatial queries is required.

---

## Open Questions

To scope either stream further, the following need to be specified:

| Question | Relevant to |
|---|---|
| Share the Julia DGGRID binding — which functions are called? | Stream 1 |
| Should DGGRID functions be hardcoded to ISEA7H or parameterised? | Stream 1 |
| Is boundary output needed, or only encoding/decoding? | Stream 1 |
| Is the PostgreSQL use case OLTP or OLAP? (affects indexing strategy) | Stream 2 |
| Are operator classes / index support needed (e.g. B-tree on z7int)? | Stream 2 |
| Is ClickHouse already in the stack, or a greenfield choice? | Stream 2 |
