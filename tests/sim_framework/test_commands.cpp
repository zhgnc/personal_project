// Commands: defining them in declare_commands(), sending them, their checks and messages, and the HDF5 command log
#include <gtest/gtest.h>

#include "sim_framework/sim_includes.hpp"
#include "sim_framework/data_logging/read_hdf5_data.hpp"

#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <memory>
#include <string>
#include <vector>

// Sends commands from step() and teardown(), like a script would. Outside the namespace because
// CommandDeclarations names it as a friend
class SendingTestApp : public SimAppBase {
public:
    SendingTestApp(const std::string& name, int priority, const std::string& config_file) : SimAppBase(name, priority, config_file) {}
    CommandRegistry* registry = nullptr;
    int steps = 0;
    void configure_model(ConfigDeclarations&) override {}
    void declare_io(IoDeclarations&) override {}
    void declare_commands(CommandDeclarations& cmd) override {
        registry = &cmd.wrapped_registry;
        cmd.def("accept", [] { return true; });
        cmd.def("reject", [] { return false; });
    }
    void initialize(SimControl&) override {}
    void step(SimControl&) override {
        steps++;
        if (steps == 2) { registry->send_command("sender.accept", {}); registry->send_command("sender.reject", {}); }
        if (steps == 4) { registry->send_command("sender.accept", {}); }
    }
    void teardown(SimControl&) override { registry->send_command("sender.reject", {}); }
};

namespace command_tests {

static bool contains(const std::string& text, const std::string& piece) {
    return text.find(piece) != std::string::npos;
}

static std::string test_folder(const std::string& name) {
    std::string dir = std::string(PROJECT_SOURCE_DIR) + "/build/test_output/commands/" + name;
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);
    return dir;
}

static std::vector<std::string> read_command_names(const std::string& file_path, const std::string& dataset_path) {
    std::vector<std::string> names;
    for (const FixedText<SimConfig::max_cmd_name_length>& name : read_hdf5_dataset<FixedText<SimConfig::max_cmd_name_length>>(file_path, dataset_path)) {
        names.push_back(name.str());
    }
    return names;
}

// ---- What a script would send ----

struct SentValue {
    std::vector<double> numbers;
    std::size_t rows    = 1;
    std::size_t columns = 1;
    bool is_bool        = false;
};

// CommandArguments only points at its values and numbers, so the sender has to own them
struct SentArguments {
    std::vector<SentValue> values;
    mutable std::vector<CommandValue> command_values; // Built on every send, so a copy never points at the original

    operator CommandArguments() const {
        command_values.clear();
        for (const SentValue& value : values) {
            command_values.push_back({value.is_bool, value.rows, value.columns, value.numbers});
        }
        return {command_values};
    }
};

static SentValue number(double value) { return {{value}, 1, 1, false}; }
static SentValue boolean(bool value) { return {{value ? 1.0 : 0.0}, 1, 1, true}; }
static SentValue grid(std::size_t rows, std::size_t columns, const std::vector<double>& numbers) { return {numbers, rows, columns, false}; }
static SentValue list(const std::vector<double>& numbers) { return grid(numbers.size(), 1, numbers); }
static SentArguments args(const std::vector<SentValue>& values = {}) { return {values, {}}; }

// ---- Apps ----

// No ports and no config, so each app below only shows its commands
class CommandOnlyApp : public SimAppBase {
public:
    CommandOnlyApp(const std::string& name, int priority, const std::string& config_file) : SimAppBase(name, priority, config_file) {}
    void configure_model(ConfigDeclarations&) override {}
    void declare_io(IoDeclarations&) override {}
    void initialize(SimControl&) override {}
    void step(SimControl&) override {}
    void teardown(SimControl&) override {}
};

class SensorApp : public CommandOnlyApp {
public:
    SensorApp(const std::string& name, int priority, const std::string& config_file) : CommandOnlyApp(name, priority, config_file) {}
    double noise = 1.0;
    int resets   = 0;
    void declare_commands(CommandDeclarations& cmd) override {
        cmd.def("set_noise", [this](double sigma) {
            if (sigma < 0.0) {
                return false;
            }

            noise = sigma;
            return true;
        });

        cmd.def("reset", [this] {
            noise = 1.0;
            resets++;
            return true;
        });
    }
};

