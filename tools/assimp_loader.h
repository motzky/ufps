#pragma once

#include <string>
#include <tuple>
#include <vector>

#include "graphics/mesh_data.h"
#include "utils/data_buffer.h"

struct ModelData
{
    ufps::MeshData mesh_data;
    std::optional<std::string> albedo;
    std::optional<std::string> normal;
    std::optional<std::string> specular;
    std::optional<std::string> roughness;
    std::optional<std::string> ambient_occlusion;
    std::optional<std::string> emissive_color;
    float opacity;
    float emissive_intensity;
};

auto load_model(std::string file_name, ufps::DataBufferView model_data, std::string format) -> std::tuple<std::string, std::vector<ModelData>>;