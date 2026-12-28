// YAML dispersions, app seeds, and RandomStream
#include <gtest/gtest.h>

#include "sim_framework/sim_includes.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <string>
#include <unordered_set>
#include <vector>

namespace dispersion_tests {

static std::string dir;

static void expect(bool condition, const std::string& what) {
    EXPECT_TRUE(condition) << what;
}

static bool contains(const std::string& text, const std::string& piece) {
    return text.find(piece) != std::string::npos;
}

static void expect_error(const std::string& error, const std::string& piece, const std::string& what) {
    bool found = contains(error, piece);
    expect(found, what);
    if (found == false) {
        std::printf("      wanted: %s\n      got:    %s\n", piece.c_str(), error.c_str());
    }
}

static std::string write_file(const std::string& name, const std::string& text) {
    std::string path = dir + "/" + name;
    std::filesystem::create_directories(std::filesystem::path(path).parent_path());
    std::ofstream(path) << text;
    return path;
}

// ---------------------------------------------------------------------------------
// An app that reads one value of every kind of dispersion
// ---------------------------------------------------------------------------------
struct DispersedValues {
    bool set = false;
    double bias = 0.0;
    vector<double, 3> offsets{};
    matrix<double, 2, 2> gains{};
    matrix<int, 2, 2> counts{};
    int retries = 0;
    vector<int, 3> hits{};
    double noise_power = 0.0;
    double drift = 0.0;
    double scale = 0.0;
    std::array<double, 4> attitude{};
    double constant_gain = 0.0;
    uint64_t seed_1 = 0;
    uint64_t seed_9 = 0;
};

static const uint64_t initial_seed = 7;
static std::mutex values_mutex;
static std::map<std::string, std::array<DispersedValues, 8>> values_by_app; // [app][run], run 0 = the check

class DispersedApp : public SimAppBase {
public:
    using SimAppBase::SimAppBase;

