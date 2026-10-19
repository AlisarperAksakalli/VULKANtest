#pragma once
#define CGLTF_IMPLEMENTATION
#include "cgltf.h"
#include <random>
#include <iostream>
#include <numbers>
// ---------------------------------------------------------------------------
// Math helpers (column-major, right-handed, Vulkan NDC)
// ---------------------------------------------------------------------------

struct Mat4 { float m[16]{}; };
struct Vec3 {
    float x = 0;
    float y = 0;
    float z = 0;
};
struct Vec4 {
    float x, y, z, w;
};

static Vec4 mat4_mul_vec4(const Mat4& m, float x, float y, float z, float w)
{
    return {
        m.m[0] * x + m.m[4] * y + m.m[8] * z + m.m[12] * w,
        m.m[1] * x + m.m[5] * y + m.m[9] * z + m.m[13] * w,
        m.m[2] * x + m.m[6] * y + m.m[10] * z + m.m[14] * w,
        m.m[3] * x + m.m[7] * y + m.m[11] * z + m.m[15] * w
    };
}

static float radians(float deg) { return deg * (static_cast<float>(std::numbers::pi) / 180.f); } //3.14159265f
static Mat4 mat4_identity() {
    Mat4 r{};
    r.m[0] = r.m[5] = r.m[10] = r.m[15] = 1.f;
    return r;
}

static Mat4 mat4_mul(const Mat4& a, const Mat4& b) {
    Mat4 r{};
    for (int row = 0;row < 4;++row)
        for (int col = 0;col < 4;++col)
            for (int k = 0;k < 4;++k)
                r.m[col * 4 + row] += a.m[k * 4 + row] * b.m[col * 4 + k];
    return r;
}
static const uint32_t VERT_SPV[] = {
    0x07230203,0x00010000,0x0008000a,0x00000031,0x00000000,0x00020011,
    0x00000001,0x0006000b,0x00000001,0x4c534c47,0x6474732e,0x3035342e,
    0x00000000,0x0003000e,0x00000000,0x00000001,0x000a000f,0x00000000,
    0x00000004,0x6e69616d,0x00000000,0x0000000d,0x00000012,0x00000027,
    0x0000002b,0x0000002e,0x00030003,0x00000002,0x000001c2,0x00040005,
    0x00000004,0x6e69616d,0x00000000,0x00060005,0x0000000b,0x505f6c67,
    0x65567265,0x78657472,0x00000000,0x00060006,0x0000000b,0x00000000,
    0x505f6c67,0x7469736f,0x006e6f69,0x00070006,0x0000000b,0x00000001,
    0x505f6c67,0x746e696f,0x657a6953,0x00000000,0x00070006,0x0000000b,
    0x00000002,0x435f6c67,0x4470696c,0x61747369,0x0065636e,0x00070006,
    0x0000000b,0x00000003,0x435f6c67,0x446c6c75,0x61747369,0x0065636e,
    0x00030005,0x0000000d,0x00000000,0x00040005,0x00000012,0x736f5061,
    0x00000000,0x00040005,0x00000019,0x00005350,0x00000000,0x00030006,
    0x00000019,0x00000000,0x00030005,0x0000001b,0x00006370,0x00050005,
    0x00000027,0x67617266,0x6f6c6f43,0x00000072,0x00040005,0x0000002b,
    0x6f436e69,0x00726f6c,0x00040047,0x00000012,0x0000001e,0x00000000,
    0x00040047,0x0000002b,0x0000001e,0x00000001,0x00040047,0x00000027,
    0x0000001e,0x00000000,0x00050048,0x0000000b,0x00000000,0x0000000b,
    0x00000000,0x00050048,0x0000000b,0x00000001,0x0000000b,0x00000001,
    0x00050048,0x0000000b,0x00000002,0x0000000b,0x00000003,0x00050048,
    0x0000000b,0x00000003,0x0000000b,0x00000004,0x00030047,0x0000000b,
    0x00000002,0x00040048,0x00000019,0x00000000,0x00000005,0x00050048,
    0x00000019,0x00000000,0x00000023,0x00000000,0x00050048,0x00000019,
    0x00000000,0x00000007,0x00000010,0x00030047,0x00000019,0x00000002,
    0x00020013,0x00000002,0x00030021,0x00000003,0x00000002,0x00030016,
    0x00000006,0x00000020,0x00040017,0x00000007,0x00000006,0x00000004,
    0x00040017,0x00000008,0x00000006,0x00000002,0x00040015,0x00000009,
    0x00000020,0x00000000,0x0004002b,0x00000009,0x0000000a,0x00000001,
    0x0004001c,0x0000000c,0x00000006,0x0000000a,0x0006001e,0x0000000b,
    0x00000007,0x00000006,0x0000000c,0x0000000c,0x00040020,0x0000000e,
    0x00000003,0x0000000b,0x0004003b,0x0000000e,0x0000000d,0x00000003,
    0x00040015,0x0000000f,0x00000020,0x00000001,0x0004002b,0x0000000f,
    0x00000010,0x00000000,0x00040017,0x00000011,0x00000006,0x00000003,
    0x00040020,0x00000013,0x00000001,0x00000011,0x0004003b,0x00000013,
    0x00000012,0x00000001,0x00040018,0x00000018,0x00000007,0x00000004,
    0x0003001e,0x00000019,0x00000018,0x00040020,0x0000001a,0x00000009,
    0x00000019,0x0004003b,0x0000001a,0x0000001b,0x00000009,0x00040020,
    0x0000001c,0x00000009,0x00000018,0x0004002b,0x00000006,0x00000020,
    0x3f800000,0x00040020,0x00000026,0x00000003,0x00000011,0x0004003b,
    0x00000026,0x00000027,0x00000003,0x00040020,0x0000002a,0x00000001,
    0x00000011,0x0004003b,0x0000002a,0x0000002b,0x00000001,0x00050036,
    0x00000002,0x00000004,0x00000000,0x00000003,0x000200f8,0x00000005,
    0x00050041,0x0000001c,0x0000001d,0x0000001b,0x00000010,0x0004003d,
    0x00000018,0x0000001e,0x0000001d,0x0004003d,0x00000011,0x0000001f,
    0x00000012,0x00050051,0x00000006,0x00000021,0x0000001f,0x00000000,
    0x00050051,0x00000006,0x00000022,0x0000001f,0x00000001,0x00050051,
    0x00000006,0x00000023,0x0000001f,0x00000002,0x00070050,0x00000007,
    0x00000024,0x00000021,0x00000022,0x00000023,0x00000020,0x00050091,
    0x00000007,0x00000025,0x0000001e,0x00000024,0x00050041,0x00000026,
    0x00000028,0x0000000d,0x00000010,0x0003003e,0x00000028,0x00000025,
    0x0004003d,0x00000011,0x0000002c,0x0000002b,0x0003003e,0x00000027,
    0x0000002c,0x000100fd,0x00010038
};

