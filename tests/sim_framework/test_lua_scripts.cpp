// Lua scripts that send commands, in whole sims with real script files
#include <gtest/gtest.h>

#include "sim_framework/sim_includes.hpp"
#include "sim_framework/data_logging/read_hdf5_data.hpp"
#include "sim_framework/lua_scripts/lua_script.hpp"

#include <cstdint>
#include <filesystem>
#include <format>
#include <fstream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace lua_script_tests {

static bool contains(const std::string& text, const std::string& piece) {
    return text.find(piece) != std::string::npos;
}

// Every command returns false, or throws, when a value is not what the test scripts send.
// The outputs hold the last values sent, except angle_deg, which grows by 10 every step
class SensorApp : public SimAppBase {
public:
    SensorApp(const std::string& name, int priority, const std::string& config_file) : SimAppBase(name, priority, config_file) {}
    double noise     = 0.0;
    double drawn     = 0.0;
    double angle_deg = 0.0;
    int count        = 0;
    bool enabled     = false;
    vector<double, 3> bias{};
    vector<bool, 2> flags{};
    matrix<double, 2, 3> gains{};
    quat<double> attitude{};
    rot_vec<double> rotation{};
    void configure_model(ConfigDeclarations&) override {}
    void declare_io(IoDeclarations& io) override {
        io.tlm("noise", noise);
        io.tlm("drawn", drawn);
        io.tlm("angle_deg", angle_deg);
        io.tlm("count", count);
        io.tlm("enabled", enabled);
        io.tlm("gains", gains);
        io.tlm_debug("bias", bias);
        io.tlm_debug("flags", flags);
        io.tlm_debug("attitude", attitude);
        io.tlm_debug("rotation", rotation);
    }
    void declare_commands(CommandDeclarations& cmd) override {
        cmd.def("reset",     [this] { noise = 0.0; return true; });
        cmd.def("set_noise", [this](double sigma) {
            if (sigma < 0.0) { return false; }
            noise = sigma;
            return true;
        });
        cmd.def("set_drawn",   [this](double number) { drawn = number; return true; });
        cmd.def("set_count",   [this](int sent) { count = sent; return count == 3; });
        cmd.def("set_enabled", [this](bool sent) { enabled = sent; return enabled; });
        cmd.def("set_bias",    [this](const vector<double, 3>& sent) { bias = sent; return bias(0) == 1.0 && bias(1) == 2.0 && bias(2) == 3.5; });
        cmd.def("set_flags",   [this](const vector<bool, 2>& sent) { flags = sent; return flags(0) == true && flags(1) == false; });
        cmd.def("set_gains",   [this](const matrix<double, 2, 3>& sent) { gains = sent; return gains(0, 2) == 3.0 && gains(1, 0) == 4.0; });
        cmd.def("set_quat",    [this](const quat<double>& sent) { attitude = sent; return attitude(3) == 1.0; });
        cmd.def("set_mixed",   [](int mode, const vector<double, 3>& axis, bool on) { return mode == 2 && axis(2) == 1.0 && on; });
        cmd.def("fail",        []() -> bool { throw std::runtime_error("sensor is off"); });
    }
    void initialize(SimControl&) override { rotation(1) = 0.25; }
    void step(SimControl&) override { angle_deg += 10.0; }
    void teardown(SimControl&) override {}
};

struct SimResult {
    std::string error;
    std::string console;
    std::string folder;

    std::string file(int run = 1) const { return folder + std::format("/out/lua_RUN_{:05}.hdf5", run); }
};

// Writes a sim and runs it from 0 seconds. It has two sensors, 'gyro' and 'imu', with priorities 101 and 102, and a
// LuaScriptApp for every .lua file, except in a subfolder or named '_helper'. The scripts get priorities 1, 2, 3, ... or,
// when their name starts with 'late', 201 and up, so that tests can have scripts on both sides of the sensors.
// A script without a return gets return 'done'
static SimResult run_sim(const std::string& name, const std::map<std::string, std::string>& scripts, int runs = 1,
                         double script_rate_hz = 5.0, double sim_rate_hz = 5.0, double stop_time_sec = 2.0) {
    SimResult result;
    result.folder = std::string(PROJECT_SOURCE_DIR) + "/build/test_output/lua_scripts/" + name;
    std::filesystem::remove_all(result.folder);
    std::filesystem::create_directories(result.folder + "/out");

    std::string settings = std::format("class: SensorApp, enabled: true, execution_rate_hz: {0}, tlm_rate_hz: {0}, config_file: sensor.yaml", sim_rate_hz);
    std::string manifest = "apps:\n  - { name: gyro, priority: 101, tlm_level: debug, " + settings + " }\n"
                           "  - { name: imu, priority: 102, tlm_level: required, " + settings + " }\n";
    int priority = 1;

    for (const std::pair<const std::string, std::string>& script : scripts) {
        std::string path = result.folder + "/" + script.first;
        std::string text = script.second;
        bool is_helper   = contains(script.first, "/") == true || contains(script.first, "_helper") == true;
        if (is_helper == false && contains(text, "\nreturn '") == false) { text += "return 'done'\n"; }

        std::filesystem::create_directories(std::filesystem::path(path).parent_path());

        if (script.second != "no file") {
            std::ofstream(path, std::ios::binary) << text;
        }

        if (is_helper == true) { continue; }

        int script_priority = priority;
        if (script.first.starts_with("late") == true) { script_priority = priority + 200; }

        manifest += "  - { name: " + script.first.substr(0, script.first.find('.')) + ", class: LuaScriptApp, enabled: true, priority: " +
                    std::to_string(script_priority) + std::format(", execution_rate_hz: {} }}\n", script_rate_hz);
        priority++;
    }

    std::ofstream(result.folder + "/sensor.yaml") << "input_mapping: []\napp_config: {}\n";
    std::ofstream(result.folder + "/manifest.yaml") << manifest;
    std::ofstream(result.folder + "/sim.yaml") <<
        "sim_start_time_sec: 0.0\nsim_stop_time_sec: " << stop_time_sec << "\nsimulation_rate_hz: " << sim_rate_hz << "\n"
        "number_of_monte_carlo_runs: " << runs << "\nnumber_of_threads: 3\ninitial_random_seed: 0\n"
        "print_hdf5_file_format: false\nprint_hdf5_attributes_in_file_format: false\n"
        "print_app_io: false\nprint_app_cmds: false\nsim_stats_report_level: 1\n"
        "base_logging_file_name: \"lua\"\nlogging_file_save_directory: \"" << result.folder << "/out\"\n"
        "app_manifest: \"" << result.folder << "/manifest.yaml\"\n";

    AppClassList available_apps = { make_app_class_factory<SensorApp>("SensorApp") };

    testing::internal::CaptureStdout();
    try {
        SimManager manager(result.folder + "/sim.yaml", available_apps);
        manager.run();
    } catch (const std::exception& error) {
        result.error = error.what();
    }
    result.console = testing::internal::GetCapturedStdout();

    return result;
}

// Every command in the log as 'time name'
static std::vector<std::string> sent_commands(const std::string& file_path) {
    std::vector<FixedText<SimConfig::max_cmd_name_length>> names =
        read_hdf5_dataset<FixedText<SimConfig::max_cmd_name_length>>(file_path, "/cmds/cmd_name");
    std::vector<double> times = read_hdf5_dataset<double>(file_path, "/cmds/sim_time_sec");
    std::vector<std::string> commands;

    for (std::size_t i = 0; i < names.size(); i++) { commands.push_back(std::format("{} {}", times[i], names[i].str())); }
    return commands;
}

// ---- Sending ----

TEST(LuaScripts, CommandsAreSentAtTheirTimes) {
    SimResult result = run_sim("times", {{"script.lua",
        "cmd(\"gyro.set_noise\", 0.5)\n"
        "cmd_sim_time(0.6, \"gyro.set_noise\", 1.5)\n"
        "wait(0.6)\n"
        "cmd('imu.set_noise', 2.5)\n"
        "wait(0.05)                             -- ends between two steps, so at the next one\n"
        "cmd([[imu.reset]])\n"
        "cmd_sim_time(0.1, \"imu.reset\")        -- already passed, so now\n"
        "wait(0)                                -- the next step\n"
        "cmd \"gyro.reset\"\n"
        "cmd_sim_time(100, \"gyro.reset\")       -- after the sim has ended\n"}});

    ASSERT_EQ(result.error, "") << result.console;
    EXPECT_EQ(sent_commands(result.file()), std::vector<std::string>({"0 gyro.set_noise", "0.6 gyro.set_noise", "1.2 imu.set_noise",
                                                                      "1.4 imu.reset", "1.4 imu.reset", "1.6 gyro.reset"}));

    // The script has the first priority, so the sensors step with the new values
    EXPECT_EQ(read_hdf5_dataset<double>(result.file(), "/gyro/noise"), std::vector<double>({0.5, 0.5, 0.5, 1.5, 1.5, 1.5, 1.5, 1.5, 0, 0, 0}));
    EXPECT_EQ(read_hdf5_dataset<double>(result.file(), "/imu/noise"),  std::vector<double>({0, 0, 0, 0, 0, 0, 2.5, 0, 0, 0, 0}));
}

