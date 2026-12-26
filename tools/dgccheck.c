/* checks VK_EXT_device_generated_commands: push constants, vertex and index buffers from the indirect buffer, count buffers */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <wine/vulkan.h>
#include "vk/dgc.comp.h"
#include "vk/dgc.vert.h"
#include "vk/dgc.frag.h"

static int Good, Bad;
#define CHECK(c, ...) do { if (c) ++Good; else { ++Bad; printf("FAILED line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); fflush(NULL); } } while (0)
#define NEED(call) do { VkResult r_ = (call); if (r_ != VK_SUCCESS) { ++Bad; printf("FAILED line %d: %s = %d\n", __LINE__, #call, r_); fflush(NULL); return 0; } ++Good; } while (0)
#define FUNCTIONS(X) X(EnumeratePhysicalDevices) X(GetPhysicalDeviceProperties) X(GetPhysicalDeviceProperties2) X(GetPhysicalDeviceFeatures2) X(GetPhysicalDeviceMemoryProperties) X(CreateDevice) X(EnumerateDeviceExtensionProperties) X(GetDeviceProcAddr)
#define DEVICE_FUNCTIONS(X) X(GetDeviceQueue) X(CreateBuffer) X(GetBufferMemoryRequirements) X(AllocateMemory) X(BindBufferMemory) X(MapMemory) X(GetBufferDeviceAddress) X(CreateImage) X(GetImageMemoryRequirements) X(BindImageMemory) \
    X(CreateImageView) X(CreateShaderModule) X(CreateDescriptorSetLayout) X(CreatePipelineLayout) X(CreateComputePipelines) X(CreateGraphicsPipelines) X(CreateDescriptorPool) X(AllocateDescriptorSets) X(UpdateDescriptorSets) \
    X(CreateCommandPool) X(AllocateCommandBuffers) X(CreateFence) X(ResetFences) X(WaitForFences) X(QueueSubmit) X(BeginCommandBuffer) X(EndCommandBuffer) X(CmdBindPipeline) X(CmdBindDescriptorSets) X(CmdPushConstants) \
    X(CmdPipelineBarrier) X(CmdCopyBuffer) X(CmdBeginRendering) X(CmdEndRendering) X(CmdSetViewport) X(CmdSetScissor) X(CmdBindVertexBuffers2) X(CmdBindIndexBuffer) X(CmdDraw) X(CmdDispatch) X(CmdDispatchIndirect) X(CmdCopyImageToBuffer) \
    X(CreateIndirectCommandsLayoutEXT) X(DestroyIndirectCommandsLayoutEXT) X(GetGeneratedCommandsMemoryRequirementsEXT) X(CmdExecuteGeneratedCommandsEXT)
#define X(n) static PFN_vk##n vk_##n;
FUNCTIONS(X) DEVICE_FUNCTIONS(X)
#undef X
static VkPhysicalDevice Gpu; static VkDevice Device; static VkQueue Queue; static VkCommandBuffer Cmd; static VkFence Fence; static VkPhysicalDeviceMemoryProperties Memory;

static uint32_t Type(uint32_t Bits, VkMemoryPropertyFlags Want)
{
    uint32_t i;
    for (i = 0; i < Memory.memoryTypeCount; ++i) if ((Bits & (1u << i)) && (Memory.memoryTypes[i].propertyFlags & Want) == Want) return i;
    return 0;
}

typedef struct { VkBuffer Buffer; VkDeviceAddress Address; uint32_t *Map; } BUFFER;

