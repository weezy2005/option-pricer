#include <cmath>
#include <numbers>
#include <stdexcept>

#include "pricer/models.hpp"

namespace pricer {
namespace {

double norm_pdf(double x) {
    return std::exp(-0.5 * x * x) / std::sqrt(2.0 * std::numbers::pi);
}

// erfc keeps precision in the tails, where 1 + erf(x) would cancel.
double norm_cdf(double x) { return 0.5 * std::erfc(-x / std::numbers::sqrt2); }

struct Terms {
    double d1, d2, sqrt_t, df_rate, df_div;
};

Terms terms(const Option& o) {
    const double sqrt_t = std::sqrt(o.expiry);
    const double sd = o.vol * sqrt_t;
    const double d1 = (std::log(o.spot / o.strike) +
                       (o.rate - o.dividend + 0.5 * o.vol * o.vol) * o.expiry) / sd;
    return {d1, d1 - sd, sqrt_t, std::exp(-o.rate * o.expiry), std::exp(-o.dividend * o.expiry)};
}

// +1 for calls, -1 for puts: lets one formula cover both.
double sign(const Option& o) { return o.type == OptionType::Call ? 1.0 : -1.0; }

}  // namespace

double black_scholes_price(const Option& o) {
    validate(o);
    const Terms t = terms(o);
    const double w = sign(o);
    return w * (o.spot * t.df_div * norm_cdf(w * t.d1) - o.strike * t.df_rate * norm_cdf(w * t.d2));
}

Greeks black_scholes_greeks(const Option& o) {
    validate(o);
    const Terms t = terms(o);
    const double w = sign(o);
    const double pdf = norm_pdf(t.d1);

    Greeks g;
    g.delta = w * t.df_div * norm_cdf(w * t.d1);
    g.gamma = t.df_div * pdf / (o.spot * o.vol * t.sqrt_t);
    g.vega = o.spot * t.df_div * pdf * t.sqrt_t;
    g.theta = -o.spot * t.df_div * pdf * o.vol / (2.0 * t.sqrt_t) -
              w * o.rate * o.strike * t.df_rate * norm_cdf(w * t.d2) +
              w * o.dividend * o.spot * t.df_div * norm_cdf(w * t.d1);
    g.rho = w * o.strike * o.expiry * t.df_rate * norm_cdf(w * t.d2);
    return g;
}

double implied_vol(Option o, double market_price, double tolerance) {
    double low = 1e-4;
    double high = 5.0;
    const auto error_at = [&](double vol) {
        o.vol = vol;
        return black_scholes_price(o) - market_price;
    };
    // Price rises with volatility, so a root exists only if the ends straddle it.
    if (!std::isfinite(market_price) || error_at(low) > 0.0 || error_at(high) < 0.0) {
        throw std::invalid_argument("no volatility in [0.01%, 500%] matches this price");
    }

    double vol = 0.2;
    for (int i = 0; i < 200; ++i) {
        const double error = error_at(vol);
        if (std::abs(error) < tolerance) return vol;
        (error > 0.0 ? high : low) = vol;

        const double vega = black_scholes_greeks(o).vega;
        const double newton = vol - error / vega;
        const bool usable = vega > 1e-12 && newton > low && newton < high;
        vol = usable ? newton : 0.5 * (low + high);
        if (high - low < 1e-14) return vol;
    }
    throw std::runtime_error("implied volatility did not converge");
}

std::vector<Scenario> scenario_grid(const Option& o, const std::vector<double>& spot_shifts,
                                    const std::vector<double>& vol_shifts) {
    const double base = black_scholes_price(o);
    const Greeks g = black_scholes_greeks(o);

    std::vector<Scenario> grid;
    grid.reserve(spot_shifts.size() * vol_shifts.size());
    for (const double dv : vol_shifts) {
        for (const double ds : spot_shifts) {
            Option shifted = o;
            shifted.spot *= 1.0 + ds;
            shifted.vol += dv;
            const double move = shifted.spot - o.spot;
            grid.push_back({ds, dv, black_scholes_price(shifted) - base,
                            g.delta * move + 0.5 * g.gamma * move * move + g.vega * dv});
        }
    }
    return grid;
}

}  // namespace pricer