class EveryTypeApp : public CommandOnlyApp {
public:
    EveryTypeApp(const std::string& name, int priority, const std::string& config_file) : CommandOnlyApp(name, priority, config_file) {}
    double a_double   = 0.0;
    float a_float     = 0.0f;
    int an_int        = 0;
    uint8_t a_uint8   = 0;
    int64_t an_int64  = 0;
    bool a_bool       = false;
    int calls         = 0;
    vector<double, 3> a_vector;
    vector<int, 2> an_int_vector;
    matrix<double, 2, 3> a_matrix;
    quat<double> a_quat;
    rot_vec<double> a_rot_vec;
    std::vector<double> ten;
    void declare_commands(CommandDeclarations& cmd) override {
        cmd.def("set_double",     [this](double value)  { a_double = value; calls++; return true; });
        cmd.def("set_float",      [this](float value)   { a_float  = value; calls++; return true; });
        cmd.def("set_int",        [this](int value)     { an_int   = value; calls++; return true; });
        cmd.def("set_uint8",      [this](uint8_t value) { a_uint8  = value; calls++; return true; });
        cmd.def("set_int64",      [this](int64_t value) { an_int64 = value; calls++; return true; });
        cmd.def("set_bool",       [this](bool value)    { a_bool   = value; calls++; return true; });
        cmd.def("set_vector",     [this](const vector<double, 3>& value)    { a_vector      = value; calls++; return true; });
        cmd.def("set_int_vector", [this](const vector<int, 2>& value)       { an_int_vector = value; calls++; return true; });
        cmd.def("set_matrix",     [this](const matrix<double, 2, 3>& value) { a_matrix      = value; calls++; return true; });
        cmd.def("set_quat",       [this](const quat<double>& value)         { a_quat        = value; calls++; return true; });
        cmd.def("set_rot_vec",    [this](const rot_vec<double>& value)      { a_rot_vec     = value; calls++; return true; });
        cmd.def("set_mixed",      [this](int index, bool enabled, const vector<double, 3>& value) {
            an_int   = index;
            a_bool   = enabled;
            a_vector = value;
            calls++;
            return true;
        });
        cmd.def("set_ten", [this](double a, double b, double c, double d, double e, double f, double g, double h, double i, double j) {
            ten = {a, b, c, d, e, f, g, h, i, j};
            calls++;
            return true;
        });
    }
};

class NoCommandsApp : public CommandOnlyApp {
public:
    NoCommandsApp(const std::string& name, int priority, const std::string& config_file) : CommandOnlyApp(name, priority, config_file) {}
    void declare_commands(CommandDeclarations&) override {}
};

class BadNamesApp : public CommandOnlyApp {
public:
    BadNamesApp(const std::string& name, int priority, const std::string& config_file) : CommandOnlyApp(name, priority, config_file) {}
    void declare_commands(CommandDeclarations& cmd) override {
        cmd.def("reset",     [] { return true; });
        cmd.def("reset",     [](double) { return true; });
        cmd.def("set noise", [](double) { return true; });
        cmd.def("",          [] { return true; });
    }
};

class TooManyCommandsApp : public CommandOnlyApp {
public:
    TooManyCommandsApp(const std::string& name, int priority, const std::string& config_file) : CommandOnlyApp(name, priority, config_file) {}
    void declare_commands(CommandDeclarations& cmd) override {
        for (std::size_t i = 0; i <= SimConfig::max_cmds_for_all_apps; i++) {
            cmd.def("command_" + std::to_string(i), [] { return true; });
        }
    }
};

// Same calls the framework makes for each app
static void add_app(CommandRegistry& registry, SimAppBase& app) {
    registry.add_app(app.name());
    CommandDeclarations cmd(registry);
    app.declare_commands(cmd);
}

static std::string error_from_sending(CommandRegistry& registry, const std::string& full_name, const CommandArguments& arguments) {
    try {
        registry.send_command(full_name, arguments);
    } catch (const std::exception& error) {
        return error.what();
    }
    return "";
}

// ---- Sending ----

TEST(Commands, ReturnsWhatTheAppsCodeReturns) {
    std::unique_ptr<CommandRegistry> registry = std::make_unique<CommandRegistry>();
    SensorApp gyro("gyro", 1, "");
    add_app(*registry, gyro);

    EXPECT_TRUE(registry->send_command("gyro.set_noise", args({number(0.5)})));
    EXPECT_EQ(gyro.noise, 0.5) << "the command has already run when send_command() returns";

    EXPECT_FALSE(registry->send_command("gyro.set_noise", args({number(-1.0)})));
    EXPECT_EQ(gyro.noise, 0.5) << "a rejected command changed nothing";

    EXPECT_TRUE(registry->send_command("gyro.reset", args()));
    EXPECT_EQ(gyro.noise, 1.0);
    EXPECT_EQ(gyro.resets, 1);
}

TEST(Commands, SameAppClassTwice) {
    std::unique_ptr<CommandRegistry> registry = std::make_unique<CommandRegistry>();
    SensorApp gyro_x("gyro_x", 1, "");
    SensorApp gyro_y("gyro_y", 2, "");
    add_app(*registry, gyro_x);
    add_app(*registry, gyro_y);

    EXPECT_NO_THROW(registry->throw_if_errors()) << "two apps can define the same command name";
    EXPECT_EQ(registry->command_count(), 4u);

    registry->send_command("gyro_y.set_noise", args({number(0.25)}));
    EXPECT_EQ(gyro_x.noise, 1.0);
    EXPECT_EQ(gyro_y.noise, 0.25);
}

// Each Monte Carlo run copies the apps, then declares commands on its own copy
TEST(Commands, ActOnTheRunsOwnCopyOfTheApp) {
    SensorApp prototype("gyro", 1, "");
    std::unique_ptr<CommandRegistry> prototype_registry = std::make_unique<CommandRegistry>();
    add_app(*prototype_registry, prototype);

    SensorApp run_copy(prototype);
    std::unique_ptr<CommandRegistry> run_registry = std::make_unique<CommandRegistry>();
    add_app(*run_registry, run_copy);

    run_registry->send_command("gyro.set_noise", args({number(0.125)}));
    EXPECT_EQ(run_copy.noise, 0.125);
    EXPECT_EQ(prototype.noise, 1.0);
}