// frag.glsl ? frag.spv
static const uint32_t FRAG_SPV[] = {
    0x07230203,0x00010000,0x0008000a,0x00000013,0x00000000,0x00020011,
    0x00000001,0x0006000b,0x00000001,0x4c534c47,0x6474732e,0x3035342e,
    0x00000000,0x0003000e,0x00000000,0x00000001,0x0008000f,0x00000004,
    0x00000004,0x6e69616d,0x00000000,0x00000009,0x0000000b,0x00000012,
    0x00030010,0x00000004,0x00000007,0x00030003,0x00000002,0x000001c2,
    0x00040005,0x00000004,0x6e69616d,0x00000000,0x00050005,0x00000009,
    0x4374756f,0x726f6c6f,0x00000000,0x00050005,0x0000000b,0x67617266,
    0x6f6c6f43,0x00000072,0x00040005,0x00000012,0x67617266,0x00000000,
    0x00040047,0x00000009,0x0000001e,0x00000000,0x00040047,0x0000000b,
    0x0000001e,0x00000000,0x00040047,0x00000012,0x0000001e,0x00000000,
    0x00020013,0x00000002,0x00030021,0x00000003,0x00000002,0x00030016,
    0x00000006,0x00000020,0x00040017,0x00000007,0x00000006,0x00000004,
    0x00040020,0x00000008,0x00000003,0x00000007,0x0004003b,0x00000008,
    0x00000009,0x00000003,0x00040017,0x0000000a,0x00000006,0x00000003,
    0x00040020,0x0000000c,0x00000001,0x0000000a,0x0004003b,0x0000000c,
    0x0000000b,0x00000001,0x0004002b,0x00000006,0x00000010,0x3f800000,
    0x00040020,0x00000011,0x00000001,0x0000000a,0x0004003b,0x00000011,
    0x00000012,0x00000001,0x00050036,0x00000002,0x00000004,0x00000000,
    0x00000003,0x000200f8,0x00000005,0x0004003d,0x0000000a,0x0000000d,
    0x0000000b,0x00050051,0x00000006,0x0000000e,0x0000000d,0x00000000,
    0x00050051,0x00000006,0x0000000f,0x0000000d,0x00000001,0x00050051,
    0x00000006,0x00000013,0x0000000d,0x00000002,0x00070050,0x00000007,
    0x00000014,0x0000000e,0x0000000f,0x00000013,0x00000010,0x0003003e,
    0x00000009,0x00000014,0x000100fd,0x00010038
};
struct Vertex { float pos[3]; float col[3]; };


