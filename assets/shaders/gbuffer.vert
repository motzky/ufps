#version 460 core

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

struct ObjectData
{
    mat4 model;
    uvec2 albedo_tex_bindless_handle;
    uvec2 normal_tex_bindless_handle;
    uvec2 specular_tex_bindless_handle;
    uvec2 roughness_tex_bindless_handle;
    uvec2 ao_tex_bindless_handle;
    uvec2 emissive_tex_bindless_handle;
    float opacity;
    float emissive_strength;
    uint normal_compressed;
    uint bone_offset;
};

layout(binding = 0, std430) readonly buffer vertices
{
    VertexData data[];
};

layout(binding = 1, std430) readonly buffer camera
{
    mat4 view;
    mat4 projection;
    float camera_position[3];
};

layout(binding = 2, std430) readonly buffer objects
{
    ObjectData object_data[];
};

layout(binding = 3, std430) readonly buffer bones
{
    mat4 bone_pallete[];
};

layout(location = 0) uniform float u_mask;

vec3 get_position(uint index)
{    
    uint bone_offset = object_data[gl_DrawID].bone_offset;

    if(bone_offset >= 65537)
    {
        return vec3(
            data[index].position[0],
            data[index].position[1],
            data[index].position[2]
        );
    }

    mat4 bone0 = bone_pallete[bone_offset + data[index].weights[0].bone_index] * data[index].weights[0].weight;
    mat4 bone1 = bone_pallete[bone_offset + data[index].weights[1].bone_index] * data[index].weights[1].weight;
    mat4 bone2 = bone_pallete[bone_offset + data[index].weights[2].bone_index] * data[index].weights[2].weight;
    mat4 bone3 = bone_pallete[bone_offset + data[index].weights[3].bone_index] * data[index].weights[3].weight;

    return ((bone0 + bone1 + bone2 + bone3) *vec4(    
        data[index].position[0],
        data[index].position[1],
        data[index].position[2],
        1.0)).xyz;
}
vec3 get_normal(uint index)
{
    return vec3(
        data[index].normal[0],
        data[index].normal[1],
        data[index].normal[2]
    );
}
vec3 get_tangent(uint index)
{
    return vec3(
        data[index].tangent[0],
        data[index].tangent[1],
        data[index].tangent[2]
    );
}
vec3 get_bitangent(uint index)
{
    return vec3(
        data[index].bitangent[0],
        data[index].bitangent[1],
        data[index].bitangent[2]
    );
}
vec2 get_uv(uint index)
{
    return vec2(data[index].uv[0],
                data[index].uv[1]);
}

layout(location = 0) out flat uvec2 albedo_bindless_handle;
layout(location = 1) out flat uvec2 normal_bindless_handle;
layout(location = 2) out flat uvec2 specular_bindless_handle;
layout(location = 3) out flat uvec2 roughness_bindless_handle;
layout(location = 4) out flat uvec2 ao_bindless_handle;
layout(location = 5) out flat uvec2 emissive_bindless_handle;
layout(location = 6) out flat uint normal_compressed;
layout(location = 7) out flat float opacity;
layout(location = 8) out flat float emissive_strength;
layout(location = 9) out vec2 uv;
layout(location = 10) out vec4 frag_position;
layout(location = 11) out mat3 tbn;

void main()
{
    mat3 normal_mat = transpose(inverse(mat3(object_data[gl_DrawID].model)));

    frag_position = object_data[gl_DrawID].model * vec4(get_position(gl_VertexID), 1.0);
    gl_Position = projection * view * frag_position;
    albedo_bindless_handle = object_data[gl_DrawID].albedo_tex_bindless_handle;
    normal_bindless_handle = object_data[gl_DrawID].normal_tex_bindless_handle;
    specular_bindless_handle = object_data[gl_DrawID].specular_tex_bindless_handle;
    roughness_bindless_handle = object_data[gl_DrawID].roughness_tex_bindless_handle;
    ao_bindless_handle = object_data[gl_DrawID].ao_tex_bindless_handle;
    emissive_bindless_handle = object_data[gl_DrawID].emissive_tex_bindless_handle;
    normal_compressed = object_data[gl_DrawID].normal_compressed;
    opacity = object_data[gl_DrawID].opacity;
    emissive_strength = object_data[gl_DrawID].emissive_strength;
    uv = get_uv(gl_VertexID);

    vec3 t = normalize(normal_mat * get_tangent(gl_VertexID));
    vec3 b = normalize(normal_mat * get_bitangent(gl_VertexID));
    vec3 n = normalize(normal_mat * get_normal(gl_VertexID));

    tbn = mat3(t,b,n);

}
