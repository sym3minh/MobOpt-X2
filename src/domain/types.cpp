#include "mobopt/domain/types.hpp"

#include <algorithm>
#include <cmath>

namespace mobopt::domain {

double dbm_to_mw(double dbm) noexcept { return std::pow(10.0, dbm / 10.0); }

double mw_to_dbm(double mw) noexcept {
    if (mw <= 0.0) {
        return kMinPowerDbm;
    }
    return 10.0 * std::log10(mw);
}

double db_sum(double a_db, double b_db) noexcept { //dBm
    const double hi = std::max(a_db, b_db);
    const double diff = std::abs(a_db - b_db);
    if (diff >= 40.0) {
        return hi;
    }
    return hi + 10.0 * std::log10(1.0 + std::pow(10.0, -diff / 10.0));
}

std::string_view to_string(HoFailureType type) noexcept {
    switch (type) {
        case HoFailureType::None:
            return "None";
        case HoFailureType::TooLate:
            return "TooLate";
        case HoFailureType::TooEarly:
            return "TooEarly";
        case HoFailureType::WrongCell:
            return "WrongCell";
        case HoFailureType::PingPong:
            return "PingPong";
    }
    return "Unknown";
}

}  // namespace mobopt::domain