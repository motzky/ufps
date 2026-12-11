#pragma once

#include "graphics/color.h"
#include "math/bounded_number.h"

namespace ufps
{
    struct ToneMapOptions
    {
        BoundedFloat<0.f, 100.f> max_brightness = 1.f;
        BoundedFloat<0.f, 50.f> contrast = 1.f;
        BoundedFloat<0.f, 1.f> linear_section_start = .22f;
        BoundedFloat<0.f, 1.f> linear_section_length = .4f;
        BoundedFloat<0.f, 3.f> black_tightness = 1.33f;
        BoundedFloat<0.f, 1.f> pedestal = 0.f;
        BoundedFloat<0.f, 5.f> gamma = 2.2f;
    };

    struct SSAOOptions
    {
        bool enabled = true;
        BoundedUint32<1u, 64u> sample_count = 64u;
        BoundedFloat<0.1f, 2.f> radius = .75f;
        BoundedFloat<0.01f, 0.1f> bias = .025f;
        BoundedFloat<1.f, 4.f> power = 2.f;
    };

    struct ExposureOptions
    {
        BoundedFloat<-10.f, 10.f> min_log_luminance = -8.f;
        BoundedFloat<-10.f, 10.f> max_log_luminance = 3.5f;
        BoundedFloat<.1f, 5.f> tau = 3.0f;
    };

    struct FogOptions
    {
        Color color = Color::black();
        BoundedFloat<0.f, 0.2f> density = 0.02f;
    };

    struct ChromaticAberrationOptions
    {
        BoundedFloat<-0.1f, 0.1f> red_offset = .009f;
        BoundedFloat<-0.1f, 0.1f> green_offset = .006f;
        BoundedFloat<-0.1f, 0.1f> blue_offset = -.006f;
        BoundedFloat<0.0f, 1.f> strength = .5f;
    };

    struct VignetteOptions
    {
        Color color = Color::black();
        BoundedFloat<0.f, 1.f> strength = .5f;
        BoundedFloat<0.f, 1.f> feather = .1f;
    };

    struct FilmGrainOptions
    {
        BoundedFloat<0.f, 1.f> strength = .01f;
    };

    struct BloomOptions
    {
        BoundedFloat<0.f, .1f> filter_radius = .005f;
        BoundedFloat<0.f, 1.f> mix_amount = .04f;
        BoundedFloat<0.f, 10.f> threshold = 1.f;
    };

    struct PostProcessingOptions
    {
        ToneMapOptions tone_map_options;
        SSAOOptions ssao_options;
        ExposureOptions exposure_options;
        FogOptions fog_options;
        ChromaticAberrationOptions chromatic_aberration_options;
        VignetteOptions vignette_options;
        FilmGrainOptions film_grain_options;
        BloomOptions bloom_options;
    };
}