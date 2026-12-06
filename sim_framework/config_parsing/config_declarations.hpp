#ifndef CONFIG_DECLARATIONS_HPP
#define CONFIG_DECLARATIONS_HPP

// What an app's configure_model() receives: its `app_config:` values and its
// seeds for the run. The reader behind it belongs to the framework, the same way
// IoDeclarations only lets declare_io() name ports.
//
//   declare.config("angle_random_walk_1_sigma", model_config.arw_1_sigma);
//   declare.config_optional("outages_enabled", model_config.outages_enabled, false);
//   model_config.random_seed = declare.get_seed(1);
//
// Whether a value is a constant or a dispersion is decided in the YAML file; see
// app_config_reader.hpp for the dispersions and member types.

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <type_traits>

#include "app_config_reader.hpp"
#include "../dispersions/random_stream.hpp"

class ConfigDeclarations {
public:
    ConfigDeclarations(AppConfigReader& reader, uint64_t initial_random_seed, uint64_t current_run_number, int app_priority)
    : wrapped_reader(reader), initial_seed(initial_random_seed), run_number(current_run_number), priority(app_priority) {}

    template<typename T>
    void config(const std::string& key, T& member) {
        wrapped_reader.read(key, member);
    }

    // Uses `default_value` when the file does not have the key. The type comes
    // from the member, so a default written as 1 works for a double
    template<typename T>
    void config_optional(const std::string& key, T& member, const std::type_identity_t<T>& default_value) {
        wrapped_reader.read_optional(key, member, default_value);
    }

    // A different seed for every app, run, and seed_index, starting at 1 since index 0
    // seeds the app's dispersions. Returns 0 during the check before the threads start
    uint64_t get_seed(std::size_t seed_index) {
        bool index_is_dispersion_seed = seed_index == 0;

        if (index_is_dispersion_seed == true) {
            throw std::logic_error("[APP CONFIG] " + wrapped_reader.app_name() + ": get_seed(0) is the seed of the "
                                   "app's dispersions, so get_seed() starts at 1");
        }

        bool checking_before_runs = wrapped_reader.checking_before_runs();

        if (checking_before_runs == true) {
            return 0;
        }

        return RandomStream::app_seed(initial_seed, run_number, priority, seed_index);
    }

private:
    AppConfigReader& wrapped_reader;
    uint64_t initial_seed;
    uint64_t run_number;
    int priority;
};

#endif
