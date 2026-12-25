#include "MaterialTextures.h"

#include "Shaders/GlslShaders/Common/Bindings.h"

void VE::MaterialTextures::BindDiffuse(GpuCommands& commands, const MaterialAsset& material, const TextureStore& textures) {
    if (const auto* const diffuse{textures.Get(material.TextureDiffuse)}) {
        diffuse->Bind(commands, VE::Bindings::TextureDiffuseBinding);
    }
}

void VE::MaterialTextures::BindAll(GpuCommands& commands, const MaterialAsset& material, const TextureStore& textures) {
    BindDiffuse(commands, material, textures);
    if (const auto* const specular{textures.Get(material.TextureSpecular)}) {
        specular->Bind(commands, VE::Bindings::TextureSpecularBinding);
    }
}