TEST(Commands, ConvertsEveryArgumentType) {
    std::unique_ptr<CommandRegistry> registry = std::make_unique<CommandRegistry>();
    EveryTypeApp app("app", 1, "");
    add_app(*registry, app);

    EXPECT_TRUE(registry->send_command("app.set_double", args({number(1e-4)})));
    EXPECT_TRUE(registry->send_command("app.set_float",  args({number(0.5)})));
    EXPECT_TRUE(registry->send_command("app.set_int",    args({number(-7.0)})));
    EXPECT_TRUE(registry->send_command("app.set_uint8",  args({number(255.0)})));
    EXPECT_TRUE(registry->send_command("app.set_int64",  args({number(9007199254740992.0)})));
    EXPECT_TRUE(registry->send_command("app.set_bool",   args({boolean(true)})));
    EXPECT_EQ(app.a_double, 1e-4);
    EXPECT_EQ(app.a_float,  0.5f);
    EXPECT_EQ(app.an_int,   -7);
    EXPECT_EQ(app.a_uint8,  255);
    EXPECT_EQ(app.an_int64, 9007199254740992);
    EXPECT_TRUE(app.a_bool);

    EXPECT_TRUE(registry->send_command("app.set_vector",     args({list({1.0, 2.0, 3.0})})));
    EXPECT_TRUE(registry->send_command("app.set_int_vector", args({list({4.0, 5.0})})));
    EXPECT_TRUE(registry->send_command("app.set_rot_vec",    args({list({0.1, 0.2, 0.3})})));
    for (std::size_t i = 0; i < 3; i++) {
        EXPECT_EQ(app.a_vector(i),  1.0 + static_cast<double>(i));
        EXPECT_EQ(app.a_rot_vec(i), std::vector<double>({0.1, 0.2, 0.3})[i]);
    }
    EXPECT_EQ(app.an_int_vector(0), 4);
    EXPECT_EQ(app.an_int_vector(1), 5);

    EXPECT_TRUE(registry->send_command("app.set_matrix", args({grid(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0})})));
    EXPECT_EQ(app.a_matrix(0, 2), 3.0) << "numbers are sent row by row";
    EXPECT_EQ(app.a_matrix(1, 0), 4.0) << "numbers are sent row by row";

    EXPECT_TRUE(registry->send_command("app.set_quat", args({list({0.0, 0.0, 2.0, 2.0})})));
    EXPECT_EQ(app.a_quat(2), 2.0) << "the framework does not normalize quaternions";
    EXPECT_EQ(app.a_quat(3), 2.0) << "the framework does not normalize quaternions";
}

TEST(Commands, SeveralArgumentsKeepTheirOrder) {
    std::unique_ptr<CommandRegistry> registry = std::make_unique<CommandRegistry>();
    EveryTypeApp app("app", 1, "");
    add_app(*registry, app);

    EXPECT_TRUE(registry->send_command("app.set_mixed", args({number(3.0), boolean(true), list({7.0, 8.0, 9.0})})));
    EXPECT_EQ(app.an_int, 3);
    EXPECT_TRUE(app.a_bool);
    EXPECT_EQ(app.a_vector(2), 9.0);

    EXPECT_TRUE(registry->send_command("app.set_ten", args({number(1), number(2), number(3), number(4), number(5),
                                                            number(6), number(7), number(8), number(9), number(10)})));
    EXPECT_EQ(app.ten, std::vector<double>({1, 2, 3, 4, 5, 6, 7, 8, 9, 10}));
}

// ---- Mistakes in the sender ----

TEST(Commands, UnknownCommands) {
    std::unique_ptr<CommandRegistry> registry = std::make_unique<CommandRegistry>();
    SensorApp gyro("gyro", 1, "");
    NoCommandsApp logger("logger", 2, "");
    add_app(*registry, gyro);
    add_app(*registry, logger);

    EXPECT_EQ(registry->check_command("gyro.set_noize", args({number(1.0)})),
              "There is no command 'gyro.set_noize' (commands of 'gyro': set_noise, reset)");
    EXPECT_EQ(registry->check_command("gyr.set_noise", args({number(1.0)})),
              "There is no command 'gyr.set_noise': No enabled app is named 'gyr' (commands are sent as 'app_name.command_name')");
    EXPECT_EQ(registry->check_command("set_noise", args({number(1.0)})),
              "There is no command 'set_noise': No enabled app is named 'set_noise' (commands are sent as 'app_name.command_name')");
    EXPECT_EQ(registry->check_command("logger.reset", args()), "There is no command 'logger.reset': App 'logger' defines no commands");
}

