#include "mobopt/domain/ho_fsm.hpp"

#include <gtest/gtest.h>

namespace mobopt::domain {
namespace {

TEST(HoFsmTest, ToStringAndInitialState) {
    EXPECT_EQ(to_string(HoState::RrcIdle), "RrcIdle");
    EXPECT_EQ(to_string(HoState::Connected), "Connected");
    EXPECT_EQ(to_string(HoState::HoPreparing), "HoPreparing");
    EXPECT_EQ(to_string(HoState::HoExecuting), "HoExecuting");
    EXPECT_EQ(to_string(HoState::Reestablishing), "Reestablishing");

    EXPECT_EQ(to_string(HoActionType::None), "None");
    EXPECT_EQ(to_string(HoActionType::SendHoRequest), "SendHoRequest");
    EXPECT_EQ(to_string(HoActionType::SendHoCancel), "SendHoCancel");
    EXPECT_EQ(to_string(HoActionType::SendHoCommand), "SendHoCommand");
    EXPECT_EQ(to_string(HoActionType::SendUeContextRelease), "SendUeContextRelease");
    EXPECT_EQ(to_string(HoActionType::StartReestablishment), "StartReestablishment");
    EXPECT_EQ(to_string(HoActionType::ReportMroFailure), "ReportMroFailure");
    EXPECT_EQ(to_string(HoActionType::EnterRrcIdle), "EnterRrcIdle");

    const HoFsm default_fsm;
    EXPECT_EQ(default_fsm.state(), HoState::RrcIdle);
    EXPECT_EQ(default_fsm.serving_cell_id(), kInvalidCellId);
    EXPECT_EQ(default_fsm.target_cell_id(), kInvalidCellId);

    const HoFsm connected_fsm(1U);
    EXPECT_EQ(connected_fsm.state(), HoState::Connected);
    EXPECT_EQ(connected_fsm.serving_cell_id(), 1U);
    EXPECT_EQ(connected_fsm.target_cell_id(), kInvalidCellId);
}

TEST(HoFsmTest, NominalThreePhaseHandoverAndPrepReject) {
    HoTimingParams params{};
    params.t304_ms = 500;
    HoFsm fsm(1U);
    HoActionList out;

    // Self-target and invalid target must be ignored
    fsm.on_a3_triggered(100, 1U, out);
    EXPECT_TRUE(out.empty());
    fsm.on_a3_triggered(100, kInvalidCellId, out);
    EXPECT_TRUE(out.empty());
    EXPECT_EQ(fsm.state(), HoState::Connected);

    // Phase 1: A3 trigger -> SendHoRequest; mismatched reject ignored, matching reject cancels
    fsm.on_a3_triggered(1000, 2U, out);
    ASSERT_EQ(out.count, 1U);
    EXPECT_EQ(out.actions[0].type, HoActionType::SendHoRequest);
    EXPECT_EQ(out.actions[0].source_cell_id, 1U);
    EXPECT_EQ(out.actions[0].target_cell_id, 2U);
    EXPECT_EQ(fsm.state(), HoState::HoPreparing);

    fsm.on_ho_prep_reject(99U);
    EXPECT_EQ(fsm.state(), HoState::HoPreparing);
    fsm.on_ho_prep_reject(2U);
    EXPECT_EQ(fsm.state(), HoState::Connected);
    EXPECT_EQ(fsm.serving_cell_id(), 1U);
    EXPECT_EQ(fsm.target_cell_id(), kInvalidCellId);

    // Complete 3-phase handover: A3 -> ACK -> Complete
    fsm.on_a3_triggered(2000, 2U, out);
    ASSERT_EQ(out.count, 1U);
    EXPECT_EQ(out.actions[0].type, HoActionType::SendHoRequest);

    fsm.on_ho_prep_ack(2020, 99U, out);
    EXPECT_TRUE(out.empty());
    EXPECT_EQ(fsm.state(), HoState::HoPreparing);

    fsm.on_ho_prep_ack(2020, 2U, out);
    ASSERT_EQ(out.count, 1U);
    EXPECT_EQ(out.actions[0].type, HoActionType::SendHoCommand);
    EXPECT_EQ(fsm.state(), HoState::HoExecuting);

    fsm.on_ho_exec_complete(2050, 2U, params, out);
    ASSERT_EQ(out.count, 1U);
    EXPECT_EQ(out.actions[0].type, HoActionType::SendUeContextRelease);
    EXPECT_EQ(out.actions[0].source_cell_id, 1U);
    EXPECT_EQ(out.actions[0].target_cell_id, 2U);
    EXPECT_EQ(fsm.state(), HoState::Connected);
    EXPECT_EQ(fsm.serving_cell_id(), 2U);
    EXPECT_EQ(fsm.target_cell_id(), kInvalidCellId);
}

TEST(HoFsmTest, PrepTimeoutCancelsHandoverAndT304ExpiryStartsReestab) {
    HoTimingParams params{};
    params.t_ho_prep_ms = 200;
    params.t304_ms = 300;
    HoFsm fsm(1U);
    HoActionList out;

    // TX2RELOCprep timeout in HoPreparing sends HO Cancel and returns to Connected
    fsm.on_a3_triggered(1000, 2U, out);
    fsm.on_tick(1199, params, out);
    EXPECT_TRUE(out.empty());
    EXPECT_EQ(fsm.state(), HoState::HoPreparing);

    fsm.on_tick(1200, params, out);
    ASSERT_EQ(out.count, 1U);
    EXPECT_EQ(out.actions[0].type, HoActionType::SendHoCancel);
    EXPECT_EQ(out.actions[0].source_cell_id, 1U);
    EXPECT_EQ(out.actions[0].target_cell_id, 2U);
    EXPECT_EQ(out.actions[0].elapsed_ms, 200);
    EXPECT_EQ(fsm.state(), HoState::Connected);
    EXPECT_EQ(fsm.target_cell_id(), kInvalidCellId);

    // T304 expiry in HoExecuting enters Reestablishing (both via tick and late completion)
    fsm.on_a3_triggered(2000, 2U, out);
    fsm.on_ho_prep_ack(2020, 2U, out);
    fsm.on_tick(2319, params, out);
    EXPECT_TRUE(out.empty());
    EXPECT_EQ(fsm.state(), HoState::HoExecuting);

    fsm.on_tick(2320, params, out);
    ASSERT_EQ(out.count, 1U);
    EXPECT_EQ(out.actions[0].type, HoActionType::StartReestablishment);
    EXPECT_EQ(out.actions[0].source_cell_id, 1U);
    EXPECT_EQ(fsm.state(), HoState::Reestablishing);

    // Late HO exec complete exactly at T304 expiry also enters Reestablishing
    fsm.reset(1U);
    fsm.on_a3_triggered(3000, 2U, out);
    fsm.on_ho_prep_ack(3020, 2U, out);
    fsm.on_ho_exec_complete(3320, 2U, params, out);
    ASSERT_EQ(out.count, 1U);
    EXPECT_EQ(out.actions[0].type, HoActionType::StartReestablishment);
    EXPECT_EQ(fsm.state(), HoState::Reestablishing);
}

TEST(HoFsmTest, ClassifiesTooLateFromConnectedAndFromHoExec) {
    HoTimingParams params{};
    params.t304_ms = 500;
    HoFsm fsm(1U);
    HoActionList out;

    // RLF in Connected on cell 1, re-established on neighbor cell 2 -> TooLate
    fsm.on_rlf_declared(1000, out);
    ASSERT_EQ(out.count, 1U);
    EXPECT_EQ(out.actions[0].type, HoActionType::StartReestablishment);
    EXPECT_EQ(fsm.state(), HoState::Reestablishing);

    fsm.on_reestab_success(1250, 2U, params, out);
    ASSERT_EQ(out.count, 1U);
    EXPECT_EQ(out.actions[0].type, HoActionType::ReportMroFailure);
    EXPECT_EQ(out.actions[0].failure_type, HoFailureType::TooLate);
    EXPECT_EQ(out.actions[0].source_cell_id, 1U);
    EXPECT_EQ(out.actions[0].target_cell_id, 2U);
    EXPECT_EQ(out.actions[0].reestab_cell_id, 2U);
    EXPECT_EQ(out.actions[0].elapsed_ms, 250);
    EXPECT_EQ(fsm.serving_cell_id(), 2U);

    // Failure during HO execution 2 -> 3, re-established at intended target 3 -> TooLate
    fsm.on_a3_triggered(2000, 3U, out);
    fsm.on_ho_prep_ack(2020, 3U, out);
    fsm.on_rlf_declared(2100, out);
    fsm.on_reestab_success(2220, 3U, params, out);
    ASSERT_EQ(out.count, 1U);
    EXPECT_EQ(out.actions[0].type, HoActionType::ReportMroFailure);
    EXPECT_EQ(out.actions[0].failure_type, HoFailureType::TooLate);
    EXPECT_EQ(out.actions[0].source_cell_id, 2U);
    EXPECT_EQ(out.actions[0].target_cell_id, 3U);
    EXPECT_EQ(out.actions[0].reestab_cell_id, 3U);
}

TEST(HoFsmTest, ClassifiesTooEarlyAndWrongCellWithinStoreContextWindow) {
    HoTimingParams params{};
    params.t304_ms = 500;
    params.t_store_ue_cntxt_ms = 2000;
    HoFsm fsm(1U);
    HoActionList out;

    // Complete HO 1 -> 2 at t = 1050, RLF at t = 1850 (< 2000 ms), re-establish on 1 -> TooEarly
    fsm.on_a3_triggered(1000, 2U, out);
    fsm.on_ho_prep_ack(1020, 2U, out);
    fsm.on_ho_exec_complete(1050, 2U, params, out);
    fsm.on_rlf_declared(1850, out);
    fsm.on_reestab_success(2000, 1U, params, out);
    ASSERT_EQ(out.count, 1U);
    EXPECT_EQ(out.actions[0].type, HoActionType::ReportMroFailure);
    EXPECT_EQ(out.actions[0].failure_type, HoFailureType::TooEarly);
    EXPECT_EQ(out.actions[0].source_cell_id, 1U);
    EXPECT_EQ(out.actions[0].target_cell_id, 2U);
    EXPECT_EQ(out.actions[0].reestab_cell_id, 1U);
    EXPECT_EQ(out.actions[0].elapsed_ms, 800);

    // Complete HO 1 -> 2 at t = 3050, RLF at t = 3500, re-establish on cell 3 -> WrongCell
    fsm.on_a3_triggered(3000, 2U, out);
    fsm.on_ho_prep_ack(3020, 2U, out);
    fsm.on_ho_exec_complete(3050, 2U, params, out);
    fsm.on_rlf_declared(3500, out);
    fsm.on_reestab_success(3650, 3U, params, out);
    ASSERT_EQ(out.count, 1U);
    EXPECT_EQ(out.actions[0].failure_type, HoFailureType::WrongCell);
    EXPECT_EQ(out.actions[0].source_cell_id, 1U);
    EXPECT_EQ(out.actions[0].target_cell_id, 2U);
    EXPECT_EQ(out.actions[0].reestab_cell_id, 3U);

    // After T_store_ue_cntxt expires (5050 + 2000 = 7050), re-establish on 1 becomes TooLate
    fsm.on_a3_triggered(5000, 2U, out);
    fsm.on_ho_prep_ack(5020, 2U, out);
    fsm.on_ho_exec_complete(5050, 2U, params, out);
    fsm.on_rlf_declared(7050, out);
    fsm.on_reestab_success(7200, 1U, params, out);
    ASSERT_EQ(out.count, 1U);
    EXPECT_EQ(out.actions[0].failure_type, HoFailureType::TooLate);
    EXPECT_EQ(out.actions[0].source_cell_id, 2U);
    EXPECT_EQ(out.actions[0].target_cell_id, 1U);

    // During HO exec 1 -> 2, failure then re-establish on source 1 -> TooEarly; cell 3 -> WrongCell
    fsm.on_a3_triggered(8000, 2U, out);
    fsm.on_ho_prep_ack(8020, 2U, out);
    fsm.on_rlf_declared(8100, out);
    fsm.on_reestab_success(8200, 1U, params, out);
    ASSERT_EQ(out.count, 1U);
    EXPECT_EQ(out.actions[0].failure_type, HoFailureType::TooEarly);

    fsm.on_a3_triggered(9000, 2U, out);
    fsm.on_ho_prep_ack(9020, 2U, out);
    fsm.on_rlf_declared(9100, out);
    fsm.on_reestab_success(9200, 3U, params, out);
    ASSERT_EQ(out.count, 1U);
    EXPECT_EQ(out.actions[0].failure_type, HoFailureType::WrongCell);
}

TEST(HoFsmTest, ClassifiesPingPongOnlyWithinMinTimeOfStay) {
    HoTimingParams params{};
    params.t304_ms = 500;
    params.t_mts_ms = 1500;
    HoFsm fsm(1U);
    HoActionList out;

    // HO 1 -> 2 completed at t = 1050, then HO 2 -> 1 completed at t = 2250 (dwell = 1200 < 1500)
    fsm.on_a3_triggered(1000, 2U, out);
    fsm.on_ho_prep_ack(1020, 2U, out);
    fsm.on_ho_exec_complete(1050, 2U, params, out);

    fsm.on_a3_triggered(2200, 1U, out);
    fsm.on_ho_prep_ack(2220, 1U, out);
    fsm.on_ho_exec_complete(2250, 1U, params, out);
    ASSERT_EQ(out.count, 2U);
    EXPECT_EQ(out.actions[0].type, HoActionType::SendUeContextRelease);
    EXPECT_EQ(out.actions[1].type, HoActionType::ReportMroFailure);
    EXPECT_EQ(out.actions[1].failure_type, HoFailureType::PingPong);
    EXPECT_EQ(out.actions[1].source_cell_id, 1U);
    EXPECT_EQ(out.actions[1].target_cell_id, 2U);
    EXPECT_EQ(out.actions[1].elapsed_ms, 1200);

    // Return HO 1 -> 2 completed at t = 3750 (dwell = 1500 == t_mts_ms): not a PingPong
    fsm.on_a3_triggered(3700, 2U, out);
    fsm.on_ho_prep_ack(3720, 2U, out);
    fsm.on_ho_exec_complete(3750, 2U, params, out);
    ASSERT_EQ(out.count, 1U);
    EXPECT_EQ(out.actions[0].type, HoActionType::SendUeContextRelease);
}

TEST(HoFsmTest, T311ExpiryEntersRrcIdleAndResetRestoresConnected) {
    HoTimingParams params{};
    HoFsm fsm(1U);
    HoActionList out;

    fsm.on_rlf_declared(1000, out);
    ASSERT_EQ(fsm.state(), HoState::Reestablishing);

    // Invalid cell ID during re-establishment is ignored
    fsm.on_reestab_success(1500, kInvalidCellId, params, out);
    EXPECT_TRUE(out.empty());
    EXPECT_EQ(fsm.state(), HoState::Reestablishing);

    fsm.on_t311_expired(4000, out);
    ASSERT_EQ(out.count, 1U);
    EXPECT_EQ(out.actions[0].type, HoActionType::EnterRrcIdle);
    EXPECT_EQ(fsm.state(), HoState::RrcIdle);
    EXPECT_EQ(fsm.serving_cell_id(), kInvalidCellId);

    // Events in RrcIdle are ignored until reset
    fsm.on_a3_triggered(5000, 2U, out);
    EXPECT_TRUE(out.empty());
    fsm.on_tick(5100, params, out);
    EXPECT_TRUE(out.empty());

    fsm.reset(3U);
    EXPECT_EQ(fsm.state(), HoState::Connected);
    EXPECT_EQ(fsm.serving_cell_id(), 3U);
}

}  // namespace
}  // namespace mobopt::domain
