#include "mobopt/domain/l3_filter.hpp"

#include <array>
#include <cmath>
#include <gtest/gtest.h>

namespace mobopt::domain {
namespace {

TEST(L3FilterTest, DefaultAndClampedCoefficients) {
    const L3Filter default_filter;
    EXPECT_EQ(default_filter.filter_coeff_k(), 4);
    EXPECT_DOUBLE_EQ(default_filter.alpha(), 0.5);
    EXPECT_FALSE(default_filter.value().has_value());

    const L3Filter neg_k(-5);
    EXPECT_EQ(neg_k.filter_coeff_k(), 0);
    EXPECT_DOUBLE_EQ(neg_k.alpha(), 1.0);

    const L3Filter huge_k(99);
    EXPECT_EQ(huge_k.filter_coeff_k(), 19);
    EXPECT_NEAR(huge_k.alpha(), std::pow(0.5, 19.0 / 4.0), 1e-12);
}

TEST(L3FilterTest, BypassWhenKIsZero) {
    L3Filter filter(0);
    EXPECT_DOUBLE_EQ(filter.update(-80.0), -80.0);
    EXPECT_DOUBLE_EQ(filter.update(-95.5), -95.5);
    EXPECT_DOUBLE_EQ(filter.update(-70.0), -70.0);
}

TEST(L3FilterTest, LinearDomainFilteringMatchesExactMwFormula) {
    L3Filter filter_k4(4);  // alpha = 0.5
    L3Filter filter_k8(8);  // alpha = 0.25 (slower response)

    constexpr std::array<double, 5> kSamples = {-80.0, -90.0, -85.0, -78.0, -100.0};
    double ref_dbm = kSamples[0];

    for (std::size_t i = 0; i < kSamples.size(); ++i) {
        const double out_k4 = filter_k4.update(kSamples[i]);
        const double out_k8 = filter_k8.update(kSamples[i]);

        if (i > 0) {
            const double ref_mw = 0.5 * dbm_to_mw(ref_dbm) + 0.5 * dbm_to_mw(kSamples[i]);
            ref_dbm = mw_to_dbm(ref_mw);
        }
        EXPECT_NEAR(out_k4, ref_dbm, 1e-9);

        // After the first drop (-80 -> -90), higher k retains more of the previous value
        if (i == 1) {
            EXPECT_GT(out_k8, out_k4);
        }
    }

    filter_k4.reset();
    EXPECT_FALSE(filter_k4.value().has_value());
    EXPECT_DOUBLE_EQ(filter_k4.update(-72.0), -72.0);
}

TEST(L3FilterTest, BankTracksMultipleCellsAndRejectsInvalidId) {
    L3FilterBank bank(4);
    EXPECT_EQ(bank.size(), 0U);
    EXPECT_FALSE(bank.update(kInvalidCellId, -80.0).has_value());
    EXPECT_FALSE(bank.get(kInvalidCellId).has_value());
    EXPECT_FALSE(bank.remove(kInvalidCellId));

    const auto c1_first = bank.update(1, -80.0);
    const auto c2_first = bank.update(2, -90.0);
    ASSERT_TRUE(c1_first.has_value());
    ASSERT_TRUE(c2_first.has_value());
    EXPECT_DOUBLE_EQ(c1_first.value_or(0.0), -80.0);
    EXPECT_DOUBLE_EQ(c2_first.value_or(0.0), -90.0);
    EXPECT_EQ(bank.size(), 2U);

    // Updating cell 1 must not disturb cell 2
    const auto c1_second = bank.update(1, -90.0);
    ASSERT_TRUE(c1_second.has_value());
    EXPECT_NEAR(c1_second.value_or(0.0), -82.5964, 1e-4);

    const auto c2_cached = bank.get(2);
    ASSERT_TRUE(c2_cached.has_value());
    EXPECT_DOUBLE_EQ(c2_cached.value_or(0.0), -90.0);

    EXPECT_TRUE(bank.remove(1));
    EXPECT_FALSE(bank.remove(1));
    EXPECT_EQ(bank.size(), 1U);
    EXPECT_FALSE(bank.get(1).has_value());

    bank.reset();
    EXPECT_EQ(bank.size(), 0U);
    EXPECT_FALSE(bank.get(2).has_value());
}

TEST(L3FilterTest, BankRespectsFixedCapacityAndReusesFreedSlot) {
    L3FilterBank bank(4);

    for (std::size_t i = 0; i < L3FilterBank::capacity(); ++i) {
        const auto cell_id = static_cast<CellId>(i + 1U);
        const auto result = bank.update(cell_id, -85.0);
        ASSERT_TRUE(result.has_value());
    }
    EXPECT_EQ(bank.size(), L3FilterBank::capacity());

    // Inserting a new cell beyond fixed capacity must fail gracefully
    EXPECT_FALSE(bank.update(100, -75.0).has_value());
    EXPECT_EQ(bank.size(), L3FilterBank::capacity());

    // Updating an existing cell while full must still succeed
    const auto updated_existing = bank.update(5, -75.0);
    ASSERT_TRUE(updated_existing.has_value());
    EXPECT_GT(updated_existing.value_or(0.0), -85.0);

    // Removing one cell frees a slot for a new cell
    EXPECT_TRUE(bank.remove(5));
    const auto inserted_new = bank.update(100, -75.0);
    ASSERT_TRUE(inserted_new.has_value());
    EXPECT_DOUBLE_EQ(inserted_new.value_or(0.0), -75.0);
    EXPECT_EQ(bank.size(), L3FilterBank::capacity());
}

}  // namespace
}  // namespace mobopt::domain