TEST(Commands, WrongArguments) {
    std::unique_ptr<CommandRegistry> registry = std::make_unique<CommandRegistry>();
    EveryTypeApp app("app", 1, "");
    add_app(*registry, app);

    struct Mistake {
        const char* command;
        SentArguments arguments;
        const char* message;
    };

    const std::vector<Mistake> mistakes = {
        // Count
        {"app.set_double", args(),                             "app.set_double(double) takes 1 argument(s), got 0"},
        {"app.set_double", args({number(1.0), number(2.0)}),   "app.set_double(double) takes 1 argument(s), got 2"},
        // Kind
        {"app.set_double", args({boolean(true)}),              "app.set_double(double): Argument 1 must be double, got a bool"},
        {"app.set_bool",   args({number(1.0)}),                "app.set_bool(bool): Argument 1 must be bool, got a number"},
        // Shape
        {"app.set_vector", args({number(1.0)}),                "app.set_vector(vector<double, 3>): Argument 1 must be vector<double, 3>, got a number"},
        {"app.set_vector", args({list({1.0, 2.0})}),           "app.set_vector(vector<double, 3>): Argument 1 must be vector<double, 3>, got a list of 2 numbers"},
        {"app.set_double", args({list({1.0, 2.0})}),           "app.set_double(double): Argument 1 must be double, got a list of 2 numbers"},
        {"app.set_quat",   args({list({1.0, 2.0, 3.0})}),      "app.set_quat(quat<double>): Argument 1 must be quat<double>, got a list of 3 numbers"},
        {"app.set_matrix", args({grid(3, 2, {1, 2, 3, 4, 5, 6})}), "Argument 1 must be matrix<double, 2, 3>, got a 3x2 matrix of numbers"},
        // A value without all of its numbers
        {"app.set_vector", args({grid(3, 1, {1.0, 2.0})}),      "Argument 1 must be vector<double, 3>, got 2 number(s) for a 3x1 value"},
        {"app.set_double", args({SentValue()}),                "Argument 1 must be double, got 0 number(s) for a 1x1 value"},
        // Numbers no type can use, and too big for a float
        {"app.set_double", args({number(std::nan(""))}),       "app.set_double(double): Argument 1 must be double, got nan, which is not a finite number"},
        {"app.set_double", args({number(-std::numeric_limits<double>::infinity())}), "got -inf, which is not a finite number"},
        {"app.set_int",    args({number(std::nan(""))}),       "got nan, which is not a finite number"},
        {"app.set_quat",   args({list({0.0, 0.0, std::nan(""), 1.0})}), "got nan, which is not a finite number"},
        {"app.set_float",  args({number(1e300)}),              "Argument 1 must be float, got 1e+300, which is outside -3.4028234663852886e+38 to 3.4028234663852886e+38"},
        // Whole numbers and their range
        {"app.set_int",    args({number(2.5)}),                "app.set_int(int32_t): Argument 1 must be int32_t, got 2.5, which is not a whole number"},
        {"app.set_uint8",  args({number(256.0)}),              "app.set_uint8(uint8_t): Argument 1 must be uint8_t, got 256, which is outside 0 to 255"},
        {"app.set_uint8",  args({number(-1.0)}),               "app.set_uint8(uint8_t): Argument 1 must be uint8_t, got -1, which is outside 0 to 255"},
        {"app.set_int",    args({number(2147483648.0)}),       "got 2147483648, which is outside -2147483648 to 2147483647"},
        {"app.set_int64",  args({number(1e17)}),               "which is outside -9007199254740992 to 9007199254740992"},
        {"app.set_int_vector", args({list({1.0, 2.5})}),       "Argument 1 must be vector<int32_t, 2>, got 2.5, which is not a whole number"},
        // The argument at fault is named
        {"app.set_mixed",  args({number(1.0), number(1.0), list({1.0, 2.0, 3.0})}), "Argument 2 must be bool, got a number"},
    };

    for (const Mistake& mistake : mistakes) {
        std::string checked = registry->check_command(mistake.command, mistake.arguments);
        std::string thrown  = error_from_sending(*registry, mistake.command, mistake.arguments);

        EXPECT_TRUE(contains(checked, mistake.message)) << "expected: " << mistake.message << "\n     got: " << checked;
        EXPECT_EQ(thrown, "[COMMANDS] " + checked) << "sending throws what check_command() reports";
    }

    EXPECT_EQ(app.calls, 0) << "the app's code never runs with bad arguments";
}

TEST(Commands, CheckCommandDoesNotRunIt) {
    std::unique_ptr<CommandRegistry> registry = std::make_unique<CommandRegistry>();
    SensorApp gyro("gyro", 1, "");
    add_app(*registry, gyro);

    EXPECT_EQ(registry->check_command("gyro.set_noise", args({number(0.5)})), "");
    EXPECT_EQ(registry->check_command("gyro.set_noise", args({number(-1.0)})), "") << "rejecting is up to the app, not the check";
    EXPECT_EQ(gyro.noise, 1.0);
}

// ---- Defining ----

