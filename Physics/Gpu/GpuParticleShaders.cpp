#include "GpuParticleShaders.h"

namespace VE::GpuParticle {

void Dispatch(const uint32_t count) {
    glDispatchCompute((count + GroupSize - 1) / GroupSize, 1, 1);
    glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
}

}
