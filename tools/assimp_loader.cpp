#include "assimp_loader.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdint>
#include <optional>
#include <ranges>
#include <span>
#include <stack>
#include <string>
#include <tuple>
#include <unordered_map>
#include <vector>

#include <assimp/DefaultLogger.hpp>
#include <assimp/Importer.hpp>
#include <assimp/LogStream.hpp>
#include <assimp/Logger.hpp>
#include <assimp/postprocess.h>
#include <assimp/scene.h>

#include "animation/animation.h"
#include "animation/keyframe.h"
#include "animation/skeleton.h"
#include "core/clock.h"
#include "graphics/mesh_data.h"
#include "graphics/utils.h"
#include "graphics/vertex_data.h"
#include "log.h"
#include "math/matrix4.h"
#include "math/vector3.h"
#include "utils/data_buffer.h"
#include "utils/ensure.h"

namespace
{
    template <ufps::log::Level L>
    class AssimpLogStreamAdapter : public ::Assimp::LogStream
    {
    public:
        auto write(const char *msg) -> void override
        {
            auto s = std::string(msg);
            if (s.ends_with("\n"))
            {
                s = s.substr(0, s.length() - 1);
            }
            auto idx = s.find(',');
            if (idx > 0 && idx < 10)
            {
                idx = s.find("T", idx);
                s = s.substr(idx);
            }
            ufps::log::Print("{}", s);
        }
    };

    auto to_native(const ::aiVector3D &v) -> ufps::Vector3
    {
        return std::bit_cast<ufps::Vector3>(v);
    }

    auto to_native_quat(const ::aiQuaternion &q) -> ufps::Quaternion
    {
        return {q.x, q.y, q.z, q.w};
    }

    auto to_native_mat(const ::aiMatrix4x4 &m) -> ufps::Matrix4
    {
        return ufps::Matrix4::transpose(std::bit_cast<ufps::Matrix4>(m));
    }

    [[maybe_unused]] auto to_string(::aiTextureType type) -> std::string
    {
        const auto str = std::string{::aiTextureTypeToString(type)};
        return str;
    }

    auto get_texture_file_name(const ::aiMaterial *material, ::aiTextureType type) -> std::optional<std::string>
    {
        if (material->GetTextureCount(type) == 0)
        {
            // ufps::log::warn("no texture of type {} found", to_string(type));
            return std::nullopt;
        }

        auto path_str = ::aiString{};
        material->GetTexture(type, 0, &path_str);
        auto str = std::string{path_str.C_Str()};
        std::replace(str.begin(), str.end(), '\\', '/');
        const auto path = std::filesystem::path{str};
        const auto filename = path.filename();
        // ufps::log::debug("found texture: {} type: {}", filename.string(), to_string(type));

        if (filename.empty())
        {
            return std::nullopt;
        }
        return std::format("textures/{}", filename.string());
    }

    auto is_texture_type_implmented(::aiTextureType type) -> bool
    {
        switch (type)
        {
        case ::aiTextureType_BASE_COLOR:
        case ::aiTextureType_DIFFUSE:
        case ::aiTextureType_NORMAL_CAMERA:
        case ::aiTextureType_METALNESS:
        case ::aiTextureType_DIFFUSE_ROUGHNESS:
        case ::aiTextureType_AMBIENT_OCCLUSION:
        case ::aiTextureType_EMISSION_COLOR:
            return true;
        default:
            return false;
        }
    }

    auto dump_texture_types_of_material(const ::aiMaterial *const material, bool ignore_handled = true) -> void
    {
        for (int i = ::aiTextureType_NONE; i < ::aiTextureType_GLTF_METALLIC_ROUGHNESS; ++i)
        {
            auto type = static_cast<::aiTextureType>(i);
            if (ignore_handled && is_texture_type_implmented(type))
            {
                continue;
            }
            const auto cnt = material->GetTextureCount(type);
            if (cnt == 0)
            {
                continue;
            }
            if (ignore_handled)
            {
                ufps::log::warn("   UNHANDLED Texture type: {}, count: {}", ::aiTextureTypeToString(type), cnt);
                continue;
            }
            ufps::log::debug("   Texture type: {}, count: {}", ::aiTextureTypeToString(type), cnt);
        }
    }
}

auto load_skeleton(const ::aiScene *scene, const ::aiMesh *mesh, std::string name) -> std::optional<std::tuple<ufps::Skeleton, VertexBoneMap>>;

