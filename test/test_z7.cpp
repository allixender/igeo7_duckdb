// Minimal standalone test for the Z7 library (no DuckDB or GTest needed)
#include "library.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>

#define ASSERT_EQ(a, b) do { \
    if ((a) != (b)) { \
        fprintf(stderr, "FAIL line %d: %s != %s\n", __LINE__, #a, #b); \
        failures++; \
    } \
} while(0)

int main() {
    int failures = 0;
    Z7::Z7Configuration config{};

    // ── String round-trip ──
    {
        auto a = Z7::Z7Index("091201");
        ASSERT_EQ(a.str(), std::string("091201"));
    }

    // ── Resolution ──
    {
        ASSERT_EQ(Z7::Z7Index("00").resolution(), 0);
        ASSERT_EQ(Z7::Z7Index("0012").resolution(), 2);
        ASSERT_EQ(Z7::Z7Index("00123").resolution(), 3);
        ASSERT_EQ(Z7::Z7Index("0012345601234560123456").resolution(), 20);
    }

    // ── Neighbours basic ──
    {
        auto a = Z7::Z7Index("0800432");
        auto neig = Z7::neighbors(a, config);
        ASSERT_EQ(neig[0], Z7::Z7Index("0800433"));
        ASSERT_EQ(neig[1], Z7::Z7Index("0800651"));
        ASSERT_EQ(neig[2], Z7::Z7Index("0800064"));
        ASSERT_EQ(neig[3], Z7::Z7Index("0800436"));
        ASSERT_EQ(neig[4], Z7::Z7Index("0800430"));
        ASSERT_EQ(neig[5], Z7::Z7Index("0800655"));
    }

    // ── Pentagon ──
    {
        auto a = Z7::Z7Index("0800");
        auto neig = Z7::neighbors(a, config);
        ASSERT_EQ(neig[0], Z7::Z7Index("0801"));
        ASSERT_EQ(neig[1], Z7::Z7Index("0802"));
        ASSERT_EQ(neig[2], Z7::Z7Index("0803"));
        ASSERT_EQ(neig[3], Z7::Z7Index("0804"));
        ASSERT_EQ(neig[4], Z7::Z7Index::invalid());
        ASSERT_EQ(neig[5], Z7::Z7Index("0806"));
    }

    // ── Base cell 0 ──
    {
        auto a = Z7::Z7Index("00");
        auto neig = Z7::neighbors(a, config);
        ASSERT_EQ(neig[0], Z7::Z7Index("05"));
        ASSERT_EQ(neig[1], Z7::Z7Index::invalid());
        ASSERT_EQ(neig[2], Z7::Z7Index("04"));
        ASSERT_EQ(neig[3], Z7::Z7Index("02"));
        ASSERT_EQ(neig[4], Z7::Z7Index("01"));
        ASSERT_EQ(neig[5], Z7::Z7Index("03"));
    }

    // ── first_non_zero ──
    {
        ASSERT_EQ(Z7::first_non_zero(Z7::Z7Index("0000000")), (size_t)6);
        ASSERT_EQ(Z7::first_non_zero(Z7::Z7Index("1234000")), (size_t)1);
    }

    if (failures == 0) {
        printf("All tests passed!\n");
    } else {
        printf("%d test(s) FAILED\n", failures);
    }
    return failures;
}
