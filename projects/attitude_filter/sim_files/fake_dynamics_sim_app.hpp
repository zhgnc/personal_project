#ifndef FAKE_DYNAMICS_SIM_APP_HPP
#define FAKE_DYNAMICS_SIM_APP_HPP

#include "../../../sim_framework/sim_includes.hpp"
#include "math/math.hpp"

#include <cmath>

class FakeDynamicsSimApp : public SimAppBase {
public:
    using SimAppBase::SimAppBase;

    void configure_model(ConfigDeclarations& declare) override {
        declare.config("initial_quaternion", q_attitude);

        q_attitude       = q_attitude.normalize();
        rot_vec_attitude = to_rot_vec(q_attitude);

        double x_axis_amplitude_dps = 0.0;
        double x_axis_shift_deg     = 0.0;
        double y_axis_amplitude_dps = 0.0;
        double y_axis_shift_deg     = 0.0;
        double z_axis_amplitude_dps = 0.0;
        double z_axis_shift_deg     = 0.0;

        declare.config("x_axis_period_s",      x_axis_period_s);
        declare.config("x_axis_amplitude_dps", x_axis_amplitude_dps);
        declare.config("x_axis_shift_deg",     x_axis_shift_deg);

        declare.config("y_axis_period_s",      y_axis_period_s);
        declare.config("y_axis_amplitude_dps", y_axis_amplitude_dps);
        declare.config("y_axis_shift_deg",     y_axis_shift_deg);

        declare.config("z_axis_period_s",      z_axis_period_s);
        declare.config("z_axis_amplitude_dps", z_axis_amplitude_dps);
        declare.config("z_axis_shift_deg",     z_axis_shift_deg);

        x_axis_amplitude_rps = x_axis_amplitude_dps * deg2rad;
        x_axis_shift_rad     = x_axis_shift_deg     * deg2rad;
        y_axis_amplitude_rps = y_axis_amplitude_dps * deg2rad;
        y_axis_shift_rad     = y_axis_shift_deg     * deg2rad;
        z_axis_amplitude_rps = z_axis_amplitude_dps * deg2rad;
        z_axis_shift_rad     = z_axis_shift_deg     * deg2rad;

        if (x_axis_period_s <= 0.0 || y_axis_period_s <= 0.0 || z_axis_period_s <= 0.0) {
            throw std::runtime_error("[fake_dynamics_sim_app.hpp] All axis periods must be > 0 (check fake_dynamics_config.yaml)");
        }
    }

    void declare_io(IoDeclarations& io) override {
        // Outputs
        io.tlm("q_j2000_to_body_true", q_attitude);
        io.tlm("body_rates",           body_rates);

        io.tlm_debug("rot_vec_attitude", rot_vec_attitude);
    }

    void initialize(SimControl& sim_ctrl) override {
        (void)sim_ctrl; // Tells compiler that I know this variable is unused
    }

    void step(SimControl& sim_ctrl) override {
        t  = sim_ctrl.public_sim_data().current_sim_time_sec;
        dt = sim_ctrl.public_sim_data().sim_dt_sec;

        body_rates(0) = x_axis_amplitude_rps * sin((2*M_PI/x_axis_period_s) * t + x_axis_shift_rad);
        body_rates(1) = y_axis_amplitude_rps * sin((2*M_PI/y_axis_period_s) * t + y_axis_shift_rad);
        body_rates(2) = z_axis_amplitude_rps * sin((2*M_PI/z_axis_period_s) * t + z_axis_shift_rad);

        rot_vec_attitude = rot_vec_attitude + body_rates * dt;
        q_attitude       = to_quat(rot_vec_attitude).normalize();
    }

    void teardown(SimControl& sim_ctrl) override {
        (void)sim_ctrl; // Tells compiler that I know this variable is unused
    }

private:
    double t;
    double dt;

    vector<double, 3> body_rates;
    rot_vec<double> rot_vec_attitude;
    quat<double> q_attitude;

    double x_axis_period_s = 0.0;
    double x_axis_amplitude_rps;
    double x_axis_shift_rad;

    double y_axis_period_s = 0.0;
    double y_axis_amplitude_rps;
    double y_axis_shift_rad;

    double z_axis_period_s = 0.0;
    double z_axis_amplitude_rps;
    double z_axis_shift_rad;

    double deg2rad = M_PI/180.0;
};

#endif