static const Vertex VERTICES[] = {
    // Front (+Z) — red
    {{-0.5f,-0.5f, 0.5f},{1,0,0}}, {{ 0.5f,-0.5f, 0.5f},{1,0,0}},
    {{ 0.5f, 0.5f, 0.5f},{1,0,0}}, {{-0.5f, 0.5f, 0.5f},{1,0,0}},
    // Back  (-Z) — green
    {{ 0.5f,-0.5f,-0.5f},{0,1,0}}, {{-0.5f,-0.5f,-0.5f},{0,1,0}},
    {{-0.5f, 0.5f,-0.5f},{0,1,0}}, {{ 0.5f, 0.5f,-0.5f},{0,1,0}},
    // Left  (-X) — blue
    {{-0.5f,-0.5f,-0.5f},{0,0,1}}, {{-0.5f,-0.5f, 0.5f},{0,0,1}},
    {{-0.5f, 0.5f, 0.5f},{0,0,1}}, {{-0.5f, 0.5f,-0.5f},{0,0,1}},
    // Right (+X) — yellow
    {{ 0.5f,-0.5f, 0.5f},{1,1,0}}, {{ 0.5f,-0.5f,-0.5f},{1,1,0}},
    {{ 0.5f, 0.5f,-0.5f},{1,1,0}}, {{ 0.5f, 0.5f, 0.5f},{1,1,0}},
    // Top   (+Y) — cyan
    {{-0.5f, 0.5f, 0.5f},{0,1,1}}, {{ 0.5f, 0.5f, 0.5f},{0,1,1}},
    {{ 0.5f, 0.5f,-0.5f},{0,1,1}}, {{-0.5f, 0.5f,-0.5f},{0,1,1}},
    // Bottom(-Y) — magenta
    {{-0.5f,-0.5f,-0.5f},{1,0,1}}, {{ 0.5f,-0.5f,-0.5f},{1,0,1}},
    {{ 0.5f,-0.5f, 0.5f},{1,0,1}}, {{-0.5f,-0.5f, 0.5f},{1,0,1}},
};
Vec3 colour = { 0,0,1 };
Vec3 colour2 = { 1,1,1 };
Vec3 colour3 = { 0,1,0 };
static const Vertex VERTICES2[] = {
    {{-0.5f,-0.5f, 0.5f},{colour2.x,colour2.y,colour2.z}}, {{ 0.5f,-0.5f, 0.5f},{colour2.x,colour2.y,colour2.z}},
    {{ 0.5f, 0.5f, 0.5f},{colour2.x,colour2.y,colour2.z}}, {{-0.5f, 0.5f, 0.5f},{colour2.x,colour2.y,colour2.z}},

    {{ 0.5f,-0.5f,-0.5f},{colour2.x,colour2.y,colour2.z}}, {{-0.5f,-0.5f,-0.5f},{colour2.x,colour2.y,colour2.z}},
    {{-0.5f, 0.5f,-0.5f},{colour2.x,colour2.y,colour2.z}}, {{ 0.5f, 0.5f,-0.5f},{colour2.x,colour2.y,colour2.z}},

    {{-0.5f,-0.5f,-0.5f},{colour2.x,colour2.y,colour2.z}}, {{-0.5f,-0.5f, 0.5f},{colour2.x,colour2.y,colour2.z}},
    {{-0.5f, 0.5f, 0.5f},{colour2.x,colour2.y,colour2.z}}, {{-0.5f, 0.5f,-0.5f},{colour2.x,colour2.y,colour2.z}},

    {{ 0.5f,-0.5f, 0.5f},{colour2.x,colour2.y,colour2.z}}, {{ 0.5f,-0.5f,-0.5f},{colour2.x,colour2.y,colour2.z}},
    {{ 0.5f, 0.5f,-0.5f},{colour2.x,colour2.y,colour2.z}}, {{ 0.5f, 0.5f, 0.5f},{colour2.x,colour2.y,colour2.z}},

    {{-0.5f, 0.5f, 0.5f},{colour2.x,colour2.y,colour2.z}}, {{ 0.5f, 0.5f, 0.5f},{colour2.x,colour2.y,colour2.z}},
    {{ 0.5f, 0.5f,-0.5f},{colour2.x,colour2.y,colour2.z}}, {{-0.5f, 0.5f,-0.5f},{colour2.x,colour2.y,colour2.z}},

    {{-0.5f,-0.5f,-0.5f},{colour2.x,colour2.y,colour2.z}}, {{ 0.5f,-0.5f,-0.5f},{colour2.x,colour2.y,colour2.z}},
    {{ 0.5f,-0.5f, 0.5f},{colour2.x,colour2.y,colour2.z}}, {{-0.5f,-0.5f, 0.5f},{colour2.x,colour2.y,colour2.z}},
};
static const Vertex VERTICES3[] = {
    {{-0.5f,-0.5f, 0.5f},{colour.x,colour.y,colour.z}}, {{ 0.5f,-0.5f, 0.5f},{colour.x,colour.y,colour.z}},
    {{ 0.5f, 0.5f, 0.5f},{colour.x,colour.y,colour.z}}, {{-0.5f, 0.5f, 0.5f},{colour.x,colour.y,colour.z}},
    
    {{ 0.5f,-0.5f,-0.5f},{colour.x,colour.y,colour.z}}, {{-0.5f,-0.5f,-0.5f},{colour.x,colour.y,colour.z}},
    {{-0.5f, 0.5f,-0.5f},{colour.x,colour.y,colour.z}}, {{ 0.5f, 0.5f,-0.5f},{colour.x,colour.y,colour.z}},
    
    {{-0.5f,-0.5f,-0.5f},{colour.x,colour.y,colour.z}}, {{-0.5f,-0.5f, 0.5f},{colour.x,colour.y,colour.z}},
    {{-0.5f, 0.5f, 0.5f},{colour.x,colour.y,colour.z}}, {{-0.5f, 0.5f,-0.5f},{colour.x,colour.y,colour.z}},
    
    {{ 0.5f,-0.5f, 0.5f},{colour.x,colour.y,colour.z}}, {{ 0.5f,-0.5f,-0.5f},{colour.x,colour.y,colour.z}},
    {{ 0.5f, 0.5f,-0.5f},{colour.x,colour.y,colour.z}}, {{ 0.5f, 0.5f, 0.5f},{colour.x,colour.y,colour.z}},
    
    {{-0.5f, 0.5f, 0.5f},{colour.x,colour.y,colour.z}}, {{ 0.5f, 0.5f, 0.5f},{colour.x,colour.y,colour.z}},
    {{ 0.5f, 0.5f,-0.5f},{colour.x,colour.y,colour.z}}, {{-0.5f, 0.5f,-0.5f},{colour.x,colour.y,colour.z}},
    
    {{-0.5f,-0.5f,-0.5f},{colour.x,colour.y,colour.z}}, {{ 0.5f,-0.5f,-0.5f},{colour.x,colour.y,colour.z}},
    {{ 0.5f,-0.5f, 0.5f},{colour.x,colour.y,colour.z}}, {{-0.5f,-0.5f, 0.5f},{colour.x,colour.y,colour.z}},
};
static const Vertex VERTICES4[] = {
    {{-0.5f,-0.5f, 0.5f},{colour3.x,colour3.y,colour3.z}}, {{ 0.5f,-0.5f, 0.5f},{colour3.x,colour3.y,colour3.z}},
    {{ 0.5f, 0.5f, 0.5f},{colour3.x,colour3.y,colour3.z}}, {{-0.5f, 0.5f, 0.5f},{colour3.x,colour3.y,colour3.z}},

    {{ 0.5f,-0.5f,-0.5f},{colour3.x,colour3.y,colour3.z}}, {{-0.5f,-0.5f,-0.5f},{colour3.x,colour3.y,colour3.z}},
    {{-0.5f, 0.5f,-0.5f},{colour3.x,colour3.y,colour3.z}}, {{ 0.5f, 0.5f,-0.5f},{colour3.x,colour3.y,colour3.z}},

    {{-0.5f,-0.5f,-0.5f},{colour3.x,colour3.y,colour3.z}}, {{-0.5f,-0.5f, 0.5f},{colour3.x,colour3.y,colour3.z}},
    {{-0.5f, 0.5f, 0.5f},{colour3.x,colour3.y,colour3.z}}, {{-0.5f, 0.5f,-0.5f},{colour3.x,colour3.y,colour3.z}},

    {{ 0.5f,-0.5f, 0.5f},{colour3.x,colour3.y,colour3.z}}, {{ 0.5f,-0.5f,-0.5f},{colour3.x,colour3.y,colour3.z}},
    {{ 0.5f, 0.5f,-0.5f},{colour3.x,colour3.y,colour3.z}}, {{ 0.5f, 0.5f, 0.5f},{colour3.x,colour3.y,colour3.z}},

    {{-0.5f, 0.5f, 0.5f},{colour3.x,colour3.y,colour3.z}}, {{ 0.5f, 0.5f, 0.5f},{colour3.x,colour3.y,colour3.z}},
    {{ 0.5f, 0.5f,-0.5f},{colour3.x,colour3.y,colour3.z}}, {{-0.5f, 0.5f,-0.5f},{colour3.x,colour3.y,colour3.z}},

    {{-0.5f,-0.5f,-0.5f},{colour3.x,colour3.y,colour3.z}}, {{ 0.5f,-0.5f,-0.5f},{colour3.x,colour3.y,colour3.z}},
    {{ 0.5f,-0.5f, 0.5f},{colour3.x,colour3.y,colour3.z}}, {{-0.5f,-0.5f, 0.5f},{colour3.x,colour3.y,colour3.z}},
};
std::vector<Vertex> makeCubeVertices(Vec3 color)
{
    return {
        {{-0.5f,-0.5f, 0.5f}, {color.x,color.y,color.z}},
        {{ 0.5f,-0.5f, 0.5f}, {color.x,color.y,color.z}},
        {{ 0.5f, 0.5f, 0.5f}, {color.x,color.y,color.z}},
        {{-0.5f, 0.5f, 0.5f}, {color.x,color.y,color.z}},

        {{ 0.5f,-0.5f,-0.5f}, {color.x,color.y,color.z}},
        {{-0.5f,-0.5f,-0.5f}, {color.x,color.y,color.z}},
        {{-0.5f, 0.5f,-0.5f}, {color.x,color.y,color.z}},
        {{ 0.5f, 0.5f,-0.5f}, {color.x,color.y,color.z}},

        {{-0.5f,-0.5f,-0.5f}, {color.x,color.y,color.z}},
        {{-0.5f,-0.5f, 0.5f}, {color.x,color.y,color.z}},
        {{-0.5f, 0.5f, 0.5f}, {color.x,color.y,color.z}},
        {{-0.5f, 0.5f,-0.5f}, {color.x,color.y,color.z}},

        {{ 0.5f,-0.5f, 0.5f}, {color.x,color.y,color.z}},
        {{ 0.5f,-0.5f,-0.5f}, {color.x,color.y,color.z}},
        {{ 0.5f, 0.5f,-0.5f}, {color.x,color.y,color.z}},
        {{ 0.5f, 0.5f, 0.5f}, {color.x,color.y,color.z}},

        {{-0.5f, 0.5f, 0.5f}, {color.x,color.y,color.z}},
        {{ 0.5f, 0.5f, 0.5f}, {color.x,color.y,color.z}},
        {{ 0.5f, 0.5f,-0.5f}, {color.x,color.y,color.z}},
        {{-0.5f, 0.5f,-0.5f}, {color.x,color.y,color.z}},

        {{-0.5f,-0.5f,-0.5f}, {color.x,color.y,color.z}},
        {{ 0.5f,-0.5f,-0.5f}, {color.x,color.y,color.z}},
        {{ 0.5f,-0.5f, 0.5f}, {color.x,color.y,color.z}},
        {{-0.5f,-0.5f, 0.5f}, {color.x,color.y,color.z}}
    };
}
static const uint16_t INDICES[] = {
     0, 1, 2,  2, 3, 0,   // front
     4, 5, 6,  6, 7, 4,   // back
     8, 9,10, 10,11, 8,   // left
    12,13,14, 14,15,12,   // right
    16,17,18, 18,19,16,   // top
    20,21,22, 22,23,20,   // bottom
};
struct AABB {
    Vec3 min;
    Vec3 max;
};
AABB makeAABB(Vec3 position, Vec3 halfSize) {
    return {
        { position.x - halfSize.x, position.y - halfSize.y, position.z - halfSize.z },
        { position.x + halfSize.x, position.y + halfSize.y, position.z + halfSize.z }
    };
}

