#include "graphics/renderer.h"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <random>
#include <ranges>
#include <span>
#include <string_view>
#include <vector>

#include "core/camera.h"
#include "core/camera_manager.h"
#include "core/clock.h"
#include "core/light_manager.h"
#include "core/render_entity_manager.h"
#include "core/scene.h"
#include "graphics/buffer_writer.h"
#include "graphics/command_buffer.h"
#include "graphics/debug_layer.h"
#include "graphics/decal.h"
#include "graphics/mesh_manager.h"
#include "graphics/object_data.h"
#include "graphics/opengl.h"
#include "graphics/particle_manager.h"
#include "graphics/point_light.h"
#include "graphics/program.h"
#include "graphics/shader.h"
#include "graphics/texture.h"
#include "graphics/texture_data.h"
#include "graphics/texture_manager.h"
#include "graphics/utils.h"
#include "math/matrix4.h"
#include "resources/resource_loader.h"
#include "utils/auto_release.h"
#include "window.h"

using namespace std::literals;

namespace
{
    template <class T>
    struct AutoBind
    {
        AutoBind(T &obj)
            : obj{obj}
        {
            obj.bind();
        }
        ~AutoBind()
        {
            obj.unbind();
        }
        T &obj;
    };

    auto create_render_target(
        const std::vector<ufps::TextureFormat> color_formats,
        std::uint32_t width,
        std::uint32_t height,
        ufps::Sampler &sampler,
        std::string_view name) -> ufps::RenderTarget
    {
        auto &texture_manager = ufps::service<ufps::TextureManager>();

        const auto color_attachment_count = std::ranges::size(color_formats);

        auto color_attachments =
            std::views::iota(0u, color_attachment_count) |
            std::views::transform(
                [&](auto index)
                {
                    const auto color_attachment_texture_data = ufps::TextureData{
                        .width = width,
                        .height = height,
                        .format = color_formats[index],
                        .data = std::nullopt,
                        .is_compressed = false,
                    };

                    return ufps::Texture{color_attachment_texture_data, std::format("{}_{}_texture", name, index), sampler};
                }) |
            std::ranges::to<std::vector>();

        const auto first_index = texture_manager.add(std::move(color_attachments));

        const auto color_texture_bindless_handle_0 = texture_manager.texture(first_index)->bindless_handle();
        const auto color_texture_bindless_handle_1 = color_attachment_count > 1 ? texture_manager.texture(first_index + 1)->bindless_handle() : 0u;
        const auto color_texture_bindless_handle_2 = color_attachment_count > 2 ? texture_manager.texture(first_index + 2)->bindless_handle() : 0u;
        const auto color_texture_bindless_handle_3 = color_attachment_count > 3 ? texture_manager.texture(first_index + 3)->bindless_handle() : 0u;
        const auto color_texture_bindless_handle_4 = color_attachment_count > 4 ? texture_manager.texture(first_index + 4)->bindless_handle() : 0u;
        const auto color_texture_bindless_handle_5 = color_attachment_count > 5 ? texture_manager.texture(first_index + 5)->bindless_handle() : 0u;
        const auto color_texture_bindless_handle_6 = color_attachment_count > 6 ? texture_manager.texture(first_index + 6)->bindless_handle() : 0u;

        const auto depth_texture_data = ufps::TextureData{
            .width = width,
            .height = height,
            .format = ufps::TextureFormat::DEPTH24,
            .data = std::nullopt,
            .is_compressed = false,
        };

        auto depth_texture = ufps::Texture{depth_texture_data, std::format("{}_depth_texture", name), sampler};
        const auto depth_texture_index = texture_manager.add(std::move(depth_texture));

        auto fb = ufps::FrameBuffer{
            texture_manager.textures(std::views::iota(first_index, first_index + color_attachment_count) | std::ranges::to<std::vector>()),
            texture_manager.texture(depth_texture_index),
            std::format("{}_frame_buffer", name)};

        return {
            .fb = std::move(fb),
            .color_texture_bindless_handle_0 = color_texture_bindless_handle_0,
            .color_texture_bindless_handle_1 = color_texture_bindless_handle_1,
            .color_texture_bindless_handle_2 = color_texture_bindless_handle_2,
            .color_texture_bindless_handle_3 = color_texture_bindless_handle_3,
            .color_texture_bindless_handle_4 = color_texture_bindless_handle_4,
            .color_texture_bindless_handle_5 = color_texture_bindless_handle_5,
            .color_texture_bindless_handle_6 = color_texture_bindless_handle_6,
            .depth_texture_bindless_handle = texture_manager.texture(depth_texture_index)->bindless_handle(),
        };
    }

    auto create_sprite() -> ufps::Entity
    {
        return {"post_process_sprite", ufps::EntityType::STATIC, ufps::service<ufps::RenderEntityManager>()["sprite"], {}};
    }

    auto create_ssao_noise_texture(const ufps::Sampler &sampler) -> std::uint64_t
    {
        auto &texture_manager = ufps::service<ufps::TextureManager>();

        auto generator = std::mt19937{std::random_device{}()};
        auto distribution = std::uniform_real_distribution<float>{-1.f, 1.f};

        auto ssao_noise_data = ufps::DataBuffer{};

        for (auto i = 0u; i < 16u; ++i)
        {
            const auto x = distribution(generator);
            const auto y = distribution(generator);
            const auto z = 0.f;

            ssao_noise_data.push_back(static_cast<std::byte>((x * .5f + .5f) * 255.f));
            ssao_noise_data.push_back(static_cast<std::byte>((y * .5f + .5f) * 255.f));
            ssao_noise_data.push_back(static_cast<std::byte>((z * .5f + .5f) * 255.f));
        }

        const auto ssao_noise_texture_data = ufps::TextureData{
            .width = 4,
            .height = 4,
            .format = ufps::TextureFormat::RGB,
            .data = ssao_noise_data,
            .is_compressed = false,
        };

        auto tex = ufps::Texture{
            ssao_noise_texture_data,
            "ssao_noise_texture",
            sampler};

        const auto tex_index = texture_manager.add(std::move(tex));
        return texture_manager.texture(tex_index)->bindless_handle();
    }

    auto particle_buffer_size() -> std::size_t
    {
        const auto &pm = ufps::service<ufps::ParticleManager>();
        return pm.particles().size_bytes();
    }
}

