#ifndef af_SIM_APP_HPP
#define af_SIM_APP_HPP

#include <string>
#include <cmath>

#include "../../../sim_framework/sim_includes.hpp"
#include "../../../projects/attitude_filter/models/attitude_filter/attitude_filter.hpp"

class AttitudeFilterSimApp : public SimAppBase {
public:
    using SimAppBase::SimAppBase;

    void configure_model(ConfigDeclarations& declare) override {
        AttitudeFilterConfig model_config;

        declare.config("q_body_to_star_tracker",          model_config.q_body_to_star_tracker);
        declare.config("q_body_to_gyro",                  model_config.q_body_to_gyro);
        declare.config("attitude_process_noise",          model_config.attitude_pn);
        declare.config("gyro_bias_process_noise",         model_config.gyro_bias_pn);
        declare.config("gyro_misalignment_process_noise", model_config.gyro_misalign_pn);
        declare.config("gyro_scale_factor_process_noise", model_config.gyro_sf_pn);

        declare.config("attitude_covariance",          model_config.attitude_covar);
        declare.config("gyro_bias_covariance",         model_config.gyro_bias_covar);
        declare.config("gyro_misalignment_covariance", model_config.gyro_misalign_covar);
        declare.config("gyro_scale_factor_covariance", model_config.gyro_sf_covar);

        double star_tracker_x_noise_1_sigma_deg = 0.0;
        double star_tracker_y_noise_1_sigma_deg = 0.0;
        double star_tracker_z_noise_1_sigma_deg = 0.0;

        declare.config("star_tracker_x_noise_1_sigma_deg", star_tracker_x_noise_1_sigma_deg);
        declare.config("star_tracker_y_noise_1_sigma_deg", star_tracker_y_noise_1_sigma_deg);
        declare.config("star_tracker_z_noise_1_sigma_deg", star_tracker_z_noise_1_sigma_deg);

        model_config.st_x_meas_noise = star_tracker_x_noise_1_sigma_deg * M_PI / 180.0;
        model_config.st_y_meas_noise = star_tracker_y_noise_1_sigma_deg * M_PI / 180.0;
        model_config.st_z_meas_noise = star_tracker_z_noise_1_sigma_deg * M_PI / 180.0;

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

        // Truth inputs for the performance outputs
        io.sub("q_j2000_to_body_true", q_j2000_to_body_true);
        io.sub("true_rate_biases",     true_rate_biases);
        io.sub("true_misalignments",   true_misalignments);
        io.sub("true_scale_factors",   true_scale_factors);

        // Outputs
        io.tlm("q_j2000_to_body_est",              af.outputs.q_j2000_to_body_est);
        io.tlm("est_gyro_biases_rad",              af.outputs.est_gyro_biases_rad);
        io.tlm("est_gyro_to_st_misalignments_rad", af.outputs.est_gyro_to_st_misalignments_rad);
        io.tlm("est_gyro_scale_factors",           af.outputs.est_gyro_scale_factors);
        io.tlm("covariance_diagonals",             af.outputs.covariance_diagonals);
        io.tlm("current_time_sec",                 af.outputs.time_now_sec);

        io.tlm("rot_vec_error",      rot_vec_error);
        io.tlm("bias_error",         bias_error);
        io.tlm("misalignment_error", misalignment_error);
        io.tlm("scale_factor_error", scale_factor_error);

        io.tlm_debug("corrected_gyro_delta_thetas", af.outputs.corrected_gyro_delta_thetas);
        io.tlm_debug("rot_vec_residual",            af.outputs.rot_vec_residual);
    }

    void initialize(SimControl& sim_ctrl) override {
        (void)sim_ctrl; // Tells compiler that I know this variable is unused
    }

    void step(SimControl& sim_ctrl) override {
        af.inputs.meas_delta_thetas = meas_delta_thetas;
        af.inputs.current_time_sec  = sim_ctrl.public_sim_data().current_sim_time_sec;

        af.run();

        // Calculate error between true and estimated states
        quat<double> q_true_to_est = (af.outputs.q_j2000_to_body_est * q_j2000_to_body_true.inv()).normalize();

        // This is required because the scale factors are not vectors but diagonal elements of a matrix
        // These wolfram alpha links show the subtle difference
        // https://www.wolframalpha.com/input?i2d=true&i=%7B%7B1%2C0%2C0%7D%2C%7B0%2C0%2C-1%7D%2C%7B0%2C1%2C0%7D%7D%7B%7B0%7D%2C%7B0%7D%2C%7B1%7D%7D
        // https://www.wolframalpha.com/input?i2d=true&i=%7B%7B1%2C0%2C0%7D%2C%7B0%2C0%2C-1%7D%2C%7B0%2C1%2C0%7D%7D%7B%7B1%2C0%2C0%7D%2C%7B0%2C2%2C0%7D%2C%7B0%2C0%2C3%7D%7DPower%5B%7B%7B1%2C0%2C0%7D%2C%7B0%2C0%2C-1%7D%2C%7B0%2C1%2C0%7D%7D%2C-1%5D
        matrix<double, 3,3> S_body = {af.outputs.est_gyro_scale_factors(0), 0.0,  0.0,
                                      0.0,  af.outputs.est_gyro_scale_factors(1), 0.0,
                                      0.0, 0.0,  af.outputs.est_gyro_scale_factors(2)};

        matrix<double, 3,3> dcm_body_2_gyro   = to_rotation_matrix(af.config.q_body_to_gyro);
        matrix<double, 3,3> S_gyro            = dcm_body_2_gyro * S_body * dcm_body_2_gyro.T();
        vector<double, 3>   filter_sf_in_gyro = {S_gyro(0,0), S_gyro(1,1), S_gyro(2,2)};

        rot_vec_error      = to_rot_vec(q_true_to_est);
        bias_error         = true_rate_biases   - af.config.q_body_to_gyro * af.outputs.est_gyro_biases_rad;
        misalignment_error = true_misalignments - af.config.q_body_to_gyro * af.outputs.est_gyro_to_st_misalignments_rad;
        scale_factor_error = true_scale_factors - filter_sf_in_gyro;
    }

    void teardown(SimControl& sim_ctrl) override {
        (void)sim_ctrl; // Tells compiler that I know this variable is unused
    }

private:
    AttitudeFilter af;

    // The gyro publishes vector<double, 3> and the filter takes rot_vec<double>, so step() converts it
    vector<double, 3> meas_delta_thetas;

    quat<double>      q_j2000_to_body_true;
    vector<double, 3> true_rate_biases;
    vector<double, 3> true_misalignments;
    vector<double, 3> true_scale_factors;

    rot_vec<double>   rot_vec_error;
    vector<double, 3> bias_error;
    vector<double, 3> misalignment_error;
    vector<double, 3> scale_factor_error;
};

#endif
