#include <filesystem>
#include <fstream>
#include <ranges>
#include <span>
#include <unordered_map>
#include <unordered_set>

#include <yaml-cpp/yaml.h>

#include "animation/skeleton.h"
#include "core/manifest_descriptions.h"
#include "graphics/utils.h"
#include "log.h"
#include "resources/file_resource_loader.h"
#include "serialization/yaml_serializer.h"
#include "utils/compress.h"
#include "utils/ensure.h"
#include "utils/string_unordered_map.h"

#include "assimp_loader.h"

namespace
{
    auto format_size(std::size_t size, std::uint16_t base = 1000) -> std::string
    {
        auto num = 0.f;
        auto prefix = "";

        auto fsize = static_cast<float>(size);

        if (fsize < base)
        {
            num = fsize;
        }
        else if (fsize < base * base)
        {
            prefix = "K";
            num = fsize / base;
        }
        else if (fsize < base * base * base)
        {
            prefix = "M";
            num = fsize / (base * base);
        }
        else if (fsize < base * base * base * base)
        {
            prefix = "G";
            num = fsize / (base * base * base);
        }
        else if (fsize < base * base * base * base * base)
        {
            prefix = "T";
            num = fsize / (base * base * base * base);
        }

        return std::format("{:.1f} {}", num, prefix);
    }
    auto format_file_size(std::size_t size) -> std::string
    {
        auto num = 0.f;
        auto postfix = "Bytes";
        auto base = std::uint16_t{1024};

        auto fsize = static_cast<float>(size);

        if (fsize < base)
        {
            num = fsize;
        }
        else if (fsize < base * base)
        {
            postfix = "KiB";
            num = fsize / base;
        }
        else if (fsize < base * base * base)
        {
            postfix = "MiB";
            num = fsize / (base * base);
        }
        else if (fsize < base * base * base * base)
        {
            postfix = "GiB";
            num = fsize / (base * base * base);
        }
        else if (fsize < base * base * base * base * base)
        {
            postfix = "TiB";
            num = fsize / (base * base * base * base);
        }

        return std::format("{:.1f} {}", num, postfix);
    }

    auto get_real_texture_file_name(ufps::ResourceLoader &resource_loader, std::string t) -> std::string
    {
        if (!resource_loader.has_resource(t))
        {
            auto pos = t.find(".png");
            if (pos == std::string::npos)
            {
                pos = t.find(".tga");
            }
            if (pos != std::string::npos)
            {
                return t.replace(pos, 4uz, ".dds");
            }
        }

        return t;
    }

    auto insert_name_if_not_emtpy(std::unordered_set<std::string> &texture_names, std::string texture) -> void
    {
        if (texture.empty())
        {
            return;
        }

        texture_names.insert(texture);
    }

    template <class T>
    auto write_blob(const T &data, const std::filesystem::path &output_blobs_dir, std::string_view file_name) -> void
    {
        const auto compressed_data = ufps::compress(std::as_bytes(std::span(std::ranges::data(data), std::ranges::size(data))));
        ufps::ensure(compressed_data);

        const auto data_path = output_blobs_dir / file_name;
        auto data_file = std::ofstream{data_path, std::ios::binary};
        data_file.write(reinterpret_cast<const char *>(compressed_data->data()), compressed_data->size());

        ufps::log::info(
            "wrote {}, data: {}, compressed: {}, filesize: {}, compression ratio: {:.2f}%",
            data_path,
            format_size(std::ranges::size(data) * sizeof(T)),
            format_size(compressed_data->size()),
            format_file_size(compressed_data->size()),
            100.f * compressed_data->size() / (std::ranges::size(data) * sizeof(T)));
    }
}