static BUFFER Buffer(VkDeviceSize Size, void *Map)
{
    VkBufferCreateInfo b = { VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = Size, .usage = 0x1ff | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT }; VkMemoryAllocateFlagsInfo f = { VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_FLAGS_INFO, .flags = VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT };
    VkMemoryAllocateInfo a = { VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, &f }; VkMemoryRequirements m; VkDeviceMemory Mem = 0; BUFFER Out = { 0 }; VkBufferDeviceAddressInfo d = { VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO }; VkResult r;
    r = vk_CreateBuffer(Device, &b, NULL, &Out.Buffer); CHECK(!r, "buffer %d", r); vk_GetBufferMemoryRequirements(Device, Out.Buffer, &m); a.allocationSize = m.size;
    a.memoryTypeIndex = Type(m.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    r = vk_AllocateMemory(Device, &a, NULL, &Mem); CHECK(!r, "memory %d", r); r = vk_BindBufferMemory(Device, Out.Buffer, Mem, 0); CHECK(!r, "bind %d", r);
    r = vk_MapMemory(Device, Mem, 0, VK_WHOLE_SIZE, 0, (void **)&Out.Map); CHECK(!r, "map %d", r); if (Out.Map) memset(Out.Map, 0, Size);
    d.buffer = Out.Buffer; Out.Address = vk_GetBufferDeviceAddress(Device, &d); return Out;
}

static VkShaderModule Module(const uint32_t *Code, size_t Size)
{
    VkShaderModuleCreateInfo c = { VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, .codeSize = Size, .pCode = Code }; VkShaderModule m = 0; vk_CreateShaderModule(Device, &c, NULL, &m); return m;
}

static void Begin(void) { VkCommandBufferBeginInfo b = { VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO }; vk_BeginCommandBuffer(Cmd, &b); }

/* Runs the commands twice, since the driver may write to its own commands */
static BOOL Finish(void)
{
    VkSubmitInfo s = { VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &Cmd }; VkResult r = vk_EndCommandBuffer(Cmd); int i;
    CHECK(!r, "end %d", r);
    for (i = 0; i < 2; ++i)
    {
        vk_ResetFences(Device, 1, &Fence); r = vk_QueueSubmit(Queue, 1, &s, Fence); CHECK(!r, "submit %d", r); if (r) return FALSE;
        r = vk_WaitForFences(Device, 1, &Fence, VK_TRUE, 5000000000ULL); CHECK(!r, "wait %d", r); if (r) return FALSE;
    }
    return TRUE;
}

static void Barrier(VkAccessFlags From, VkAccessFlags To)
{
    VkMemoryBarrier m = { VK_STRUCTURE_TYPE_MEMORY_BARRIER, NULL, From, To };
    vk_CmdPipelineBarrier(Cmd, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0, 1, &m, 0, NULL, 0, NULL);
}

static void Execute(VkIndirectCommandsLayoutEXT Layout, VkPipeline Pipe, VkShaderStageFlags Stages, VkDeviceAddress Args, VkDeviceSize Size, uint32_t Max, VkDeviceAddress Count)
{
    static BUFFER Work; VkGeneratedCommandsPipelineInfoEXT p = { VK_STRUCTURE_TYPE_GENERATED_COMMANDS_PIPELINE_INFO_EXT, .pipeline = Pipe }; VkMemoryRequirements2 r = { VK_STRUCTURE_TYPE_MEMORY_REQUIREMENTS_2 };
    VkGeneratedCommandsMemoryRequirementsInfoEXT m = { VK_STRUCTURE_TYPE_GENERATED_COMMANDS_MEMORY_REQUIREMENTS_INFO_EXT, &p, .indirectCommandsLayout = Layout, .maxSequenceCount = Max, .maxDrawCount = 1 };
    VkGeneratedCommandsInfoEXT g = { VK_STRUCTURE_TYPE_GENERATED_COMMANDS_INFO_EXT, &p, .shaderStages = Stages, .indirectCommandsLayout = Layout, .indirectAddress = Args, .indirectAddressSize = Size, .maxSequenceCount = Max, .sequenceCountAddress = Count, .maxDrawCount = 1 };
    vk_GetGeneratedCommandsMemoryRequirementsEXT(Device, &m, &r); if (r.memoryRequirements.size) { if (!Work.Map) Work = Buffer(16 << 20, NULL); CHECK(r.memoryRequirements.size <= 16 << 20, "needs %u bytes", (unsigned)r.memoryRequirements.size); g.preprocessAddress = Work.Address; g.preprocessSize = r.memoryRequirements.size; }
    vk_CmdExecuteGeneratedCommandsEXT(Cmd, VK_FALSE, &g);
}

static const uint32_t Counts[] = { ~0u - 1, 0, 1, 7, 299, 300, 100000, 0x7fffffff, 0x80000000, 0xffffffff };
#define MAX_COUNT 300
static uint32_t Limit(int i) { return !i || Counts[i] > MAX_COUNT ? MAX_COUNT : Counts[i]; }

static int Compute(uint32_t Stride)
{
    VkDescriptorSetLayoutBinding Bind = { 0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT }; VkDescriptorSetLayoutCreateInfo lc = { VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, .bindingCount = 1, .pBindings = &Bind }; VkDescriptorSetLayout Set;
    VkPushConstantRange Push = { VK_SHADER_STAGE_COMPUTE_BIT, 0, 16 }; VkPipelineLayout Layout; VkPipeline Pipe; VkDescriptorPool dp; VkDescriptorSet ds; VkIndirectCommandsLayoutEXT Commands;
    VkPipelineLayoutCreateInfo pc = { VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .setLayoutCount = 1, .pSetLayouts = &Set, .pushConstantRangeCount = 1, .pPushConstantRanges = &Push };
    VkPipelineCreateFlags2CreateInfoKHR Flags = { VK_STRUCTURE_TYPE_PIPELINE_CREATE_FLAGS_2_CREATE_INFO_KHR, NULL, VK_PIPELINE_CREATE_2_INDIRECT_BINDABLE_BIT_EXT };
    VkComputePipelineCreateInfo cp = { VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO, &Flags, .stage = { VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_COMPUTE_BIT, .pName = "main" } };
    VkDescriptorPoolSize ps = { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1 }; VkDescriptorPoolCreateInfo pi = { VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, .maxSets = 1, .poolSizeCount = 1, .pPoolSizes = &ps };
    VkDescriptorSetAllocateInfo ai = { VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, .descriptorSetCount = 1, .pSetLayouts = &Set }; VkDescriptorBufferInfo bi = { 0, 0, VK_WHOLE_SIZE };
    VkWriteDescriptorSet w = { VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &bi };
    VkIndirectCommandsPushConstantTokenEXT First = { { VK_SHADER_STAGE_COMPUTE_BIT, 0, 8 } }, Number = { { VK_SHADER_STAGE_COMPUTE_BIT, 12, 4 } };
    VkIndirectCommandsLayoutTokenEXT Tokens[] = { { VK_STRUCTURE_TYPE_INDIRECT_COMMANDS_LAYOUT_TOKEN_EXT, NULL, VK_INDIRECT_COMMANDS_TOKEN_TYPE_PUSH_CONSTANT_EXT, { .pPushConstant = &First }, 0 },
        { VK_STRUCTURE_TYPE_INDIRECT_COMMANDS_LAYOUT_TOKEN_EXT, NULL, VK_INDIRECT_COMMANDS_TOKEN_TYPE_SEQUENCE_INDEX_EXT, { .pPushConstant = &Number }, 0 }, { VK_STRUCTURE_TYPE_INDIRECT_COMMANDS_LAYOUT_TOKEN_EXT, NULL, VK_INDIRECT_COMMANDS_TOKEN_TYPE_DISPATCH_EXT, { 0 }, 8 } };
    VkIndirectCommandsLayoutCreateInfoEXT ic = { VK_STRUCTURE_TYPE_INDIRECT_COMMANDS_LAYOUT_CREATE_INFO_EXT, .shaderStages = VK_SHADER_STAGE_COMPUTE_BIT, .indirectStride = Stride, .tokenCount = 3, .pTokens = Tokens };
    const uint32_t Constants[4] = { 5000, 5, 1000, 6 }; BUFFER Data = Buffer(6000 * 64, NULL), Args = Buffer(65536, NULL), Source = Buffer(65536, NULL), Count = Buffer(256, NULL); int i; uint32_t j, k;
    bi.buffer = Data.Buffer; NEED(vk_CreateDescriptorSetLayout(Device, &lc, NULL, &Set)); NEED(vk_CreatePipelineLayout(Device, &pc, NULL, &Layout)); ic.pipelineLayout = cp.layout = Layout;
    cp.stage.module = Module(spv_dgc_comp, sizeof(spv_dgc_comp)); NEED(vk_CreateComputePipelines(Device, 0, 1, &cp, NULL, &Pipe)); NEED(vk_CreateIndirectCommandsLayoutEXT(Device, &ic, NULL, &Commands));
    NEED(vk_CreateDescriptorPool(Device, &pi, NULL, &dp)); ai.descriptorPool = dp; NEED(vk_AllocateDescriptorSets(Device, &ai, &ds)); w.dstSet = ds; vk_UpdateDescriptorSets(Device, 1, &w, 0, NULL);
    for (j = 0; j < MAX_COUNT; ++j) { uint32_t *a = Source.Map + 1 + j * Stride / 4; a[0] = j; a[1] = 3 + j; a[2] = j % 4; a[3] = a[4] = 1; }
    memcpy(Count.Map, Counts, sizeof(Counts));
    for (i = 0; i < ARRAYSIZE(Counts); ++i)
    {
        uint32_t Wrong = 0, At = 0; VkBufferCopy c = { 0, 0, 65536 };
        memset(Data.Map, 0, 6000 * 64); memset(Args.Map, 0, 65536);
        /* The arguments come from the GPU */
        Begin(); vk_CmdCopyBuffer(Cmd, Source.Buffer, Args.Buffer, 1, &c); Barrier(VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_INDIRECT_COMMAND_READ_BIT | VK_ACCESS_COMMAND_PREPROCESS_READ_BIT_EXT);
        vk_CmdBindPipeline(Cmd, VK_PIPELINE_BIND_POINT_COMPUTE, Pipe); vk_CmdBindDescriptorSets(Cmd, VK_PIPELINE_BIND_POINT_COMPUTE, Layout, 0, 1, &ds, 0, NULL); vk_CmdPushConstants(Cmd, Layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, 16, Constants);
        Execute(Commands, Pipe, VK_SHADER_STAGE_COMPUTE_BIT, Args.Address + 4, MAX_COUNT * Stride, MAX_COUNT, i ? Count.Address + i * 4 : 0);
        vk_CmdPushConstants(Cmd, Layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, 16, Constants); vk_CmdDispatch(Cmd, 2, 1, 1);
        Barrier(VK_ACCESS_SHADER_WRITE_BIT, VK_ACCESS_HOST_READ_BIT); if (!Finish()) return 0;
        for (j = 0; j < MAX_COUNT; ++j) for (k = 0; k < 16; ++k)
        {
            const uint32_t Want = j < Limit(i) && k < (j % 4) * 4 ? 2 * (3 + j + 1000 + (j << 16) + ((j % 4) << 24)) : 0;
            if (Data.Map[j * 16 + k] != Want && !Wrong++) At = j * 16 + k;
        }
        CHECK(!Wrong, "stride %u, count %x: %u values wrong, first %u.%u: %x", Stride, Counts[i], Wrong, At / 16, At % 16, Data.Map[At]);
        CHECK(Data.Map[80000] == 2 * (1005 + (6 << 16) + (2 << 24)) && !Data.Map[80008], "stride %u, count %x: the dispatch behind it wrote %x %x", Stride, Counts[i], Data.Map[80000], Data.Map[80008]);
    }
    /* A plain dispatch behind an indirect one without any groups */
    for (i = 0; i < 2; ++i)
    {
        memset(Data.Map, 0, 6000 * 64); memset(Args.Map, 0, 65536);
        Begin(); vk_CmdBindPipeline(Cmd, VK_PIPELINE_BIND_POINT_COMPUTE, Pipe); vk_CmdBindDescriptorSets(Cmd, VK_PIPELINE_BIND_POINT_COMPUTE, Layout, 0, 1, &ds, 0, NULL); vk_CmdPushConstants(Cmd, Layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, 16, Constants);
        vk_CmdDispatchIndirect(Cmd, Args.Buffer, i * 4); vk_CmdDispatch(Cmd, 2, 1, 1);
        Barrier(VK_ACCESS_SHADER_WRITE_BIT, VK_ACCESS_HOST_READ_BIT); if (!Finish()) return 0;
        CHECK(Data.Map[80000] == 2 * (1005 + (6 << 16) + (2 << 24)) && !Data.Map[80008], "stride %u: behind an empty indirect dispatch at offset %d: %x %x", Stride, i * 4, Data.Map[80000], Data.Map[80008]);
    }
    return 1;
}

typedef struct { uint32_t Color, Pad; VkBindVertexBufferIndirectCommandEXT Vertex; VkBindIndexBufferIndirectCommandEXT Index; VkDrawIndexedIndirectCommand Draw; uint32_t Pad2; } ARGS;

/* Every command draws one square of 4 by 4 pixels, 32 in a row */
static int Draw(BOOL Constants, BOOL Vertices, BOOL Indices, BOOL Indexed, BOOL StaticStride)
{
    const VkShaderStageFlags Stages = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT; VkPushConstantRange Push = { VK_SHADER_STAGE_VERTEX_BIT, 0, 28 }; VkPipelineLayout Layout; VkPipeline Pipe; VkIndirectCommandsLayoutEXT Commands;
    VkPipelineLayoutCreateInfo pc = { VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .pushConstantRangeCount = 1, .pPushConstantRanges = &Push }; const VkFormat Format = VK_FORMAT_R32_UINT;
    VkPipelineCreateFlags2CreateInfoKHR Flags = { VK_STRUCTURE_TYPE_PIPELINE_CREATE_FLAGS_2_CREATE_INFO_KHR, NULL, VK_PIPELINE_CREATE_2_INDIRECT_BINDABLE_BIT_EXT };
    VkPipelineRenderingCreateInfo Rendering = { VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO, &Flags, .colorAttachmentCount = 1, .pColorAttachmentFormats = &Format };
    VkPipelineShaderStageCreateInfo Stage[2] = { { VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_VERTEX_BIT, .pName = "main" }, { VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_FRAGMENT_BIT, .pName = "main" } };
    VkVertexInputBindingDescription Binding = { 2, 8 }; VkVertexInputAttributeDescription Attribute = { 0, 2, VK_FORMAT_R32G32_SFLOAT, 0 };
    VkPipelineVertexInputStateCreateInfo vi = { VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO, .vertexBindingDescriptionCount = 1, .pVertexBindingDescriptions = &Binding, .vertexAttributeDescriptionCount = 1, .pVertexAttributeDescriptions = &Attribute };
    VkPipelineInputAssemblyStateCreateInfo ia = { VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO, .topology = Indices ? VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP : VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST, .primitiveRestartEnable = Indices };
    VkPipelineViewportStateCreateInfo vp = { VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO, .viewportCount = 1, .scissorCount = 1 }; VkPipelineRasterizationStateCreateInfo rs = { VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO, .lineWidth = 1 };
    VkPipelineMultisampleStateCreateInfo ms = { VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO, .rasterizationSamples = 1 }; VkPipelineColorBlendAttachmentState Blend = { .colorWriteMask = 15 };
    VkPipelineColorBlendStateCreateInfo cb = { VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO, .attachmentCount = 1, .pAttachments = &Blend }; VkDynamicState Dynamic[] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR, VK_DYNAMIC_STATE_VERTEX_INPUT_BINDING_STRIDE };
    VkPipelineDynamicStateCreateInfo dy = { VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO, .dynamicStateCount = StaticStride ? 2 : 3, .pDynamicStates = Dynamic };
    VkGraphicsPipelineCreateInfo gp = { VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO, &Rendering, .stageCount = 2, .pStages = Stage, .pVertexInputState = &vi, .pInputAssemblyState = &ia, .pViewportState = &vp, .pRasterizationState = &rs, .pMultisampleState = &ms, .pColorBlendState = &cb, .pDynamicState = &dy };
    VkIndirectCommandsPushConstantTokenEXT Color = { { VK_SHADER_STAGE_VERTEX_BIT, 24, 4 } }; VkIndirectCommandsVertexBufferTokenEXT Vertex = { 2 }; VkIndirectCommandsIndexBufferTokenEXT Index = { VK_INDIRECT_COMMANDS_INPUT_MODE_DXGI_INDEX_BUFFER_EXT }; VkIndirectCommandsLayoutTokenEXT Tokens[4];
    VkIndirectCommandsLayoutCreateInfoEXT ic = { VK_STRUCTURE_TYPE_INDIRECT_COMMANDS_LAYOUT_CREATE_INFO_EXT, .shaderStages = Stages, .indirectStride = sizeof(ARGS), .pTokens = Tokens }; VkImageCreateInfo im = { VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, .imageType = VK_IMAGE_TYPE_2D, .format = Format,
        .extent = { 128, 64, 1 }, .mipLevels = 1, .arrayLayers = 1, .samples = 1, .usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT };
    VkImage Image; VkImageView View; VkMemoryRequirements mr; VkMemoryAllocateInfo ma = { VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO }; VkDeviceMemory Mem; VkImageViewCreateInfo iv = { VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, .viewType = VK_IMAGE_VIEW_TYPE_2D, .format = Format, .subresourceRange = { 1, 0, 1, 0, 1 } };
    /* Twelve vertices for a command: a square to the right place, then one that must not be seen */
    BUFFER Data = Buffer(1 << 18, NULL), Args = Buffer(65536, NULL), Source = Buffer(65536, NULL), Count = Buffer(256, NULL), Result = Buffer(32768, NULL); ARGS *a = (ARGS *)Source.Map; const uint32_t Ib = 1 << 17; int i; uint32_t j, x, y;
    struct { float Unused[4], Scale[2]; uint32_t Color; } Values = { { 0 }, { 2 / 128.0f, 2 / 64.0f }, 0x5555 };

    NEED(vk_CreatePipelineLayout(Device, &pc, NULL, &Layout)); gp.layout = Layout; Stage[0].module = Module(spv_dgc_vert, sizeof(spv_dgc_vert)); Stage[1].module = Module(spv_dgc_frag, sizeof(spv_dgc_frag)); NEED(vk_CreateGraphicsPipelines(Device, 0, 1, &gp, NULL, &Pipe));
#define TOKEN(type, field, value, offset) Tokens[ic.tokenCount++] = (VkIndirectCommandsLayoutTokenEXT){ VK_STRUCTURE_TYPE_INDIRECT_COMMANDS_LAYOUT_TOKEN_EXT, NULL, VK_INDIRECT_COMMANDS_TOKEN_TYPE_##type##_EXT, { .field = value }, offset }
    if (Constants) TOKEN(PUSH_CONSTANT, pPushConstant, &Color, 0);
    if (Vertices) TOKEN(VERTEX_BUFFER, pVertexBuffer, &Vertex, offsetof(ARGS, Vertex));
    if (Indices) TOKEN(INDEX_BUFFER, pIndexBuffer, &Index, offsetof(ARGS, Index));
    if (Indexed) TOKEN(DRAW_INDEXED, pPushConstant, NULL, offsetof(ARGS, Draw)); else TOKEN(DRAW, pPushConstant, NULL, offsetof(ARGS, Draw));
    ic.pipelineLayout = Layout; NEED(vk_CreateIndirectCommandsLayoutEXT(Device, &ic, NULL, &Commands));
    NEED(vk_CreateImage(Device, &im, NULL, &Image)); vk_GetImageMemoryRequirements(Device, Image, &mr); ma.allocationSize = mr.size; ma.memoryTypeIndex = Type(mr.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT); NEED(vk_AllocateMemory(Device, &ma, NULL, &Mem));
    vk_BindImageMemory(Device, Image, Mem, 0); iv.image = Image; NEED(vk_CreateImageView(Device, &iv, NULL, &View)); memcpy(Count.Map, Counts, sizeof(Counts));

    for (j = 0; j < MAX_COUNT; ++j)
    {
        static const uint32_t Corners[6] = { 0, 1, 2, 2, 1, 3 }, Strip[5] = { 0, 1, 2, 3, ~0u }; const uint32_t Stride = Vertices && !StaticStride ? 8 + 4 * (j % 3) : 8, Vb = j * 256; float *v = (float *)((char *)Data.Map + Vb); const BOOL Wide = j & 1, Short = Indices && j % 5 == 4;
        for (i = 0; i < 6; ++i) { const uint32_t c = Indexed ? i & 3 : Corners[i]; v[i * Stride / 4] = (j % 32) * 4 + (c & 1) * 4; v[i * Stride / 4 + 1] = (j / 32) * 4 + (c >> 1) * 4; }
        a[j].Color = 0x10000 + j; a[j].Vertex.bufferAddress = Data.Address + Vb; a[j].Vertex.size = 256; a[j].Vertex.stride = Stride;
        for (i = 0; i < 12; ++i) { const uint32_t Value = Indices ? Strip[i % 5] : Corners[i % 6]; if (Wide && Indices) ((uint32_t *)((char *)Data.Map + Ib + j * 64))[i] = Value; else ((uint16_t *)((char *)Data.Map + Ib + j * 64))[i] = Value; }
        a[j].Index.bufferAddress = Data.Address + Ib + j * 64; a[j].Index.size = (Short ? 3 : 12) * (Wide ? 4 : 2); a[j].Index.indexType = Wide ? 42 : 57;
        if (Indexed) { a[j].Draw.indexCount = Indices ? 4 : 6; a[j].Draw.instanceCount = 1; a[j].Draw.firstInstance = j & 7; if (!Vertices) a[j].Draw.vertexOffset = j * 32; }
        else { VkDrawIndirectCommand *d = (VkDrawIndirectCommand *)&a[j].Draw; d->vertexCount = 6; d->instanceCount = 1; d->firstInstance = j & 7; if (!Vertices) d->firstVertex = j * 32; }
    }
    for (i = 0; i < ARRAYSIZE(Counts); ++i)
    {
        const VkDeviceSize Zero = 0, Whole = 1 << 17, Eight = 8; VkImageMemoryBarrier b = { VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER, NULL, 0, VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, 0, VK_IMAGE_LAYOUT_GENERAL, ~0u, ~0u, Image, { 1, 0, 1, 0, 1 } }; uint32_t Wrong = 0, At = 0; VkBufferCopy c = { 0, 0, 65536 };
        VkRenderingAttachmentInfo at = { VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO, .imageView = View, .imageLayout = VK_IMAGE_LAYOUT_GENERAL, .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR, .storeOp = VK_ATTACHMENT_STORE_OP_STORE };
        VkRenderingInfo ri = { VK_STRUCTURE_TYPE_RENDERING_INFO, .renderArea = { { 0, 0 }, { 128, 64 } }, .layerCount = 1, .colorAttachmentCount = 1, .pColorAttachments = &at }; VkViewport Viewport = { 0, 0, 128, 64, 0, 1 }; VkBufferImageCopy ci = { .imageSubresource = { 1, 0, 0, 1 }, .imageExtent = { 128, 64, 1 } };
        memset(Args.Map, 0, 65536); Begin(); vk_CmdCopyBuffer(Cmd, Source.Buffer, Args.Buffer, 1, &c); Barrier(VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_INDIRECT_COMMAND_READ_BIT | VK_ACCESS_COMMAND_PREPROCESS_READ_BIT_EXT);
        vk_CmdPipelineBarrier(Cmd, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0, 0, NULL, 0, NULL, 1, &b);
        vk_CmdBeginRendering(Cmd, &ri); vk_CmdBindPipeline(Cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, Pipe); vk_CmdSetViewport(Cmd, 0, 1, &Viewport); vk_CmdSetScissor(Cmd, 0, 1, &ri.renderArea);
        vk_CmdBindVertexBuffers2(Cmd, 2, 1, &Data.Buffer, &Zero, &Whole, StaticStride ? NULL : &Eight); vk_CmdBindIndexBuffer(Cmd, Data.Buffer, Ib, VK_INDEX_TYPE_UINT16); vk_CmdPushConstants(Cmd, Layout, VK_SHADER_STAGE_VERTEX_BIT, 0, 28, &Values);
        Execute(Commands, Pipe, Stages, Args.Address, MAX_COUNT * sizeof(ARGS), MAX_COUNT, i ? Count.Address + i * 4 : 0);
        /* An ordinary draw behind it, over the first square, with the old state */
        vk_CmdBindVertexBuffers2(Cmd, 2, 1, &Data.Buffer, &Zero, &Whole, StaticStride ? NULL : &Eight); vk_CmdPushConstants(Cmd, Layout, VK_SHADER_STAGE_VERTEX_BIT, 0, 28, &Values); vk_CmdDraw(Cmd, Indices ? 4 : 3, 1, 0, 0);
        vk_CmdEndRendering(Cmd); Barrier(VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_ACCESS_TRANSFER_READ_BIT); vk_CmdCopyImageToBuffer(Cmd, Image, VK_IMAGE_LAYOUT_GENERAL, Result.Buffer, 1, &ci); Barrier(VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_HOST_READ_BIT); if (!Finish()) return 0;
        for (y = 0; y < 64; ++y) for (x = 0; x < 128; ++x)
        {
            const uint32_t n = y / 4 * 32 + x / 4, Got = Result.Map[y * 128 + x]; uint32_t Want = n < Limit(i) ? (Constants ? 0x10000 + n : 0x5555) + (n & 7) * 256 : 0;
            /* Half a square is left where the index buffer ends early; the diagonal belongs to one of the halves */
            if (Indices && n % 5 == 4) { if (x % 4 + y % 4 >= 3) Want = (x % 4 + y % 4 == 3) ? Got : 0; }
            if (!n) { if (Got != 0x5555 && x % 4 + y % 4 < 3 && !Wrong++) At = y * 128 + x; continue; }
            if (Got != Want && !Wrong++) At = y * 128 + x;
        }
        CHECK(!Wrong, "tokens %s%s%s%s%s, count %x: %u pixels wrong, first at %u, %u: %x", Constants ? "constants " : "", Vertices ? "vertices " : "", Indices ? "indices " : "", Indexed ? "indexed" : "draw", StaticStride ? " (fixed stride)" : "", Counts[i], Wrong, At % 128, At / 128, Result.Map[At]);
    }
    return 1;
}

