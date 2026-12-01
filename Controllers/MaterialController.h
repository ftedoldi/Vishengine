#pragma once

#include "../Material/Texture.h"

#include "glm/vec3.hpp"
#include "glm/vec4.hpp"

#include <ankerl/unordered_dense.h>

#include <cstdint>
#include <memory>
#include <vector>

struct MaterialData {
    std::vector<std::shared_ptr<Texture>> TexturesDiffuse{};
    std::vector<std::shared_ptr<Texture>> TexturesSpecular{};
    std::vector<std::shared_ptr<Texture>> TexturesNormal{};
    glm::vec4 ColorDiffuse{};
    glm::vec3 ColorSpecular{};
};

class MaterialController {
public:
    void AddMaterial(uint32_t meshID, MaterialData&& materialData);

    const MaterialData& GetMaterialData(uint32_t meshID) const;

    void UpdateMaterialData(uint32_t meshID, MaterialData&& materialData);

    // Incremented every time a material is added or changed.
    [[nodiscard]] uint64_t GetRevision() const { return _revision; }

private:
    uint64_t _revision{1};

    ankerl::unordered_dense::map<uint32_t, MaterialData> _materialIDToTexturesList{};
};
