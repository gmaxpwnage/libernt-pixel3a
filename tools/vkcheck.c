/* checks the Vulkan driver on the phone: device, fill, compute, a triangle with depth, a window. usage: vkcheck [-nowindow] */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdint.h>
#define VK_USE_PLATFORM_WIN32_KHR
#include <wine/vulkan.h>
#include "vk/fill.comp.h"
#include "vk/tri.vert.h"
#include "vk/tri.frag.h"

static int Good, Bad;
#define CHECK(c, ...) do { if (c) ++Good; else { ++Bad; printf("FAILED line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); fflush(NULL); } } while (0)
#define NEED(call) do { VkResult r_ = (call); if (r_ != VK_SUCCESS) { ++Bad; printf("FAILED line %d: %s = %d\n", __LINE__, #call, r_); fflush(NULL); return; } ++Good; } while (0)
#define TELL(...) do { printf(__VA_ARGS__); fflush(NULL); } while (0)

#define FUNCTIONS(X) X(EnumeratePhysicalDevices) X(GetPhysicalDeviceProperties2) X(GetPhysicalDeviceMemoryProperties) X(GetPhysicalDeviceQueueFamilyProperties) X(CreateDevice) \
  X(EnumerateDeviceExtensionProperties) X(GetDeviceQueue) X(CreateBuffer) X(GetBufferMemoryRequirements) X(AllocateMemory) X(BindBufferMemory) X(MapMemory) X(CreateCommandPool) \
  X(AllocateCommandBuffers) X(BeginCommandBuffer) X(EndCommandBuffer) X(CmdFillBuffer) X(CmdUpdateBuffer) X(CmdPipelineBarrier) X(QueueSubmit) X(CreateFence) X(WaitForFences) X(ResetFences) X(CreateShaderModule) \
  X(CreateDescriptorSetLayout) X(CreatePipelineLayout) X(CreateComputePipelines) X(CreateGraphicsPipelines) X(CreateDescriptorPool) X(AllocateDescriptorSets) X(UpdateDescriptorSets) \
  X(CmdBindPipeline) X(CmdBindDescriptorSets) X(CmdPushConstants) X(CmdDispatch) X(CreateImage) X(GetImageMemoryRequirements) X(BindImageMemory) X(CreateImageView) X(CreateRenderPass) X(CreateFramebuffer) \
  X(CmdBeginRenderPass) X(CmdEndRenderPass) X(CmdDraw) X(CmdSetViewport) X(CmdSetScissor) X(CmdCopyImageToBuffer) X(CmdCopyBuffer) X(DeviceWaitIdle) X(DestroyDevice) X(DestroyInstance) X(CreateWin32SurfaceKHR) \
  X(GetPhysicalDeviceSurfaceSupportKHR) X(GetPhysicalDeviceSurfaceCapabilitiesKHR) X(GetPhysicalDeviceSurfaceFormatsKHR) X(GetPhysicalDeviceSurfacePresentModesKHR) X(CreateSwapchainKHR) X(GetSwapchainImagesKHR) \
  X(AcquireNextImageKHR) X(QueuePresentKHR) X(CreateSemaphore) X(DestroySwapchainKHR) X(DestroySurfaceKHR) X(CreateQueryPool) X(CmdResetQueryPool) X(CmdWriteTimestamp) X(GetQueryPoolResults) X(QueueWaitIdle) X(ResetCommandBuffer) \
  X(CmdBeginQuery) X(CmdEndQuery)
#define X(n) static PFN_vk##n vk_##n;
FUNCTIONS(X)
#undef X

static VkInstance Instance; static VkPhysicalDevice Gpu; static VkDevice Device; static VkQueue Queue; static VkCommandPool Pool; static VkCommandBuffer Cmd; static VkFence Fence;
static VkPhysicalDeviceMemoryProperties Memory; static float Period;

static double Now(void) { LARGE_INTEGER f, t; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&t); return t.QuadPart * 1000.0 / f.QuadPart; }

static uint32_t Type(uint32_t Bits, VkMemoryPropertyFlags Want)
{
    uint32_t i;
    for (i = 0; i < Memory.memoryTypeCount; ++i) if ((Bits & (1u << i)) && (Memory.memoryTypes[i].propertyFlags & Want) == Want) return i;
    return 0;
}