static BOOL Software;

static int Everything(void)
{
    PFN_vkGetInstanceProcAddr Get = (PFN_vkGetInstanceProcAddr)GetProcAddress(LoadLibraryW(L"vulkan-1.dll"), "vkGetInstanceProcAddr"); PFN_vkCreateInstance Create; VkInstance Instance; uint32_t Count = 8, i, k, Found = ~0u; VkPhysicalDevice Gpus[8]; float One = 1; VkCommandPool Pool;
    VkApplicationInfo App = { VK_STRUCTURE_TYPE_APPLICATION_INFO, .apiVersion = VK_API_VERSION_1_3 }; VkInstanceCreateInfo ic = { VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, .pApplicationInfo = &App }; const char *Names[] = { "VK_EXT_device_generated_commands", "VK_KHR_maintenance5" };
    VkPhysicalDeviceDeviceGeneratedCommandsFeaturesEXT g = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DEVICE_GENERATED_COMMANDS_FEATURES_EXT, NULL, VK_TRUE, VK_TRUE }; VkPhysicalDeviceMaintenance5FeaturesKHR m5 = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MAINTENANCE_5_FEATURES_KHR, &g, VK_TRUE };
    VkPhysicalDeviceVulkan13Features v13 = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES, &m5, .dynamicRendering = VK_TRUE }; VkPhysicalDeviceVulkan12Features v12 = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES, &v13, .bufferDeviceAddress = VK_TRUE };
    VkPhysicalDeviceVulkan11Features v11 = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES, &v12, .shaderDrawParameters = VK_TRUE }; VkPhysicalDeviceFeatures2 f = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, &v11, { .drawIndirectFirstInstance = VK_TRUE } };
    VkDeviceQueueCreateInfo qc = { VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, .queueCount = 1, .pQueuePriorities = &One }; VkDeviceCreateInfo dc = { VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, &f, .queueCreateInfoCount = 1, .pQueueCreateInfos = &qc, .enabledExtensionCount = 2, .ppEnabledExtensionNames = Names };
    VkCommandPoolCreateInfo pc = { VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT }; VkCommandBufferAllocateInfo ca = { VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, .commandBufferCount = 1 }; VkFenceCreateInfo fc = { VK_STRUCTURE_TYPE_FENCE_CREATE_INFO };
    static VkExtensionProperties e[400];
    if (!Get) { CHECK(FALSE, "no vulkan-1.dll"); return 0; }
    Create = (PFN_vkCreateInstance)Get(NULL, "vkCreateInstance"); NEED(Create(&ic, NULL, &Instance));