TEST(Commands, BadDefinitionsAreAllReported) {
    std::unique_ptr<CommandRegistry> registry = std::make_unique<CommandRegistry>();
    BadNamesApp app("app", 1, "");
    add_app(*registry, app);

    std::string message;
    try { registry->throw_if_errors(); } catch (const IoWiringError& error) { message = error.what(); }

    EXPECT_TRUE(contains(message, "[COMMANDS] Command definitions: 3 error(s):")) << message;
    EXPECT_TRUE(contains(message, "app: Command 'reset' is defined more than once")) << message;
    EXPECT_TRUE(contains(message, "app: Command name 'set noise' is invalid: contains a space")) << message;
    EXPECT_TRUE(contains(message, "app: Command name '' is invalid: name is empty")) << message;
    EXPECT_EQ(registry->command_count(), 1u);
}

class LargeMatrixApp : public CommandOnlyApp {
public:
    LargeMatrixApp(const std::string& name, int priority, const std::string& config_file) : CommandOnlyApp(name, priority, config_file) {}
    matrix<double, 10, 10> large;
    void declare_commands(CommandDeclarations& cmd) override {
        cmd.def("set_large", [this](const matrix<double, 10, 10>& value) { large = value; return true; });
    }
};

TEST(Commands, ArgumentsCanBeAnySize) {
    std::vector<double> numbers;
    for (std::size_t i = 0; i < 100; i++) { numbers.push_back(static_cast<double>(i)); }

    LargeMatrixApp app("app", 1, "");
    std::unique_ptr<CommandRegistry> registry = std::make_unique<CommandRegistry>();
    add_app(*registry, app);

    EXPECT_TRUE(registry->send_command("app.set_large", args({grid(10, 10, numbers)})));
    EXPECT_EQ(app.large(0, 9), 9.0);
    EXPECT_EQ(app.large(9, 0), 90.0);
    EXPECT_EQ(app.large(9, 9), 99.0);
}

class LongNameApp : public CommandOnlyApp {
public:
    LongNameApp(const std::string& name, int priority, const std::string& config_file) : CommandOnlyApp(name, priority, config_file) {}
    std::size_t name_length = 0;
    void declare_commands(CommandDeclarations& cmd) override { cmd.def(std::string(name_length, 'a'), [] { return true; }); }
};

// The longest allowed name also has to come back whole from the log
TEST(Commands, FullNamesMustFitInTheLog) {
    std::string file_path          = test_folder("long_names") + "/log.hdf5";
    double sim_time_sec            = 0.0;
    std::size_t longest_name       = SimConfig::max_cmd_name_length - std::string("app.").size();
    std::string longest_full_name  = "app." + std::string(longest_name, 'a');

    LongNameApp fits("app", 1, "");
    fits.name_length = longest_name;
    std::unique_ptr<CommandRegistry> registry = std::make_unique<CommandRegistry>();
    add_app(*registry, fits);
    EXPECT_NO_THROW(registry->throw_if_errors());

    {
        Logger logger(file_path);
        CommandLog command_log(logger, sim_time_sec);
        registry->attach_log(command_log);
        EXPECT_TRUE(registry->send_command(longest_full_name, args()));
    }
    EXPECT_EQ(read_command_names(file_path, "/cmds/cmd_name"), std::vector<std::string>({longest_full_name}));

    LongNameApp too_long("app", 1, "");
    too_long.name_length = longest_name + 1;
    std::unique_ptr<CommandRegistry> long_registry = std::make_unique<CommandRegistry>();
    add_app(*long_registry, too_long);

    std::string message;
    try { long_registry->throw_if_errors(); } catch (const IoWiringError& error) { message = error.what(); }
    EXPECT_TRUE(contains(message, "SimConfig::max_cmd_name_length (128)")) << message;
}

TEST(Commands, TooManyCommandsNamesTheLimit) {
    std::unique_ptr<CommandRegistry> registry = std::make_unique<CommandRegistry>();
    TooManyCommandsApp app("app", 1, "");

    std::string message;
    try { add_app(*registry, app); } catch (const std::logic_error& error) { message = error.what(); }

    EXPECT_TRUE(contains(message, "SimConfig::max_cmds_for_all_apps")) << message;
}

TEST(Commands, ReportListsEverySignature) {
    std::unique_ptr<CommandRegistry> registry = std::make_unique<CommandRegistry>();
    SensorApp gyro("gyro", 1, "");
    EveryTypeApp app("app", 2, "");
    add_app(*registry, gyro);
    add_app(*registry, app);

    std::string report = registry->command_report();
    EXPECT_TRUE(contains(report, "[COMMANDS] 15 command(s)")) << report;
    EXPECT_TRUE(contains(report, "    gyro.set_noise(double)\n")) << report;
    EXPECT_TRUE(contains(report, "    gyro.reset()\n")) << report;
    EXPECT_TRUE(contains(report, "    app.set_mixed(int32_t, bool, vector<double, 3>)\n")) << report;
}

// ---- The HDF5 log ----

