# option-pricer

A C++20 library and command-line tool that prices equity options three ways and
reports their risk.

| Model | Exercise | Notes |
|---|---|---|
| Black-Scholes-Merton | European | Closed form, with delta, gamma, vega, theta and rho |
| Monte Carlo | European | Multithreaded, antithetic variates, standard error |
| Binomial tree (CRR) | European, American | Early exercise, O(steps) memory |

It also solves for implied volatility and shows the mark-to-market impact of spot
and volatility shifts, comparing full revaluation with a delta-gamma-vega estimate.
A continuous dividend yield is supported throughout.

## Build and test

Needs CMake 3.20+ and a C++20 compiler with `std::jthread` (GCC, MSVC or recent Clang).

```bash
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

## Use

```
option_pricer call|put SPOT STRIKE RATE VOL YEARS [DIVIDEND]
```

```
$ option_pricer call 100 100 0.05 0.20 1
Black-Scholes           10.4506
Monte Carlo             10.4521  (std error 0.00329, 10M paths, 181 ms)
Binomial, European      10.4486
Binomial, American      10.4486

Delta 0.6368  Gamma 0.0188  Vega 0.3752/pt  Theta -0.0176/day  Rho 0.5323/pt
```

Timing depends on the machine.

## How it works

- **Monte Carlo.** The terminal price under geometric Brownian motion is known
  exactly, so each path takes one normal draw and has no time-step error. Paths are
  split into fixed blocks, each with its own seeded generator, so a given seed
  returns the same answer on any number of threads.
- **Implied volatility.** Newton's method uses vega as the derivative and falls back
  to bisection when a step leaves the bracket, which keeps it stable where vega is
  close to zero.
- **Binomial tree.** Values are rolled back in a single row rather than a full tree.

## Tests

The tests check published textbook values, put-call parity, every Greek against
finite differences, convergence of both numerical models to the closed form,
identical Monte Carlo results across thread counts, implied volatility round trips,
and rejection of invalid input.

## Limitations

Volatility and rates are constant, dividends are a continuous yield, and Monte Carlo
covers European exercise only.
