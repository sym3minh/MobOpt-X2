#include "mobopt/domain/radio_channel.hpp"

#include <cmath>
#include <gtest/gtest.h>
#include <vector>

namespace mobopt::domain {
namespace {

TEST(RadioChannelTest, DistanceAndPathLossMonotonicityAndClamp) {
    EXPECT_DOUBLE_EQ(distance_2d_m({0.0, 0.0}, {3.0, 4.0}), 5.0);

    // Distances below min_distance_m must clamp to min_distance_m
    const double pl_five = compute_path_loss_db(5.0, 2100.0, 3.5, 10.0);
    const double pl_zero = compute_path_loss_db(0.0, 2100.0, 3.5, 10.0);
    const double pl_ten = compute_path_loss_db(10.0, 2100.0, 3.5, 10.0);
    EXPECT_DOUBLE_EQ(pl_zero, pl_ten);
    EXPECT_DOUBLE_EQ(pl_five, pl_ten);

    // A 10x increase in distance adds 10 * gamma dB (35 dB for gamma = 3.5)
    const double pl_100m = compute_path_loss_db(100.0, 2100.0, 3.5, 10.0);
    const double pl_1000m = compute_path_loss_db(1000.0, 2100.0, 3.5, 10.0);
    EXPECT_NEAR(pl_1000m - pl_100m, 35.0, 1e-9);

    // Higher carrier frequency yields higher path loss
    const double pl_900mhz = compute_path_loss_db(100.0, 900.0, 3.5, 10.0);
    EXPECT_GT(pl_100m, pl_900mhz);
}

TEST(RadioChannelTest, SinrViaDbSumMatchesAnalyticalValues) {
    // Noise-limited case (no interferers)
    EXPECT_DOUBLE_EQ(compute_sinr_db(-80.0, {}, -104.0), 24.0);

    // Two equal -90 dBm interferers sum to -86.9897 dBm (noise at -140 dBm is negligible)
    const double sinr_two = compute_sinr_db(-80.0, {-90.0, -90.0}, -140.0);
    EXPECT_NEAR(sinr_two, 6.9897, 1e-3);

    // Order of interferers must not change SINR
    const double sinr_ab = compute_sinr_db(-80.0, {-90.0, -95.0}, -104.0);
    const double sinr_ba = compute_sinr_db(-80.0, {-95.0, -90.0}, -104.0);
    EXPECT_NEAR(sinr_ab, sinr_ba, 1e-9);
}

TEST(RadioChannelTest, ShadowFadingDeterministicAndOrderIndependent) {
    const RadioChannelConfig cfg{};
    RadioChannel ch_a(cfg, 12345);
    RadioChannel ch_b(cfg, 12345);

    std::vector<double> seq_a_link1;
    std::vector<double> seq_a_link2;
    for (int i = 0; i < 5; ++i) {
        seq_a_link1.push_back(ch_a.sample_shadow_fading_db(1, 10, 5.0));
        seq_a_link2.push_back(ch_a.sample_shadow_fading_db(2, 20, 5.0));
    }

    // Call links in reverse order on ch_b; per-link streams must remain identical
    std::vector<double> seq_b_link1;
    std::vector<double> seq_b_link2;
    for (int i = 0; i < 5; ++i) {
        seq_b_link2.push_back(ch_b.sample_shadow_fading_db(2, 20, 5.0));
        seq_b_link1.push_back(ch_b.sample_shadow_fading_db(1, 10, 5.0));
    }

    EXPECT_EQ(seq_a_link1, seq_b_link1);
    EXPECT_EQ(seq_a_link2, seq_b_link2);

    // Resetting must reproduce the exact same sequence from step 0
    ch_a.reset();
    EXPECT_DOUBLE_EQ(ch_a.sample_shadow_fading_db(1, 10, 5.0), seq_a_link1[0]);

    // Swapped (ue_id, cell_id) pairs must produce distinct seeds
    EXPECT_NE(ch_a.sample_shadow_fading_db(1, 2, 5.0), ch_a.sample_shadow_fading_db(2, 1, 5.0));
}

TEST(RadioChannelTest, ShadowFadingStationaryAndZeroSigma) {
    RadioChannel ch(RadioChannelConfig{}, 99);
    const double initial = ch.sample_shadow_fading_db(1, 1, 0.0);
    EXPECT_DOUBLE_EQ(ch.sample_shadow_fading_db(1, 1, 0.0), initial);
    EXPECT_DOUBLE_EQ(ch.sample_shadow_fading_db(1, 1, -1.0), initial);

    // Zero sigma disables shadow fading without triggering UB
    RadioChannelConfig zero_sigma_cfg{};
    zero_sigma_cfg.shadow_sigma_db = 0.0;
    RadioChannel deterministic_ch(zero_sigma_cfg, 99);
    EXPECT_DOUBLE_EQ(deterministic_ch.sample_shadow_fading_db(1, 1, 10.0), 0.0);
    EXPECT_DOUBLE_EQ(deterministic_ch.sample_shadow_fading_db(1, 1, 10.0), 0.0);
}

TEST(RadioChannelTest, GudmundsonSpatialCorrelationBehavior) {
    RadioChannelConfig cfg{};
    cfg.shadow_sigma_db = 4.0;
    cfg.decorrelation_dist_m = 50.0;

    auto estimate_lag1_corr = [&](double step_m) {
        RadioChannel ch(cfg, 777);
        double prev = ch.sample_shadow_fading_db(1, 1, 0.0);
        double sum_xy = 0.0;
        double sum_xx = 0.0;
        constexpr int kSteps = 2000;
        for (int i = 0; i < kSteps; ++i) {
            const double curr = ch.sample_shadow_fading_db(1, 1, step_m);
            sum_xy += prev * curr;
            sum_xx += prev * prev;
            prev = curr;
        }
        return sum_xy / sum_xx;
    };

    // Small step (1 m << 50 m) should have strong autocorrelation (~0.98)
    EXPECT_GT(estimate_lag1_corr(1.0), 0.90);
    // Large step (500 m >> 50 m) should be nearly uncorrelated (~0.0)
    EXPECT_LT(std::abs(estimate_lag1_corr(500.0)), 0.15);
}

TEST(RadioChannelTest, ComputeRsrpAppliesAndClampsTerrainLoss) {
    RadioChannelConfig cfg{};
    cfg.shadow_sigma_db = 0.0;
    RadioChannel ch(cfg, 42);

    const CellConfig cell{1, {0.0, 0.0}, 46.0, 2100.0};
    const Position2D ue_pos{100.0, 0.0};

    const double rsrp_flat = ch.compute_rsrp_dbm(1, ue_pos, cell, 0.0, 0.0);
    const double rsrp_hill = ch.compute_rsrp_dbm(1, ue_pos, cell, 0.0, 12.5);
    const double rsrp_neg = ch.compute_rsrp_dbm(1, ue_pos, cell, 0.0, -5.0);

    EXPECT_NEAR(rsrp_flat - rsrp_hill, 12.5, 1e-9);
    EXPECT_DOUBLE_EQ(rsrp_neg, rsrp_flat);
}

}  // namespace
}  // namespace mobopt::domain