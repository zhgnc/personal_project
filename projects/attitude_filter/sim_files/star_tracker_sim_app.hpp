#ifndef STAR_TRACKER_SIM_APP_HPP
#define STAR_TRACKER_SIM_APP_HPP

#include <string>
#include <cmath>

#include "../../../sim_framework/sim_includes.hpp"
#include "../../../projects/attitude_filter/models/star_tracker/star_tracker_model.hpp"

class StarTrackerSimApp : public SimAppBase {
public:
    using SimAppBase::SimAppBase;

    void configure_model(ConfigDeclarations& config) override {
        star_tracker_config model_config;

        double x_axis_noise_deg_1_sigma = 0.0;
        double y_axis_noise_deg_1_sigma = 0.0;
        double z_axis_noise_deg_1_sigma = 0.0;
        double max_rate_dps             = 0.0;

        config.map("x_axis_noise_deg_1_sigma", x_axis_noise_deg_1_sigma);
        config.map("y_axis_noise_deg_1_sigma", y_axis_noise_deg_1_sigma);
        config.map("z_axis_noise_deg_1_sigma", z_axis_noise_deg_1_sigma);
        config.map("max_rate_dps",             max_rate_dps);

        model_config.x_axis_noise_rad_1_sigma = x_axis_noise_deg_1_sigma * M_PI / 180.0;
        model_config.y_axis_noise_rad_1_sigma = y_axis_noise_deg_1_sigma * M_PI / 180.0;
        model_config.z_axis_noise_rad_1_sigma = z_axis_noise_deg_1_sigma * M_PI / 180.0;
        model_config.max_rate_rps             = max_rate_dps             * M_PI / 180.0;

        config.map("q_body_to_star_tracker",  model_config.q_body_to_star_tracker);
        config.map("manual_outage_start_sec", model_config.manual_outage_start_sec);
        config.map("manual_outage_stop_sec",  model_config.manual_outage_stop_sec);
        config.map("outages_enabled",         model_config.outages_enabled);
        model_config.random_seed = config.get_seed(1);

        star_tracker = StarTrackerModel(model_config);
    }

    void declare_io(IoDeclarations& io) override {
        // Inputs
        io.sub("q_j2000_to_body_true", star_tracker.inputs.q_j2000_to_body_true);
        io.sub("body_rates_true_rps",  star_tracker.inputs.body_rates_true_rps);

        // Outputs
        io.tlm("measurement_valid",            star_tracker.outputs.star_tracker_measurement_valid);
        io.tlm("q_j2000_to_star_tracker_meas", star_tracker.outputs.q_j2000_to_star_tracker_meas);
        io.tlm("measurement_time",             star_tracker.outputs.measurement_time);

        io.tlm_debug("measurement_error_rad", star_tracker.outputs.measurement_error_rad);
        io.tlm_debug("seed",                  star_tracker.outputs.seed);
    }

    void initialize(SimControl& sim_ctrl) override {
        (void)sim_ctrl; // Tells compiler that I know this variable is unused
    }

    void step(SimControl& sim_ctrl) override {
        star_tracker.inputs.current_time_sec = sim_ctrl.public_sim_data().current_sim_time_sec;

        star_tracker.run();
    }

    void teardown(SimControl& sim_ctrl) override {
        (void)sim_ctrl; // Tells compiler that I know this variable is unused
    }

private:
    StarTrackerModel star_tracker;
};

#endif
