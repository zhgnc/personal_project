import h5py
import math
import matplotlib.pyplot as plt
import numpy as np
from scipy.spatial.transform import Rotation as R

from attitude_filter_errors import attitude_errors, bias_errors, misalignment_errors, scale_factor_errors
from plot_utilities import app_time_sec, figures_dir, find_hdf5_files, tlm_level

rad2deg = 180.0 / math.pi


def plot_attitude_filter():
    hdf5_files     = find_hdf5_files()
    first_run_file = hdf5_files[0]
    level          = tlm_level(first_run_file, "attitude_filter_app")

    if level == "off":
        return

    plt.style.use('dark_background')

    plot_estimated_and_true_attitude(first_run_file)
    plot_estimated_and_true_gyro_error_terms(first_run_file)
    plot_attitude_errors(hdf5_files)
    plot_gyro_error_term_errors(hdf5_files)

    if level != "debug":
        return

    plot_residuals(hdf5_files)


# The true attitude is a fake_dynamics_app tlm port
def plot_estimated_and_true_attitude(first_run_file):
    if tlm_level(first_run_file, "fake_dynamics_app") == "off":
        return

    # Plot true and estimated attitude
    fig, axs = plt.subplots(4,1, figsize=(10, 8), sharex=True)
    axis_labels = ['q_i', 'q_j', 'q_k', 'q_real']

    with h5py.File(first_run_file, "r") as f:
        q_j2000_to_body_est   = f["/attitude_filter_app/q_j2000_to_body_est"][:]
        q_j2000_to_body_true  = f["/fake_dynamics_app/q_j2000_to_body_true"][:]
        filter_time_sec       = f["/attitude_filter_app/current_time_sec"][:]
        sim_time_sec          = app_time_sec(f, "fake_dynamics_app")


    # True and Estimated Quaternions
    axs[0].plot(filter_time_sec[1:], q_j2000_to_body_est[1:, 0], linewidth=3.0, linestyle='-', label="Est")
    axs[0].plot(sim_time_sec[1:], q_j2000_to_body_true[1:, 0], linewidth=3.0, linestyle='--', label="True")

    axs[1].plot(filter_time_sec[1:], q_j2000_to_body_est[1:, 1], linewidth=3.0, linestyle='-', label="Est")
    axs[1].plot(sim_time_sec[1:], q_j2000_to_body_true[1:, 1], linewidth=3.0, linestyle='--', label="True")

    axs[2].plot(filter_time_sec[1:], q_j2000_to_body_est[1:, 2], linewidth=3.0, linestyle='-', label="Est")
    axs[2].plot(sim_time_sec[1:], q_j2000_to_body_true[1:, 2], linewidth=3.0, linestyle='--', label="True")

    axs[3].plot(filter_time_sec[1:], q_j2000_to_body_est[1:, 3], linewidth=3.0, linestyle='-', label="Est")
    axs[3].plot(sim_time_sec[1:], q_j2000_to_body_true[1:, 3], linewidth=3.0, linestyle='--', label="True")


    for i in range(4):
        axs[i].set_ylabel(axis_labels[i], fontsize=16)
        axs[i].legend(loc="upper right")
        axs[i].grid(True)

    axs[3].set_xlabel("Simulation Time (sec)", fontsize=16)
    fig.suptitle(f"Estimated and True Attitude vs Simulation Time", fontsize=16)
    plt.tight_layout(rect=[0, 0, 1, 0.96])
    plt.savefig(figures_dir + "/filter_est_and_true_attitude")