TEST(LuaScripts, WaitStartsWhenTheScriptGetsThere) {
    SimResult result = run_sim("wait", {{"script.lua",
        "cmd('gyro.reset')\n"
        "for i = 1, 3 do wait(0.1 + 0.1) end    -- 0.6 seconds of other logic\n"
        "wait(0.1 + 0.3)\n"
        "cmd('imu.reset')\n"}});

    EXPECT_EQ(result.error, "") << result.console;
    EXPECT_EQ(sent_commands(result.file()), std::vector<std::string>({"0 gyro.reset", "1 imu.reset"}));
}

TEST(LuaScripts, TimesEndOnTheRightStepAtEveryRate) {
    std::vector<std::pair<double, double>> script_and_sim_rates = {{3, 3}, {7, 7}, {11, 11}, {60, 60}, {3, 21}, {7, 21}, {11, 33}, {11, 77}, {20, 60}};

    for (const std::pair<double, double>& rates : script_and_sim_rates) {
        std::string start = std::format("rate = {}\n", rates.first) +
            "function check(step) assert(get_tlm('sim.app_step_count') == step, 'step ' .. get_tlm('sim.app_step_count') .. ', not ' .. step) end\n";

        SimResult result = run_sim("rates", {
            {"steps.lua", start +
                "for i = 1, 3 do wait(1 / rate) check(i) end\n"
                "wait(2 / rate) check(5)\n"
                "wait(0.9 / rate) check(6)\n"
                "wait(1.1 / rate) check(8)\n"
                "for i = 9, 600 * rate do wait(1 / rate) check(i) end\n"
                "cmd('gyro.reset')\n"},
            {"times.lua", start +
                "for i = 0, 3 do cmd_sim_time(i / rate, 'gyro.reset') check(i) end\n"
                "cmd_sim_time(4.1 / rate, 'gyro.reset') check(5)\n"
                "for i = 100, 600, 100 do cmd_sim_time(i, 'gyro.reset') check(i * rate) end\n"},
            {"whole_run.lua", start + "wait(600) check(600 * rate) cmd('gyro.reset')\n"}}, 1, rates.first, rates.second, 600.0);

        EXPECT_EQ(result.error, "") << rates.first << " Hz\n" << result.console;
        EXPECT_EQ(sent_commands(result.file()).size(), 13u) << rates.first << " Hz";
    }
}

TEST(LuaScripts, EveryArgumentTypeArrives) {
    SimResult result = run_sim("types", {{"script.lua",
        "local x = 1\n"
        "assert(cmd('gyro.set_count', 3))\n"
        "assert(cmd('gyro.set_count', x + 2))\n"
        "assert(cmd('gyro.set_enabled', true))\n"
        "assert(not cmd('gyro.set_enabled', x == 2))\n"
        "assert(cmd('gyro.set_bias', {1, 2, 3.5}))\n"
        "assert(cmd('gyro.set_bias', {x, 2 * x, 7 / 2}))\n"
        "assert(cmd('gyro.set_flags', {true, false}))\n"
        "assert(cmd('gyro.set_gains', {{1, 2, 3}, {4, 5, 6}}))\n"
        "assert(cmd('gyro.set_quat', {0, 0, 0, 1}))\n"
        "assert(cmd('gyro.set_mixed', 2, {0, 0, 1}, true))\n"}});

    EXPECT_EQ(result.error, "") << result.console;
    EXPECT_EQ(sent_commands(result.file()).size(), 10u);
}

TEST(LuaScripts, ScriptReactsToARejectedCommand) {
    SimResult result = run_sim("rejected", {{"script.lua",
        "if not cmd('gyro.set_noise', -1.0) then cmd('gyro.reset') end\n"
        "wait(0.2)\n"
        "if cmd('gyro.set_noise', 1.0) then cmd('imu.reset') end\n"
        "local worked, message = pcall(function() cmd('gyro.fail') end)\n"
        "assert(not worked and message:find('sensor is off'), message)\n"}});
    EXPECT_EQ(result.error, "") << result.console;
    EXPECT_EQ(sent_commands(result.file()), std::vector<std::string>({"0 gyro.set_noise", "0 gyro.reset", "0.2 gyro.set_noise",
                                                                      "0.2 imu.reset", "0.2 gyro.fail"}));
    EXPECT_EQ(read_hdf5_dataset<uint64_t>(result.file(), "/cmds/cmd_reject_count").back(), 1u);
}

TEST(LuaScripts, RepeatStartsOverOnTheNextStep) {
    SimResult result = run_sim("repeat", {
        {"first.lua",  "wait(0.4)\ncmd('gyro.reset')\nreturn 'repeat'\n"},
        {"second.lua", "count = (count or 0) + 1\ncmd('imu.reset')\nif count == 3 then return 'done' end\nreturn 'repeat'\n"}}, 2);

    EXPECT_EQ(result.error, "") << result.console;

    for (int run = 1; run <= 2; run++) {
        EXPECT_EQ(sent_commands(result.file(run)), std::vector<std::string>({"0 imu.reset", "0.2 imu.reset", "0.4 gyro.reset", "0.4 imu.reset",
                                                                             "1 gyro.reset", "1.6 gyro.reset"}));
    }
}

TEST(LuaScripts, AWaitThatFailsDoesNotDelayTheScript) {
    SimResult result = run_sim("failed_wait", {{"script.lua",
        "local worked, message = pcall(table.sort, {1, 2}, function() wait(1) end)\n"
        "assert(not worked and message:find('cannot wait inside a function that Lua calls'), message)\n"
        "cmd('gyro.reset')\nreturn 'repeat'\n"}});

    EXPECT_EQ(result.error, "") << result.console;
    EXPECT_EQ(sent_commands(result.file()).size(), 11u);
}

// ---- Telemetry ----

TEST(LuaScripts, EveryTelemetryTypeIsReadWithItsShape) {
    SimResult result = run_sim("tlm_types", {{"script.lua",
        "cmd('gyro.set_noise', 0.5) cmd('gyro.set_count', 3) cmd('gyro.set_enabled', true)\n"
        "cmd('gyro.set_bias', {1, 2, 3.5}) cmd('gyro.set_flags', {true, false})\n"
        "cmd('gyro.set_gains', {{1, 2, 3}, {4, 5, 6}}) cmd('gyro.set_quat', {0, 0, 0, 1})\n"
        "assert(get_tlm('gyro.noise') == 0.5 and get_tlm('gyro.count') == 3)\n"
        "assert(get_tlm('gyro.enabled') == true and get_tlm('imu.enabled') == false)\n"
        "local bias = get_tlm('gyro.bias')\n"
        "assert(#bias == 3 and bias[1] == 1 and bias[2] == 2 and bias[3] == 3.5)\n"
        "assert(get_tlm('gyro.flags')[1] == true and get_tlm('gyro.flags')[2] == false)\n"
        "local gains = get_tlm('gyro.gains')\n"
        "assert(#gains == 2 and #gains[1] == 3 and gains[1][3] == 3 and gains[2][1] == 4)\n"
        "assert(#get_tlm('gyro.attitude') == 4 and get_tlm('gyro.attitude')[4] == 1)\n"
        "assert(#get_tlm('gyro.rotation') == 3 and get_tlm('gyro.rotation')[2] == 0.25)\n"
        "assert(cmd('imu.set_bias', bias) and cmd('imu.set_gains', gains))    -- what was read can be sent\n"
        "assert(get_tlm('imu.bias')[3] == 3.5)                                -- imu does not record tlm_debug\n"
        "bias[1] = 100\n"
        "assert(get_tlm('gyro.bias')[1] == 1)                                 -- a script only gets a copy\n"
        "wait(0.4)\n"
        "assert(get_tlm('sim.sim_time_sec') == 0.4 and get_tlm('sim.sim_step_count') == 2)\n"
        "cmd('imu.reset')\n"}});

    EXPECT_EQ(result.error, "") << result.console;
    EXPECT_EQ(sent_commands(result.file()).back(), "0.4 imu.reset");
}

// The sensors reach 40 degrees when they step at 0.6 seconds
TEST(LuaScripts, ScriptsActOnTelemetry) {
    SimResult result = run_sim("tlm_logic", {
        {"early.lua", "while get_tlm('gyro.angle_deg') < 40 do wait(0) end\ncmd('gyro.reset')\n"},
        {"late.lua",  "while get_tlm('gyro.angle_deg') < 40 do wait(0) end\ncmd('imu.reset')\n"}});

    EXPECT_EQ(result.error, "") << result.console;
    EXPECT_EQ(sent_commands(result.file()), std::vector<std::string>({"0.6 imu.reset", "0.8 gyro.reset"}));
}

// ---- Several scripts ----

