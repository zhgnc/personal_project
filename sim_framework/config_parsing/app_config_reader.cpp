#include "app_config_reader.hpp"

#include <cmath>
#include <stdexcept>

// The connection parser has already checked that the file has an `app_config:` map
AppConfigReader::AppConfigReader(const std::string& app_name, 
                                 const std::string& path_to_config, 
                                 RandomStream* stream,
                                 const SimConfigValues& sim_config_values) {
    
    yaml_utilities    = YamlParserUtilities("[APP CONFIG]", app_name, path_to_config);
    dispersion_stream = stream;
    sim_values        = sim_config_values;

    if (path_to_config.empty() == true) { // A Lua script, the only app without a config file
        app_config = YAML::Node(YAML::NodeType::Map);
        return;
    }

    YAML::Node root = yaml_utilities.load_root();

    app_config = root["app_config"];
}

void AppConfigReader::read(const std::string& key, bool& value) {
    record_read_key(key);
    yaml_utilities.extract_bool(app_config, line_of_key(key), key.c_str(), value);
}

void AppConfigReader::read(const std::string& key, std::string& value) {
    record_read_key(key);
    yaml_utilities.extract_string(app_config, line_of_key(key), key.c_str(), value);
}

void AppConfigReader::read(const std::string& key, int& value) {
    ValueShape shape;
    shape.integer_elements = true;
    shape.type_name        = "int";

    ElementValues numbers;

    bool valid_value = read_numbers(key, shape, numbers);

    if (valid_value == true) {
        value = static_cast<int>(numbers[0]);
    }
}

void AppConfigReader::read(const std::string& key, double& value) {
    ValueShape shape;
    shape.type_name = "double";

    ElementValues numbers;

    bool valid_value = read_numbers(key, shape, numbers);

    if (valid_value == true) {
        value = numbers[0];
    }
}

// A constant quat is a list of 4 numbers; its only dispersion is random_quat
void AppConfigReader::read(const std::string& key, quat<double>& value) {
    record_read_key(key);

    std::size_t line = line_of_key(key);
    YAML::Node node  = app_config[key];

    bool value_is_dispersed = node.IsMap() == true;

    if (value_is_dispersed == true) {
        read_random_quat(node, line, key, value);
        return;
    }

    std::array<double, 4> numbers;

    bool valid_list = yaml_utilities.extract_double_list(app_config, line, key.c_str(), numbers);

    if (valid_list == true) {
        value = numbers;
    }
}

// Without this a misspelled key in the file would be silently ignored: the file
// looks right and the setting does nothing
void AppConfigReader::check_unread_keys() {
    for (YAML::const_iterator it = app_config.begin(); it != app_config.end(); it++) {
        bool key_is_not_a_name = it->first.IsScalar() == false;

        if (key_is_not_a_name == true) {
            yaml_utilities.record_error(yaml_utilities.line_label(yaml_utilities.line_of(it->first)) +
                                        "`app_config:` contains a key that is not a plain name");
            continue;
        }

        std::string key  = it->first.as<std::string>();
        bool key_is_read = false;

        for (std::size_t i = 0; i < read_key_count; i++) {
            key_is_read = key_is_read || read_keys[i] == key;
        }

        if (key_is_read == false) {
            yaml_utilities.record_error(yaml_utilities.line_label(yaml_utilities.line_of(it->first)) + "Unknown key '" +
                                        key + "' in `app_config:` (valid keys: " + list_read_keys() + ")");
        }
    }
}

void AppConfigReader::throw_if_errors() const {
    yaml_utilities.throw_if_errors();
}