    void configure_model(ConfigDeclarations& config) override {
        DispersedValues v;
        quat<double> attitude;

        config.map("bias",        v.bias);
        config.map("offsets",     v.offsets);
        config.map("gains",       v.gains);
        config.map("counts",      v.counts);
        config.map("retries",     v.retries);
        config.map("hits",        v.hits);
        config.map("noise_power", v.noise_power);
        config.map("drift",       v.drift);
        config.map("scale",       v.scale);
        config.map("attitude",    attitude);
        config.map("constant_gain", v.constant_gain);
        v.seed_1 = config.get_seed(1);
        v.seed_9 = config.get_seed(9);

        v.attitude = attitude;
        v.set      = true;

        std::size_t run = 0;
        for (std::size_t r = 1; r < 8; r++) {
            run = v.seed_1 == RandomStream::app_seed(initial_seed, r, priority(), 1) ? r : run;
        }

        std::lock_guard<std::mutex> lock(values_mutex);
        values_by_app[name()][run] = v;
    }
    void declare_io(IoDeclarations&) override {}
    void declare_commands(CommandDeclarations&) override {}
    void initialize(SimControl&) override {}
    void step(SimControl&) override {}
    void teardown(SimControl&) override {}
};

static const std::string dispersed_config =
    "input_mapping: []\n"
    "app_config:\n"
    "  bias:        { dispersion: gaussian, mean: 1.0, std: 0.1, limit_sigma: 3.0 }\n"
    "  offsets:     { dispersion: gaussian, mean: [1.0, 2.0, 3.0], std: [0.0, 0.0, 0.5], limit_sigma: 2.0 }\n"
    "  gains:       { dispersion: uniform, min: 0.0, max: 1.0 }\n"
    "  counts:      { dispersion: uniform, min: [[0, 0], [5, 5]], max: [[1, 1], [6, 6]] }\n"
    "  retries:     { dispersion: uniform, min: -2, max: 3 }\n"
    "  hits:        { dispersion: poisson, mean: [0.0, 2.5, 40.0] }\n"
    "  noise_power: { dispersion: chi_squared, dof: 3 }\n"
    "  drift:       { dispersion: log_normal, median: 2.0, sigma: 0.25 }\n"
    "  scale:       { dispersion: uniform_percent, mean: -4.0, percent: 10.0 }\n"
    "  attitude:    { dispersion: random_quat }\n"
    "  constant_gain: 7.5\n";

// The same draws, in the same order, from a stream seeded the way the framework seeds it
static DispersedValues expected_draws(uint64_t app_seed_start) {
    RandomStream stream(app_seed_start);
    DispersedValues v;

    v.bias = stream.gaussian(1.0, 0.1, 3.0);
    v.offsets(0) = stream.gaussian(1.0, 0.0, 2.0);
    v.offsets(1) = stream.gaussian(2.0, 0.0, 2.0);
    v.offsets(2) = stream.gaussian(3.0, 0.5, 2.0);
    for (std::size_t r = 0; r < 2; r++) {
        for (std::size_t c = 0; c < 2; c++) {
            v.gains(r, c) = stream.uniform(0.0, 1.0);
        }
    }
    v.counts(0, 0) = static_cast<int>(stream.uniform_int(0, 1));
    v.counts(0, 1) = static_cast<int>(stream.uniform_int(0, 1));
    v.counts(1, 0) = static_cast<int>(stream.uniform_int(5, 6));
    v.counts(1, 1) = static_cast<int>(stream.uniform_int(5, 6));
    v.retries = static_cast<int>(stream.uniform_int(-2, 3));
    v.hits(0) = static_cast<int>(stream.poisson(0.0));
    v.hits(1) = static_cast<int>(stream.poisson(2.5));
    v.hits(2) = static_cast<int>(stream.poisson(40.0));
    v.noise_power = stream.chi_squared(3);
    v.drift = stream.log_normal(2.0, 0.25);
    v.scale = stream.uniform(-4.4, -3.6);
    v.attitude = stream.random_quat();
    v.constant_gain = 7.5;
    return v;
}

static bool same_values(const DispersedValues& a, const DispersedValues& b) {
    bool same = a.bias == b.bias && a.retries == b.retries && a.noise_power == b.noise_power && a.drift == b.drift &&
                a.scale == b.scale && a.attitude == b.attitude && a.constant_gain == b.constant_gain;
    for (std::size_t i = 0; i < 3; i++) {
        same = same && a.offsets(i) == b.offsets(i) && a.hits(i) == b.hits(i);
    }
    for (std::size_t r = 0; r < 2; r++) {
        for (std::size_t c = 0; c < 2; c++) {
            same = same && a.gains(r, c) == b.gains(r, c) && a.counts(r, c) == b.counts(r, c);
        }
    }
    return same;
}

static std::string sim_config(const std::string& name, const std::string& manifest_path, int runs,
                              const std::string& seed_lines) {
    std::filesystem::create_directories(dir + "/" + name + "_out");
    return write_file(name + "_sim.yaml",
        "sim_start_time_sec: 0.0\nsim_stop_time_sec: 1.0\nsimulation_rate_hz: 5.0\n"
        "number_of_monte_carlo_runs: " + std::to_string(runs) + "\nnumber_of_threads: 2\n" + seed_lines +
        "print_hdf5_file_format: false\nprint_hdf5_attributes_in_file_format: false\n"
        "print_app_io: false\nprint_app_cmds: false\nsim_stats_report_level: 1\n"
        "base_logging_file_name: \"" + name + "\"\nlogging_file_save_directory: \"" + dir + "/" + name + "_out\"\n"
        "app_manifest: \"" + manifest_path + "\"\n");
}

static std::string run_sim(const std::string& sim_path, const AppClassList& apps) {
    std::string message;
    try {
        SimManager manager(sim_path, apps);
        manager.run();
    } catch (const std::exception& error) {
        message = error.what();
    }
    return message;
}

static std::string run_dispersed(const std::string& name, const AppClassList& apps) {
    write_file(name + "/app_a.yaml", dispersed_config);
    write_file(name + "/app_b.yaml", dispersed_config);
    std::string manifest = write_file(name + "/manifest.yaml",
        "apps:\n"
        "  - { name: app_a, class: DispersedApp, enabled: true, priority: 2, execution_rate_hz: 5.0, "
        "tlm_level: off, tlm_rate_hz: 1.0, config_file: app_a.yaml }\n"
        "  - { name: app_b, class: DispersedApp, enabled: true, priority: 3, execution_rate_hz: 5.0, "
        "tlm_level: off, tlm_rate_hz: 1.0, config_file: app_b.yaml }\n");
    return run_sim(sim_config(name, manifest, 3, "initial_random_seed: 7\n"), apps);
}

// ---------------------------------------------------------------------------------
// An app that reads one member of each type, for the error cases
// ---------------------------------------------------------------------------------
static std::size_t seed_index_to_ask = 1;

class ProbeApp : public SimAppBase {
public:
    using SimAppBase::SimAppBase;
    double x = 0.0;
    int n = 0;
    vector<double, 3> v{};
    vector<int, 3> iv{};
    matrix<double, 2, 2> m{};
    quat<double> q;