auto main(int argc, char **argv) -> int
{
    try
    {
        ufps::ensure(argc >= 2, "usage: ./resource_packer output_dir dir1 [dir2 ...]");

        auto resource_dirs = std::views::iota(2, argc) |
                             std::views::transform([&](int i)
                                                   { return std::filesystem::path{argv[i]}; }) |
                             std::ranges::to<std::vector>();

        const auto output_asset_dir = std::filesystem::path{argv[1]} / "build_assets";
        std::filesystem::create_directories(output_asset_dir);

        const auto output_blobs_dir = output_asset_dir / "blobs";
        std::filesystem::create_directories(output_blobs_dir);

        const auto output_configs_dir = output_asset_dir / "configs";
        std::filesystem::create_directories(output_configs_dir);

        ufps::log::info("packing resources fbx files");

        auto resource_loader = ufps::FileResourceLoader{resource_dirs};
        auto models = resource_loader.resources("models") |
                      std::views::filter([](const auto &e)
                                         { return e.ends_with(".fbx"); });

        auto vertex_offset = 0zu;
        auto index_offset = 0zu;
        auto vertex_data = std::vector<ufps::VertexData>{};
        auto index_data = std::vector<std::uint32_t>{};

        auto skeleton_data = std::vector<ufps::Skeleton::Node>{};

        auto texture_names = std::unordered_set<std::string>{
            "textures/default_BaseColor.dds",
            "textures/default_Normal.dds",
            "textures/default_Metallic.dds",
            "textures/default_Roughness.dds",
            "textures/default_AO.dds",
            "textures/default_Emissive.dds",
            "textures/bullet_hole1.dds",
            "textures/bullet_hole2.dds",
            "textures/bullet_hole3.dds",
            "textures/bullet_hole4.dds",
        };

        auto model_manifest = ufps::ModelManifestDescription{};
        auto texture_manifest = ufps::TextureManifestDescription{};
        auto skeleton_manifest = ufps::SkeletonManifestDescription{};

        for (const auto &m : models)
        {
            ufps::log::debug("found model resource: {}", m);
            const auto path = std::filesystem::path{m};

            const auto &[name, sub_models] = load_model(path.filename().string(), resource_loader.load_data_buffer(m), "fbx");

            if (sub_models.empty())
            {
                ufps::log::warn("model {} has no submodels, skipping", name);
                continue;
            }

            for (const auto &[_, _1, _2, _3, _4, _5, _6, _7, _8, _9, skeleton] : sub_models)
            {
                if (skeleton)
                {
                    auto animations =
                        skeleton->animation_names() |
                        std::views::transform(
                            [&](const auto e)
                            {
                                ufps::log::debug("animation name {}", e);
                                const auto &animation = skeleton->animation(e);
                                auto keyframe_data =
                                    animation.node_names() |
                                    std::views::transform(
                                        [&](const auto node_name)
                                        {
                                            return std::make_pair(
                                                std::string{node_name},
                                                animation.keyframes(node_name) |
                                                    std::views::transform(
                                                        [](const auto &kf)
                                                        {
                                                            return ufps::KeyframeManifest{
                                                                .position = kf.transform.position,
                                                                .rotation = kf.transform.rotation,
                                                                .scale = kf.transform.scale,
                                                            };
                                                        }) |
                                                    std::ranges::to<std::vector>());
                                        }) |
                                    std::ranges::to<ufps::StringUnorderedMap<std::vector<ufps::KeyframeManifest>>>();
                                return std::make_pair(
                                    std::string{e},
                                    ufps::AnimationManifest{
                                        .frame_duration = animation.frame_duration(),
                                        .frame_count = animation.frame_count(),
                                        .keyframes = std::move(keyframe_data),
                                    });
                            }) |
                        std::ranges::to<ufps::StringUnorderedMap<ufps::AnimationManifest>>();

                    const auto nodes = skeleton->nodes();
                    skeleton_manifest.skeletons[std::string{skeleton->name()}] = ufps::SkeletonManifest{
                        .offset = std::ranges::size(skeleton_data),
                        .size = std::ranges::size(nodes),
                        .animations = std::move(animations),
                    };
                    skeleton_data.append_range(nodes);
                }
            }

            model_manifest.models[name] =
                sub_models |
                std::views::transform(
                    [&](const auto &model)
                    {
                        const auto &mesh_data = model.mesh_data;
                        const auto vertex_count = mesh_data.vertices.size();
                        const auto index_count = mesh_data.indices.size();

                        const auto albedo_name = model.albedo && !model.albedo->ends_with(".psd") ? get_real_texture_file_name(resource_loader, *model.albedo) : ""; // "textures/default_BaseColor.dds";

                        auto normal_name = std::string{};
                        auto normal_compressed = false;
                        if (model.normal)
                        {
                            normal_name = get_real_texture_file_name(resource_loader, *model.normal);
                            normal_compressed = !resource_loader.has_resource(*model.normal);
                        }
                        // else
                        // {
                        //     normal_name = "textures/default_Normal.dds";
                        //     normal_compressed = true;
                        // }

                        const auto specular_name = model.specular ? get_real_texture_file_name(resource_loader, *model.specular) : ""; // "textures/default_Metallic.dds";
                        const auto roughness_name = model.roughness ? get_real_texture_file_name(resource_loader, *model.roughness) : "";
                        auto ao_name = model.ambient_occlusion ? get_real_texture_file_name(resource_loader, *model.ambient_occlusion) : "";
                        const auto emissive_name = model.emissive_color ? get_real_texture_file_name(resource_loader, *model.emissive_color) : "";

                        insert_name_if_not_emtpy(texture_names, albedo_name);
                        insert_name_if_not_emtpy(texture_names, normal_name);
                        insert_name_if_not_emtpy(texture_names, specular_name);
                        insert_name_if_not_emtpy(texture_names, roughness_name);
                        if (ao_name.empty() && name == "Enemy1.fbx")
                        {
                            // if fbx was exported from Blender then AO name is empty, howerver
                            // <modelname>_AO.dds may yet exist on disk

                            ao_name = get_real_texture_file_name(resource_loader, "textures/Sci_Fi_Characters_01_Ao.dds");
                            // TODO
                            // if(resource_loader.has_resource(std::format("{}_AO.dds", name)))
                            // {
                            // }
                        }
                        insert_name_if_not_emtpy(texture_names, ao_name);
                        insert_name_if_not_emtpy(texture_names, emissive_name);

                        const auto res = ufps::ModelManifest{
                            .mesh_name = model.name,
                            .mesh_view =
                                {
                                    .vertex_offset = static_cast<std::uint32_t>(vertex_offset),
                                    .vertex_count = static_cast<std::uint32_t>(mesh_data.vertices.size()),
                                    .index_offset = static_cast<std::uint32_t>(index_offset),
                                    .index_count = static_cast<std::uint32_t>(mesh_data.indices.size()),
                                },
                            .albedo_texture = albedo_name,
                            .normal_texture = normal_name,
                            .specular_texture = specular_name,
                            .roughness_texture = roughness_name,
                            .ambient_occlusion_texture = ao_name,
                            .emissive_color_texture = emissive_name,
                            .normal_compressed = normal_compressed,
                            .opacity = model.opacity,
                            .emissive_intensity = model.emissive_intensity};

                        vertex_data.append_range(mesh_data.vertices);
                        index_data.append_range(mesh_data.indices);

                        vertex_offset += vertex_count;
                        index_offset += index_count;

                        return res;
                    }) |
                std::ranges::to<std::vector>();
        }

        const auto manifest_path = output_configs_dir / "model_manifest.yaml";
        auto manifest_file = std::ofstream{manifest_path};
        manifest_file << *ufps::yaml::serialize(model_manifest);

        const auto skeleton_manifest_path = output_configs_dir / "skeleton_manifest.yaml";
        auto skeleton_manifest_file = std::ofstream{skeleton_manifest_path};
        skeleton_manifest_file << *ufps::yaml::serialize(skeleton_manifest);

        ufps::log::info("finished packing models, packing textures");
        auto texture_blob = ufps::DataBuffer{};

        auto offset = 0zu;

        for (const auto &t : texture_names)
        {
            if (t.ends_with(".psd"))
            {
                ufps::log::debug("skipping Photoshop file {}", t);
                continue;
            }

            auto real_t = get_real_texture_file_name(resource_loader, t);
            const auto texture_data = resource_loader.load_data_buffer(real_t);
            const auto size = texture_data.size();

            texture_blob.append_range(std::as_bytes(std::span{texture_data.data(), size}));

            texture_manifest.textures[t] = {
                .offset = static_cast<std::uint32_t>(offset),
                .size = static_cast<std::uint32_t>(size),
                .is_srgb = t.contains("BaseColor") ||
                           t.contains("_BC") ||
                           (t.contains("Sci_Fi_Char") && t.contains("_Albedo")),
            };

            offset += size;
        }

        const auto texture_manifest_path = output_configs_dir / "texture_manifest.yaml";
        auto texture_manifest_file = std::ofstream{texture_manifest_path};
        texture_manifest_file << *ufps::yaml::serialize(texture_manifest);

        ufps::log::info("finished packing textures, writing to disk");

        write_blob(vertex_data, output_blobs_dir, "vertex_data.bin");
        write_blob(index_data, output_blobs_dir, "index_data.bin");
        write_blob(texture_blob, output_blobs_dir, "texture_data.bin");

        const auto skeleton_data_str = ufps::yaml::serialize(
            ufps::SkeletonNodeManifest{
                .nodes = std::move(skeleton_data),
            });
        ufps::ensure(skeleton_data_str);

        write_blob(*skeleton_data_str, output_blobs_dir, "skeleton_data.bin");
        // const auto data_path = output_blobs_dir / "skeleton_data.bin";
        // auto data_file = std::ofstream{data_path, std::ios::binary};
        // data_file.write(skeleton_data_str->data(), skeleton_data_str->size());
    }
    catch (const ufps::Exception &e)
    {
        ufps::log::error("error packing resources: {}", e.what());
        return 1;
    }
    catch (...)
    {
        ufps::log::error("unknown error packing resources");
        return 1;
    }
}