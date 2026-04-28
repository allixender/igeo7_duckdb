#pragma once

#include <vector>
#include <cstdint>

namespace auth {

/**
 * @brief WGS84 authalic conversion constants and functions.
 * 
 * This implementation follows Karney (2022) for geodetic to authalic latitude conversion.
 */

// WGS84 constants
constexpr double WGS84_A = 6378137.0;
constexpr double WGS84_F = 1.0 / 298.257223563;

/**
 * @brief Convert geodetic latitude (phi) to authalic latitude (xi).
 * @param phi_deg Geodetic latitude in degrees.
 * @return Authalic latitude in degrees.
 */
double geodetic_to_authalic(double phi_deg);
float geodetic_to_authalic(float phi_deg);

/**
 * @brief Convert authalic latitude (xi) to geodetic latitude (phi).
 * @param xi_deg Authalic latitude in degrees.
 * @return Geodetic latitude in degrees.
 */
double authalic_to_geodetic(double xi_deg);
float authalic_to_geodetic(float xi_deg);

/**
 * @brief Bulk convert geodetic latitudes to authalic latitudes.
 * @param phi_deg Input geodetic latitudes in degrees.
 * @param xi_deg Output authalic latitudes in degrees.
 * @param count Number of elements to convert.
 */
void geodetic_to_authalic_bulk(const double* phi_deg, double* xi_deg, size_t count);
void geodetic_to_authalic_bulk(const float* phi_deg, float* xi_deg, size_t count);

/**
 * @brief Bulk convert authalic latitudes to geodetic latitudes.
 * @param xi_deg Input authalic latitudes in degrees.
 * @param phi_deg Output geodetic latitudes in degrees.
 * @param count Number of elements to convert.
 */
void authalic_to_geodetic_bulk(const double* xi_deg, double* phi_deg, size_t count);
void authalic_to_geodetic_bulk(const float* xi_deg, float* phi_deg, size_t count);

} // namespace auth
