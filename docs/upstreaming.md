# Upstreaming

Each fork has one commit per topic, in the order they need each other, with messages in LiberNT's format (`Problem`, `Why`, `How`). A topic is
meant to become one pull request.

| Repository | Branch | Base | Tested |
|---|---|---|---|
| LiberNT fork | `sargo` | `master` of 26 December 2026 (`92673355f92`) | see "Checks" |
| libernt-mesa fork | `sargo` | `ros-dev` (`c740afc`) | on the phone, with the older `master` below |
| U-Boot fork | `sargo` | v2027.01-rc5 (`904d52b8cc8a`) | on the phone; needed to start LiberNT, not prepared for U-Boot's own mailing list |

The phone ran the same changes on an older `master` (`420ea40a`): 398 of 430 test programs passed, and Wi-Fi works as [wifi.md](wifi.md)
describes. Since then `DWM_DX_PUBLISH_R8G8B8A8` got a new value, because upstream now uses the old one, and `SetRotation` follows upstream's
new rule for flip chains.

## Suggested order

**Useful to everyone, independent of the phone**

1. `[MSCTF]` cookie table lock, `[INFLIB]` string keys, `[GDI32]` readable bits, `[CMAKE]` RelWithDebInfo
2. `[DXGKRNL]` desktop reads when memory is full, `[D3DUMDRT]` retry of fence operations
3. `[VKD3D]` commits, `[D3D11]` video metadata, `[D3D12]` sharing, `[DXGI]` swap chain on Vulkan
4. Mesa: `[NIR]`, `[SPIRV]`, `[IR3]` and the `[FREEDRENO]` fixes with a `Problem` paragraph. Several also apply to Mesa itself, above all
   uncompressed images for shader stores, stale formats with dual-source blending, `ir3_cache_invalidate`, vertex offsets, RGTC formats
   and the strip order.

**Device tree support**

5. `[BOOTLOADER]`, `[HAL][NTOS:KE]` and `[HAL]`. The first two belong together: either one alone leaves the clock stopped.

**The phone**

