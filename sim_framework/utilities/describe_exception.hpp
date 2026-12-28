#ifndef DESCRIBE_EXCEPTION_HPP
#define DESCRIBE_EXCEPTION_HPP

#include <exception>
#include <string>

#include <H5Cpp.h>

// The message of the exception being handled. Only call it inside a catch block.
// H5::Exception is not a std::exception, so it needs its own line
inline std::string describe_exception() {
    try { throw; } // Throws the same exception again so its type can be checked
    catch (const H5::Exception& exception)  { return "HDF5 error in " + exception.getFuncName() + ": " + exception.getDetailMsg(); }
    catch (const std::exception& exception) { return exception.what(); }
    catch (...)                             { return "Unknown exception"; }
}

#endif
