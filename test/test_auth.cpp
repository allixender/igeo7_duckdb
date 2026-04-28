#include "../src/auth/authalic.hpp"
#include <iostream>
#include <vector>
#include <cmath>
#include <iomanip>

bool approx_equal(double a, double b, double eps = 1e-8) {
    return std::abs(a - b) < eps;
}

int main() {
    std::vector<double> test_latitudes = {-90.0, -45.0, 0.0, 30.0, 58.39714590, 60.0, 89.9999, 90.0};
    std::vector<double> expected_authalic = {-90.0, -44.87170287, 0.0, 29.88899703, 58.28252559, 59.88878556, 89.99989955, 90.0};

    bool all_passed = true;

    std::cout << std::fixed << std::setprecision(10);
    std::cout << "Running Geodetic to Authalic tests..." << std::endl;
    for (size_t i = 0; i < test_latitudes.size(); ++i) {
        double phi = test_latitudes[i];
        double expected = expected_authalic[i];
        double actual = auth::geodetic_to_authalic(phi);

        if (!approx_equal(actual, expected, 1e-7)) {
            std::cout << "FAIL: phi=" << phi << ", expected=" << expected << ", actual=" << actual << std::endl;
            all_passed = false;
        } else {
            std::cout << "PASS: phi=" << phi << ", actual=" << actual << std::endl;
        }
    }

    std::cout << "\nRunning Authalic to Geodetic tests..." << std::endl;
    for (size_t i = 0; i < expected_authalic.size(); ++i) {
        double xi = expected_authalic[i];
        double expected = test_latitudes[i];
        double actual = auth::authalic_to_geodetic(xi);

        if (!approx_equal(actual, expected, 1e-7)) {
            std::cout << "FAIL: xi=" << xi << ", expected=" << expected << ", actual=" << actual << std::endl;
            all_passed = false;
        } else {
            std::cout << "PASS: xi=" << xi << ", actual=" << actual << std::endl;
        }
    }

    std::cout << "\nRunning Round-trip tests..." << std::endl;
    for (double phi : test_latitudes) {
        double xi = auth::geodetic_to_authalic(phi);
        double round_trip = auth::authalic_to_geodetic(xi);

        if (!approx_equal(phi, round_trip, 1e-9)) {
            std::cout << "FAIL Round-trip: phi=" << phi << ", round_trip=" << round_trip << ", diff=" << std::abs(phi - round_trip) << std::endl;
            all_passed = false;
        } else {
            std::cout << "PASS Round-trip: phi=" << phi << ", round_trip=" << round_trip << std::endl;
        }
    }

    if (all_passed) {
        std::cout << "\nALL DOUBLE TESTS PASSED!" << std::endl;
    } else {
        std::cout << "\nSOME DOUBLE TESTS FAILED!" << std::endl;
        return 1;
    }

    std::cout << "\nRunning Float tests..." << std::endl;
    for (size_t i = 0; i < test_latitudes.size(); ++i) {
        float phi = static_cast<float>(test_latitudes[i]);
        float expected = static_cast<float>(expected_authalic[i]);
        float actual = auth::geodetic_to_authalic(phi);

        if (std::abs(actual - expected) > 1e-6f) {
            std::cout << "FAIL Float: phi=" << phi << ", expected=" << expected << ", actual=" << actual << std::endl;
            all_passed = false;
        } else {
            std::cout << "PASS Float: phi=" << phi << ", actual=" << actual << std::endl;
        }
    }

    if (all_passed) {
        std::cout << "\nALL TESTS PASSED!" << std::endl;
        return 0;
    } else {
        std::cout << "\nSOME TESTS FAILED!" << std::endl;
        return 1;
    }
}
