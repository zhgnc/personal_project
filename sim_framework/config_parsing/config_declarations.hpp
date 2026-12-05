#ifndef CONFIG_DECLARATIONS_HPP
#define CONFIG_DECLARATIONS_HPP

// What an app's configure_model() receives: its `app_config:` values and the
// run's randomness, which is everything needed to build the model. The reader
// behind it belongs to the framework, the same way IoDeclarations only lets
// declare_io() name ports.
//
//   config.param("angle_random_walk_1_sigma", model_config.arw_1_sigma);
//   config.param_optional("outages_enabled", model_config.outages_enabled, false);
//   model_config.random_seed = config.get_seed();
//
// Supported member types: bool, int, double, std::string, quat<double> and
// vector<double, N> (both written as a list of numbers in the file)
//
// configure_model() also runs once before the threads start, to report every
// config problem up front. There is no run yet, so the randomness calls return
// placeholders then: seed 0, and the mean or midpoint of each draw.

#include <cstdint>
#include <string>
#include <type_traits>

#include "app_config_reader.hpp"
#include "../sim_main_loop/sim_control.hpp"

class ConfigDeclarations {
public:
    // `sim_ctrl` is nullptr during the check before the threads start
    ConfigDeclarations(AppConfigReader& reader, SimControl* sim_ctrl) : wrapped_reader(reader), run_ctrl(sim_ctrl) {}

    template<typename T>
    void param(const std::string& key, T& member) {
        wrapped_reader.read(key, member);
    }

    // Uses `default_value` when the file does not have the key. The type comes
    // from the member, so a default written as 1 works for a double
    template<typename T>
    void param_optional(const std::string& key, T& member, const std::type_identity_t<T>& default_value) {
        wrapped_reader.read_optional(key, member, default_value);
    }

    uint64_t get_seed() {
        bool checking_before_runs = run_ctrl == nullptr;

        if (checking_before_runs == true) {
            return 0;
        }

        return run_ctrl->get_seed();
    }

    double sample_normal(double mean, double std) {
        bool checking_before_runs = run_ctrl == nullptr;

        if (checking_before_runs == true) {
            return mean;
        }

        return run_ctrl->sample_normal(mean, std);
    }

    double sample_uniform(double lower_bound, double upper_bound) {
        bool checking_before_runs = run_ctrl == nullptr;

        if (checking_before_runs == true) {
            return (lower_bound + upper_bound) / 2.0;
        }

        return run_ctrl->sample_uniform(lower_bound, upper_bound);
    }

    double sample_uniform_percent(double mean, double percent) {
        bool checking_before_runs = run_ctrl == nullptr;

        if (checking_before_runs == true) {
            return mean;
        }

        return run_ctrl->sample_uniform_percent(mean, percent);
    }

private:
    AppConfigReader& wrapped_reader;
    SimControl* run_ctrl;
};

#endif
