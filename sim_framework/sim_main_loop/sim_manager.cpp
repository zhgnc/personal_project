#include "sim_manager.hpp"

#include "../lua_scripts/lua_script_app.hpp"
#include "../utilities/describe_exception.hpp"

SimManager::SimManager(const std::string& path_to_sim_config, const AppClassList& available_apps) {
    YAML::Node config = load_yaml_file(path_to_sim_config);

    start_time_sec       = get_yaml_value<double>(config, "sim_start_time_sec");
    stop_time_sec        = get_yaml_value<double>(config, "sim_stop_time_sec");
    sim_rate_hz          = get_yaml_value<double>(config, "simulation_rate_hz");
    num_mc_runs          = get_yaml_value<size_t>(config, "number_of_monte_carlo_runs");
    num_threads          = get_yaml_value<size_t>(config, "number_of_threads");
    init_seed            = get_yaml_value<uint64_t>(config, "initial_random_seed");
    
    print_hdf5_file_tree   = get_yaml_value<bool>(config, "print_hdf5_file_format");
    print_file_attributes  = get_yaml_value<bool>(config, "print_hdf5_attributes_in_file_format");
    print_app_io           = get_yaml_value<bool>(config, "print_app_io");
    print_app_cmds         = get_yaml_value<bool>(config, "print_app_cmds");
    sim_stats_report_level = static_cast<uint8_t>(get_yaml_value<int>(config, "sim_stats_report_level"));

    base_logging_file_name = get_yaml_value<std::string>(config, "base_logging_file_name");
    output_directory       = get_yaml_value<std::string>(config, "logging_file_save_directory");

    app_count                = 0;
    disabled_app_count       = 0;
    io_connection_spec_count = 0;

    completed_run_count        = 0;
    reached_stop_time_count    = 0;
    early_stop_report_count    = 0;
    failed_run_report_count    = 0;
    failed_run_count           = 0;
    num_threads_used           = 0;
    total_sim_time_sec         = 0.0;
    total_run_wall_clock_sec   = 0.0;
    parallel_wall_clock_sec    = 0.0;
    sim_to_real_time_ratio_sum = 0.0;
    fastest_run_wall_clock_sec = std::numeric_limits<double>::max();
    slowest_run_wall_clock_sec = 0.0;
    fastest_run_number         = 0;
    slowest_run_number         = 0;

    bool too_many_threads = num_threads > SimConfig::max_thread_number;

    if (too_many_threads == true) {
        throw std::runtime_error(SimConfig::capacity_message("[SimManager] `number_of_threads`",
                                                             "max_thread_number", SimConfig::max_thread_number));
    }

    // Called here rather than in run() because a broken manifest stops the 
    // program as soon as SimManager is created rather than later
    build_apps_from_manifest(config, available_apps);
}

void SimManager::run() {
    sort_apps_by_priority();
    load_app_config_files();
    validate_apps();
    run_monte_carlo_batch();
    display_run_summary();
    report_failed_runs();
}

// Creates thread pool and runs all MC simulations
void SimManager::run_monte_carlo_batch() {
    std::array<std::jthread, SimConfig::max_thread_number> thread_pool;

    std::size_t max_cpu_threads = std::thread::hardware_concurrency();
    max_cpu_threads             = std::max({max_cpu_threads, std::size_t{1}}); // Protects against `hardware_concurrency()` returning 0
    num_threads_used            = std::min({num_threads, max_cpu_threads});    // Protects against user inputting more threads than possible

    current_run_number = 1; // SimManager configured to use 1 based indexing for run numbers

    std::chrono::high_resolution_clock::time_point parallel_start_time = std::chrono::high_resolution_clock::now();

    for (std::size_t i = 0; i < num_threads_used; i++) {
        thread_pool[i] = std::jthread(&SimManager::thread_job, this);
    }

    for (std::size_t i = 0; i < num_threads_used; i++) {
        thread_pool[i].join();
    }

    std::chrono::duration<double> parallel_elapsed_seconds = std::chrono::high_resolution_clock::now() - parallel_start_time;

    parallel_wall_clock_sec = parallel_elapsed_seconds.count();
}