# The true biases, misalignments, and scale factors are gyro_app tlm_debug ports
def plot_estimated_and_true_gyro_error_terms(first_run_file):
    if tlm_level(first_run_file, "gyro_app") != "debug":
        return

    # Plot true and estimated biases
    fig, axs = plt.subplots(3,1, figsize=(10, 8), sharex=True)
    axis_labels = ['X Bias [deg]', 'Y Bias [deg]', 'Z Bias [deg]']

    with h5py.File(first_run_file, "r") as f:
        est_gyro_biases_deg  = f["/attitude_filter_app/est_gyro_biases_rad"][:] * rad2deg
        true_gyro_biases_deg = f["/gyro_app/rate_biases"][:]  * rad2deg
        filter_time_sec       = f["/attitude_filter_app/current_time_sec"][:]
        sim_time_sec          = app_time_sec(f, "gyro_app")
 
    # True and Estimated Biases
    axs[0].plot(filter_time_sec[1:], est_gyro_biases_deg[1:, 0], linewidth=3.0, linestyle='-', label="Est")
    axs[0].plot(sim_time_sec[1:], true_gyro_biases_deg[1:, 0], linewidth=3.0, linestyle='--', label="True")

    axs[1].plot(filter_time_sec[1:], est_gyro_biases_deg[1:, 1], linewidth=3.0, linestyle='-', label="Est")
    axs[1].plot(sim_time_sec[1:], true_gyro_biases_deg[1:, 1], linewidth=3.0, linestyle='--', label="True")

    axs[2].plot(filter_time_sec[1:], est_gyro_biases_deg[1:, 2], linewidth=3.0, linestyle='-', label="Est")
    axs[2].plot(sim_time_sec[1:], true_gyro_biases_deg[1:, 2], linewidth=3.0, linestyle='--', label="True")


    for i in range(3):
        axs[i].set_ylabel(axis_labels[i], fontsize=16)
        axs[i].legend(loc="upper right")
        axs[i].grid(True)

    axs[2].set_xlabel("Simulation Time (sec)", fontsize=16)
    fig.suptitle(f"Estimated and True Biases vs Simulation Time", fontsize=16)
    plt.tight_layout(rect=[0, 0, 1, 0.96])
    plt.savefig(figures_dir + "/filter_est_and_true_biases")




    # Plot true and estimated misalignments
    fig, axs = plt.subplots(3,1, figsize=(10, 8), sharex=True)
    axis_labels = ['X Misalign [deg]', 'Y Misalign [deg]', 'Z Misalign [deg]']

    with h5py.File(first_run_file, "r") as f:
        est_gyro_misalign_deg  = f["/attitude_filter_app/est_gyro_to_st_misalignments_rad"][:] * rad2deg
        true_gyro_misalign_deg = f["/gyro_app/misalignments"][:]  * rad2deg
        filter_time_sec       = f["/attitude_filter_app/current_time_sec"][:]
        sim_time_sec          = app_time_sec(f, "gyro_app")
 
    # True and Estimated Biases
    axs[0].plot(filter_time_sec[1:], est_gyro_misalign_deg[1:, 0], linewidth=3.0, linestyle='-', label="Est")
    axs[0].plot(sim_time_sec[1:], true_gyro_misalign_deg[1:, 0], linewidth=3.0, linestyle='--', label="True")

    axs[1].plot(filter_time_sec[1:], est_gyro_misalign_deg[1:, 1], linewidth=3.0, linestyle='-', label="Est")
    axs[1].plot(sim_time_sec[1:], true_gyro_misalign_deg[1:, 1], linewidth=3.0, linestyle='--', label="True")

    axs[2].plot(filter_time_sec[1:], est_gyro_misalign_deg[1:, 2], linewidth=3.0, linestyle='-', label="Est")
    axs[2].plot(sim_time_sec[1:], true_gyro_misalign_deg[1:, 2], linewidth=3.0, linestyle='--', label="True")


    for i in range(3):
        axs[i].set_ylabel(axis_labels[i], fontsize=16)
        axs[i].legend(loc="upper right")
        axs[i].grid(True)

    axs[2].set_xlabel("Simulation Time (sec)", fontsize=16)
    fig.suptitle(f"Estimated and True Misalignments vs Simulation Time", fontsize=16)
    plt.tight_layout(rect=[0, 0, 1, 0.96])
    plt.savefig(figures_dir + "/filter_est_and_true_misalignments")




    # Plot true and estimated scale factors
    fig, axs = plt.subplots(3,1, figsize=(10, 8), sharex=True)
    axis_labels = ['X SF [PPM]', 'Y SF [PPM]', 'Z SF [PPM]']

    with h5py.File(first_run_file, "r") as f:
        est_gyro_sf_ppm  = f["/attitude_filter_app/est_gyro_scale_factors"][:] * 1e6
        true_gyro_sf_ppm = f["/gyro_app/scale_factors"][:]  * 1e6
        filter_time_sec       = f["/attitude_filter_app/current_time_sec"][:]
        sim_time_sec          = app_time_sec(f, "gyro_app")
 
    # True and Estimated Biases
    axs[0].plot(filter_time_sec[1:], est_gyro_sf_ppm[1:, 0], linewidth=3.0, linestyle='-', label="Est")
    axs[0].plot(sim_time_sec[1:], true_gyro_sf_ppm[1:, 0], linewidth=3.0, linestyle='--', label="True")

    axs[1].plot(filter_time_sec[1:], est_gyro_sf_ppm[1:, 1], linewidth=3.0, linestyle='-', label="Est")
    axs[1].plot(sim_time_sec[1:], true_gyro_sf_ppm[1:, 1], linewidth=3.0, linestyle='--', label="True")

    axs[2].plot(filter_time_sec[1:], est_gyro_sf_ppm[1:, 2], linewidth=3.0, linestyle='-', label="Est")
    axs[2].plot(sim_time_sec[1:], true_gyro_sf_ppm[1:, 2], linewidth=3.0, linestyle='--', label="True")


    for i in range(3):
        axs[i].set_ylabel(axis_labels[i], fontsize=16)
        axs[i].legend(loc="upper right")
        axs[i].grid(True)

    axs[2].set_xlabel("Simulation Time (sec)", fontsize=16)
    fig.suptitle(f"Estimated and True Scale Factors vs Simulation Time", fontsize=16)
    plt.tight_layout(rect=[0, 0, 1, 0.96])
    plt.savefig(figures_dir + "/filter_est_and_true_scale_factors")