TEST(LuaScripts, MonitorsRunBesideCommandScripts) {
    SimResult result = run_sim("monitor", {
        {"commands.lua", "cmd_sim_time(0.4, 'gyro.set_noise', 3)\ncmd_sim_time(1.2, 'gyro.set_noise', 5)\n"},
        {"monitor.lua",
            "too_noisy = too_noisy or 0             -- not local, so it keeps its value\n"
            "if get_tlm('gyro.noise') > 1 then\n"
            "    too_noisy = too_noisy + 1\n"
            "    cmd('gyro.reset')\n"
            "    cmd('imu.set_count', too_noisy)\n"
            "end\n"
            "return 'repeat'\n"}}, 2);

    EXPECT_EQ(result.error, "") << result.console;

    for (int run = 1; run <= 2; run++) {
        EXPECT_EQ(sent_commands(result.file(run)), std::vector<std::string>({"0.4 gyro.set_noise", "0.4 gyro.reset", "0.4 imu.set_count",
                                                                             "1.2 gyro.set_noise", "1.2 gyro.reset", "1.2 imu.set_count"}));
        EXPECT_EQ(read_hdf5_dataset<int>(result.file(run), "/imu/count").back(), 2);
    }
}

TEST(LuaScripts, ScriptsCanFillTheSim) {
    std::map<std::string, std::string> scripts;
    std::size_t script_count = SimConfig::max_app_number - 3; // The two sensors and `sim` are apps too

    for (std::size_t i = 0; i < script_count; i++) { scripts["script_" + std::to_string(i) + ".lua"] = "cmd('gyro.reset')\n"; }

    SimResult result = run_sim("full", scripts, 3);

    EXPECT_EQ(result.error, "") << result.console;
    EXPECT_EQ(sent_commands(result.file(3)).size(), script_count);
}


TEST(LuaScripts, SeveralScriptsRunTogether) {
    SimResult result = run_sim("several", {
        {"first.lua",  "cmd('imu.set_noise', 9.0)\nwait(0.4)\ncmd('gyro.set_noise', 3.0)\n"},
        {"second.lua", "cmd_sim_time(0.4, 'gyro.reset')\n"},
        {"third.lua",  "\xEF\xBB\xBF" "cmd_sim_time(0.2, 'imu.reset')\r\nprint('third', 1.5, nil)\r\n"}}, 3);

    ASSERT_EQ(result.error, "") << result.console;
    EXPECT_TRUE(contains(result.console, "[third] Run #2 at 0.2 sec: third\t1.5\tnil\n")) << result.console;

    for (int run = 1; run <= 3; run++) {
        EXPECT_EQ(sent_commands(result.file(run)), std::vector<std::string>({"0 imu.set_noise", "0.2 imu.reset", "0.4 gyro.set_noise", "0.4 gyro.reset"}));
    }
}

TEST(LuaScripts, ScriptsShareFilesWithRequire) {
    std::string helper = "local steps = {}\nfunction steps.noisy(app) wait(0.4) cmd('gyro.set_noise', 3.0) return app end\nreturn steps\n";

    SimResult result = run_sim("require", {
        {"first.lua",           "local steps = require('steps_helper')\nassert(steps.noisy('a') == 'a')\nassert(require('steps_helper') == steps)\n"},
        {"second.lua",          "require 'modes.safe'\nrequire(\"steps_helper\").noisy()\n"},
        {"steps_helper.lua",    helper},
        {"modes/safe.lua",      "require('modes.safe_mode')\ncmd('imu.set_noise', 9.0)\n"},
        {"modes/safe_mode.lua", "cmd('imu.reset')\n"}}, 3);

    ASSERT_EQ(result.error, "") << result.console;

    for (int run = 1; run <= 3; run++) {
        EXPECT_EQ(sent_commands(result.file(run)), std::vector<std::string>({"0 imu.reset", "0 imu.set_noise", "0.4 gyro.set_noise", "0.4 gyro.set_noise"}));
    }
}

static std::string read_sim_attribute(const std::string& file_path, const std::string& name) {
    H5::H5File file(file_path, H5F_ACC_RDONLY);
    H5::Attribute attribute = file.openGroup("/sim").openAttribute(name);
    std::string text;
    attribute.read(attribute.getStrType(), text);
    return text;
}

// ---- Problems before the sim ----

TEST(LuaScripts, OtherAppsNeedAConfigFile) {
    EXPECT_THROW(ConnectionYamlParser("gyro", "").parse_input_mapping(), std::exception);
}

TEST(LuaScripts, ManifestEntryIsOnlyFiveKeys) {
    std::string folder = std::string(PROJECT_SOURCE_DIR) + "/build/test_output/lua_scripts/manifest";
    std::filesystem::create_directories(folder);

    std::ofstream(folder + "/good.yaml") << "apps:\n"
        "  - { name: pointing, class: LuaScriptApp, enabled: true, priority: 1, execution_rate_hz: 5.0 }\n"
        "  - { name: monitor, class: LuaScriptApp, enabled: true, priority: 2, execution_rate_hz: 1.0, tlm_level: , tlm_rate_hz: , config_file: \"\" }\n";
    AppManifest manifest = AppManifestParser(folder + "/good.yaml").parse();
    EXPECT_EQ(manifest.count, 2u);
    EXPECT_EQ(manifest.entries[0].config_file, folder + "/pointing.lua");
    EXPECT_EQ(manifest.entries[1].config_file, folder + "/monitor.lua");
    EXPECT_EQ(manifest.entries[1].tlm_level, AppTlmLevel::Off);

    std::ofstream(folder + "/bad.yaml") << "apps:\n"
        "  - { name: pointing, class: LuaScriptApp, enabled: true, priority: 1, execution_rate_hz: 5.0, tlm_level: debug, config_file: a.lua }\n"
        "  - { name: gyro, class: GyroApp, enabled: true, priority: 2, execution_rate_hz: 5.0 }\n";
    std::string error;
    try { AppManifestParser(folder + "/bad.yaml").parse(); } catch (const std::exception& exception) { error = exception.what(); }
    EXPECT_TRUE(contains(error, "5 error(s)")) << error;
    EXPECT_TRUE(contains(error, "Line 2: `tlm_level` must be left empty for a LuaScriptApp. This one runs 'pointing.lua'")) << error;
    EXPECT_TRUE(contains(error, "Line 2: `config_file` must be left empty for a LuaScriptApp")) << error;
    EXPECT_TRUE(contains(error, "Line 3: Entry is missing required key 'config_file'")) << error;
}

TEST(LuaScripts, UnusableScriptsAreFoundBeforeAnyRun) {
    SimResult result = run_sim("unusable", {{"first.lua", "local x = 1\nx = = 1\n"}, {"second.lua", "if then\n"}, {"third.lua", "no file"}});

    EXPECT_TRUE(contains(result.error, "[LUA SCRIPTS] Script problems: 3 error(s)")) << result.error;
    EXPECT_TRUE(contains(result.error, "first.lua:2: unexpected symbol near '='")) << result.error;
    EXPECT_TRUE(contains(result.error, "second.lua:1: ")) << result.error;
    EXPECT_TRUE(contains(result.error, "Cannot read the script file '")) << result.error;
    EXPECT_FALSE(contains(result.console, "Starting run")) << result.console;
}