static VkBuffer Buffer(VkDeviceSize Size, VkBufferUsageFlags Usage, void **Map)
{
    VkBufferCreateInfo b = { VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = Size, .usage = Usage };
    VkMemoryAllocateInfo a = { VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO }; VkMemoryRequirements m; VkBuffer Out = 0; VkDeviceMemory Mem = 0; VkResult r;
    r = vk_CreateBuffer(Device, &b, NULL, &Out); CHECK(r == VK_SUCCESS, "buffer: %d", r); if (r) return 0;
    vk_GetBufferMemoryRequirements(Device, Out, &m); a.allocationSize = m.size;
    a.memoryTypeIndex = Type(m.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT | VK_MEMORY_PROPERTY_HOST_CACHED_BIT);
    r = vk_AllocateMemory(Device, &a, NULL, &Mem); CHECK(r == VK_SUCCESS, "memory: %d", r); if (r) return 0;
    r = vk_BindBufferMemory(Device, Out, Mem, 0); CHECK(r == VK_SUCCESS, "bind: %d", r);
    if (Map) { r = vk_MapMemory(Device, Mem, 0, VK_WHOLE_SIZE, 0, Map); CHECK(r == VK_SUCCESS, "map: %d", r); }
    return Out;
}

static VkImage Image(uint32_t w, uint32_t h, VkFormat Format, VkImageUsageFlags Usage, VkImageAspectFlags Aspect, VkImageView *View)
{
    VkImageCreateInfo c = { VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, .imageType = VK_IMAGE_TYPE_2D, .format = Format, .extent = { w, h, 1 }, .mipLevels = 1, .arrayLayers = 1, .samples = 1, .usage = Usage };
    VkMemoryAllocateInfo a = { VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO }; VkMemoryRequirements m; VkImage Out = 0; VkDeviceMemory Mem = 0; VkResult r;
    VkImageViewCreateInfo v = { VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, .viewType = VK_IMAGE_VIEW_TYPE_2D, .format = Format, .subresourceRange = { Aspect, 0, 1, 0, 1 } };
    r = vk_CreateImage(Device, &c, NULL, &Out); CHECK(r == VK_SUCCESS, "image: %d", r); if (r) return 0;
    vk_GetImageMemoryRequirements(Device, Out, &m); a.allocationSize = m.size; a.memoryTypeIndex = Type(m.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    r = vk_AllocateMemory(Device, &a, NULL, &Mem); CHECK(r == VK_SUCCESS, "image memory: %d", r); if (r) return 0;
    vk_BindImageMemory(Device, Out, Mem, 0); v.image = Out;
    if (View) { r = vk_CreateImageView(Device, &v, NULL, View); CHECK(r == VK_SUCCESS, "view: %d", r); }
    return Out;
}

static void Begin(void)
{
    VkCommandBufferBeginInfo b = { VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT };
    VkResult r = vk_BeginCommandBuffer(Cmd, &b); CHECK(r == VK_SUCCESS, "begin: %d", r);
}

static BOOL Finish(VkSemaphore Wait, VkSemaphore Signal)
{
    VkPipelineStageFlags Stage = VK_PIPELINE_STAGE_ALL_COMMANDS_BIT; VkResult r;
    VkSubmitInfo s = { VK_STRUCTURE_TYPE_SUBMIT_INFO, .waitSemaphoreCount = Wait ? 1 : 0, .pWaitSemaphores = &Wait, .pWaitDstStageMask = &Stage, .commandBufferCount = 1, .pCommandBuffers = &Cmd,
                       .signalSemaphoreCount = Signal ? 1 : 0, .pSignalSemaphores = &Signal };
    r = vk_EndCommandBuffer(Cmd); CHECK(r == VK_SUCCESS, "end: %d", r);
    vk_ResetFences(Device, 1, &Fence);
    r = vk_QueueSubmit(Queue, 1, &s, Fence); CHECK(r == VK_SUCCESS, "submit: %d", r); if (r) return FALSE;
    r = vk_WaitForFences(Device, 1, &Fence, VK_TRUE, 5000000000ULL); CHECK(r == VK_SUCCESS, "wait: %d", r);
    return r == VK_SUCCESS;
}

static VkShaderModule Module(const uint32_t *Code, size_t Size)
{
    VkShaderModuleCreateInfo c = { VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, .codeSize = Size, .pCode = Code }; VkShaderModule m = 0;
    VkResult r = vk_CreateShaderModule(Device, &c, NULL, &m); CHECK(r == VK_SUCCESS, "shader: %d", r); return m;
}


static void Fill(void)
{
    uint32_t *Data = NULL, i, Wrong = 0; VkBuffer b = Buffer(65536, VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT, (void **)&Data), c; uint32_t *Copy = NULL; VkBufferCopy r = { 0, 256, 32768 };
    c = Buffer(65536, VK_BUFFER_USAGE_TRANSFER_DST_BIT, (void **)&Copy);
    if (!b || !c || !Data || !Copy) return;
    memset(Data, 0, 65536); memset(Copy, 0, 65536);
    Begin(); vk_CmdFillBuffer(Cmd, b, 0, VK_WHOLE_SIZE, 0xdeadbeef);
    { VkMemoryBarrier m = { VK_STRUCTURE_TYPE_MEMORY_BARRIER, .srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT, .dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT };
      vk_CmdPipelineBarrier(Cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 1, &m, 0, NULL, 0, NULL); }
    vk_CmdCopyBuffer(Cmd, b, c, 1, &r);
    if (!Finish(0, 0)) return;
    for (i = 0; i < 16384; ++i) Wrong += Data[i] != 0xdeadbeef;
    CHECK(!Wrong, "%u of 16384 filled words wrong, first %x", Wrong, Data[0]);
    for (i = Wrong = 0; i < 16384; ++i) Wrong += Copy[i] != (i >= 64 && i < 64 + 8192 ? 0xdeadbeef : 0);
    CHECK(!Wrong, "%u of 16384 copied words wrong", Wrong);
}

static void Compute(void)
{
    VkDescriptorSetLayoutBinding Bind = { 0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT };
    VkDescriptorSetLayoutCreateInfo lc = { VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, .bindingCount = 1, .pBindings = &Bind }; VkDescriptorSetLayout Set;
    VkPushConstantRange Push = { VK_SHADER_STAGE_COMPUTE_BIT, 0, 4 }; VkPipelineLayout Layout; VkPipeline Pipe; VkDescriptorPool dp; VkDescriptorSet ds; uint32_t *Data = NULL, i, Wrong = 0, Seed = 12345, First = 0;
    VkPipelineLayoutCreateInfo pc = { VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .setLayoutCount = 1, .pSetLayouts = &Set, .pushConstantRangeCount = 1, .pPushConstantRanges = &Push };
    VkComputePipelineCreateInfo cp = { VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO, .stage = { VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_COMPUTE_BIT, .pName = "main" } };
    VkDescriptorPoolSize ps = { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1 }; VkDescriptorPoolCreateInfo pi = { VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, .maxSets = 1, .poolSizeCount = 1, .pPoolSizes = &ps };
    VkDescriptorSetAllocateInfo ai = { VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, .descriptorSetCount = 1, .pSetLayouts = &Set };
    VkDescriptorBufferInfo bi = { 0, 0, VK_WHOLE_SIZE }; VkWriteDescriptorSet w = { VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &bi };
    double t = Now();
    bi.buffer = Buffer(1 << 20, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, (void **)&Data); if (!bi.buffer || !Data) return;
    memset(Data, 0xff, 1 << 20);
    NEED(vk_CreateDescriptorSetLayout(Device, &lc, NULL, &Set)); NEED(vk_CreatePipelineLayout(Device, &pc, NULL, &Layout));
    cp.layout = Layout; cp.stage.module = Module(spv_fill_comp, sizeof(spv_fill_comp)); NEED(vk_CreateComputePipelines(Device, 0, 1, &cp, NULL, &Pipe));
    TELL("  compute pipeline after %.1f ms\n", Now() - t);
    NEED(vk_CreateDescriptorPool(Device, &pi, NULL, &dp)); ai.descriptorPool = dp; NEED(vk_AllocateDescriptorSets(Device, &ai, &ds)); w.dstSet = ds; vk_UpdateDescriptorSets(Device, 1, &w, 0, NULL);
    Begin(); vk_CmdBindPipeline(Cmd, VK_PIPELINE_BIND_POINT_COMPUTE, Pipe); vk_CmdBindDescriptorSets(Cmd, VK_PIPELINE_BIND_POINT_COMPUTE, Layout, 0, 1, &ds, 0, NULL);
    vk_CmdPushConstants(Cmd, Layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, 4, &Seed); vk_CmdDispatch(Cmd, (1 << 18) / 64, 1, 1);
    if (!Finish(0, 0)) return;
    for (i = 0; i < 1 << 18; ++i) if (Data[i] != i * i + Seed && !Wrong++) First = i;
    CHECK(!Wrong, "%u of 262144 computed values wrong, first at %u: %u", Wrong, First, Data[First]);
}

struct Scene { VkRenderPass Pass; VkPipeline Pipe; VkPipelineLayout Layout; };
struct Push { float Angle, Aspect; };

static BOOL MakeScene(struct Scene *s, VkFormat Format, VkImageLayout Final, BOOL Depth)
{
    VkAttachmentDescription At[2] = { { 0, Format, 1, VK_ATTACHMENT_LOAD_OP_CLEAR, VK_ATTACHMENT_STORE_OP_STORE, VK_ATTACHMENT_LOAD_OP_DONT_CARE, VK_ATTACHMENT_STORE_OP_DONT_CARE, VK_IMAGE_LAYOUT_UNDEFINED, Final },
        { 0, VK_FORMAT_D24_UNORM_S8_UINT, 1, VK_ATTACHMENT_LOAD_OP_CLEAR, VK_ATTACHMENT_STORE_OP_DONT_CARE, VK_ATTACHMENT_LOAD_OP_DONT_CARE, VK_ATTACHMENT_STORE_OP_DONT_CARE, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL } };
    VkAttachmentReference Ref = { 0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL }, DepthRef = { 1, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL };
    VkSubpassDescription Sub = { 0, VK_PIPELINE_BIND_POINT_GRAPHICS, .colorAttachmentCount = 1, .pColorAttachments = &Ref, .pDepthStencilAttachment = Depth ? &DepthRef : NULL };
    VkSubpassDependency Dep[2] = { { VK_SUBPASS_EXTERNAL, 0, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_ACCESS_MEMORY_WRITE_BIT, VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT },
        { 0, VK_SUBPASS_EXTERNAL, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_ACCESS_MEMORY_WRITE_BIT, VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT } };
    VkRenderPassCreateInfo rc = { VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO, .attachmentCount = Depth ? 2 : 1, .pAttachments = At, .subpassCount = 1, .pSubpasses = &Sub, .dependencyCount = 2, .pDependencies = Dep };
    VkPushConstantRange Push = { VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(struct Push) };
    VkPipelineLayoutCreateInfo pc = { VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .pushConstantRangeCount = 1, .pPushConstantRanges = &Push };
    VkPipelineShaderStageCreateInfo St[2] = { { VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_VERTEX_BIT, .pName = "main" }, { VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_FRAGMENT_BIT, .pName = "main" } };
    VkPipelineVertexInputStateCreateInfo vi = { VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO };
    VkPipelineInputAssemblyStateCreateInfo ia = { VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO, .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST };
    VkPipelineViewportStateCreateInfo vp = { VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO, .viewportCount = 1, .scissorCount = 1 };
    VkPipelineRasterizationStateCreateInfo rs = { VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO, .lineWidth = 1 };
    VkPipelineMultisampleStateCreateInfo ms = { VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO, .rasterizationSamples = 1 };
    VkPipelineDepthStencilStateCreateInfo dss = { VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO, .depthTestEnable = VK_TRUE, .depthWriteEnable = VK_TRUE, .depthCompareOp = VK_COMPARE_OP_LESS };
    VkPipelineColorBlendAttachmentState ba = { .colorWriteMask = 15 }; VkPipelineColorBlendStateCreateInfo bs = { VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO, .attachmentCount = 1, .pAttachments = &ba };
    VkDynamicState Dyn[2] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR }; VkPipelineDynamicStateCreateInfo dy = { VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO, .dynamicStateCount = 2, .pDynamicStates = Dyn };
    VkGraphicsPipelineCreateInfo gp = { VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO, .stageCount = 2, .pStages = St, .pVertexInputState = &vi, .pInputAssemblyState = &ia, .pViewportState = &vp, .pRasterizationState = &rs,
        .pMultisampleState = &ms, .pDepthStencilState = &dss, .pColorBlendState = &bs, .pDynamicState = &dy };
    VkResult r = vk_CreateRenderPass(Device, &rc, NULL, &s->Pass); CHECK(r == VK_SUCCESS, "render pass: %d", r); if (r) return FALSE;
    r = vk_CreatePipelineLayout(Device, &pc, NULL, &s->Layout); CHECK(r == VK_SUCCESS, "layout: %d", r); if (r) return FALSE;
    St[0].module = Module(spv_tri_vert, sizeof(spv_tri_vert)); St[1].module = Module(spv_tri_frag, sizeof(spv_tri_frag)); gp.layout = s->Layout; gp.renderPass = s->Pass;
    r = vk_CreateGraphicsPipelines(Device, 0, 1, &gp, NULL, &s->Pipe); CHECK(r == VK_SUCCESS, "pipeline: %d", r); return r == VK_SUCCESS;
}

