#ifndef af_SIM_APP_HPP
#define af_SIM_APP_HPP

#include <string>

#include "../../../sim_framework/sim_includes.hpp"
#include "../../../projects/attitude_filter/models/attitude_filter/attitude_filter.hpp"

class AttitudeFilterSimApp : public SimAppBase {
public:
    using SimAppBase::SimAppBase;

    void configure_model(ConfigDeclarations& config) override {
        AttitudeFilterConfig model_config;

        config.map("q_body_to_star_tracker",          model_config.q_body_to_star_tracker);
        config.map("q_body_to_gyro",                  model_config.q_body_to_gyro);
        config.map("attitude_process_noise",          model_config.attitude_pn);
        config.map("gyro_bias_process_noise",         model_config.gyro_bias_pn);
        config.map("gyro_misalignment_process_noise", model_config.gyro_misalign_pn);
        config.map("gyro_scale_factor_process_noise", model_config.gyro_sf_pn);

        config.map("attitude_covariance",          model_config.attitude_covar);
        config.map("gyro_bias_covariance",         model_config.gyro_bias_covar);
        config.map("gyro_misalignment_covariance", model_config.gyro_misalign_covar);
        config.map("gyro_scale_factor_covariance", model_config.gyro_sf_covar);

        config.map("star_tracker_x_noise_1_sigma_rad", model_config.st_x_meas_noise);
        config.map("star_tracker_y_noise_1_sigma_rad", model_config.st_y_meas_noise);
        config.map("star_tracker_z_noise_1_sigma_rad", model_config.st_z_meas_noise);

        af = AttitudeFilter(model_config);
    }

    void declare_io(IoDeclarations& io) override {
        // Inputs
        io.sub("meas_delta_thetas",            meas_delta_thetas);
        io.sub("gyro_meas_valid",              af.inputs.gyro_meas_valid);
        io.sub("gyro_meas_time",               af.inputs.gyro_meas_time);
        io.sub("q_j2000_to_star_tracker_meas", af.inputs.q_j2000_to_star_tracker_meas);
        io.sub("star_tracker_meas_valid",      af.inputs.star_tracker_meas_valid);
        io.sub("star_tracker_meas_time",       af.inputs.star_tracker_meas_time);

        // Outputs
        io.tlm("q_j2000_to_body_est",              af.outputs.q_j2000_to_body_est);
        io.tlm("est_gyro_biases_rad",              af.outputs.est_gyro_biases_rad);
        io.tlm("est_gyro_to_st_misalignments_rad", af.outputs.est_gyro_to_st_misalignments_rad);
        io.tlm("est_gyro_scale_factors",           af.outputs.est_gyro_scale_factors);
        io.tlm("covariance_diagonals",             af.outputs.covariance_diagonals);
        io.tlm("current_time_sec",                 af.outputs.time_now_sec);

        io.tlm_debug("corrected_gyro_delta_thetas", af.outputs.corrected_gyro_delta_thetas);
        io.tlm_debug("rot_vec_residual",            af.outputs.rot_vec_residual);
    }

    // Post processing needs this to compare the estimates to the gyro truth
    void initialize(SimControl& sim_ctrl) override {
        sim_ctrl.write_attribute("/" + name(), "q_body_to_gyro", af.config.q_body_to_gyro);
    }

    void step(SimControl& sim_ctrl) override {
        af.inputs.meas_delta_thetas = meas_delta_thetas;
        af.inputs.current_time_sec  = sim_ctrl.public_sim_data().current_sim_time_sec;

        af.run();
    }

    void teardown(SimControl& sim_ctrl) override {
        (void)sim_ctrl; // Tells compiler that I know this variable is unused
    }

private:
    AttitudeFilter af;

    // The gyro publishes vector<double, 3> and the filter takes rot_vec<double>, so step() converts it
    vector<double, 3> meas_delta_thetas;
};

#endif