namespace ufps
{
    Renderer::Renderer(const Window &window)
        : _window{window},
          _dummy_vao{0u, [](auto e)
                     { ::glDeleteVertexArrays(1, &e); }},
          _static_command_buffer{"gbuffer_static_command_buffer"},
          _dynamic_command_buffer{"gbuffer_dynamic_command_buffer"},
          _static_forward_transparency_command_buffer{"static_forward_transparency_command_buffer"},
          _dynamic_forward_transparency_command_buffer{"dynamic_forward_transparency_command_buffer"},
          _post_processing_command_buffer{"post_processing_command_buffer"},
          _gun_command_buffer{"gun_command_buffer"},
          _post_process_sprite{create_sprite()},
          _camera_buffer{sizeof(CameraData), "camera_buffer"},
          _light_buffer{1zu, "light_buffer"},
          _static_object_data_buffer{sizeof(ObjectData), "static_object_data_buffer"},
          _dynamic_object_data_buffer{sizeof(ObjectData), "dynamic_object_data_buffer"}, //
          _static_transparent_object_data_buffer{sizeof(ObjectData), "static_transparent_object_data_buffer"},
          _dynamic_transparent_object_data_buffer{sizeof(ObjectData), "dynamic_transparent_object_data_buffer"},                                                                                                   //
          _gun_object_data_buffer{sizeof(ObjectData), "gun_object_data_buffer"},                                                                                                                                   //
          _luminance_histogram_buffer{sizeof(std::uint32_t) * 256, "luminance_histogram_buffer"},                                                                                                                  //
          _average_luminance_buffer{sizeof(float), "average_luminance_buffer"},                                                                                                                                    //
          _ssao_samples_buffer{sizeof(Vector4) * 64, "ssao_samples_buffer"},                                                                                                                                       //
          _gbuffer_program{create_program("gbuffer_program"sv, "shaders/gbuffer.vert"sv, "gbuffer_vertex_shader"sv, "shaders/gbuffer.frag"sv, "gbuffer_fragement_shader"sv)},                                      //
          _light_pass_program{create_program("light_pass_program"sv, "shaders/light_pass.vert"sv, "light_pass_vertex_shader"sv, "shaders/light_pass.frag"sv, "light_pass_fragment_shader"sv)},                     //
          _forward_transparency_program{create_program("transparency_program"sv, "shaders/transparency.vert"sv, "transparency_vertex_shader"sv, "shaders/transparency.frag"sv, "transparency_fragment_shader"sv)}, //
          _tone_map_program{create_program("tone_map_program"sv, "shaders/tone_map.vert"sv, "tone_map_vertex_shader"sv, "shaders/tone_map.frag"sv, "tone_map_fragment_shader"sv)},                                 //
          _luminance_program{create_program("luminance_histogram_program"sv, "shaders/luminance_histogram.comp"sv, "luminance_history_compute")},
          _average_luminance_program{create_program("average_luminance_program"sv, "shaders/average_luminance.comp"sv, "average_luminance_compute")},
          _ssao_program{create_program("ssao_program"sv, "shaders/ssao.vert"sv, "ssao_vertex_shader"sv, "shaders/ssao.frag"sv, "ssao_fragement_shader"sv)},                                                                                                 //
          _ssao_blur_program{create_program("ssao_blur_program"sv, "shaders/ssao.vert"sv, "ssao_blur_vertex_shader"sv, "shaders/ssao_blur.frag"sv, "ssao_blur_fragement_shader"sv)},                                                                        //
          _chromatic_aberration_program{create_program("chromatic_aberration_program"sv, "shaders/chromatic_aberration.vert"sv, "chromatic_aberration_vertex_shader"sv, "shaders/chromatic_aberration.frag"sv, "chromatic_aberration_fragement_shader"sv)}, //
          _bloom_downsample_program{create_program("bloom_downsample_program"sv, "shaders/bloom_downsample.vert"sv, "bloom_downsample_vertex_shader"sv, "shaders/bloom_downsample.frag"sv, "bloom_downsample_fragement_shader"sv)},                         //
          _bloom_upsample_program{create_program("bloom_upsample_program"sv, "shaders/bloom_upsample.vert"sv, "bloom_upsample_vertex_shader"sv, "shaders/bloom_upsample.frag"sv, "bloom_upsample_fragement_shader"sv)},                                     //
          _bloom_mix_program{create_program("bloom_mix_program"sv, "shaders/bloom_mix.vert"sv, "bloom_mix_vertex_shader"sv, "shaders/bloom_mix.frag"sv, "bloom_mix_fragement_shader"sv)},                                                                   //
          _decal_program{create_program("decal_program"sv, "shaders/decal.vert"sv, "decal_vertex_shader"sv, "shaders/decal.frag"sv, "decal_fragement_shader"sv)},                                                                                           //
          _decal_buffer{100zu * sizeof(Decal), "decal_buffer"},
          _particle_program{create_program("particle_program"sv, "shaders/particle.vert"sv, "particle_vertex_shader"sv, "shaders/particle.frag"sv, "particle_fragment_shader"sv)},
          _particle_update_program{create_program("particle_update_program"sv, "shaders/particle.comp"sv, "particle_update_shader")},
          _particle_buffer{particle_buffer_size(), "particle_buffer"},
          _ssao_noise_sampler{FilterType::NEAREST, FilterType::NEAREST, WrapMode::REPEAT, WrapMode::REPEAT, "ssao_noise_sampler"}, //
          _ssao_noise_texture_bindless_handle{create_ssao_noise_texture(_ssao_noise_sampler)},                                     //
          _fb_sampler{FilterType::LINEAR, FilterType::LINEAR, WrapMode::CLAMP_TO_EDGE, WrapMode::CLAMP_TO_EDGE, "fb_sampler"},     //
          _gbuffer_rt{create_render_target(                                                                                        // 7u,
              {TextureFormat::RGBA16F, TextureFormat::RGBA16F, TextureFormat::RGBA32F, TextureFormat::RG16F, TextureFormat::RGB16F, TextureFormat::RGB16F, TextureFormat::RGB16F},
              window.width(), window.height(), _fb_sampler, "gbuffer")},                                                                                  //
          _light_pass_rt{create_render_target({TextureFormat::RGBA16F}, window.width(), window.height(), _fb_sampler, "light_pass")},                     //
          _forward_transparency_rt{create_render_target({TextureFormat::RGBA16F}, window.width(), window.height(), _fb_sampler, "forward_transparency")}, //
          _tone_map_rt{create_render_target({TextureFormat::RGBA16F}, window.width(), window.height(), _fb_sampler, "tone_map")},
          _ssao_rt{create_render_target({TextureFormat::RGBA16F}, window.width() / 2u, window.height() / 2u, _fb_sampler, "ssao")},
          _ssao_blur_rt{create_render_target({TextureFormat::RGBA16F}, window.width() / 2u, window.height() / 2u, _fb_sampler, "ssao")},
          _chromatic_aberration_rt{create_render_target({TextureFormat::RGBA16F}, window.width(), window.height(), _fb_sampler, "chromatic_aberration")},
          _bloom_mips{},
          _bloom_rt{create_render_target({TextureFormat::RGBA16F}, window.width(), window.height(), _fb_sampler, "bloom")},
          _final_fb{},
          _enable_post_processing{true},
          _debug_line_buffer{sizeof(LineData) * 2u, "line_data_buffer"},
          _debug_line_program{create_program("debug_lines_program",
                                             "shaders/line.vert",
                                             "line_vertex_shader",
                                             "shaders/line.frag",
                                             "line_fragment_shader")},
          _debug_light_program{create_program("debug_light_program",
                                              "shaders/debug_light.vert",
                                              "debug_light_vertex_shader",
                                              "shaders/debug_light.frag",
                                              "debug_light_fragment_shader")},
          _bone_buffer{sizeof(Matrix4), "bone_data_buffer"}