static VkFramebuffer Target(const struct Scene *s, VkImageView Color, VkImageView Depth, uint32_t w, uint32_t h)
{
    VkImageView v[2] = { Color, Depth }; VkFramebufferCreateInfo f = { VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO, .renderPass = s->Pass, .attachmentCount = Depth ? 2 : 1, .pAttachments = v, .width = w, .height = h, .layers = 1 };
    VkFramebuffer Out = 0; VkResult r = vk_CreateFramebuffer(Device, &f, NULL, &Out); CHECK(r == VK_SUCCESS, "framebuffer: %d", r); return Out;
}

static void DrawTriangle(const struct Scene *s, VkFramebuffer f, uint32_t w, uint32_t h, float Angle)
{
    VkClearValue c[2] = { { .color = { .float32 = { 0.25f, 0.5f, 0.75f, 1 } } }, { .depthStencil = { 1, 0 } } }; VkViewport v = { 0, 0, w, h, 0, 1 }; VkRect2D sc = { { 0, 0 }, { w, h } }; struct Push p = { Angle, (float)h / w };
    VkRenderPassBeginInfo b = { VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO, .renderPass = s->Pass, .framebuffer = f, .renderArea = sc, .clearValueCount = 2, .pClearValues = c };
    if (w < h) p.Aspect = 1;
    vk_CmdBeginRenderPass(Cmd, &b, VK_SUBPASS_CONTENTS_INLINE); vk_CmdBindPipeline(Cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, s->Pipe); vk_CmdSetViewport(Cmd, 0, 1, &v); vk_CmdSetScissor(Cmd, 0, 1, &sc);
    vk_CmdPushConstants(Cmd, s->Layout, VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(p), &p); vk_CmdDraw(Cmd, 3, 1, 0, 0); vk_CmdEndRenderPass(Cmd);
}

