#pragma once

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace pricer {

enum class OptionType { Call, Put };
enum class Exercise { European, American };

// Contract and market inputs. Rates, yield and volatility are annualized
// decimals (0.05 = 5%); expiry is in years.
struct Option {
    OptionType type{OptionType::Call};
    double spot{0.0};
    double strike{0.0};
    double rate{0.0};
    double vol{0.0};
    double expiry{0.0};
    double dividend{0.0};
};

inline double payoff(const Option& o, double spot) {
    return o.type == OptionType::Call ? std::max(spot - o.strike, 0.0)
                                      : std::max(o.strike - spot, 0.0);
}

inline void validate(const Option& o) {
    const auto positive = [](double x) { return std::isfinite(x) && x > 0.0; };
    if (!positive(o.spot) || !positive(o.strike) || !positive(o.vol) || !positive(o.expiry)) {
        throw std::invalid_argument("spot, strike, vol and expiry must be positive");
    }
    if (!std::isfinite(o.rate) || !std::isfinite(o.dividend)) {
        throw std::invalid_argument("rate and dividend must be finite");
    }
}

}  // namespace pricer