auto load_skeleton(const ::aiScene *scene, const ::aiMesh *mesh, std::string name) -> std::optional<std::tuple<ufps::Skeleton, VertexBoneMap>>
{
    ufps::log::info("trying to load skeleton: {}", name);

    auto stack = std::stack<std::tuple<const ::aiNode *, std::optional<std::size_t>>>{};
    stack.emplace(scene->mRootNode, std::nullopt);

    auto nodes = std::vector<ufps::Skeleton::Node>{};

    ufps::log::debug("found {} bones", mesh->mNumBones);

    const auto root_transform_mat = mesh->mNumBones == 0u ? ufps::Matrix4{} : to_native_mat(scene->mRootNode->mTransformation);
    // const auto root_transform_mat = ufps::Matrix4{};

    const auto bone_lookup = std::span{mesh->mBones, mesh->mNumBones};

    auto vertex_bone_map = VertexBoneMap{};

    do
    {
        const auto [node, parent] = stack.top();
        stack.pop();

        auto node_name = std::string_view{node->mName.C_Str()};

        ufps::log::debug("node: {}", node->mName.C_Str());

        auto bone = std::ranges::find_if(
            bone_lookup,
            [&](const auto *e)
            { return std::string_view{e->mName.C_Str()} == node_name; });

        const auto index = std::ranges::size(nodes);

        auto inverse_bind = ufps::Matrix4{};
        if (bone != std::ranges::cend(bone_lookup))
        {
            const auto bone_name = std::string{(*bone)->mName.C_Str()};
            ufps::log::debug("Adding bone '{}'", (*bone)->mName.C_Str());

            inverse_bind = to_native_mat((*bone)->mOffsetMatrix);

            const auto weights = std::span{(*bone)->mWeights, (*bone)->mNumWeights};
            for (const auto &[vertex_index, weight] : weights)
            {
                vertex_bone_map[vertex_index].emplace_back(index, weight);
            }
        }

        nodes.push_back({
            .name = std::string{node_name},
            .bind_local = (std::ranges::size(nodes) == 0 ? root_transform_mat : ufps::Matrix4{}) * to_native_mat(node->mTransformation),
            .inverse_bind = inverse_bind,
            .parent = parent,
        });

        stack.push_range(
            std::span{node->mChildren, node->mNumChildren} |
            std::views::transform([index](const auto *e)
                                  { return std::make_tuple(e, index); }));
    } while (!std::ranges::empty(stack));

    auto animations = ufps::StringUnorderedMap<ufps::Animation>{};

    const auto assimp_animations = std::span{scene->mAnimations, scene->mNumAnimations};
    for (const auto *animation : assimp_animations)
    {
        const auto animation_name = std::string{animation->mName.C_Str()};
        const auto frame_duration = std::chrono::duration<float>(1.f / animation->mTicksPerSecond);
        const auto frame_count = static_cast<std::uint32_t>(std::ceil(animation->mDuration));

        ufps::log::debug("animation: {}, frame duration: {}, duration: {}", animation_name, frame_duration, frame_count);

        auto keyframe_data = ufps::Animation::KeyframeData{};

        const auto channels = std::span{animation->mChannels, animation->mNumChannels};
        for (const auto *channel : channels)
        {
            const auto name = std::string_view{channel->mNodeName.C_Str()};
            const auto node = std::ranges::find(nodes, name, &ufps::Skeleton::Node::name);
            contract_assert(node != std::ranges::cend(nodes));

            if (channel->mNumPositionKeys != channel->mNumRotationKeys ||
                channel->mNumPositionKeys != channel->mNumScalingKeys)
            {
                ufps::log::debug("skipping channel due to key count mismatch: {}::{}", animation_name, name);
                continue;
            }

            const auto keyframes =
                std::views::zip_transform(
                    [](const auto &pos, const auto &rot, const auto &scale)
                    {
                        return ufps::Keyframe{.transform = {to_native(pos.mValue), to_native(scale.mValue), to_native_quat(rot.mValue)}}; //
                    },                                                                                                                    //
                    std::span{channel->mPositionKeys, channel->mNumPositionKeys},                                                         //
                    std::span{channel->mRotationKeys, channel->mNumRotationKeys},                                                         //
                    std::span{channel->mScalingKeys, channel->mNumScalingKeys}) |
                std::ranges::to<std::vector>();

            keyframe_data[std::string{name}] = std::move(keyframes);
        }

        animations.emplace(
            animation_name,
            ufps::Animation{animation_name, std::move(keyframe_data), std::chrono::duration_cast<ufps::Duration>(frame_duration), frame_count});
    }

    return std::ranges::empty(nodes)
               ? std::nullopt
               : std::make_optional(std::make_tuple(ufps::Skeleton{name, std::move(nodes), std::move(animations)}, std::move(vertex_bone_map)));
}

