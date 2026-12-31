#include "mobopt/domain/radio_channel.hpp"

#include <algorithm>
#include <cmath>

namespace mobopt::domain {

double distance_2d_m(Position2D a, Position2D b) noexcept {
    return std::hypot(a.x_m - b.x_m, a.y_m - b.y_m);
}

double compute_path_loss_db(double distance_m,
                            double carrier_freq_mhz,
                            double path_loss_exponent,
                            double min_distance_m) noexcept {
    const double safe_min_dist = std::max(min_distance_m, 1.0);
    const double d_eff = std::max(distance_m, safe_min_dist);
    const double safe_freq_mhz = std::max(carrier_freq_mhz, 1.0);
    const double fspl_1m_db = 20.0 * std::log10(safe_freq_mhz) - 27.55;
    return fspl_1m_db + 10.0 * path_loss_exponent * std::log10(d_eff);
}

double compute_sinr_db(double serving_rsrp_dbm,
                       const std::vector<double>& interferer_rsrp_dbm,
                       double noise_floor_dbm) noexcept {
    double total_interference_dbm = noise_floor_dbm;
    for (const double interferer_dbm : interferer_rsrp_dbm) {
        total_interference_dbm = db_sum(total_interference_dbm, interferer_dbm);
    }
    return serving_rsrp_dbm - total_interference_dbm;
}

RadioChannel::RadioChannel(RadioChannelConfig config, std::uint64_t seed)
    : config_(config), base_seed_(seed) {}

double RadioChannel::sample_shadow_fading_db(UeId ue_id,
                                             CellId cell_id,
                                             double distance_moved_m) {
    // Guard against undefined behavior in std::normal_distribution when stddev <= 0
    if (config_.shadow_sigma_db <= 0.0) {
        return 0.0;
    }

    const std::uint64_t key = make_link_key(ue_id, cell_id);
    auto it = shadow_states_.find(key);
    if (it == shadow_states_.end()) {
        it = shadow_states_
                 .emplace(key,
                          ShadowState{
                              std::mt19937_64{derive_link_seed(base_seed_, ue_id, cell_id)},
                              std::normal_distribution<double>{0.0, config_.shadow_sigma_db},
                              0.0,
                              false,
                          })
                 .first;
    }

    ShadowState& state = it->second;
    if (!state.initialized) {
        state.current_db = state.dist(state.rng);
        state.initialized = true;
        return state.current_db;
    }

    if (distance_moved_m <= 0.0) {
        return state.current_db;
    }

    // Gudmundson spatially correlated AR(1) shadow fading update
    const double rho = (config_.decorrelation_dist_m > 0.0)
                           ? std::exp(-distance_moved_m / config_.decorrelation_dist_m)
                           : 0.0;
    const double innovation_scale = std::sqrt(std::max(0.0, 1.0 - rho * rho));
    state.current_db = rho * state.current_db + innovation_scale * state.dist(state.rng);
    return state.current_db;
}

double RadioChannel::compute_rsrp_dbm(UeId ue_id,
                                      Position2D ue_pos,
                                      const CellConfig& cell,
                                      double distance_moved_m,
                                      double terrain_loss_db) {
    const double dist_m = distance_2d_m(ue_pos, cell.position);
    const double path_loss_db = compute_path_loss_db(
        dist_m, cell.carrier_freq_mhz, config_.path_loss_exponent, config_.min_distance_m);
    const double safe_terrain_loss_db = std::max(0.0, terrain_loss_db);
    const double shadow_db = sample_shadow_fading_db(ue_id, cell.id, distance_moved_m);
    return cell.tx_power_dbm - path_loss_db - safe_terrain_loss_db + shadow_db;
}

void RadioChannel::reset() noexcept { shadow_states_.clear(); }

const RadioChannelConfig& RadioChannel::config() const noexcept { return config_; }

std::uint64_t RadioChannel::make_link_key(UeId ue_id, CellId cell_id) noexcept {
    return (static_cast<std::uint64_t>(ue_id) << 32U) | static_cast<std::uint64_t>(cell_id);
}

std::uint64_t RadioChannel::derive_link_seed(std::uint64_t base_seed,
                                             UeId ue_id,
                                             CellId cell_id) noexcept {
    // SplitMix64 finalizer to decorrelate seeds across adjacent (ue_id, cell_id) pairs
    std::uint64_t z = base_seed ^ (make_link_key(ue_id, cell_id) + 0x9e3779b97f4a7c15ULL);
    z = (z ^ (z >> 30U)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27U)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31U);
}

}  // namespace mobopt::domain