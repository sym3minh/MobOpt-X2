#include "mobopt/domain/rlf_detector.hpp"

#include <algorithm>

namespace mobopt::domain {

std::string_view to_string(RlfState state) noexcept {
    switch (state) {
        case RlfState::InSync:
            return "InSync";
        case RlfState::T310Running:
            return "T310Running";
        case RlfState::Reestablishing:
            return "Reestablishing";
        case RlfState::RrcIdle:
            return "RrcIdle";
    }
    return "Unknown";
}

std::string_view to_string(RlfEvent event) noexcept {
    switch (event) {
        case RlfEvent::None:
            return "None";
        case RlfEvent::T310Started:
            return "T310Started";
        case RlfEvent::Recovered:
            return "Recovered";
        case RlfEvent::RlfDeclared:
            return "RlfDeclared";
        case RlfEvent::T311Expired:
            return "T311Expired";
    }
    return "Unknown";
}

bool is_out_of_sync(double sinr_db, const RlfParams& params) noexcept {
    return sinr_db < params.q_out_db;
}

bool is_in_sync(double sinr_db, const RlfParams& params) noexcept {
    return sinr_db > params.q_in_db;
}

RlfDetector::RlfDetector(RlfParams params) noexcept : params_(params) {}

RlfEvent RlfDetector::evaluate(SimTimeMs now_ms, double sinr_db) noexcept {
    switch (state_) {
        case RlfState::InSync:
            return handle_in_sync(now_ms, sinr_db);
        case RlfState::T310Running:
            return handle_t310_running(now_ms, sinr_db);
        case RlfState::Reestablishing:
            return handle_reestablishing(now_ms);
        case RlfState::RrcIdle:
            return RlfEvent::None;
    }
    return RlfEvent::None;
}

void RlfDetector::start_reestablishment(SimTimeMs now_ms) noexcept {
    state_ = RlfState::Reestablishing;
    out_of_sync_count_ = 0;
    in_sync_count_ = 0;
    timer_start_ms_ = now_ms;
}

void RlfDetector::notify_reestablished() noexcept { reset(); }

void RlfDetector::set_params(RlfParams params) noexcept { params_ = params; }

const RlfParams& RlfDetector::params() const noexcept { return params_; }

void RlfDetector::reset() noexcept {
    state_ = RlfState::InSync;
    out_of_sync_count_ = 0;
    in_sync_count_ = 0;
    timer_start_ms_ = 0;
}

RlfState RlfDetector::state() const noexcept { return state_; }

int RlfDetector::out_of_sync_count() const noexcept { return out_of_sync_count_; }

int RlfDetector::in_sync_count() const noexcept { return in_sync_count_; }

RlfEvent RlfDetector::handle_in_sync(SimTimeMs now_ms, double sinr_db) noexcept {
    if (!is_out_of_sync(sinr_db, params_)) {
        out_of_sync_count_ = 0;
        return RlfEvent::None;
    }

    ++out_of_sync_count_;
    const int safe_n310 = std::max(1, params_.n310);
    if (out_of_sync_count_ < safe_n310) {
        return RlfEvent::None;
    }

    const DurationMs safe_t310_ms = std::max<DurationMs>(0, params_.t310_ms);
    if (safe_t310_ms == 0) {
        start_reestablishment(now_ms);
        return RlfEvent::RlfDeclared;
    }

    state_ = RlfState::T310Running;
    out_of_sync_count_ = 0;
    in_sync_count_ = 0;
    timer_start_ms_ = now_ms;
    return RlfEvent::T310Started;
}

RlfEvent RlfDetector::handle_t310_running(SimTimeMs now_ms, double sinr_db) noexcept {
    const DurationMs safe_t310_ms = std::max<DurationMs>(0, params_.t310_ms);
    if ((now_ms - timer_start_ms_) >= safe_t310_ms) {
        start_reestablishment(now_ms);
        return RlfEvent::RlfDeclared;
    }

    if (!is_in_sync(sinr_db, params_)) {
        in_sync_count_ = 0;
        return RlfEvent::None;
    }

    ++in_sync_count_;
    const int safe_n311 = std::max(1, params_.n311);
    if (in_sync_count_ < safe_n311) {
        return RlfEvent::None;
    }

    reset();
    return RlfEvent::Recovered;
}

RlfEvent RlfDetector::handle_reestablishing(SimTimeMs now_ms) noexcept {
    const DurationMs safe_t311_ms = std::max<DurationMs>(0, params_.t311_ms);
    if ((now_ms - timer_start_ms_) >= safe_t311_ms) {
        state_ = RlfState::RrcIdle;
        out_of_sync_count_ = 0;
        in_sync_count_ = 0;
        timer_start_ms_ = now_ms;
        return RlfEvent::T311Expired;
    }
    return RlfEvent::None;
}

}  // namespace mobopt::domain