    {
        _post_processing_command_buffer.build(_post_process_sprite);

        ::glGenVertexArrays(1u, &_dummy_vao);
        ::glBindVertexArray(_dummy_vao);

        auto generator = std::mt19937{std::random_device{}()};
        auto distribution = std::uniform_real_distribution<float>{0.f, 1.f};

        auto ssao_samples = std::vector<Vector4>{};
        for (auto u = 0u; u < 64u; ++u)
        {
            auto sample = Vector3{
                distribution(generator) * 2.f - 1.f,
                distribution(generator) * 2.f - 1.f,
                distribution(generator)};
            sample = Vector3::normalize(sample);
            sample *= distribution(generator);

            auto scale = static_cast<float>(u) / 64.f;
            scale = std::lerp(.1f, 1.f, scale * scale);
            sample *= scale;

            ssao_samples.push_back(Vector4{sample, 0.f});
        }

        _ssao_samples_buffer.write(std::as_bytes(std::span{ssao_samples.data(), ssao_samples.size()}), 0u);

        static constexpr auto bloom_mip_count = 5u;
        for (auto i = 0u; i < bloom_mip_count; ++i)
        {
            const auto scale = std::pow(0.5, static_cast<float>((i + 1u)));
            _bloom_mips.push_back(
                create_render_target(
                    {TextureFormat::RGB16F},
                    window.width() * scale,
                    window.height() * scale,
                    _fb_sampler,
                    std::format("bloom_mip_{}", i)));
        }

        _post_processing_command_buffer.build(_post_process_sprite);

        const auto &pm = service<ParticleManager>();
        _particle_buffer.write(std::as_bytes(pm.particles()), 0zu);

        // ::glFrontFace(GL_CCW);
        // ::glCullFace(GL_BACK);
        ::glEnable(GL_CULL_FACE);
    }

    auto Renderer::create_program(
        std::string_view program_name,
        std::string_view vertex_path,
        std::string_view vertex_name,
        std::string_view fragment_path,
        std::string_view fragment_name) -> ufps::Program
    {
        auto &rl = ufps::service<ufps::ResourceLoader>();

        const auto sample_vert = ufps::Shader{rl.load_string(vertex_path), ufps::ShaderType::VERTEX, vertex_name};
        const auto sample_frag = ufps::Shader{rl.load_string(fragment_path), ufps::ShaderType::FRAGMENT, fragment_name};

        return ufps::Program{sample_vert, sample_frag, program_name};
    }

    auto Renderer::create_program(
        std::string_view program_name,
        std::string_view compute_path,
        std::string_view compute_name) -> ufps::Program
    {
        auto &rl = ufps::service<ufps::ResourceLoader>();

        const auto comp_shader = ufps::Shader{rl.load_string(compute_path), ufps::ShaderType::COMPUTE, compute_name};

        return ufps::Program{comp_shader, program_name};
    }

    auto Renderer::render(Scene &scene, Duration delta) -> void
    {
        const auto handle = service<CameraHandle>();
        const auto camera = service<CameraManager>()[handle];
        contract_assert(camera);

        _camera_buffer.write(camera->data_view(), 0zu);

        execute_gbuffer_pass(scene, EntityType::STATIC, true);
        execute_gbuffer_pass(scene, EntityType::DYNAMIC, false);
        execute_decal_pass(scene);

        execute_lighting_pass(scene);

        if (_enable_post_processing)
        {
            execute_luminance_histogram_pass(scene);

            execute_luminance_average_pass(scene, delta);

            execute_ssao_pass(scene);
            _final_fb = &_chromatic_aberration_rt.fb;
        }
        else
        {
            _final_fb = &_forward_transparency_rt.fb;
        }

        ::glDisable(GL_BLEND);
        execute_gun_gbuffer_pass(scene);
        execute_gun_lighting_pass(scene);
        ::glEnable(GL_BLEND);

        execute_forward_transparency_pass(scene, EntityType::STATIC, true);
        execute_forward_transparency_pass(scene, EntityType::DYNAMIC, false);

        execute_particle_pass(delta);

        if (_enable_post_processing)
        {
            execute_bloom_pass(scene);
            execute_tone_mapping_pass(scene);
            execute_chromatic_aberration_pass(scene);
        }

        post_render(scene, *camera);

        _dynamic_command_buffer.advance();
        _gun_command_buffer.advance();
        _camera_buffer.advance();
        _light_buffer.advance();
        _dynamic_object_data_buffer.advance();
        _gun_object_data_buffer.advance();
    }

    auto Renderer::post_render(Scene &, const Camera &) -> void
    {
        _final_fb->unbind();

        ::glBlitNamedFramebuffer(
            _final_fb->native_handle(),
            0u,
            0u,
            0u,
            _final_fb->width(),
            _final_fb->height(),
            0u,
            0u,
            _final_fb->width(),
            _final_fb->height(),
            GL_COLOR_BUFFER_BIT,
            GL_NEAREST);

        ::glBlitNamedFramebuffer(
            _gbuffer_rt.fb.native_handle(),
            0,
            0u,
            0u,
            _gbuffer_rt.fb.width(),
            _gbuffer_rt.fb.height(),
            0u,
            0u,
            _gbuffer_rt.fb.width(),
            _gbuffer_rt.fb.height(),
            GL_DEPTH_BUFFER_BIT,
            GL_NEAREST);

        execute_debug_layer(DebugLayerType::DEFAULT);
    }