void SimManager::build_apps_from_manifest(const YAML::Node& config, const AppClassList& available_apps) {
    std::string manifest_path = get_yaml_value<std::string>(config, "app_manifest");

    AppManifestParser manifest_parser(manifest_path);
    AppManifest app_manifest = manifest_parser.parse();

    add_manifest_apps(app_manifest, available_apps, manifest_path);
}

// Disabled apps are remembered so a connection to one can say so
void SimManager::add_manifest_apps(const AppManifest& app_manifest, const AppClassList& available_apps, const std::string& manifest_path) {
    ErrorReport manifest_report;

    for (std::size_t i = 0; i < app_manifest.count; i++) {
        const AppManifestEntry& entry = app_manifest.entries[i];

        if (entry.enabled == false) {
            disabled_app_names[disabled_app_count] = entry.instance_name;
            disabled_app_count++;
            continue;
        }

        const AppClassFactory* factory = available_apps.get_app_class_factory(entry.class_name);

        bool class_is_not_listed = factory == nullptr;

        if (class_is_not_listed == true) {
            manifest_report.record_error("App '" + entry.instance_name + "' uses class '" + entry.class_name +
                                         "', which is not in this project's AppClassList (available classes: " +
                                         available_apps.list_class_names() + ")");
            continue;
        }

        app_prototypes[app_count] = factory->build_prototype(entry);
        app_count++;
    }

    manifest_report.throw_if_errors("[APP MANIFEST] App manifest (" + manifest_path + "):");
}

// SimSingleRun expects the apps to be in the priority order when received in the config struct
void SimManager::sort_apps_by_priority() {
    std::cout << "[SimManager] Configuring Simulation\n";
    std::sort(app_prototypes.begin(), app_prototypes.begin() + app_count, SimManager::compare_by_priority);

    display_sorted_app_info();
};

// `<` sorts the apps to execute in ascending order (lower numbers run earlier)
bool SimManager::compare_by_priority(const SimAppPrototype& app_A, const SimAppPrototype& app_B) {
  return app_A.prototype->priority() < app_B.prototype->priority();
};

void SimManager::display_sorted_app_info() {
  std::cout << "[SimManager] Sorted Application List\n";

  for (std::size_t i = 0; i < app_count; i++) {
    std::cout << "App Name: " << app_prototypes[i].prototype->name()
              << " | Priority: " << app_prototypes[i].prototype->priority()
              << " | Time Step (s): " << 1.0 / app_prototypes[i].tlm.execution_rate_hz << '\n';
  }

  std::cout << "\n";
}

// Reads each app's connections and checks its config once, before the threads start
void SimManager::load_app_config_files() {
    ErrorReport disabled_app_report;

    for (std::size_t i = 0; i < app_count; i++) {
        SimAppBase& app      = *app_prototypes[i].prototype;
        bool app_is_a_script = dynamic_cast<const LuaScriptApp*>(&app) != nullptr;

        if (app_is_a_script == true) { // The only app without a config file
            continue;
        }

        ConnectionYamlParser parser(app.name(), app.config_file());
        AppConnections app_connections = parser.parse_input_mapping();

        add_app_connections(app_connections, disabled_app_report);

        AppRunner(app, app_prototypes[i].tlm.execution_rate_hz).check_config();
    }

    disabled_app_report.throw_if_errors("[APP MANIFEST] Connections to disabled apps:");
}

// A connection to a disabled app is reported here because the registry would
// only say the app does not exist
void SimManager::add_app_connections(const AppConnections& app_connections, ErrorReport& disabled_app_report) {
    for (std::size_t i = 0; i < app_connections.count; i++) {
        const IoConfigSpec& spec = app_connections.specs[i];

        if (app_is_disabled(spec.from_app_name) == true) {
            disabled_app_report.record_error(spec.config_file_name + ": " + spec.destination_app + "." +
                                             spec.input_port_name + ": Source app '" + spec.from_app_name +
                                             "' is disabled in the app manifest (enabled: false)");
            continue;
        }

        bool connection_storage_is_full = io_connection_spec_count >= SimConfig::max_connection_number;

        if (connection_storage_is_full == true) {
            throw std::runtime_error(SimConfig::capacity_message("[SimManager] Input connections across all apps",
                                                                 "max_connection_number", SimConfig::max_connection_number));
        }

        io_connection_specs[io_connection_spec_count] = spec;
        io_connection_spec_count++;
    }
}

