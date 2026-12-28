#include "logger.hpp"
#include "cpp_to_hdf5_type_mapping.hpp"

template<typename T>
void Logger::add_dataset(const std::string& dataset_name,
                         const std::string& full_group_path,
                         const T& data_reference,
                         const double record_rate_hz)
{
    std::lock_guard<std::recursive_mutex> lock(hdf5_mutex);

    if (dataset_count >= LoggerConfig::max_dataset_number) {
        throw std::runtime_error(
            "[Logger.tpp] The number of datasets exceeded the value of `max_dataset_number` in logger_config.hpp which is "
            + std::to_string(LoggerConfig::max_dataset_number) + " datasets"
        );
    }

    datasets[dataset_count] = create_dataset<T, buffer_length_config, false>(dataset_name, full_group_path, data_reference, record_rate_hz);
    dataset_count = dataset_count + 1;

    std::string full_path_to_dataset = full_group_path + "/" + dataset_name;
    write_attribute(full_path_to_dataset, "Logging Rate Hz", record_rate_hz);
};

template<typename T>
void Logger::add_event_dataset(const std::string& dataset_name, const std::string& full_group_path, const T& data_reference) {
    std::lock_guard<std::recursive_mutex> lock(hdf5_mutex);

    if (event_dataset_count >= LoggerConfig::max_event_dataset_number) {
        throw std::runtime_error(
            "[Logger.tpp] The number of event datasets exceeded the value of `max_event_dataset_number` in logger_config.hpp which is "
            + std::to_string(LoggerConfig::max_event_dataset_number) + " datasets"
        );
    }

    static_assert(std::is_same_v<T, bool> == false, "std::vector<bool> cannot be written to HDF5, log a uint8_t instead");

    constexpr double unused_rate_hz = 1.0; // Only log_data() uses a dataset's rate

    event_datasets[event_dataset_count] = create_dataset<T, LoggerConfig::event_buffer_start_length, true>(dataset_name, full_group_path, data_reference, unused_rate_hz);
    event_dataset_count = event_dataset_count + 1;
}

template<typename T, std::size_t buffer_length, bool buffer_can_grow>
std::unique_ptr<DatasetBase> Logger::create_dataset(const std::string& dataset_name, const std::string& full_group_path, const T& data_reference, const double record_rate_hz) {
    verify_group_exists(full_group_path);

    // [](const T*) {} ensures shared_ptr does not delete the referenced object
    std::shared_ptr<const T> data_pointer = std::shared_ptr<const T>(&data_reference, [](const T*) {});

    std::unique_ptr<DatasetBase> dataset  = std::make_unique<DatasetOverrides<T, buffer_length, buffer_can_grow>>(
            dataset_name, full_group_path, data_pointer, hdf5_file_ptr, record_rate_hz);

    dataset->create_dataset();

    return dataset;
}

template<typename T>
void Logger::write_attribute(const std::string& object_path,
                             const std::string& attribute_name,
                             const T& value)
{
    std::lock_guard<std::recursive_mutex> lock(hdf5_mutex);

    if (file_is_open == false) {
        open_file();
        file_is_open = true;
    }


    // Verify the group or dataset exists
    if (hdf5_file_ptr->nameExists(object_path) == false) {
        throw std::runtime_error("[logger.tpp] HDF5 object (group or dataset) does not exist: " + object_path);
    }


    // Get object info and open correct object type
    H5O_info2_t object_info{};
    unsigned fields = H5O_INFO_BASIC;  // only basic info (type, etc.)
    H5Oget_info_by_name3(hdf5_file_ptr->getId(), object_path.c_str(), &object_info, fields, H5P_DEFAULT);



    // H5::Group and H5::DataSet are different types so each object must be created
    // in each conditional statement separately. The helper function is created to
    // not have to duplicate code in both branches of the conditional depending on
    // if the H5 object was a group or a dataset
    if (object_info.type == H5O_TYPE_GROUP) {
        H5::Group group = hdf5_file_ptr->openGroup(object_path);
        write_attribute_to_generic_object(group, attribute_name, value);

    } else if (object_info.type == H5O_TYPE_DATASET) {
        H5::DataSet dataset = hdf5_file_ptr->openDataSet(object_path);
        write_attribute_to_generic_object(dataset, attribute_name, value);

    } else {
        throw std::runtime_error("Unsupported HDF5 object type: " + object_path);
    }
};

template<typename H5ObjType, typename T>
void Logger::write_attribute_to_generic_object(H5ObjType& obj, const std::string& attribute_name, const T& value) {
    std::lock_guard<std::recursive_mutex> lock(hdf5_mutex);

    // If the attribute already exists, HDF5 will throw an exception
    if (obj.attrExists(attribute_name)) {
        obj.removeAttr(attribute_name);
    }

    H5::DataType datatype = HDF5Type<T>::get();
    H5::DataSpace dataspace(H5S_SCALAR);

    // Vectors, matrices, quaternions, and rotation vectors keep their shape, like their datasets do
    constexpr std::size_t num_dims = DataTraits<T>::num_dimensions;

    if constexpr (num_dims > 0) {
        std::array<hsize_t, num_dims> shape = DataTraits<T>::dimension_sizes();
        dataspace = H5::DataSpace(num_dims, shape.data());
    }

    H5::Attribute attr = obj.createAttribute(attribute_name, datatype, dataspace);

    // Note, HDF5 writes std::strings by value to attributes and by reference for numerical types.
    // Without constexpr the compiler would try to compile both branches for all data types,
    // but since hdf5 cannot write a string by reference this would cause the compiler to fail
    if constexpr (std::is_same_v<T,std::string>)
        attr.write(datatype, value);
    else
        attr.write(datatype, &value);
}