// A plain value is a user config value or a value from the sim, and a map `{ }` is a dispersion
bool AppConfigReader::read_numbers(const std::string& key, const ValueShape& shape, ElementValues& values_out) {
    record_read_key(key);

    std::size_t line = line_of_key(key);
    YAML::Node node  = app_config[key];

    bool key_is_missing = node.IsDefined() == false;

    if (key_is_missing == true) {
        yaml_utilities.record_error(yaml_utilities.line_label(line) + "Entry is missing required key '" + key +
                                    "' (found: " + YamlParserUtilities::joined_map_keys(app_config) + ")");
        return false;
    }

    bool value_names_a_sim_value = node.IsScalar() == true && node.Scalar().starts_with("sim.") == true;

    if (value_names_a_sim_value == true) {
        return read_sim_value(node.Scalar(), line, key, shape, values_out);
    }

    bool value_is_dispersed = node.IsMap() == true;

    if (value_is_dispersed == true) {
        return read_dispersion(node, line, key, shape, values_out);
    }

    return read_number_list(node, line, "The value of '" + key + "'", shape, false, shape.integer_elements, values_out);
}

bool AppConfigReader::read_sim_value(const std::string& reference, 
                                     std::size_t line,
                                     const std::string& key,
                                     const ValueShape& shape, 
                                     ElementValues& values_out) {
    double value = 0.0;

    if (reference == "sim.app_rate_hz") {
        value = sim_values.app_rate_hz;

    } else if (reference == "sim.app_dt_sec") {
        value = sim_values.app_dt_sec;

    } else if (reference == "sim.run_number") {
        value = static_cast<double>(sim_values.run_number);
        
    } else {
        yaml_utilities.record_error(yaml_utilities.line_label(line) + "The value of '" + key + "' names '" + reference +
                                    "', which is not a sim value (available: sim.app_rate_hz, sim.app_dt_sec, "
                                    "sim.run_number)");
        return false;
    }

    bool member_is_not_one_number = element_count(shape) != 1;

    if (member_is_not_one_number == true) {
        yaml_utilities.record_error(yaml_utilities.line_label(line) + "The value of '" + key + "' names '" + reference +
                                    "', which is one number, but the member is " + shape.type_name);
        return false;
    }

    bool number_is_not_whole = shape.integer_elements == true && std::floor(value) != value;

    if (number_is_not_whole == true) {
        yaml_utilities.record_error(yaml_utilities.line_label(line) + "The value of '" + key + "' names '" + reference +
                                    "', which is not a whole number, but the member is " + shape.type_name);
        return false;
    }

    values_out[0] = value;
    return true;
}

// A list matching the member's shape: N numbers for a vector, R rows of C numbers
// for a matrix. With `one_number_for_all`, one number also fills every element
bool AppConfigReader::read_number_list(const YAML::Node& node, std::size_t line, const std::string& label,
                                       const ValueShape& shape, bool one_number_for_all, bool whole_numbers,
                                       ElementValues& values_out) {
    std::size_t count = element_count(shape);

    bool node_has_no_value = node.IsNull() == true;

    if (node_has_no_value == true) {
        yaml_utilities.record_error(yaml_utilities.line_label(line) + label + " has no value");
        return false;
    }

    bool node_is_one_number = node.IsScalar() == true;
    bool one_number_fits    = count == 1 || one_number_for_all == true;

    if (node_is_one_number == true && one_number_fits == true) {
        double number = 0.0;

        if (read_number(node, line, label, whole_numbers, number) == false) {
            return false;
        }

        for (std::size_t i = 0; i < count; i++) {
            values_out[i] = number;
        }

        return true;
    }

    bool member_is_one_number = count == 1;
    bool shape_is_vector      = shape.columns == 1;
    bool shape_matches        = member_is_one_number == false && node.IsSequence() == true && node.size() == shape.rows;

    for (std::size_t row = 0; row < shape.rows && shape_matches == true && shape_is_vector == false; row++) {
        shape_matches = node[row].IsSequence() == true && node[row].size() == shape.columns;
    }

    if (shape_matches == false) {
        yaml_utilities.record_error(yaml_utilities.line_label(line) + label + " must be " +
                                    describe_shape(shape, one_number_for_all) + " (member is " + shape.type_name + ")");
        return false;
    }

    for (std::size_t row = 0; row < shape.rows; row++) {
        for (std::size_t column = 0; column < shape.columns; column++) {
            YAML::Node item;

            if (shape_is_vector == true) {
                item = node[row];
            } else {
                item = node[row][column];
            }

            if (read_number(item, line, label, whole_numbers, values_out[row * shape.columns + column]) == false) {
                return false;
            }
        }
    }

    return true;
}

