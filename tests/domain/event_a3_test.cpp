#include "mobopt/domain/event_a3.hpp"

#include <array>
#include <gtest/gtest.h>

namespace mobopt::domain {
namespace {

TEST(EventA3Test, EnteringLeavingAndHysteresisDeadband) {
    A3Params params{};
    params.offset_db = 3.0;
    params.hysteresis_db = 2.0;

    constexpr double kServingDbm = -85.0;
    // Entering requires neighbor + ocn > -85 + 3 + 2 = -80.0 dBm
    EXPECT_TRUE(is_a3_entering(kServingDbm, -79.9, 0.0, params));
    EXPECT_FALSE(is_a3_entering(kServingDbm, -80.0, 0.0, params));

    // Leaving requires neighbor + ocn < -85 + 3 - 2 = -84.0 dBm
    EXPECT_TRUE(is_a3_leaving(kServingDbm, -84.1, 0.0, params));
    EXPECT_FALSE(is_a3_leaving(kServingDbm, -84.0, 0.0, params));

    // Middle hysteresis deadband [-84.0, -80.0] satisfies neither entering nor leaving
    EXPECT_FALSE(is_a3_entering(kServingDbm, -82.0, 0.0, params));
    EXPECT_FALSE(is_a3_leaving(kServingDbm, -82.0, 0.0, params));

    // Positive CIO (Ocn) shifts the effective neighbor RSRP upward into entering
    EXPECT_TRUE(is_a3_entering(kServingDbm, -82.0, 2.5, params));
}

TEST(EventA3Test, TriggersAfterFullTttAndDoesNotSpam) {
    A3Params params{};
    params.offset_db = 3.0;
    params.hysteresis_db = 2.0;
    params.ttt_ms = 320;

    EventA3Detector detector(params);
    const std::array<NeighborMeasurement, 1> strong_nbr = {{{2, -78.0, 0.0}}};

    // Entering starts at t = 1000 ms; margin = -78 - (-85 + 3) = +4.0 dB
    EXPECT_FALSE(detector.evaluate(1000, -85.0, strong_nbr.data(), strong_nbr.size()).has_value());
    EXPECT_EQ(detector.tracked_count(), 1U);

    // 1 ms before TTT expires: still pending
    EXPECT_FALSE(detector.evaluate(1319, -85.0, strong_nbr.data(), strong_nbr.size()).has_value());

    // Exactly at TTT expiry (1000 + 320 = 1320 ms): fires once
    const auto trig = detector.evaluate(1320, -85.0, strong_nbr.data(), strong_nbr.size());
    ASSERT_TRUE(trig.has_value());
    const A3Trigger value = trig.value_or(A3Trigger{});
    EXPECT_EQ(value.target_cell_id, 2U);
    EXPECT_EQ(value.trigger_time_ms, 1320);
    EXPECT_NEAR(value.margin_db, 4.0, 1e-9);

    // Edge-triggered: staying above entering must not emit duplicate triggers
    EXPECT_FALSE(detector.evaluate(1360, -85.0, strong_nbr.data(), strong_nbr.size()).has_value());

    // Leaving clears tracking; re-entering must wait a full TTT again
    const std::array<NeighborMeasurement, 1> weak_nbr = {{{2, -90.0, 0.0}}};
    EXPECT_FALSE(detector.evaluate(1400, -85.0, weak_nbr.data(), weak_nbr.size()).has_value());
    EXPECT_EQ(detector.tracked_count(), 0U);

    EXPECT_FALSE(detector.evaluate(1500, -85.0, strong_nbr.data(), strong_nbr.size()).has_value());
    EXPECT_FALSE(detector.evaluate(1819, -85.0, strong_nbr.data(), strong_nbr.size()).has_value());
    EXPECT_TRUE(detector.evaluate(1820, -85.0, strong_nbr.data(), strong_nbr.size()).has_value());
}

TEST(EventA3Test, DeadbandPreservesTttWhileLeavingOrMissingCancelsIt) {
    A3Params params{};
    params.offset_db = 3.0;
    params.hysteresis_db = 2.0;
    params.ttt_ms = 200;

    EventA3Detector detector(params);
    const std::array<NeighborMeasurement, 1> entering_nbr = {{{2, -78.0, 0.0}}};
    const std::array<NeighborMeasurement, 1> deadband_nbr = {{{2, -82.0, 0.0}}};
    const std::array<NeighborMeasurement, 1> leaving_nbr = {{{2, -90.0, 0.0}}};

    // Start TTT at t = 0, then stay inside the hysteresis deadband until t = 200
    EXPECT_FALSE(detector.evaluate(0, -85.0, entering_nbr.data(), entering_nbr.size()).has_value());
    EXPECT_FALSE(
        detector.evaluate(100, -85.0, deadband_nbr.data(), deadband_nbr.size()).has_value());
    EXPECT_EQ(detector.tracked_count(), 1U);
    EXPECT_TRUE(
        detector.evaluate(200, -85.0, deadband_nbr.data(), deadband_nbr.size()).has_value());

    // Dropping below leaving cancels pending TTT and restarts timer on re-entry
    detector.reset();
    EXPECT_FALSE(
        detector.evaluate(1000, -85.0, entering_nbr.data(), entering_nbr.size()).has_value());
    EXPECT_FALSE(
        detector.evaluate(1100, -85.0, leaving_nbr.data(), leaving_nbr.size()).has_value());
    EXPECT_EQ(detector.tracked_count(), 0U);
    EXPECT_FALSE(
        detector.evaluate(1150, -85.0, entering_nbr.data(), entering_nbr.size()).has_value());
    EXPECT_FALSE(
        detector.evaluate(1200, -85.0, entering_nbr.data(), entering_nbr.size()).has_value());
    EXPECT_TRUE(
        detector.evaluate(1350, -85.0, entering_nbr.data(), entering_nbr.size()).has_value());

    // Missing neighbor (empty measurement list) clears tracked state
    EXPECT_FALSE(detector.evaluate(1400, -85.0, nullptr, 0U).has_value());
    EXPECT_EQ(detector.tracked_count(), 0U);
}

TEST(EventA3Test, ZeroTttTriggersImmediatelyAndPicksBestMarginWithDeterministicTieBreak) {
    A3Params params{};
    params.offset_db = 3.0;
    params.hysteresis_db = 1.0;
    params.ttt_ms = 0;

    EventA3Detector detector(params);
    const std::array<NeighborMeasurement, 2> nbrs = {{
        {2, -80.0, 1.0},  // margin = -80 + 1 - (-85 + 3) = +3.0 dB
        {3, -80.0, 4.0},  // margin = -80 + 4 - (-85 + 3) = +6.0 dB
    }};

    const auto trig = detector.evaluate(500, -85.0, nbrs.data(), nbrs.size());
    ASSERT_TRUE(trig.has_value());
    const A3Trigger best = trig.value_or(A3Trigger{});
    EXPECT_EQ(best.target_cell_id, 3U);
    EXPECT_NEAR(best.margin_db, 6.0, 1e-9);

    // Equal margin tie-breaker must deterministically pick the smaller CellId
    detector.reset();
    const std::array<NeighborMeasurement, 2> tied_nbrs = {{
        {7, -78.0, 0.0},
        {4, -78.0, 0.0},
    }};
    const auto tie_trig = detector.evaluate(600, -85.0, tied_nbrs.data(), tied_nbrs.size());
    ASSERT_TRUE(tie_trig.has_value());
    EXPECT_EQ(tie_trig.value_or(A3Trigger{}).target_cell_id, 4U);
}

TEST(EventA3Test, RespectsFixedCapacityAndIgnoresInvalidCellId) {
    A3Params params{};
    params.ttt_ms = 100;
    EventA3Detector detector(params);

    constexpr std::size_t kTotal = EventA3Detector::capacity() + 3U;
    std::array<NeighborMeasurement, kTotal> nbrs{};
    nbrs[0] = NeighborMeasurement{kInvalidCellId, -70.0, 0.0};
    for (std::size_t i = 1; i < kTotal; ++i) {
        nbrs[i] = NeighborMeasurement{static_cast<CellId>(i), -75.0, 0.0};
    }

    EXPECT_FALSE(detector.evaluate(0, -85.0, nbrs.data(), nbrs.size()).has_value());
    EXPECT_EQ(detector.tracked_count(), EventA3Detector::capacity());

    detector.reset();
    EXPECT_EQ(detector.tracked_count(), 0U);
}

}  // namespace
}  // namespace mobopt::domain