bool intersects(const AABB& a, const AABB& b) {
    return (a.min.x <= b.max.x && a.max.x >= b.min.x) &&
        (a.min.y <= b.max.y && a.max.y >= b.min.y) &&
        (a.min.z <= b.max.z && a.max.z >= b.min.z);
}
void updateVertexBuffer(VkDevice device, VkDeviceMemory memory, const Vertex* data, size_t size) {
    void* dst;
    vkMapMemory(device, memory, 0, size, 0, &dst);
    memcpy(dst, data, size);
    vkUnmapMemory(device, memory);
}
static constexpr uint32_t INDEX_COUNT = sizeof(INDICES) / sizeof(INDICES[0]);
//static constexpr uint32_t INDEX_COUNT2 = sizeof(INDICES2) / sizeof(INDICES2[0]);
static Mat4 mat4_lookat(float eyeX, float eyeY, float eyeZ,
    float centX, float centY, float centZ,
    float upX, float upY, float upZ)
{
    // Forward vector (direction camera looks)
    float fx = centX - eyeX, fy = centY - eyeY, fz = centZ - eyeZ;
    float flen = sqrtf(fx * fx + fy * fy + fz * fz);
    fx /= flen; fy /= flen; fz /= flen;

    // Right vector (cross product of forward and up)
    float rx = fy * upZ - fz * upY;
    float ry = fz * upX - fx * upZ;
    float rz = fx * upY - fy * upX;
    float rlen = sqrtf(rx * rx + ry * ry + rz * rz);
    rx /= rlen; ry /= rlen; rz /= rlen;

    // Recomputed up vector
    float ux = ry * fz - rz * fy;
    float uy = rz * fx - rx * fz;
    float uz = rx * fy - ry * fx;

    Mat4 r = mat4_identity();
    r.m[0] = rx;  r.m[4] = ry;  r.m[8] = rz;
    r.m[1] = ux;  r.m[5] = uy;  r.m[9] = uz;
    r.m[2] = -fx; r.m[6] = -fy; r.m[10] = -fz;
    r.m[12] = -(rx * eyeX + ry * eyeY + rz * eyeZ);
    r.m[13] = -(ux * eyeX + uy * eyeY + uz * eyeZ);
    r.m[14] = (fx * eyeX + fy * eyeY + fz * eyeZ);
    return r;
}
static Mat4 mat4_rotate_y(float rad) {
    Mat4 r = mat4_identity();
    float c = cosf(rad), s = sinf(rad);
    r.m[0] = c; r.m[8] = s;   // <-- sign flipped here
    r.m[2] = -s; r.m[10] = c;  // <-- and here
    return r;
}