bool AppConfigReader::read_number(const YAML::Node& node, std::size_t line, const std::string& label,
                                  bool whole_number, double& value_out) {
    std::string expected = "a number";

    if (whole_number == true) {
        expected = "a whole number";
    }

    bool node_is_not_one_value = node.IsScalar() == false;

    if (node_is_not_one_value == true) {
        yaml_utilities.record_error(yaml_utilities.line_label(line) + label + " must be " + expected +
                                    ", not a list or nested fields");
        return false;
    }

    double number = 0.0;

    bool value_is_a_number = YAML::convert<double>::decode(node, number);

    if (value_is_a_number == false) {
        yaml_utilities.record_error(yaml_utilities.line_label(line) + label + " must be " + expected + ", got '" +
                                    node.as<std::string>() + "'");
        return false;
    }

    bool number_is_not_whole = whole_number == true && std::floor(number) != number;

    if (number_is_not_whole == true) {
        yaml_utilities.record_error(yaml_utilities.line_label(line) + label + " must be " + expected + ", got '" +
                                    node.as<std::string>() + "'");
        return false;
    }

    value_out = number;
    return true;
}

bool AppConfigReader::read_dispersion(const YAML::Node& spec, std::size_t line, const std::string& key,
                                      const ValueShape& shape, ElementValues& values_out) {
    std::string dispersion;

    if (yaml_utilities.extract_string(spec, line, "dispersion", dispersion) == false) {
        return false;
    }

    if (dispersion == "gaussian") {
        return read_gaussian(spec, line, key, shape, values_out);
    }

    if (dispersion == "uniform") {
        return read_uniform(spec, line, key, shape, values_out);
    }

    if (dispersion == "uniform_percent") {
        return read_uniform_percent(spec, line, key, shape, values_out);
    }

    if (dispersion == "chi_squared") {
        return read_chi_squared(spec, line, key, shape, values_out);
    }

    if (dispersion == "log_normal") {
        return read_log_normal(spec, line, key, shape, values_out);
    }

    if (dispersion == "poisson") {
        return read_poisson(spec, line, key, shape, values_out);
    }

    if (dispersion == "random_quat") {
        yaml_utilities.record_error(yaml_utilities.line_label(line) + "The random_quat dispersion of '" + key +
                                    "' needs a quat member, but '" + key + "' is " + shape.type_name);
        return false;
    }

    yaml_utilities.record_error(yaml_utilities.line_label(line) + "Unknown dispersion '" + dispersion + "' for '" + key +
                                "' (valid dispersions: gaussian, uniform, uniform_percent, chi_squared, log_normal, "
                                "poisson, random_quat)");
    return false;
}

// Without limit_sigma, draws are not cut off
bool AppConfigReader::read_gaussian(const YAML::Node& spec, std::size_t line, const std::string& key,
                                    const ValueShape& shape, ElementValues& values_out) {
    const std::array<std::string, 4> gaussian_keys = {"dispersion", "mean", "std", "limit_sigma"};
    yaml_utilities.check_map_keys(spec, line, gaussian_keys);

    ElementValues mean;
    ElementValues std_dev;
    ElementValues limit_sigma;

    bool has_limit = spec["limit_sigma"].IsDefined();

    bool member_valid = check_floating_member(line, key, "gaussian", shape);
    bool mean_valid   = read_dispersion_field(spec, line, key, "mean", shape, false, mean);
    bool std_valid    = read_dispersion_field(spec, line, key, "std", shape, false, std_dev) == true &&
                        check_field(std_dev, shape, line, key, "std", FieldRule::NotNegative) == true;
    bool limit_valid  = true;

    if (has_limit == true) {
        limit_valid = read_dispersion_field(spec, line, key, "limit_sigma", shape, false, limit_sigma) == true &&
                      check_field(limit_sigma, shape, line, key, "limit_sigma", FieldRule::Positive) == true;
    }

    bool valid_spec = member_valid == true && mean_valid == true && std_valid == true && limit_valid == true;

    if (valid_spec == false) {
        return false;
    }

    for (std::size_t i = 0; i < element_count(shape); i++) {
        if (checking_before_runs() == true) {
            values_out[i] = mean[i];
        } else if (has_limit == true) {
            values_out[i] = dispersion_stream->gaussian(mean[i], std_dev[i], limit_sigma[i]);
        } else {
            values_out[i] = dispersion_stream->gaussian(mean[i], std_dev[i]);
        }
    }

    return true;
}

