#pragma once

#include <cstdint>
#include <vector>

#include "pricer/option.hpp"

namespace pricer {

struct Greeks {
    double delta{0.0};  // per 1.00 move in spot
    double gamma{0.0};  // change in delta per 1.00 move in spot
    double vega{0.0};   // per 1.00 (100 points) move in volatility
    double theta{0.0};  // per year
    double rho{0.0};    // per 1.00 (100 points) move in rate
};

// Closed-form Black-Scholes-Merton price and sensitivities (European exercise).
double black_scholes_price(const Option& o);
Greeks black_scholes_greeks(const Option& o);

// Volatility that reproduces `market_price`. Newton's method, falling back to
// bisection whenever a step leaves the bracket. `o.vol` is ignored.
double implied_vol(Option o, double market_price, double tolerance = 1e-10);

struct MonteCarloResult {
    double price{0.0};
    double std_error{0.0};
};

// Risk-neutral simulation with antithetic variates. Work is split into
// fixed-size blocks that each own a seeded generator, so the result depends on
// `seed` and `pairs` but not on `threads` (0 = use every hardware thread).
MonteCarloResult monte_carlo_price(const Option& o, std::uint64_t pairs,
                                   std::uint64_t seed = 42, unsigned threads = 0);

// Cox-Ross-Rubinstein binomial tree. Supports early exercise.
double binomial_price(const Option& o, Exercise exercise, int steps = 1000);

struct Scenario {
    double spot_shift{0.0};  // relative, e.g. -0.05
    double vol_shift{0.0};   // absolute, e.g. 0.02
    double pnl{0.0};         // full-revaluation change in value
    double greeks_pnl{0.0};  // delta-gamma-vega estimate of the same change
};

// Mark-to-market impact of every combination of spot and volatility shifts.
std::vector<Scenario> scenario_grid(const Option& o, const std::vector<double>& spot_shifts,
                                    const std::vector<double>& vol_shifts);

}  // namespace pricer
