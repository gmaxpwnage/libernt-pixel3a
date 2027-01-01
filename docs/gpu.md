# State of the GPU

As of 1 January 2027. The table of test results is from round 34 on 25 December; round 40 had the same Direct3D failures, without
`budget` and `wgl_window_offset`.

## What runs

| Part | Where | State |
|---|---|---|
| Kernel driver | LiberNT `drivers/directx/qcomadreno` | a queue per program, turns of 2 ms, hung programs stopped after 2 or 10 s, clock from 180 to 430 MHz by load, off when idle |
| Display driver | LiberNT `drivers/directx/qcomdpu` | desktop composed on the GPU, pictures switched at the real vertical sync |
| OpenGL | Mesa freedreno, `mesa_gallium.dll` | 60 frames per second fullscreen |
| Direct3D 10 and 11 | Mesa `d3d10umd` on freedreno, `adrenod3d.dll` | feature levels 10_0, 10_1 and 11_0; video processor, and [video decoding](#video-decoder) on the video hardware |
| Vulkan | Mesa Turnip, `vulkan_freedreno.dll` | windows, and `VK_EXT_device_generated_commands` on this GPU generation |
| Direct3D 12 | vkd3d on Turnip | ExecuteIndirect with state changes, shared resources and fences |

The Pixel 3a is the only phone this ran on.

## Test results

398 of 430 test programs pass. The rest:

| Tests | Failures | Reason |
|---|---|---|
| Direct3D 11 and 12: `sampling*`, `forced_samples`, `depth_rules`, `border_colors`, `cube_sampling`, `line_modes`, `geometry_patches`, `resolve`, `coverage`, `sample_rate` | most of the total | limits of the hardware, see below |
| `d3d11 level_11_1` | 87 | not offered: it needs 8 and 16 samples |
| `d3d11 video_decode` | 10 | passes since 1 January 2027 |
| `d3d11 vertex_fetch` (full version) | 210 | alpha of B8G8R8X8 vertex elements |
| `dxgi_winetest` | 176 | nearly all change the display mode; the panel has one |
| `d3d10core_winetest`, `d3d11_winetest` | 4, 16 | constant reads past the declared size; invocation counts without a pixel shader |
| `opengl32 wgl_window_offset` | 15 | passes since round 40 |
| `d3d11 render_formats` | 15 | those in the log ask for 8 samples, which the hardware does not have |
| `d3d12 shared_shapes`, `budget` (passes since round 40); `d3d11 composition_queue`, `update_rules`, `on12_rules`, `video_textures`; `dxgi no_compositor` | 7 or fewer each | single gaps |
| `dwmstack screen_reads` | 1, in about half of the runs | the test polls for a wait that is very short here |

## Open

| Open item | State |
|---|---|
| The installer image 2026.12.31 still has the memory hole | it was built before the fixes below. Do not run programs there that you don't trust; a new release is needed |
| Clock gating | missing. The register values are only known from GPL sources, so they cannot be copied |
| Power saved by switching the GPU off | not measured |
| Rescue when the GPU does not come back | its steps worked by hand from U-Boot. It was never needed in LiberNT, so it has not run there |
| `dwmstack dwm_restart` | after `dwm.exe` is killed, the new one gets no display memory, and the desktop stays without composition until the next start. It fails the same without the fixes below, so it came with upstream's changes at the end of December. The display memory holds six full-screen pictures |
| `dxgi frameless_present` | one failure with maximized windows, the same without the fixes below |
| `d3d12 shared_shapes` | 1 failure of 2046 checks: a shared depth texture of Direct3D 11 does not open in Direct3D 12 |
| vkd3d: depth and stencil resolves, sample positions | missing. This GPU cannot do them |
| vkd3d: view instancing | missing. It is optional and reported as not supported |

The single gaps in the table above are open too.

## Solved on 31 December 2026

All of these were checked on the phone, except the last one, which has a test on the PC. The commits are in the `sargo` branches of the two forks.

| Problem | Now | Commits |
|---|---|---|
| A program could reach display memory through the GPU after its surface was freed | the GPU loses the memory when the surface goes (`sharecheck`) | LiberNT [`66f810f`](https://github.com/gmaxpwnage/LiberNT/commit/66f810f9378) |
| CPU access to a shared surface waited only for the program's own work | it waits for everybody's (`sharecheck`) | LiberNT [`4ca8850`](https://github.com/gmaxpwnage/LiberNT/commit/4ca88507cb0), Mesa [`45e4d3c`](https://github.com/gmaxpwnage/libernt-mesa/commit/45e4d3c343c) |
| The GPU stayed on when idle | it is switched off after 0.2 s without work and back on in 1.3 ms (`gpusleep`: 130 times without a failure). If it does not come back, the driver cycles its power once and then leaves it on | LiberNT [`7ee4ced`](https://github.com/gmaxpwnage/LiberNT/commit/7ee4cedc852) |
| DXGI reported wrong memory numbers | right (`d3d12 budget`) | LiberNT [`197dd4a`](https://github.com/gmaxpwnage/LiberNT/commit/197dd4a622a) |
| Buffers of window swap chains could not be shared in Direct3D 12 | they can (`shared_shapes`) | LiberNT [`2f14b3e`](https://github.com/gmaxpwnage/LiberNT/commit/2f14b3ef48e) |
| Objects were reported as kept at the end | opened shared surfaces are released (`shared_lifetime`) | Mesa [`60266f7`](https://github.com/gmaxpwnage/libernt-mesa/commit/60266f76669), test in LiberNT [`0aaec2f`](https://github.com/gmaxpwnage/LiberNT/commit/0aaec2f2e2b) |
| No shader cache on disk | there is one (`cachecheck`) | Mesa [`4c45189`](https://github.com/gmaxpwnage/libernt-mesa/commit/4c45189de0d) |
| Programs could crash when they waited for a queue with several threads | only one thread cleans up (`u_barrier_test`) | Mesa [`0fe88ce`](https://github.com/gmaxpwnage/libernt-mesa/commit/0fe88ce792f) |

## Facts about the hardware

Tests on the phone found all of these.

- The management processor reaches its memory through the GPU's bus interface. If that is still halted (`GBIF_HALT`) when the processor starts again,
  it reports a good start but never answers the request for the graphics rail. Release it before the GPU is switched off.
- The power sequencer answers a wake request only if it sleeps, and it has to be awake before the power of the whole block (CX) is cycled.
  The firmware in the management processor survives that.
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

## Video decoder

Video is decoded by a separate block of the chip, Qualcomm Venus. `qcomvenus` (`drivers/multimedia/qcomvenus`) starts its firmware and gives it one
picture at a time. `adrenod3d.dll` offers it as a Direct3D 11 video decoder. Programs hand over picture parameters and slices there, but the
firmware wants a whole stream, so the display driver writes the headers again (`VideoHeaders.cpp`).

| Format | State |
|---|---|
| H.264 up to High, 8 bit, also interlaced | 104 of 105 test streams exact. The other one (`slice2_field_aurora4`) has wrong B pictures; the hardware gives the same for the original stream |
| HEVC Main | 151 of 155 test streams exact. The other four are larger than the hardware allows |
| VP9 profile 0 | 2 of 2 test files exact |
| HEVC Main 10 | the hardware decodes it, but it is not offered: there are no P010 textures |

The limit is 4096x2304. The tests used an unmodified FFmpeg for Windows and compared every picture with FFmpeg's software decoder.

Time per picture through Media Foundation's source reader, with the start included:

| Video | Video hardware | Eight processor cores |
|---|---|---|
| H.264 1280x720 | 11 ms | 7 ms |
| H.264 1920x1080 | 21 ms | 13 ms |
| H.264 1920x1080 interlaced | 33 ms | 14 ms |
| H.264 3840x2160 | 77 ms | 49 ms |

So 1080p is fast enough for 30 pictures per second, 4K is not. An unmodified mpv for Windows on ARM64 played *Big Buck Bunny* in 1080p with this
decoder: 11 pictures were dropped in the first seconds and none in the 20 seconds after. A person watched it on the phone, with sound. The driver waits for each picture before it sends the next one; overlapping them is the way to
make it faster. The power that it saves was not measured.

What an installed phone needs:

- a U-Boot with the nodes `video-codec@aa00000` and `clock-controller@ab00000`. Without them the driver does not load
- the firmware `venus.*`. `fwimport` copies it from Android at the next start, also on a phone that has the other firmware already
- for programs that use Media Foundation: a new FFmpeg package. The one that is installed today (`n8.1.3-1`) was built without Direct3D 11 decoding
  and without VP9, so Media Foundation still decodes on the processor. Programs with their own Direct3D 11 decoding do not need it.
  Media Foundation has no HEVC decoder in LiberNT

Facts about the hardware, found by tests on the phone:

- `gcc_video_xo_clk` is off after the bootloader. Without it the power domains never come up.
- Pictures come out in decoding order, one for each input, hidden VP9 pictures included.
- The firmware writes interlaced video only as two compressed (UBWC) fields. The GPU weaves them into a picture. Both fields of a picture have to
  be in one input.

## Choices in the video processor

A disabled destination rectangle means the whole target; Microsoft's text says that nothing is written then. A disabled alpha ignores the
picture's own alpha. Not offered: alpha fill modes, stereo, luma key, palettes, filters, deinterlacing, and conversion between primaries or
transfer functions.