TEST(Commands, LogsEveryCommandInOrder) {
    std::string file_path = test_folder("log") + "/log.hdf5";
    double sim_time_sec   = 0.0;

    SensorApp gyro("gyro", 1, "");
    EveryTypeApp app("app", 2, "");

    {
        Logger logger(file_path);
        CommandLog command_log(logger, sim_time_sec);
        std::unique_ptr<CommandRegistry> registry = std::make_unique<CommandRegistry>();
        add_app(*registry, gyro);
        add_app(*registry, app);
        registry->attach_log(command_log);

        sim_time_sec = 0.2;
        registry->send_command("gyro.set_noise", args({number(1e-5)}));
        registry->send_command("gyro.set_noise", args({number(-1.0)}));
        registry->send_command("gyro.set_noise", args({number(-2.0)}));
        sim_time_sec = 10.0;
        registry->send_command("gyro.reset", args());
        registry->send_command("app.set_mixed", args({number(3.0), boolean(false), list({1.0, 2.5, 0.0})}));

        // Mistakes never ran, so they are not logged or counted
        error_from_sending(*registry, "gyro.set_noize", args());
        error_from_sending(*registry, "gyro.set_noise", args());
    }

    EXPECT_EQ(read_hdf5_dataset<double>(file_path, "/cmds/sim_time_sec"), std::vector<double>({0.2, 0.2, 0.2, 10.0, 10.0}));
    EXPECT_EQ(read_command_names(file_path, "/cmds/cmd_name"),
              std::vector<std::string>({"gyro.set_noise", "gyro.set_noise", "gyro.set_noise", "gyro.reset", "app.set_mixed"}));
    EXPECT_EQ(read_hdf5_dataset<uint64_t>(file_path, "/cmds/cmd_accept_count"), std::vector<uint64_t>({1, 1, 1, 2, 3}));
    EXPECT_EQ(read_hdf5_dataset<uint64_t>(file_path, "/cmds/cmd_reject_count"), std::vector<uint64_t>({0, 1, 2, 2, 2}));
}

class ThrowingApp : public CommandOnlyApp {
public:
    ThrowingApp(const std::string& name, int priority, const std::string& config_file) : CommandOnlyApp(name, priority, config_file) {}
    void declare_commands(CommandDeclarations& cmd) override {
        cmd.def("accept", [] { return true; });
        cmd.def("fail",   []() -> bool { throw std::runtime_error("sensor is off"); });
    }
};

TEST(Commands, CommandThatThrowsIsNamedAndLogged) {
    std::string file_path = test_folder("throwing") + "/log.hdf5";
    double sim_time_sec   = 0.0;

    {
        Logger logger(file_path);
        CommandLog command_log(logger, sim_time_sec);
        ThrowingApp app("app", 1, "");
        std::unique_ptr<CommandRegistry> registry = std::make_unique<CommandRegistry>();
        add_app(*registry, app);
        registry->attach_log(command_log);

        registry->send_command("app.accept", args());
        EXPECT_EQ(error_from_sending(*registry, "app.fail", args()), "[COMMANDS] Command 'app.fail' failed: sensor is off");
        registry->send_command("app.accept", args());
    }

    EXPECT_EQ(read_command_names(file_path, "/cmds/cmd_name"), std::vector<std::string>({"app.accept", "app.fail", "app.accept"}));
    EXPECT_EQ(read_hdf5_dataset<uint64_t>(file_path, "/cmds/cmd_accept_count"), std::vector<uint64_t>({1, 1, 2}));
    EXPECT_EQ(read_hdf5_dataset<uint64_t>(file_path, "/cmds/cmd_reject_count"), std::vector<uint64_t>({0, 0, 0}));
}

// A closed dataset fails to write, like a full disk
TEST(Commands, FailedWriteNeverGoesPastTheBuffer) {
    std::string file_path = test_folder("failed_write") + "/log.hdf5";
    double value          = 0.0;

    {
        std::shared_ptr<H5::H5File> file = std::make_shared<H5::H5File>(file_path, H5F_ACC_TRUNC);
        DatasetOverrides<double, 3> dataset("value", "/", std::shared_ptr<const double>(&value, [](const double*) {}), file, 1.0);
        dataset.create_dataset();

        for (value = 0.0; value < 3.0; value++) { dataset.log_value(); }

        dataset.dataset.close();
        EXPECT_THROW(dataset.log_value(), H5::Exception);
        EXPECT_THROW(dataset.log_value(), H5::Exception);
        EXPECT_EQ(dataset.buffer_index, 3u);

        dataset.dataset = file->openDataSet("/value");
        dataset.log_value();
        dataset.flush_buffer();
    }

    EXPECT_EQ(read_hdf5_dataset<double>(file_path, "/value"), std::vector<double>({0.0, 1.0, 2.0, 3.0}));
}

