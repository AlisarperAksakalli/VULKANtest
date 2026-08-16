#pragma once
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#include "tex_vert.hpp"
#include "tex_frag.hpp"

struct TextureData {
    VkImage        image = VK_NULL_HANDLE;
    VkDeviceMemory memory = VK_NULL_HANDLE;
    VkImageView    view = VK_NULL_HANDLE;
    VkSampler      sampler = VK_NULL_HANDLE;
};

struct TexDescriptors {
    VkDescriptorSetLayout layout = VK_NULL_HANDLE;
    VkDescriptorPool      pool = VK_NULL_HANDLE;
    VkDescriptorSet       set = VK_NULL_HANDLE;
};

struct TexPipeline {
    VkPipelineLayout layout = VK_NULL_HANDLE;
    VkPipeline       pipeline = VK_NULL_HANDLE;
};
// -----------------------------------------------------------------------
// Helpers
// -----------------------------------------------------------------------
static void transition_image_layout(VkDevice device,
    VkCommandPool pool, VkQueue queue,
    VkImage image,
    VkImageLayout oldLayout, VkImageLayout newLayout)
{
    VkCommandBufferAllocateInfo cai{ VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO };
    cai.commandPool = pool;
    cai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    cai.commandBufferCount = 1;
    VkCommandBuffer cb;
    vkAllocateCommandBuffers(device, &cai, &cb);

    VkCommandBufferBeginInfo cbi{ VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
    cbi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    vkBeginCommandBuffer(cb, &cbi);

    VkImageMemoryBarrier barrier{ VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER };
    barrier.oldLayout = oldLayout;
    barrier.newLayout = newLayout;
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.image = image;
    barrier.subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 };

    VkPipelineStageFlags srcStage, dstStage;
    if (oldLayout == VK_IMAGE_LAYOUT_UNDEFINED &&
        newLayout == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL)
    {
        barrier.srcAccessMask = 0;
        barrier.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        srcStage = VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;
        dstStage = VK_PIPELINE_STAGE_TRANSFER_BIT;
    }
    else if (oldLayout == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL &&
        newLayout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL)
    {
        barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
        srcStage = VK_PIPELINE_STAGE_TRANSFER_BIT;
        dstStage = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
    }
    else {
        fprintf(stderr, "Unsupported layout transition\n");
        exit(1);
    }

    vkCmdPipelineBarrier(cb, srcStage, dstStage, 0,
        0, nullptr, 0, nullptr, 1, &barrier);

    vkEndCommandBuffer(cb);
    VkSubmitInfo si{ VK_STRUCTURE_TYPE_SUBMIT_INFO };
    si.commandBufferCount = 1;
    si.pCommandBuffers = &cb;
    vkQueueSubmit(queue, 1, &si, VK_NULL_HANDLE);
    vkQueueWaitIdle(queue);
    vkFreeCommandBuffers(device, pool, 1, &cb);
}

