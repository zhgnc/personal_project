// input_mapping scaling factors
#include <gtest/gtest.h>

#include "sim_framework/sim_includes.hpp"

#include <atomic>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <string>

namespace input_scaling_tests {

static std::string dir;

static void expect(bool condition, const char* what) {
    EXPECT_TRUE(condition) << what;
}

static bool contains(const std::string& text, const std::string& piece) {
    return text.find(piece) != std::string::npos;
}

static std::string write_file(const std::string& name, const std::string& text) {
    std::string path = dir + "/" + name;
    std::filesystem::create_directories(std::filesystem::path(path).parent_path());
    std::ofstream(path) << text;
    return path;
}

static_assert(InputScaling<double>::supported && InputScaling<float>::supported && InputScaling<int>::supported &&
              InputScaling<uint8_t>::supported && InputScaling<int64_t>::supported &&
              InputScaling<vector<double, 3>>::supported && InputScaling<vector<int, 3>>::supported &&
              InputScaling<matrix<double, 2, 3>>::supported && InputScaling<matrix<int, 2, 2>>::supported &&
              InputScaling<rot_vec<double>>::supported,
              "numbers, and vectors / matrices / rot_vecs of numbers, can be scaled");
static_assert(!InputScaling<bool>::supported && !InputScaling<quat<double>>::supported &&
              !InputScaling<vector<bool, 3>>::supported,
              "bool, quat, and bool vectors cannot be scaled");

static const double rad2deg = 57.29577951308232; // written the same way in the yaml below

static std::atomic<int> publisher_steps{0};
static std::atomic<int> publisher_value_untouched{0};
static std::atomic<int> subscriber_steps{0};
static std::atomic<int> subscriber_steps_right{0};
static std::atomic<int> subscriber_saw_changing_rate{0};
static std::atomic<int> number_steps_right{0};

// Publishes a rate that changes every step, so a copy that only happened once would show
class PubApp : public SimAppBase {
public:
    using SimAppBase::SimAppBase;
    double rate_rps = 0.5;
    vector<double, 3> v{1.0, -2.0, 3.0};
    matrix<double, 2, 3> m{1.0, 2.0, 3.0, 4.0, 5.0, 6.0};
    rot_vec<double> rv{0.1, 0.2, 0.3};
    bool flag = true;
    quat<double> q{0.0, 0.0, 0.0, 1.0};
    int count = 7;
    int negative = -7;
    uint8_t small = 200;
    float f = 1.5f;
    vector<int, 3> iv{1, -2, 3};
    int steps = 0;

    void configure_model(ConfigDeclarations&) override {}
    void declare_io(IoDeclarations& io) override {
        io.tlm("rate_rps", rate_rps);
        io.tlm("v", v);
        io.tlm("m", m);
        io.tlm("rv", rv);
        io.tlm("flag", flag);
        io.tlm("q", q);
        io.tlm("count", count);
        io.tlm("negative", negative);
        io.tlm("small", small);
        io.tlm("f", f);
        io.tlm("iv", iv);
    }
    void declare_commands(CommandDeclarations&) override {}
    void initialize(SimControl&) override {}
    void step(SimControl&) override {
        // The subscriber's scaled copies must never write back into this app's members
        publisher_value_untouched += rate_rps == 0.5 + steps && v(1) == -2.0 && m(1, 0) == 4.0 && rv(2) == 0.3 ? 1 : 0;
        publisher_steps++;
        steps++;
        rate_rps = 0.5 + steps;
    }
    void teardown(SimControl&) override {}
};

class SubApp : public SimAppBase {
public:
    using SimAppBase::SimAppBase;
    double rate_dps   = 0.0;
    double rate_plain = 0.0;
    vector<double, 3> v_times_10{};
    matrix<double, 2, 3> m_times_minus_2{};
    rot_vec<double> rv_doubled{};
    bool flag_in = false;
    quat<double> q_in{0.0, 0.0, 0.0, 1.0};
    int count_half = 0;
    int negative_half = 0;
    uint8_t small_doubled = 0;
    uint8_t small_negated = 99;
    float f_tripled = 0.0f;
    vector<int, 3> iv_scaled{};
    double first_rate_plain = -1.0;

