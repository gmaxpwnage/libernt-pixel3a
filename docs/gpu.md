# State of the GPU

As of 25 December 2026, test round 34 on the phone. Work is paused here.

## What runs

| Part | Where | State |
|---|---|---|
| Kernel driver | LiberNT `drivers/directx/qcomadreno` | a queue per program, turns of 2 ms, hung programs stopped after 2 or 10 s, clock from 180 to 430 MHz by load |
| Display driver | LiberNT `drivers/directx/qcomdpu` | desktop composed on the GPU, pictures switched at the real vertical sync |
| OpenGL | Mesa freedreno, `mesa_gallium.dll` | 60 frames per second fullscreen |
| Direct3D 10 and 11 | Mesa `d3d10umd` on freedreno, `adrenod3d.dll` | feature levels 10_0, 10_1 and 11_0; video processor, no video decoder |
| Vulkan | Mesa Turnip, `vulkan_freedreno.dll` | windows, and `VK_EXT_device_generated_commands` on this GPU generation |
| Direct3D 12 | vkd3d on Turnip | ExecuteIndirect with state changes, shared resources and fences |

The Pixel 3a is the only phone this ran on.

## Test results

398 of 430 test programs pass. The rest:

| Tests | Failures | Reason |
|---|---|---|
| Direct3D 11 and 12: `sampling*`, `forced_samples`, `depth_rules`, `border_colors`, `cube_sampling`, `line_modes`, `geometry_patches`, `resolve`, `coverage`, `sample_rate` | most of the total | limits of the hardware, see below |
| `d3d11 level_11_1` | 87 | not offered: it needs 8 and 16 samples |
| `d3d11 video_decode` | 10 | no video decoder |
| `d3d11 vertex_fetch` (full version) | 210 | alpha of B8G8R8X8 vertex elements |
| `dxgi_winetest` | 176 | nearly all change the display mode; the panel has one |
| `d3d10core_winetest`, `d3d11_winetest` | 4, 16 | constant reads past the declared size; invocation counts without a pixel shader |
| `opengl32 wgl_window_offset` | 15 | not solved |
| `d3d11 render_formats` | 15 | not solved |
| `d3d12 shared_shapes`, `budget`; `d3d11 composition_queue`, `update_rules`, `on12_rules`, `video_textures`; `dxgi no_compositor` | 7 or fewer each | single gaps |
| `dwmstack screen_reads` | 1, in about half of the runs | the test polls for a wait that is very short here |

## Open

1. **Memory hole.** A program that keeps an import open after its surface was freed can still reach that display memory through the GPU.
   Fix this first, before anyone runs programs they don't trust.
2. **Battery.** The GPU is not switched off when idle and has no clock gating.
3. CPU access to a shared surface waits only for the program's own work.
4. vkd3d lacks depth and stencil resolves, sample positions, view instancing and shared buffers of window swap chains.
5. DXGI reports half of the RAM as dedicated system memory instead of shared, and its use stays at 0. The segment in the softgpu engine
   (`SharesSystemMemory`) holds no allocations. It must not be an aperture: dxgkrnl then gives its own presents virtual addresses, and
   copies to the screen fail.
6. The Direct3D 11 runtime sometimes reports objects at the end that the driver kept.
7. There is no shader cache on disk.

## Facts about the hardware

Tests on the phone found all of these.

- Compressed (UBWC) images lose texels when a shader stores to them. Only a7xx and later can do that.
- The command processor fetches ahead of `CP_WAIT_MEM_WRITES` and `CP_WAIT_FOR_ME`. Commands that the GPU writes for itself need padding
  after the waits: 16 dwords are too few, 48 are enough, the driver uses 192.
- With two blend sources, the second one is converted to the format in `SP_PS_MRT_REG[1]`, even if that format is from another program.
- Constants loaded from memory (`CP_LOAD_STATE6`, indirect) take effect at the next launch only.
- The offset of a vertex element has 12 bits. OpenGL and Direct3D 10/11 get an extra fetch slot for larger ones; Vulkan has the limit.
- The `RGTC*_FAST` formats are less exact than Direct3D asks for. The normal ones are right.
- Strips need `D3D_VERTEX_ORDERING` for the vertex order of Direct3D and Vulkan.
- There are 4 raster samples at most.
- B8G8R8X8 vertices hand the X byte to the shader as alpha.
- The display does not see the CPU's caches.

Limits that were left alone: precision of filter weights and border colors, D16 reads, geometry shader patches of more than 6 points,
sample masks in the counts of shaders that write buffers, and the ends of rectangular lines.

## Choices in the video processor

A disabled destination rectangle means the whole target; Microsoft's text says that nothing is written then. A disabled alpha ignores the
picture's own alpha. Not offered: alpha fill modes, stereo, luma key, palettes, filters, deinterlacing, and conversion between primaries or
transfer functions.