bool SimManager::app_is_disabled(const std::string& app_name) const {
    for (std::size_t i = 0; i < disabled_app_count; i++) {
        if (disabled_app_names[i] == app_name) {
            return true;
        }
    }

    return false;
}

// Checks every app once on the prototypes before any thread starts, so a mistake
// stops the batch with one error instead of failing in every worker thread
void SimManager::validate_apps() {
    std::unique_ptr<IoRegistry> io_registry           = std::make_unique<IoRegistry>();
    std::unique_ptr<CommandRegistry> command_registry = std::make_unique<CommandRegistry>();

    validate_rates();
    validate_io(*io_registry);
    validate_commands(*command_registry);
    validate_scripts(*command_registry, *io_registry);
}

void SimManager::validate_rates() {
    for (std::size_t i = 0; i < app_count; i++) {
        const SimAppPrototype& app = app_prototypes[i];

        AppRunner(*app.prototype, app.tlm.execution_rate_hz).check_rates(sim_rate_hz, app.tlm);
    }
}

// Same steps as SimSingleRun::setup_io(), on a registry that is thrown away
void SimManager::validate_io(IoRegistry& io_registry) {
    for (std::size_t i = 0; i < app_count; i++) {
        SimAppBase& app = *app_prototypes[i].prototype;

        io_registry.add_app(app.name());

        IoDeclarations io(io_registry);
        app.declare_io(io); // User defined code
    }

    SimPort sim_port;
    sim_port.declare(io_registry);

    for (std::size_t i = 0; i < io_connection_spec_count; i++) {
        const IoConfigSpec& spec = io_connection_specs[i];

        io_registry.connect(spec.destination_app, spec.input_port_name, spec.from_app_name, spec.from_port_name, spec.config_file_name, spec.scaling_factor);
    }

    io_registry.resolve_and_validate();

    if (print_app_io == true) {
        std::cout << io_registry.io_report() << "\n";
    }
}

// Same steps as SimSingleRun::setup_commands(), on a registry that is thrown away
void SimManager::validate_commands(CommandRegistry& command_registry) {
    for (std::size_t i = 0; i < app_count; i++) {
        SimAppBase& app = *app_prototypes[i].prototype;

        command_registry.add_app(app.name());

        CommandDeclarations cmd(command_registry);
        app.declare_commands(cmd); // User defined code
    }

    command_registry.throw_if_errors();

    if (print_app_cmds == true) {
        std::cout << command_registry.command_report() << "\n";
    }
}

// Every command and telemetry point a script uses is checked now, not when the script gets to it
void SimManager::validate_scripts(const CommandRegistry& command_registry, const IoRegistry& io_registry) {
    ErrorReport script_report;

    for (std::size_t i = 0; i < app_count; i++) {
        const LuaScriptApp* script_app = dynamic_cast<const LuaScriptApp*>(app_prototypes[i].prototype.get());

        if (script_app != nullptr) {
            script_app->check_script(command_registry, io_registry, script_report);
        }
    }

    script_report.throw_if_errors("[LUA SCRIPTS] Script problems:");
}