static Mat4 mat4_rotate_x(float rad) {
    Mat4 r = mat4_identity();
    float c = cosf(rad), s = sinf(rad);
    r.m[5] = c; r.m[9] = -s;
    r.m[6] = s; r.m[10] = c;
    return r;
}
static Mat4 mat4_rotate_z(float rad) {
    Mat4 r = mat4_identity();
    float c = cosf(rad), s = sinf(rad);
    r.m[0] = c; r.m[4] = s;
    r.m[1] = -s; r.m[5] = c;
    return r;
}
static Mat4 mat4_setRotate(float radX, float radY, float radZ) {
    return mat4_mul(mat4_rotate_z(radZ),
        mat4_mul(mat4_rotate_y(radY),
            mat4_rotate_x(radX)));
}
Mat4 mat4_from_quaternion(const btQuaternion& q)
{
    float x = q.x();
    float y = q.y();
    float z = q.z();
    float w = q.w();

    Mat4 m = mat4_identity();

    m.m[0] = 1 - 2 * y * y - 2 * z * z;
    m.m[1] = 2 * x * y + 2 * w * z;
    m.m[2] = 2 * x * z - 2 * w * y;

    m.m[4] = 2 * x * y - 2 * w * z;
    m.m[5] = 1 - 2 * x * x - 2 * z * z;
    m.m[6] = 2 * y * z + 2 * w * x;

    m.m[8] = 2 * x * z + 2 * w * y;
    m.m[9] = 2 * y * z - 2 * w * x;
    m.m[10] = 1 - 2 * x * x - 2 * y * y;

    return m;
}
static Mat4 mat4_scale(float x, float y, float z) {
    Mat4 r = mat4_identity();
    r.m[0] = x;
    r.m[5] = y;
    r.m[10] = z;
    return r;
}

