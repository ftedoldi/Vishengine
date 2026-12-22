// How many invocations a group has in the shaders that do one element in each: written once for GLSL and C++ (GpuCommands::DispatchFor).
#ifndef VE_COMPUTE_GROUPS_H
#define VE_COMPUTE_GROUPS_H

#ifdef __cplusplus
namespace VE::Compute {
#endif

const int GroupSize = 64;

#ifdef __cplusplus
}
#endif

#endif