// Worker function executed by each thread in the pool. Each worker claims 
// the next available Monte Carlo run, builds an independent SimSingleRun, 
// executes it, and then returns for another run until no work remains.
void SimManager::thread_job() {
    while (true) {
        std::size_t run_number = 0;

        { // Used to scope std::lock_guard
        std::lock_guard<std::mutex> lock(mutex);

        if (current_run_number > num_mc_runs ) {
            return;
        }

        run_number         = current_run_number;
        current_run_number = current_run_number + 1;

        } // mutex is automatically unlocked here because std::lock_guard goes out of scope

        // An exception that leaves a thread ends the whole program, so a failed run is
        // recorded here and the other runs carry on
        try {
            SimRunStats run_stats = execute_single_run(run_number);
            record_run_stats(run_stats);

            if (run_stats.stop_reason == StopReason::LuaScriptFailure) {
                record_failed_run(run_number, stop_reason_to_string(run_stats.stop_reason) + " in " + run_stats.stop_message);
            }
        } catch (...) {
            record_failed_run(run_number, describe_exception());
        }
    }
}

SimRunStats SimManager::execute_single_run(std::size_t run_number) {
    SimSingleRunConfig single_run_config;

    { // Used to scope std::lock_guard
    std::lock_guard<std::mutex> lock(mutex);

    single_run_config = build_single_run_config(run_number);
    }

    SimSingleRun single_run(std::move(single_run_config));

    return single_run.run();
}

void SimManager::record_failed_run(std::size_t run_number, const std::string& message) {
    std::lock_guard<std::mutex> lock(mutex);

    failed_run_count = failed_run_count + 1;

    if (failed_run_report_count < SimConfig::max_app_number) {
        failed_run_reports[failed_run_report_count] = "Run #" + std::to_string(run_number) + " failed: " + message;
        failed_run_report_count = failed_run_report_count + 1;
    }
}

void SimManager::record_run_stats(const SimRunStats& run_stats) {
    std::lock_guard<std::mutex> lock(mutex);

    completed_run_count        = completed_run_count        + 1;
    total_sim_time_sec         = total_sim_time_sec         + run_stats.sim_time_sec;
    total_run_wall_clock_sec   = total_run_wall_clock_sec   + run_stats.wall_clock_sec;
    sim_to_real_time_ratio_sum = sim_to_real_time_ratio_sum + run_stats.sim_to_real_time_ratio;

    if (run_stats.stop_type == StopType::NoStop) {
        reached_stop_time_count += 1;
    } else if (early_stop_report_count < SimConfig::max_app_number) {
        early_stop_reports[early_stop_report_count] = "Run #" + std::to_string(run_stats.run_number)
                                                    + " stopped early: " + stop_reason_to_string(run_stats.stop_reason)
                                                    + " (" + run_stats.stop_message + ")";
        early_stop_report_count = early_stop_report_count + 1;
    }

    if (run_stats.wall_clock_sec < fastest_run_wall_clock_sec) {
        fastest_run_wall_clock_sec = run_stats.wall_clock_sec;
        fastest_run_number         = run_stats.run_number;
    }

    if (run_stats.wall_clock_sec > slowest_run_wall_clock_sec) {
        slowest_run_wall_clock_sec = run_stats.wall_clock_sec;
        slowest_run_number         = run_stats.run_number;
    }
}

