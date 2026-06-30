#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <map>
#include <numeric>
#include <sstream>
#include <string>
#include <vector>

struct Position {
  std::string ticker;
  double investment;
};

std::vector<double> load_prices(const std::string &path_name) {
  std::vector<double> prices = {};

  std::ifstream f(path_name);

  if (!f.is_open()) {
    std::cerr << "cannot open " << path_name << "\n";
    return {};
  }

  std::string line;
  std::getline(f, line); // skip header: "Date,TICKER"

  while (std::getline(f, line)) {
    if (line.empty()) {
      continue;
    }

    std::stringstream ss(line);
    std::string date, price;
    std::getline(ss, date, ',');
    std::getline(ss, price, ',');

    if (price.empty()) {
      continue;
    }

    try {
      prices.push_back(std::stod(price));
    } catch (...) {
    }
  }

  return prices;
}

std::vector<double> log_returns(const std::vector<double> &prices) {
  std::vector<double> price_returns;
  price_returns.reserve(prices.size());

  for (int i = 1; i < (int)prices.size(); i++) {
    price_returns.push_back(std::log(prices[i] / prices[i - 1]));
  }

  return price_returns;
}

static double vec_mean(const std::vector<double> &v) {
  return std::accumulate(v.begin(), v.end(), 0.0) / static_cast<double>(v.size());
}

static double vec_variance(const std::vector<double> &v, double mean) {
  double sq = 0.0;
  for (double r : v) {
    sq += (r - mean) * (r - mean);
  }
  return sq / (v.size() - 1);
}

// Cov(R_i, R_j) = sum((R_i - mu_i)(R_j - mu_j)) / (N - 1)
static double vec_covariance(const std::vector<double> &a, const std::vector<double> &b) {
  int n = std::min(a.size(), b.size());
  double mu_a = vec_mean(a);
  double mu_b = vec_mean(b);
  double cov = 0.0;
  for (int i = 0; i < n; i++) {
    cov += (a[i] - mu_a) * (b[i] - mu_b);
  }
  return cov / (n - 1);
}

// Builds the NxN variance-covariance matrix from a map of return vectors
static std::vector<std::vector<double>> build_cov_matrix(const std::vector<Position> &portfolio,
                                                         const std::map<std::string, std::vector<double>> &returns) {
  int n = portfolio.size();
  std::vector<std::vector<double>> sigma(n, std::vector<double>(n, 0.0));

  for (int i = 0; i < n; i++) {
    for (int j = 0; j < n; j++) {
      sigma[i][j] = vec_covariance(returns.at(portfolio[i].ticker), returns.at(portfolio[j].ticker));
    }
  }

  return sigma;
}

// Portfolio dollar variance: x' * Sigma * x
static double portfolio_dollar_variance(const std::vector<Position> &portfolio,
                                        const std::vector<std::vector<double>> &sigma) {
  int n = portfolio.size();
  double total = 0.0;
  for (int i = 0; i < n; i++) {
    for (int j = 0; j < n; j++) {
      total += portfolio[i].investment * portfolio[j].investment * sigma[i][j];
    }
  }
  return total;
}

const double ALPHA = 2.33; // 99% confidence z-score
const int DAYS = 5;

int main() {
  // CSV File Format (Date,Close Price)
  // Nameing scheme (time_frame)_(Ticker): eg. 1y_AMD; 1y_AMZN
  std::vector<Position> portfolio = {
      {"AAPL", 100'000.0},
      {"TSLA", 500'000.0},
      {"AMZN", 300'000.0},
      {"PLTR", 1'000'000.0},

  };

  // Load log returns for every ticker
  std::map<std::string, std::vector<double>> all_returns;
  for (const auto &pos : portfolio) {
    auto prices = load_prices("./data/1y_" + pos.ticker + ".csv");
    if (prices.empty()) {
      std::cerr << "No price data for " << pos.ticker << std::endl;
      return 1;
    }
    all_returns[pos.ticker] = log_returns(prices);
  }

  // Check if vecs have the same size;
  int vec_size = 0;
  for (auto t : all_returns) {
    if (vec_size == 0) {
      vec_size = t.second.size();
    } else if (vec_size != t.second.size()) {
      std::cerr << "Horizons not the same size " << std::endl;

      return 1;
    }
  }

  // Individual VaRs + undiversified sum
  printf("%-8s  %12s  %12s  %12s\n", "Ticker", "Investment", "Std Dev", "VaR (99%)");
  printf("%-8s  %12s  %12s  %12s\n", "------", "----------", "-------", "---------");

  double undiversified_var = 0.0;
  for (const auto &pos : portfolio) {
    const auto &rets = all_returns[pos.ticker];
    double mean = vec_mean(rets);
    double sigma = std::sqrt(vec_variance(rets, mean));
    double var = ALPHA * sigma * pos.investment * std::sqrt(DAYS);
    undiversified_var += var;
    printf("%-8s  %12.2f  %12.6f  %12.2f\n", pos.ticker.c_str(), pos.investment, sigma, var);
  }

  // Portfolio (diversified) VaR via variance-covariance matrix
  auto cov_matrix = build_cov_matrix(portfolio, all_returns);
  double dollar_variance = portfolio_dollar_variance(portfolio, cov_matrix);
  double portfolio_var = ALPHA * std::sqrt(dollar_variance) * std::sqrt(DAYS);

  printf("\n");
  printf("%-30s  %12.2f\n", "Undiversified VaR (sum):", undiversified_var);
  printf("%-30s  %12.2f\n", "Portfolio VaR (diversified):", portfolio_var);
  printf("%-30s  %12.2f\n", "Diversification benefit ($):", undiversified_var - portfolio_var);

  return 0;
}
