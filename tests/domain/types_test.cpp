#include "mobopt/domain/types.hpp"

#include <gtest/gtest.h>

namespace mobopt::domain {
namespace {

TEST(TypesTest, DbmToMwKnownValues) {
    EXPECT_DOUBLE_EQ(dbm_to_mw(0.0), 1.0);
    EXPECT_DOUBLE_EQ(dbm_to_mw(30.0), 1000.0);
    EXPECT_NEAR(dbm_to_mw(-100.0), 1e-10, 1e-16);
}

TEST(TypesTest, MwToDbmRoundTripAndNonPositiveGuard) {
    constexpr double kSampleDbm = -85.5;
    EXPECT_NEAR(mw_to_dbm(dbm_to_mw(kSampleDbm)), kSampleDbm, 1e-9);
    EXPECT_DOUBLE_EQ(mw_to_dbm(0.0), kMinPowerDbm);
    EXPECT_DOUBLE_EQ(mw_to_dbm(-5.0), kMinPowerDbm);
}

TEST(TypesTest, DbSumJacobianProperties) {
    EXPECT_NEAR(db_sum(10.0, 10.0), 13.0103, 1e-4);
    EXPECT_NEAR(db_sum(10.0, 0.0), 10.4139, 1e-4);
    EXPECT_NEAR(db_sum(-90.0, -90.0), -86.9897, 1e-4);
    EXPECT_DOUBLE_EQ(db_sum(-80.0, -130.0), -80.0);
    EXPECT_DOUBLE_EQ(db_sum(-130.0, -80.0), -80.0);
}

TEST(TypesTest, HoFailureTypeToString) {
    EXPECT_EQ(to_string(HoFailureType::None), "None");
    EXPECT_EQ(to_string(HoFailureType::TooLate), "TooLate");
    EXPECT_EQ(to_string(HoFailureType::TooEarly), "TooEarly");
    EXPECT_EQ(to_string(HoFailureType::WrongCell), "WrongCell");
    EXPECT_EQ(to_string(HoFailureType::PingPong), "PingPong");
}

TEST(TypesTest, DefaultDomainParamsSanity) {
    const A3Params a3{};
    const RlfParams rlf{};
    const HoTimingParams timing{};

    EXPECT_GT(a3.ttt_ms, 0);
    EXPECT_LT(rlf.q_out_db, rlf.q_in_db);
    EXPECT_GT(timing.t_store_ue_cntxt_ms, 0);
    EXPECT_GT(timing.t_mts_ms, 0);
}

}  // namespace
}  // namespace mobopt::domain