// Integer members draw whole numbers from min to max, both included
bool AppConfigReader::read_uniform(const YAML::Node& spec, std::size_t line, const std::string& key,
                                   const ValueShape& shape, ElementValues& values_out) {
    const std::array<std::string, 3> uniform_keys = {"dispersion", "min", "max"};
    yaml_utilities.check_map_keys(spec, line, uniform_keys);

    ElementValues min;
    ElementValues max;

    bool min_valid = read_dispersion_field(spec, line, key, "min", shape, shape.integer_elements, min);
    bool max_valid = read_dispersion_field(spec, line, key, "max", shape, shape.integer_elements, max);

    if (min_valid == false || max_valid == false) {
        return false;
    }

    for (std::size_t i = 0; i < element_count(shape); i++) {
        bool min_is_above_max = min[i] > max[i];

        if (min_is_above_max == true) {
            yaml_utilities.record_error(yaml_utilities.line_label(line) + "'min' of '" + key +
                                        "' must not be greater than its 'max'");
            return false;
        }
    }

    for (std::size_t i = 0; i < element_count(shape); i++) {
        bool draw_whole_numbers = shape.integer_elements == true;

        if (checking_before_runs() == true && draw_whole_numbers == true) {
            values_out[i] = std::floor((min[i] + max[i]) / 2.0);
        } else if (checking_before_runs() == true) {
            values_out[i] = (min[i] + max[i]) / 2.0;
        } else if (draw_whole_numbers == true) {
            values_out[i] = static_cast<double>(dispersion_stream->uniform_int(std::llround(min[i]), std::llround(max[i])));
        } else {
            values_out[i] = dispersion_stream->uniform(min[i], max[i]);
        }
    }

    return true;
}

// Uniform from mean - percent% to mean + percent%
bool AppConfigReader::read_uniform_percent(const YAML::Node& spec, std::size_t line, const std::string& key,
                                           const ValueShape& shape, ElementValues& values_out) {
    const std::array<std::string, 3> uniform_percent_keys = {"dispersion", "mean", "percent"};
    yaml_utilities.check_map_keys(spec, line, uniform_percent_keys);

    ElementValues mean;
    ElementValues percent;

    bool member_valid  = check_floating_member(line, key, "uniform_percent", shape);
    bool mean_valid    = read_dispersion_field(spec, line, key, "mean", shape, false, mean);
    bool percent_valid = read_dispersion_field(spec, line, key, "percent", shape, false, percent) == true &&
                         check_field(percent, shape, line, key, "percent", FieldRule::NotNegative) == true;

    bool valid_spec = member_valid == true && mean_valid == true && percent_valid == true;

    if (valid_spec == false) {
        return false;
    }

    for (std::size_t i = 0; i < element_count(shape); i++) {
        double half_width = std::fabs(mean[i]) * percent[i] / 100.0;

        if (checking_before_runs() == true) {
            values_out[i] = mean[i];
        } else {
            values_out[i] = dispersion_stream->uniform(mean[i] - half_width, mean[i] + half_width);
        }
    }

    return true;
}

bool AppConfigReader::read_chi_squared(const YAML::Node& spec, std::size_t line, const std::string& key,
                                       const ValueShape& shape, ElementValues& values_out) {
    const std::array<std::string, 2> chi_squared_keys = {"dispersion", "dof"};
    yaml_utilities.check_map_keys(spec, line, chi_squared_keys);

    ElementValues dof;

    bool member_valid = check_floating_member(line, key, "chi_squared", shape);
    bool dof_valid    = read_dispersion_field(spec, line, key, "dof", shape, true, dof) == true &&
                        check_field(dof, shape, line, key, "dof", FieldRule::AtLeastOne) == true;

    if (member_valid == false || dof_valid == false) {
        return false;
    }

    for (std::size_t i = 0; i < element_count(shape); i++) {
        if (checking_before_runs() == true) {
            values_out[i] = dof[i];
        } else {
            values_out[i] = dispersion_stream->chi_squared(static_cast<int>(dof[i]));
        }
    }

    return true;
}