    void configure_model(ConfigDeclarations& config) override {
        config.map("x",  x);
        config.map("n",  n);
        config.map("v",  v);
        config.map("iv", iv);
        config.map("m",  m);
        config.map("q",  q);
        (void)config.get_seed(seed_index_to_ask);
    }
    void declare_io(IoDeclarations&) override {}
    void declare_commands(CommandDeclarations&) override {}
    void initialize(SimControl&) override {}
    void step(SimControl&) override {}
    void teardown(SimControl&) override {}
};

static std::string probe(const std::string& name, const std::map<std::string, std::string>& overrides,
                         const AppClassList& apps, const std::string& seed_lines = "initial_random_seed: 0\n",
                         int priority = 1) {
    std::vector<std::pair<std::string, std::string>> values = {
        {"x", "1.0"}, {"n", "2"}, {"v", "[1.0, 2.0, 3.0]"}, {"iv", "[1, 2, 3]"},
        {"m", "[[1.0, 0.0], [0.0, 1.0]]"}, {"q", "[0.0, 0.0, 0.0, 1.0]"},
    };
    std::string text = "input_mapping: []\napp_config:\n";
    for (const std::pair<std::string, std::string>& entry : values) {
        std::map<std::string, std::string>::const_iterator found = overrides.find(entry.first);
        std::string value = found == overrides.end() ? entry.second : found->second;
        text += "  " + entry.first + ": " + value + "\n";
    }
    write_file(name + "/probe.yaml", text);
    std::string manifest = write_file(name + "/manifest.yaml",
        "apps:\n  - { name: probe_app, class: ProbeApp, enabled: true, priority: " + std::to_string(priority) +
        ", execution_rate_hz: 5.0, tlm_level: off, tlm_rate_hz: 1.0, config_file: probe.yaml }\n");
    return run_sim(sim_config(name, manifest, 1, seed_lines), apps);
}

// ---------------------------------------------------------------------------------
// RandomStream statistics
// ---------------------------------------------------------------------------------
struct Moments {
    double mean = 0.0;
    double variance = 0.0;
    double min = 1e300;
    double max = -1e300;
};

static Moments moments(const std::vector<double>& draws) {
    Moments result;
    for (double d : draws) {
        result.mean += d;
        result.min = std::min(result.min, d);
        result.max = std::max(result.max, d);
    }
    result.mean /= static_cast<double>(draws.size());
    for (double d : draws) {
        result.variance += (d - result.mean) * (d - result.mean);
    }
    result.variance /= static_cast<double>(draws.size() - 1);
    return result;
}

static bool near(double value, double target, double tolerance) {
    return std::fabs(value - target) <= tolerance;
}

static void check_random_stream() {
    const std::size_t count = 200000;

    {
        RandomStream a(12345);
        RandomStream b(12345);
        RandomStream c(12346);
        bool same = true;
        bool differs = false;
        for (int i = 0; i < 1000; i++) {
            double from_a = a.gaussian(0.0, 1.0, 3.0) + a.uniform(0.0, 1.0) + static_cast<double>(a.poisson(3.0)) +
                            a.chi_squared(2) + a.log_normal(1.0, 0.5) + static_cast<double>(a.uniform_int(-5, 5));
            double from_b = b.gaussian(0.0, 1.0, 3.0) + b.uniform(0.0, 1.0) + static_cast<double>(b.poisson(3.0)) +
                            b.chi_squared(2) + b.log_normal(1.0, 0.5) + static_cast<double>(b.uniform_int(-5, 5));
            double from_c = c.gaussian(0.0, 1.0, 3.0) + c.uniform(0.0, 1.0) + static_cast<double>(c.poisson(3.0)) +
                            c.chi_squared(2) + c.log_normal(1.0, 0.5) + static_cast<double>(c.uniform_int(-5, 5));
            same = same && from_a == from_b;
            differs = differs || from_a != from_c;
            std::array<double, 4> quat_a = a.random_quat();
            std::array<double, 4> quat_b = b.random_quat();
            same = same && quat_a == quat_b;
            (void)c.random_quat();
        }
        expect(same, "RandomStream: the same seed gives the same draws for every distribution");
        expect(differs, "RandomStream: a neighboring seed gives different draws");
    }

    // Reference values from a separate Python SplitMix64
    {
        bool known = RandomStream::app_seed(0, 1, 2, 0) == 0x7f5d1226a94f47ceULL &&
                     RandomStream::app_seed(0, 1, 3, 0) == 0xc54f5415851c1b12ULL &&
                     RandomStream::app_seed(0, 2, 2, 0) == 0x3f34b0b9486e89eeULL &&
                     RandomStream::app_seed(0, 2, 3, 0) == 0x924101a359204eefULL &&
                     RandomStream::app_seed(7, 3, 75, 9) == 0xdc99d5f0b6d0050aULL &&
                     RandomStream::app_seed(123456789, 500, 51, 4) == 0xaa00c3331b8650f4ULL;
        expect(known, "app_seed matches a separate Python SplitMix64 on 6 reference values");
    }
    {
        std::unordered_set<uint64_t> seeds;
        std::size_t made = 0;
        for (uint64_t run = 1; run <= 1000; run++) {
            for (int priority = 1; priority <= 100; priority++) {
                for (uint64_t index = 0; index < 10; index++) {
                    seeds.insert(RandomStream::app_seed(7, run, priority, index));
                    made++;
                }
            }
        }
        expect(seeds.size() == made, "app_seed: 1000 runs x 100 priorities x 10 indices give 1,000,000 different seeds");
        bool order_matters = RandomStream::app_seed(0, 1, 2, 0) != RandomStream::app_seed(0, 2, 1, 0) &&
                             RandomStream::app_seed(0, 1, 2, 3) != RandomStream::app_seed(0, 1, 3, 2) &&
                             RandomStream::app_seed(1, 2, 3, 4) != RandomStream::app_seed(4, 3, 2, 1);
        expect(order_matters, "app_seed: swapping inputs gives a different seed (run 1 priority 2 vs run 2 priority 1)");
        expect(RandomStream::app_seed(0, 1, 1, 1) != RandomStream::app_seed(1, 1, 1, 1),
               "app_seed: a different initial_random_seed gives a different seed");
    }

    {
        RandomStream stream(99);
        const std::size_t draw_count = 100000;
        std::size_t past_three_sigma = 0;
        double sum = 0.0;
        double sum_squares = 0.0;
        for (std::size_t i = 0; i < draw_count; i++) {
            double draw = stream.gaussian(5.0, 2.0);
            sum += draw;
            sum_squares += draw * draw;
            past_three_sigma += std::fabs(draw - 5.0) > 6.0 ? 1 : 0;
        }
        double mean = sum / draw_count;
        double std_dev = std::sqrt(sum_squares / draw_count - mean * mean);
        bool right = std::fabs(mean - 5.0) < 0.03 && std::fabs(std_dev - 2.0) < 0.03 &&
                     past_three_sigma > 150 && past_three_sigma < 400;
        expect(right, "gaussian(5, 2) with no limit: mean 5, std 2, and about 0.27% past 3 sigma (got " +
                      std::to_string(past_three_sigma) + " of 100000)");
    }
    {
        bool same_as_before = true;
        for (uint64_t seed = 1; seed <= 200; seed++) {
            std::mt19937_64 engine(seed);
            std::normal_distribution<double> standard_normal(0.0, 1.0);
            RandomStream stream(seed);
            for (int draw = 0; draw < 3; draw++) {
                std::array<double, 4> components;
                double length_squared = 0.0;
                for (std::size_t i = 0; i < 4; i++) {
                    components[i] = standard_normal(engine);
                    length_squared += components[i] * components[i];
                }
                double length = std::sqrt(length_squared);
                for (std::size_t i = 0; i < 4; i++) {
                    components[i] = components[i] / length;
                }
                std::array<double, 4> from_stream = stream.random_quat();
                same_as_before = same_as_before && from_stream == components;
            }
        }
        expect(same_as_before, "random_quat gives bit-for-bit the same quats as the old loop (200 seeds x 3 draws)");
    }

    // mt19937_64's standard check value, which every conforming library must give
    {
        std::mt19937_64 engine;
        for (int i = 0; i < 9999; i++) { (void)engine(); }
        expect(engine() == 9981545732273789042ULL, "mt19937_64 gives the C++ standard's 10000th value (portable engine)");
    }

    {
        RandomStream stream(1);
        std::vector<double> draws;
        for (std::size_t i = 0; i < count; i++) { draws.push_back(stream.uniform(-1.0, 3.0)); }
        Moments m = moments(draws);
        expect(near(m.mean, 1.0, 0.01) && near(m.variance, 16.0 / 12.0, 0.02) && m.min >= -1.0 && m.max < 3.0,
               "uniform(-1, 3): mean 1, variance 4/3, inside [min, max)");
    }
    {
        RandomStream stream(2);
        std::array<int, 6> tally{};
        bool in_range = true;
        for (std::size_t i = 0; i < count; i++) {
            int64_t d = stream.uniform_int(-2, 3);
            in_range = in_range && d >= -2 && d <= 3;
            if (in_range) { tally[static_cast<std::size_t>(d + 2)]++; }
        }
        bool even = true;
        for (int t : tally) { even = even && near(static_cast<double>(t) / count, 1.0 / 6.0, 0.006); }
        expect(in_range && even, "uniform_int(-2, 3): all six whole numbers, each about 1/6 of draws, min and max included");
    }
    {
        RandomStream stream(3);
        std::vector<double> draws;
        for (std::size_t i = 0; i < count; i++) { draws.push_back(stream.gaussian(5.0, 2.0, 3.0)); }
        Moments m = moments(draws);
        // A normal cut at 3 sigma has a standard deviation of 0.98658 sigma
        expect(near(m.mean, 5.0, 0.02) && near(std::sqrt(m.variance), 2.0 * 0.98658, 0.015) &&
               m.min >= -1.0 && m.max <= 11.0,
               "gaussian(5, 2, limit_sigma 3): mean 5, std of a 3-sigma-cut normal, nothing past 3 sigma");
    }
    {
        RandomStream stream(4);
        bool inside = true;
        for (std::size_t i = 0; i < count; i++) { inside = inside && std::fabs(stream.gaussian(0.0, 1.0, 0.5)) <= 0.5; }
        expect(inside, "gaussian with limit_sigma 0.5 re-draws until every value is inside 0.5 sigma");
    }
    {
        RandomStream stream(5);
        std::vector<double> draws;
        for (std::size_t i = 0; i < count; i++) { draws.push_back(stream.chi_squared(4)); }
        Moments m = moments(draws);
        expect(near(m.mean, 4.0, 0.04) && near(m.variance, 8.0, 0.25) && m.min >= 0.0,
               "chi_squared(4): mean 4, variance 8, never negative");
    }
    {
        RandomStream stream(6);
        std::vector<double> draws;
        for (std::size_t i = 0; i < count; i++) { draws.push_back(stream.log_normal(2.0, 0.5)); }
        std::vector<double> sorted = draws;
        std::sort(sorted.begin(), sorted.end());
        Moments m = moments(draws);
        expect(near(sorted[count / 2], 2.0, 0.02) && near(m.mean, 2.0 * std::exp(0.125), 0.02) && m.min > 0.0,
               "log_normal(median 2, sigma 0.5): median 2, mean 2*exp(sigma^2/2), always positive");
    }
    {
        RandomStream stream(7);
        std::vector<double> small;
        std::vector<double> large;
        bool zero_mean_gives_zero = true;
        for (std::size_t i = 0; i < count; i++) {
            small.push_back(static_cast<double>(stream.poisson(3.5)));
            zero_mean_gives_zero = zero_mean_gives_zero && stream.poisson(0.0) == 0;
        }
        for (std::size_t i = 0; i < 20000; i++) { large.push_back(static_cast<double>(stream.poisson(250.0))); }
        Moments s = moments(small);
        Moments l = moments(large);
        expect(near(s.mean, 3.5, 0.02) && near(s.variance, 3.5, 0.06) && s.min >= 0.0,
               "poisson(3.5): mean and variance 3.5, never negative");
        expect(near(l.mean, 250.0, 0.5) && near(l.variance, 250.0, 10.0) && zero_mean_gives_zero,
               "poisson(250): mean and variance 250; poisson(0) is always 0");
    }
    {
        RandomStream stream(8);
        bool unit = true;
        std::array<double, 4> sums{};
        std::array<double, 4> square_sums{};
        double first_two_dot = 0.0;
        quat<double> previous;
        for (std::size_t i = 0; i < count; i++) {
            std::array<double, 4> q = stream.random_quat();
            double norm = 0.0;
            for (std::size_t k = 0; k < 4; k++) {
                norm += q[k] * q[k];
                sums[k] += q[k];
                square_sums[k] += q[k] * q[k];
            }
            unit = unit && near(norm, 1.0, 1e-12);
            std::array<double, 4> p = previous;
            double dot = 0.0;
            for (std::size_t k = 0; k < 4; k++) { dot += p[k] * q[k]; }
            first_two_dot += std::fabs(dot);
            previous = q;
        }
        bool centered = true;
        for (std::size_t k = 0; k < 4; k++) {
            centered = centered && near(sums[k] / count, 0.0, 0.005) && near(square_sums[k] / count, 0.25, 0.003);
        }
        // For uniform rotations one component has density (2/pi) sqrt(1 - x^2), so E|q1 . q2| = 4 / (3 pi)
        std::printf("      measured E|q1.q2| = %.5f (4/(3 pi) = %.5f), component means %.5f %.5f %.5f %.5f\n",
                    first_two_dot / count, 4.0 / (3.0 * 3.141592653589793), sums[0] / count, sums[1] / count,
                    sums[2] / count, sums[3] / count);
        expect(unit && centered && near(first_two_dot / count, 4.0 / (3.0 * 3.141592653589793), 0.003),
               "random_quat: unit length, every component mean 0 and mean square 1/4, E|q1.q2| = 4/(3 pi)");
    }
}

TEST(Dispersions, AllChecks) {
    dir = std::string(PROJECT_SOURCE_DIR) + "/build/test_output/dispersions";
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);

