#pragma once

#include <duckdb.hpp>
#include "authalic.hpp"

namespace auth {

/**
 * @brief Transform a WKB-encoded geometry by applying authalic conversion to all latitudes.
 * 
 * @param input Pointer to the input WKB data.
 * @param size Size of the input WKB data in bytes.
 * @param output Pointer to the output buffer (must be at least 'size' bytes).
 * @param to_authalic If true, geodetic -> authalic. If false, authalic -> geodetic.
 */
void TransformWKB(const char* input, uint32_t size, char* output, bool to_authalic);

} // namespace auth
