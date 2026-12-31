#pragma once

#include "mobopt/domain/types.hpp"

#include <cstdint>
#include <random>
#include <unordered_map>
#include <vector>

namespace mobopt::domain {

struct RadioChannelConfig {
    double path_loss_exponent = 3.5;     // Path loss exponent gamma (urban macro ~ 3.5)
    double min_distance_m = 10.0;        // Minimum distance clamp to avoid log10(0) near the cell
    double shadow_sigma_db = 4.0;        // Log-normal shadow fading standard deviation (dB)
    double decorrelation_dist_m = 50.0;  // Gudmundson decorrelation distance d_corr (m)
    double noise_floor_dbm = -104.0;     // Thermal noise floor for 10 MHz bandwidth (dBm)
};

// Pure stateless math helpers exposed as free functions
[[nodiscard]] double distance_2d_m(Position2D a, Position2D b) noexcept;

[[nodiscard]] double compute_path_loss_db(double distance_m,
                                          double carrier_freq_mhz,
                                          double path_loss_exponent,
                                          double min_distance_m = 10.0) noexcept;

[[nodiscard]] double compute_sinr_db(double serving_rsrp_dbm,
                                     const std::vector<double>& interferer_rsrp_dbm,
                                     double noise_floor_dbm) noexcept;

class RadioChannel {
public:
    explicit RadioChannel(RadioChannelConfig config = {}, std::uint64_t seed = 42);

    [[nodiscard]] double sample_shadow_fading_db(UeId ue_id,
                                                 CellId cell_id,
                                                 double distance_moved_m);

    [[nodiscard]] double compute_rsrp_dbm(UeId ue_id,
                                          Position2D ue_pos,
                                          const CellConfig& cell,
                                          double distance_moved_m,
                                          double terrain_loss_db = 0.0);

    void reset() noexcept;

    [[nodiscard]] const RadioChannelConfig& config() const noexcept;

private:
    struct ShadowState {
        std::mt19937_64 rng;
        std::normal_distribution<double> dist;
        double current_db = 0.0;
        bool initialized = false;
    };

    [[nodiscard]] static std::uint64_t make_link_key(UeId ue_id, CellId cell_id) noexcept;
    [[nodiscard]] static std::uint64_t derive_link_seed(std::uint64_t base_seed,
                                                        UeId ue_id,
                                                        CellId cell_id) noexcept;

    RadioChannelConfig config_{};
    std::uint64_t base_seed_ = 0;
    std::unordered_map<std::uint64_t, ShadowState> shadow_states_;
};

}  // namespace mobopt::domain