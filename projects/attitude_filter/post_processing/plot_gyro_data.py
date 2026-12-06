import h5py
import math
import matplotlib.pyplot as plt

from plot_utilities import app_time_sec, figures_dir, find_hdf5_files, tlm_level

rad2deg = 180.0 / math.pi


def plot_gyro_data():
    hdf5_files  = find_hdf5_files()
    num_mc_runs = len(hdf5_files)
    level       = tlm_level(hdf5_files[0], "gyro_app")

    if level == "off":
        return

    plt.style.use('dark_background')


    # Plot measured delta angles
    fig, axs = plt.subplots(3, 1, figsize=(10, 8), sharex=True)
    axis_labels = ['X-Axis [deg]', 'Y-Axis [deg]', 'Z-Axis [deg]']

    for file_idx, hdf5_path in enumerate(hdf5_files):
        with h5py.File(hdf5_path, "r") as f:
            delta_theta_data = f["/gyro_app/measured_delta_angles"][:]
            sim_time_sec     = app_time_sec(f, "gyro_app")

        for i in range(3):
            axs[i].plot(sim_time_sec[1:], delta_theta_data[1:, i] * rad2deg, linewidth=0.5)


    for i in range(3):
        axs[i].set_ylabel(axis_labels[i], fontsize=16)
        axs[i].grid(True)

    axs[2].set_xlabel("Simulation Time (sec)", fontsize=16)
    fig.suptitle(f"Gyro Measured Delta Angles vs Simulation Time ({num_mc_runs} MC runs)", fontsize=16)
    plt.tight_layout(rect=[0, 0, 1, 0.96])
    plt.savefig(figures_dir + "/gyro_meas_delta_angles")


    # The rest are tlm_debug ports
    if level != "debug":
        return


    # Plot gyro biases
    fig, axs = plt.subplots(3, 1, figsize=(10, 8), sharex=True)
    axis_labels = ['X-Biases [deg/s]', 'Y-Biases [deg/s]', 'Z-Biases [deg/s]']

    for file_idx, hdf5_path in enumerate(hdf5_files):
        with h5py.File(hdf5_path, "r") as f:
            rate_biases     = f["/gyro_app/rate_biases"][:]
            sim_time_sec     = app_time_sec(f, "gyro_app")

        for i in range(3):
            axs[i].plot(sim_time_sec[1:], rate_biases[1:, i] * rad2deg, linewidth=0.5)


    for i in range(3):
        axs[i].set_ylabel(axis_labels[i], fontsize=16)
        axs[i].grid(True)

    axs[2].set_xlabel("Simulation Time (sec)", fontsize=16)
    fig.suptitle(f"Gyro Rate Biases vs Simulation Time ({num_mc_runs} MC runs)", fontsize=16)
    plt.tight_layout(rect=[0, 0, 1, 0.96])
    plt.savefig(figures_dir + "/gyro_rate_biases")


    # Plot gyro misalignments
    fig, axs = plt.subplots(3, 1, figsize=(10, 8), sharex=True)
    axis_labels = ['X-Axis [deg]', 'Y-Axis [deg]', 'Z-Axis [deg]']

    for file_idx, hdf5_path in enumerate(hdf5_files):
        with h5py.File(hdf5_path, "r") as f:
            misalignments    = f["/gyro_app/misalignments"][:]
            sim_time_sec     = app_time_sec(f, "gyro_app")

        for i in range(3):
            axs[i].plot(sim_time_sec[1:], misalignments[1:, i] * rad2deg, linewidth=0.5)


    for i in range(3):
        axs[i].set_ylabel(axis_labels[i], fontsize=16)
        axs[i].grid(True)

    axs[2].set_xlabel("Simulation Time (sec)", fontsize=16)
    fig.suptitle(f"Gyro Misalignments vs Simulation Time ({num_mc_runs} MC runs)", fontsize=16)
    plt.tight_layout(rect=[0, 0, 1, 0.96])
    plt.savefig(figures_dir + "/gyro_misalignments")


    # Plot gyro scale factors
    fig, axs = plt.subplots(3, 1, figsize=(10, 8), sharex=True)
    axis_labels = ['X-Axis [PPM]', 'Y-Axis [PPM]', 'Z-Axis [PPM]']

    for file_idx, hdf5_path in enumerate(hdf5_files):
        with h5py.File(hdf5_path, "r") as f:
            scale_factors    = f["/gyro_app/scale_factors"][:]
            sim_time_sec     = app_time_sec(f, "gyro_app")

        for i in range(3):
            axs[i].plot(sim_time_sec[1:], scale_factors[1:, i] * 1e6, linewidth=0.5)


    for i in range(3):
        axs[i].set_ylabel(axis_labels[i], fontsize=16)
        axs[i].grid(True)

    axs[2].set_xlabel("Simulation Time (sec)", fontsize=16)
    fig.suptitle(f"Gyro Scale Factors vs Simulation Time ({num_mc_runs} MC runs)", fontsize=16)
    plt.tight_layout(rect=[0, 0, 1, 0.96])
    plt.savefig(figures_dir + "/gyro_scale_factors")


    # Plot total gyro errors
    fig, axs = plt.subplots(3, 1, figsize=(10, 8), sharex=True)
    axis_labels = ['X-Axis [deg]', 'Y-Axis [deg]', 'Z-Axis [deg]']

    for file_idx, hdf5_path in enumerate(hdf5_files):
        with h5py.File(hdf5_path, "r") as f:
            total_error  = f["/gyro_app/total_delta_angle_error"][:]
            sim_time_sec = app_time_sec(f, "gyro_app")

        for i in range(3):
            axs[i].plot(sim_time_sec[1:], total_error[1:, i] * rad2deg, linewidth=0.5)


    for i in range(3):
        axs[i].set_ylabel(axis_labels[i], fontsize=16)
        axs[i].grid(True)

    axs[2].set_xlabel("Simulation Time (sec)", fontsize=16)
    fig.suptitle(f"Gyro Delta Angle Total Error vs Simulation Time ({num_mc_runs} MC runs)", fontsize=16)
    plt.tight_layout(rect=[0, 0, 1, 0.96])
    plt.savefig(figures_dir + "/gyro_total_error")


plot_gyro_data()