    check_random_stream();

    AppClassList available_apps = {
        make_app_class_factory<DispersedApp>("DispersedApp"),
        make_app_class_factory<ProbeApp>("ProbeApp"),
    };

    // ---- dispersions drawn through the framework ----
    {
        std::string error = run_dispersed("dispersed", available_apps);
        expect(error.empty(), "a sim with every kind of dispersion runs");
        if (error.empty() == false) { std::printf("      %s\n", error.c_str()); }
    }

    std::map<std::string, std::array<DispersedValues, 8>> first_execution = values_by_app;
    const std::array<DispersedValues, 8>& a = first_execution["app_a"];
    const std::array<DispersedValues, 8>& b = first_execution["app_b"];

    {
        const DispersedValues& check = a[0];
        std::array<double, 4> identity = quat<double>();
        bool placeholders = check.set && check.bias == 1.0 && check.offsets(0) == 1.0 && check.offsets(1) == 2.0 &&
                            check.offsets(2) == 3.0 && check.gains(0, 0) == 0.5 && check.gains(1, 1) == 0.5 &&
                            check.counts(0, 0) == 0 && check.counts(1, 1) == 5 && check.retries == 0 &&
                            check.hits(0) == 0 && check.hits(1) == 3 && check.hits(2) == 40 &&
                            check.noise_power == 3.0 && check.drift == 2.0 && check.scale == -4.0 &&
                            check.attitude == identity && check.constant_gain == 7.5 &&
                            check.seed_1 == 0 && check.seed_9 == 0;
        expect(placeholders,
               "the check before the threads gets placeholders: mean, midpoint (floor for ints), rounded poisson mean, "
               "dof, median, identity quat, and seed 0");
    }

