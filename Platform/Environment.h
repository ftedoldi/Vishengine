#pragma once

#include <string>

/// @brief The variables of the environment of the process.
namespace VE::Environment {

/// @brief Sets a variable for this process and the libraries that it loads.
/// @pre No other thread runs yet: only while the program starts.
void Set(const std::string& name, const std::string& value);

}
