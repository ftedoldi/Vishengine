#pragma once

#include <string>

/**
 * \brief The name of an entity, for the user. Change it with registry.patch(), so that the editor shows the new one.
 */
struct Name {
    std::string Value{};
};