static BOOL Near(uint32_t Pixel, int r, int g, int b, int By)
{
    return abs((int)(Pixel & 255) - r) <= By && abs((int)(Pixel >> 8 & 255) - g) <= By && abs((int)(Pixel >> 16 & 255) - b) <= By && Pixel >> 24 == 255;
}

static void Triangle(uint32_t w, uint32_t h, BOOL Depth, int Frames)
{
    struct Scene s; VkImageView View = 0, DepthView = 0; VkImage i; VkFramebuffer f; uint32_t *Data = NULL, x, y, Inside = 0, Wrong = 0; VkBuffer b; int n; double t, Gpu_ = 0;
    VkBufferImageCopy Copy = { 0, 0, 0, { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 }, { 0, 0, 0 }, { w, h, 1 } }; VkQueryPoolCreateInfo qc = { VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO, .queryType = VK_QUERY_TYPE_TIMESTAMP, .queryCount = 2 };
    VkQueryPool Times = 0, Samples = 0; uint64_t Ticks[2] = { 0 }, Count = 0;
    TELL("triangle %ux%u, depth %d\n", w, h, Depth);
    i = Image(w, h, VK_FORMAT_R8G8B8A8_UNORM, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT, VK_IMAGE_ASPECT_COLOR_BIT, &View); b = Buffer((VkDeviceSize)w * h * 4, VK_BUFFER_USAGE_TRANSFER_DST_BIT, (void **)&Data);
    if (Depth) Image(w, h, VK_FORMAT_D24_UNORM_S8_UINT, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT, &DepthView);
    if (!i || !b || !Data || !View || !MakeScene(&s, VK_FORMAT_R8G8B8A8_UNORM, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, Depth) || !(f = Target(&s, View, DepthView, w, h))) return;
    NEED(vk_CreateQueryPool(Device, &qc, NULL, &Times)); qc.queryType = VK_QUERY_TYPE_OCCLUSION; qc.queryCount = 1; NEED(vk_CreateQueryPool(Device, &qc, NULL, &Samples));
    memset(Data, 0, (size_t)w * h * 4);
    Begin(); vk_CmdResetQueryPool(Cmd, Samples, 0, 1); vk_CmdBeginQuery(Cmd, Samples, 0, VK_QUERY_CONTROL_PRECISE_BIT); DrawTriangle(&s, f, w, h, 0); vk_CmdEndQuery(Cmd, Samples, 0);
    vk_CmdCopyImageToBuffer(Cmd, i, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, b, 1, &Copy); if (!Finish(0, 0)) return;
    for (y = 0; y < h; ++y) for (x = 0; x < w; ++x)
    {
        /* corners (0, -0.8), (0.8, 0.8), (-0.8, 0.8), x scaled so that the picture keeps its shape */
        double px = ((x + 0.5) * 2 / w - 1) / (w < h ? 1 : (double)h / w), py = (y + 0.5) * 2 / h - 1, r = (0.8 - py) / 1.6, g = (1 - r + px / 0.8) / 2, bl = 1 - r - g; uint32_t p = Data[y * w + x];
        if (r > 0.01 && g > 0.01 && bl > 0.01) { ++Inside; if (!Near(p, (int)(r * 255 + 0.5), (int)(g * 255 + 0.5), (int)(bl * 255 + 0.5), 3) && !Wrong++) TELL("  first wrong pixel %u %u: %08x\n", x, y, p); }
        else if ((r < -0.01 || g < -0.01 || bl < -0.01) && !Near(p, 64, 128, 191, 1) && !Wrong++) TELL("  first wrong background pixel %u %u: %08x\n", x, y, p);
    }
    CHECK(!Wrong && Inside > w * h / 8, "%u pixels wrong, %u inside", Wrong, Inside);
    CHECK(vk_GetQueryPoolResults(Device, Samples, 0, 1, 8, &Count, 8, VK_QUERY_RESULT_64_BIT | VK_QUERY_RESULT_WAIT_BIT) == VK_SUCCESS && Count >= Inside && Count < Inside * 1.1 + 64, "occlusion query says %u, expected a little over %u", (unsigned)Count, Inside);
    t = Now();
    for (n = 0; n < Frames; ++n)
    {
        Begin(); vk_CmdResetQueryPool(Cmd, Times, 0, 2); vk_CmdWriteTimestamp(Cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, Times, 0); DrawTriangle(&s, f, w, h, n * 0.05f); vk_CmdWriteTimestamp(Cmd, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, Times, 1);
        if (!Finish(0, 0)) return;
        if (vk_GetQueryPoolResults(Device, Times, 0, 2, 16, Ticks, 8, VK_QUERY_RESULT_64_BIT | VK_QUERY_RESULT_WAIT_BIT) == VK_SUCCESS) Gpu_ += (double)(Ticks[1] - Ticks[0]) * Period / 1e6;
    }
    if (Frames) TELL("  %d frames, %.2f ms each, the GPU's own time %.2f ms\n", Frames, (Now() - t) / Frames, Gpu_ / Frames);
    CHECK(!Frames || (Gpu_ / Frames > 0.01 && Gpu_ / Frames < 1000), "timestamps say %f ms a frame", Gpu_ / Frames);
}

