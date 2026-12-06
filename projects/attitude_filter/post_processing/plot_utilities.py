import glob
import os

import h5py

script_dir  = os.path.dirname(os.path.abspath(__file__))
hdf5_folder = os.path.join(script_dir, "..", "results")
figures_dir = os.path.join(script_dir, "figures")


def find_hdf5_files():
    hdf5_files = sorted(glob.glob(os.path.join(hdf5_folder, "*.hdf5")))

    if not hdf5_files:
        raise FileNotFoundError(f"No HDF5 files found in folder: {hdf5_folder}")

    os.makedirs(figures_dir, exist_ok=True)

    return hdf5_files


# An app whose tlm_level is off has no group, or only a group holding attributes the app wrote itself
def tlm_level(hdf5_path, app_name):
    with h5py.File(hdf5_path, "r") as f:
        if app_name not in f:
            return "off"

        return f[app_name].attrs.get("tlm_level", "off")


# The recorder samples an app at every sim time that is a whole number of its tlm periods
def app_time_sec(f, app_name):
    sim_time_sec  = f["/sim/current_sim_time_sec"][:]
    sim_time_usec = f["/sim/current_sim_time_usec"][:]
    tlm_dt_usec   = int(1e6 / f[app_name].attrs["tlm_rate_hz"])

    return sim_time_sec[sim_time_usec % tlm_dt_usec == 0]
