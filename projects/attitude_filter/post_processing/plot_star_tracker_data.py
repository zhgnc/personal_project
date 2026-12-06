import h5py
import math
import matplotlib.pyplot as plt

from plot_utilities import app_time_sec, figures_dir, find_hdf5_files, tlm_level

rad2deg  = 180.0 / math.pi
deg2asec = 3600.0


def plot_star_tracker_data():
    hdf5_files  = find_hdf5_files()
    num_mc_runs = len(hdf5_files)
    level       = tlm_level(hdf5_files[0], "star_tracker_app")

    if level == "off":
        return

    plt.style.use('dark_background')


    # Plot measured quaternions
    fig, axs = plt.subplots(4, 1, figsize=(10, 8), sharex=True)
    axis_labels = ['i', 'j', 'k', 'real']

    for file_idx, hdf5_path in enumerate(hdf5_files):
        with h5py.File(hdf5_path, "r") as f:
            q_meas       = f["/star_tracker_app/q_j2000_to_star_tracker_meas"][:]
            sim_time_sec = app_time_sec(f, "star_tracker_app")

        for i in range(4):
            axs[i].plot(sim_time_sec[1:], q_meas[1:, i], linewidth=0.5)


    for i in range(4):
        axs[i].set_ylabel(axis_labels[i], fontsize=16)
        axs[i].grid(True)

    axs[2].set_xlabel("Simulation Time (sec)", fontsize=16)
    fig.suptitle(f"Star Tracker Measured Quaternion vs Simulation Time ({num_mc_runs} MC runs)", fontsize=16)
    plt.tight_layout(rect=[0, 0, 1, 0.96])
    plt.savefig(figures_dir + "/star_tracker_meas_quats")


    # Plot star tracker valid flags
    fig, axs = plt.subplots(1, 1, figsize=(10, 8), sharex=True)
    axis_labels = ['Tracker Valid Flag [1 == Valid]']

    for file_idx, hdf5_path in enumerate(hdf5_files):
        with h5py.File(hdf5_path, "r") as f:
            valid_flag   = f["/star_tracker_app/measurement_valid"][:]
            sim_time_sec = app_time_sec(f, "star_tracker_app")

            axs.plot(sim_time_sec, valid_flag, linewidth=3.0, color="red")


    axs.set_ylabel(axis_labels, fontsize=16)
    axs.grid(True)

    axs.set_xlabel("Simulation Time (sec)", fontsize=16)
    fig.suptitle(f"Star Tracker Measurement Valid Flag vs Simulation Time ({num_mc_runs} MC runs)", fontsize=16)
    plt.tight_layout(rect=[0, 0, 1, 0.96])
    plt.savefig(figures_dir + "/star_tracker_meas_flag")


    # The rest are tlm_debug ports
    if level != "debug":
        return


    # Plot measurement error
    fig, axs = plt.subplots(3, 1, figsize=(10, 8), sharex=True)
    axis_labels = ['X-Axis [asec]', 'Y-Axis [asec]', 'Z-Axis [asec]']

    for file_idx, hdf5_path in enumerate(hdf5_files):
        with h5py.File(hdf5_path, "r") as f:
            error        = f["/star_tracker_app/measurement_error_rad"][:]
            sim_time_sec = app_time_sec(f, "star_tracker_app")

        for i in range(3):
            axs[i].plot(sim_time_sec[1:], error[1:, i] * rad2deg * deg2asec, linewidth=0.5)


    for i in range(3):
        axs[i].set_ylabel(axis_labels[i], fontsize=16)
        axs[i].grid(True)

    axs[2].set_xlabel("Simulation Time (sec)", fontsize=16)
    fig.suptitle(f"Star Tracker Measurement Error Per Axis vs Simulation Time ({num_mc_runs} MC runs)", fontsize=16)
    plt.tight_layout(rect=[0, 0, 1, 0.96])
    plt.savefig(figures_dir + "/star_tracker_meas_error")


plot_star_tracker_data()