bool AppConfigReader::read_log_normal(const YAML::Node& spec, std::size_t line, const std::string& key,
                                      const ValueShape& shape, ElementValues& values_out) {
    const std::array<std::string, 3> log_normal_keys = {"dispersion", "median", "sigma"};
    yaml_utilities.check_map_keys(spec, line, log_normal_keys);

    ElementValues median;
    ElementValues sigma;

    bool member_valid = check_floating_member(line, key, "log_normal", shape);
    bool median_valid = read_dispersion_field(spec, line, key, "median", shape, false, median) == true &&
                        check_field(median, shape, line, key, "median", FieldRule::Positive) == true;
    bool sigma_valid  = read_dispersion_field(spec, line, key, "sigma", shape, false, sigma) == true &&
                        check_field(sigma, shape, line, key, "sigma", FieldRule::NotNegative) == true;

    bool valid_spec = member_valid == true && median_valid == true && sigma_valid == true;

    if (valid_spec == false) {
        return false;
    }

    for (std::size_t i = 0; i < element_count(shape); i++) {
        if (checking_before_runs() == true) {
            values_out[i] = median[i];
        } else {
            values_out[i] = dispersion_stream->log_normal(median[i], sigma[i]);
        }
    }

    return true;
}

bool AppConfigReader::read_poisson(const YAML::Node& spec, std::size_t line, const std::string& key,
                                   const ValueShape& shape, ElementValues& values_out) {
    const std::array<std::string, 2> poisson_keys = {"dispersion", "mean"};
    yaml_utilities.check_map_keys(spec, line, poisson_keys);

    ElementValues mean;

    bool member_valid = check_integer_member(line, key, "poisson", shape);
    bool mean_valid   = read_dispersion_field(spec, line, key, "mean", shape, false, mean) == true &&
                        check_field(mean, shape, line, key, "mean", FieldRule::NotNegative) == true;

    if (member_valid == false || mean_valid == false) {
        return false;
    }

    for (std::size_t i = 0; i < element_count(shape); i++) {
        if (checking_before_runs() == true) {
            values_out[i] = static_cast<double>(std::llround(mean[i]));
        } else {
            values_out[i] = static_cast<double>(dispersion_stream->poisson(mean[i]));
        }
    }

    return true;
}

void AppConfigReader::read_random_quat(const YAML::Node& spec, std::size_t line, const std::string& key,
                                       quat<double>& value) {
    std::string dispersion;

    if (yaml_utilities.extract_string(spec, line, "dispersion", dispersion) == false) {
        return;
    }

    bool dispersion_is_not_random_quat = dispersion != "random_quat";

    if (dispersion_is_not_random_quat == true) {
        yaml_utilities.record_error(yaml_utilities.line_label(line) + "'" + key +
                                    "' is a quat<double>, so its only dispersion is random_quat (got '" + dispersion + "')");
        return;
    }

    const std::array<std::string, 1> random_quat_keys = {"dispersion"};
    yaml_utilities.check_map_keys(spec, line, random_quat_keys);

    if (checking_before_runs() == true) {
        value = quat<double>();
        return;
    }

    value = dispersion_stream->random_quat();
}

bool AppConfigReader::read_dispersion_field(const YAML::Node& spec, std::size_t line, const std::string& key,
                                            const char* field, const ValueShape& shape, bool whole_numbers,
                                            ElementValues& values_out) {
    YAML::Node node = spec[field];

    bool field_is_missing = node.IsDefined() == false;

    if (field_is_missing == true) {
        yaml_utilities.record_error(yaml_utilities.line_label(line) + "The dispersion of '" + key +
                                    "' is missing required key '" + field + "' (found: " +
                                    YamlParserUtilities::joined_map_keys(spec) + ")");
        return false;
    }

    std::string label = "'" + std::string(field) + "' of '" + key + "'";

    return read_number_list(node, line, label, shape, true, whole_numbers, values_out);
}