// -----------------------------------------------------------------------
// Load a PNG/JPG into a VkImage + sampler
// -----------------------------------------------------------------------
static TextureData load_texture(VkDevice device, VkPhysicalDevice physDev,
    VkCommandPool pool, VkQueue queue,
    const char* path)
{
    int w, h, channels;
    stbi_uc* pixels = stbi_load(path, &w, &h, &channels, STBI_rgb_alpha);
    if (!pixels) {
        fprintf(stderr, "Failed to load texture: %s\n", path);
        exit(1);
    }
    VkDeviceSize imageSize = (VkDeviceSize)w * h * 4;

    // Staging buffer
    VkBuffer       stagBuf; VkDeviceMemory stagMem;
    create_buffer(device, physDev, imageSize,
        VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
        stagBuf, stagMem);
    void* ptr;
    vkMapMemory(device, stagMem, 0, imageSize, 0, &ptr);
    memcpy(ptr, pixels, (size_t)imageSize);
    vkUnmapMemory(device, stagMem);
    stbi_image_free(pixels);

    // Create VkImage
    TextureData tex{};
    VkImageCreateInfo ici{ VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO };
    ici.imageType = VK_IMAGE_TYPE_2D;
    ici.format = VK_FORMAT_R8G8B8A8_SRGB;
    ici.extent = { (uint32_t)w, (uint32_t)h, 1 };
    ici.mipLevels = 1;
    ici.arrayLayers = 1;
    ici.samples = VK_SAMPLE_COUNT_1_BIT;
    ici.tiling = VK_IMAGE_TILING_OPTIMAL;
    ici.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    VK_CHECK(vkCreateImage(device, &ici, nullptr, &tex.image));

    VkMemoryRequirements mr;
    vkGetImageMemoryRequirements(device, tex.image, &mr);
    VkMemoryAllocateInfo mai{ VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO };
    mai.allocationSize = mr.size;
    mai.memoryTypeIndex = find_memory_type(physDev, mr.memoryTypeBits,
        VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    VK_CHECK(vkAllocateMemory(device, &mai, nullptr, &tex.memory));
    VK_CHECK(vkBindImageMemory(device, tex.image, tex.memory, 0));

    // Upload pixels
    transition_image_layout(device, pool, queue, tex.image,
        VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);

    {
        VkCommandBufferAllocateInfo cai{ VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO };
        cai.commandPool = pool; cai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        cai.commandBufferCount = 1;
        VkCommandBuffer cb;
        vkAllocateCommandBuffers(device, &cai, &cb);
        VkCommandBufferBeginInfo cbi{ VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
        cbi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        vkBeginCommandBuffer(cb, &cbi);

        VkBufferImageCopy region{};
        region.imageSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 };
        region.imageExtent = { (uint32_t)w, (uint32_t)h, 1 };
        vkCmdCopyBufferToImage(cb, stagBuf, tex.image,
            VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);

        vkEndCommandBuffer(cb);
        VkSubmitInfo si{ VK_STRUCTURE_TYPE_SUBMIT_INFO };
        si.commandBufferCount = 1; si.pCommandBuffers = &cb;
        vkQueueSubmit(queue, 1, &si, VK_NULL_HANDLE);
        vkQueueWaitIdle(queue);
        vkFreeCommandBuffers(device, pool, 1, &cb);
    }

    transition_image_layout(device, pool, queue, tex.image,
        VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
        VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);

    vkDestroyBuffer(device, stagBuf, nullptr);
    vkFreeMemory(device, stagMem, nullptr);

    // Image view
    VkImageViewCreateInfo ivci{ VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO };
    ivci.image = tex.image;
    ivci.viewType = VK_IMAGE_VIEW_TYPE_2D;
    ivci.format = VK_FORMAT_R8G8B8A8_SRGB;
    ivci.subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 };
    VK_CHECK(vkCreateImageView(device, &ivci, nullptr, &tex.view));

    // Sampler
    VkSamplerCreateInfo sci{ VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO };
    sci.magFilter = VK_FILTER_LINEAR;
    sci.minFilter = VK_FILTER_LINEAR;
    sci.addressModeU = VK_SAMPLER_ADDRESS_MODE_REPEAT;
    sci.addressModeV = VK_SAMPLER_ADDRESS_MODE_REPEAT;
    sci.addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT;
    VK_CHECK(vkCreateSampler(device, &sci, nullptr, &tex.sampler));

    return tex;
}

static void destroy_texture(VkDevice device, TextureData& tex) {
    vkDestroySampler(device, tex.sampler, nullptr);
    vkDestroyImageView(device, tex.view, nullptr);
    vkDestroyImage(device, tex.image, nullptr);
    vkFreeMemory(device, tex.memory, nullptr);
    tex = {};
}