#define X(n) vk_##n = (PFN_vk##n)Get(Instance, "vk" #n); if (!vk_##n) { CHECK(FALSE, "no vk" #n); return 0; }
    FUNCTIONS(X)
#undef X
    NEED(vk_EnumeratePhysicalDevices(Instance, &Count, Gpus));
    /* The software driver has the extension too: use it only when asked, so that it cannot stand in for the GPU */
    for (i = 0; i < Count; ++i)
    {
        uint32_t n = 400; VkPhysicalDeviceProperties p; BOOL Has = FALSE; vk_GetPhysicalDeviceProperties(Gpus[i], &p);
        vk_EnumerateDeviceExtensionProperties(Gpus[i], NULL, &n, e); for (k = 0; k < n; ++k) Has |= !strcmp(e[k].extensionName, Names[0]);
        printf("device %u: %s, type %d, %s\n", i, p.deviceName, p.deviceType, Has ? "has the extension" : "without the extension");
        if (Has && Found == ~0u && (p.deviceType == VK_PHYSICAL_DEVICE_TYPE_CPU) == Software) Found = i;
    }
    printf("testing device %d\n", (int)Found); fflush(NULL);
    CHECK(Found != ~0u, "none of %u devices is a %s with %s", Count, Software ? "software driver" : "GPU", Names[0]); if (Found == ~0u) return 0;
    Gpu = Gpus[Found]; vk_GetPhysicalDeviceMemoryProperties(Gpu, &Memory); NEED(vk_CreateDevice(Gpu, &dc, NULL, &Device));