# The errors need the fake_dynamics_app truth
def plot_attitude_errors(hdf5_files):
    if tlm_level(hdf5_files[0], "fake_dynamics_app") == "off":
        return

    num_mc_runs = len(hdf5_files)

    # Plot rotation attitude error
    fig, axs = plt.subplots(3, 1, figsize=(10, 8), sharex=True)
    axis_labels = ['X-Axis [arcsec]', 'Y-Axis [arcsec]', 'Z-Axis [arcsec]']

    for file_idx, hdf5_path in enumerate(hdf5_files):
        with h5py.File(hdf5_path, "r") as f:
            rot_vec_error   = attitude_errors(f) * rad2deg * 3600.0
            diag_cov        = f["/attitude_filter_app/covariance_diagonals"][:]
            filter_time_sec = f["/attitude_filter_app/current_time_sec"][:]
 
        std_3_bounds = 3.0 * np.sqrt(diag_cov[:, 0:3]) * rad2deg * 3600.0

        for i in range(3):
            axs[i].plot(filter_time_sec[1:], rot_vec_error[1:, i], linewidth=0.5, label="Errors" if file_idx == 0 else None)
        
            axs[i].plot(filter_time_sec[1:], std_3_bounds[1:, i], linewidth=3.0, color="red", label="3-Sigma Bounds" if file_idx == 0 else None)
            axs[i].plot(filter_time_sec[1:],-std_3_bounds[1:, i], linewidth=3.0, color="red", label=None)


    for i in range(3):
        axs[i].set_ylabel(axis_labels[i], fontsize=16)
        axs[i].legend(loc="upper right")
        axs[i].grid(True)
        # axs[i].set_ylim(-5, 5)

    axs[2].set_xlabel("Simulation Time (sec)", fontsize=16)
    fig.suptitle(f"Rotation Vector Attitude Errors vs Simulation Time ({num_mc_runs} MC runs)", fontsize=16)
    plt.tight_layout(rect=[0, 0, 1, 0.96])
    plt.savefig(figures_dir + "/filter_attitude_errors")


