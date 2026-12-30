#include <algorithm>
#include <atomic>
#include <cmath>
#include <random>
#include <stdexcept>
#include <thread>
#include <vector>

#include "pricer/models.hpp"

namespace pricer {
namespace {

constexpr std::uint64_t kBlockSize = 1 << 16;

struct Sums {
    double value{0.0};
    double squared{0.0};
};

}  // namespace

MonteCarloResult monte_carlo_price(const Option& o, std::uint64_t pairs, std::uint64_t seed,
                                   unsigned threads) {
    validate(o);
    if (pairs < 2) throw std::invalid_argument("need at least 2 path pairs");

    // Under geometric Brownian motion the terminal price has an exact solution,
    // so a European payoff needs one draw per path and has no time-step error.
    const double drift = (o.rate - o.dividend - 0.5 * o.vol * o.vol) * o.expiry;
    const double sd = o.vol * std::sqrt(o.expiry);

    const std::uint64_t blocks = (pairs + kBlockSize - 1) / kBlockSize;
    std::vector<Sums> results(blocks);
    std::atomic<std::uint64_t> next{0};

    const auto work = [&] {
        for (std::uint64_t b = next.fetch_add(1); b < blocks; b = next.fetch_add(1)) {
            std::seed_seq seq{static_cast<std::uint32_t>(seed), static_cast<std::uint32_t>(seed >> 32),
                              static_cast<std::uint32_t>(b), static_cast<std::uint32_t>(b >> 32)};
            std::mt19937_64 rng(seq);
            std::normal_distribution<double> normal;

            Sums sums;  // local, so threads never write to the same cache line in the loop
            const std::uint64_t count = std::min(kBlockSize, pairs - b * kBlockSize);
            for (std::uint64_t i = 0; i < count; ++i) {
                const double z = normal(rng);
                const double up = payoff(o, o.spot * std::exp(drift + sd * z));
                const double down = payoff(o, o.spot * std::exp(drift - sd * z));
                const double mean = 0.5 * (up + down);
                sums.value += mean;
                sums.squared += mean * mean;
            }
            results[b] = sums;
        }
    };

    if (threads == 0) threads = std::max(1u, std::thread::hardware_concurrency());
    threads = static_cast<unsigned>(std::min<std::uint64_t>(threads, blocks));
    {
        std::vector<std::jthread> pool;
        for (unsigned t = 1; t < threads; ++t) pool.emplace_back(work);
        work();
    }  // jthread joins here

    Sums total;
    for (const Sums& s : results) {
        total.value += s.value;
        total.squared += s.squared;
    }
    const double n = static_cast<double>(pairs);
    const double mean = total.value / n;
    const double variance = std::max(0.0, (total.squared - n * mean * mean) / (n - 1.0));
    const double discount = std::exp(-o.rate * o.expiry);
    return {discount * mean, discount * std::sqrt(variance / n)};
}

}  // namespace pricer