    void configure_model(ConfigDeclarations&) override {}
    void declare_io(IoDeclarations& io) override {
        io.sub("rate_dps", rate_dps);
        io.sub("rate_plain", rate_plain);
        io.sub("v_times_10", v_times_10);
        io.sub("m_times_minus_2", m_times_minus_2);
        io.sub("rv_doubled", rv_doubled);
        io.sub_optional("flag_in", flag_in, false);
        io.sub_optional("q_in", q_in, quat<double>{0.0, 0.0, 0.0, 1.0});
        io.sub("count_half", count_half);
        io.sub("negative_half", negative_half);
        io.sub("small_doubled", small_doubled);
        io.sub("small_negated", small_negated);
        io.sub("f_tripled", f_tripled);
        io.sub("iv_scaled", iv_scaled);
    }
    void declare_commands(CommandDeclarations&) override {}
    void initialize(SimControl&) override {}
    void step(SimControl&) override {
        bool right = rate_dps == rate_plain * rad2deg;
        for (std::size_t i = 0; i < 3; i++) {
            double published[3] = {1.0, -2.0, 3.0};
            double published_rv[3] = {0.1, 0.2, 0.3};
            right = right && v_times_10(i) == published[i] * 10.0 && rv_doubled(i) == published_rv[i] * 2.0;
        }
        for (std::size_t r = 0; r < 2; r++) {
            for (std::size_t c = 0; c < 3; c++) {
                right = right && m_times_minus_2(r, c) == static_cast<double>(r * 3 + c + 1) * -2.0;
            }
        }
        subscriber_steps_right += right ? 1 : 0;
        subscriber_steps++;

        // 7 * 0.5 and -7 * 0.5 round away from zero, 200 * 2 and 200 * -1 hold at uint8_t's limits,
        // and {1, -2, 3} * 2.5 rounds to {3, -5, 8}
        bool numbers_right = count_half == 4 && negative_half == -4 && small_doubled == 255 && small_negated == 0 &&
                             f_tripled == static_cast<float>(1.5f * 3.0) && iv_scaled(0) == 3 && iv_scaled(1) == -5 &&
                             iv_scaled(2) == 8;
        number_steps_right += numbers_right ? 1 : 0;

        if (first_rate_plain < 0.0) {
            first_rate_plain = rate_plain;
        } else if (rate_plain != first_rate_plain) {
            subscriber_saw_changing_rate++;
        }
    }
    void teardown(SimControl&) override {}
};

static const std::string good_mapping =
    "input_mapping:\n"
    "  - { input_port_name: rate_dps,        from_app_name: pub_app, from_port_name: rate_rps, scaling_factor: 57.29577951308232 }\n"
    "  - { input_port_name: rate_plain,      from_app_name: pub_app, from_port_name: rate_rps }\n"
    "  - { input_port_name: v_times_10,      from_app_name: pub_app, from_port_name: v,        scaling_factor: 10 }\n"
    "  - { input_port_name: m_times_minus_2, from_app_name: pub_app, from_port_name: m,        scaling_factor: -2.0 }\n"
    "  - { input_port_name: rv_doubled,      from_app_name: pub_app, from_port_name: rv,       scaling_factor: 2.0 }\n"
    "  - { input_port_name: count_half,      from_app_name: pub_app, from_port_name: count,    scaling_factor: 0.5 }\n"
    "  - { input_port_name: negative_half,   from_app_name: pub_app, from_port_name: negative, scaling_factor: 0.5 }\n"
    "  - { input_port_name: small_doubled,   from_app_name: pub_app, from_port_name: small,    scaling_factor: 2.0 }\n"
    "  - { input_port_name: small_negated,   from_app_name: pub_app, from_port_name: small,    scaling_factor: -1.0 }\n"
    "  - { input_port_name: f_tripled,       from_app_name: pub_app, from_port_name: f,        scaling_factor: 3.0 }\n"
    "  - { input_port_name: iv_scaled,       from_app_name: pub_app, from_port_name: iv,       scaling_factor: 2.5 }\n";

static std::string run_sim(const std::string& name, const std::string& sub_config) {
    write_file(name + "/pub.yaml", "input_mapping: []\napp_config: {}\n");
    write_file(name + "/sub.yaml", sub_config);
    std::string manifest = write_file(name + "/manifest.yaml", "apps:\n"
        "  - { name: pub_app, class: PubApp, enabled: true, priority: 1, execution_rate_hz: 5.0, tlm_level: off, tlm_rate_hz: 1.0, config_file: pub.yaml }\n"
        "  - { name: sub_app, class: SubApp, enabled: true, priority: 2, execution_rate_hz: 5.0, tlm_level: off, tlm_rate_hz: 1.0, config_file: sub.yaml }\n");
    std::filesystem::create_directories(dir + "/" + name + "_out");
    std::string sim = write_file(name + "_sim.yaml",
        "sim_start_time_sec: 0.0\nsim_stop_time_sec: 1.0\nsimulation_rate_hz: 5.0\n"
        "number_of_monte_carlo_runs: 3\nnumber_of_threads: 2\ninitial_random_seed: 0\n"
        "print_hdf5_file_format: false\nprint_hdf5_attributes_in_file_format: false\n"
        "print_app_io: false\nprint_app_cmds: false\nsim_stats_report_level: 1\n"
        "base_logging_file_name: \"" + name + "\"\nlogging_file_save_directory: \"" + dir + "/" + name + "_out\"\n"
        "app_manifest: \"" + manifest + "\"\n");
    std::string message;
    try {
        SimManager manager(sim, AppClassList{make_app_class_factory<PubApp>("PubApp"), make_app_class_factory<SubApp>("SubApp")});
        manager.run();
    } catch (const std::exception& error) {
        message = error.what();
    }
    return message;
}

static void expect_error(const std::string& name, const std::string& extra_entry, const std::string& piece, const char* what) {
    std::string error = run_sim(name, good_mapping + extra_entry + "app_config: {}\n");
    expect(contains(error, piece), what);
    if (contains(error, piece) == false) {
        std::printf("      got: %s\n", error.c_str());
    }
}

// Reads a 2x3 matrix from the yaml: rows of numbers, so a transpose cannot pass
static std::atomic<int> matrix_reads_right{0};

class MatrixConfigApp : public SimAppBase {
public:
    using SimAppBase::SimAppBase;
    void configure_model(ConfigDeclarations& config) override {
        matrix<double, 2, 3> constant{};
        matrix<double, 2, 3> dispersed{};
        config.map("constant", constant);
        config.map("dispersed", dispersed);

        bool right = true;
        for (std::size_t r = 0; r < 2; r++) {
            for (std::size_t c = 0; c < 3; c++) {
                right = right && constant(r, c) == static_cast<double>(r * 3 + c + 1);
            }
        }
        for (std::size_t c = 0; c < 3; c++) {
            right = right && dispersed(0, c) >= 0.0 && dispersed(0, c) <= 1.0 && dispersed(1, c) >= 10.0 && dispersed(1, c) <= 11.0;
        }
        matrix_reads_right += right ? 1 : 0;
    }
    void declare_io(IoDeclarations&) override {}
    void declare_commands(CommandDeclarations&) override {}
    void initialize(SimControl&) override {}
    void step(SimControl&) override {}
    void teardown(SimControl&) override {}
};

static std::string run_matrix_app(const std::string& name, const std::string& app_config) {
    write_file(name + "/matrix.yaml", "input_mapping: []\napp_config:\n" + app_config);
    std::string manifest = write_file(name + "/manifest.yaml", "apps:\n"
        "  - { name: matrix_app, class: MatrixConfigApp, enabled: true, priority: 1, execution_rate_hz: 5.0, tlm_level: off, tlm_rate_hz: 1.0, config_file: matrix.yaml }\n");
    std::filesystem::create_directories(dir + "/" + name + "_out");
    std::string sim = write_file(name + "_sim.yaml",
        "sim_start_time_sec: 0.0\nsim_stop_time_sec: 1.0\nsimulation_rate_hz: 5.0\n"
        "number_of_monte_carlo_runs: 3\nnumber_of_threads: 2\ninitial_random_seed: 0\n"
        "print_hdf5_file_format: false\nprint_hdf5_attributes_in_file_format: false\n"
        "print_app_io: false\nprint_app_cmds: false\nsim_stats_report_level: 1\n"
        "base_logging_file_name: \"" + name + "\"\nlogging_file_save_directory: \"" + dir + "/" + name + "_out\"\n"
        "app_manifest: \"" + manifest + "\"\n");
    std::string message;
    try {
        SimManager manager(sim, AppClassList{make_app_class_factory<MatrixConfigApp>("MatrixConfigApp")});
        manager.run();
    } catch (const std::exception& error) {
        message = error.what();
    }
    return message;
}

TEST(InputScaling, AllChecks) {
    dir = std::string(PROJECT_SOURCE_DIR) + "/build/test_output/input_scaling";
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);