TEST(LuaScripts, MistakesAreFoundBeforeAnyRun) {
    std::map<std::string, std::string> mistakes = {
        {"cmd('gyro.set_noize', 1.0)",             "script.lua:2: There is no command 'gyro.set_noize' (commands of 'gyro': reset, set_noise"},
        {"cmd('gryo.reset')",                      "script.lua:2: There is no command 'gryo.reset': No enabled app is named 'gryo'"},
        {"if false then cmd('imu.nope') end",      "script.lua:2: There is no command 'imu.nope'"},
        {"cmd('gyro.set_noise')",                  "script.lua:2: gyro.set_noise(double) takes 1 argument(s), got 0"},
        {"cmd('gyro.set_noise', x, y)",            "gyro.set_noise(double) takes 1 argument(s), got 2"},
        {"cmd('gyro.set_noise', x, y, f())",       "gyro.set_noise(double) takes 1 argument(s), got 3"},
        {"cmd('gyro.set_noise', (f(1, 2)), 2)",    "gyro.set_noise(double) takes 1 argument(s), got 2"},
        {"cmd('gyro.set_noise', 'loud')",          "Argument 1 of 'gyro.set_noise' is a string, not a number"},
        {"cmd('gyro.set_noise', nil)",             "Argument 1 of 'gyro.set_noise' is a nil, not a number"},
        {"cmd('gyro.set_noise', true)",            "gyro.set_noise(double): Argument 1 must be double, got a bool"},
        {"cmd('gyro.set_noise', 1 / 0)",           "Argument 1 must be double, got inf, which is not a finite number"},
        {"cmd('gyro.set_count', 5 / 2)",           "Argument 1 must be int32_t, got 2.5, which is not a whole number"},
        {"cmd('gyro.set_bias', {1, 2})",           "Argument 1 must be vector<double, 3>, got a list of 2 numbers"},
        {"cmd('gyro.set_bias', {})",               "Argument 1 of 'gyro.set_bias' is an empty list"},
        {"cmd('gyro.set_bias', {1, 'b', 3})",      "Argument 1 of 'gyro.set_bias' is a list, and its value 2 is a string, not a number"},
        {"cmd('gyro.set_bias', {1, {2}, 3})",      "is a list, and its value 2 is a table, not a number"},
        {"cmd('gyro.set_gains', {{1, 2, 3}, {4}})", "Argument 1 of 'gyro.set_gains' is a matrix whose rows are not all lists of the same length"},
        {"cmd('gyro.set_gains', {{1, 2}, {3, 4}, {5, 6}})", "must be matrix<double, 2, 3>, got a 3x2 matrix of numbers"},
        {"cmd('gyro.set_mixed', x, y, 3)",         "Argument 3 must be bool, got a number"},
        {"cmd(name)",                              "script.lua:2: The name must be written in quotes, as cmd(\"app_name.command_name\", ...)"},
        {"cmd('gyro.' .. 'reset')",                "The name must be written in quotes"},
        {"cmd()",                                  "The name must be written in quotes"},
        {"cmd('gyro.set_noise', 0 / 0)",           "Argument 1 must be double, got "},
        {"cmd('gyro.set_noise', 1 // 0)",          "script.lua:2: Argument 1 of 'gyro.set_noise' has no value: 1 // 0"},
        {"cmd('gyro.set_count', 1e10)",            "script.lua:2: gyro.set_count(int32_t): Argument 1 must be int32_t, got "},
        {"cmd('gyro.set_noise', x, y == 'a')",     "gyro.set_noise(double) takes 1 argument(s), got 2"},
        {"cmd('gyro.set_noise', x, not f())",      "gyro.set_noise(double) takes 1 argument(s), got 2"},
        {"cmd('gyro.set_noise', x, {y})",          "gyro.set_noise(double) takes 1 argument(s), got 2"},
        {"x = 'x' .. cmd('a.b')",                  "script.lua:2: There is no command 'a.b'"},
        {"goto cmd ::cmd:: cmd('a.b')",            "script.lua:2: There is no command 'a.b'"},
        {"y = 1 -- a note\rcmd('a.b')",            "script.lua:3: There is no command 'a.b'"},
        {"y = 1\n\rcmd('a.b')",                    "script.lua:3: There is no command 'a.b'"},
        {"cmd('gyro.reset', (f(1)))",              "gyro.reset() takes 0 argument(s), got 1"},
        {"cmd('gyro.reset', function() local a, b = 1, 2 if a then return a, b end end)", "gyro.reset() takes 0 argument(s), got 1"},
        {"local y, cmd = 1, 2",                    "script.lua:2: 'cmd' is already the name of a sim function"},
        {"local y, cmd",                           "script.lua:2: 'cmd' is already the name of a sim function"},
        {"cmd = 5",                                "script.lua:2: 'cmd' is already the name of a sim function"},
        {"x, cmd = 1, print",                      "script.lua:2: 'cmd' is already the name of a sim function"},
        {"local function cmd() end",               "script.lua:2: 'cmd' is already the name of a sim function"},
        {"for _, cmd in pairs({}) do end",         "script.lua:2: 'cmd' is already the name of a sim function"},
        {"local function log(cmd) end",            "script.lua:2: 'cmd' can only be called directly, as cmd(\"app_name.command_name\", ...), so that it can be checked. "
                                                   "Nothing else can have this name"},
        {"cmd_sim_time('gyro.reset')",             "cmd_sim_time() takes a sim time in seconds first, got 'gyro.reset'"},
        {"cmd_sim_time(5.0)",                      "The name must be written in quotes, as cmd_sim_time(sim_time_sec, \"app_name.command_name\", ...)"},
        {"cmd_sim_time({}, 'gyro.reset')",         "cmd_sim_time() takes a sim time in seconds first, got {}"},
        {"cmd_sim_time(x, 'gyro.rest')",           "script.lua:2: There is no command 'gyro.rest'"},
        {"cmd_sim_time()",                         "The name must be written in quotes, as cmd_sim_time("},
        {"cmd_sim_time(nil, 'gyro.reset')",        "cmd_sim_time() takes a sim time in seconds first, got nil"},
        {"cmd_sim_time(true, 'gyro.reset')",       "cmd_sim_time() takes a sim time in seconds first, got true"},
        {"cmd_sim_time(1 / 0, 'gyro.reset')",      "script.lua:2: 1 / 0 is not a time in seconds"},
        {"cmd_sim_time(0 / 0, 'gyro.reset')",      "script.lua:2: 0 / 0 is not a time in seconds"},
        {"cmd_sim_time(1e12, 'gyro.reset')",       "script.lua:2: 1e12 is not a time in seconds"},
        {"cmd_sim_time(1, 'gyro.set_noise')",      "gyro.set_noise(double) takes 1 argument(s), got 0"},
        {"cmd_sim_time(1, 'gyro.set_noise', true)", "gyro.set_noise(double): Argument 1 must be double, got a bool"},
        {"function cmd_sim_time() end",            "script.lua:2: 'cmd_sim_time' is already the name of a sim function"},
        {"pcall(cmd_sim_time, 1, 'gyro.reset')",   "script.lua:2: 'cmd_sim_time' can only be called directly"},
        {"wait()",                                 "script.lua:2: wait() only takes a number of seconds"},
        {"wait(1, 'gyro.reset')",                  "script.lua:2: wait() only takes a number of seconds"},
        {"if false then wait(-1) end",             "script.lua:2: wait() cannot wait -1 seconds"},
        {"wait('five')",                           "script.lua:2: wait() takes a number of seconds, got 'five'"},
        {"wait 'five'",                            "script.lua:2: wait() takes a number of seconds, got 'five'"},
        {"wait(nil)",                              "script.lua:2: wait() takes a number of seconds, got nil"},
        {"wait(true)",                             "script.lua:2: wait() takes a number of seconds, got true"},
        {"wait({1})",                              "script.lua:2: wait() takes a number of seconds, got {1}"},
        {"wait(1 // 0)",                           "script.lua:2: wait() takes a number of seconds, got 1 // 0"},
        {"wait(1 / 0)",                            "script.lua:2: 1 / 0 is not a time in seconds"},
        {"wait(0 / 0)",                            "script.lua:2: 0 / 0 is not a time in seconds"},
        {"wait(1e12)",                             "script.lua:2: 1e12 is not a time in seconds"},
        {"wait = 5",                               "script.lua:2: 'wait' is already the name of a sim function"},
        {"function wait() end",                    "script.lua:2: 'wait' is already the name of a sim function"},
        {"local pause = wait",                     "script.lua:2: 'wait' can only be called directly, as wait(seconds)"},
        {"pcall(cmd, 'gyro.reset')",               "script.lua:2: 'cmd' can only be called directly"},
        {"get_tlm('gyro.nois')",                   "script.lua:2: There is no telemetry point 'gyro.nois' (telemetry of 'gyro': noise, drawn, angle_deg"},
        {"if false then x = get_tlm('gryo.noise') end", "script.lua:2: There is no telemetry point 'gryo.noise': No enabled app is named 'gryo'"},
        {"cmd('gyro.set_noise', get_tlm('imu.nope'))", "script.lua:2: There is no telemetry point 'imu.nope'"},
        {"get_tlm('gyro.reset')",                  "script.lua:2: There is no telemetry point 'gyro.reset'"},
        {"get_tlm()",                              "script.lua:2: The name must be written in quotes, as get_tlm("},
        {"get_tlm(5)",                             "script.lua:2: The name must be written in quotes, as get_tlm("},
        {"get_tlm('gyro.noise', 'gyro.count')",    "script.lua:2: get_tlm() only takes a name"},
        {"function get_tlm() end",                 "script.lua:2: 'get_tlm' is already the name of a sim function"},
        {"get_tlm(name)",                          "script.lua:2: The name must be written in quotes, as get_tlm(\"app_name.tlm_name\")"},
        {"local read = get_tlm",                   "script.lua:2: 'get_tlm' can only be called directly, as get_tlm("},
        {"local send = cmd",                       "script.lua:2: 'cmd' can only be called directly"},
        {"end_sim()",                              "script.lua:2: The name must be written in quotes, as end_sim(\"type\", \"reason\", \"message\")"},
        {"end_sim('NoStop')",                      "script.lua:2: end_sim() has no stop type 'NoStop' (choose from: AfterApp AfterCycle)"},
        {"if false then end_sim('AfterCycle', 'Done') end", "script.lua:2: end_sim() has no stop reason 'Done' (choose from: ReachedConfiguredStopTime"},
        {"end_sim('AfterCycle', name)",            "script.lua:2: The reason must be written in quotes, as end_sim("},
        {"pcall(end_sim, 'AfterCycle')",           "script.lua:2: 'end_sim' can only be called directly"},
        {"end_sim 'NoStop'",                       "script.lua:2: end_sim() has no stop type 'NoStop'"},
        {"end_sim('AfterCycle', nil, {})",         "script.lua:2: The message of end_sim() must be text, got {}"},
        {"end_sim('AfterCycle', nil, true)",       "script.lua:2: The message of end_sim() must be text, got true"},
        {"end_sim('AfterCycle', nil, 'a', 'b')",   "script.lua:2: end_sim() only takes a type, a reason and a message"},
        {"function end_sim() end",                 "script.lua:2: 'end_sim' is already the name of a sim function"},
        {"wiat(1)",                                "script.lua:2: There is no 'wiat' in scripts, and this script does not define it"},
        {"if false then cdm('gyro.reset') end",    "script.lua:2: There is no 'cdm' in scripts"},
        {"cmd('gyro.set_noise', get_tml('gyro.noise'))", "script.lua:2: There is no 'get_tml' in scripts"},
        {"helper.go()",                            "script.lua:2: There is no 'helper' in scripts"},
        {"x = math.flor(1.5)",                     "script.lua:2: There is no 'math.flor' in scripts"},
        {"math.random()",                          "script.lua:2: There is no 'math.random' in scripts"},
        {"math.randomseed(1)",                     "script.lua:2: There is no 'math.randomseed' in scripts"},
        {"os.exit()",                              "script.lua:2: There is no 'os' in scripts"},
        {"io.write('a')",                          "script.lua:2: There is no 'io' in scripts"},
        {"debug.traceback()",                      "script.lua:2: There is no 'debug' in scripts"},
        {"load('x = 1')()",                        "script.lua:2: There is no 'load' in scripts"},
        {"loadfile('a.lua')",                      "script.lua:2: There is no 'loadfile' in scripts"},
        {"dofile('a.lua')",                        "script.lua:2: There is no 'dofile' in scripts"},
        {"package.path = ''",                      "script.lua:2: There is no 'package' in scripts"},
        {"xpcall(print, print)",                   "script.lua:2: There is no 'xpcall' in scripts"},
        {"setmetatable({}, {__gc = print})",       "script.lua:2: __gc is not available in scripts"},
        {"if x == 2 then return end",              "script.lua:2: The script can only return \"repeat\" or \"done\""},
        {"if x == 2 then return 'Done' end",       "script.lua:2: The script can only return \"repeat\" or \"done\""},
        {"if x == 2 then return -1 end",           "script.lua:2: The script can only return \"repeat\" or \"done\""},
        {"if x == 2 then return {1; 2} end",       "script.lua:2: The script can only return \"repeat\" or \"done\""},
        {"if x == 2 then return 'Do' .. 'ne' end", "script.lua:2: The script can only return \"repeat\" or \"done\""},
        {"return 'again';",                        "script.lua:2: The last line of a script must be return \"repeat\""},
        {"while x == 2 do return true end",        "script.lua:2: The script can only return \"repeat\" or \"done\""},
        {"function cmd() end",                     "script.lua:2: 'cmd' is already the name of a sim function"},
        {"print(cmd('gyro.reset'), cmd('a.b'))",   "script.lua:2: There is no command 'a.b'"},
        {"cmd('gyro.set_noise', cmd('c.d'))",      "script.lua:2: There is no command 'c.d'"},
        {"x = = 1",                                "script.lua:2: unexpected symbol near '='"},
        {"require('missing')",                     "script.lua:2: Cannot read the script file '"},
        {"require(name)",                          "script.lua:2: require() must be called with a file name in quotes"},
        {"require()",                              "script.lua:2: require() must be called with a file name in quotes"},
        {"require('package')",                     "script.lua:2: require() cannot load 'package'"},
        {"require('modes/safe')",                  "script.lua:2: require() takes a name like \"helpers\" for helpers.lua, or \"modes.safe\" for modes/safe.lua"},
        {"require('..bad_helper')",                "script.lua:2: require() takes a name like"},
        {"require('')",                            "script.lua:2: require() takes a name like"},
        {"require('script')",                      "script.lua:2: 'script' is the script itself, so require() cannot load it"},
        {"require('own_helper')",                  "own_helper.lua:1: This file loads itself, so it can never finish loading"},
        {"require('loop_1_helper')",               "loop_3_helper.lua:2: This file and loop_1_helper.lua load each other, so neither can finish loading"},
        {"require('missing') require('missing') from_missing()", "script.lua:2: Cannot read the script file '"},
        {"require('broken_helper') require('broken_helper')", "broken_helper.lua:1: "},
        {"require('bad_helper')",                  "bad_helper.lua:1: There is no command 'gyro.helper'"},
        {"require('bad_helper') require('bad_helper')", "bad_helper.lua:1: There is no command 'gyro.helper'"},
        {"require('broken_helper')",               "broken_helper.lua:1: "},
    };

    for (const std::pair<const std::string, std::string>& mistake : mistakes) {
        SimResult result = run_sim("mistakes", {{"script.lua", "local x, y, f, name = 1, 2, print, 'a'\n" + mistake.first + "\n"},
                                                {"bad_helper.lua", "cmd('gyro.helper')"}, {"broken_helper.lua", "end"},
                                                {"own_helper.lua", "require('own_helper')"}, {"loop_1_helper.lua", "require('loop_2_helper')"},
                                                {"loop_2_helper.lua", "require('loop_3_helper')"}, {"loop_3_helper.lua", "x = 1\nrequire('loop_1_helper')"}});
        EXPECT_TRUE(contains(result.error, "[LUA SCRIPTS] Script problems: 1 error(s)")) << mistake.first << "\n" << result.error;
        EXPECT_TRUE(contains(result.error, mistake.second)) << mistake.first << "\n" << result.error;
        EXPECT_FALSE(contains(result.console, "Starting run")) << mistake.first;
    }
}

