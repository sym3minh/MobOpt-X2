#include "mobopt/domain/event_a3.hpp"

#include <algorithm>

namespace mobopt::domain {
namespace {

[[nodiscard]] double compute_a3_margin_db(double serving_rsrp_dbm,
                                          double neighbor_rsrp_dbm,
                                          double ocn_db,
                                          const A3Params& params) noexcept {
    const double lhs = neighbor_rsrp_dbm + params.ofn_db + ocn_db;
    const double rhs = serving_rsrp_dbm + params.ofp_db + params.ocp_db + params.offset_db;
    return lhs - rhs;
}

void update_best_trigger(const A3Trigger& candidate, std::optional<A3Trigger>& best) noexcept {
    if (!best.has_value()) {
        best = candidate;
        return;
    }
    if (candidate.margin_db > best->margin_db ||
        (candidate.margin_db == best->margin_db &&
         candidate.target_cell_id < best->target_cell_id)) {
        best = candidate;
    }
}

}  // namespace

bool is_a3_entering(double serving_rsrp_dbm,
                    double neighbor_rsrp_dbm,
                    double ocn_db,
                    const A3Params& params) noexcept {
    const double hys = std::max(0.0, params.hysteresis_db);
    return compute_a3_margin_db(serving_rsrp_dbm, neighbor_rsrp_dbm, ocn_db, params) > hys;
}

bool is_a3_leaving(double serving_rsrp_dbm,
                   double neighbor_rsrp_dbm,
                   double ocn_db,
                   const A3Params& params) noexcept {
    const double hys = std::max(0.0, params.hysteresis_db);
    return compute_a3_margin_db(serving_rsrp_dbm, neighbor_rsrp_dbm, ocn_db, params) < -hys;
}

EventA3Detector::EventA3Detector(A3Params params) noexcept : params_(params) {}

std::optional<A3Trigger> EventA3Detector::evaluate(SimTimeMs now_ms,
                                                   double serving_rsrp_dbm,
                                                   const NeighborMeasurement* neighbors,
                                                   std::size_t neighbor_count) noexcept {
    if (neighbors == nullptr || neighbor_count == 0U) {
        reset();
        return std::nullopt;
    }

    for (Entry& entry : entries_) {
        entry.seen = false;
    }

    const DurationMs safe_ttt_ms = std::max<DurationMs>(0, params_.ttt_ms);
    std::optional<A3Trigger> best_trigger;

    for (std::size_t i = 0; i < neighbor_count; ++i) {
        const NeighborMeasurement& nbr = neighbors[i];
        if (nbr.cell_id == kInvalidCellId) {
            continue;
        }

        Entry* entry = find_entry(nbr.cell_id);
        if (entry == nullptr) {
            if (is_a3_entering(serving_rsrp_dbm, nbr.rsrp_dbm, nbr.cio_db, params_)) {
                entry = allocate_entry(nbr.cell_id);
            }
            if (entry == nullptr) {
                continue;
            }
            entry->enter_time_ms = now_ms;
            entry->state = EntryState::Pending;
        } else if (is_a3_leaving(serving_rsrp_dbm, nbr.rsrp_dbm, nbr.cio_db, params_)) {
            clear_entry(*entry);
            continue;
        }

        entry->seen = true;
        if (entry->state != EntryState::Pending || (now_ms - entry->enter_time_ms) < safe_ttt_ms) {
            continue;
        }

        entry->state = EntryState::Triggered;
        const A3Trigger candidate{
            nbr.cell_id,
            nbr.rsrp_dbm,
            serving_rsrp_dbm,
            compute_a3_margin_db(serving_rsrp_dbm, nbr.rsrp_dbm, nbr.cio_db, params_),
            now_ms,
        };
        update_best_trigger(candidate, best_trigger);
    }

    // Cancel any previously tracked neighbor missing from this measurement cycle
    for (Entry& entry : entries_) {
        if (entry.state != EntryState::Idle && !entry.seen) {
            clear_entry(entry);
        }
    }

    return best_trigger;
}

void EventA3Detector::set_params(A3Params params) noexcept { params_ = params; }

const A3Params& EventA3Detector::params() const noexcept { return params_; }

void EventA3Detector::reset() noexcept {
    for (Entry& entry : entries_) {
        entry.neighbor_id = kInvalidCellId;
        entry.enter_time_ms = 0;
        entry.state = EntryState::Idle;
        entry.seen = false;
    }
    tracked_count_ = 0;
}

std::size_t EventA3Detector::tracked_count() const noexcept { return tracked_count_; }

EventA3Detector::Entry* EventA3Detector::find_entry(CellId neighbor_id) noexcept {
    for (Entry& entry : entries_) {
        if (entry.state != EntryState::Idle && entry.neighbor_id == neighbor_id) {
            return &entry;
        }
    }
    return nullptr;
}

EventA3Detector::Entry* EventA3Detector::allocate_entry(CellId neighbor_id) noexcept {
    for (Entry& entry : entries_) {
        if (entry.state == EntryState::Idle) {
            entry.neighbor_id = neighbor_id;
            entry.enter_time_ms = 0;
            entry.seen = false;
            ++tracked_count_;
            return &entry;
        }
    }
    return nullptr;
}

void EventA3Detector::clear_entry(Entry& entry) noexcept {
    if (entry.state != EntryState::Idle) {
        --tracked_count_;
    }
    entry.neighbor_id = kInvalidCellId;
    entry.enter_time_ms = 0;
    entry.state = EntryState::Idle;
    entry.seen = false;
}

}  // namespace mobopt::domain