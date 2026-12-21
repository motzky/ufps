#pragma once

#include <cstdint>

#include "core/camera_manager.h"
#include "core/clock.h"
#include "core/scene.h"
#include "graphics/command_buffer.h"
#include "graphics/debug_layer.h"
#include "graphics/frame_buffer.h"
#include "graphics/line_data.h"
#include "graphics/multi_buffer.h"
#include "graphics/opengl.h"
#include "graphics/persistent_buffer.h"
#include "graphics/program.h"
#include "graphics/sampler.h"
#include "resources/resource_loader.h"
#include "utils/auto_release.h"
#include "window.h"

namespace ufps
{
    struct RenderTarget
    {
        FrameBuffer fb;
        std::uint64_t color_texture_bindless_handle_0;
        std::uint64_t color_texture_bindless_handle_1;
        std::uint64_t color_texture_bindless_handle_2;
        std::uint64_t color_texture_bindless_handle_3;
        std::uint64_t color_texture_bindless_handle_4;
        std::uint64_t color_texture_bindless_handle_5;
        std::uint64_t color_texture_bindless_handle_6;
        std::uint64_t depth_texture_bindless_handle;
    };

    class Renderer
    {
    public:
        Renderer(const Window &window);
        virtual ~Renderer() = default;

        auto render(Scene &scene, Duration delta) -> void;

    protected:
        static auto create_program(
            std::string_view program_name,
            std::string_view vertex_path,
            std::string_view vertex_name,
            std::string_view fragment_path,
            std::string_view fragment_name) -> ufps::Program;

        static auto create_program(
            std::string_view program_name,
            std::string_view compute_path,
            std::string_view compute_name) -> ufps::Program;

        virtual auto post_render(Scene &scene, const Camera &camera) -> void;

        auto execute_debug_layer(DebugLayerType type) -> void;

        const Window &_window;
        AutoRelease<::GLuint> _dummy_vao;
        CommandBuffer _static_command_buffer;
        CommandBuffer _dynamic_command_buffer;
        CommandBuffer _static_forward_transparency_command_buffer;
        CommandBuffer _dynamic_forward_transparency_command_buffer;
        CommandBuffer _post_processing_command_buffer;
        CommandBuffer _gun_command_buffer;
        Entity _post_process_sprite;
        MultiBuffer<PersistentBuffer> _camera_buffer;
        MultiBuffer<PersistentBuffer> _light_buffer;
        Buffer _static_object_data_buffer;
        MultiBuffer<PersistentBuffer> _dynamic_object_data_buffer;
        Buffer _static_transparent_object_data_buffer;
        MultiBuffer<PersistentBuffer> _dynamic_transparent_object_data_buffer;
        MultiBuffer<PersistentBuffer> _gun_object_data_buffer;
        Buffer _luminance_histogram_buffer;
        Buffer _average_luminance_buffer;
        Buffer _ssao_samples_buffer;
        Program _gbuffer_program;
        Program _light_pass_program;
        Program _forward_transparency_program;
        Program _tone_map_program;
        Program _luminance_program;
        Program _average_luminance_program;
        Program _ssao_program;
        Program _ssao_blur_program;
        Program _chromatic_aberration_program;
        Program _bloom_downsample_program;
        Program _bloom_upsample_program;
        Program _bloom_mix_program;
        Program _decal_program;
        MultiBuffer<PersistentBuffer> _decal_buffer;
        Program _particle_program;
        Program _particle_update_program;
        Buffer _particle_buffer;
        Sampler _ssao_noise_sampler;
        std::uint64_t _ssao_noise_texture_bindless_handle;
        Sampler _fb_sampler;
        RenderTarget _gbuffer_rt;
        RenderTarget _light_pass_rt;
        RenderTarget _forward_transparency_rt;
        RenderTarget _tone_map_rt;
        RenderTarget _ssao_rt;
        RenderTarget _ssao_blur_rt;
        RenderTarget _chromatic_aberration_rt;
        std::vector<RenderTarget> _bloom_mips;
        RenderTarget _bloom_rt;
        FrameBuffer *_final_fb;
        bool _enable_post_processing;
        MultiBuffer<PersistentBuffer> _debug_line_buffer;
        Program _debug_line_program;
        Program _debug_light_program;
        MultiBuffer<PersistentBuffer> _bone_buffer;

    private:
        auto execute_gbuffer_pass(Scene &scene, EntityType type, bool clear) -> void;
        auto execute_decal_pass(Scene &scene) -> void;
        auto execute_gun_gbuffer_pass(Scene &scene) -> void;
        auto execute_lighting_pass(Scene &scene) -> void;
        auto execute_gun_lighting_pass(Scene &scene) -> void;
        auto execute_particle_pass(Duration delta) -> void;
        auto execute_bloom_pass(Scene &scene) -> void;
        auto execute_forward_transparency_pass(Scene &scene, EntityType type, bool clear) -> void;
        auto execute_luminance_histogram_pass(Scene &scene) -> void;
        auto execute_luminance_average_pass(Scene &scene, Duration delta) -> void;
        auto execute_ssao_pass(Scene &scene) -> void;
        auto execute_tone_mapping_pass(Scene &scene) -> void;
        auto execute_chromatic_aberration_pass(Scene &scene) -> void;
    };
}