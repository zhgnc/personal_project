#ifndef RANDOM_STREAM_HPP
#define RANDOM_STREAM_HPP

// One app's stream of random draws for one run, using <random>'s distributions.
// A seed gives the same draws with the same compiler and standard library.

#include <cstdint>
#include <random>

#include "../../math/math.hpp"

class RandomStream {
public:
    explicit RandomStream(uint64_t seed);

    double uniform(double min, double max);
    int64_t uniform_int(int64_t min, int64_t max); // min and max are both possible

    double gaussian(double mean, double std);

    // Draws again whenever the value lands more than limit_sigma standard deviations out
    double gaussian(double mean, double std, double limit_sigma);

    double chi_squared(int dof);
    double log_normal(double median, double sigma);
    int64_t poisson(double mean);

    // Every attitude is equally likely
    quat<double> random_quat();

    // An app's seed for one run. Index 0 seeds the app's dispersions and get_seed(n) is index n
    static uint64_t app_seed(uint64_t initial_seed, uint64_t run_number, int priority, uint64_t seed_index);

private:
    static uint64_t splitmix64(uint64_t value);

    std::mt19937_64 engine;
    std::normal_distribution<double> standard_normal{0.0, 1.0};
};

#endif
