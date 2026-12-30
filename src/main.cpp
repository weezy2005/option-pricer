#include <chrono>
#include <cstdio>
#include <exception>
#include <string>

#include "pricer/models.hpp"

namespace {

double number(const char* text) {
    std::size_t used = 0;
    const std::string s = text;
    const double value = std::stod(s, &used);
    if (used != s.size()) throw std::invalid_argument("not a number: " + s);
    return value;
}

void report(const pricer::Option& o) {
    using namespace pricer;
    const double bs = black_scholes_price(o);
    const Greeks g = black_scholes_greeks(o);

    constexpr std::uint64_t pairs = 5'000'000;
    const auto start = std::chrono::steady_clock::now();
    const MonteCarloResult mc = monte_carlo_price(o, pairs);
    const std::chrono::duration<double, std::milli> ms = std::chrono::steady_clock::now() - start;

    std::printf("Black-Scholes        %10.4f\n", bs);
    std::printf("Monte Carlo          %10.4f  (std error %.5f, 10M paths, %.0f ms)\n", mc.price,
                mc.std_error, ms.count());
    std::printf("Binomial, European   %10.4f\n", binomial_price(o, Exercise::European));
    std::printf("Binomial, American   %10.4f\n\n", binomial_price(o, Exercise::American));
    std::printf("Delta %.4f  Gamma %.4f  Vega %.4f/pt  Theta %.4f/day  Rho %.4f/pt\n\n", g.delta,
                g.gamma, g.vega / 100, g.theta / 365, g.rho / 100);

    std::printf("Mark-to-market impact (full revaluation vs delta-gamma-vega estimate)\n");
    std::printf("%8s %8s %10s %10s\n", "spot", "vol", "P&L", "estimate");
    for (const Scenario& s : scenario_grid(o, {-0.10, -0.05, 0.05, 0.10}, {0.0, 0.05})) {
        std::printf("%+7.0f%% %+6.0fpt %10.4f %10.4f\n", s.spot_shift * 100, s.vol_shift * 100, s.pnl,
                    s.greeks_pnl);
    }
}

}  // namespace

int main(int argc, char** argv) {
    const std::string type = argc > 1 ? argv[1] : "";
    if (argc < 7 || argc > 8 || (type != "call" && type != "put")) {
        std::fprintf(stderr, "usage: option_pricer call|put SPOT STRIKE RATE VOL YEARS [DIVIDEND]\n"
                             "example: option_pricer call 100 100 0.05 0.20 1\n");
        return 2;
    }
    try {
        report({type == "call" ? pricer::OptionType::Call : pricer::OptionType::Put, number(argv[2]),
                number(argv[3]), number(argv[4]), number(argv[5]), number(argv[6]),
                argc == 8 ? number(argv[7]) : 0.0});
    } catch (const std::exception& e) {
        std::fprintf(stderr, "error: %s\n", e.what());
        return 1;
    }
}