bool AppConfigReader::check_field(const ElementValues& values, const ValueShape& shape, std::size_t line,
                                  const std::string& key, const char* field, FieldRule rule) {
    std::string requirement;

    for (std::size_t i = 0; i < element_count(shape); i++) {
        bool breaks_rule = false;

        switch (rule) {
            case FieldRule::NotNegative:
                breaks_rule = values[i] < 0.0;
                requirement = "must not be negative";
                break;
            case FieldRule::Positive:
                breaks_rule = values[i] <= 0.0;
                requirement = "must be greater than zero";
                break;
            case FieldRule::AtLeastOne:
                breaks_rule = values[i] < 1.0;
                requirement = "must be at least 1";
                break;
        }

        if (breaks_rule == true) {
            yaml_utilities.record_error(yaml_utilities.line_label(line) + "'" + std::string(field) + "' of '" + key +
                                        "' " + requirement);
            return false;
        }
    }

    return true;
}

bool AppConfigReader::check_floating_member(std::size_t line, const std::string& key, const char* dispersion,
                                            const ValueShape& shape) {
    bool member_holds_integers = shape.integer_elements == true;

    if (member_holds_integers == true) {
        yaml_utilities.record_error(yaml_utilities.line_label(line) + "The " + std::string(dispersion) +
                                    " dispersion of '" + key + "' needs a floating-point member, but '" + key + "' is " +
                                    shape.type_name);
        return false;
    }

    return true;
}

bool AppConfigReader::check_integer_member(std::size_t line, const std::string& key, const char* dispersion,
                                           const ValueShape& shape) {
    bool member_holds_floats = shape.integer_elements == false;

    if (member_holds_floats == true) {
        yaml_utilities.record_error(yaml_utilities.line_label(line) + "The " + std::string(dispersion) +
                                    " dispersion of '" + key + "' needs an integer member, but '" + key + "' is " +
                                    shape.type_name);
        return false;
    }

    return true;
}

void AppConfigReader::record_read_key(const std::string& key) {
    bool key_storage_is_full = read_key_count >= SimConfig::max_app_config_key_number;

    if (key_storage_is_full == true) {
        throw std::logic_error(SimConfig::capacity_message("[APP CONFIG] " + yaml_utilities.owner() +
                                                           ": values read in configure_model()",
                                                           "max_app_config_key_number",
                                                           SimConfig::max_app_config_key_number));
    }

    read_keys[read_key_count] = key;
    read_key_count++;
}

// The value's own line when the key is in the file, otherwise the section's line
std::size_t AppConfigReader::line_of_key(const std::string& key) const {
    YAML::Node value = app_config[key];

    bool key_is_in_file = value.IsDefined() == true;

    if (key_is_in_file == true) {
        return yaml_utilities.line_of(value);
    }

    return yaml_utilities.line_of(app_config);
}

std::string AppConfigReader::list_read_keys() const {
    bool no_keys_read = read_key_count == 0;

    if (no_keys_read == true) {
        return "none, this app reads no config values";
    }

    std::string joined = read_keys[0];

    for (std::size_t i = 1; i < read_key_count; i++) {
        joined += ", " + read_keys[i];
    }

    return joined;
}

std::size_t AppConfigReader::element_count(const ValueShape& shape) {
    return shape.rows * shape.columns;
}

std::string AppConfigReader::describe_shape(const ValueShape& shape, bool one_number_for_all) {
    std::size_t count = element_count(shape);
    std::string shape_text;

    if (count == 1) {
        shape_text = "a number";
    } else if (shape.columns == 1) {
        shape_text = "a list of " + std::to_string(shape.rows) + " numbers";
    } else {
        shape_text = "a list of " + std::to_string(shape.rows) + " rows of " + std::to_string(shape.columns) + " numbers";
    }

    bool one_number_also_works = one_number_for_all == true && count > 1;

    if (one_number_also_works == true) {
        shape_text = "one number or " + shape_text;
    }

    return shape_text;
}
