// SPDX-License-Identifier: MIT
// DuckDB extension for IGEO7/Z7 spatial indexing functions

// #include "duckdb.hpp"
#include <duckdb.hpp>
#include "duckdb/common/exception.hpp"
#include "duckdb/function/scalar_function.hpp"
#include "duckdb/main/extension/extension_loader.hpp"
#include "duckdb/common/vector_operations/generic_executor.hpp"

#include "z7/library.h"
#include "auth/authalic.hpp"
#include "auth/geo_auth.hpp"

#include <array>
#include <cstring>
#include <string>

namespace duckdb {

// ─────────────────────────────────────────────────────────────────────────────
// Shared config instance (stateless, default Z7 configuration)
// ─────────────────────────────────────────────────────────────────────────────
static const Z7::Z7Configuration DEFAULT_CONFIG{};

// ─────────────────────────────────────────────────────────────────────────────
// igeo7_geo_to_authalic(GEOMETRY) → GEOMETRY
// ─────────────────────────────────────────────────────────────────────────────
static void GeoToAuthalicFunction(DataChunk &args, ExpressionState &state, Vector &result) {
	auto &input = args.data[0];
	UnaryExecutor::Execute<string_t, string_t>(input, result, args.size(), [&](string_t wkb) {
		auto size = wkb.GetSize();
		auto result_wkb = StringVector::EmptyString(result, size);
		auth::TransformWKB(wkb.GetData(), size, result_wkb.GetDataWriteable(), true);
		result_wkb.Finalize();
		return result_wkb;
	});
}

// ─────────────────────────────────────────────────────────────────────────────
// igeo7_authalic_to_geo(GEOMETRY) → GEOMETRY
// ─────────────────────────────────────────────────────────────────────────────
static void GeoFromAuthalicFunction(DataChunk &args, ExpressionState &state, Vector &result) {
	auto &input = args.data[0];
	UnaryExecutor::Execute<string_t, string_t>(input, result, args.size(), [&](string_t wkb) {
		auto size = wkb.GetSize();
		auto result_wkb = StringVector::EmptyString(result, size);
		auth::TransformWKB(wkb.GetData(), size, result_wkb.GetDataWriteable(), false);
		result_wkb.Finalize();
		return result_wkb;
	});
}

// ─────────────────────────────────────────────────────────────────────────────
// igeo7_get_resolution(UBIGINT) → INTEGER
// ─────────────────────────────────────────────────────────────────────────────
static void GetResolutionFunction(DataChunk &args, ExpressionState &state, Vector &result) {
    auto &input = args.data[0];
    UnaryExecutor::Execute<uint64_t, int32_t>(input, result, args.size(), [](uint64_t raw) {
        Z7::Z7Index idx(raw);
        return idx.resolution();
    });
}

// ─────────────────────────────────────────────────────────────────────────────
// igeo7_get_base_cell(UBIGINT) → UTINYINT
// ─────────────────────────────────────────────────────────────────────────────
static void GetBaseCellFunction(DataChunk &args, ExpressionState &state, Vector &result) {
    auto &input = args.data[0];
    UnaryExecutor::Execute<uint64_t, uint8_t>(input, result, args.size(), [](uint64_t raw) {
        Z7::Z7Index idx(raw);
        return static_cast<uint8_t>(idx.hierarchy.base);
    });
}

// ─────────────────────────────────────────────────────────────────────────────
// igeo7_get_digit(UBIGINT, INTEGER) → UTINYINT
// ─────────────────────────────────────────────────────────────────────────────
static void GetDigitFunction(DataChunk &args, ExpressionState &state, Vector &result) {
    auto &raw_vec = args.data[0];
    auto &pos_vec = args.data[1];
    BinaryExecutor::Execute<uint64_t, int32_t, uint8_t>(raw_vec, pos_vec, result, args.size(),
        [](uint64_t raw, int32_t pos) -> uint8_t {
            if (pos < 1 || pos > 20) return 7;
            Z7::Z7Index idx(raw);
            return static_cast<uint8_t>(*idx[pos]);
        });
}

// ─────────────────────────────────────────────────────────────────────────────
// igeo7_parent_at(UBIGINT, INTEGER) → UBIGINT
// ─────────────────────────────────────────────────────────────────────────────
static void ParentAtFunction(DataChunk &args, ExpressionState &state, Vector &result) {
    auto &raw_vec = args.data[0];
    auto &res_vec = args.data[1];
    BinaryExecutor::Execute<uint64_t, int32_t, uint64_t>(raw_vec, res_vec, result, args.size(),
        [](uint64_t raw, int32_t resolution) -> uint64_t {
            if (resolution < 0) resolution = 0;
            if (resolution > 20) resolution = 20;
            Z7::Z7Index idx(raw);
            Z7::Z7Index parent;
            parent.hierarchy.base = idx.hierarchy.base;
            // Copy digits up to resolution
            for (int i = 1; i <= resolution; i++) {
                parent[i] = *idx[i];
            }
            // Fill rest with 7
            for (int i = resolution + 1; i <= 20; i++) {
                parent[i] = 7;
            }
            return parent.index;
        });
}

// ─────────────────────────────────────────────────────────────────────────────
// igeo7_parent(UBIGINT) → UBIGINT  (go one level up)
// ─────────────────────────────────────────────────────────────────────────────
static void ParentFunction(DataChunk &args, ExpressionState &state, Vector &result) {
    auto &input = args.data[0];
    UnaryExecutor::Execute<uint64_t, uint64_t>(input, result, args.size(), [](uint64_t raw) {
        Z7::Z7Index idx(raw);
        int res = idx.resolution();
        int target = res > 0 ? res - 1 : 0;
        Z7::Z7Index parent;
        parent.hierarchy.base = idx.hierarchy.base;
        for (int i = 1; i <= target; i++) {
            parent[i] = *idx[i];
        }
        for (int i = target + 1; i <= 20; i++) {
            parent[i] = 7;
        }
        return parent.index;
    });
}

// ─────────────────────────────────────────────────────────────────────────────
// igeo7_to_string(UBIGINT) → VARCHAR
// ─────────────────────────────────────────────────────────────────────────────
static void ToStringFunction(DataChunk &args, ExpressionState &state, Vector &result) {
    auto &input = args.data[0];
    UnaryExecutor::Execute<uint64_t, string_t>(input, result, args.size(), [&](uint64_t raw) {
        Z7::Z7Index idx(raw);
        std::string s = idx.str();
        return StringVector::AddString(result, s);
    });
}

// ─────────────────────────────────────────────────────────────────────────────
// igeo7_from_string(VARCHAR) → UBIGINT
// ─────────────────────────────────────────────────────────────────────────────
static void FromStringFunction(DataChunk &args, ExpressionState &state, Vector &result) {
    auto &input = args.data[0];
    UnaryExecutor::Execute<string_t, uint64_t>(input, result, args.size(), [](string_t s) {
        Z7::Z7Index idx(s.GetString());
        return idx.index;
    });
}

// ─────────────────────────────────────────────────────────────────────────────
// igeo7_get_neighbours(UBIGINT) → UBIGINT[6]
// Returns an array of 6 neighbour indices. Invalid neighbours = UINT64_MAX.
// ─────────────────────────────────────────────────────────────────────────────
static void GetNeighboursFunction(DataChunk &args, ExpressionState &state, Vector &result) {
    auto &input = args.data[0];
    auto count = args.size();

    // Flatten so FlatVector::GetData is safe regardless of how the optimizer
    // calls us (e.g. constant-folding passes a CONSTANT_VECTOR).
    input.Flatten(count);

    // result is a LIST vector of UBIGINT, fixed size 6
    auto *list_entries = ListVector::GetData(result);
    auto &child = ListVector::GetEntry(result);
    ListVector::SetListSize(result, count * 6);

    auto input_data = FlatVector::GetData<uint64_t>(input);
    auto child_data = FlatVector::GetData<uint64_t>(child);
    auto &input_validity = FlatVector::Validity(input);

    for (idx_t i = 0; i < count; i++) {
        list_entries[i].offset = i * 6;
        list_entries[i].length = 6;

        if (!input_validity.RowIsValid(i)) {
            for (int j = 0; j < 6; j++) {
                child_data[i * 6 + j] = std::numeric_limits<uint64_t>::max();
            }
            continue;
        }

        Z7::Z7Index idx(input_data[i]);
        auto neighbours = Z7::neighbors(idx, DEFAULT_CONFIG);

        for (int j = 0; j < 6; j++) {
            child_data[i * 6 + j] = neighbours[j].index;
        }
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// igeo7_get_neighbour(UBIGINT, INTEGER) → UBIGINT
// Returns single neighbour in direction 1-6. Invalid = UINT64_MAX.
// ─────────────────────────────────────────────────────────────────────────────
static void GetNeighbourFunction(DataChunk &args, ExpressionState &state, Vector &result) {
    auto &raw_vec = args.data[0];
    auto &dir_vec = args.data[1];
    BinaryExecutor::Execute<uint64_t, int32_t, uint64_t>(raw_vec, dir_vec, result, args.size(),
        [](uint64_t raw, int32_t direction) -> uint64_t {
            if (direction < 1 || direction > 6) {
                return std::numeric_limits<uint64_t>::max();
            }
            Z7::Z7Index idx(raw);
            auto neighbours = Z7::neighbors(idx, DEFAULT_CONFIG);
            return neighbours[direction - 1].index;
        });
}

// ─────────────────────────────────────────────────────────────────────────────
// igeo7_first_non_zero(UBIGINT) → INTEGER
// ─────────────────────────────────────────────────────────────────────────────
static void FirstNonZeroFunction(DataChunk &args, ExpressionState &state, Vector &result) {
    auto &input = args.data[0];
    UnaryExecutor::Execute<uint64_t, int32_t>(input, result, args.size(), [](uint64_t raw) {
        Z7::Z7Index idx(raw);
        return static_cast<int32_t>(Z7::first_non_zero(idx));
    });
}

// ─────────────────────────────────────────────────────────────────────────────
// igeo7_is_valid(UBIGINT) → BOOLEAN
// Check if an index is not UINT64_MAX (the invalid sentinel)
// ─────────────────────────────────────────────────────────────────────────────
static void IsValidFunction(DataChunk &args, ExpressionState &state, Vector &result) {
    auto &input = args.data[0];
    UnaryExecutor::Execute<uint64_t, bool>(input, result, args.size(), [](uint64_t raw) {
        return raw != std::numeric_limits<uint64_t>::max();
    });
}

// ─────────────────────────────────────────────────────────────────────────────
// igeo7_encode(UTINYINT base_cell, UTINYINT d1..d20) → UBIGINT
//
// Pack a base cell (0–11) and exactly 20 three-bit digit slots (each 0–7)
// into the canonical 64-bit Z7 index.
//
// Bit layout (MSB → LSB):
//   [63:60]  base cell  (4 bits)
//   [59:57]  digit  1   (3 bits)
//   [56:54]  digit  2
//   ...
//   [ 2: 0]  digit 20   (3 bits)
//
// Use digit value 7 for every slot beyond the desired resolution.
// Values are masked to their field widths (base & 0x0F, digit & 0x07)
// so callers do not need to range-check before calling.
//
// Example — resolution-5 cell:
//   igeo7_encode(8, 0,0,4,3,2, 7,7,7,7,7, 7,7,7,7,7, 7,7,7,7,7)
//   → same packed integer as igeo7_from_string('0800432')
// ─────────────────────────────────────────────────────────────────────────────
static void EncodeFunction(DataChunk &args, ExpressionState &state, Vector &result) {
    static constexpr int N_DIGITS = 20;
    // Bit offset of the LSB of each digit slot, d1 first.
    static constexpr int shifts[N_DIGITS] = {
        57, 54, 51, 48, 45, 42, 39, 36, 33, 30,
        27, 24, 21, 18, 15, 12,  9,  6,  3,  0
    };

    const idx_t count = args.size();
    result.SetVectorType(VectorType::FLAT_VECTOR);
    auto *result_data         = FlatVector::GetData<uint64_t>(result);
    auto &result_validity     = FlatVector::Validity(result);

    // Unified format lets us handle flat, constant, and dictionary vectors
    // with the same code path.
    // Read each argument as int64 regardless of whether the overload bound
    // UTINYINT or INTEGER columns — values are masked to field width below.
    auto read_val = [](const UnifiedVectorFormat &fmt, idx_t row_idx) -> int64_t {
        if (fmt.physical_type == PhysicalType::UINT8) {
            return static_cast<int64_t>(UnifiedVectorFormat::GetData<uint8_t>(fmt)[row_idx]);
        }
        return static_cast<int64_t>(UnifiedVectorFormat::GetData<int32_t>(fmt)[row_idx]);
    };

    UnifiedVectorFormat base_fmt;
    args.data[0].ToUnifiedFormat(count, base_fmt);

    UnifiedVectorFormat digit_fmt[N_DIGITS];
    for (int k = 0; k < N_DIGITS; k++) {
        args.data[k + 1].ToUnifiedFormat(count, digit_fmt[k]);
    }

    for (idx_t i = 0; i < count; i++) {
        const idx_t base_idx = base_fmt.sel->get_index(i);
        if (!base_fmt.validity.RowIsValid(base_idx)) {
            result_validity.SetInvalid(i);
            continue;
        }

        uint64_t packed = static_cast<uint64_t>(read_val(base_fmt, base_idx) & 0x0FL) << 60;
        bool any_null = false;

        for (int k = 0; k < N_DIGITS; k++) {
            const idx_t dk = digit_fmt[k].sel->get_index(i);
            if (!digit_fmt[k].validity.RowIsValid(dk)) {
                any_null = true;
                break;
            }
            packed |= static_cast<uint64_t>(read_val(digit_fmt[k], dk) & 0x07L) << shifts[k];
        }

        if (any_null) {
            result_validity.SetInvalid(i);
        } else {
            result_data[i] = packed;
        }
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Extension entry point
// ─────────────────────────────────────────────────────────────────────────────
static void LoadInternal(ExtensionLoader &loader) {
    // igeo7_geo_to_authalic(GEOMETRY) → GEOMETRY
    loader.RegisterFunction(
        ScalarFunction("igeo7_geo_to_authalic", {LogicalType::GEOMETRY()}, LogicalType::GEOMETRY(), GeoToAuthalicFunction));

    // igeo7_authalic_to_geo(GEOMETRY) → GEOMETRY
    loader.RegisterFunction(
        ScalarFunction("igeo7_authalic_to_geo", {LogicalType::GEOMETRY()}, LogicalType::GEOMETRY(), GeoFromAuthalicFunction));

    // igeo7_get_resolution(UBIGINT) → INTEGER
    loader.RegisterFunction(
        ScalarFunction("igeo7_get_resolution", {LogicalType::UBIGINT}, LogicalType::INTEGER, GetResolutionFunction));

    // igeo7_get_base_cell(UBIGINT) → UTINYINT
    loader.RegisterFunction(
        ScalarFunction("igeo7_get_base_cell", {LogicalType::UBIGINT}, LogicalType::UTINYINT, GetBaseCellFunction));

    // igeo7_get_digit(UBIGINT, INTEGER) → UTINYINT
    loader.RegisterFunction(
        ScalarFunction("igeo7_get_digit", {LogicalType::UBIGINT, LogicalType::INTEGER}, LogicalType::UTINYINT, GetDigitFunction));

    // igeo7_parent_at(UBIGINT, INTEGER) → UBIGINT
    loader.RegisterFunction(
        ScalarFunction("igeo7_parent_at", {LogicalType::UBIGINT, LogicalType::INTEGER}, LogicalType::UBIGINT, ParentAtFunction));

    // igeo7_parent(UBIGINT) → UBIGINT
    loader.RegisterFunction(
        ScalarFunction("igeo7_parent", {LogicalType::UBIGINT}, LogicalType::UBIGINT, ParentFunction));

    // igeo7_to_string(UBIGINT) → VARCHAR
    loader.RegisterFunction(
        ScalarFunction("igeo7_to_string", {LogicalType::UBIGINT}, LogicalType::VARCHAR, ToStringFunction));

    // igeo7_from_string(VARCHAR) → UBIGINT
    loader.RegisterFunction(
        ScalarFunction("igeo7_from_string", {LogicalType::VARCHAR}, LogicalType::UBIGINT, FromStringFunction));

    // igeo7_get_neighbours(UBIGINT) → UBIGINT[]
    loader.RegisterFunction(ScalarFunction("igeo7_get_neighbours", {LogicalType::UBIGINT},
        LogicalType::LIST(LogicalType::UBIGINT), GetNeighboursFunction));

    // igeo7_get_neighbour(UBIGINT, INTEGER) → UBIGINT
    loader.RegisterFunction(
        ScalarFunction("igeo7_get_neighbour", {LogicalType::UBIGINT, LogicalType::INTEGER}, LogicalType::UBIGINT, GetNeighbourFunction));

    // igeo7_first_non_zero(UBIGINT) → INTEGER
    loader.RegisterFunction(
        ScalarFunction("igeo7_first_non_zero", {LogicalType::UBIGINT}, LogicalType::INTEGER, FirstNonZeroFunction));

    // igeo7_is_valid(UBIGINT) → BOOLEAN
    loader.RegisterFunction(
        ScalarFunction("igeo7_is_valid", {LogicalType::UBIGINT}, LogicalType::BOOLEAN, IsValidFunction));

    // igeo7_encode(base, d1..d20) → UBIGINT
    // Two overloads: UTINYINT (typed columns) and INTEGER (untyped literals).
    // Both mask field values internally so no range-check is required by callers.
    for (auto digit_type : {LogicalType::UTINYINT, LogicalType::INTEGER}) {
        vector<LogicalType> encode_args;
        encode_args.reserve(21);
        encode_args.push_back(digit_type); // base_cell
        for (int i = 0; i < 20; i++) {
            encode_args.push_back(digit_type); // d1..d20
        }
        loader.RegisterFunction(
            ScalarFunction("igeo7_encode", std::move(encode_args), LogicalType::UBIGINT, EncodeFunction));
    }
}

} // namespace duckdb

extern "C" {

DUCKDB_CPP_EXTENSION_ENTRY(igeo7, loader) {
    duckdb::LoadInternal(loader);
}

}

#ifndef DUCKDB_EXTENSION_MAIN
#error DUCKDB_EXTENSION_MAIN must be defined
#endif
