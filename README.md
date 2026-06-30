# cpp_var — Portfolio Value at Risk (VaR)

A C++ implementation of the parametric variance-covariance VaR model for a multi-asset portfolio. A small Python helper downloads and caches the required price history from Yahoo Finance.

---

## Quick Start

### 1. Download price data

```bash
uv run data_downloader.py AAPL TSLA AMZN PLTR
```

This fetches 1 year of daily adjusted close prices for each ticker and saves them to `data/1y_<TICKER>.csv`. Files are SHA-256 hashed so repeated runs skip the network call and read from cache. Pass `--force` to always re-download.

### 2. Build and run

```bash
make
```

`make` compiles `main.cpp` with `clang++ -std=c++23` and immediately runs the binary. You can also run the two steps separately:

```bash
make build   # compile only  →  produces ./main
make run     # run only
make clean   # delete ./main
```

To change the portfolio, edit the `portfolio` vector at the top of `main()` in `main.cpp`:

```cpp
std::vector<Position> portfolio = {
    {"AAPL", 100'000.0},
    {"TSLA", 500'000.0},
    {"AMZN", 300'000.0},
    {"PLTR", 1'000'000.0},
};
```

Each `Position` is a ticker string and a dollar investment. The ticker must have a matching CSV in `data/`.

---

## How VaR is Calculated

The program uses the **parametric (variance-covariance) method**, which assumes log returns are normally distributed.

### Step 1 — Log returns

For each ticker, daily log returns are computed from the price series:

$$r_t = \ln\!\left(\frac{P_t}{P_{t-1}}\right)$$

### Step 2 — Individual VaR

For each position the daily volatility (standard deviation of log returns) is estimated, then scaled to the chosen time horizon and confidence level:

$$\text{VaR}_i = \alpha \cdot \sigma_i \cdot x_i \cdot \sqrt{T}$$

| Symbol | Meaning |
|--------|---------|
| $\alpha$ | z-score for the confidence level (2.33 for 99%) |
| $\sigma_i$ | daily std dev of log returns for asset $i$ |
| $x_i$ | dollar investment in asset $i$ |
| $T$ | time horizon in trading days (currently 5) |

### Step 3 — Variance-covariance matrix

A full $N \times N$ covariance matrix $\Sigma$ is built from all pairs of return series:

$$\Sigma_{ij} = \frac{1}{N-1} \sum_{t=1}^{N}(r_{i,t} - \mu_i)(r_{j,t} - \mu_j)$$

The diagonal entries are the individual variances; the off-diagonal entries capture how assets move together.

### Step 4 — Portfolio (diversified) VaR

The portfolio dollar variance is computed as the quadratic form $x^\top \Sigma\, x$:

$$\text{Dollar Variance} = \sum_{i}\sum_{j} x_i \cdot x_j \cdot \Sigma_{ij}$$

Portfolio VaR is then:

$$\text{VaR}_\Pi = \alpha \cdot \sqrt{\text{Dollar Variance}} \cdot \sqrt{T}$$

---

## Sample Output Explained

```
Ticker      Investment       Std Dev     VaR (99%)
------      ----------       -------     ---------
AAPL         100000.00      0.014877       7750.97
TSLA         500000.00      0.028120      73252.75
AMZN         300000.00      0.019585      30611.88
PLTR        1000000.00      0.032491     169281.09

Undiversified VaR (sum):           280896.70
Portfolio VaR (diversified):       222893.18
Diversification benefit ($):        58003.52
```

**Per-ticker rows** — each shows the daily volatility and the 5-day 99% VaR for that position in isolation. PLTR has the highest volatility (σ = 0.032) and the largest single-position VaR ($169k) despite its $1M allocation reflecting how much more it moves day-to-day than AAPL.

**Undiversified VaR ($280,896)** — the naive sum of all individual VaRs. This is the worst-case figure and assumes every asset crashes simultaneously by its maximum amount on the same day (perfect positive correlation). It is an upper bound.

**Portfolio VaR ($222,893)** — the true risk of the combined portfolio from the matrix formula. Because the assets do not move in perfect lockstep, the bad days for TSLA are not always the bad days for AAPL or AMZN, which reduces the aggregate risk.

**Diversification benefit ($58,003)** — the difference between the two. This $58k represents real risk that simply vanishes by holding multiple assets instead of one concentrated position. It is the dollar value of diversification.

> The portfolio VaR can never exceed the undiversified sum and equals it only if every pair of assets has a correlation of exactly +1.