    bool all_runs_set = a[1].set && a[2].set && a[3].set && b[1].set && b[2].set && b[3].set;
    expect(all_runs_set, "configure_model() reads the dispersions in every run of every app");

    {
        bool seeds_right = true;
        for (std::size_t run = 1; run <= 3; run++) {
            seeds_right = seeds_right && a[run].seed_1 == RandomStream::app_seed(initial_seed, run, 2, 1) &&
                          a[run].seed_9 == RandomStream::app_seed(initial_seed, run, 2, 9) &&
                          b[run].seed_1 == RandomStream::app_seed(initial_seed, run, 3, 1) &&
                          b[run].seed_9 == RandomStream::app_seed(initial_seed, run, 3, 9);
        }
        expect(seeds_right, "get_seed(i) = RandomStream::app_seed(initial_random_seed, run, priority, i)");
    }
    {
        bool matches_stream = true;
        for (std::size_t run = 1; run <= 3; run++) {
            matches_stream = matches_stream &&
                             same_values(a[run], expected_draws(RandomStream::app_seed(initial_seed, run, 2, 0))) &&
                             same_values(b[run], expected_draws(RandomStream::app_seed(initial_seed, run, 3, 0)));
        }
        expect(matches_stream, "every dispersed value is drawn from the app's index-0 seed for its run, in read order, element by element");
        bool runs_differ = same_values(a[1], a[2]) == false && same_values(a[2], a[3]) == false &&
                           same_values(a[1], b[1]) == false;
        expect(runs_differ, "dispersions differ between runs and between apps");
    }
    {
        bool in_bounds = true;
        for (std::size_t run = 1; run <= 3; run++) {
            for (const DispersedValues* v : {&a[run], &b[run]}) {
                in_bounds = in_bounds && std::fabs(v->bias - 1.0) <= 0.3 && v->offsets(0) == 1.0 && v->offsets(1) == 2.0 &&
                            std::fabs(v->offsets(2) - 3.0) <= 1.0;
                for (std::size_t r = 0; r < 2; r++) {
                    for (std::size_t c = 0; c < 2; c++) {
                        in_bounds = in_bounds && v->gains(r, c) >= 0.0 && v->gains(r, c) < 1.0;
                    }
                }
                in_bounds = in_bounds && v->counts(0, 0) >= 0 && v->counts(0, 0) <= 1 && v->counts(0, 1) >= 0 &&
                            v->counts(0, 1) <= 1 && v->counts(1, 0) >= 5 && v->counts(1, 0) <= 6 && v->counts(1, 1) >= 5 &&
                            v->counts(1, 1) <= 6;
                in_bounds = in_bounds && v->retries >= -2 && v->retries <= 3 && v->hits(0) == 0 && v->hits(1) >= 0 &&
                            v->hits(2) > 10 && v->noise_power > 0.0 && v->drift > 0.0 && v->scale >= -4.4 &&
                            v->scale < -3.6 && v->constant_gain == 7.5;
                double norm = 0.0;
                for (double c : v->attitude) { norm += c * c; }
                in_bounds = in_bounds && near(norm, 1.0, 1e-12);
            }
        }
        expect(in_bounds, "per-element fields and one-number fields both apply; every draw is inside its dispersion");
    }
    {
        bool runs_differ = a[1].bias != a[2].bias && a[2].bias != a[3].bias && a[1].attitude != a[2].attitude;
        bool apps_differ = a[1].bias != b[1].bias && a[1].attitude != b[1].attitude;
        expect(runs_differ, "each run draws new values");
        expect(apps_differ, "two apps with the same dispersions draw different values");
    }
    {
        values_by_app.clear();
        std::string error = run_dispersed("dispersed_again", available_apps);
        bool repeat = error.empty();
        for (std::size_t run = 1; run <= 3; run++) {
            repeat = repeat && same_values(values_by_app["app_a"][run], a[run]) &&
                     same_values(values_by_app["app_b"][run], b[run]);
        }
        expect(repeat, "running the same sim again draws exactly the same values in every run");
    }

