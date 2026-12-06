import numpy as np
from scipy.spatial.transform import Rotation as R

from plot_utilities import app_time_sec


# The truth is recorded at its own app's rate, so keep only the rows at the filter's sample times
def truth_at_filter_times(f, app_name, port_name):
    truth_time  = app_time_sec(f, app_name)
    filter_time = app_time_sec(f, "attitude_filter_app")
    rows        = np.isin(truth_time, filter_time)

    if np.count_nonzero(rows) != len(filter_time):
        raise ValueError(f"{app_name} is not recorded at every attitude_filter_app sample. Its tlm_rate_hz "
                         "must be a whole multiple of the filter's")

    return f[f"/{app_name}/{port_name}"][:][rows]


def attitude_errors(f):
    q_true = truth_at_filter_times(f, "fake_dynamics_app", "q_j2000_to_body_true")
    q_est  = f["/attitude_filter_app/q_j2000_to_body_est"][:]

    return (R.from_quat(q_est) * R.from_quat(q_true).inv()).as_rotvec()


# The filter estimates in the body frame and the gyro truth is in the gyro frame
def body_to_gyro(f):
    return R.from_quat(f["attitude_filter_app"].attrs["q_body_to_gyro"])


def bias_errors(f):
    true_biases = truth_at_filter_times(f, "gyro_app", "rate_biases")
    est_biases  = f["/attitude_filter_app/est_gyro_biases_rad"][:]

    return true_biases - body_to_gyro(f).apply(est_biases)


def misalignment_errors(f):
    true_misalignments = truth_at_filter_times(f, "gyro_app", "misalignments")
    est_misalignments  = f["/attitude_filter_app/est_gyro_to_st_misalignments_rad"][:]

    return true_misalignments - body_to_gyro(f).apply(est_misalignments)


# The scale factors are the diagonal of a matrix S, not a vector, so they rotate as C S C^T.
# That diagonal is (C * C) s, where C * C squares each element
def scale_factor_errors(f):
    dcm                = body_to_gyro(f).as_matrix()
    true_scale_factors = truth_at_filter_times(f, "gyro_app", "scale_factors")
    est_scale_factors  = f["/attitude_filter_app/est_gyro_scale_factors"][:]

    return true_scale_factors - est_scale_factors @ (dcm * dcm).T