TEST(LuaScripts, EveryMistakeInEveryScriptIsReportedTogether) {
    SimResult result = run_sim("all_mistakes", {{"first.lua", "cmd('a.b')\n\ncmd('gyro.set_noise')\n"}, {"second.lua", "if then\n"}});

    EXPECT_TRUE(contains(result.error, "3 error(s)")) << result.error;
    EXPECT_TRUE(contains(result.error, "first.lua:1: ")) << result.error;
    EXPECT_TRUE(contains(result.error, "first.lua:3: ")) << result.error;
    EXPECT_TRUE(contains(result.error, "second.lua:1: ")) << result.error;
}

TEST(LuaScripts, MistakesThatDoNotFitInTheReportAreCounted) {
    std::string script;
    for (int i = 1; i <= 70; i++) { script += std::format("require('missing_{}')\n", i); }

    SimResult result = run_sim("many_mistakes", {{"script.lua", script}});
    EXPECT_TRUE(contains(result.error, "70 error(s):  (showing first 64)")) << result.error;
}

TEST(LuaScripts, FilesPerScriptAreLimited) {
    std::map<std::string, std::string> scripts;
    std::string script;

    for (std::size_t i = 1; i <= SimConfig::max_files_per_script; i++) {
        script += std::format("require('file_helper_{}')\n", i);
        scripts[std::format("file_helper_{}.lua", i)] = "cmd('gyro.reset')\n";
    }

    scripts["script.lua"] = script;
    SimResult result = run_sim("file_limit", scripts);
    EXPECT_EQ(result.error, "") << result.console;
    EXPECT_EQ(sent_commands(result.file()).size(), SimConfig::max_files_per_script);

    scripts["script.lua"] = script + "require('one_more_helper')\ncmd('a.b')\n";
    scripts["one_more_helper.lua"] = "";
    result = run_sim("file_limit", scripts);
    EXPECT_TRUE(contains(result.error, "2 error(s)")) << result.error;
    EXPECT_TRUE(contains(result.error, std::format("script.lua:{}: Files loaded by script 'script.lua' exceeds SimConfig::max_files_per_script",
                                                   SimConfig::max_files_per_script + 1))) << result.error;
    EXPECT_TRUE(contains(result.error, "There is no command 'a.b'")) << result.error;
}

TEST(LuaScripts, RequireGivesLuasOwnLibraries) {
    SimResult result = run_sim("libraries", {{"script.lua",
        "for _, library in ipairs({ require('math'), require('string'), require('table'), require('utf8'), require('coroutine') }) do\n"
        "    assert(type(library) == 'table')\nend\n"
        "assert(require('math') == math and math.floor(1.5) == 1)\n"}});
    EXPECT_EQ(result.error, "") << result.console;

    result = run_sim("libraries", {{"script.lua", "require('utf8')\n"}, {"utf8.lua", ""}});
    EXPECT_TRUE(contains(result.error, "script.lua:1: require(\"utf8\") gives Lua's own library, not utf8.lua. Give the file another name")) << result.error;
}

