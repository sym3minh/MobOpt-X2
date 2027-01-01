#include "mobopt/domain/rlf_detector.hpp"

#include <gtest/gtest.h>

namespace mobopt::domain {
namespace {

TEST(RlfDetectorTest, PredicatesDeadbandAndToString) {
    RlfParams params{};
    params.q_out_db = -8.0;
    params.q_in_db = -6.0;

    // Strictly below Q_out is out-of-sync; strictly above Q_in is in-sync
    EXPECT_TRUE(is_out_of_sync(-8.1, params));
    EXPECT_FALSE(is_out_of_sync(-8.0, params));

    EXPECT_TRUE(is_in_sync(-5.9, params));
    EXPECT_FALSE(is_in_sync(-6.0, params));

    // Deadband [-8.0, -6.0] is neither out-of-sync nor in-sync
    EXPECT_FALSE(is_out_of_sync(-7.0, params));
    EXPECT_FALSE(is_in_sync(-7.0, params));

    EXPECT_EQ(to_string(RlfState::InSync), "InSync");
    EXPECT_EQ(to_string(RlfState::T310Running), "T310Running");
    EXPECT_EQ(to_string(RlfState::Reestablishing), "Reestablishing");
    EXPECT_EQ(to_string(RlfState::RrcIdle), "RrcIdle");

    EXPECT_EQ(to_string(RlfEvent::None), "None");
    EXPECT_EQ(to_string(RlfEvent::T310Started), "T310Started");
    EXPECT_EQ(to_string(RlfEvent::Recovered), "Recovered");
    EXPECT_EQ(to_string(RlfEvent::RlfDeclared), "RlfDeclared");
    EXPECT_EQ(to_string(RlfEvent::T311Expired), "T311Expired");
}

TEST(RlfDetectorTest, RequiresConsecutiveN310ToStartT310) {
    RlfParams params{};
    params.q_out_db = -8.0;
    params.q_in_db = -6.0;
    params.n310 = 3;
    params.t310_ms = 1000;

    RlfDetector detector(params);

    // Two out-of-sync samples followed by a deadband sample must reset N310 counter
    EXPECT_EQ(detector.evaluate(100, -9.0), RlfEvent::None);
    EXPECT_EQ(detector.evaluate(200, -9.5), RlfEvent::None);
    EXPECT_EQ(detector.out_of_sync_count(), 2);

    EXPECT_EQ(detector.evaluate(300, -7.0), RlfEvent::None);
    EXPECT_EQ(detector.out_of_sync_count(), 0);
    EXPECT_EQ(detector.state(), RlfState::InSync);

    // Three consecutive out-of-sync samples start T310
    EXPECT_EQ(detector.evaluate(400, -8.5), RlfEvent::None);
    EXPECT_EQ(detector.evaluate(500, -8.5), RlfEvent::None);
    EXPECT_EQ(detector.evaluate(600, -8.5), RlfEvent::T310Started);
    EXPECT_EQ(detector.state(), RlfState::T310Running);
    EXPECT_EQ(detector.out_of_sync_count(), 0);
}

TEST(RlfDetectorTest, RecoversBeforeT310ExpiryWithConsecutiveN311) {
    RlfParams params{};
    params.q_out_db = -8.0;
    params.q_in_db = -6.0;
    params.n310 = 2;
    params.n311 = 2;
    params.t310_ms = 1000;

    RlfDetector detector(params);

    // Start T310 at t = 100 ms
    EXPECT_EQ(detector.evaluate(0, -10.0), RlfEvent::None);
    EXPECT_EQ(detector.evaluate(100, -10.0), RlfEvent::T310Started);
    ASSERT_EQ(detector.state(), RlfState::T310Running);

    // One in-sync sample followed by a deadband sample resets N311 counter
    EXPECT_EQ(detector.evaluate(300, -5.0), RlfEvent::None);
    EXPECT_EQ(detector.in_sync_count(), 1);
    EXPECT_EQ(detector.evaluate(400, -7.0), RlfEvent::None);
    EXPECT_EQ(detector.in_sync_count(), 0);

    // Two consecutive in-sync samples before t = 1100 ms cancel T310
    EXPECT_EQ(detector.evaluate(800, -5.5), RlfEvent::None);
    EXPECT_EQ(detector.evaluate(1099, -5.0), RlfEvent::Recovered);
    EXPECT_EQ(detector.state(), RlfState::InSync);
    EXPECT_EQ(detector.in_sync_count(), 0);
}

TEST(RlfDetectorTest, DeclaresRlfOnT310ExpiryAndEntersRrcIdleOnT311Expiry) {
    RlfParams params{};
    params.q_out_db = -8.0;
    params.q_in_db = -6.0;
    params.n310 = 1;
    params.n311 = 1;
    params.t310_ms = 1000;
    params.t311_ms = 3000;

    RlfDetector detector(params);

    // T310 starts at t = 500 ms
    EXPECT_EQ(detector.evaluate(500, -10.0), RlfEvent::T310Started);

    // 1 ms before T310 expires: still running
    EXPECT_EQ(detector.evaluate(1499, -10.0), RlfEvent::None);
    EXPECT_EQ(detector.state(), RlfState::T310Running);

    // Exactly at T310 expiry (500 + 1000 = 1500 ms): RLF declared even if SINR spikes now
    EXPECT_EQ(detector.evaluate(1500, 10.0), RlfEvent::RlfDeclared);
    EXPECT_EQ(detector.state(), RlfState::Reestablishing);

    // 1 ms before T311 expires (1500 + 2999 = 4499 ms): still re-establishing
    EXPECT_EQ(detector.evaluate(4499, 10.0), RlfEvent::None);
    EXPECT_EQ(detector.state(), RlfState::Reestablishing);

    // Exactly at T311 expiry (1500 + 3000 = 4500 ms): moves to RrcIdle
    EXPECT_EQ(detector.evaluate(4500, 10.0), RlfEvent::T311Expired);
    EXPECT_EQ(detector.state(), RlfState::RrcIdle);

    // Stays silent in RrcIdle until reset()
    EXPECT_EQ(detector.evaluate(5000, 20.0), RlfEvent::None);
    EXPECT_EQ(detector.state(), RlfState::RrcIdle);

    detector.reset();
    EXPECT_EQ(detector.state(), RlfState::InSync);
}

TEST(RlfDetectorTest, ExternalReestablishmentHooksAndZeroT310) {
    RlfParams params{};
    params.n310 = 2;
    params.t310_ms = 0;
    params.t311_ms = 2000;

    RlfDetector detector(params);

    // Zero T310 declares RLF immediately once N310 is reached
    EXPECT_EQ(detector.evaluate(100, -12.0), RlfEvent::None);
    EXPECT_EQ(detector.evaluate(200, -12.0), RlfEvent::RlfDeclared);
    EXPECT_EQ(detector.state(), RlfState::Reestablishing);

    // Successful RRC re-establishment before T311 expiry returns to InSync
    EXPECT_EQ(detector.evaluate(1000, -2.0), RlfEvent::None);
    detector.notify_reestablished();
    EXPECT_EQ(detector.state(), RlfState::InSync);

    // External trigger (e.g., T304 expiry in HoFsm) starts T311 directly
    detector.start_reestablishment(3000);
    EXPECT_EQ(detector.state(), RlfState::Reestablishing);
    EXPECT_EQ(detector.evaluate(4999, 0.0), RlfEvent::None);
    EXPECT_EQ(detector.evaluate(5000, 0.0), RlfEvent::T311Expired);
    EXPECT_EQ(detector.state(), RlfState::RrcIdle);
}

}  // namespace
}  // namespace mobopt::domain