    // ---- dispersion errors ----
    {
        std::string error = probe("missing_limit", {{"x", "{ dispersion: gaussian, mean: 0.0, std: 1.0 }"},
                                                    {"v", "{ dispersion: gaussian, mean: 0.0, std: [1.0, 2.0, 3.0] }"}},
                                  available_apps);
        expect(error.empty(), "gaussian without limit_sigma is allowed, for a double and a vector");
        if (error.empty() == false) { std::printf("      %s\n", error.c_str()); }
        std::string missing_std = probe("missing_std", {{"x", "{ dispersion: gaussian, mean: 0.0 }"}}, available_apps);
        expect_error(missing_std, "Line 3: The dispersion of 'x' is missing required key 'std' (found: dispersion, mean)",
                     "gaussian without std is still an error");
    }
    {
        std::string error = probe("unknown_dispersion", {{"x", "{ dispersion: gauss, mean: 0.0 }"}}, available_apps);
        expect_error(error, "Line 3: Unknown dispersion 'gauss' for 'x' (valid dispersions: gaussian, uniform, uniform_percent, "
                            "chi_squared, log_normal, poisson, random_quat)",
                     "an unknown dispersion lists the valid ones");
    }
    {
        std::string error = probe("unknown_field", {{"x", "{ dispersion: gaussian, mean: 0.0, std: 1.0, limit_sigma: 3.0, sigma: 2.0 }"}},
                                  available_apps);
        expect_error(error, "Line 3: Unknown key 'sigma' (valid keys: dispersion, mean, std, limit_sigma)",
                     "a field the dispersion does not have is an error");
    }
    {
        std::string error = probe("no_dispersion_key", {{"x", "{ mean: 1.0, std: 0.1 }"}}, available_apps);
        expect_error(error, "Line 3: Entry is missing required key 'dispersion' (found: mean, std)",
                     "a map without `dispersion:` is an error");
    }
    {
        std::string error = probe("wrong_field_length", {{"v", "{ dispersion: gaussian, mean: 0.0, std: [1.0, 2.0], limit_sigma: 3.0 }"}},
                                  available_apps);
        expect_error(error, "Line 5: 'std' of 'v' must be one number or a list of 3 numbers (member is vector<double, 3>)",
                     "a field list that does not match the member's shape names the member type");
    }
    {
        std::string error = probe("matrix_field_shape", {{"m", "{ dispersion: uniform, min: [[0.0, 0.0]], max: 1.0 }"}},
                                  available_apps);
        expect_error(error, "Line 7: 'min' of 'm' must be one number or a list of 2 rows of 2 numbers (member is matrix<double, 2, 2>)",
                     "a matrix field must be one number or rows matching the member");
    }
    {
        std::string error = probe("matrix_constant_shape", {{"m", "[[1.0, 0.0], [0.0]]"}}, available_apps);
        expect_error(error, "Line 7: The value of 'm' must be a list of 2 rows of 2 numbers (member is matrix<double, 2, 2>)",
                     "a constant matrix must match the member's shape");
    }
    {
        std::string error = probe("gaussian_int", {{"n", "{ dispersion: gaussian, mean: 0.0, std: 1.0, limit_sigma: 3.0 }"}},
                                  available_apps);
        expect_error(error, "Line 4: The gaussian dispersion of 'n' needs a floating-point member, but 'n' is int",
                     "gaussian on an int member is an error");
    }
    {
        std::string error = probe("poisson_double", {{"x", "{ dispersion: poisson, mean: 2.0 }"}}, available_apps);
        expect_error(error, "Line 3: The poisson dispersion of 'x' needs an integer member, but 'x' is double",
                     "poisson on a double member is an error");
    }
    {
        std::string error = probe("random_quat_vector", {{"v", "{ dispersion: random_quat }"}}, available_apps);
        expect_error(error, "Line 5: The random_quat dispersion of 'v' needs a quat member, but 'v' is vector<double, 3>",
                     "random_quat on a vector member is an error");
    }
    {
        std::string error = probe("gaussian_quat", {{"q", "{ dispersion: gaussian, mean: 0.0, std: 1.0, limit_sigma: 3.0 }"}},
                                  available_apps);
        expect_error(error, "Line 8: 'q' is a quat<double>, so its only dispersion is random_quat (got 'gaussian')",
                     "a quat member only takes random_quat");
        expect(contains(error, "Unknown key") == false, "the wrong quat dispersion is the only error reported for it");
    }
    {
        std::string error = probe("random_quat_extra", {{"q", "{ dispersion: random_quat, std: 1.0 }"}}, available_apps);
        expect_error(error, "Line 8: Unknown key 'std' (valid keys: dispersion)", "random_quat takes no fields");
    }
    {
        std::string error = probe("min_above_max", {{"iv", "{ dispersion: uniform, min: [0, 5, 0], max: [1, 4, 1] }"}},
                                  available_apps);
        expect_error(error, "Line 6: 'min' of 'iv' must not be greater than its 'max'", "min above max is an error");
    }
    {
        std::string error = probe("int_uniform_fraction", {{"n", "{ dispersion: uniform, min: 0.5, max: 3 }"}}, available_apps);
        expect_error(error, "Line 4: 'min' of 'n' must be a whole number, got '0.5'",
                     "uniform on an int member needs whole-number bounds");
    }
    {
        std::string error = probe("bad_std_and_limit", {{"x", "{ dispersion: gaussian, mean: 0.0, std: -1.0, limit_sigma: 0.0 }"}},
                                  available_apps);
        expect_error(error, "Line 3: 'std' of 'x' must not be negative", "a negative std is an error");
        expect_error(error, "Line 3: 'limit_sigma' of 'x' must be greater than zero", "limit_sigma 0 is reported in the same pass");
    }
    {
        std::string zero = probe("chi_zero", {{"x", "{ dispersion: chi_squared, dof: 0 }"}}, available_apps);
        std::string fraction = probe("chi_fraction", {{"x", "{ dispersion: chi_squared, dof: 2.5 }"}}, available_apps);
        expect_error(zero, "Line 3: 'dof' of 'x' must be at least 1", "chi_squared dof 0 is an error");
        expect_error(fraction, "Line 3: 'dof' of 'x' must be a whole number, got '2.5'", "chi_squared dof must be whole");
    }
    {
        std::string error = probe("log_normal_median", {{"x", "{ dispersion: log_normal, median: 0.0, sigma: 0.1 }"}}, available_apps);
        expect_error(error, "Line 3: 'median' of 'x' must be greater than zero", "log_normal median 0 is an error");
    }
    {
        std::string error = probe("percent_negative", {{"x", "{ dispersion: uniform_percent, mean: 1.0, percent: -5 }"}},
                                  available_apps);
        expect_error(error, "Line 3: 'percent' of 'x' must not be negative", "a negative percent is an error");
    }
    {
        std::string error = probe("poisson_negative", {{"iv", "{ dispersion: poisson, mean: [1.0, -1.0, 2.0] }"}}, available_apps);
        expect_error(error, "Line 6: 'mean' of 'iv' must not be negative", "a negative poisson mean element is an error");
    }
    {
        std::string error = probe("many_errors", {{"x", "{ dispersion: gaussian, mean: 0.0 }"},
                                                  {"n", "{ dispersion: gaussian, mean: 0.0, std: 1.0, limit_sigma: 3.0 }"},
                                                  {"q", "{ dispersion: uniform, min: 0.0, max: 1.0 }"}},
                                  available_apps);
        bool all = contains(error, "Line 3: The dispersion of 'x' is missing required key 'std'") &&
                   contains(error, "Line 4: The gaussian dispersion of 'n' needs a floating-point member") &&
                   contains(error, "Line 8: 'q' is a quat<double>, so its only dispersion is random_quat (got 'uniform')");
        expect(all, "every dispersion problem in a file is reported at once, each with its line");
        if (all == false) { std::printf("      %s\n", error.c_str()); }
    }

