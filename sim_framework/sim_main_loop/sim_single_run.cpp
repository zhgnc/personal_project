#include "sim_single_run.hpp"

#include <cmath>
#include <format>

#include "../lua_scripts/lua_script_app.hpp"

SimSingleRun::SimSingleRun(SimSingleRunConfig&& config_data) {
    print_hdf5_file_tree   = config_data.print_hdf5_file_tree;
    print_file_attributes  = config_data.print_file_attributes;
    output_directory       = config_data.output_directory;
    base_logging_file_name = config_data.base_logging_file_name;
    start_time_sec         = config_data.start_time_sec;
    stop_time_sec          = config_data.stop_time_sec;
    sim_rate_hz            = config_data.sim_rate_hz;
    run_number             = config_data.run_number;
    total_mc_runs          = config_data.total_mc_runs;
    initial_seed           = config_data.initial_random_seed;
    app_count              = config_data.app_count;
    io_connection_count    = config_data.io_connection_count;

    start_time_usec        = static_cast<uint64_t>(std::llround(start_time_sec * sec2usec));
    stop_time_usec         = static_cast<uint64_t>(std::llround(stop_time_sec * sec2usec));
    stop_type              = StopType::NoStop;
    stop_reason            = StopReason::ReachedConfiguredStopTime;
    stop_message           = "None Provided";
    actual_stop_time_sec   = stop_time_sec;

    sim_time_usec                 = start_time_usec;
    sim_port.sim_time_sec         = start_time_sec;
    sim_port.sim_elapsed_time_sec = 0.0;
    sim_port.sim_step_count       = 0;
    
    for (std::size_t i = 0; i < app_count; i++) {
        apps[i]         = std::move(config_data.apps[i]);
        app_runners[i]  = AppRunner(*apps[i], config_data.tlm_settings[i].execution_rate_hz, sim_rate_hz);
        tlm_settings[i] = config_data.tlm_settings[i];
    }

    for (std::size_t i = 0; i < io_connection_count; i++) {
        io_connections[i] = config_data.io_connections[i];
    }
}         

SimRunStats SimSingleRun::run() {
    setup();

    while (sim_time_usec <= stop_time_usec && stop_type == StopType::NoStop) {
        step();
    }

    teardown();

    return create_run_stats();
}

SimRunStats SimSingleRun::create_run_stats() {
    SimRunStats run_stats;

    run_stats.run_number             = run_number;
    run_stats.sim_time_sec           = actual_stop_time_sec - start_time_sec;
    run_stats.wall_clock_sec         = computer_elapsed_seconds.count();
    run_stats.sim_to_real_time_ratio = sim_to_real_time_ratio;
    run_stats.stop_type              = stop_type;
    run_stats.stop_reason            = stop_reason;
    run_stats.stop_message           = stop_message;

    return run_stats;
}



void SimSingleRun::setup() {
    {
        std::lock_guard<std::mutex> lock(console_mutex);
        std::cout << "[SimSingleRun] Starting run " << run_number << " of " << total_mc_runs << "\n";

    }

    std::string file_name = std::format("{}_RUN_{:05}.hdf5", base_logging_file_name, run_number);
    std::string full_path = output_directory + "/" + file_name;

    logger = std::make_unique<Logger>(full_path, sim_rate_hz);

    sim_data_logger = std::make_unique<SimDataLogger>(*logger);

    sim_data_logger->configure_file_with_sim_data(sim_port.sim_time_sec,
                                                  sim_time_usec,
                                                  sim_rate_hz,
                                                  sim_port.sim_step_count);

    for (std::size_t i = 0; i < app_count; i++) {
        if (tlm_settings[i].class_name != LuaScriptApp::class_name) { // Scripts have no config file
            app_runners[i].configure_app(initial_seed, run_number);
        }
    }

    setup_io();
    setup_commands();
    setup_lua_scripts();

    Recorder::configure(*logger, *io_registry, tlm_settings);

    EndSimFunction end_sim_function = [this](StopType type, StopReason reason, const std::string& message) { end_sim(type, reason, message); };

    for (std::size_t i = 0; i < app_count; i++) {
        app_runners[i].create_sim_control(end_sim_function, *logger);
        app_runners[i].initialize_app();
    }

    computer_start_time = std::chrono::high_resolution_clock::now();
}



void SimSingleRun::setup_io() {
    io_registry = std::make_unique<IoRegistry>();

    for (std::size_t i = 0; i < app_count; i++) {
        io_registry->add_app(apps[i]->name());

        IoDeclarations io(*io_registry);
        apps[i]->declare_io(io); // User defined code
    }

    sim_port.declare(*io_registry);

    for (std::size_t i = 0; i < io_connection_count; i++) {
        const IoConfigSpec& spec = io_connections[i];

        io_registry->connect(spec.destination_app, spec.input_port_name, spec.from_app_name, spec.from_port_name, spec.config_file_name, spec.scaling_factor);
    }

    io_registry->resolve_and_validate();

    for (std::size_t i = 0; i < app_count; i++) {
        app_runners[i].attach_io(*io_registry, io_registry->plan_for(apps[i]->name()), sim_port);
    }
}