    // ---- scaled inputs in a full sim ----
    {
        std::string error = run_sim("good", good_mapping + "app_config: {}\n");
        expect(error.empty() == true, "a sim with scaled inputs runs");
        if (error.empty() == false) { std::printf("      %s\n", error.c_str()); }
        expect(subscriber_steps > 0 && subscriber_steps_right == subscriber_steps,
               "every step, each scaled input is its source times its scaling_factor: double, vector, 2x3 matrix, rot_vec");
        expect(subscriber_steps > 0 && number_steps_right == subscriber_steps,
               "ints round to the nearest whole number, uint8_t holds at 0 and 255, floats and int vectors scale");
        expect(subscriber_saw_changing_rate > 0,
               "the scaled input follows its source from step to step, not only the first copy");
        expect(publisher_steps > 0 && publisher_value_untouched == publisher_steps,
               "the publisher's own values are never changed by a scaled copy");
    }

    // ---- problems in the yaml or the wiring ----
    std::string epsilon_message = "Line 13: `scaling_factor` must be a finite number larger in magnitude than machine epsilon (2.2e-16)";
    expect_error("bool", "  - { input_port_name: flag_in, from_app_name: pub_app, from_port_name: flag, scaling_factor: 2.0 }\n",
                 "sub_app.flag_in (bool) cannot take a scaling_factor; only numbers and vectors, matrices, or rot_vecs of numbers can be scaled",
                 "a scaling on a bool input is a wiring error naming the input and its type");
    expect_error("quat", "  - { input_port_name: q_in, from_app_name: pub_app, from_port_name: q, scaling_factor: 2.0 }\n",
                 "sub_app.q_in (quat<double>) cannot take a scaling",
                 "a scaling on a quat input is a wiring error");
    expect_error("zero", "  - { input_port_name: flag_in, from_app_name: pub_app, from_port_name: flag, scaling_factor: 0 }\n",
                 epsilon_message, "scaling_factor: 0 is rejected with its line");
    expect_error("tiny", "  - { input_port_name: flag_in, from_app_name: pub_app, from_port_name: flag, scaling_factor: -1e-17 }\n",
                 epsilon_message, "scaling_factor: -1e-17 is rejected: its magnitude is below machine epsilon");
    expect_error("inf", "  - { input_port_name: flag_in, from_app_name: pub_app, from_port_name: flag, scaling_factor: .inf }\n",
                 epsilon_message, "scaling_factor: .inf is rejected");
    expect_error("word", "  - { input_port_name: flag_in, from_app_name: pub_app, from_port_name: flag, scaling_factor: fast }\n",
                 "Line 13: The value of 'scaling_factor' must be a number, got 'fast'", "a scaling that is not a number is rejected");
    expect_error("typo", "  - { input_port_name: flag_in, from_app_name: pub_app, from_port_name: flag, scale: 2.0 }\n",
                 "Unknown key 'scale' (valid keys: input_port_name, from_app_name, from_port_name, scaling_factor)",
                 "the old name `scale` is an unknown key, and scaling is listed as a valid key");

