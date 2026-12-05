#include "random_stream.hpp"

#include <array>
#include <cmath>
#include <limits>

RandomStream::RandomStream(uint64_t seed) {
    engine.seed(seed);
}

double RandomStream::uniform(double min, double max) {
    return min + (max - min) * uniform_01();
}

// Draws that fall in the uneven top end of the engine's range are thrown away,
// so every value from min to max is equally likely
int64_t RandomStream::uniform_int(int64_t min, int64_t max) {
    uint64_t value_count = static_cast<uint64_t>(max - min) + 1;
    uint64_t engine_max  = std::numeric_limits<uint64_t>::max();
    uint64_t fair_limit  = engine_max - (engine_max % value_count);

    uint64_t draw = engine();

    bool draw_is_in_uneven_top = draw >= fair_limit;

    while (draw_is_in_uneven_top == true) {
        draw                  = engine();
        draw_is_in_uneven_top = draw >= fair_limit;
    }

    return min + static_cast<int64_t>(draw % value_count);
}

double RandomStream::gaussian(double mean, double std, double limit_sigma) {
    double sigma_draw = standard_normal();

    bool draw_is_past_limit = std::fabs(sigma_draw) > limit_sigma;

    while (draw_is_past_limit == true) {
        sigma_draw         = standard_normal();
        draw_is_past_limit = std::fabs(sigma_draw) > limit_sigma;
    }

    return mean + std * sigma_draw;
}

// The sum of `dof` squared standard normal draws
double RandomStream::chi_squared(int dof) {
    double sum = 0.0;

    for (int i = 0; i < dof; i++) {
        double sigma_draw = standard_normal();
        sum += sigma_draw * sigma_draw;
    }

    return sum;
}

double RandomStream::log_normal(double median, double sigma) {
    return median * std::exp(sigma * standard_normal());
}

// Counts how many exponential arrival times fit inside `mean`. This is exact for
// any mean and never underflows, unlike multiplying uniform draws together
int64_t RandomStream::poisson(double mean) {
    int64_t count   = 0;
    double  elapsed = -std::log(1.0 - uniform_01());

    bool arrival_fits = elapsed < mean;

    while (arrival_fits == true) {
        count++;
        elapsed     += -std::log(1.0 - uniform_01());
        arrival_fits = elapsed < mean;
    }

    return count;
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
            components[i]   = standard_normal();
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

// The top 53 bits of a draw, scaled to [0, 1), so every value is exactly representable
double RandomStream::uniform_01() {
    return static_cast<double>(engine() >> 11) * (1.0 / 9007199254740992.0);
}

// Box-Muller. The first uniform is moved to (0, 1] so the log never sees zero
double RandomStream::standard_normal() {
    double first  = 1.0 - uniform_01();
    double second = uniform_01();

    double two_pi = 6.283185307179586;

    return std::sqrt(-2.0 * std::log(first)) * std::cos(two_pi * second);
}