void SimSingleRun::setup_commands() {
    command_registry = std::make_unique<CommandRegistry>();

    for (std::size_t i = 0; i < app_count; i++) {
        command_registry->add_app(apps[i]->name());

        CommandDeclarations cmd(*command_registry);
        apps[i]->declare_commands(cmd); // User defined code
    }

    command_registry->throw_if_errors();

    if (command_registry->command_count() == 0) {
        return;
    }

    command_log = std::make_unique<CommandLog>(*logger, sim_port.sim_time_sec);
    command_registry->attach_log(*command_log);
}



// Scripts can use every app's commands and telemetry, so they are set up last
void SimSingleRun::setup_lua_scripts() {
    for (std::size_t i = 0; i < app_count; i++) {
        apps[i]->start_script(*command_registry, *io_registry, sim_port.sim_time_sec, run_number);
    }
}



void SimSingleRun::step() {
    for (std::size_t i = 0; i < app_count; i++) {
        app_runners[i].check_step(sim_time_usec);

        if (stop_type == StopType::AfterApp) {
            return;
        }
    }

    logger->log_data(sim_port.sim_step_count);

    // The time always comes from the step count. Adding up steps would also add up the rounding of each one
    sim_port.sim_step_count       = sim_port.sim_step_count + 1;
    sim_port.sim_elapsed_time_sec = sim_port.sim_step_count / sim_rate_hz;
    sim_port.sim_time_sec         = start_time_sec + sim_port.sim_elapsed_time_sec;
    sim_time_usec                 = start_time_usec + static_cast<uint64_t>(std::llround(sim_port.sim_elapsed_time_sec * sec2usec));
}



void SimSingleRun::teardown() {
    for (std::size_t i = 0; i < app_count; i++) {
        app_runners[i].teardown_app();
    }

    computer_stop_time       = std::chrono::high_resolution_clock::now();
    computer_elapsed_seconds = computer_stop_time - computer_start_time;
    sim_to_real_time_ratio   = (actual_stop_time_sec - start_time_sec) / computer_elapsed_seconds.count();

    {
        std::lock_guard<std::mutex> lock(console_mutex);
        std::cout << "[Simulation] Run #" << run_number << " ended after " << computer_elapsed_seconds.count() << "seconds (x" << sim_to_real_time_ratio << "faster than real time)\n";
    }

    log_run_meta_data();

    // If this is the last run I want to print the file tree for reference if enabled
    // which must be done before `.reset()` is called below
    if (run_number >= total_mc_runs && print_hdf5_file_tree == true) {
        sim_teardown(); // TODO: Move this to manager incase the last run does not finish last
    }

    command_registry->end_run();
    logger->close_file(); // Here rather than in ~Logger() so that a failed write fails the run
    logger.reset();
    sim_data_logger.reset();
}


void SimSingleRun::end_sim(const StopType& type, const StopReason& reason, const std::string& message) {
    if (stop_type != StopType::NoStop) { 
      return; 
    }

    stop_type            = type;
    stop_reason          = reason;
    stop_message         = message;
    actual_stop_time_sec = sim_port.sim_time_sec;
    
    print_stop_diagnostics(type, reason, message);
}


void SimSingleRun::print_stop_diagnostics(const StopType& type, const StopReason& reason, const std::string& message) {
  std::string type_string   = stop_type_to_string(type);
  int type_int              = static_cast<int>(type);
  std::string reason_string = stop_reason_to_string(reason);
  int reason_int            = static_cast<int>(reason);

  std::lock_guard<std::mutex> lock(console_mutex);

  std::cout << "               | - Sim stop commanded\n";
  std::cout << "                   |- Type (enum): "   << type_string   << " || " << type_int   << std::endl;
  std::cout << "                   |- Reason (enum): " << reason_string << " || " << reason_int << std::endl;
  std::cout << "                   |- Message: " << message << std::endl;
}

void SimSingleRun::log_run_meta_data() {
    meta_data.start_time_sec           = start_time_sec; 
    meta_data.config_stop_time_sec     = stop_time_sec;
    meta_data.actual_stop_time_sec     = actual_stop_time_sec; 
    meta_data.stop_type                = stop_type;
    meta_data.stop_reason              = stop_reason;
    meta_data.stop_message             = stop_message;
    meta_data.sim_rate_hz              = sim_rate_hz; 
    meta_data.num_total_mc_runs        = total_mc_runs; 
    meta_data.current_mc_run           = run_number; 
    meta_data.initial_random_seed      = initial_seed;
    meta_data.computer_start_time      = computer_start_time; 
    meta_data.computer_stop_time       = computer_stop_time; 
    meta_data.computer_elapsed_seconds = computer_elapsed_seconds; 
    meta_data.sim_to_real_time_ratio   = sim_to_real_time_ratio;
    meta_data.app_count                = app_count;

    sim_data_logger->log_sim_meta_data(meta_data);
}

void SimSingleRun::sim_teardown() {
  std::lock_guard<std::mutex> lock(console_mutex);

  std::cout << "\n[Simulation] ALL RUNS FINISHED!!!\n\n";

  std::cout << "[Simulation] HDF5 output files will have the following data\n";
  logger->print_file_tree(print_file_attributes);
}