    // ---- the registry on its own: the copy and the IO report ----
    {
        auto registry = std::make_unique<IoRegistry>();
        double source = 2.0;
        double scaled = 0.0;
        double plain  = 0.0;

        registry->add_app("pub");
        IoDeclarations pub_io(*registry);
        pub_io.tlm("x", source);

        registry->add_app("sub");
        IoDeclarations sub_io(*registry);
        sub_io.sub("scaled", scaled);
        sub_io.sub("plain", plain);

        registry->connect("sub", "scaled", "pub", "x", "test.yaml:2", 1e6);
        registry->connect("sub", "plain", "pub", "x", "test.yaml:3", std::nullopt);
        registry->resolve_and_validate();
        registry->copy_data(registry->plan_for("sub"));

        expect(scaled == 2e6 && plain == 2.0 && source == 2.0, "copy_data() scales one input and memcpys the other from the same output");

        std::string report = registry->io_report();
        expect(contains(report, "<--- scaled  [double]  from pub.x  x 1e+06\n") && contains(report, "<--- plain  [double]  from pub.x\n"),
               "the IO report shows the scaling next to a scaled input's source");
    }

    // ---- matrices in app_config: rows of numbers ----
    {
        std::string error = run_matrix_app("matrix_good",
            "  constant:  [[1.0, 2.0, 3.0], [4.0, 5.0, 6.0]]\n"
            "  dispersed: { dispersion: uniform, min: [[0.0, 0.0, 0.0], [10.0, 10.0, 10.0]], max: [[1.0, 1.0, 1.0], [11.0, 11.0, 11.0]] }\n");
        expect(error.empty() == true && matrix_reads_right == 4,
               "a 2x3 matrix is read row by row, constant and dispersed with per-row bounds (check + 3 runs)");
        if (error.empty() == false) { std::printf("      %s\n", error.c_str()); }

        std::string flat = run_matrix_app("matrix_flat",
            "  constant:  [1.0, 2.0, 3.0, 4.0, 5.0, 6.0]\n"
            "  dispersed: { dispersion: uniform, min: 0.0, max: 1.0 }\n");
        expect(contains(flat, "Line 3: The value of 'constant' must be a list of 2 rows of 3 numbers (member is matrix<double, 2, 3>)"),
               "a flat list for a matrix is rejected, naming the shape the member needs");
        std::printf("      %s\n", flat.substr(flat.find("1. ")).c_str());
    }

}

}