static void InWindow(int w, int h, VkPresentModeKHR Mode, int Frames)
{
    VkSurfaceKHR Surface; VkSwapchainKHR Chain = 0; VkSurfaceCapabilitiesKHR Caps; VkSurfaceFormatKHR Formats[32]; VkPresentModeKHR Modes[8]; uint32_t Count = 32, ModeCount = 8, i, Index, Late = 0; VkBool32 Can = VK_FALSE; VkImage Images[8]; VkImageView Views[8];
    VkFramebuffer Targets[8]; struct Scene s; VkFormat Format = VK_FORMAT_UNDEFINED; VkSemaphore Ready, Done[8]; VkSemaphoreCreateInfo sc = { VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO }; WNDCLASSW Class = { 0 }; HWND Wnd; RECT r = { 0, 0, w, h };
    DWORD Style = w >= 1080 ? WS_POPUP : WS_OVERLAPPEDWINDOW; int n; double t, Last, Longest = 0; MSG m; HDC dc; COLORREF Got; POINT p = { 4, 4 };
    Class.lpfnWndProc = DefWindowProcW; Class.hInstance = GetModuleHandleW(NULL); Class.lpszClassName = L"vkcheck"; Class.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW); RegisterClassW(&Class);
    AdjustWindowRect(&r, Style, FALSE); Wnd = CreateWindowExW(WS_EX_TOPMOST, L"vkcheck", L"Vulkan check", Style | WS_VISIBLE, w >= 1080 ? 0 : 60, w >= 1080 ? 0 : 200, r.right - r.left, r.bottom - r.top, NULL, NULL, Class.hInstance, NULL);
    { VkWin32SurfaceCreateInfoKHR c = { VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR, .hinstance = Class.hInstance, .hwnd = Wnd }; NEED(vk_CreateWin32SurfaceKHR(Instance, &c, NULL, &Surface)); }
    NEED(vk_GetPhysicalDeviceSurfaceSupportKHR(Gpu, 0, Surface, &Can)); CHECK(Can, "the queue cannot present"); NEED(vk_GetPhysicalDeviceSurfaceCapabilitiesKHR(Gpu, Surface, &Caps));
    vk_GetPhysicalDeviceSurfaceFormatsKHR(Gpu, Surface, &Count, Formats); vk_GetPhysicalDeviceSurfacePresentModesKHR(Gpu, Surface, &ModeCount, Modes);
    for (i = 0; i < Count; ++i) if (Formats[i].format == VK_FORMAT_B8G8R8A8_UNORM) Format = Formats[i].format;
    TELL("window %dx%d mode %d: %u formats, %u modes, extent %ux%u, images %u to %u\n", w, h, Mode, Count, ModeCount, Caps.currentExtent.width, Caps.currentExtent.height, Caps.minImageCount, Caps.maxImageCount);
    CHECK(Format, "no B8G8R8A8_UNORM"); if (!Format) return;
    { VkSwapchainCreateInfoKHR c = { VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR, .surface = Surface, .minImageCount = max(Caps.minImageCount, 2), .imageFormat = Format, .imageColorSpace = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR, .imageExtent = Caps.currentExtent, .imageArrayLayers = 1,
        .imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT, .preTransform = VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR, .compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR, .presentMode = Mode, .clipped = VK_TRUE }; NEED(vk_CreateSwapchainKHR(Device, &c, NULL, &Chain)); }
    Count = 8; NEED(vk_GetSwapchainImagesKHR(Device, Chain, &Count, Images)); if (!MakeScene(&s, Format, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, FALSE)) return;
    w = Caps.currentExtent.width; h = Caps.currentExtent.height;
    for (i = 0; i < Count; ++i)
    {
        VkImageViewCreateInfo v = { VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, .image = Images[i], .viewType = VK_IMAGE_VIEW_TYPE_2D, .format = Format, .subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 } };
        NEED(vk_CreateImageView(Device, &v, NULL, &Views[i])); Targets[i] = Target(&s, Views[i], 0, w, h); NEED(vk_CreateSemaphore(Device, &sc, NULL, &Done[i]));
    }
    NEED(vk_CreateSemaphore(Device, &sc, NULL, &Ready));
    t = Last = Now();
    for (n = 0; n < Frames; ++n)
    {
        VkResult q; VkPresentInfoKHR p = { VK_STRUCTURE_TYPE_PRESENT_INFO_KHR, .waitSemaphoreCount = 1, .swapchainCount = 1, .pSwapchains = &Chain, .pImageIndices = &Index };
        while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
        q = vk_AcquireNextImageKHR(Device, Chain, 2000000000ULL, Ready, 0, &Index); if (q < 0 || q == VK_TIMEOUT || q == VK_NOT_READY) { CHECK(FALSE, "frame %d: acquire %d", n, q); break; }
        Begin(); DrawTriangle(&s, Targets[Index], w, h, n * 0.05f); if (!Finish(Ready, Done[Index])) break;
        p.pWaitSemaphores = &Done[Index]; q = vk_QueuePresentKHR(Queue, &p); if (q < 0) { CHECK(FALSE, "frame %d: present %d", n, q); break; }
        if (n > 5) { Longest = max(Longest, Now() - Last); Late += Now() - Last > 25; } Last = Now();
    }
    t = Now() - t; TELL("  %d frames in %.0f ms: %.1f a second, longest %.1f ms, %u longer than 25 ms\n", n, t, n * 1000 / t, Longest, Late);
    for (i = 0; i < 10; ++i) { while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessageW(&m); Sleep(30); }
    ClientToScreen(Wnd, &p); dc = GetDC(NULL); Got = GetPixel(dc, p.x, p.y); ReleaseDC(NULL, dc);
    CHECK(abs(GetRValue(Got) - 64) <= 2 && abs(GetGValue(Got) - 128) <= 2 && abs(GetBValue(Got) - 191) <= 2, "the screen shows %06lx at %ld %ld, expected bf8040", Got, p.x, p.y);
    vk_DeviceWaitIdle(Device); vk_DestroySwapchainKHR(Device, Chain, NULL); vk_DestroySurfaceKHR(Instance, Surface, NULL); DestroyWindow(Wnd);
}

