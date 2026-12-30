#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <vector>

#include "pricer/models.hpp"

namespace pricer {

double binomial_price(const Option& o, Exercise exercise, int steps) {
    validate(o);
    if (steps < 1) throw std::invalid_argument("steps must be at least 1");

    const double dt = o.expiry / steps;
    const double up = std::exp(o.vol * std::sqrt(dt));
    const double down = 1.0 / up;
    const double p = (std::exp((o.rate - o.dividend) * dt) - down) / (up - down);
    if (p <= 0.0 || p >= 1.0) {
        throw std::invalid_argument("steps too few for these inputs (probability outside 0-1)");
    }
    const double discount = std::exp(-o.rate * dt);

    // values[j] is the option value at the node with j up-moves.
    std::vector<double> values(static_cast<std::size_t>(steps) + 1);
    const auto spot_at = [&](int step, int ups) { return o.spot * std::pow(up, 2 * ups - step); };
    for (int j = 0; j <= steps; ++j) {
        values[static_cast<std::size_t>(j)] = payoff(o, spot_at(steps, j));
    }

    // Walk back to today, reusing one row instead of storing the whole tree.
    for (int step = steps - 1; step >= 0; --step) {
        double spot = spot_at(step, 0);
        for (int j = 0; j <= step; ++j) {
            const auto i = static_cast<std::size_t>(j);
            double value = discount * (p * values[i + 1] + (1.0 - p) * values[i]);
            if (exercise == Exercise::American) value = std::max(value, payoff(o, spot));
            values[i] = value;
            spot *= up * up;
        }
    }
    return values[0];
}

}  // namespace pricer
