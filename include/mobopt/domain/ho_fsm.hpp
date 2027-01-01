#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <type_traits>

#include "mobopt/domain/types.hpp"

namespace mobopt::domain {

inline constexpr std::size_t kMaxHoActionsPerStep = 2;

enum class HoState : std::uint8_t {
    RrcIdle = 0,
    Connected,
    HoPreparing,
    HoExecuting,
    Reestablishing,
};

enum class HoActionType : std::uint8_t {
    None = 0,
    SendHoRequest,
    SendHoCancel,
    SendHoCommand,
    SendUeContextRelease,
    StartReestablishment,
    ReportMroFailure,
    EnterRrcIdle,
};

[[nodiscard]] std::string_view to_string(HoState state) noexcept;
[[nodiscard]] std::string_view to_string(HoActionType type) noexcept;

// Compact POD Mealy output ordered to minimize struct padding (32 bytes)
struct HoAction {
    SimTimeMs time_ms = 0;
    DurationMs elapsed_ms = 0;
    CellId source_cell_id = kInvalidCellId;
    CellId target_cell_id = kInvalidCellId;
    CellId reestab_cell_id = kInvalidCellId;
    HoActionType type = HoActionType::None;
    HoFailureType failure_type = HoFailureType::None;
};

// Fixed-capacity output list; clear() only resets count to avoid zero-filling on hot path
struct HoActionList {
    std::array<HoAction, kMaxHoActionsPerStep> actions{};
    std::size_t count = 0;

    void clear() noexcept { count = 0; }
    [[nodiscard]] bool empty() const noexcept { return count == 0; }

    void push(const HoAction& action) noexcept {
        if (count < kMaxHoActionsPerStep) {
            actions[count] = action;
            ++count;
        }
    }

    [[nodiscard]] const HoAction* begin() const noexcept { return actions.data(); }
    [[nodiscard]] const HoAction* end() const noexcept { return actions.data() + count; }
};

// Production-style per-UE Handover FSM: flat state, typed event handlers, zero heap allocation,
// 100% noexcept, and shared read-only HoTimingParams passed by reference.
class HoFsm {
   public:
    HoFsm() noexcept = default;
    explicit HoFsm(CellId initial_cell_id) noexcept;

    void reset(CellId initial_cell_id) noexcept;

    void on_tick(SimTimeMs now_ms, const HoTimingParams& params, HoActionList& out) noexcept;
    void on_a3_triggered(SimTimeMs now_ms, CellId target_cell_id, HoActionList& out) noexcept;
    void on_ho_prep_ack(SimTimeMs now_ms, CellId target_cell_id, HoActionList& out) noexcept;
    void on_ho_prep_reject(CellId target_cell_id) noexcept;
    void on_ho_exec_complete(SimTimeMs now_ms, CellId target_cell_id, const HoTimingParams& params,
                             HoActionList& out) noexcept;
    void on_rlf_declared(SimTimeMs now_ms, HoActionList& out) noexcept;
    void on_reestab_success(SimTimeMs now_ms, CellId reestab_cell_id, const HoTimingParams& params,
                            HoActionList& out) noexcept;
    void on_t311_expired(SimTimeMs now_ms, HoActionList& out) noexcept;

    [[nodiscard]] HoState state() const noexcept { return state_; }
    [[nodiscard]] CellId serving_cell_id() const noexcept { return serving_cell_id_; }
    [[nodiscard]] CellId target_cell_id() const noexcept { return target_cell_id_; }

   private:
    void enter_reestablishment(SimTimeMs now_ms, bool during_ho_exec, HoActionList& out) noexcept;
    void classify_reestab_failure(SimTimeMs now_ms, CellId reestab_cell_id,
                                  const HoTimingParams& params, HoActionList& out) const noexcept;

    SimTimeMs state_start_ms_ = 0;
    SimTimeMs last_ho_complete_ms_ = 0;
    CellId serving_cell_id_ = kInvalidCellId;
    CellId target_cell_id_ = kInvalidCellId;
    CellId last_ho_source_id_ = kInvalidCellId;
    CellId last_ho_target_id_ = kInvalidCellId;
    HoState state_ = HoState::RrcIdle;
    bool reestab_during_ho_exec_ = false;
    bool has_last_ho_ = false;
};

static_assert(std::is_trivially_copyable_v<HoAction>);
static_assert(sizeof(HoAction) <= 32);
static_assert(std::is_trivially_copyable_v<HoFsm>);
static_assert(sizeof(HoFsm) <= 64);

}  // namespace mobopt::domain
