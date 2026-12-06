#ifndef RUN_ATTITUDE_FILTER_HPP
#define RUN_ATTITUDE_FILTER_HPP

#include "sim_framework/sim_includes.hpp"

#include "sim_files/fake_dynamics_sim_app.hpp"
#include "sim_files/gyro_sim_app.hpp"
#include "sim_files/star_tracker_sim_app.hpp"
#include "sim_files/attitude_filter_sim_app.hpp"

int run_attitude_filter() {
  AppClassList available_apps = {
    make_app_class_factory<FakeDynamicsSimApp>("FakeDynamicsSimApp"),
    make_app_class_factory<GyroSimApp>("GyroSimApp"),
    make_app_class_factory<StarTrackerSimApp>("StarTrackerSimApp"),
    make_app_class_factory<AttitudeFilterSimApp>("AttitudeFilterSimApp"),
  };

  SimManager sim("projects/attitude_filter/config_files/sim_and_logging_config.yaml", available_apps);

  sim.run();

  return 0;
}

#endif
