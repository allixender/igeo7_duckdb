-- ═══════════════════════════════════════════════════════════════════════════
-- IGEO7 DuckDB Extension — Smoke Test
-- Run: duckdb < test/test_extension.sql
-- (after loading the extension)
-- ═══════════════════════════════════════════════════════════════════════════

-- Load the extension (adjust path as needed)
-- LOAD 'build/igeo7.duckdb_extension';  -- start duckdb with -unsigned

-- ── String ↔ Index round-trip ──
SELECT igeo7_to_string(igeo7_from_string('053124')) AS roundtrip;
-- Expected: 053124

SELECT igeo7_from_string('0800432') AS raw_index;

-- ── Resolution ──
SELECT igeo7_get_resolution(igeo7_from_string('00')) AS res0;       -- Expected: 0
SELECT igeo7_get_resolution(igeo7_from_string('0012')) AS res2;     -- Expected: 2
SELECT igeo7_get_resolution(igeo7_from_string('00123')) AS res3;    -- Expected: 3

-- ── Base cell ──
SELECT igeo7_get_base_cell(igeo7_from_string('0800432')) AS bc;     -- Expected: 8

-- ── Digit extraction ──
SELECT igeo7_get_digit(igeo7_from_string('0800432'), 1) AS d1;     -- Expected: 0
SELECT igeo7_get_digit(igeo7_from_string('0800432'), 2) AS d2;     -- Expected: 0
SELECT igeo7_get_digit(igeo7_from_string('0800432'), 3) AS d3;     -- Expected: 4
SELECT igeo7_get_digit(igeo7_from_string('0800432'), 4) AS d4;     -- Expected: 3
SELECT igeo7_get_digit(igeo7_from_string('0800432'), 5) AS d5;     -- Expected: 2

-- ── Parent ──
SELECT igeo7_to_string(igeo7_parent(igeo7_from_string('0800432'))) AS parent;
-- Expected: 080043

SELECT igeo7_to_string(igeo7_parent_at(igeo7_from_string('0800432'), 3)) AS parent3;
-- Expected: 08004

-- ── Neighbours ──
SELECT igeo7_get_neighbours(igeo7_from_string('0800432')) AS neighbours;
-- Should return a list of 6 UBIGINT values

-- Pretty-print neighbours
SELECT
    unnest(igeo7_get_neighbours(igeo7_from_string('0800432'))) AS raw_n,
    igeo7_to_string(unnest(igeo7_get_neighbours(igeo7_from_string('0800432')))) AS str_n;
-- Expected neighbours: 0800433, 0800651, 0800064, 0800436, 0800430, 0800655

-- ── Single neighbour ──
SELECT igeo7_to_string(igeo7_get_neighbour(igeo7_from_string('0800432'), 1)) AS n1;
-- Expected: 0800433

-- ── Pentagon neighbour (has one invalid) ──
SELECT
    generate_series AS dir,
    igeo7_to_string(igeo7_get_neighbour(igeo7_from_string('0800'), generate_series::INTEGER)) AS neighbour,
    igeo7_is_valid(igeo7_get_neighbour(igeo7_from_string('0800'), generate_series::INTEGER)) AS valid
FROM generate_series(1, 6);

-- ── Bulk usage example (on a table) ──
CREATE TABLE test_cells AS
    SELECT igeo7_from_string(s) AS cell_id
    FROM (VALUES ('0800432'), ('0300613'), ('0300036'), ('080041'), ('0800')) AS t(s);

SELECT
    igeo7_to_string(cell_id) AS cell,
    igeo7_get_resolution(cell_id) AS res,
    igeo7_to_string(igeo7_parent(cell_id)) AS parent,
    igeo7_get_neighbours(cell_id) AS neighbours
FROM test_cells;

DROP TABLE test_cells;

-- ── igeo7_encode ──
-- Round-trip: encode the known digits of '0800432' and read back
SELECT igeo7_to_string(
    igeo7_encode(8, 0,0,4,3,2, 7,7,7,7,7, 7,7,7,7,7, 7,7,7,7,7)
) AS encode_roundtrip;
-- Expected: 0800432

-- Must exactly equal igeo7_from_string for the same cell
SELECT igeo7_encode(8, 0,0,4,3,2, 7,7,7,7,7, 7,7,7,7,7, 7,7,7,7,7)
     = igeo7_from_string('0800432') AS encode_equal;
-- Expected: true

-- Known cell 32023330408103935: base 0, resolution 13
-- digits 1-13: 0,1,6,1,6,1,2,0,6,2,4,1,3  — slots 14-20 = 7
SELECT (igeo7_encode(0, 0,1,6,1,6,1,2,0,6,2,4,1,3, 7,7,7,7,7,7,7)
        = 32023330408103935::UBIGINT)::BOOLEAN AS known_cell_match;
-- Expected: true

-- authalic conversion

-- Test POINT
SELECT 
    'POINT (0 45)'::GEOMETRY as original,
    igeo7_geo_to_authalic(original) as authalic,
    igeo7_authalic_to_geo(authalic) as roundtrip;

-- Test with reference values
SELECT 
    'POINT (0 45)'::GEOMETRY as original,
    igeo7_geo_to_authalic(original) as actual_authalic,
    'POINT (0 44.8717028734)'::GEOMETRY as expected_authalic;

-- Test LINESTRING
SELECT 
    'LINESTRING (0 0, 0 30, 0 60)'::GEOMETRY as original,
    igeo7_geo_to_authalic(original) as authalic;

-- Test POLYGON
SELECT 
    'POLYGON ((0 0, 10 0, 10 10, 0 10, 0 0))'::GEOMETRY as original,
    igeo7_geo_to_authalic(original) as authalic;