// The check must not refuse any of Lua's functions, and each of them must be there while running
TEST(LuaScripts, LuasOwnFunctionsCanBeUsed) {
    std::map<std::string, std::string> functions = {
        {"",           "assert collectgarbage error getmetatable ipairs next pairs pcall print rawequal rawget rawlen rawset select "
                       "setmetatable tonumber tostring type warn"},
        {"math.",      "abs acos asin atan ceil cos deg exp floor fmod log max min modf rad sin sqrt tan tointeger type ult"},
        {"string.",    "byte char dump find format gmatch gsub len lower match pack packsize rep reverse sub unpack upper"},
        {"table.",     "concat insert move pack remove sort unpack"},
        {"utf8.",      "char codepoint codes len offset"},
        {"coroutine.", "close create isyieldable resume running status wrap yield"}};

    std::string script = "local function try(call)\n"
                         "    local _, message = coroutine.resume(coroutine.create(call))\n"
                         "    assert(tostring(message):find('call a nil value') == nil, message)\n"
                         "end\n"
                         "assert(math.pi > 3 and math.huge > 1 and math.maxinteger > 1 and math.mininteger < 1 and #utf8.charpattern > 1)\n";

    for (const std::pair<const std::string, std::string>& library : functions) {
        std::istringstream names(library.second);
        for (std::string name; names >> name;) { script += "try(function() " + library.first + name + "() end)\n"; }
    }

    SimResult result = run_sim("lua_functions", {{"script.lua", script}});
    EXPECT_EQ(result.error, "") << result.console;
}