auto load_model(std::string file_name, ufps::DataBufferView model_data, std::string format) -> std::tuple<std::string, std::vector<ModelData>>
{
    if (ufps::config::log_assimp)
    {
        [[maybe_unused]] static auto *logger = []()
        {
            ::Assimp::DefaultLogger::create("", ::Assimp::Logger::VERBOSE);
            auto *logger = ::Assimp::DefaultLogger::get();

            logger->attachStream(new AssimpLogStreamAdapter<ufps::log::Level::ERROR>{}, ::Assimp::Logger::Err);
            logger->attachStream(new AssimpLogStreamAdapter<ufps::log::Level::WARN>{}, ::Assimp::Logger::Warn);
            // logger->attachStream(new AssimpLogStreamAdapter<ufps::log::Level::INFO>{}, ::Assimp::Logger::Info);

            return logger;
        }();
    }

    auto flags = ::aiPostProcessSteps::aiProcess_Triangulate |
                 ::aiPostProcessSteps::aiProcess_FlipUVs |
                 ::aiPostProcessSteps::aiProcess_CalcTangentSpace |
                 ::aiPostProcessSteps::aiProcess_LimitBoneWeights;

    if (file_name == "SciFiRifle01_1.fbx")
    {
        flags |= ::aiPostProcessSteps::aiProcess_PreTransformVertices;
    }

    auto importer = ::Assimp::Importer{};
    auto *scene = importer.ReadFileFromMemory(
        model_data.data(),
        model_data.size(),
        flags,
        format.c_str());

    ufps::ensure(scene != nullptr, "failed to parse assimp scene");

    const auto loaded_meshes = std::span<::aiMesh *>(scene->mMeshes, scene->mMeshes + scene->mNumMeshes);
    const auto materials = std::span<::aiMaterial *>(scene->mMaterials, scene->mMaterials + scene->mNumMaterials);

    if (ufps::config::log_assimp)
    {
        ufps::log::info("found {} meshes, {} materials {} lights", loaded_meshes.size(), materials.size(), scene->mNumLights);
    }

    const auto model_name = file_name.empty() ? std::string{loaded_meshes.front()->mName.C_Str()} : file_name;

    auto models = std::vector<ModelData>{};

    auto sub_mesh_names = std::unordered_set<std::string>{};

    for (const auto &[index, mesh] : loaded_meshes | std::views::enumerate)
    {
        ufps::log::info("found mesh: {}", mesh->mName.C_Str());

        auto mesh_name = std::string{mesh->mName.C_Str()};
        if (sub_mesh_names.contains(mesh_name))
        {
            mesh_name = std::format("{}_{}", mesh_name, index);
        }

        sub_mesh_names.insert(mesh_name);

        if (mesh->mMaterialIndex >= scene->mNumMaterials)
        {
            ufps::log::warn("mesh {} has invalid material index: {}", mesh->mName.C_Str(), index);
            continue;
        }

        const auto *material = scene->mMaterials[mesh->mMaterialIndex];
        ufps::log::info("found material: {}", material->GetName().C_Str());

        const auto base_color_count = material->GetTextureCount(::aiTextureType_BASE_COLOR);
        const auto diffuse_color_count = material->GetTextureCount(::aiTextureType_DIFFUSE);
        if (base_color_count != 1 && diffuse_color_count == 0)
        {
            if (ufps::config::log_assimp)
            {
                dump_texture_types_of_material(material, false);
            }

            ufps::log::warn("unsupported base color count: {}", base_color_count);
            continue;
        }

        if (ufps::config::log_assimp)
        {
            dump_texture_types_of_material(material, false);
        }

        const auto albedo_filename =
            diffuse_color_count > 0 ? get_texture_file_name(material, ::aiTextureType_DIFFUSE) : get_texture_file_name(material, ::aiTextureType_BASE_COLOR);

        auto normal_filename = get_texture_file_name(material, ::aiTextureType_NORMAL_CAMERA);
        if (!normal_filename)
        {
            normal_filename = get_texture_file_name(material, ::aiTextureType_NORMALS);
        }
        auto specular_filename = get_texture_file_name(material, ::aiTextureType_METALNESS);
        if (!specular_filename)
        {
            specular_filename = get_texture_file_name(material, ::aiTextureType_SHININESS);
        }
        auto roughness_filename = get_texture_file_name(material, ::aiTextureType_DIFFUSE_ROUGHNESS);
        auto ao_filename = get_texture_file_name(material, ::aiTextureType_AMBIENT_OCCLUSION);
        auto emissive_filename = get_texture_file_name(material, ::aiTextureType_EMISSION_COLOR);
        if (!emissive_filename)
        {
            emissive_filename = get_texture_file_name(material, ::aiTextureType_EMISSIVE);
        }

        auto opacity = 1.0f;
        if (material->Get(AI_MATKEY_OPACITY, opacity) != AI_SUCCESS)
        {
            opacity = 1.f;
        }

        if (opacity < 1.f)
        {
            ufps::log::debug("Opacity: {}", opacity);
            auto refracti = 1.f;
            if (material->Get(AI_MATKEY_REFRACTI, refracti) == AI_SUCCESS)
            {
                ufps::log::debug("Refract idx: {}", refracti);
            }
        }

        auto glossiness = 0.0f;
        if (specular_filename && material->Get(AI_MATKEY_GLOSSINESS_FACTOR, glossiness) == AI_SUCCESS)
        {
            ufps::log::warn("Material has a metallic texture, but also glossiness of {}", glossiness);
        }

        auto emissive_intensity = 0.f;
        if (emissive_filename)
        {
            if (material->Get(AI_MATKEY_EMISSIVE_INTENSITY, emissive_intensity) != AI_SUCCESS || emissive_intensity < 0.0001)
            {
                // use default value if value is not set
                emissive_intensity = 1.f;
            }
        }

        const auto positions = std::span<::aiVector3D>{mesh->mVertices, mesh->mVertices + mesh->mNumVertices} | std::views::transform(to_native);
        const auto normals = std::span<::aiVector3D>{mesh->mNormals, mesh->mNormals + mesh->mNumVertices} | std::views::transform(to_native);
        const auto tangents = std::span<::aiVector3D>{mesh->mTangents, mesh->mTangents + mesh->mNumVertices} | std::views::transform(to_native);
        const auto bitangents = std::span<::aiVector3D>{mesh->mBitangents, mesh->mBitangents + mesh->mNumVertices} | std::views::transform(to_native);

        const auto uvs =
            std::span<::aiVector3D>{mesh->mTextureCoords[0], mesh->mTextureCoords[0] + mesh->mNumVertices} |
            std::views::transform([](const auto &v)
                                  { return ufps::UV{.s = v.x, .t = v.y}; });

        auto indices =
            std::span<::aiFace>{mesh->mFaces, mesh->mFaces + mesh->mNumFaces} |
            std::views::transform([](const auto &f)
                                  { return std::span<std::uint32_t>{f.mIndices, f.mIndices + f.mNumIndices}; }) |
            std::views::join |
            std::ranges::to<std::vector>();

        auto weights = std::vector<std::array<ufps::Weight, 4zu>>(std::ranges::size(positions));

        auto skeleton = std::optional<ufps::Skeleton>{};
        if (auto skeleton_data = load_skeleton(scene, mesh, mesh->mName.C_Str()); skeleton_data)
        {
            auto &[loaded_skeleton, vertex_bone_map] = *skeleton_data;
            skeleton.emplace(std::move(loaded_skeleton));

            for (const auto &[vertex_index, bone_weights] : vertex_bone_map)
            {
                contract_assert(vertex_index < std::ranges::size(weights));

                auto current_weights = std::span{std::ranges::data(weights[vertex_index]), std::ranges::size(weights[vertex_index])};

                auto end = std::ranges::copy(bone_weights, std::ranges::begin(current_weights));
                std::ranges::for_each(end.out, std::ranges::end(current_weights), [](auto &e)
                                      { e.weight = 0.f; });

                // const auto total_weight = std::ranges::fold_left(
                //     current_weights,
                //     0.f,
                //     [](const auto a, const auto &b)
                //     { return a + b.weight; });
                // ufps::log::debug("mesh: {}, abs(total_weight - 1): {}, total_weight: {}", mesh->mName.C_Str(), std::abs(total_weight - 1.f), total_weight);
                // contract_assert(std::abs(total_weight - 1.f) <= 0.05f);
            }
        }

        auto model = ModelData{
            .name = std::move(mesh_name),
            .mesh_data = {.vertices = vertices(positions, normals, tangents, bitangents, uvs, weights),
                          .indices = std::move(indices)},
            .albedo = std::nullopt,
            .normal = std::nullopt,
            .specular = std::nullopt,
            .roughness = std::nullopt,
            .ambient_occlusion = std::nullopt,
            .emissive_color = std::nullopt,
            .opacity = opacity,
            .emissive_intensity = emissive_intensity,
            .skeleton = std::move(skeleton),
        };

        if (albedo_filename.has_value())
        {
            model.albedo = *albedo_filename;
        }
        if (normal_filename.has_value())
        {
            model.normal = *normal_filename;
        }
        if (specular_filename.has_value())
        {
            model.specular = *specular_filename;
        }
        if (roughness_filename.has_value())
        {
            model.roughness = *roughness_filename;
        }
        if (ao_filename.has_value())
        {
            model.ambient_occlusion = *ao_filename;
        }
        if (emissive_filename.has_value())
        {
            model.emissive_color = *emissive_filename;
        }

        models.push_back(std::move(model));
    }

    return {model_name, std::move(models)};
}