static Mat4 mat4_translate(float x, float y, float z) {
    Mat4 r = mat4_identity();
    r.m[12] = x; r.m[13] = y; r.m[14] = z;
    return r;
}

// Perspective (Vulkan: depth [0,1], Y flipped via negative height)
static Mat4 mat4_perspective(float fovY, float aspect, float zNear, float zFar) {
    Mat4 r{};
    float tanHalf = tanf(fovY * 0.5f);
    r.m[0] = 1.f / (aspect * tanHalf);
    r.m[5] = -1.f / tanHalf;   // flip Y for Vulkan
    r.m[10] = zFar / (zNear - zFar);
    r.m[11] = -1.f;
    r.m[14] = -(zFar * zNear) / (zFar - zNear);
    return r;
}
struct MeshData {
    std::vector<Vertex>   vertices;
    std::vector<uint16_t> indices;
};
MeshData load_obj(const std::string& path, float r = 1.f, float g = 1.f, float b = 1.f, bool rainbow = false) {
    std::ifstream file(path);
    if (!file.is_open()) {
        fprintf(stderr, "Failed to open OBJ: %s\n", path.c_str());
        exit(1);
    }

    struct Vec3f { float x, y, z; };

    std::vector<Vec3f> positions;
    std::vector<Vec3f> normals;

    // Key = "posIdx/normIdx" string, Value = final vertex index
    std::unordered_map<std::string, uint16_t> vertexCache;

    MeshData result;

    std::string line;
    while (std::getline(file, line)) {
        // Strip carriage return for Windows-format files
        if (!line.empty() && line.back() == '\r')
            line.pop_back();

        if (line.empty() || line[0] == '#') continue;

        std::istringstream ss(line);
        std::string token;
        ss >> token;

        if (token == "v") {
            Vec3f p{};
            ss >> p.x >> p.y >> p.z;
            positions.push_back(p);
        }
        else if (token == "vn") {
            Vec3f n{};
            ss >> n.x >> n.y >> n.z;
            normals.push_back(n);
        }
        else if (token == "f") {
            std::vector<uint16_t> faceIndices;
            std::string vertToken;

            while (ss >> vertToken) {
                // Check cache first
                auto it = vertexCache.find(vertToken);
                if (it != vertexCache.end()) {
                    // Already seen this exact vertex — reuse it
                    faceIndices.push_back(it->second);
                    continue;
                }

                // New unique vertex — parse and add it
                int p = -1, t = -1, n = -1;
                if (sscanf(vertToken.c_str(), "%d/%d/%d", &p, &t, &n) == 3)
                {
                }
                else if (sscanf(vertToken.c_str(), "%d//%d", &p, &n) == 2)
                {
                }
                else if (sscanf(vertToken.c_str(), "%d/%d", &p, &t) == 2)
                {
                }
                else if (sscanf(vertToken.c_str(), "%d", &p) == 1)
                {
                }

                Vertex v{};

                // Position (OBJ is 1-indexed)
                int pi = p - 1;
                if (pi >= 0 && pi < (int)positions.size()) {
                    v.pos[0] = positions[pi].x;
                    v.pos[1] = positions[pi].y;
                    v.pos[2] = positions[pi].z;
                }

                // Normal = color
                int ni = n - 1;
                if (ni >= 0 && ni < (int)normals.size()) {
                    v.col[0] = r;//normals[ni].x * 0.5f + 0.5f;
                    v.col[1] = g;//normals[ni].y * 0.5f + 0.5f;
                    v.col[2] = b;//normals[ni].z * 0.5f + 0.5f;
                    if (rainbow) {
                        v.col[0] = normals[ni].x * 0.5f + 0.5f;
                        v.col[1] = normals[ni].y * 0.5f + 0.5f;
                        v.col[2] = normals[ni].z * 0.5f + 0.5f;
                    }
                    else {
                        v.col[0] = r;//normals[ni].x * 0.5f + 0.5f;
                        v.col[1] = g;//normals[ni].y * 0.5f + 0.5f;
                        v.col[2] = b;//normals[ni].z * 0.5f + 0.5f;
                    }
                }
                else {
                    int pi = p - 1;
                    if (pi >= 0 && pi < (int)positions.size()) {
                        v.pos[0] = positions[pi].x;
                        v.pos[1] = positions[pi].y;
                        v.pos[2] = positions[pi].z;
                    }

                    // Color — always assign regardless of normals
                    if (rainbow) {
                        int ni = n - 1;
                        if (ni >= 0 && ni < (int)normals.size()) {
                            v.col[0] = normals[ni].x * 0.5f + 0.5f;
                            v.col[1] = normals[ni].y * 0.5f + 0.5f;
                            v.col[2] = normals[ni].z * 0.5f + 0.5f;
                        }
                        else {
                            // Rainbow requested but no normals — fallback to passed color
                            v.col[0] = r;
                            v.col[1] = g;
                            v.col[2] = b;
                        }
                    }
                    else {
                        // Always use the passed r/g/b color
                        v.col[0] = r;
                        v.col[1] = g;
                        v.col[2] = b;
                    }
                }

                uint16_t newIdx = (uint16_t)result.vertices.size();
                result.vertices.push_back(v);
                vertexCache[vertToken] = newIdx;
                faceIndices.push_back(newIdx);
            }

            // Fan triangulate
            for (size_t i = 1; i + 1 < faceIndices.size(); ++i) {
                result.indices.push_back(faceIndices[0]);
                result.indices.push_back(faceIndices[i]);
                result.indices.push_back(faceIndices[i + 1]);
            }
        }
    }

    /*fprintf(stderr, "OBJ loaded: %zu vertices, %zu indices\n",
        result.vertices.size(), result.indices.size());*/

    return result;
}
static void transform_point(const float m[16], float v[3]) {
    float x = v[0], y = v[1], z = v[2];
    v[0] = m[0] * x + m[4] * y + m[8] * z + m[12];
    v[1] = m[1] * x + m[5] * y + m[9] * z + m[13];
    v[2] = m[2] * x + m[6] * y + m[10] * z + m[14];
}

