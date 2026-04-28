#include "authalic.hpp"
#include <cmath>
#include <array>

namespace auth {

namespace {

// POLYNOMIAL_ORDER = 6
constexpr int P_ORDER = 6;

// WGS84 derived constants
constexpr double WGS84_N = WGS84_F / (2.0 - WGS84_F);

// Polynomial coefficients for geodetic to authalic (A19 in Karney 2022)
// Each row is coefficients for C[i] where C[i] = n * horner(n, row)
const double FWD_POLY[P_ORDER][P_ORDER] = {
    {-4.0/3.0, -4.0/45.0, 88.0/315.0, 538.0/4725.0, 20824.0/467775.0, -44732.0/2837835.0},
    {0.0, 34.0/45.0, 8.0/105.0, -2482.0/14175.0, -37192.0/467775.0, -12467764.0/212837625.0},
    {0.0, 0.0, -1532.0/2835.0, -898.0/14175.0, 54968.0/467775.0, 100320856.0/1915538625.0},
    {0.0, 0.0, 0.0, 6007.0/14175.0, 24496.0/467775.0, -5884124.0/70945875.0},
    {0.0, 0.0, 0.0, 0.0, -23356.0/66825.0, -839792.0/19348875.0},
    {0.0, 0.0, 0.0, 0.0, 0.0, 570284222.0/1915538625.0}
};

// Polynomial coefficients for authalic to geodetic (A20 in Karney 2022)
const double INV_POLY[P_ORDER][P_ORDER] = {
    {4.0/3.0, 4.0/45.0, -16.0/35.0, -2582.0/14175.0, 60136.0/467775.0, 28112932.0/212837625.0},
    {0.0, 46.0/45.0, 152.0/945.0, -11966.0/14175.0, -21016.0/51975.0, 251310128.0/638512875.0},
    {0.0, 0.0, 3044.0/2835.0, 3802.0/14175.0, -94388.0/66825.0, -8797648.0/10945935.0},
    {0.0, 0.0, 0.0, 6059.0/4725.0, 41072.0/93555.0, -1472637812.0/638512875.0},
    {0.0, 0.0, 0.0, 0.0, 768272.0/467775.0, 455935736.0/638512875.0},
    {0.0, 0.0, 0.0, 0.0, 0.0, 4210684958.0/1915538625.0}
};

inline double horner(double x, const double* coeffs, int n) {
    double val = coeffs[n - 1];
    for (int i = n - 2; i >= 0; --i) {
        val = std::fma(x, val, coeffs[i]);
    }
    return val;
}

struct FourierCoeffs {
    std::array<double, P_ORDER> fwd;
    std::array<double, P_ORDER> inv;
};

FourierCoeffs compute_wgs84_coeffs() {
    FourierCoeffs res;
    for (int i = 0; i < P_ORDER; ++i) {
        res.fwd[i] = WGS84_N * horner(WGS84_N, FWD_POLY[i], P_ORDER);
        res.inv[i] = WGS84_N * horner(WGS84_N, INV_POLY[i], P_ORDER);
    }
    return res;
}

const FourierCoeffs WGS84_FOURIER = compute_wgs84_coeffs();

inline double fourier_sin(double angle, const std::array<double, P_ORDER>& coeffs) {
    double val = 0.0;
    for (int i = 0; i < P_ORDER; ++i) {
        val = std::fma(coeffs[i], std::sin((i + 1) * angle), val);
    }
    return val;
}

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

constexpr double DEG_TO_RAD = M_PI / 180.0;
constexpr double RAD_TO_DEG = 180.0 / M_PI;

} // namespace

double geodetic_to_authalic(double phi_deg) {
    double phi_rad = phi_deg * DEG_TO_RAD;
    double xi_rad = phi_rad + fourier_sin(2.0 * phi_rad, WGS84_FOURIER.fwd);
    return xi_rad * RAD_TO_DEG;
}

float geodetic_to_authalic(float phi_deg) {
    return static_cast<float>(geodetic_to_authalic(static_cast<double>(phi_deg)));
}

double authalic_to_geodetic(double xi_deg) {
    double xi_rad = xi_deg * DEG_TO_RAD;
    double phi_rad = xi_rad + fourier_sin(2.0 * xi_rad, WGS84_FOURIER.inv);
    return phi_rad * RAD_TO_DEG;
}

float authalic_to_geodetic(float xi_deg) {
    return static_cast<float>(authalic_to_geodetic(static_cast<double>(xi_deg)));
}

void geodetic_to_authalic_bulk(const double* phi_deg, double* xi_deg, size_t count) {
    for (size_t i = 0; i < count; ++i) {
        xi_deg[i] = geodetic_to_authalic(phi_deg[i]);
    }
}

void geodetic_to_authalic_bulk(const float* phi_deg, float* xi_deg, size_t count) {
    for (size_t i = 0; i < count; ++i) {
        xi_deg[i] = geodetic_to_authalic(phi_deg[i]);
    }
}

void authalic_to_geodetic_bulk(const double* xi_deg, double* phi_deg, size_t count) {
    for (size_t i = 0; i < count; ++i) {
        phi_deg[i] = authalic_to_geodetic(xi_deg[i]);
    }
}

void authalic_to_geodetic_bulk(const float* xi_deg, float* phi_deg, size_t count) {
    for (size_t i = 0; i < count; ++i) {
        phi_deg[i] = authalic_to_geodetic(xi_deg[i]);
    }
}

} // namespace auth
