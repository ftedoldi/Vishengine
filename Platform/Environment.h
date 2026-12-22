#pragma once

#include <string>

/**
 * \brief The variables of the environment of the process.
 */
namespace VE::Environment {

/**
 * \brief Sets a variable, for this process and the libraries that it loads. Only while the program starts, when no
 *  other thread runs.
 * \param name The name of the variable.
 * \param value The new value. It replaces the one that the variable has.
 */
void Set(const std::string& name, const std::string& value);

}