// Different ways to write normal Lua, which the check must not refuse. Each script checks its own results
TEST(LuaScripts, OrdinaryScriptsWork) {
    SimResult result = run_sim("ordinary", {
        {"methods.lua", R"(
            Queue = {}
            Queue.__index = Queue
            function Queue.new() return setmetatable({ items = {} }, Queue) end
            function Queue:push(item) self.items[#self.items + 1] = item return self:size() end
            function Queue:size() return #self.items end
            local queue = Queue.new()
            assert(queue:push('a') == 1 and queue:push('b') == 2)
        )"},
        {"inheritance.lua", R"(
            local Sensor = {}
            Sensor.__index = Sensor
            function Sensor.new(name) return setmetatable({ name = name }, Sensor) end
            function Sensor:describe() return self.name:upper() end
            local Gyro = setmetatable({}, { __index = Sensor })
            Gyro.__index = Gyro
            function Gyro.new(name) return setmetatable(Sensor.new(name), Gyro) end
            assert(Gyro.new('gyro'):describe() == 'GYRO')
        )"},
        {"operators.lua", R"(
            local meta = {}
            meta.__add = function(a, b) return a.x + b.x end
            meta.__call = function(self, y) return self.x + y end
            meta.__tostring = function() return 'point' end
            local point = setmetatable({ x = 1 }, meta)
            assert(point + point == 2 and point(4) == 5 and tostring(point) == 'point')
            assert(7 // 2 == 3 and 7 % 3 == 1 and 1 << 4 == 16 and 5 & 3 | 8 ~ 1 == 9 and ~0 == -1 and -2 ^ 2 == -4 and 1 ~= 2)
        )"},
        {"functions.lua", R"(
            local is_odd
            local function is_even(n) if n == 0 then return true end return is_odd(n - 1) end
            function is_odd(n) if n == 0 then return false end return is_even(n - 1) end
            local function apply(f, ...) return f(...) end
            local function counter() local count = 0 return function() count = count + 1 return count end end
            local count = counter()
            count()
            a, b = function() return 1 end, function() return 2 end
            local function setup() late = function() return 5 end end
            setup()
            assert(is_even(10) and apply(math.max, 1, 5, 3) == 5 and count() == 2 and a() + b() == 3 and late() == 5)
            assert(select('#', 1, nil, 3) == 3 and (function(...) return #{...} end)(1, 2) == 2)
        )"},
        {"loops.lua", R"(
            local sum = 0
            for i = 1, 10 do
                if i % 2 == 0 then goto continue end
                sum = sum + i
                ::continue::
            end
            for i = 3, 1, -1 do sum = sum + i end
            while true do sum = sum + 1 if sum > 35 then break end end
            repeat local done = sum == 36 until done
            for name, value in pairs({ x = 1 }) do assert(name == 'x' and value == 1) end
            assert(sum == 36)
        )"},
        {"text.lua", R"(
            local parts = {}
            for part in string.gmatch('a,b,c', '[^,]+') do parts[#parts + 1] = part:upper() end
            assert(table.concat(parts, ';') == 'A;B;C' and ('x'):rep(3) == 'xxx' and string.format('%5.2f', 1.234) == ' 1.23')
            function string.starts(text, start) return text:sub(1, #start) == start end
            function string:shout() return self:upper() .. '!' end
            assert(string.starts('hello', 'he') and ('a'):shout() == 'A!')
        )"},
        {"tables.lua", R"(
            local list = { 5, 2, 8, n = 3, [10] = 'ten' }
            table.sort(list, function(a, b) return a > b end)
            local handlers = { start = function() return 1 end, ['stop'] = function() return 2 end, [3] = function() return 3 end }
            assert(list[1] == 8 and handlers.start() + handlers['stop']() + handlers[3]() == 6)
            local nested = { a = { b = { c = function() return 4 end } } }
            assert(nested.a.b.c() == 4 and table.pack(table.unpack(list, 1, 3)).n == 3)
        )"},
        {"errors.lua", R"(
            local ok, problem = pcall(function() error({ code = 5 }) end)
            assert(ok == false and problem.code == 5)
            local worked, text = pcall(error, 'plain', 0)
            assert(worked == false and text == 'plain')
            do local file <close> = setmetatable({}, { __close = function() end }) local limit <const> = 5 assert(limit == 5) end
        )"},
        {"coroutines.lua", R"(
            local next_value = coroutine.wrap(function() for i = 1, 3 do coroutine.yield(i) end end)
            assert(next_value() + next_value() + next_value() == 6)
        )"},
        {"names.lua", R"(
            config = config or {}
            config.wait, config.debug, config.cmd = 3, true, 'x'
            local time, os = 5, { time = function() return 9 end }
            assert(os.time() == 9 and config.wait == 3 and time == 5)
            if load then load('x = 1')() end
            local radio = { wait = 1 }
            function radio.end_sim(reason) return reason end
            function radio:cmd(name) return self.end_sim(name) end
            assert(radio:cmd('hello') == 'hello')
        )"},
        {"state_machine.lua", R"(
            local state, visited = 'detumble', {}
            local states = {}
            function states.detumble() return 'point' end
            function states.point() wait(0.2) return 'finished' end
            while state ~= 'finished' do
                visited[#visited + 1] = state
                state = states[state]()
            end
            assert(table.concat(visited, ' ') == 'detumble point')
        )"},
        {"timeline.lua", R"(
            local timeline = {
                { delay = 0.2, run = function() return cmd('gyro.set_noise', 2) end },
                { delay = 0.2, run = function() return cmd('gyro.set_bias', { 1, 2, 3.5 }) end },
            }
            for _, step in ipairs(timeline) do
                wait(step.delay)
                assert(step.run() == true)
            end
        )"},
        {"wait_until.lua", R"(
            local function wait_until(condition, timeout_sec)
                local waited_sec = 0
                while not condition() do
                    if waited_sec >= timeout_sec then return false end
                    wait(0.2)
                    waited_sec = waited_sec + 0.2
                end
                return true
            end
            assert(wait_until(function() return get_tlm('gyro.angle_deg') >= 20 end, 1.5))
            local total = 0
            for _, value in ipairs(get_tlm('gyro.bias')) do total = total + math.abs(value) end
            if total > 100 then end_sim('AfterCycle', 'ViolatedConstraint', 'bias is ' .. total) end
        )"}});

    EXPECT_EQ(result.error, "") << result.console;
}

// Valid Lua that a check could take for a mistake. The script has to get to its last line
TEST(LuaScripts, UnusualScriptsWork) {
    SimResult result = run_sim("unusual", {{"script.lua",
        "local step = { time = 5; cmd = 'gyro.reset', wait = 1, require = 'x', end_sim = 2; get_tlm = 3 }\n"
        "assert(step.cmd == 'gyro.reset' and step.wait + step.end_sim + step.get_tlm == 6)\n"
        "local first, second <const>\n"
        "(function() first = 1 end)()\n"
        "assert(first == 1)\n"
        "assert(cmd('gyro.set_noise', '10' + 1))\n"
        "wait('0' * 2)\n"
        "string['double'] = function(text) return text .. text end\n"
        "assert(string.double('a') == 'aa')\n"
        "local function lazy() return require('lazy_helper') end\n"
        "assert(lazy().value() == 5 and lazy().again() == lazy())\n"
        "local radio = {}\n"
        "function radio.require(name) return name end\n"
        "function radio:wait(...) return ... end\n"
        "assert(radio.require('missing') == 'missing' and radio:wait(-1, 2) == -1)\n"
        "local function one() return 1.5 end\n"
        "local function relay(...) return cmd('gyro.set_noise', ...) end\n"
        "assert(relay(1) and cmd('gyro.set_noise', one{}) and cmd('gyro.set_noise', one'x') and cmd('gyro.reset', table.unpack({})))\n"
        "assert(cmd('gyro.set_bias', table.unpack({{1, 2, 3.5}})))\n"
        "assert(cmd_sim_time(0, 'gyro.reset') == true and cmd_sim_time(-1, 'gyro.set_enabled', false) == false)\n"
        "function string.trim(text) return (text:gsub('%s', '')) end\n"
        "math.double = function(x) return 2 * x end\n"
        "assert(string.trim(' a ') == 'a' and math.double(2) == 4 and ('ab'):rep(2) == 'abab')\n"
        "local sort <const>, later = table.sort\n"
        "if later then later() end\n"
        "if missing then missing.go() end\n"
        "local function find(list) for i, value in ipairs(list) do if value == 2 then return 'found', i end end return end\n"
        "assert(find({1, 2}) == 'found' and find({}) == nil)\n"
        "local handlers = { go = function() local a, b = 1, 2 return a + b end, stop = function() return end }\n"
        "assert(handlers.go() == 3)\n"
        "local count = 0\n"
        "repeat count = count + 1 if count == 2 then goto skip end wait(0.2) ::skip:: until count == 3\n"
        "print()\n"
        "if count == 4 then return 'repeat' elseif count == 5 then return 'done'; end\n"
        "if count == 6 then return 1 <= 2 and 'done' elseif count == 7 then return ({ 'repeat'; 2 })[1] end\n"
        "end_sim('AfterCycle', nil, 'got to the end')\n"
        "return 'done';\n"},
        {"lazy_helper.lua", "local lazy = {}\nfunction lazy.value() return 5 end\nfunction lazy.again() return require('lazy_helper') end\nreturn lazy\n"}});

    ASSERT_EQ(result.error, "") << result.console;
    EXPECT_EQ(read_sim_attribute(result.file(), "stop_message"), "got to the end");
    EXPECT_EQ(read_sim_attribute(result.file(), "stop_reason"), "Not Specified");
}

// Nothing here is a mistake, although a simpler check could think so
TEST(LuaScripts, CheckOnlyLooksAtRealCommands) {
    SimResult result = run_sim("not_mistakes", {{"script.lua",
        "-- cmd('a.b')\n"
        "--[[ cmd('a.b')\n cmd('a.b') ]] --[==[ ]] cmd('a.b') ]==]\n"
        "local text = \"cmd('a.b') \\\" cmd('a.b')\" .. [[ cmd('a.b') ]] .. [=[ ]] cmd('a.b') ]=] .. 'it\\'s cmd'\n"
        "local radio = { cmd = 'a.b', log = {}, get_tlm = 5 }\n"
        "function radio.cmd(name) return name end\n"
        "function radio:cmd_sim_time(name) return name end\n"
        "radio.cmd('a.b') radio:cmd_sim_time('a.b')\n"
        "local function none() end\n"
        "local function values() return 2, {0, 0, 1}, true end\n"
        "cmd('gyro.reset', none())\n"
        "cmd('gyro.set_mixed', values())\n"
        "cmd('gyro.set_noise', #{1, 2} + 0x1p-1 + 3e-2 + math.max(1, 2))\n"
        "cmd('gyro.set_noise', ({1, 2, 3})[2])\n"
        "cmd('gyro.set_noise', (function() local a, b = 1, 2 return a end)())\n"
        "cmd('gyro.set_noise', -(2 ^ 2) + 5, nil == 1 and 2 or nil)\n"}});

    EXPECT_TRUE(contains(result.error, "1 error(s)")) << result.error;
    EXPECT_TRUE(contains(result.error, "script.lua:16: gyro.set_noise(double) takes 1 argument(s), got 2")) << result.error;
}

TEST(LuaScripts, LastLineSaysWhatHappensNext) {
    std::string folder = std::string(PROJECT_SOURCE_DIR) + "/build/test_output/lua_scripts/endings";
    std::string path   = folder + "/ending.lua";
    std::string error  = ": The last line of a script must be return \"repeat\" (start over on the next step) or return \"done\"";

    std::map<std::string, std::string> scripts = {
        {"return \"done\"",                                  ""},
        {"x = 1\nreturn 'repeat'  -- again\r\n\n-- the end\n", ""},
        {"if x then return 'done' end\nreturn 'repeat'\n",   ""},
        {"return 'done';\n",                                 ""},
        {"return 'repeat' ; -- again\n",                     ""},
        {"x = 'done';\n",                                    "ending.lua:1" + error},
        {"return 'done'\n--[[ a longer\ncomment ]]--\n",      ""},
        {"",                                                 "ending.lua:1" + error},
        {"x = 1\n\n",                                        "ending.lua:1" + error},
        {"x = 1\nreturn\n",                                  "ending.lua:2" + error},
        {"x = 1\nreturn 'again'\n",                          "ending.lua:2" + error},
        {"if x then\nreturn 'done'\nend\n",                  "ending.lua:3" + error},
        {"x = 1\n--[[\nreturn 'done'\n--]]\n",               "ending.lua:1" + error},
        {"return 'done' .. ''\n",                            "ending.lua:1" + error},
    };

    std::unique_ptr<CommandRegistry> command_registry = std::make_unique<CommandRegistry>();
    std::unique_ptr<IoRegistry> io_registry           = std::make_unique<IoRegistry>();
    std::filesystem::create_directories(folder);

    for (const std::pair<const std::string, std::string>& script : scripts) {
        std::ofstream(path, std::ios::binary) << script.first;

        ErrorReport report;
        LuaScript(path).check(*command_registry, *io_registry, report);

        std::string message;
        try { report.throw_if_errors("Problems:"); } catch (const std::exception& exception) { message = exception.what(); }

        EXPECT_EQ(message.empty(), script.second.empty()) << script.first << "\n" << message;
        EXPECT_TRUE(contains(message, script.second)) << script.first << "\n" << message;
    }
}

// ---- Problems while running ----

TEST(LuaScripts, ProblemsWhileRunningFailTheRun) {
    std::map<std::string, std::string> problems = {
        {"error('the gyro did not reset')",       "script: script.lua:3: the gyro did not reset"},
        {"local t = nil + 1",                     "script: script.lua:3: attempt to perform arithmetic on a nil value"},
        {"assert(false, 'plain')",                "script: script.lua:3: plain"},
        {"error({})",                             "script: error() was called with a table instead of a message"},
        {"require('waiting_helper')",             "script: waiting_helper.lua:1: The script cannot wait inside a function that Lua calls"},
        {"cmd('gyro.set_noise', x / 0)",          "script.lua:3: [COMMANDS] gyro.set_noise(double): Argument 1 must be double, got inf"},
        {"cmd('gyro.set_noise', nothing)",        "script.lua:3: Argument 1 of 'gyro.set_noise' is a nil, not a number"},
        {"cmd('gyro.set_noise', (print))",        "script.lua:3: Argument 1 of 'gyro.set_noise' is a function, not a number"},
        {"_G.math.random()",                      "script.lua:3: attempt to call a nil value (field 'random')"},
        {"_G.math.randomseed(1)",                 "script.lua:3: attempt to call a nil value (field 'randomseed')"},
        {"cmd('gyro.reset', math.abs(1))",        "script.lua:3: gyro.reset() takes 0 argument(s), got 1"},
        {"cmd('gyro.fail')",                      "script.lua:3: [COMMANDS] Command 'gyro.fail' failed: sensor is off"},
        {"cmd_sim_time(0.6, 'gyro.fail')",        "script.lua:3: [COMMANDS] Command 'gyro.fail' failed: sensor is off"},
        {"cmd_sim_time(x / 0, 'gyro.reset')",     "is not a time in seconds"},
        {"cmd_sim_time(nothing, 'gyro.reset')",   "script.lua:3: bad argument #1 to 'cmd_sim_time' (number expected, got nil)"},
        {"_G['get_tlm']('gyro.nois')",            "script.lua:3: There is no telemetry point 'gyro.nois' (telemetry of 'gyro': noise, drawn, angle_deg"},
        {"if get_tlm('gyro.bias') > 1 then end",  "script.lua:3: attempt to compare number with table"},
        {"if x == 1 then return nothing end",     "script: script.lua: The script can only return \"repeat\" or \"done\""},
        {"if x == 1 then return 'Do' .. x end",   "script: script.lua: The script can only return \"repeat\" or \"done\""},
        {"_G.cmd_sim_time(100)",                  "script.lua:3: bad argument #2 to 'cmd_sim_time' (string expected, got no value)"},
        {"_G.cmd_sim_time('gyro.reset')",         "script.lua:3: bad argument #1 to 'cmd_sim_time' (number expected, got string)"},
        {"_G.wait()",                             "script.lua:3: bad argument #1 to 'wait' (number expected, got no value)"},
        {"wait(-x)",                              "script.lua:3: wait() cannot wait -1.0 seconds"},
        {"_G.wait(1, 'gyro.reset')",              "script.lua:3: wait() only takes a number of seconds"},
        {"wait({x})",                             "script.lua:3: bad argument #1 to 'wait' (number expected, got table)"},
        {"wait(x / 0)",                           "script.lua:3: inf is not a time in seconds"},
        {"wait(0 / (x - 1))",                     "nan is not a time in seconds"},
        {"wait(x * 1e12)",                        "is not a time in seconds"},
        {"table.sort({1, 2}, function() cmd_sim_time(9, 'gyro.reset') end)", "The script cannot wait inside a function that Lua calls"},
        {"cmd('gyro.set_bias', {x, x})",          "Argument 1 must be vector<double, 3>, got a list of 2 numbers"},
        {"_G.end_sim('AfterCycle', nil, {})",     "script.lua:3: bad argument #3 to 'end_sim' (string expected, got table)"},
        {"_G.end_sim()",                          "script.lua:3: bad argument #1 to 'end_sim' (string expected, got no value)"},
        {"_G.end_sim('NoStop')",                  "script.lua:3: end_sim() has no stop type 'NoStop' (choose from: AfterApp AfterCycle)"},
        {"_G.end_sim('AfterCycle', 'Done')",      "script.lua:3: end_sim() has no stop reason 'Done' (choose from: ReachedConfiguredStopTime"},
        {"while true do end",                     "script.lua:3: The script ran 10000000 instructions without waiting"},
        {"coroutine.wrap(function() while true do end end)()", "The script ran 10000000 instructions without waiting"},
        {"while true do pcall(function() while true do end end) end", "The script ran 10000000 instructions without waiting"},
        {"coroutine.wrap(function() wait(1) end)()", "script.lua:3: A coroutine made by the script cannot wait"},
        {"coroutine.wrap(function() cmd_sim_time(9, 'gyro.reset') end)()", "script.lua:3: A coroutine made by the script cannot wait"},
        {"coroutine.resume(coroutine.create(function() while true do end end))", "The script ran 10000000 instructions without waiting"},
        {"end_sim('AfterCycle', 'LuaScriptFailure', 'never settled')", "Lua Script Failure in script: never settled"},
        {"end_sim('AfterCycle', 'LuaScriptFailure')", "Lua Script Failure in script: None Provided"},
        {"setmetatable({}, {['__gc'] = print})",  "script.lua:3: __gc is not available in scripts"},
        {"setmetatable(1, {})",                   "script.lua:3: bad argument #1 to 'setmetatable' (table expected, got number)"},
        {"_G.xpcall(print, print)",               "script.lua:3: attempt to call a nil value (field 'xpcall')"},
        {"_G['cmd']('a.b')",                      "script.lua:3: There is no command 'a.b'"},
    };

    for (const std::pair<const std::string, std::string>& problem : problems) {
        SimResult result = run_sim("problems", {{"script.lua", "local x = 1\ncmd_sim_time(0.4, 'gyro.set_noise', 1)\n" + problem.first + "\n"},
                                                {"waiting_helper.lua", "wait(1)"}});

        EXPECT_TRUE(contains(result.error, problem.second)) << problem.first << "\n" << result.error;

        EXPECT_TRUE(contains(result.error, "1 of 1 run(s) failed. First failure: Run #1 failed: Lua Script Failure in script: "))
            << problem.first << "\n" << result.error;
        EXPECT_EQ(sent_commands(result.file())[0], "0.4 gyro.set_noise") << problem.first;
    }
}

TEST(LuaScripts, EndSimStopsTheRunWithoutFailingIt) {
    SimResult result = run_sim("end_sim", {
        {"script.lua", "while get_tlm('gyro.angle_deg') < 20 do wait(0) end\n"
                       "end_sim('AfterCycle', 'ReachedEndObjective', 'angle reached')\n"
                       "end_sim('AfterApp', 'HardwareFailure', 'too late')    -- the first one counts\n"
                       "cmd('gyro.reset')\nwait(0)\ncmd('imu.reset')\n"}}, 2);

    EXPECT_EQ(result.error, "") << result.console;

    for (int run = 1; run <= 2; run++) {
        EXPECT_EQ(read_sim_attribute(result.file(run), "stop_reason"), "Reached End Objective");
        EXPECT_EQ(read_sim_attribute(result.file(run), "stop_message"), "angle reached");
        EXPECT_EQ(sent_commands(result.file(run)), std::vector<std::string>({"0.4 gyro.reset"}));
        EXPECT_EQ(read_hdf5_dataset<double>(result.file(run), "/gyro/angle_deg").size(), 3u) << "AfterCycle finishes the step";
    }
}

TEST(LuaScripts, EndSimTakesEveryTypeAndReason) {
    SimResult after_app = run_sim("end_after_app", {{"script.lua", "wait(0.4)\nend_sim('AfterApp')\n"}});

    EXPECT_EQ(after_app.error, "") << after_app.console;
    EXPECT_EQ(read_sim_attribute(after_app.file(), "stop_reason"), "Not Specified");
    EXPECT_EQ(read_hdf5_dataset<double>(after_app.file(), "/gyro/angle_deg").size(), 2u) << "AfterApp skips the rest of the step";

    std::map<std::string, StopReason> reasons = {
        {"ReachedConfiguredStopTime", StopReason::ReachedConfiguredStopTime}, {"ReachedEndObjective", StopReason::ReachedEndObjective},
        {"AlgorithmFailure", StopReason::AlgorithmFailure},     {"SoftwareFailure", StopReason::SoftwareFailure},
        {"HardwareFailure", StopReason::HardwareFailure},       {"NumericalFailure", StopReason::NumericalFailure},
        {"ConvergenceFailure", StopReason::ConvergenceFailure}, {"ViolatedConstraint", StopReason::ViolatedConstraint},
        {"LuaScriptFailure", StopReason::LuaScriptFailure},     {"NotSpecified", StopReason::NotSpecified}};

    for (const std::pair<const std::string, StopReason>& reason : reasons) {
        SimResult result = run_sim("end_reasons", {{"script.lua", "end_sim('AfterCycle', '" + reason.first + "', 'done')\n"}});

        EXPECT_EQ(read_sim_attribute(result.file(), "stop_reason"), stop_reason_to_string(reason.second));
        EXPECT_EQ(result.error.empty(), reason.second != StopReason::LuaScriptFailure) << reason.first << "\n" << result.error;
    }
}

TEST(LuaScripts, FailedScriptEndsOnlyItsOwnRun) {
    SimResult result = run_sim("one_bad_run", {{"script.lua",
        "cmd_sim_time(0.4, 'gyro.set_drawn', 0.5)\nwait(0.4)\n"
        "RUNS = (RUNS or 0) + 1\nassert(RUNS == 1, 'runs share Lua globals')\nerror('stop here')\n"}}, 3);

    EXPECT_TRUE(contains(result.error, "3 of 3 run(s) failed")) << result.error;
    EXPECT_FALSE(contains(result.console, "runs share Lua globals")) << result.console;

    for (int run = 1; run <= 3; run++) {
        EXPECT_EQ(read_hdf5_dataset<double>(result.file(run), "/gyro/drawn").size(), 5u) << "the step it failed in is still logged";

        EXPECT_EQ(read_sim_attribute(result.file(run), "stop_reason"), "Lua Script Failure");
    }
}

TEST(LuaScripts, RemovedFunctionsAreNotThere) {
    SimResult result = run_sim("removed", {{"script.lua",
        "for _, name in ipairs({'os', 'io', 'debug', 'load', 'loadfile', 'dofile', 'package', 'xpcall'}) do assert(_G[name] == nil, name) end\n"}});

    EXPECT_EQ(result.error, "") << result.console;
}

TEST(LuaScripts, PrintKeepsItsTextWhenAValueAlsoPrints) {
    SimResult result = run_sim("print", {{"script.lua",
        "value = setmetatable({}, {__tostring = function() print('inside') return 'value' end})\nprint('before', value, 'after', 1.5, nil)\n"}});

    EXPECT_EQ(result.error, "") << result.console;
    EXPECT_TRUE(contains(result.console, "[script] Run #1 at 0 sec: inside\n")) << result.console;
    EXPECT_TRUE(contains(result.console, "[script] Run #1 at 0 sec: before\tvalue\tafter\t1.5\tnil\n")) << result.console;
}

// Lua normally picks a new order every time it starts. This one only changes with the Lua version
TEST(LuaScripts, PairsAlwaysHasTheSameOrder) {
    SimResult result = run_sim("pairs", {{"script.lua",
        "local t, order = {}, ''\n"
        "for name in ('gyro imu star_tracker filter wheel thruster battery antenna'):gmatch('%S+') do t[name] = true end\n"
        "for name in pairs(t) do order = order .. ' ' .. name end\n"
        "print('order:' .. order)\n"}});

    EXPECT_EQ(result.error, "") << result.console;
    EXPECT_TRUE(contains(result.console, "order: filter thruster wheel antenna gyro battery star_tracker imu\n")) << result.console;
}

// A loop that waits can run for the whole sim, and so can a coroutine that is resumed every step
TEST(LuaScripts, LongScriptsThatWaitAreFine) {
    SimResult result = run_sim("long", {{"script.lua",
        "local busy = coroutine.wrap(function() while true do for i = 1, 1e6 do end coroutine.yield() end end)\n"
        "while true do for i = 1, 1e6 do end busy() cmd('gyro.reset') wait(0.2) end\n"}});

    EXPECT_EQ(result.error, "") << result.console;
    EXPECT_EQ(sent_commands(result.file()).size(), 11u);
}

}