    auto Renderer::execute_gbuffer_pass(Scene &scene, EntityType type, bool clear) -> void
    {
        _gbuffer_rt.fb.bind();
        if (clear)
        {
            ::glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        }

        ::glDepthRange(0.1f, 1.f);

        [[maybe_unused]] const auto auto_bind = AutoBind(_gbuffer_program);

        const auto [vertex_buffer_handle, index_buffer_handle] = service<MeshManager>().native_handle();
        ::glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, vertex_buffer_handle);
        ::glBindBufferRange(GL_SHADER_STORAGE_BUFFER, 1, _camera_buffer.native_handle(), _camera_buffer.frame_offset_bytes(), sizeof(CameraData));
        ::glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, index_buffer_handle);

        // dirty hack to track the command cound if we're not rebuilding it this frame, both static storage for consistency
        static auto dynamic_command_count = 0u;
        static auto static_command_count = 0u;

        auto object_data = std::vector<ObjectData>{};

        auto &&[em, rem] = services<EntityManager, RenderEntityManager>();

        auto current_frame_bone_data = std::vector<Matrix4>{{}};
        auto current_frame_bone_offset = 1u;

        if (type == EntityType::DYNAMIC || scene.check_and_reset_static_dirty())
        {
            const auto get_entities = [&]
            { return type == EntityType::DYNAMIC ? scene.dynamic_entities() : scene.static_entities(); };

            for (auto entity_handle : get_entities())
            {
                const auto entity = em[entity_handle];
                if (!entity)
                {
                    continue;
                }

                object_data.append_range(
                    entity->render_entities() |
                    std::views::filter([&rem](const auto &e)
                                       { return rem[e]->opacity() > 0.9999f; }) |
                    std::views::transform(
                        [&](auto e)
                        {
                            auto sub_entity = rem[e];
                            contract_assert(sub_entity);

                            auto bone_offset = 65537u;
                            if (const auto bone_data = sub_entity->update_bones(); !std::ranges::empty(bone_data))
                            {
                                bone_offset = current_frame_bone_offset;
                                current_frame_bone_offset += std::ranges::size(bone_data);
                                current_frame_bone_data.append_range(bone_data);
                            }

                            return ObjectData{
                                .model = entity->transform(),
                                .albedo_texture_bindless_handle = sub_entity->albedo_texture_bindless_handle(),
                                .normal_texture_bindless_handle = sub_entity->normal_texture_bindless_handle(),
                                .specular_texture_bindless_handle = sub_entity->specular_texture_bindless_handle(),
                                .roughness_texture_bindless_handle = sub_entity->roughness_texture_bindless_handle(),
                                .ao_texture_bindless_handle = sub_entity->ao_texture_bindless_handle(),
                                .emissive_texture_bindless_handle = sub_entity->emissive_texture_bindless_handle(),
                                .opacity = sub_entity->opacity(),
                                .emissive_strength = sub_entity->emissive_intensity() * entity->emissive_strength(),
                                .normal_compressed = sub_entity->normal_compressed() ? 1u : 0u,
                                .bone_offset = bone_offset,
                            };
                        }));
            }
        }

        resize_gpu_buffer(current_frame_bone_data, _bone_buffer);
        auto bone_writer = BufferWriter{_bone_buffer};
        bone_writer.write(std::span{std::ranges::data(current_frame_bone_data), std::ranges::size(current_frame_bone_data)});

        if (type == EntityType::DYNAMIC)
        {
            resize_gpu_buffer(object_data, _dynamic_object_data_buffer);
            _dynamic_object_data_buffer.write(std::as_bytes(std::span{object_data.data(), object_data.size()}), 0zu);

            dynamic_command_count = _dynamic_command_buffer.build(scene, type);
        }
        else
        {
            resize_gpu_buffer(object_data, _static_object_data_buffer);
            _static_object_data_buffer.write(std::as_bytes(std::span{object_data.data(), object_data.size()}), 0zu);

            static_command_count = _static_command_buffer.build(scene, type);
        }

        _gbuffer_program.set_uniform(0zu, 1.f);

        ::glBindBufferRange(GL_SHADER_STORAGE_BUFFER, 3, _bone_buffer.native_handle(), _bone_buffer.frame_offset_bytes(), _bone_buffer.size());

        if (type == EntityType::DYNAMIC)
        {
            ::glBindBuffer(GL_DRAW_INDIRECT_BUFFER, _dynamic_command_buffer.native_handle());
            ::glBindBufferRange(
                GL_SHADER_STORAGE_BUFFER,
                2,
                _dynamic_object_data_buffer.native_handle(),
                _dynamic_object_data_buffer.frame_offset_bytes(),
                _dynamic_object_data_buffer.size());

            ::glMultiDrawElementsIndirect(
                GL_TRIANGLES,
                GL_UNSIGNED_INT,
                reinterpret_cast<const void *>(_dynamic_command_buffer.offset_bytes()),
                dynamic_command_count,
                0);
        }
        else
        {
            ::glBindBuffer(GL_DRAW_INDIRECT_BUFFER, _static_command_buffer.native_handle());
            ::glBindBufferRange(
                GL_SHADER_STORAGE_BUFFER,
                2,
                _static_object_data_buffer.native_handle(),
                0,
                _static_object_data_buffer.size());

            ::glMultiDrawElementsIndirect(
                GL_TRIANGLES,
                GL_UNSIGNED_INT,
                reinterpret_cast<const void *>(_static_command_buffer.offset_bytes()),
                static_command_count,
                0);
        }
    }

    auto Renderer::execute_decal_pass(Scene &scene) -> void
    {
        _gbuffer_rt.fb.bind();
        ::glDepthRange(0.1f, 1.f);
        ::glDepthMask(GL_FALSE);

        auto &&[mm] = services<MeshManager>();

        const auto auto_bind = AutoBind{_decal_program};

        const auto decals = scene.decals();

        auto writer = BufferWriter{_decal_buffer};
        writer.write(decals);

        const auto [vertex_buffer_handle, index_buffer_handle] = mm.native_handle();
        ::glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, vertex_buffer_handle);
        ::glBindBufferRange(GL_SHADER_STORAGE_BUFFER, 1, _camera_buffer.native_handle(), _camera_buffer.frame_offset_bytes(), sizeof(CameraData));
        ::glBindBufferRange(GL_SHADER_STORAGE_BUFFER, 2, _decal_buffer.native_handle(), _decal_buffer.frame_offset_bytes(), _decal_buffer.size());
        ::glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, index_buffer_handle);

        const auto cube_parts = mm.mesh("cube");
        ensure(cube_parts.size() == 1u, "cube mesh should have exactly 1 part");
        const auto cube_indices_offset_bytes = cube_parts.front().index_offset * sizeof(std::uint32_t);
        const auto cube_vertex_offset = cube_parts.front().vertex_offset;

        _decal_program.set_uniforms(_gbuffer_rt.color_texture_bindless_handle_2, _gbuffer_rt.color_texture_bindless_handle_1);

        ::glDrawElementsInstancedBaseVertex(
            GL_TRIANGLES,
            36,
            GL_UNSIGNED_INT,
            reinterpret_cast<const void *>(cube_indices_offset_bytes),
            static_cast<::GLsizei>(std::ranges::size(decals)),
            cube_vertex_offset);

        ::glDepthMask(GL_TRUE);

        _decal_buffer.advance();
    }

    auto Renderer::execute_gun_gbuffer_pass(Scene &scene) -> void
    {
        auto &&[em, rem] = services<EntityManager, RenderEntityManager>();

        const auto gun = em[scene.gun()];
        if (!gun)
        {
            return;
        }

        _gbuffer_rt.fb.bind();

        if (_enable_post_processing)
        {
            ::glDepthRange(0.0f, .1f);
        }

        [[maybe_unused]] const auto auto_bind = AutoBind(_gbuffer_program);

        const auto [vertex_buffer_handle, index_buffer_handle] = service<MeshManager>().native_handle();
        ::glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, vertex_buffer_handle);
        ::glBindBufferRange(GL_SHADER_STORAGE_BUFFER, 1, _camera_buffer.native_handle(), _camera_buffer.frame_offset_bytes(), sizeof(CameraData));
        ::glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, index_buffer_handle);

        const auto command_count = _gun_command_buffer.build(*gun);

        ::glBindBuffer(GL_DRAW_INDIRECT_BUFFER, _gun_command_buffer.native_handle());

        auto object_data = gun->render_entities() |
                           std::views::transform(
                               [&gun, &rem](const auto &h)
                               {
                                    auto e = rem[h];
                                    return ObjectData{
                                        .model = gun->transform(),
                                        .albedo_texture_bindless_handle = e->albedo_texture_bindless_handle(),
                                        .normal_texture_bindless_handle = e->normal_texture_bindless_handle(),
                                        .specular_texture_bindless_handle = e->specular_texture_bindless_handle(),
                                        .roughness_texture_bindless_handle = e->roughness_texture_bindless_handle(),
                                        .ao_texture_bindless_handle = e->ao_texture_bindless_handle(),
                                        .emissive_texture_bindless_handle = e->emissive_texture_bindless_handle(),
                                        .opacity = e->opacity(),
                                        .emissive_strength = e->emissive_intensity() * gun->emissive_strength(),
                                        .normal_compressed = e->normal_compressed() ? 1u : 0u,
                                        .bone_offset = 65537u,
                                    }; }) |
                           std::ranges::to<std::vector>();

        _gbuffer_program.set_uniform(0zu, 0.f);

        resize_gpu_buffer(object_data, _gun_object_data_buffer);

        _gun_object_data_buffer.write(std::as_bytes(std::span{object_data.data(), object_data.size()}), 0zu);
        ::glBindBufferRange(
            GL_SHADER_STORAGE_BUFFER,
            2,
            _gun_object_data_buffer.native_handle(),
            _gun_object_data_buffer.frame_offset_bytes(),
            _gun_object_data_buffer.size());

        ::glBindBufferRange(GL_SHADER_STORAGE_BUFFER, 3, _bone_buffer.native_handle(), _bone_buffer.frame_offset_bytes(), _bone_buffer.size());

        ::glMultiDrawElementsIndirect(
            GL_TRIANGLES,
            GL_UNSIGNED_INT,
            reinterpret_cast<const void *>(_gun_command_buffer.offset_bytes()),
            command_count,
            0);

        ::glDepthRange(0.1f, 1.0f);
    }

    auto Renderer::execute_lighting_pass(Scene &scene) -> void
    {
        _light_pass_rt.fb.bind();
        ::glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        [[maybe_unused]] const auto auto_bind = AutoBind{_light_pass_program};

        const auto [vertex_buffer_handle, index_buffer_handle] = service<MeshManager>().native_handle();

        {
            const auto &ambient = scene.ambient_light();
            const auto &lights = service<LightManager>().data();
            const auto buffer_size_bytes = sizeof(ambient) + sizeof(std::uint32_t) + lights.size_bytes();
            if (_light_buffer.size() < buffer_size_bytes)
            {
                _light_buffer = {buffer_size_bytes, _light_buffer.name()};
            }

            auto writer = BufferWriter{_light_buffer};
            writer.write(ambient);
            writer.write(static_cast<std::uint32_t>(std::ranges::size(lights)));
            writer.write(lights);
        }

        _light_pass_program.set_uniforms(_gbuffer_rt.color_texture_bindless_handle_0,
                                         _gbuffer_rt.color_texture_bindless_handle_1,
                                         _gbuffer_rt.color_texture_bindless_handle_2,
                                         _gbuffer_rt.color_texture_bindless_handle_3,
                                         _gbuffer_rt.color_texture_bindless_handle_4,
                                         _gbuffer_rt.color_texture_bindless_handle_5,
                                         _gbuffer_rt.color_texture_bindless_handle_6);

        ::glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, vertex_buffer_handle);
        ::glBindBufferRange(GL_SHADER_STORAGE_BUFFER, 1, _light_buffer.native_handle(), _light_buffer.frame_offset_bytes(), _light_buffer.size());
        ::glBindBufferRange(GL_SHADER_STORAGE_BUFFER, 2, _camera_buffer.native_handle(), _camera_buffer.frame_offset_bytes(), sizeof(CameraData));
        ::glBindBuffer(GL_DRAW_INDIRECT_BUFFER, _post_processing_command_buffer.native_handle());
        ::glMultiDrawElementsIndirect(
            GL_TRIANGLES,
            GL_UNSIGNED_INT,
            reinterpret_cast<const void *>(_post_processing_command_buffer.offset_bytes()),
            1u,
            0);
    }

    auto Renderer::execute_gun_lighting_pass(Scene &) -> void
    {
        _light_pass_rt.fb.bind();

        ::glDepthRange(0.0f, 0.1f);

        [[maybe_unused]] const auto auto_bind = AutoBind{_light_pass_program};

        _light_pass_program.set_uniforms(_gbuffer_rt.color_texture_bindless_handle_0,
                                         _gbuffer_rt.color_texture_bindless_handle_1,
                                         _gbuffer_rt.color_texture_bindless_handle_2,
                                         _gbuffer_rt.color_texture_bindless_handle_3,
                                         _gbuffer_rt.color_texture_bindless_handle_4,
                                         _gbuffer_rt.color_texture_bindless_handle_5,
                                         _gbuffer_rt.color_texture_bindless_handle_6);

        const auto [vertex_buffer_handle, index_buffer_handle] = service<MeshManager>().native_handle();

        ::glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, vertex_buffer_handle);
        ::glBindBufferRange(GL_SHADER_STORAGE_BUFFER, 1, _light_buffer.native_handle(), _light_buffer.frame_offset_bytes(), _light_buffer.size());
        ::glBindBufferRange(GL_SHADER_STORAGE_BUFFER, 2, _camera_buffer.native_handle(), _camera_buffer.frame_offset_bytes(), sizeof(CameraData));
        ::glBindBuffer(GL_DRAW_INDIRECT_BUFFER, _post_processing_command_buffer.native_handle());
        ::glMultiDrawElementsIndirect(
            GL_TRIANGLES,
            GL_UNSIGNED_INT,
            reinterpret_cast<const void *>(_post_processing_command_buffer.offset_bytes()),
            1u,
            0);

        ::glDepthRange(0.1f, 1.0f);
    }

    auto Renderer::execute_forward_transparency_pass(Scene &scene, EntityType type, bool clear) -> void
    {
        _forward_transparency_rt.fb.bind();

        if (clear)
        {
            ::glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

            ::glBlitNamedFramebuffer(
                _gbuffer_rt.fb.native_handle(),
                _forward_transparency_rt.fb.native_handle(),
                0u,
                0u,
                _gbuffer_rt.fb.width(),
                _gbuffer_rt.fb.height(),
                0u,
                0u,
                _forward_transparency_rt.fb.width(),
                _forward_transparency_rt.fb.height(),
                GL_DEPTH_BUFFER_BIT,
                GL_NEAREST);

            ::glBlitNamedFramebuffer(
                _light_pass_rt.fb.native_handle(),
                _forward_transparency_rt.fb.native_handle(),
                0u,
                0u,
                _light_pass_rt.fb.width(),
                _light_pass_rt.fb.height(),
                0u,
                0u,
                _forward_transparency_rt.fb.width(),
                _forward_transparency_rt.fb.height(),
                GL_COLOR_BUFFER_BIT,
                GL_NEAREST);
        }

        ::glDepthMask(GL_FALSE);
        ::glEnable(GL_BLEND);
        ::glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

        [[maybe_unused]] const auto auto_bind = AutoBind(_forward_transparency_program);

        const auto [vertex_buffer_handle, index_buffer_handle] = service<MeshManager>().native_handle();
        ::glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, vertex_buffer_handle);
        ::glBindBufferRange(GL_SHADER_STORAGE_BUFFER, 1, _camera_buffer.native_handle(), _camera_buffer.frame_offset_bytes(), sizeof(CameraData));
        ::glBindBufferRange(GL_SHADER_STORAGE_BUFFER, 3, _light_buffer.native_handle(), _light_buffer.frame_offset_bytes(), _light_buffer.size());
        ::glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, index_buffer_handle);

        // dirty hack to track the command cound if we're not rebuilding it this frame, both static storage for consistency
        static auto dynamic_command_count = 0u;
        static auto static_command_count = 0u;

        auto object_data = std::vector<ObjectData>{};

        auto &&[em, rem] = services<EntityManager, RenderEntityManager>();

        if (type == EntityType::DYNAMIC || scene.check_and_reset_static_dirty())
        {
            const auto get_entities = [&]
            { return type == EntityType::DYNAMIC ? scene.dynamic_entities() : scene.static_entities(); };

            for (auto entity_handle : get_entities())
            {
                const auto entity = em[entity_handle];
                if (!entity)
                {
                    continue;
                }

                object_data.append_range(
                    entity->render_entities() |
                    std::views::filter([&rem](const auto &e)
                                       { return rem[e]->opacity() < 1.f; }) |
                    std::views::transform(
                        [&entity, &rem](auto h)
                        { 
                        auto e = rem[h];
                        return ObjectData{
                          .model = entity->transform(),
                          .albedo_texture_bindless_handle = e->albedo_texture_bindless_handle(),
                          .normal_texture_bindless_handle = e->normal_texture_bindless_handle(),
                          .specular_texture_bindless_handle = e->specular_texture_bindless_handle(),
                          .roughness_texture_bindless_handle = e->roughness_texture_bindless_handle(),
                          .ao_texture_bindless_handle = e->ao_texture_bindless_handle(),
                          .emissive_texture_bindless_handle = e->emissive_texture_bindless_handle(),
                          .opacity = e->opacity(),
                          .emissive_strength = e->emissive_intensity() * entity->emissive_strength(),
                          .normal_compressed = e->normal_compressed() ? 1u : 0u,
                          .bone_offset = 65537u,
                      }; }));
            }
        }

        if (type == EntityType::DYNAMIC)
        {
            resize_gpu_buffer(object_data, _dynamic_transparent_object_data_buffer);

            _dynamic_transparent_object_data_buffer.write(std::as_bytes(std::span{object_data.data(), object_data.size()}), 0zu);
            dynamic_command_count = _dynamic_forward_transparency_command_buffer.build(scene, type, EntityFilterMode::TRANSPARENT);

            ::glBindBufferRange(
                GL_SHADER_STORAGE_BUFFER,
                2,
                _dynamic_transparent_object_data_buffer.native_handle(),
                _dynamic_transparent_object_data_buffer.frame_offset_bytes(),
                _dynamic_transparent_object_data_buffer.size());

            ::glMultiDrawElementsIndirect(
                GL_TRIANGLES,
                GL_UNSIGNED_INT,
                reinterpret_cast<const void *>(_dynamic_forward_transparency_command_buffer.offset_bytes()),
                dynamic_command_count,
                0);
        }
        else
        {
            resize_gpu_buffer(object_data, _static_transparent_object_data_buffer);

            _static_transparent_object_data_buffer.write(std::as_bytes(std::span{object_data.data(), object_data.size()}), 0zu);
            static_command_count = _static_forward_transparency_command_buffer.build(scene, type, EntityFilterMode::TRANSPARENT);

            ::glBindBufferRange(
                GL_SHADER_STORAGE_BUFFER,
                2,
                _static_transparent_object_data_buffer.native_handle(),
                0,
                _static_transparent_object_data_buffer.size());

            ::glMultiDrawElementsIndirect(
                GL_TRIANGLES,
                GL_UNSIGNED_INT,
                reinterpret_cast<const void *>(_static_forward_transparency_command_buffer.offset_bytes()),
                static_command_count,
                0);
        }

        ::glDisable(GL_BLEND);
        ::glDepthMask(GL_TRUE);
    }

    auto Renderer::execute_bloom_pass([[maybe_unused]] Scene &scene) -> void
    {
        const auto &options = scene.post_processing_options();

        auto src_width = _forward_transparency_rt.fb.width();
        auto src_height = _forward_transparency_rt.fb.height();
        auto src_handle = _forward_transparency_rt.color_texture_bindless_handle_0;

        {
            [[maybe_unused]] const auto auto_bind = AutoBind{_bloom_downsample_program};
            for (const auto &mip : _bloom_mips)
            {
                mip.fb.bind();
                ::glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

                ::glViewport(0, 0, mip.fb.width(), mip.fb.height());

                _bloom_downsample_program.set_uniforms(
                    src_handle,
                    std::make_tuple(src_width, src_height),
                    options.bloom_options.threshold);

                const auto [vertex_buffer_handle, index_buffer_handle] = service<MeshManager>().native_handle();
                ::glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, vertex_buffer_handle);
                ::glBindBuffer(GL_DRAW_INDIRECT_BUFFER, _post_processing_command_buffer.native_handle());
                ::glMultiDrawElementsIndirect(
                    GL_TRIANGLES,
                    GL_UNSIGNED_INT,
                    reinterpret_cast<const void *>(_post_processing_command_buffer.offset_bytes()),
                    1u,
                    0);

                src_width = mip.fb.width();
                src_height = mip.fb.height();
                src_handle = mip.color_texture_bindless_handle_0;
            }
        }

        {
            [[maybe_unused]] const auto auto_bind = AutoBind{_bloom_upsample_program};
            // glEnable(GL_BLEND);
            // glBlendFunc(GL_ONE, GL_ONE);
            // glBlendEquation(GL_FUNC_ADD);

            for (const auto &mip : std::views::reverse(_bloom_mips) | std::views::drop(1zu))
            {
                mip.fb.bind();
                ::glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

                ::glViewport(0, 0, mip.fb.width(), mip.fb.height());

                _bloom_upsample_program.set_uniforms(src_handle, options.bloom_options.filter_radius);

                const auto [vertex_buffer_handle, index_buffer_handle] = service<MeshManager>().native_handle();
                ::glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, vertex_buffer_handle);
                ::glBindBuffer(GL_DRAW_INDIRECT_BUFFER, _post_processing_command_buffer.native_handle());
                ::glMultiDrawElementsIndirect(
                    GL_TRIANGLES,
                    GL_UNSIGNED_INT,
                    reinterpret_cast<const void *>(_post_processing_command_buffer.offset_bytes()),
                    1u,
                    0);

                src_width = mip.fb.width();
                src_height = mip.fb.height();
                src_handle = mip.color_texture_bindless_handle_0;
            }

            // glDisable(GL_BLEND);
        }

        {
            [[maybe_unused]] const auto auto_bind = AutoBind{_bloom_mix_program};

            const auto &mip = _bloom_mips.front();

            _bloom_rt.fb.bind();
            ::glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

            ::glViewport(0, 0, _bloom_rt.fb.width(), _bloom_rt.fb.height());

            _bloom_mix_program.set_uniforms(
                mip.color_texture_bindless_handle_0,
                _forward_transparency_rt.color_texture_bindless_handle_0,
                options.bloom_options.mix_amount,
                options.bloom_options.filter_radius);

            const auto [vertex_buffer_handle, index_buffer_handle] = service<MeshManager>().native_handle();
            ::glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, vertex_buffer_handle);
            ::glBindBuffer(GL_DRAW_INDIRECT_BUFFER, _post_processing_command_buffer.native_handle());
            ::glMultiDrawElementsIndirect(
                GL_TRIANGLES,
                GL_UNSIGNED_INT,
                reinterpret_cast<const void *>(_post_processing_command_buffer.offset_bytes()),
                1u,
                0);
        }
    }

    auto Renderer::execute_luminance_histogram_pass(Scene &scene) -> void
    {
        const auto &options = scene.post_processing_options();

        [[maybe_unused]] const auto auto_bind = AutoBind{_luminance_program};

        const auto zero = ::GLuint{0};
        ::glClearNamedBufferData(_luminance_histogram_buffer.native_handle(), GL_R32UI, GL_RED_INTEGER, GL_UNSIGNED_INT, &zero);

        _luminance_program.set_uniforms(
            _light_pass_rt.color_texture_bindless_handle_0,
            options.exposure_options.min_log_luminance, 1.f / (options.exposure_options.max_log_luminance - options.exposure_options.min_log_luminance));

        ::glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, _luminance_histogram_buffer.native_handle());

        ::glDispatchCompute(
            static_cast<std::uint32_t>(_light_pass_rt.fb.width() + 15.f / 16.f),
            static_cast<std::uint32_t>(_light_pass_rt.fb.height() + 15.f / 16.f),
            1);

        ::glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT | GL_BUFFER_UPDATE_BARRIER_BIT);
    }

    auto Renderer::execute_luminance_average_pass(Scene &scene, Duration delta) -> void
    {
        const auto &options = scene.post_processing_options();

        const auto delta_time = std::chrono::duration_cast<std::chrono::duration<float>>(delta).count();

        [[maybe_unused]] const auto auto_bind = AutoBind{_average_luminance_program};

        ::glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, _luminance_histogram_buffer.native_handle());
        ::glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 1, _average_luminance_buffer.native_handle());

        _average_luminance_program.set_uniforms(options.exposure_options.min_log_luminance,
                                                options.exposure_options.max_log_luminance - options.exposure_options.min_log_luminance,
                                                std::clamp(1.f - std::exp(-delta_time * options.exposure_options.tau), 0.f, 1.f),
                                                static_cast<float>(_light_pass_rt.fb.width() * _light_pass_rt.fb.height()));

        ::glDispatchCompute(1, 1, 1);
        ::glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT | GL_BUFFER_UPDATE_BARRIER_BIT);
    }

    auto Renderer::execute_ssao_pass(Scene &scene) -> void
    {
        const auto &options = scene.post_processing_options();

        if (!options.ssao_options.enabled)
        {
            ::glClearColor(1.f, 1.f, 1.f, 1.f);
            _ssao_blur_rt.fb.bind();
            ::glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            ::glClearColor(0.f, 0.f, 0.f, 1.f);

            return;
        }

        ::glViewport(0, 0, _ssao_rt.fb.width(), _ssao_rt.fb.height());
        const auto [vertex_buffer_handle, index_buffer_handle] = service<MeshManager>().native_handle();

        {
            _ssao_rt.fb.bind();
            ::glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

            [[maybe_unused]] const auto auto_bind = AutoBind{_ssao_program};

            _ssao_program.set_uniforms(_gbuffer_rt.color_texture_bindless_handle_1,
                                       _gbuffer_rt.color_texture_bindless_handle_2,
                                       _gbuffer_rt.color_texture_bindless_handle_5,
                                       _gbuffer_rt.color_texture_bindless_handle_6,
                                       static_cast<float>(_ssao_rt.fb.width()),
                                       static_cast<float>(_ssao_rt.fb.height()),
                                       options.ssao_options.sample_count,
                                       options.ssao_options.radius,
                                       options.ssao_options.bias,
                                       options.ssao_options.power,
                                       _ssao_noise_texture_bindless_handle);

            ::glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, vertex_buffer_handle);
            ::glBindBufferRange(GL_SHADER_STORAGE_BUFFER, 1, _camera_buffer.native_handle(), _camera_buffer.frame_offset_bytes(), sizeof(CameraData));
            ::glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 2, _ssao_samples_buffer.native_handle());

            ::glBindBuffer(GL_DRAW_INDIRECT_BUFFER, _post_processing_command_buffer.native_handle());

            ::glMultiDrawElementsIndirect(
                GL_TRIANGLES,
                GL_UNSIGNED_INT,
                reinterpret_cast<const void *>(_post_processing_command_buffer.offset_bytes()),
                1u,
                0);
        }

        {
            _ssao_blur_rt.fb.bind();
            ::glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

            [[maybe_unused]] const auto auto_bind = AutoBind{_ssao_blur_program};

            _ssao_blur_program.set_uniforms(_ssao_rt.color_texture_bindless_handle_0,
                                            _gbuffer_rt.depth_texture_bindless_handle,
                                            static_cast<float>(_ssao_rt.fb.width()),
                                            static_cast<float>(_ssao_rt.fb.height()));

            ::glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, vertex_buffer_handle);

            ::glBindBuffer(GL_DRAW_INDIRECT_BUFFER, _post_processing_command_buffer.native_handle());

            ::glMultiDrawElementsIndirect(
                GL_TRIANGLES,
                GL_UNSIGNED_INT,
                reinterpret_cast<const void *>(_post_processing_command_buffer.offset_bytes()),
                1u,
                0);
        }

        ::glViewport(0, 0, _window.width(), _window.height());
    }

    auto Renderer::execute_tone_mapping_pass(Scene &scene) -> void
    {
        const auto &options = scene.post_processing_options();

        const auto [vertex_buffer_handle, index_buffer_handle] = service<MeshManager>().native_handle();

        _tone_map_rt.fb.bind();
        ::glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        [[maybe_unused]] const auto auto_bind = AutoBind{_tone_map_program};

        _tone_map_program.set_uniforms(_bloom_rt.color_texture_bindless_handle_0,
                                       options.tone_map_options.max_brightness,
                                       options.tone_map_options.contrast,
                                       options.tone_map_options.linear_section_start,
                                       options.tone_map_options.linear_section_length,
                                       options.tone_map_options.black_tightness,
                                       options.tone_map_options.pedestal,
                                       options.tone_map_options.gamma,
                                       _ssao_blur_rt.color_texture_bindless_handle_0,
                                       _gbuffer_rt.color_texture_bindless_handle_2,
                                       options.fog_options.color,
                                       options.fog_options.density,
                                       _gbuffer_rt.color_texture_bindless_handle_1);

        ::glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, vertex_buffer_handle);
        ::glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 1, _average_luminance_buffer.native_handle());
        ::glBindBufferRange(GL_SHADER_STORAGE_BUFFER, 2, _camera_buffer.native_handle(), _camera_buffer.frame_offset_bytes(), sizeof(CameraData));
        ::glBindBuffer(GL_DRAW_INDIRECT_BUFFER, _post_processing_command_buffer.native_handle());

        ::glMultiDrawElementsIndirect(
            GL_TRIANGLES,
            GL_UNSIGNED_INT,
            reinterpret_cast<const void *>(_post_processing_command_buffer.offset_bytes()),
            1u,
            0);
    }

    auto Renderer::execute_chromatic_aberration_pass(Scene &scene) -> void
    {
        const auto &options = scene.post_processing_options();

        static const auto start = std::chrono::steady_clock::now();
        const auto elapsed = std::chrono::duration_cast<std::chrono::duration<float>>(std::chrono::steady_clock::now() - start);

        const auto [vertex_buffer_handle, index_buffer_handle] = service<MeshManager>().native_handle();

        _chromatic_aberration_rt.fb.bind();
        ::glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        [[maybe_unused]] const auto auto_bind = AutoBind{_chromatic_aberration_program};

        ::glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, vertex_buffer_handle);
        ::glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 1, service<TextureManager>().native_handle());
        ::glBindBufferRange(GL_SHADER_STORAGE_BUFFER, 2, _camera_buffer.native_handle(), _camera_buffer.frame_offset_bytes(), sizeof(CameraData));

        _chromatic_aberration_program.set_uniforms(_tone_map_rt.color_texture_bindless_handle_0,
                                                   options.chromatic_aberration_options.red_offset,
                                                   options.chromatic_aberration_options.green_offset,
                                                   options.chromatic_aberration_options.blue_offset,
                                                   options.chromatic_aberration_options.strength,
                                                   options.vignette_options.color,
                                                   options.vignette_options.strength,
                                                   options.vignette_options.feather,
                                                   options.film_grain_options.strength,
                                                   elapsed.count());

        ::glBindBuffer(GL_DRAW_INDIRECT_BUFFER, _post_processing_command_buffer.native_handle());

        ::glMultiDrawElementsIndirect(
            GL_TRIANGLES,
            GL_UNSIGNED_INT,
            reinterpret_cast<const void *>(_post_processing_command_buffer.offset_bytes()),
            1u,
            0);
    }

    auto Renderer::execute_debug_layer(DebugLayerType type) -> void
    {
        auto &&[em, rem, mm, lm, ps, cm, dl] = services<
            EntityManager,
            RenderEntityManager,
            MeshManager,
            LightManager,
            PhysicsSystem,
            CameraManager,
            DebugLayer>();

        _light_pass_rt.fb.unbind();

        _debug_light_program.bind();

        const auto [vertex_buffer_handle, index_buffer_handle] = mm.native_handle();
        ::glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, vertex_buffer_handle);
        ::glBindBufferRange(GL_SHADER_STORAGE_BUFFER, 1, _camera_buffer.native_handle(), _camera_buffer.frame_offset_bytes(), sizeof(CameraData));
        ::glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, index_buffer_handle);

        const auto cube_parts = mm.mesh("cube");
        ensure(cube_parts.size() == 1u, "cube mesh should have exactly 1 part");
        const auto cube_indices_offset_bytes = cube_parts.front().index_offset * sizeof(std::uint32_t);
        const auto cube_vertex_offset = cube_parts.front().vertex_offset;

        auto cubes = dl.yield_cubes(type);

        while (!std::ranges::empty(cubes))
        {
            const auto &[transform, color] = cubes.front();
            _debug_light_program.set_uniforms(Matrix4{transform}, color);

            ::glDrawElementsBaseVertex(GL_TRIANGLES, 36, GL_UNSIGNED_INT, reinterpret_cast<const void *>(cube_indices_offset_bytes), cube_vertex_offset);

            cubes.pop();
        }

        _debug_light_program.unbind();

        auto debug_lines = std::vector<LineData>{};

        auto debug_layer_lines = dl.yield_lines(type);
        while (!std::ranges::empty(debug_layer_lines))
        {
            debug_lines.push_back(debug_layer_lines.front());
            debug_layer_lines.pop();
        }

        if (!std::ranges::empty(debug_lines) && debug_lines.size() <= 10 * 1000 * 1000)
        {
            _debug_line_program.bind();

            resize_gpu_buffer(debug_lines, _debug_line_buffer);
            _debug_line_buffer.write(std::as_bytes(std::span{debug_lines.data(), debug_lines.size()}), 0zu);
            ::glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, _debug_line_buffer.native_handle());
            ::glBindBufferRange(GL_SHADER_STORAGE_BUFFER, 1, _camera_buffer.native_handle(), _camera_buffer.frame_offset_bytes(), sizeof(CameraData));

            ::glDrawArrays(GL_LINES, 0, debug_lines.size());

            _debug_line_program.unbind();
        }
    }

    auto Renderer::execute_particle_pass(Duration delta) -> void
    {
        _forward_transparency_rt.fb.bind();

        const auto &[mm, pm] = services<MeshManager, ParticleManager>();

        auto particles = pm.particles();

        for (const auto &[index, particle] : std::views::enumerate(particles))
        {
            if (particle.life > 0.f)
            {
                _particle_buffer.write(std::as_bytes(std::span<Particle>(&particle, 1zu)), index * sizeof(Particle));
                particle.life = 0.f;
            }
        }

        {
            const auto auto_bind = AutoBind{_particle_update_program};

            ::glBindBufferRange(GL_SHADER_STORAGE_BUFFER, 0, _particle_buffer.native_handle(), 0, _particle_buffer.size());
            ::glBindBufferRange(GL_SHADER_STORAGE_BUFFER, 1, _camera_buffer.native_handle(), _camera_buffer.frame_offset_bytes(), sizeof(CameraData));

            const auto delta_s = std::chrono::duration_cast<std::chrono::duration<float>>(delta).count();

            _particle_update_program.set_uniforms(
                delta_s,
                _gbuffer_rt.depth_texture_bindless_handle,
                _gbuffer_rt.color_texture_bindless_handle_1);

            ::glDispatchCompute(static_cast<std::uint32_t>((std::ranges::size(particles) + 127) / 128), 1, 1);

            ::glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT | GL_BUFFER_UPDATE_BARRIER_BIT);
        }

        {
            const auto auto_bind = AutoBind{_particle_program};

            const auto [vertex_buffer_handle, index_buffer_handle] = mm.native_handle();
            ::glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, vertex_buffer_handle);
            ::glBindBufferRange(GL_SHADER_STORAGE_BUFFER, 1, _camera_buffer.native_handle(), _camera_buffer.frame_offset_bytes(), sizeof(CameraData));
            ::glBindBufferRange(GL_SHADER_STORAGE_BUFFER, 2, _particle_buffer.native_handle(), 0, _particle_buffer.size());
            ::glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, index_buffer_handle);

            const auto sprite_parts = mm.mesh("sprite");
            ensure(sprite_parts.size() == 1zu, "sprite mesh should have exactly 1 part");
            const auto sprite_indices_offeset_bytes = sprite_parts.front().index_offset * sizeof(std::uint32_t);
            const auto sprite_vertex_offset = sprite_parts.front().vertex_offset;

            ::glDrawElementsInstancedBaseVertex(
                GL_TRIANGLES,
                6,
                GL_UNSIGNED_INT,
                reinterpret_cast<const void *>(sprite_indices_offeset_bytes),
                static_cast<::GLsizei>(std::ranges::size(particles)),
                sprite_vertex_offset);
        }
    }
}
