#include "geo_auth.hpp"
#include <duckdb/common/bswap.hpp>
#include <cstring>
#include <stdexcept>

namespace auth {

namespace {

struct WKBReader {
    const char* data;
    uint32_t size;
    uint32_t offset;

    WKBReader(const char* d, uint32_t s) : data(d), size(s), offset(0) {}

    template<typename T>
    T Read() {
        if (offset + sizeof(T) > size) throw std::runtime_error("WKB read out of bounds");
        T val;
        std::memcpy(&val, data + offset, sizeof(T));
        offset += sizeof(T);
        // DuckDB GEOMETRY is little-endian internally
        return duckdb::BSwapIfBE(val);
    }
    
    void Skip(uint32_t bytes) {
        if (offset + bytes > size) throw std::runtime_error("WKB skip out of bounds");
        offset += bytes;
    }
};

struct WKBWriter {
    char* data;
    uint32_t size;
    uint32_t offset;

    WKBWriter(char* d, uint32_t s) : data(d), size(s), offset(0) {}

    template<typename T>
    void Write(T val) {
        if (offset + sizeof(T) > size) throw std::runtime_error("WKB write out of bounds");
        // DuckDB GEOMETRY is little-endian internally
        val = duckdb::BSwapIfBE(val);
        std::memcpy(data + offset, &val, sizeof(T));
        offset += sizeof(T);
    }
};

void TransformVertices(WKBReader& reader, WKBWriter& writer, uint32_t count, uint32_t flag, bool to_authalic) {
    uint32_t stride = 2; // XY
    if (flag == 1 || flag == 2) stride = 3; // XYZ or XYM
    if (flag == 3) stride = 4; // XYZM
    
    for (uint32_t i=0; i<count; ++i) {
        double x = reader.Read<double>();
        double y = reader.Read<double>();
        
        double y_transformed = to_authalic ? geodetic_to_authalic(y) : authalic_to_geodetic(y);
        
        writer.Write<double>(x);
        writer.Write<double>(y_transformed);
        
        for (uint32_t j=2; j<stride; ++j) {
            writer.Write<double>(reader.Read<double>());
        }
    }
}

void TransformRecursive(WKBReader& reader, WKBWriter& writer, bool to_authalic) {
    uint8_t byte_order = reader.Read<uint8_t>();
    writer.Write<uint8_t>(byte_order);
    
    // DuckDB v1.5 core geometry expects byte_order 1 (Little Endian)
    if (byte_order != 1) {
         throw std::runtime_error("Unsupported byte order in DuckDB geometry");
    }
    
    uint32_t meta = reader.Read<uint32_t>();
    writer.Write<uint32_t>(meta);
    
    uint32_t type_id = (meta & 0x0000FFFF) % 1000;
    uint32_t flag_id = (meta & 0x0000FFFF) / 1000;
    
    switch(type_id) {
        case 1: // POINT
            TransformVertices(reader, writer, 1, flag_id, to_authalic);
            break;
        case 2: // LINESTRING
        {
            uint32_t count = reader.Read<uint32_t>();
            writer.Write<uint32_t>(count);
            TransformVertices(reader, writer, count, flag_id, to_authalic);
            break;
        }
        case 3: // POLYGON
        {
            uint32_t rings = reader.Read<uint32_t>();
            writer.Write<uint32_t>(rings);
            for(uint32_t i=0; i<rings; ++i) {
                uint32_t count = reader.Read<uint32_t>();
                writer.Write<uint32_t>(count);
                TransformVertices(reader, writer, count, flag_id, to_authalic);
            }
            break;
        }
        case 4: // MULTIPOINT
        case 5: // MULTILINESTRING
        case 6: // MULTIPOLYGON
        case 7: // GEOMETRYCOLLECTION
        {
            uint32_t parts = reader.Read<uint32_t>();
            writer.Write<uint32_t>(parts);
            for(uint32_t i=0; i<parts; ++i) {
                TransformRecursive(reader, writer, to_authalic);
            }
            break;
        }
        default:
             throw std::runtime_error("Unsupported geometry type");
    }
}

} // namespace

void TransformWKB(const char* input, uint32_t size, char* output, bool to_authalic) {
    WKBReader reader(input, size);
    WKBWriter writer(output, size);
    while (reader.offset < reader.size) {
        TransformRecursive(reader, writer, to_authalic);
    }
}

} // namespace auth
