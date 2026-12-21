#pragma once

#include <string>

// The variables of the environment of the process.
namespace VE::Environment {

// Sets a variable for this process and the libraries that it loads. Not thread safe: only while the program starts.
void Set(const std::string& name, const std::string& value);

}
