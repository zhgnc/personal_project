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

class ConfigDeclarations {
public:
    // `app_seed_start` is the first of this app's `max_seeds_per_app` seeds for the run.
    // Slot 0 seeds the app's dispersions, so get_seed() hands out the slots after it
    ConfigDeclarations(AppConfigReader& reader, uint64_t app_seed_start, uint64_t max_seeds_per_app)
    : wrapped_reader(reader), seed_start(app_seed_start), seed_count(max_seeds_per_app) {}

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

    // Seeds 1 to max_seeds_per_app - 1, different for every app and every run.
    // Returns 0 during the check before the threads start
    uint64_t get_seed(std::size_t seed_index) {
        bool index_is_out_of_range = seed_index < 1 || seed_index >= seed_count;

        if (index_is_out_of_range == true) {
            throw std::logic_error("[APP CONFIG] " + wrapped_reader.app_name() + ": get_seed(" +
                                   std::to_string(seed_index) + ") is out of range. It takes 1 to "
                                   "max_seeds_per_app - 1, and `max_seeds_per_app` is " + std::to_string(seed_count) +
                                   " in the sim config (slot 0 seeds the app's dispersions)");
        }

        bool checking_before_runs = wrapped_reader.checking_before_runs();

        if (checking_before_runs == true) {
            return 0;
        }

        return seed_start + seed_index;
    }

private:
    AppConfigReader& wrapped_reader;
    uint64_t seed_start;
    uint64_t seed_count;
};

#endif