// -----------------------------------------------------------------------
// Descriptor set — one sampler binding at set=0, binding=0
// -----------------------------------------------------------------------
static TexDescriptors create_tex_descriptors(VkDevice device,
    const TextureData& tex)
{
    TexDescriptors d{};

    // Layout
    VkDescriptorSetLayoutBinding binding{};
    binding.binding = 0;
    binding.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    binding.descriptorCount = 1;
    binding.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;

    VkDescriptorSetLayoutCreateInfo lci{ VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO };
    lci.bindingCount = 1;
    lci.pBindings = &binding;
    VK_CHECK(vkCreateDescriptorSetLayout(device, &lci, nullptr, &d.layout));

    // Pool
    VkDescriptorPoolSize ps{ VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1 };
    VkDescriptorPoolCreateInfo pci{ VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO };
    pci.maxSets = 1;
    pci.poolSizeCount = 1;
    pci.pPoolSizes = &ps;
    VK_CHECK(vkCreateDescriptorPool(device, &pci, nullptr, &d.pool));

    // Allocate set
    VkDescriptorSetAllocateInfo ai{ VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO };
    ai.descriptorPool = d.pool;
    ai.descriptorSetCount = 1;
    ai.pSetLayouts = &d.layout;
    VK_CHECK(vkAllocateDescriptorSets(device, &ai, &d.set));

    // Write — bind the texture
    VkDescriptorImageInfo imgInfo{};
    imgInfo.sampler = tex.sampler;
    imgInfo.imageView = tex.view;
    imgInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

    VkWriteDescriptorSet write{ VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET };
    write.dstSet = d.set;
    write.dstBinding = 0;
    write.descriptorCount = 1;
    write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    write.pImageInfo = &imgInfo;
    vkUpdateDescriptorSets(device, 1, &write, 0, nullptr);

    return d;
}

static void destroy_tex_descriptors(VkDevice device, TexDescriptors& d) {
    vkDestroyDescriptorPool(device, d.pool, nullptr);
    vkDestroyDescriptorSetLayout(device, d.layout, nullptr);
    d = {};
}

// -----------------------------------------------------------------------
// Textured cube vertex (pos + UV only — color unused for textured objects)
// -----------------------------------------------------------------------
struct TexVertex {
    float pos[3];
    float uv[2];
};

// Cube with UVs (each face tiles 0?1)
static const TexVertex TEX_VERTS[] = {
    // Front (+Z)
    {{-0.5f,-0.5f, 0.5f},{0,1}}, {{ 0.5f,-0.5f, 0.5f},{1,1}},
    {{ 0.5f, 0.5f, 0.5f},{1,0}}, {{-0.5f, 0.5f, 0.5f},{0,0}},
    // Back  (-Z)
    {{ 0.5f,-0.5f,-0.5f},{0,1}}, {{-0.5f,-0.5f,-0.5f},{1,1}},
    {{-0.5f, 0.5f,-0.5f},{1,0}}, {{ 0.5f, 0.5f,-0.5f},{0,0}},
    // Left  (-X)
    {{-0.5f,-0.5f,-0.5f},{0,1}}, {{-0.5f,-0.5f, 0.5f},{1,1}},
    {{-0.5f, 0.5f, 0.5f},{1,0}}, {{-0.5f, 0.5f,-0.5f},{0,0}},
    // Right (+X)
    {{ 0.5f,-0.5f, 0.5f},{0,1}}, {{ 0.5f,-0.5f,-0.5f},{1,1}},
    {{ 0.5f, 0.5f,-0.5f},{1,0}}, {{ 0.5f, 0.5f, 0.5f},{0,0}},
    // Top   (+Y)
    {{-0.5f, 0.5f, 0.5f},{0,1}}, {{ 0.5f, 0.5f, 0.5f},{1,1}},
    {{ 0.5f, 0.5f,-0.5f},{1,0}}, {{-0.5f, 0.5f,-0.5f},{0,0}},
    // Bottom(-Y)
    {{-0.5f,-0.5f,-0.5f},{0,1}}, {{ 0.5f,-0.5f,-0.5f},{1,1}},
    {{ 0.5f,-0.5f, 0.5f},{1,0}}, {{-0.5f,-0.5f, 0.5f},{0,0}},
};
static constexpr uint32_t TEX_INDEX_COUNT = 36;
struct TexMeshData {
    std::vector<TexVertex> vertices;
    std::vector<uint16_t>  indices;
};

