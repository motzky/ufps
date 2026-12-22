#pragma once

#include <cstddef>
#include <flat_map>
#include <inplace_vector>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <unordered_map>
#include <vector>

#include "animation/skeleton.h"
#include "graphics/mesh_data.h"
#include "utils/data_buffer.h"

struct ModelData
{
    std::string name;
    ufps::MeshData mesh_data;
    std::optional<std::string> albedo;
    std::optional<std::string> normal;
    std::optional<std::string> specular;
    std::optional<std::string> roughness;
    std::optional<std::string> ambient_occlusion;
    std::optional<std::string> emissive_color;
    float opacity;
    float emissive_intensity;
    std::optional<ufps::Skeleton> skeleton;
};

using VertexBoneMap = std::unordered_map<std::size_t, std::inplace_vector<ufps::Weight, 4zu>>;

auto load_model(std::string file_name, ufps::DataBufferView model_data, std::string format) -> std::tuple<std::string, std::vector<ModelData>>;