// The datasets write in blocks of dataset_buffer_length rows
TEST(Commands, LogKeepsEveryRowPastTheBuffer) {
    std::string file_path = test_folder("long_log") + "/log.hdf5";
    double sim_time_sec   = 0.0;
    std::size_t sent      = 2 * LoggerConfig::dataset_buffer_length + 7;

    {
        Logger logger(file_path);
        CommandLog command_log(logger, sim_time_sec);

        for (std::size_t i = 0; i < sent; i++) {
            sim_time_sec = static_cast<double>(i);
            command_log.record("app.command_with_a_long_name_" + std::to_string(i), i % 3 != 0);
        }
    }

    std::vector<double> times         = read_hdf5_dataset<double>(file_path, "/cmds/sim_time_sec");
    std::vector<std::string> commands = read_command_names(file_path, "/cmds/cmd_name");
    std::vector<uint64_t> accepts     = read_hdf5_dataset<uint64_t>(file_path, "/cmds/cmd_accept_count");
    std::vector<uint64_t> rejects     = read_hdf5_dataset<uint64_t>(file_path, "/cmds/cmd_reject_count");

    ASSERT_EQ(times.size(), sent);
    ASSERT_EQ(commands.size(), sent);
    ASSERT_EQ(accepts.size(), sent);
    ASSERT_EQ(rejects.size(), sent);

    for (std::size_t i = 0; i < sent; i++) {
        ASSERT_EQ(times[i], static_cast<double>(i));
        ASSERT_EQ(commands[i], "app.command_with_a_long_name_" + std::to_string(i));
        ASSERT_EQ(rejects[i], i / 3 + 1) << "every third command was rejected, starting with the first";
        ASSERT_EQ(accepts[i] + rejects[i], i + 1);
    }
}

TEST(Commands, EventDatasetsAreSeparateFromRateDatasets) {
    std::string file_path = test_folder("event_datasets") + "/log.hdf5";
    double at_a_rate      = 1.0;
    double on_event       = 2.0;
    double other_event    = 3.0;

    {
        Logger logger(file_path);
        logger.add_group("/rate");
        logger.add_group("/event");
        logger.add_group("/other");
        logger.add_dataset("value", "/rate", at_a_rate, 1.0);
        logger.add_event_dataset("value", "/event", on_event);
        logger.add_event_dataset("value", "/other", other_event);

        logger.log_data(0);
        logger.log_data(1000000);
        logger.log_data(2000000);
        logger.log_event("/event");
        logger.log_event("/rate");
    }

    EXPECT_EQ(read_hdf5_dataset<double>(file_path, "/rate/value").size(), 3u)  << "log_event() leaves rate datasets alone";
    EXPECT_EQ(read_hdf5_dataset<double>(file_path, "/event/value").size(), 1u) << "log_data() leaves event datasets alone";
    EXPECT_EQ(read_hdf5_dataset<double>(file_path, "/other/value").size(), 0u) << "log_event() only logs its own group";
}

// ---- Through SimManager ----

struct SimResult {
    std::string error;
    std::string console;
    std::string output_dir;
};

static SimResult run_sim(const std::string& name, const std::string& manifest_apps, bool print_app_cmds) {
    std::string dir = test_folder(name);
    SimResult result;
    result.output_dir = dir + "/out";
    std::filesystem::create_directories(result.output_dir);

    std::ofstream(dir + "/app.yaml") << "input_mapping: []\napp_config: {}\n";
    std::ofstream(dir + "/manifest.yaml") << "apps:\n" << manifest_apps;
    std::ofstream(dir + "/sim.yaml") <<
        "sim_start_time_sec: 0.0\nsim_stop_time_sec: 1.0\nsimulation_rate_hz: 5.0\n"
        "number_of_monte_carlo_runs: 2\nnumber_of_threads: 2\ninitial_random_seed: 0\n"
        "print_hdf5_file_format: true\nprint_hdf5_attributes_in_file_format: true\n"
        "print_app_io: " << (print_app_cmds ? "false" : "true") << "\n" // Always the opposite, to show they are separate
        "print_app_cmds: " << (print_app_cmds ? "true" : "false") << "\nsim_stats_report_level: 1\n"
        "base_logging_file_name: \"commands\"\nlogging_file_save_directory: \"" << result.output_dir << "\"\n"
        "app_manifest: \"" << dir << "/manifest.yaml\"\n";

    AppClassList available_apps = {
        make_app_class_factory<SensorApp>("SensorApp"),
        make_app_class_factory<NoCommandsApp>("NoCommandsApp"),
        make_app_class_factory<BadNamesApp>("BadNamesApp"),
        make_app_class_factory<SendingTestApp>("SendingTestApp"),
    };

    testing::internal::CaptureStdout();
    try {
        SimManager manager(dir + "/sim.yaml", available_apps);
        manager.run();
    } catch (const std::exception& error) {
        result.error = error.what();
    }
    result.console = testing::internal::GetCapturedStdout();

    return result;
}

static std::string manifest_app(const std::string& name, const std::string& class_name, int priority) {
    return "  - { name: " + name + ", class: " + class_name + ", enabled: true, priority: " + std::to_string(priority) +
           ", execution_rate_hz: 5.0, tlm_level: off, tlm_rate_hz: 1.0, config_file: app.yaml }\n";
}

