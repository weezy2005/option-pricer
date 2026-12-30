#include <cmath>
#include <cstdio>
#include <stdexcept>

#include "pricer/models.hpp"

using namespace pricer;

namespace {

int checks = 0;
int failures = 0;

void near(const char* what, double actual, double expected, double tolerance) {
    ++checks;
    if (!(std::abs(actual - expected) <= tolerance)) {
        ++failures;
        std::printf("FAIL %s: got %.10g, expected %.10g +/- %.3g\n", what, actual, expected, tolerance);
    }
}

void is_true(const char* what, bool ok) { near(what, ok ? 1.0 : 0.0, 1.0, 0.0); }

template <typename F>
void throws(const char* what, F f) {
    bool threw = false;
    try {
        f();
    } catch (const std::invalid_argument&) {
        threw = true;
    }
    is_true(what, threw);
}

Option with(OptionType type, double spot = 100, double strike = 105, double rate = 0.04,
            double vol = 0.25, double expiry = 0.75, double dividend = 0.02) {
    return {type, spot, strike, rate, vol, expiry, dividend};
}

}  // namespace

int main() {
    // Textbook example (Hull): S=42, K=40, r=10%, vol=20%, T=0.5.
    near("Hull call", black_scholes_price({OptionType::Call, 42, 40, 0.10, 0.20, 0.5, 0}), 4.76, 0.005);
    near("Hull put", black_scholes_price({OptionType::Put, 42, 40, 0.10, 0.20, 0.5, 0}), 0.81, 0.005);

    // Put-call parity: C - P = S e^{-qT} - K e^{-rT}.
    const Option call = with(OptionType::Call);
    const Option put = with(OptionType::Put);
    near("put-call parity", black_scholes_price(call) - black_scholes_price(put),
         call.spot * std::exp(-call.dividend * call.expiry) -
             call.strike * std::exp(-call.rate * call.expiry), 1e-10);

    for (const Option& o : {call, put}) {
        // Every analytic Greek must agree with a central finite difference.
        const Greeks g = black_scholes_greeks(o);
        const auto slope = [&](double Option::*field, double h) {
            Option up = o, down = o;
            up.*field += h;
            down.*field -= h;
            return (black_scholes_price(up) - black_scholes_price(down)) / (2 * h);
        };
        near("delta", g.delta, slope(&Option::spot, 1e-3), 1e-6);
        near("vega", g.vega, slope(&Option::vol, 1e-5), 1e-5);
        near("rho", g.rho, slope(&Option::rate, 1e-5), 1e-5);
        near("theta", g.theta, -slope(&Option::expiry, 1e-5), 1e-5);
        Option up = o, down = o;
        up.spot += 0.01;
        down.spot -= 0.01;
        near("gamma", g.gamma,
             (black_scholes_greeks(up).delta - black_scholes_greeks(down).delta) / 0.02, 1e-6);

        // Numerical methods must converge to the closed form.
        const double exact = black_scholes_price(o);
        const MonteCarloResult mc = monte_carlo_price(o, 1'000'000);
        near("Monte Carlo within 4 standard errors", mc.price, exact, 4 * mc.std_error);
        near("binomial European", binomial_price(o, Exercise::European, 2000), exact, 0.005);

        // Same seed gives the identical answer on any number of threads.
        near("thread independence", monte_carlo_price(o, 300'000, 7, 1).price,
             monte_carlo_price(o, 300'000, 7, 4).price, 0.0);

        // Pricing at a volatility and inverting must return that volatility.
        for (const double vol : {0.05, 0.25, 0.9, 2.5}) {
            Option q = o;
            q.vol = vol;
            near("implied vol round trip", implied_vol(q, black_scholes_price(q)), vol, 1e-6);
        }
    }

    // Standard error falls with the square root of the sample size.
    near("Monte Carlo convergence",
         monte_carlo_price(call, 100'000).std_error / monte_carlo_price(call, 1'600'000).std_error, 4.0, 0.2);

    // Early exercise: worthless for a call without dividends, valuable for a put.
    const Option no_div = with(OptionType::Call, 100, 105, 0.04, 0.25, 0.75, 0.0);
    near("American call, no dividend", binomial_price(no_div, Exercise::American),
         binomial_price(no_div, Exercise::European), 1e-9);
    near("American put (Hull)",
         binomial_price({OptionType::Put, 50, 50, 0.10, 0.40, 5.0 / 12, 0}, Exercise::American, 2000), 4.283, 0.005);
    is_true("American put >= European put",
            binomial_price(put, Exercise::American) > binomial_price(put, Exercise::European));

    // For small moves the Greeks explain the P&L; unshifted P&L is zero.
    const auto grid = scenario_grid(call, {0.0, 0.01}, {0.0, 0.005});
    near("scenario count", static_cast<double>(grid.size()), 4, 0);
    near("no shift, no P&L", grid[0].pnl, 0.0, 1e-12);
    for (const Scenario& s : grid) near("Greeks explain small moves", s.greeks_pnl, s.pnl, 0.01);

    throws("negative spot", [] { black_scholes_price(with(OptionType::Call, -1)); });
    throws("zero volatility", [] { black_scholes_price(with(OptionType::Call, 100, 100, 0.05, 0)); });
    throws("impossible market price", [&] { implied_vol(call, 500.0); });
    throws("zero tree steps", [&] { binomial_price(call, Exercise::European, 0); });
    throws("too few paths", [&] { monte_carlo_price(call, 1); });

    std::printf("%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
