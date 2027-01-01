#include "mobopt/domain/ho_fsm.hpp"

#include <algorithm>

namespace mobopt::domain {

std::string_view to_string(HoState state) noexcept {
    switch (state) {
        case HoState::RrcIdle:
            return "RrcIdle";
        case HoState::Connected:
            return "Connected";
        case HoState::HoPreparing:
            return "HoPreparing";
        case HoState::HoExecuting:
            return "HoExecuting";
        case HoState::Reestablishing:
            return "Reestablishing";
    }
    return "Unknown";
}

std::string_view to_string(HoActionType type) noexcept {
    switch (type) {
        case HoActionType::None:
            return "None";
        case HoActionType::SendHoRequest:
            return "SendHoRequest";
        case HoActionType::SendHoCancel:
            return "SendHoCancel";
        case HoActionType::SendHoCommand:
            return "SendHoCommand";
        case HoActionType::SendUeContextRelease:
            return "SendUeContextRelease";
        case HoActionType::StartReestablishment:
            return "StartReestablishment";
        case HoActionType::ReportMroFailure:
            return "ReportMroFailure";
        case HoActionType::EnterRrcIdle:
            return "EnterRrcIdle";
    }
    return "Unknown";
}

HoFsm::HoFsm(CellId initial_cell_id) noexcept { reset(initial_cell_id); }

void HoFsm::reset(CellId initial_cell_id) noexcept {
    state_start_ms_ = 0;
    last_ho_complete_ms_ = 0;
    serving_cell_id_ = initial_cell_id;
    target_cell_id_ = kInvalidCellId;
    last_ho_source_id_ = kInvalidCellId;
    last_ho_target_id_ = kInvalidCellId;
    state_ = (initial_cell_id == kInvalidCellId) ? HoState::RrcIdle : HoState::Connected;
    reestab_during_ho_exec_ = false;
    has_last_ho_ = false;
}

void HoFsm::on_tick(SimTimeMs now_ms, const HoTimingParams& params, HoActionList& out) noexcept {
    out.clear();
    if (state_ == HoState::HoPreparing) {
        const DurationMs elapsed_ms = now_ms - state_start_ms_;
        const DurationMs safe_prep_ms = std::max<DurationMs>(0, params.t_ho_prep_ms);
        if (elapsed_ms >= safe_prep_ms) {
            HoAction action{};
            action.time_ms = now_ms;
            action.elapsed_ms = elapsed_ms;
            action.source_cell_id = serving_cell_id_;
            action.target_cell_id = target_cell_id_;
            action.type = HoActionType::SendHoCancel;
            out.push(action);

            target_cell_id_ = kInvalidCellId;
            state_start_ms_ = 0;
            state_ = HoState::Connected;
        }
        return;
    }

    if (state_ == HoState::HoExecuting) {
        const DurationMs elapsed_ms = now_ms - state_start_ms_;
        const DurationMs safe_t304_ms = std::max<DurationMs>(0, params.t304_ms);
        if (elapsed_ms >= safe_t304_ms) {
            enter_reestablishment(now_ms, true, out);
        }
    }
}

// Connected -> HoPreparing
void HoFsm::on_a3_triggered(SimTimeMs now_ms, CellId target_cell_id, HoActionList& out) noexcept {
    out.clear();
    if (state_ != HoState::Connected || target_cell_id == kInvalidCellId ||
        target_cell_id == serving_cell_id_) {
        return;
    }

    target_cell_id_ = target_cell_id;
    state_start_ms_ = now_ms;
    state_ = HoState::HoPreparing;

    HoAction action{};
    action.time_ms = now_ms;
    action.source_cell_id = serving_cell_id_;
    action.target_cell_id = target_cell_id_;
    action.type = HoActionType::SendHoRequest;
    out.push(action);
}

// HoPreparing (received ACK from target cell) -> HoExecuting
void HoFsm::on_ho_prep_ack(SimTimeMs now_ms, CellId target_cell_id, HoActionList& out) noexcept {
    out.clear();
    if (state_ != HoState::HoPreparing || target_cell_id != target_cell_id_) {
        return;
    }

    state_start_ms_ = now_ms;
    state_ = HoState::HoExecuting;

    HoAction action{};
    action.time_ms = now_ms;
    action.source_cell_id = serving_cell_id_;
    action.target_cell_id = target_cell_id_;
    action.type = HoActionType::SendHoCommand;
    out.push(action);
}

// HoPreparing -> back to Connected
void HoFsm::on_ho_prep_reject(CellId target_cell_id) noexcept {
    if (state_ != HoState::HoPreparing || target_cell_id != target_cell_id_) {
        return;
    }

    target_cell_id_ = kInvalidCellId;
    state_start_ms_ = 0;
    state_ = HoState::Connected;
}

// HoExecuting
void HoFsm::on_ho_exec_complete(SimTimeMs now_ms, CellId target_cell_id,
                                const HoTimingParams& params, HoActionList& out) noexcept {
    out.clear();
    if (state_ != HoState::HoExecuting || target_cell_id != target_cell_id_) {
        return;
    }

    const DurationMs safe_t304_ms = std::max<DurationMs>(0, params.t304_ms);
    if ((now_ms - state_start_ms_) >= safe_t304_ms) {
        enter_reestablishment(now_ms, true, out);
        return;
    }

    const CellId source_id = serving_cell_id_;
    const CellId target_id = target_cell_id_;

    HoAction release_action{};
    release_action.time_ms = now_ms;
    release_action.source_cell_id = source_id;
    release_action.target_cell_id = target_id;
    release_action.type = HoActionType::SendUeContextRelease;
    out.push(release_action);

    if (has_last_ho_ && last_ho_source_id_ == target_id && last_ho_target_id_ == source_id) {
        const DurationMs dwell_ms = now_ms - last_ho_complete_ms_;
        const DurationMs safe_tmts_ms = std::max<DurationMs>(0, params.t_mts_ms);
        if (dwell_ms >= 0 && dwell_ms < safe_tmts_ms) {
            HoAction pp_action{};
            pp_action.time_ms = now_ms;
            pp_action.elapsed_ms = dwell_ms;
            pp_action.source_cell_id = last_ho_source_id_;
            pp_action.target_cell_id = last_ho_target_id_;
            pp_action.type = HoActionType::ReportMroFailure;
            pp_action.failure_type = HoFailureType::PingPong;
            out.push(pp_action);
        }
    }

    last_ho_source_id_ = source_id;
    last_ho_target_id_ = target_id;
    last_ho_complete_ms_ = now_ms;
    has_last_ho_ = true;

    serving_cell_id_ = target_id;
    target_cell_id_ = kInvalidCellId;
    state_start_ms_ = 0;
    state_ = HoState::Connected;
}

void HoFsm::on_rlf_declared(SimTimeMs now_ms, HoActionList& out) noexcept {
    out.clear();
    switch (state_) {
        case HoState::Connected:
        case HoState::HoPreparing:
            enter_reestablishment(now_ms, false, out);
            return;
        case HoState::HoExecuting:
            enter_reestablishment(now_ms, true, out);
            return;
        case HoState::Reestablishing:
        case HoState::RrcIdle:
            return;
    }
}

void HoFsm::on_reestab_success(SimTimeMs now_ms, CellId reestab_cell_id,
                               const HoTimingParams& params, HoActionList& out) noexcept {
    out.clear();
    if (state_ != HoState::Reestablishing || reestab_cell_id == kInvalidCellId) {
        return;
    }

    classify_reestab_failure(now_ms, reestab_cell_id, params, out);

    last_ho_source_id_ = kInvalidCellId;
    last_ho_target_id_ = kInvalidCellId;
    last_ho_complete_ms_ = 0;
    has_last_ho_ = false;

    serving_cell_id_ = reestab_cell_id;
    target_cell_id_ = kInvalidCellId;
    state_start_ms_ = 0;
    reestab_during_ho_exec_ = false;
    state_ = HoState::Connected;
}

void HoFsm::on_t311_expired(SimTimeMs now_ms, HoActionList& out) noexcept {
    out.clear();
    if (state_ != HoState::Reestablishing) {
        return;
    }

    reset(kInvalidCellId);

    HoAction action{};
    action.time_ms = now_ms;
    action.type = HoActionType::EnterRrcIdle;
    out.push(action);
}

void HoFsm::enter_reestablishment(SimTimeMs now_ms, bool during_ho_exec,
                                  HoActionList& out) noexcept {
    if (!during_ho_exec) {
        target_cell_id_ = kInvalidCellId;
    }
    state_start_ms_ = now_ms;
    reestab_during_ho_exec_ = during_ho_exec;
    state_ = HoState::Reestablishing;

    HoAction action{};
    action.time_ms = now_ms;
    action.source_cell_id = serving_cell_id_;
    action.type = HoActionType::StartReestablishment; // Start timer T311
    out.push(action);
}

// MRO
void HoFsm::classify_reestab_failure(SimTimeMs now_ms, CellId reestab_cell_id,
                                     const HoTimingParams& params,
                                     HoActionList& out) const noexcept {
    const DurationMs outage_ms = now_ms - state_start_ms_;

    if (reestab_during_ho_exec_) {
        HoFailureType type = HoFailureType::WrongCell;
        if (reestab_cell_id == serving_cell_id_) {
            type = HoFailureType::TooEarly;
        } else if (reestab_cell_id == target_cell_id_) {
            type = HoFailureType::TooLate;
        }

        HoAction action{};
        action.time_ms = now_ms;
        action.elapsed_ms = outage_ms;
        action.source_cell_id = serving_cell_id_;
        action.target_cell_id = target_cell_id_;
        action.reestab_cell_id = reestab_cell_id;
        action.type = HoActionType::ReportMroFailure;
        action.failure_type = type;
        out.push(action);
        return;
    }

    const DurationMs safe_store_ms = std::max<DurationMs>(0, params.t_store_ue_cntxt_ms);
    const DurationMs since_ho_ms = state_start_ms_ - last_ho_complete_ms_;
    const bool has_recent_ho = has_last_ho_ && last_ho_target_id_ == serving_cell_id_ &&
                               since_ho_ms >= 0 && since_ho_ms < safe_store_ms;

    if (has_recent_ho) {
        if (reestab_cell_id == serving_cell_id_) {
            return;
        }
        const HoFailureType type = (reestab_cell_id == last_ho_source_id_)
                                       ? HoFailureType::TooEarly
                                       : HoFailureType::WrongCell;

        HoAction action{};
        action.time_ms = now_ms;
        action.elapsed_ms = since_ho_ms;
        action.source_cell_id = last_ho_source_id_;
        action.target_cell_id = last_ho_target_id_;
        action.reestab_cell_id = reestab_cell_id;
        action.type = HoActionType::ReportMroFailure;
        action.failure_type = type;
        out.push(action);
        return;
    }

    if (reestab_cell_id != serving_cell_id_) {
        HoAction action{};
        action.time_ms = now_ms;
        action.elapsed_ms = outage_ms;
        action.source_cell_id = serving_cell_id_;
        action.target_cell_id = reestab_cell_id;
        action.reestab_cell_id = reestab_cell_id;
        action.type = HoActionType::ReportMroFailure;
        action.failure_type = HoFailureType::TooLate;
        out.push(action);
    }
}

}  // namespace mobopt::domain