    // ---- seeds ----
    {
        std::string zero = probe("priority_zero", {}, available_apps, "initial_random_seed: 0\n", 0);
        std::string negative = probe("priority_negative", {}, available_apps, "initial_random_seed: 0\n", -3);
        expect_error(zero, "`priority` must be at least 1, got 0", "priority 0 is an error");
        expect_error(negative, "`priority` must be at least 1, got -3", "a negative priority is an error");
        std::string above_app_limit = probe("priority_above_app_limit", {}, available_apps, "initial_random_seed: 0\n",
                                            static_cast<int>(SimConfig::max_app_number) + 50);
        expect(above_app_limit.empty(), "a priority above max_app_number is allowed (e.g. sensors at 51-100)");
        if (above_app_limit.empty() == false) { std::printf("      %s\n", above_app_limit.c_str()); }
    }
    {
        std::string error = probe("seed_key_missing", {}, available_apps, "");
        expect_error(error, "initial_random_seed", "a sim config without initial_random_seed is an error naming the key");
    }
    {
        // Two apps far apart in priority, with no seed settings besides the initial seed
        values_by_app.clear();
        write_file("spread/app_a.yaml", dispersed_config);
        write_file("spread/app_b.yaml", dispersed_config);
        std::string manifest = write_file("spread/manifest.yaml",
            "apps:\n"
            "  - { name: app_a, class: DispersedApp, enabled: true, priority: 1, execution_rate_hz: 5.0, "
            "tlm_level: off, tlm_rate_hz: 1.0, config_file: app_a.yaml }\n"
            "  - { name: app_b, class: DispersedApp, enabled: true, priority: 75, execution_rate_hz: 5.0, "
            "tlm_level: off, tlm_rate_hz: 1.0, config_file: app_b.yaml }\n");
        std::string error = run_sim(sim_config("spread", manifest, 3, "initial_random_seed: 7\n"), available_apps);
        bool right = error.empty();
        for (std::size_t run = 1; run <= 3; run++) {
            right = right && values_by_app["app_b"][run].seed_1 == RandomStream::app_seed(initial_seed, run, 75, 1) &&
                    same_values(values_by_app["app_b"][run], expected_draws(RandomStream::app_seed(initial_seed, run, 75, 0))) &&
                    same_values(values_by_app["app_a"][run], expected_draws(RandomStream::app_seed(initial_seed, run, 1, 0)));
        }
        expect(right, "priority 75 needs no seed settings: its seeds and draws come from app_seed with priority 75");
        if (error.empty() == false) { std::printf("      %s\n", error.c_str()); }
    }
    {
        seed_index_to_ask = 0;
        std::string zero = probe("seed_zero", {}, available_apps);
        seed_index_to_ask = 1000000;
        std::string large = probe("seed_large", {}, available_apps);
        seed_index_to_ask = 1;
        expect_error(zero, "[APP CONFIG] probe_app: get_seed(0) is the seed of the app's dispersions, so get_seed() starts at 1",
                     "get_seed(0) is an error");
        expect(large.empty(), "get_seed has no upper limit (get_seed(1000000) is allowed)");
        if (large.empty() == false) { std::printf("      %s\n", large.c_str()); }
    }

}

}
