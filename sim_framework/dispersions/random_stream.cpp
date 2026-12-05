#include "random_stream.hpp"

#include <array>
#include <cmath>

RandomStream::RandomStream(uint64_t seed) {
    engine.seed(seed);
}

double RandomStream::uniform(double min, double max) {
    std::uniform_real_distribution<double> distribution(min, max);
    return distribution(engine);
}

int64_t RandomStream::uniform_int(int64_t min, int64_t max) {
    std::uniform_int_distribution<int64_t> distribution(min, max);
    return distribution(engine);
}

double RandomStream::gaussian(double mean, double std, double limit_sigma) {
    double sigma_draw = standard_normal(engine);

    bool draw_is_past_limit = std::fabs(sigma_draw) > limit_sigma;

    while (draw_is_past_limit == true) {
        sigma_draw         = standard_normal(engine);
        draw_is_past_limit = std::fabs(sigma_draw) > limit_sigma;
    }

    return mean + std * sigma_draw;
}

double RandomStream::chi_squared(int dof) {
    std::chi_squared_distribution<double> distribution(dof);
    return distribution(engine);
}

// std::lognormal_distribution needs a sigma above zero, and a sigma of zero is just the median
double RandomStream::log_normal(double median, double sigma) {
    bool sigma_is_zero = sigma == 0.0;

    if (sigma_is_zero == true) {
        return median;
    }

    std::lognormal_distribution<double> distribution(std::log(median), sigma);
    return distribution(engine);
}

// std::poisson_distribution needs a mean above zero, and a mean of zero always gives zero
int64_t RandomStream::poisson(double mean) {
    bool mean_is_zero = mean == 0.0;

    if (mean_is_zero == true) {
        return 0;
    }

    std::poisson_distribution<int64_t> distribution(mean);
    return distribution(engine);
}

// Four standard normal components, normalized: this gives every attitude the same
// chance, where uniform components would favor some attitudes over others
quat<double> RandomStream::random_quat() {
    std::array<double, 4> components;
    double length_squared = 0.0;

    bool too_short_to_normalize = true;

    while (too_short_to_normalize == true) {
        length_squared = 0.0;

        for (std::size_t i = 0; i < 4; i++) {
            components[i]   = standard_normal(engine);
            length_squared += components[i] * components[i];
        }

        too_short_to_normalize = length_squared < 1e-12;
    }

    double length = std::sqrt(length_squared);

    for (std::size_t i = 0; i < 4; i++) {
        components[i] = components[i] / length;
    }

    quat<double> attitude;
    attitude = components;

    return attitude;
}

// Mixing after each input keeps different combinations from landing on the same
// seed, which XORing the inputs together would not (1 ^ 2 == 2 ^ 1)
uint64_t RandomStream::app_seed(uint64_t initial_seed, uint64_t run_number, int priority, uint64_t seed_index) {
    uint64_t seed = splitmix64(initial_seed);
    seed          = splitmix64(seed ^ run_number);
    seed          = splitmix64(seed ^ static_cast<uint64_t>(priority));
    seed          = splitmix64(seed ^ seed_index);

    return seed;
}

// SplitMix64's mixing function. Every step can be undone, so different inputs always
// give different outputs, and changing one input bit changes about half the output bits
uint64_t RandomStream::splitmix64(uint64_t value) {
    value = value + 0x9e3779b97f4a7c15ULL;
    value = (value ^ (value >> 30)) * 0xbf58476d1ce4e5b9ULL;
    value = (value ^ (value >> 27)) * 0x94d049bb133111ebULL;

    return value ^ (value >> 31);
}
