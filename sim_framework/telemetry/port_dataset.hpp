#ifndef PORT_DATASET_HPP
#define PORT_DATASET_HPP

#include <string>

#include "../data_logging/logger.hpp"
#include "../messaging/port_data.hpp"

// IoRegistry stores add_port_dataset<T> on every output port when it is declared,
// while the port's type is still known. A type the Logger cannot store fails to
// compile at that declaration
template<typename T>
void add_port_dataset(Logger& logger, const PortRecord& record, const std::string& group_path, double rate_hz) {
    const T& port_data = *static_cast<const T*>(record.data_ptr);

    logger.add_dataset(record.port_name, group_path, port_data, rate_hz);
}

#endif
