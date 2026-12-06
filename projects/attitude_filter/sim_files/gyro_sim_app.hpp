#ifndef GYRO_SIM_APP_HPP
#define GYRO_SIM_APP_HPP

#include <string>

#include "../../../sim_framework/sim_includes.hpp"
#include "../../../projects/attitude_filter/models/gyro/gyro_model.hpp"

class GyroSimApp : public SimAppBase {
public:
    using SimAppBase::SimAppBase;

    void configure_model(ConfigDeclarations& config) override {
        gyro_config model_config;

        config.map("angle_random_walk_1_sigma", model_config.arw_1_sigma);
        config.map("rate_random_walk_1_sigma",  model_config.rrw_1_sigma);
        config.map("turn_on_bias_rps",          model_config.init_bias_rps);
        config.map("misalignments_rad",         model_config.misalignments_rad);
        config.map("q_body_to_gyro",            model_config.q_body_to_gyro);
        model_config.random_seed = config.get_seed(1);

        vector<double, 3> scale_factors_ppm;
        config.map("scale_factors_ppm", scale_factors_ppm);

        for (std::size_t i = 0; i < scale_factors_ppm.num_rows; i++) {
            model_config.scale_factors(i) = scale_factors_ppm(i) * 1e-6;
        }

        gyro = GyroModel(model_config);
    }

    void declare_io(IoDeclarations& io) override {
        // Inputs
        io.sub("q_j2000_to_body_true", gyro.inputs.q_j2000_to_body_true);

        // Outputs
        io.tlm("measurement_valid",     gyro.outputs.gyro_measurement_valid);
        io.tlm("measurement_time",      gyro.outputs.measurement_time);
        io.tlm("measured_delta_angles", gyro.outputs.measured_delta_angles);

        io.tlm_debug("total_delta_angle_error", gyro.outputs.total_delta_angle_error);
        io.tlm_debug("rate_biases",             gyro.outputs.rate_biases);
        io.tlm_debug("scale_factors",           gyro.outputs.scale_factors);
        io.tlm_debug("misalignments",           gyro.outputs.misalignments);
        io.tlm_debug("seed",                    gyro.outputs.seed);
    }

    void initialize(SimControl& sim_ctrl) override {
        (void)sim_ctrl; // Tells compiler that I know this variable is unused
    }

    void step(SimControl& sim_ctrl) override {
        gyro.inputs.current_time_sec = sim_ctrl.public_sim_data().current_sim_time_sec;

        gyro.run();
    }

    void teardown(SimControl& sim_ctrl) override {
        (void)sim_ctrl; // Tells compiler that I know this variable is unused
    }

private:
    GyroModel gyro;
};

#endif