static void Everything(BOOL Windows)
{
    HMODULE Library = LoadLibraryW(L"vulkan-1.dll"); PFN_vkGetInstanceProcAddr Get = Library ? (PFN_vkGetInstanceProcAddr)GetProcAddress(Library, "vkGetInstanceProcAddr") : NULL; PFN_vkCreateInstance Create; uint32_t Count = 8, i, k; VkPhysicalDevice Gpus[8];
    const char *Extensions[] = { "VK_KHR_surface", "VK_KHR_win32_surface" }, *DeviceExtensions[] = { "VK_KHR_swapchain" }; float One = 1; VkQueueFamilyProperties Families[4];
    VkApplicationInfo App = { VK_STRUCTURE_TYPE_APPLICATION_INFO, .pApplicationName = "vkcheck", .apiVersion = VK_API_VERSION_1_2 }; VkInstanceCreateInfo ic = { VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, .pApplicationInfo = &App, .enabledExtensionCount = 2, .ppEnabledExtensionNames = Extensions };
    VkDeviceQueueCreateInfo qc = { VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, .queueCount = 1, .pQueuePriorities = &One }; VkDeviceCreateInfo dc = { VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, .queueCreateInfoCount = 1, .pQueueCreateInfos = &qc, .enabledExtensionCount = 1, .ppEnabledExtensionNames = DeviceExtensions };
    VkCommandPoolCreateInfo pc = { VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT }; VkCommandBufferAllocateInfo ca = { VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, .commandBufferCount = 1 }; VkFenceCreateInfo fc = { VK_STRUCTURE_TYPE_FENCE_CREATE_INFO };
    CHECK(Get, "no vulkan-1.dll"); if (!Get) return;
    Create = (PFN_vkCreateInstance)Get(NULL, "vkCreateInstance"); CHECK(Create, "no driver"); if (!Create) return;
    NEED(Create(&ic, NULL, &Instance)); TELL("instance created\n");
#define X(n) vk_##n = (PFN_vk##n)Get(Instance, "vk" #n); if (!vk_##n) { CHECK(FALSE, "no vk" #n); return; }
    FUNCTIONS(X)
#undef X
    NEED(vk_EnumeratePhysicalDevices(Instance, &Count, Gpus)); CHECK(Count, "no device"); if (!Count) return;
    for (i = 0; i < Count; ++i)
    {
        VkPhysicalDeviceDriverProperties d = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DRIVER_PROPERTIES }; VkPhysicalDeviceIDProperties id = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ID_PROPERTIES, &d }; VkPhysicalDeviceProperties2 p = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2, &id };
        vk_GetPhysicalDeviceProperties2(Gpus[i], &p); TELL("device %u: %s, type %d, vendor %x, Vulkan %u.%u.%u, driver %s %s, LUID %d %08lx\n", i, p.properties.deviceName, p.properties.deviceType, p.properties.vendorID, VK_API_VERSION_MAJOR(p.properties.apiVersion),
            VK_API_VERSION_MINOR(p.properties.apiVersion), VK_API_VERSION_PATCH(p.properties.apiVersion), d.driverName, d.driverInfo, id.deviceLUIDValid, *(ULONG *)id.deviceLUID);
        if (!i) { Period = p.properties.limits.timestampPeriod; CHECK(id.deviceLUIDValid, "no LUID"); }
    }
    Gpu = Gpus[0]; vk_GetPhysicalDeviceMemoryProperties(Gpu, &Memory); for (i = 0; i < Memory.memoryTypeCount; ++i) TELL("  memory type %u: flags %x\n", i, Memory.memoryTypes[i].propertyFlags);
    for (i = 0; i < Memory.memoryHeapCount; ++i) TELL("  heap %u: %llu MB\n", i, (unsigned long long)(Memory.memoryHeaps[i].size >> 20));
    k = 4; vk_GetPhysicalDeviceQueueFamilyProperties(Gpu, &k, Families); for (i = 0; i < k; ++i) TELL("  queue family %u: flags %x, %u queues\n", i, Families[i].queueFlags, Families[i].queueCount);
    k = 0; vk_EnumerateDeviceExtensionProperties(Gpu, NULL, &k, NULL); TELL("  %u device extensions\n", k);
    NEED(vk_CreateDevice(Gpu, &dc, NULL, &Device)); TELL("device created\n");
    vk_GetDeviceQueue(Device, 0, 0, &Queue); NEED(vk_CreateCommandPool(Device, &pc, NULL, &Pool)); ca.commandPool = Pool; NEED(vk_AllocateCommandBuffers(Device, &ca, &Cmd)); NEED(vk_CreateFence(Device, &fc, NULL, &Fence));
    TELL("fill and copy\n"); Fill(); TELL("compute\n"); Compute();
    Triangle(256, 256, FALSE, 0); Triangle(1000, 500, TRUE, 20); Triangle(1080, 2220, TRUE, 60);
    if (Windows) { InWindow(300, 300, VK_PRESENT_MODE_FIFO_KHR, 120); InWindow(300, 300, VK_PRESENT_MODE_IMMEDIATE_KHR, 300); InWindow(1080, 2220, VK_PRESENT_MODE_FIFO_KHR, 120); }
    vk_DeviceWaitIdle(Device); vk_DestroyDevice(Device, NULL); vk_DestroyInstance(Instance, NULL);
}

int main(int argc, char **argv)
{
    Everything(argc < 2 || strcmp(argv[1], "-nowindow"));
    printf("vkcheck: %d checks passed, %d failed\n", Good, Bad); fflush(NULL);
    return Bad != 0;
}