TexMeshData load_gltf_textured(const std::string& path) {
    TexMeshData result;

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

    for (cgltf_size ni = 0; ni < data->nodes_count; ++ni) {
        cgltf_node* node = &data->nodes[ni];
        if (!node->mesh) continue;

        float worldMat[16];
        cgltf_node_transform_world(node, worldMat);

        cgltf_mesh& mesh = *node->mesh;
        for (cgltf_size pi = 0; pi < mesh.primitives_count; ++pi) {
            cgltf_primitive& prim = mesh.primitives[pi];
            if (prim.type != cgltf_primitive_type_triangles) continue;

            cgltf_accessor* posAcc = nullptr;
            cgltf_accessor* uvAcc = nullptr;
            for (cgltf_size ai = 0; ai < prim.attributes_count; ++ai) {
                if (prim.attributes[ai].type == cgltf_attribute_type_position) posAcc = prim.attributes[ai].data;
                if (prim.attributes[ai].type == cgltf_attribute_type_texcoord && !uvAcc) uvAcc = prim.attributes[ai].data;
            }
            if (!posAcc) continue;
            if (result.vertices.size() + posAcc->count > 65535) {
                fprintf(stderr, "load_gltf_textured: %s exceeds uint16 index range, skipping rest\n", path.c_str());
                break;
            }

            uint16_t baseIndex = (uint16_t)result.vertices.size();

            for (cgltf_size vi = 0; vi < posAcc->count; ++vi) {
                TexVertex v{};
                float pos[3] = { 0,0,0 };
                cgltf_accessor_read_float(posAcc, vi, pos, 3);
                transform_point(worldMat, pos);   // same node-transform fix as the colored loader
                v.pos[0] = pos[0]; v.pos[1] = pos[1]; v.pos[2] = pos[2];

                float uv[2] = { 0,0 };
                if (uvAcc) cgltf_accessor_read_float(uvAcc, vi, uv, 2);
                v.uv[0] = uv[0]; v.uv[1] = uv[1];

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
static std::unordered_map<std::string, std::string>
parse_mtl(const std::string& mtlPath)
{
    std::unordered_map<std::string, std::string> matTextures;
    std::ifstream f(mtlPath);
    if (!f.is_open()) {
        //fprintf(stderr, "Warning: could not open MTL: %s\n", mtlPath.c_str());
        return matTextures;
    }

    std::string curMat;
    std::string line;
    while (std::getline(f, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;

        std::istringstream ss(line);
        std::string token;
        ss >> token;

        if (token == "newmtl") {
            ss >> curMat;
        }
        else if (token == "map_Kd" && !curMat.empty()) {
            std::string texFile;
            ss >> texFile;
            std::replace(texFile.begin(), texFile.end(), '\\', '/');
            matTextures[curMat] = texFile;
        }
    }
    return matTextures;
}

// ---------------------------------------------------------------------------
// OBJ loader with MTL/UV support — outputs TexMeshData (pos + uv)
// Call load_texture() on result.diffuseTexPath afterward.
// Falls back gracefully if no UVs or no MTL present.
// ---------------------------------------------------------------------------
struct ObjTexMeshData {
    TexMeshData mesh;
    std::string diffuseTexPath; // empty = no texture found, use a fallback
};

static ObjTexMeshData load_obj_textured(const std::string& path)
{
    // Resolve base directory for relative MTL/texture paths
    std::string baseDir;
    size_t slash = path.find_last_of("/\\");
    if (slash != std::string::npos)
        baseDir = path.substr(0, slash + 1);

    std::ifstream file(path);
    if (!file.is_open()) {
        fprintf(stderr, "Failed to open OBJ: %s\n", path.c_str());
        exit(1);
    }

    // Raw attribute soup
    struct Vec2f { float u, v; };
    struct Vec3f { float x, y, z; };
    std::vector<Vec3f> rawPos;
    std::vector<Vec2f> rawUV;

    // MTL state
    std::unordered_map<std::string, std::string> matTextures;
    std::string activeTex; // resolved path of current usemtl's map_Kd

    // Vertex dedup: "posIdx/uvIdx" -> final index
    std::unordered_map<std::string, uint16_t> vertexCache;

    ObjTexMeshData result;

    std::string line;
    while (std::getline(file, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;

        std::istringstream ss(line);
        std::string token;
        ss >> token;

        if (token == "mtllib") {
            std::string mtlFile;
            ss >> mtlFile;
            matTextures = parse_mtl(baseDir + mtlFile);
        }
        else if (token == "usemtl") {
            std::string matName;
            ss >> matName;
            auto it = matTextures.find(matName);
            if (it != matTextures.end()) {
                activeTex = baseDir + it->second;
                // First texture found wins (single-pipeline assumption)
                if (result.diffuseTexPath.empty())
                    result.diffuseTexPath = activeTex;
            }
        }
        else if (token == "v") {
            Vec3f p{};
            ss >> p.x >> p.y >> p.z;
            rawPos.push_back(p);
        }
        else if (token == "vt") {
            Vec2f uv{};
            ss >> uv.u >> uv.v;
            uv.v = 1.0f - uv.v; // OBJ is bottom-left origin; Vulkan is top-left
            rawUV.push_back(uv);
        }
        else if (token == "f") {
            std::vector<std::string> faceTokens;
            std::string ft;
            while (ss >> ft) faceTokens.push_back(ft);

            // Fan triangulation handles quads and ngons
            for (size_t i = 1; i + 1 < faceTokens.size(); ++i) {
                std::string corners[3] = {
                    faceTokens[0],
                    faceTokens[i],
                    faceTokens[i + 1]
                };
                for (auto& corner : corners) {
                    // Reuse cached vertex if we've seen this exact pos/uv combo
                    auto cached = vertexCache.find(corner);
                    if (cached != vertexCache.end()) {
                        result.mesh.indices.push_back(cached->second);
                        continue;
                    }

                    // Parse all OBJ face formats:
                    // v   v/vt   v//vn   v/vt/vn
                    int pi = 0, ti = 0, ni = 0;
                    if (sscanf(corner.c_str(), "%d/%d/%d", &pi, &ti, &ni) >= 2) {}
                    else if (sscanf(corner.c_str(), "%d//%d", &pi, &ni) == 2) {}
                    else    sscanf(corner.c_str(), "%d", &pi);

                    if (result.mesh.vertices.size() >= 65535) {
                        fprintf(stderr, "load_obj_textured: %s exceeds uint16 range\n",
                            path.c_str());
                        goto done;
                    }

                    TexVertex v{};

                    int posIdx = pi - 1; // OBJ is 1-indexed
                    if (posIdx >= 0 && posIdx < (int)rawPos.size()) {
                        v.pos[0] = rawPos[posIdx].x;
                        v.pos[1] = rawPos[posIdx].y;
                        v.pos[2] = rawPos[posIdx].z;
                    }

                    int uvIdx = ti - 1;
                    if (uvIdx >= 0 && uvIdx < (int)rawUV.size()) {
                        v.uv[0] = rawUV[uvIdx].u;
                        v.uv[1] = rawUV[uvIdx].v;
                    }
                    // If no UVs, stays {0,0} — texture will just sample corner

                    uint16_t newIdx = (uint16_t)result.mesh.vertices.size();
                    result.mesh.vertices.push_back(v);
                    vertexCache[corner] = newIdx;
                    result.mesh.indices.push_back(newIdx);
                }
            }
        }
    }
done:
    return result;
}
// re-uses same INDICES as regular cube (same winding, 24 verts, 36 indices)

// -----------------------------------------------------------------------
// Build the textured graphics pipeline
// -----------------------------------------------------------------------

// --- Vert SPIR-V: pos(vec3) + uv(vec2) ? gl_Position, fragUV ----------
// Compiled from:
//   layout(location=0) in vec3 inPos;
//   layout(location=1) in vec2 inUV;
//   layout(push_constant) uniform PC { mat4 mvp; } pc;
//   layout(location=0) out vec2 fragUV;
//   void main(){ gl_Position = pc.mvp * vec4(inPos,1); fragUV = inUV; }

// -----------------------------------------------------------------------
// Because writing valid SPIR-V by hand is extremely error-prone,
// see the "Compiling Shaders" section below for the correct approach.
// The pipeline builder is fully correct; only the SPV blobs need replacing.
// -----------------------------------------------------------------------

static TexPipeline build_tex_pipeline(VkDevice device,
    VkRenderPass renderPass,
    VkExtent2D   extent,
    VkDescriptorSetLayout descLayout)
{
    TexPipeline tp{};

    // Push constant: one mat4
    VkPushConstantRange pcr{};
    pcr.stageFlags = VK_SHADER_STAGE_VERTEX_BIT;
    pcr.size = sizeof(Mat4);

    VkPipelineLayoutCreateInfo plci{ VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO };
    plci.setLayoutCount = 1;
    plci.pSetLayouts = &descLayout;
    plci.pushConstantRangeCount = 1;
    plci.pPushConstantRanges = &pcr;
    VK_CHECK(vkCreatePipelineLayout(device, &plci, nullptr, &tp.layout));

    VkShaderModule vertMod = create_shader(device, tex_vert_spv, tex_vert_spv_size);
    VkShaderModule fragMod = create_shader(device, tex_frag_spv, tex_frag_spv_size);

    VkPipelineShaderStageCreateInfo stages[2]{};
    stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    stages[0].module = vertMod;
    stages[0].pName = "main";
    stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    stages[1].module = fragMod;
    stages[1].pName = "main";

    // TexVertex: pos(vec3) at location 0, uv(vec2) at location 1
    VkVertexInputBindingDescription bind{};
    bind.binding = 0;
    bind.stride = sizeof(TexVertex);
    bind.inputRate = VK_VERTEX_INPUT_RATE_VERTEX;

    VkVertexInputAttributeDescription attrs[2]{};
    attrs[0].location = 0; attrs[0].binding = 0;
    attrs[0].format = VK_FORMAT_R32G32B32_SFLOAT;
    attrs[0].offset = offsetof(TexVertex, pos);
    attrs[1].location = 1; attrs[1].binding = 0;
    attrs[1].format = VK_FORMAT_R32G32_SFLOAT;
    attrs[1].offset = offsetof(TexVertex, uv);

    VkPipelineVertexInputStateCreateInfo vis{
        VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO };
    vis.vertexBindingDescriptionCount = 1;
    vis.pVertexBindingDescriptions = &bind;
    vis.vertexAttributeDescriptionCount = 2;
    vis.pVertexAttributeDescriptions = attrs;

    VkPipelineInputAssemblyStateCreateInfo ias{
        VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO };
    ias.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

    VkViewport vp{ 0, 0, (float)extent.width, (float)extent.height, 0, 1 };
    VkRect2D   sc{ {0,0}, extent };
    VkPipelineViewportStateCreateInfo vps{
        VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO };
    vps.viewportCount = 1; vps.pViewports = &vp;
    vps.scissorCount = 1; vps.pScissors = &sc;

    VkPipelineRasterizationStateCreateInfo rs{
        VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO };
    rs.polygonMode = VK_POLYGON_MODE_FILL;
    rs.cullMode = VK_CULL_MODE_BACK_BIT;
    rs.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    rs.lineWidth = 1.f;

    VkPipelineMultisampleStateCreateInfo ms{
        VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO };
    ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

    VkPipelineDepthStencilStateCreateInfo dss{
        VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO };
    dss.depthTestEnable = VK_TRUE;
    dss.depthWriteEnable = VK_TRUE;
    dss.depthCompareOp = VK_COMPARE_OP_LESS;

    VkPipelineColorBlendAttachmentState cba{};
    cba.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
        VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;

    VkPipelineColorBlendStateCreateInfo cbs{
        VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO };
    cbs.attachmentCount = 1;
    cbs.pAttachments = &cba;

    VkGraphicsPipelineCreateInfo gpi{
        VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO };
    gpi.stageCount = 2;
    gpi.pStages = stages;
    gpi.pVertexInputState = &vis;
    gpi.pInputAssemblyState = &ias;
    gpi.pViewportState = &vps;
    gpi.pRasterizationState = &rs;
    gpi.pMultisampleState = &ms;
    gpi.pDepthStencilState = &dss;
    gpi.pColorBlendState = &cbs;
    gpi.layout = tp.layout;
    gpi.renderPass = renderPass;

    VK_CHECK(vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1,
        &gpi, nullptr, &tp.pipeline));

    vkDestroyShaderModule(device, vertMod, nullptr);
    vkDestroyShaderModule(device, fragMod, nullptr);

    return tp;
}

static void destroy_tex_pipeline(VkDevice device, TexPipeline& tp) {
    vkDestroyPipeline(device, tp.pipeline, nullptr);
    vkDestroyPipelineLayout(device, tp.layout, nullptr);
    tp = {};
}