# The errors need the gyro_app tlm_debug truth
def plot_gyro_error_term_errors(hdf5_files):
    if tlm_level(hdf5_files[0], "gyro_app") != "debug":
        return

    num_mc_runs = len(hdf5_files)

    # Plot gyro bias error
    fig, axs = plt.subplots(3, 1, figsize=(10, 8), sharex=True)
    axis_labels = ['X-Axis [deg/s]', 'Y-Axis [deg/s]', 'Z-Axis [deg/s]']

    for file_idx, hdf5_path in enumerate(hdf5_files):
        with h5py.File(hdf5_path, "r") as f:
            bias_error      = bias_errors(f) * rad2deg
            diag_cov        = f["/attitude_filter_app/covariance_diagonals"][:]
            filter_time_sec = f["/attitude_filter_app/current_time_sec"][:]
 
        std_3_bounds = 3.0 * np.sqrt(diag_cov[:, 3:6]) * rad2deg

        for i in range(3):
            axs[i].plot(filter_time_sec[1:], bias_error[1:, i], linewidth=0.5, label="Errors" if file_idx == 0 else None)
        
            axs[i].plot(filter_time_sec[1:], std_3_bounds[1:, i], linewidth=3.0, color="red", label="3-Sigma Bounds" if file_idx == 0 else None)
            axs[i].plot(filter_time_sec[1:],-std_3_bounds[1:, i], linewidth=3.0, color="red", label=None)


    for i in range(3):
        axs[i].set_ylabel(axis_labels[i], fontsize=16)
        axs[i].legend(loc="upper right")
        axs[i].grid(True)
        axs[i].set_ylim(-0.001, 0.001)

    axs[2].set_xlabel("Simulation Time (sec)", fontsize=16)
    fig.suptitle(f"Gyro Bias Estimate Errors vs Simulation Time ({num_mc_runs} MC runs)", fontsize=16)
    plt.tight_layout(rect=[0, 0, 1, 0.96])
    plt.savefig(figures_dir + "/filter_bias_errors")



    # Plot gyro misalignment error
    fig, axs = plt.subplots(3, 1, figsize=(10, 8), sharex=True)
    axis_labels = ['X-Axis [deg]', 'Y-Axis [deg]', 'Z-Axis [deg]']

    for file_idx, hdf5_path in enumerate(hdf5_files):
        with h5py.File(hdf5_path, "r") as f:
            misalignment_error = misalignment_errors(f) * rad2deg
            diag_cov           = f["/attitude_filter_app/covariance_diagonals"][:]
            filter_time_sec    = f["/attitude_filter_app/current_time_sec"][:]
 
        std_3_bounds = 3.0 * np.sqrt(diag_cov[:, 6:9]) * rad2deg

        for i in range(3):
            axs[i].plot(filter_time_sec[1:], misalignment_error[1:, i], linewidth=0.5, label="Errors" if file_idx == 0 else None)
        
            axs[i].plot(filter_time_sec[1:], std_3_bounds[1:, i], linewidth=3.0, color="red", label="3-Sigma Bounds" if file_idx == 0 else None)
            axs[i].plot(filter_time_sec[1:],-std_3_bounds[1:, i], linewidth=3.0, color="red", label=None)


    for i in range(3):
        axs[i].set_ylabel(axis_labels[i], fontsize=16)
        axs[i].legend(loc="upper right")
        axs[i].grid(True)
        axs[i].set_ylim(-0.01, 0.01)


    axs[2].set_xlabel("Simulation Time (sec)", fontsize=16)
    fig.suptitle(f"Gyro to Star Tracker Misalignment Estimate Errors vs Simulation Time ({num_mc_runs} MC runs)", fontsize=16)
    plt.tight_layout(rect=[0, 0, 1, 0.96])
    plt.savefig(figures_dir + "/filter_misalignment_errors")



    # Plot gyro scale factor error
    fig, axs = plt.subplots(3, 1, figsize=(10, 8), sharex=True)
    axis_labels = ['X-Axis [PPM]', 'Y-Axis [PPM]', 'Z-Axis [PPM]']

    for file_idx, hdf5_path in enumerate(hdf5_files):
        with h5py.File(hdf5_path, "r") as f:
            scale_factor_error = scale_factor_errors(f) * 1e6
            diag_cov           = f["/attitude_filter_app/covariance_diagonals"][:]
            filter_time_sec    = f["/attitude_filter_app/current_time_sec"][:]
 
        std_3_bounds = 3.0 * np.sqrt(diag_cov[:, 9:12]) * 1e6

        for i in range(3):
            axs[i].plot(filter_time_sec[1:], scale_factor_error[1:, i], linewidth=0.5, label="Errors" if file_idx == 0 else None)
        
            axs[i].plot(filter_time_sec[1:], std_3_bounds[1:, i], linewidth=3.0, color="red", label="3-Sigma Bounds" if file_idx == 0 else None)
            axs[i].plot(filter_time_sec[1:],-std_3_bounds[1:, i], linewidth=3.0, color="red", label=None)


    for i in range(3):
        axs[i].set_ylabel(axis_labels[i], fontsize=16)
        axs[i].legend(loc="upper right")
        axs[i].grid(True)
        # axs[i].set_ylim(-100, 100)

    axs[2].set_xlabel("Simulation Time (sec)", fontsize=16)
    fig.suptitle(f"Gyro Scale Factor Estimate Errors vs Simulation Time ({num_mc_runs} MC runs)", fontsize=16)
    plt.tight_layout(rect=[0, 0, 1, 0.96])
    plt.savefig(figures_dir + "/filter_scale_factor_errors")


def plot_residuals(hdf5_files):
    num_mc_runs = len(hdf5_files)

    # Plot residual
    fig, axs = plt.subplots(3, 1, figsize=(10, 8), sharex=True)
    axis_labels = ['X-Axis [deg]', 'Y-Axis [deg]', 'Z-Axis [deg]']

    for file_idx, hdf5_path in enumerate(hdf5_files):
        with h5py.File(hdf5_path, "r") as f:
            rot_vec_residual = f["/attitude_filter_app/rot_vec_residual"][:] * rad2deg
            filter_time_sec     = f["/attitude_filter_app/current_time_sec"][:]
 
        for i in range(3):
            axs[i].plot(filter_time_sec[1:], rot_vec_residual[1:, i], linewidth=0.5)


    for i in range(3):
        axs[i].set_ylabel(axis_labels[i], fontsize=16)
        axs[i].grid(True)
        # axs[i].set_ylim(-1, 1)

    axs[2].set_xlabel("Simulation Time (sec)", fontsize=16)
    fig.suptitle(f"Rotation Vector Residual vs Simulation Time ({num_mc_runs} MC runs)", fontsize=16)
    plt.tight_layout(rect=[0, 0, 1, 0.96])
    plt.savefig(figures_dir + "/filter_residuals")


plot_attitude_filter()
