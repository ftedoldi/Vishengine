#include "GpuParticleShaders.h"

#include "Platform/Gpu/GpuCommands.h"

namespace VE::GpuParticle {

void Dispatch(GpuCommands& commands, const uint32_t count) {
    commands.Dispatch((count + GroupSize - 1) / GroupSize);
}

}