6. `[QCOMDWC3]`, `[QCOMTOUCH]` and `[QCOMBTN]`
7. `[SOFTGPU]`, `[QCOMADRENO]`, `[QCOMDPU]`, `[OPENGL32]`, `[MESA_GALLIUM]`, together with the Mesa commits that add the LiberNT render node.
   Include the fix for the memory hole, see [gpu.md](gpu.md#solved-on-31-december-2026).

**Wi-Fi**

8. `[HAL]` interrupts per device tree node, `[QCMODEM]` and `[QCOMWLAN]`, after the device tree support

**Cellular**

9. `[FDTDRV][QCOMWLAN]`, `[QCMODEM]` data, texts and calls, `[QCOMCELL]` and `[PHONE]`, after Wi-Fi

**Sound**

10. `[QCMODEM]` playback and `[QCOMAUDIO]`, after cellular

**Storage**

11. `[NTOS:CM]` locks for a recovered hive and `[MOUNTMGR]` letter of the boot volume. Both are useful to everyone and need nothing else.
12. `[SDBUS]`, after the device tree support

**Cameras**

13. `[KS]` interfaces of a filter factory, `[CAMERA]` menu and `[IMAGE]` shortcut. All three are useful to everyone and need nothing else.
14. `[QCOMSPMI]` and `[QCOMCAM]`, after the buttons

**Bluetooth**

15. `[QCAH4]`, all three commits, after cellular

**Wrong data after a read**

16. `[HAL] Drop the stale cache lines of the first page of a device read`. It concerns every ARM64 device without coherent DMA, needs nothing
    else and should go first.

**USB-C docks**

17. `[USBPORT] Finish removing a USB device while the frame counter stands still`. It concerns every xHCI controller that stops its frame counter and needs
    nothing else.
18. `[QCOMBATT] Supply 5 V to USB-C docks`, after the battery

**Sensors and turning the screen**

19. `[WIN32K] Filter pointer messages by the message a program gets` and `[SHELL32] Keep desktop icons visible and apart when the display turns`. Both are
    useful to everyone and need nothing else.
20. `[WIN32K][USER32]` automatic rotation. The turned pictures of `[DXGKRNL][SOFTGPU][DWM]` are no longer needed: upstream turns displays itself since `f6f05e6f4ad`, and
    `[DXGKRNL][SOFTGPU][DWM] Leave the turning of the picture to upstream` removes ours.
21. `[QCOMTOUCH]` touch screen, `[QCMODEM]` sensors, `[QCOMSENSOR]`, `[SENSORSERVICE]`, `[EXPLORER][SYSTEMSETTINGS]` and `[CAMERA][QCOMCAM]`, in this order

**Brightness**

22. `[NTOS:PNP] Put a power setting where the service controller reads it`. It is useful to everyone and needs nothing else.
23. `[QCOMDPU]` brightness of the panel, `[POWRPROF]`, `[SENSORSERVICE]` and `[EXPLORER][SYSTEMSETTINGS]`, in this order

**Fingerprint sensor**

24. `[KBDLAYOUTS]` digits, `[MSGINA] Show why a sign-in failed`, `[BOOTLOADER]` memory that must not be mapped and `[MSGINA][OSK]` keyboard on the sign-in screen.
    All are useful to everyone. The last one follows the other `[MSGINA]` commits.
25. `[SDBUS]` protected storage, `[PSDK]`, `[QCOMFP]`, `[MSV1_0]`, `[WBIOSRVC]`, `[WINBIO]`, `[USERCONSENTVERIFIER]`, `[CRYPTOWINRT]`, `[MSGINA]` finger and
    `[SYSTEMSETTINGS]`, in this order

**Sleep**

26. `[NTOS:EX]` processor limits and `[WIN32K]` volume buttons. Both are useful to everyone and need nothing else.
27. `[NTOS:PO][KMTESTS]`, `[POWRPROF]` and `[MSGINA]` lock screen. They are useful to every device with modern standby.
28. `[BOOTLOADER]` modern standby, after the device tree support. It turns sleep on for the phone.
29. `[HOST-TESTS]` touch screen test, `[PHONE]`, `[QCOMDPU]`, `[QCOMTOUCH]`, `[SENSORSERVICE]`, `[QCMODEM]` and `[QCOMWLAN]`, each after the earlier commits of its driver

**Display at the ear**

30. `[WIN32K][HOST-TESTS] Leave the display off when a finger is lifted`. It is useful to every touch screen and needs nothing else.
31. `[HOST-TESTS]` sensor tests, `[QCMODEM]` proximity sensor, `[SENSORSERVICE]` reader and `[PHONESVC]` display at the ear, in this order, after the
    sensors, sleep and the Phone Service

**Services for every device**

32. `[WBIOSRVC][WINBIO][QCOMFP] Work with every sensor that has Windows' adapters`, after the fingerprint sensor. `[PHONESVC][PHONE][QCMODEM] Work with the radio of
    any driver`, after the Phone Service. `[PHONESVC][SENSORSERVICE][QCOMSENSOR] Read proximity sensors by the HID usage tables`, after the display at the ear.
    None of them has run on the phone yet, only in the emulator with pretended hardware.

**GPU fixes of 31 December**

33. `[UTIL]` barrier and `[D3D10UMD]` opened resources in Mesa, `[DXGI][VKD3D]` shareable buffers. They need nothing else.
34. `[DXGKRNL][QCOMADRENO]` lost memory, `[QCOMADRENO]` wait, idle and `[DXGKRNL][QCOMADRENO][QCOMDPU][SOFTGPU]` memory numbers, in this order, after the GPU
    drivers. Mesa's `[FREEDRENO]` wait follows LiberNT's. `[UTIL][FREEDRENO]` shader cache goes with the Mesa commits for the render node.

## What a pull request still needs

- **Results on Windows 11.** LiberNT wants a table with Windows 11, before and after. There are no Windows 11 results yet.
- **Tests that pin a fix.** The changes to `inflib`, `gdi32`, `dxgkrnl` and `d3dumdrt` have none.
- **Guards in Wine code.** Changes to third-party code belong under `#ifdef __LIBERNT__` with the original in `#else`. The vkd3d changes do
  not have that yet.
- **Analyzers.** Most commits did not have cppcheck, clang-tidy and GCC's `-fanalyzer`. For the Wi-Fi drivers Clang's analyzer and `-fanalyzer` were run, except
  `-fanalyzer` on `qcmodem/thread.c`; cppcheck and clang-tidy were not. The cellular code had Clang's analyzer on every file, and
  `-fanalyzer` on the part of `qcmodem` that does not depend on LiberNT. The sound code had Clang's analyzer on every file, and `-fanalyzer` on what its
  host tests include. The button driver had both. The camera
  commits had Clang's analyzer on every C file, and `-fanalyzer` on what their host tests include. The commits for the display at the ear had cppcheck and
  clang-tidy on every C file, and `-fanalyzer` on their host tests. The commits that make the services work with other devices had cppcheck and clang-tidy on
  every C and C++ file, and `-fanalyzer` on the host test of the fingerprint adapters. The storage
  commits had none.
- **Calls.** A person received and answered a call. The microphone was tested by a person in a call; the sound of the earpiece has no recorded test.
- **A legal name.** LiberNT asks for the contributor's real name and address in the commits.
- **License of two drivers.** `qcomdwc3` and `qcomtouch` started from LiberNT templates and keep their author line and GPL-3.0.
- **A line about AI** in the pull request, not in the commit.

## Checks

For `sargo` on current master:

| Check | Result |
|---|---|
| Boot CD for arm64, with Mesa from source | builds |
| Boot CD for amd64, debug, with tests | builds |
| Boot CD for i386, debug | builds without the test programs. With them, `dcomp_apitest` of upstream's master does not compile (stdcall on variadic functions in `surface_update.c` and `visual_input.c`); the tests that these commits change do. |
| arm64 image in the emulator | reaches the desktop |
| Host tests | 650 of 657 pass. The other seven, `mm_*_tsan*`, `cc_tsan.ntpin` and `cc_tsan.ntcopy`, stop in ThreadSanitizer itself ("can't find longjmp buf") on the PC that ran them. They cover code that these commits do not change. |
| Wi-Fi drivers | build for arm64, debug; their host tests pass |
| On the phone | starts, data, texts and calls work, Wi-Fi scans. Joining a Wi-Fi network and the test programs ran only on the older `master` |
| Cellular commits | arm64 in debug and release build, their host tests pass; not built one by one |
| Button driver | arm64 in debug and release build, all 34 input host tests pass; all three buttons work on the phone; not tried in the emulator |
| Storage commits | arm64 in debug and release build; their files compile for amd64, which was not linked. Their host tests pass. On the phone: it starts from the storage, and the registry survived five power losses in a row; not tried in the emulator |
| Call microphone fix | arm64 in debug and release build; its host test fails on the old driver and passes with the fix. Clang's analyzer on the driver file and `-fanalyzer` through the host test found nothing; cppcheck and clang-tidy were not run. A person tested it in a call on the phone |
| Camera commits | arm64 in debug and release build; the Camera app compiles for amd64 and i386, which were not linked. Their host tests pass. Four of eight sizes, both cameras at once and 120 starts in a row on the phone; a person checked the Camera app. cppcheck and clang-tidy were not run; not tried in the emulator |
| Commit for the first page of a read, background start of Bluetooth | arm64 in debug and release build; each host test fails on the old code and passes with the fix, also with the address and undefined behavior sanitizers. cppcheck found nothing in either file; `-fanalyzer` ran through the host tests only. Twenty starts in a row on the phone from the storage, the last three with both cameras; not tried in the emulator |
| USB-C dock commits | arm64 in debug and release build. The test of the `usbport` fix fails on the old code and passes with the fix; all 20 USB host tests and the battery host test pass. A person tested a dock on the phone with builds that had extra log lines. Sanitizers, analyzers, cppcheck and clang-tidy were not run; not tried in the emulator |
| Debug log of the radio during the start of Bluetooth | arm64 in debug and release build. The host test fails on the old code and passes with the fix, also with the address and undefined behavior sanitizers. Sixteen starts in a row on the phone from RAM; analyzers, cppcheck and clang-tidy were not run; not tried in the emulator |
| Sensor and rotation commits | arm64 in debug and release build, not built one by one; not built for amd64 and i386. Their host tests pass. Clang's analyzer ran on the changed files of the turned pictures and the desktop icons; cppcheck and clang-tidy were not run. All directions in the emulator. A person checked turning, touch, the camera and the icons on the phone. The new API and kernel tests were not run |
| Brightness commits | arm64 in debug and release build, not built one by one; not built for amd64 and i386. Their host tests pass. The API tests for the power settings, the monitor, the System page, the service notification and the tile in the quick settings pass on the phone, and a person checked it there. cppcheck and clang-tidy ran on the changed files of the drivers and programs, but cppcheck cannot read `trayflyouts.cpp`; `-fanalyzer` was not run |
| Fingerprint and sign-in commits | arm64 in debug and release build, amd64 and i386 in debug build, not built one by one. Their host tests pass. Clang's analyzer ran on every C and C++ file but the keyboard layouts and found no real defect; cppcheck, clang-tidy and `-fanalyzer` were not run. `VirtualKey` in the emulator: 32 failures of 486 before, none after. Setup, unlock, sign-in, a foreign finger, the lockout, the prompt and the keys work in the emulator with a pretended sensor. The fix for the message after a failed sign-in has no test |
| Sleep commits | arm64 in debug and release build; the kernel, `win32k`, `powrprof`, `msgina` and the two services also for amd64 and i386. Not built one by one. Their host tests and the kernel tests for power pass, the latter in the emulator. Clang's analyzer found nothing in the new code; cppcheck, clang-tidy and `-fanalyzer` were not run. A person used sleep on the phone, and a call woke it |
| Sound commits | arm64 in debug and release build, their host tests pass, also with the address and undefined behavior sanitizers; sound plays on the phone; not tried in the emulator |
| GPU fixes of 31 December | arm64 in release build; the Direct3D parts and `dxgkrnl` also for arm64, amd64 and i386 in debug build. The kernel drivers were compiled for arm64 and their host tests run at each commit, and all pass. Clang's analyzer on the changed driver files and `swapchain.c` found nothing in the new code; cppcheck and clang-tidy were not run. Tested on the phone from RAM with the full round, see [gpu.md](gpu.md) |
| Display at the ear | arm64 in debug and release build, `phoneservice`, `sensorservice` and `win32k` also for amd64 and i386 in debug build; not built one by one. The host tests `sensors.*`, `phone.*` and `win32k.touch_pressed` pass. Tested in the emulator and in a call on the phone |
| Hanging up and muting, and the fix for the network status of the Phone app | arm64 in release build; the programs also for amd64 and i386 in debug build; not built one by one. The host test of the status fix fails on the old code. The host tests `phone.*`, `msgina.call` and `audio.qcmodem_microphone` pass. Clang's analyzer found nothing in the new code; cppcheck, clang-tidy and `-fanalyzer` were not run. The buttons were tested in the emulator; no result from the phone yet |

Before the move to current master, each commit's C and C++ files were checked for compile errors on their own, so the history can be bisected.
Two gaps: Turnip cannot be built for LiberNT before the Mesa commit that adds its kernel layer, and the commits were not each linked or
tested.