TEST(Commands, SimWithCommandsHasALogInEveryRun) {
    SimResult result = run_sim("sim", manifest_app("gyro_x", "SensorApp", 1) + manifest_app("gyro_y", "SensorApp", 2), true);

    EXPECT_EQ(result.error, "");
    EXPECT_TRUE(contains(result.console, "[COMMANDS] 4 command(s)")) << result.console;
    EXPECT_TRUE(contains(result.console, "    gyro_y.set_noise(double)\n")) << result.console;
    EXPECT_FALSE(contains(result.console, "[IO REGISTRY]")) << result.console;

    for (const char* file_name : {"/commands_RUN_00001.hdf5", "/commands_RUN_00002.hdf5"}) {
        EXPECT_EQ(read_command_names(result.output_dir + file_name, "/cmds/cmd_name").size(), 0u);
        EXPECT_EQ(read_hdf5_dataset<uint64_t>(result.output_dir + file_name, "/cmds/cmd_accept_count").size(), 0u);
    }
}

TEST(Commands, CommandsSentDuringARunAreLoggedWithTheSimTime) {
    SimResult result = run_sim("sim_sending", manifest_app("sender", "SendingTestApp", 1), false);

    EXPECT_EQ(result.error, "");

    for (const char* file_name : {"/commands_RUN_00001.hdf5", "/commands_RUN_00002.hdf5"}) {
        std::string file_path = result.output_dir + file_name;

        EXPECT_EQ(read_command_names(file_path, "/cmds/cmd_name"),
                  std::vector<std::string>({"sender.accept", "sender.reject", "sender.accept", "sender.reject"}));
        EXPECT_EQ(read_hdf5_dataset<uint64_t>(file_path, "/cmds/cmd_accept_count"), std::vector<uint64_t>({1, 1, 2, 2}));
        EXPECT_EQ(read_hdf5_dataset<uint64_t>(file_path, "/cmds/cmd_reject_count"), std::vector<uint64_t>({0, 1, 1, 2}));

        std::vector<double> times = read_hdf5_dataset<double>(file_path, "/cmds/sim_time_sec");
        ASSERT_EQ(times.size(), 4u);
        EXPECT_EQ(times[0], 0.2);
        EXPECT_EQ(times[1], 0.2);
        EXPECT_EQ(times[2], 0.6);
        EXPECT_GE(times[3], 1.0) << "sent from teardown()";
    }
}

TEST(Commands, SendingAfterTheRunEndedIsAnError) {
    std::string dir = test_folder("sim_ended");
    std::ofstream(dir + "/app.yaml") << "input_mapping: []\napp_config: {}\n";

    std::unique_ptr<SendingTestApp> app = std::make_unique<SendingTestApp>("sender", 1, dir + "/app.yaml");
    SendingTestApp* app_in_run          = app.get(); // The run owns the app from here on

    SimSingleRunConfig config;
    config.apps[0]                           = std::move(app);
    config.app_count                         = 1;
    config.tlm_settings[0].rate_hz           = 1.0;
    config.tlm_settings[0].execution_rate_hz = 5.0;
    config.output_directory                  = dir;
    config.base_logging_file_name            = "ended";
    config.start_time_sec                    = 0.0;
    config.stop_time_sec                     = 1.0;
    config.sim_rate_hz                       = 5.0;
    config.run_number                        = 1;
    config.total_mc_runs                     = 1;
    config.initial_random_seed               = 0;
    config.print_hdf5_file_tree              = false;
    config.print_file_attributes             = false;

    testing::internal::CaptureStdout();
    SimSingleRun run(std::move(config));
    run.run();
    testing::internal::GetCapturedStdout();

    EXPECT_EQ(error_from_sending(*app_in_run->registry, "sender.accept", args()),
              "[COMMANDS] Command 'sender.accept' was sent after the run ended");
}

TEST(Commands, SimWithoutCommandsHasNoLog) {
    SimResult result = run_sim("sim_without", manifest_app("plain", "NoCommandsApp", 1), true);

    EXPECT_EQ(result.error, "");
    EXPECT_TRUE(contains(result.console, "[COMMANDS] 0 command(s)")) << result.console;

    H5::H5File file(result.output_dir + "/commands_RUN_00001.hdf5", H5F_ACC_RDONLY);
    EXPECT_TRUE(file.nameExists("/sim"));
    EXPECT_FALSE(file.nameExists("/cmds"));
}

TEST(Commands, CommandReportHasItsOwnSetting) {
    SimResult result = run_sim("sim_quiet", manifest_app("gyro", "SensorApp", 1), false);

    EXPECT_EQ(result.error, "");
    EXPECT_TRUE(contains(result.console, "[IO REGISTRY]")) << result.console;
    EXPECT_FALSE(contains(result.console, "[COMMANDS]")) << result.console;
}

TEST(Commands, BadDefinitionsStopTheSimBeforeAnyRun) {
    SimResult result = run_sim("sim_bad", manifest_app("bad", "BadNamesApp", 1), true);

    EXPECT_TRUE(contains(result.error, "bad: Command 'reset' is defined more than once")) << result.error;
    EXPECT_FALSE(contains(result.console, "Starting run")) << result.console;
    EXPECT_TRUE(std::filesystem::is_empty(result.output_dir));
}

TEST(Commands, AppCannotTakeTheLogsGroupName) {
    SimResult result = run_sim("sim_reserved", manifest_app("cmds", "SensorApp", 1), true);

    EXPECT_TRUE(contains(result.error, "App name 'cmds' is reserved for the command log's HDF5 group")) << result.error;
}

}
