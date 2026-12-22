#ifndef VE_COMPUTE_GROUPS_H
#define VE_COMPUTE_GROUPS_H

#ifdef __cplusplus
namespace VE::Compute {
#endif

/**
 * \brief How many invocations a group has in the shaders that work on one element in each. The same constant for the
 *  shaders and for C++.
 */
const int GroupSize = 64;

#ifdef __cplusplus
}
#endif

#endif
