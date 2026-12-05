#ifndef RANDOM_STREAM_HPP
#define RANDOM_STREAM_HPP

// One app's stream of random draws for one run. The engine (mt19937_64) gives
// the same raw numbers on every compiler, and the distributions are written here
// instead of taken from <random>, whose algorithms differ between GCC and MSVC.
// Uniform and integer draws match bit for bit everywhere; draws that use log, exp
// or cos can differ in the last bit between math libraries.

#include <cstdint>
#include <random>

#include "../../math/math.hpp"

class RandomStream {
public:
    explicit RandomStream(uint64_t seed);

    double uniform(double min, double max);
    int64_t uniform_int(int64_t min, int64_t max); // min and max are both possible

    // Draws again whenever the value lands more than limit_sigma standard deviations out
    double gaussian(double mean, double std, double limit_sigma);

    double chi_squared(int dof);
    double log_normal(double median, double sigma);
    int64_t poisson(double mean);

    // Every attitude is equally likely
    quat<double> random_quat();

private:
    double uniform_01(); // In [0, 1)
    double standard_normal();

    std::mt19937_64 engine;
};

#endif
