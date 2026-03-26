-- ═══════════════════════════════════════════════════════════════════════════
-- IGEO7 SQL companion macros
--
-- Source this file AFTER loading the extension:
--   LOAD '/path/to/build/igeo7.duckdb_extension';
--   .read /path/to/sql/igeo7_macros.sql
--
-- These macros provide convenience operations that sit on top of the C++
-- scalar functions already built into the extension.  Functions duplicating
-- C++ extension functions (igeo7_get_resolution, igeo7_get_base_cell,
-- igeo7_get_digit, igeo7_parent, igeo7_parent_at, igeo7_to_string,
-- igeo7_from_string, igeo7_get_neighbours, igeo7_get_neighbour,
-- igeo7_first_non_zero, igeo7_is_valid, igeo7_encode) are intentionally
-- absent — use the C++ versions for those.
-- ═══════════════════════════════════════════════════════════════════════════


-- ───────────────────────────────────────────────────────────────────────────
-- igeo7_decode_str(raw UBIGINT) → VARCHAR
--
-- Verbose debug representation: base cell and all 20 digit slots, dot-
-- separated, including trailing padding (7s).  Format: "B-d1.d2...d20"
--
-- Example:
--   SELECT igeo7_decode_str(32023330408103935::UBIGINT);
--   -- '0-0.1.6.1.6.1.2.0.6.2.4.1.3.7.7.7.7.7.7.7'
--
-- For a compact form that omits trailing 7s use igeo7_to_string() from the
-- C++ extension instead.
-- ───────────────────────────────────────────────────────────────────────────
CREATE MACRO igeo7_decode_str(raw) AS
    CONCAT(
        (raw >> 60::UBIGINT) & 15::UBIGINT,
        '-',
        (raw >> 57::UBIGINT) & 7, '.', (raw >> 54::UBIGINT) & 7, '.',
        (raw >> 51::UBIGINT) & 7, '.', (raw >> 48::UBIGINT) & 7, '.',
        (raw >> 45::UBIGINT) & 7, '.', (raw >> 42::UBIGINT) & 7, '.',
        (raw >> 39::UBIGINT) & 7, '.', (raw >> 36::UBIGINT) & 7, '.',
        (raw >> 33::UBIGINT) & 7, '.', (raw >> 30::UBIGINT) & 7, '.',
        (raw >> 27::UBIGINT) & 7, '.', (raw >> 24::UBIGINT) & 7, '.',
        (raw >> 21::UBIGINT) & 7, '.', (raw >> 18::UBIGINT) & 7, '.',
        (raw >> 15::UBIGINT) & 7, '.', (raw >> 12::UBIGINT) & 7, '.',
        (raw >>  9::UBIGINT) & 7, '.', (raw >>  6::UBIGINT) & 7, '.',
        (raw >>  3::UBIGINT) & 7, '.', (raw >>  0::UBIGINT) & 7
    );


-- ───────────────────────────────────────────────────────────────────────────
-- igeo7_encode_at_resolution(base_cell, resolution, d1..d20) → UBIGINT
--
-- Convenience wrapper: encode 20 digits then mask down to the given
-- resolution, filling slots (resolution+1)..20 with 7 (padding).
-- Delegates to the C++ igeo7_encode() and igeo7_parent_at().
--
-- Example (resolution 10, digits 1-10 meaningful, 11-20 ignored):
--   SELECT igeo7_encode_at_resolution(
--       2, 10,
--       3,1,0,5,2,4,6,1,3,0,  -- d1-d10
--       0,0,0,0,0,0,0,0,0,0   -- d11-d20 (masked out)
--   );
-- ───────────────────────────────────────────────────────────────────────────
CREATE MACRO igeo7_encode_at_resolution(
    base_cell, resolution,
    d1,  d2,  d3,  d4,  d5,  d6,  d7,  d8,  d9,  d10,
    d11, d12, d13, d14, d15, d16, d17, d18, d19, d20
) AS
    igeo7_parent_at(
        igeo7_encode(
            base_cell,
            d1,  d2,  d3,  d4,  d5,  d6,  d7,  d8,  d9,  d10,
            d11, d12, d13, d14, d15, d16, d17, d18, d19, d20
        ),
        resolution
    );


-- ───────────────────────────────────────────────────────────────────────────
-- String-domain helpers  (operate on compact Z7 strings, not packed integers)
--
-- These are lightweight wrappers around DuckDB string slicing.  They are
-- intentionally kept in SQL because they are O(string_length), not
-- O(million_rows) hot-path operations.
-- ───────────────────────────────────────────────────────────────────────────

-- igeo7_string_parent(s VARCHAR) → VARCHAR
-- Drop the last digit character to get the parent cell string.
-- Equivalent to igeo7_to_string(igeo7_parent(igeo7_from_string(s))).
-- Example: igeo7_string_parent('0800432') → '080043'
CREATE MACRO igeo7_string_parent(s) AS
    s[1:LENGTH(s) - 1];

-- igeo7_string_local_pos(s VARCHAR) → VARCHAR
-- Return the last digit character (local position within the parent).
-- Values '0'..'6'; '7' would indicate padding (shouldn't appear in valid strings).
-- Example: igeo7_string_local_pos('0800432') → '2'
CREATE MACRO igeo7_string_local_pos(s) AS
    s[LENGTH(s):LENGTH(s)];

-- igeo7_string_is_center(s VARCHAR) → BOOLEAN
-- True when the cell occupies the center position within its parent
-- (last digit == '0', i.e. the hex that overlaps the parent centroid).
-- Example: igeo7_string_is_center('080040') → true
CREATE MACRO igeo7_string_is_center(s) AS
    s[LENGTH(s):LENGTH(s)] = '0';