// Prints the end-of-batch summary at the configured `sim_stats_report_level`:
//      Level 1 prints the completion message only 
//      Level 2 adds performance stats
//      Level 3 or greater adds the run outcome breakdown and other details
void SimManager::display_run_summary() {
    if (completed_run_count < 1) {
        std::cout << "\n\n[SimManager] Simulation completed but no runs were completed!!!\n";
        return;
    }

    std::cout << "\n[SimManager] Simulation complete!!!\n";
    std::cout << "  |- Results save here: " << output_directory << "\n\n";

    if (sim_stats_report_level <= 1) {
        return;
    }

    double average_run_speed = sim_to_real_time_ratio_sum / completed_run_count;

    double time_saved_sec     = 0.0;
    double parallel_run_speed = 0.0;
    double parallel_speedup   = 0.0;

    if (num_threads == 1) {
        total_run_wall_clock_sec = parallel_wall_clock_sec;
    }

    if (parallel_wall_clock_sec > 0.0 && num_threads > 1) {
        parallel_run_speed = total_sim_time_sec       / parallel_wall_clock_sec;
        parallel_speedup   = total_run_wall_clock_sec / parallel_wall_clock_sec;
        time_saved_sec     = total_run_wall_clock_sec - parallel_wall_clock_sec;
    }

    std::cout << "[SimManager] Summary Info\n";
    std::cout << "  |- Monte Carlo runs completed:        "  << completed_run_count << " of " << num_mc_runs << "\n";
    std::cout << "  |- Total sim time for all runs:       "  << total_sim_time_sec << " sec\n";
    std::cout << "  |- Total wall clock time:             "  << total_run_wall_clock_sec << " sec\n";
    std::cout << "  |- Parallel wall clock time:          "  << parallel_wall_clock_sec << " sec\n";
    std::cout << "  |- Average individual run speed:      x" << average_run_speed << " faster than real time\n";
    std::cout << "  |- Parallel processing speed:         x" << parallel_run_speed << " faster than real time\n";
    std::cout << "  |- Time saved by parallelization:     "  << time_saved_sec << " sec (x" << parallel_speedup << " faster) on " << num_threads_used << " threads\n\n";

    if (sim_stats_report_level <= 2) {
        return;
    }

    if (completed_run_count > 0) {
        std::cout << "  |- Fastest run:                       #" << fastest_run_number << " (" << fastest_run_wall_clock_sec << " sec)\n";
        std::cout << "  |- Slowest run:                       #" << slowest_run_number << " (" << slowest_run_wall_clock_sec << " sec)\n";
    }

    std::size_t early_stopped_count = completed_run_count - reached_stop_time_count;

    std::cout << "  |- # Runs to reach config stop time:  " << reached_stop_time_count << "\n";
    std::cout << "  |- # Runs stopped early by an app:    " << early_stopped_count << "\n";

    for (std::size_t i = 0; i < early_stop_report_count; i++) {
        std::cout << "      |- " << early_stop_reports[i] << "\n";
    }

    if (early_stopped_count > early_stop_report_count) {
        std::cout << "      |- (only the first " << early_stop_report_count << " early-stop reports are stored)\n";
    }
}

// Printed at every report level. Throws so that a batch with a failed run never looks like a success
void SimManager::report_failed_runs() {
    if (failed_run_count == 0) {
        return;
    }

    std::cout << "\n[SimManager] " << failed_run_count << " of " << num_mc_runs << " run(s) FAILED\n";

    for (std::size_t i = 0; i < failed_run_report_count; i++) {
        std::cout << "  |- " << failed_run_reports[i] << "\n";
    }

    if (failed_run_count > failed_run_report_count) {
        std::cout << "  |- (only the first " << failed_run_report_count << " failed-run reports are stored)\n";
    }

    std::cout << std::flush;

    throw std::runtime_error("[SimManager] " + std::to_string(failed_run_count) + " of " + std::to_string(num_mc_runs) +
                             " run(s) failed. First failure: " + failed_run_reports[0]);
}

SimSingleRunConfig SimManager::build_single_run_config(std::size_t run_number) {
    SimSingleRunConfig run_config;
    
    run_config.start_time_sec         = start_time_sec;
    run_config.stop_time_sec          = stop_time_sec;
    run_config.sim_rate_hz            = sim_rate_hz;
    run_config.base_logging_file_name = base_logging_file_name;
    run_config.output_directory       = output_directory;
    run_config.run_number             = run_number;
    run_config.print_hdf5_file_tree   = print_hdf5_file_tree;
    run_config.print_file_attributes  = print_file_attributes;
    run_config.total_mc_runs          = num_mc_runs;
    run_config.initial_random_seed    = init_seed;

    run_config.app_count = app_count;

    for (std::size_t i = 0; i < app_count; i++) {
        run_config.apps[i]         = app_prototypes[i].create();
        run_config.tlm_settings[i] = app_prototypes[i].tlm;
    }

    run_config.io_connection_count = io_connection_spec_count;

    for (std::size_t i = 0; i < io_connection_spec_count; i++) {
        run_config.io_connections[i] = io_connection_specs[i];
    }

    return run_config;
}