#define X(n) vk_##n = (PFN_vk##n)vk_GetDeviceProcAddr(Device, "vk" #n); if (!vk_##n) { CHECK(FALSE, "no vk" #n); return 0; }
    DEVICE_FUNCTIONS(X)
#undef X
    vk_GetDeviceQueue(Device, 0, 0, &Queue); NEED(vk_CreateCommandPool(Device, &pc, NULL, &Pool)); ca.commandPool = Pool; NEED(vk_AllocateCommandBuffers(Device, &ca, &Cmd)); NEED(vk_CreateFence(Device, &fc, NULL, &Fence));
    printf("dispatches\n"); fflush(NULL); Compute(20); Compute(32);
    printf("draws\n"); fflush(NULL); Draw(TRUE, FALSE, FALSE, FALSE, FALSE); Draw(FALSE, TRUE, FALSE, FALSE, FALSE); Draw(TRUE, TRUE, FALSE, FALSE, TRUE);
    printf("indexed draws\n"); fflush(NULL); Draw(TRUE, FALSE, FALSE, TRUE, FALSE); Draw(TRUE, TRUE, FALSE, TRUE, FALSE); printf("index buffers\n"); fflush(NULL); Draw(TRUE, FALSE, TRUE, TRUE, FALSE); Draw(TRUE, TRUE, TRUE, TRUE, FALSE);
    return 1;
}

int main(int argc, char **argv)
{
    Software = argc > 1 && !strcmp(argv[1], "software");
    Everything(); printf("dgccheck: %d checks passed, %d failed\n", Good, Bad); fflush(NULL);
    return Bad != 0;
}