static void transform_normal(const float m[16], float v[3]) {
    float x = v[0], y = v[1], z = v[2];
    float nx = m[0] * x + m[4] * y + m[8] * z;
    float ny = m[1] * x + m[5] * y + m[9] * z;
    float nz = m[2] * x + m[6] * y + m[10] * z;
    float len = sqrtf(nx * nx + ny * ny + nz * nz);
    if (len > 1e-6f) { nx /= len; ny /= len; nz /= len; }
    v[0] = nx; v[1] = ny; v[2] = nz;
}
// ---------------------------------------------------------------------------
// MTL parser — returns map of material name -> diffuse texture path
// ---------------------------------------------------------------------------


MeshData load_gltf(const std::string& path, float r = 1.f, float g = 1.f, float b = 1.f, bool rainbow = false) {
    MeshData result;

    cgltf_options options{};
    cgltf_data* data = nullptr;
    if (cgltf_parse_file(&options, path.c_str(), &data) != cgltf_result_success) {
        fprintf(stderr, "Failed to parse glTF: %s\n", path.c_str());
        exit(1);
    }
    if (cgltf_load_buffers(&options, data, path.c_str()) != cgltf_result_success) {
        fprintf(stderr, "Failed to load glTF buffers: %s\n", path.c_str());
        cgltf_free(data);
        exit(1);
    }

    // Iterate NODES (not meshes directly) so each part's local transform is applied
    for (cgltf_size ni = 0; ni < data->nodes_count; ++ni) {
        cgltf_node* node = &data->nodes[ni];
        if (!node->mesh) continue;

        float worldMat[16];
        cgltf_node_transform_world(node, worldMat);   // <-- the missing piece

        cgltf_mesh& mesh = *node->mesh;
        for (cgltf_size pi = 0; pi < mesh.primitives_count; ++pi) {
            cgltf_primitive& prim = mesh.primitives[pi];
            if (prim.type != cgltf_primitive_type_triangles) continue;

            cgltf_accessor* posAcc = nullptr;
            cgltf_accessor* normAcc = nullptr;
            for (cgltf_size ai = 0; ai < prim.attributes_count; ++ai) {
                if (prim.attributes[ai].type == cgltf_attribute_type_position) posAcc = prim.attributes[ai].data;
                if (prim.attributes[ai].type == cgltf_attribute_type_normal)   normAcc = prim.attributes[ai].data;
            }
            if (!posAcc) continue;
            if (result.vertices.size() + posAcc->count > 65535) {
                fprintf(stderr, "load_gltf: %s exceeds uint16 index range, skipping rest\n", path.c_str());
                break;
            }

            uint16_t baseIndex = (uint16_t)result.vertices.size();

            for (cgltf_size vi = 0; vi < posAcc->count; ++vi) {
                float pos[3] = { 0,0,0 };
                cgltf_accessor_read_float(posAcc, vi, pos, 3);
                transform_point(worldMat, pos);   // place this vertex where the node says it goes

                float norm[3] = { 0,0,0 };
                if (normAcc) {
                    cgltf_accessor_read_float(normAcc, vi, norm, 3);
                    transform_normal(worldMat, norm);
                }

                Vertex v{};
                v.pos[0] = pos[0]; v.pos[1] = pos[1]; v.pos[2] = pos[2];

                if (rainbow && normAcc) {
                    v.col[0] = norm[0] * 0.5f + 0.5f;
                    v.col[1] = norm[1] * 0.5f + 0.5f;
                    v.col[2] = norm[2] * 0.5f + 0.5f;
                }
                else {
                    v.col[0] = r; v.col[1] = g; v.col[2] = b;
                }
                result.vertices.push_back(v);
            }

            if (prim.indices) {
                for (cgltf_size ii = 0; ii < prim.indices->count; ++ii) {
                    cgltf_uint idx = (cgltf_uint)cgltf_accessor_read_index(prim.indices, ii);
                    result.indices.push_back(baseIndex + (uint16_t)idx);
                }
            }
            else {
                for (cgltf_size ii = 0; ii < posAcc->count; ++ii)
                    result.indices.push_back(baseIndex + (uint16_t)ii);
            }
        }
    }

    cgltf_free(data);
    return result;
}
double distance3D(double x1, double y1, double z1,
    double x2, double y2, double z2)
{
    return std::sqrt(
        std::pow(x2 - x1, 2) +
        std::pow(y2 - y1, 2) +
        std::pow(z2 - z1, 2)
    );
}
int random_int(int min, int max) {
    static std::random_device rd;
    static std::mt19937 gen(rd());
    std::uniform_int_distribution<> dis(min, max);
    return dis(gen);
}