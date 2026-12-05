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
