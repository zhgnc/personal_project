#ifndef CONFIG_DECLARATIONS_HPP
#define CONFIG_DECLARATIONS_HPP

// What an app's configure_model() receives. It can only name the `app_config:`
// values it reads and the members they go into, the same way IoDeclarations only
// lets declare_io() name ports. The reader behind it belongs to the framework.
//
//   config.param("angle_random_walk_1_sigma", model_config.arw_1_sigma);
//   config.param_optional("outages_enabled", model_config.outages_enabled, false);
//
// Supported member types: bool, int, double, std::string, quat<double> and
// vector<double, N> (both written as a list of numbers in the file)

#include <string>
#include <type_traits>

#include "app_config_reader.hpp"

class ConfigDeclarations {
public:
    explicit ConfigDeclarations(AppConfigReader& reader) : wrapped_reader(reader) {}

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

private:
    AppConfigReader& wrapped_reader;
};

#endif
