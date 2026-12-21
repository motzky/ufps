#version 460 core
#extension GL_ARB_bindless_texture : require

struct Weight
{
    uint bone_index;
    float weight;
};

struct VertexData
{
    float position[3];
    float normal[3];
    float tangent[3];
    float bitangent[3];
    float uv[2];
    Weight weights[4];
};

layout(binding = 0, std430) readonly buffer vertices {
    VertexData data[];
};

layout(binding = 1, std430) readonly buffer camera
{
    mat4 view;
    mat4 projection;
    float camera_position[3];
    float pad;
};

struct Decal
{
    mat4 model;
    mat4 inv_model;
    uvec2 tex;
};

layout(binding = 2, std430) readonly buffer decals_buffer
{
    Decal decals[];
};

layout(bindless_sampler, location = 0) uniform sampler2D position_texture;
layout(bindless_sampler, location = 1) uniform sampler2D normal_texture;

layout(location = 0) in flat uint instance_id;

layout(location = 0) out vec4 out_color;
layout(location = 1) out vec4 out_normal;
layout(location = 2) out vec4 out_pos;
layout(location = 3) out vec4 out_specular;
layout(location = 4) out vec4 out_emissive;

void main()
{
    mat4 inv_model = decals[instance_id].inv_model;

    vec3 world_frag_pos = texelFetch(position_texture, ivec2(gl_FragCoord.xy), 0).xyz;
    vec3 decal_frag_pos = (inv_model * vec4(world_frag_pos, 1.0)).xyz;

    if(
        clamp(decal_frag_pos.x, -1.0, 1.0) != decal_frag_pos.x ||
        clamp(decal_frag_pos.y, -1.0, 1.0) != decal_frag_pos.y ||
        clamp(decal_frag_pos.z, -1.0, 1.0) != decal_frag_pos.z)
    {
        discard;
    }

    vec2 decal_uv = vec2(decal_frag_pos.x, decal_frag_pos.z);
    decal_uv = (decal_uv + vec2(1.0)) / vec2(2.0);

    vec4 decal_color = texture(sampler2D(decals[instance_id].tex), decal_uv);
    if(decal_color.a < 0.001)
    {
        discard;
    }

    vec4 n = texelFetch(normal_texture, ivec2(gl_FragCoord.xy), 0);

    out_color = decal_color;
    out_pos = vec4(0.0f);
    out_normal = n;
    out_specular = vec4(0.0f);
    out_emissive = vec4(0.0f);

}