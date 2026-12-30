#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "animation/animation.h"
#include "animation/skeleton.h"
#include "graphics/mesh_view.h"
#include "math/quaternion.h"
#include "math/vector3.h"
#include "utils/string_unordered_map.h"

namespace ufps
{
    struct ModelManifest
    {
        std::string mesh_name;
        MeshView mesh_view;
        std::string albedo_texture;
        std::string normal_texture;
        std::string specular_texture;
        std::string roughness_texture;
        std::string ambient_occlusion_texture;
        std::string emissive_color_texture;
        bool normal_compressed;
        float opacity;
        float emissive_intensity;
    };

    struct ModelManifestDescription
    {
        StringUnorderedMap<std::vector<ModelManifest>> models;
    };

    struct TextureManifest
    {
        std::uint32_t offset;
        std::uint32_t size;
        bool is_srgb;
    };

    struct TextureManifestDescription
    {
        StringUnorderedMap<TextureManifest> textures;
    };

    struct KeyframeManifest
    {
        Vector3 position;
        Quaternion rotation;
        Vector3 scale;
    };

    struct AnimationManifest
    {
        Duration frame_duration;
        std::uint32_t frame_count;
        StringUnorderedMap<std::vector<KeyframeManifest>> keyframes;
    };

    struct SkeletonManifest
    {
        std::size_t offset;
        std::size_t size;
        StringUnorderedMap<AnimationManifest> animations;
    };

    struct SkeletonNodeManifest
    {
        std::vector<ufps::Skeleton::Node> nodes;
    };

    struct SkeletonManifestDescription
    {
        StringUnorderedMap<SkeletonManifest> skeletons;
    };
}