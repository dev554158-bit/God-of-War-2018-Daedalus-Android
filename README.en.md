# God of War (2018) Daedalus Android

Experimental **God of War (2018) port for Android ARM64**, maintained by [Erick Mendes · Daedalus Emulator](https://github.com/erickmendes22). The app prepares your own PS4 files on the device, translates x86-64 code with FEX and renders through Vulkan.

[Releases](https://github.com/erickmendes22/God-of-War-2018-Daedalus-Android/releases) · [Builds](https://github.com/erickmendes22/God-of-War-2018-Daedalus-Android/actions/workflows/launcher.yml) · [Report a problem](https://github.com/erickmendes22/God-of-War-2018-Daedalus-Android/issues) · [YouTube](https://www.youtube.com/@daedalusemulator) · [Português](README.md)

## [♥ Donate to Daedalus](https://erickmendes22.github.io/Daedalus-Emulator/)

Support for device testing and development is voluntary. The page selects Pix in Brazil and Wise elsewhere. You can switch methods or languages.

## Getting started · 0.1.0

1. Use an ARM64 device running Android 11 or later with Vulkan. Install a signed APK. CI smoke builds use a temporary certificate.
2. Choose your own complete PS4 game folder containing `eboot.bin`, `sce_sys`, `sce_module` and the game data. Keep a backup of your saves.
3. Check the title and update. The launcher recognizes CUSA07408, CUSA07410, CUSA07411 and CUSA07412 with 01.35. CUSA07410 also accepts a compatible 01.36 executable. Patches depend on the binary.
4. Start at 720p. Use offline preparation before playing. First visits to new areas can still cause stutter.

## Features

- Turnip R73 for supported Adreno devices. Mali and Exynos use the system driver.
- Resolution and GSR2 options, frame rate controls, graphics patches and touch controls.
- Automatic launcher rotation. Gameplay stays in landscape.
- Export diagnostics from Files. Include your device, driver, game version and steps to reproduce when reporting issues. Keep game files, shader dumps and private logs out of public issues.

## Building

The [launcher workflow](.github/workflows/launcher.yml) verifies native inputs and reuses the signed 0.1.0 runtime. The aligned APK requires offline signing. If the baseline expires or native code changes, refresh the baseline from a verified native build before using this workflow.

## Credits


- [Daedalus · GOW 2018](https://github.com/erickmendes22/gow3_android_daedalus_fork/tree/a787280a99171f16abb3cbfae5948749dcc64c6b) · [FEX-Emu](https://github.com/FEX-Emu/FEX) · [Mesa / Turnip](https://gitlab.freedesktop.org/mesa/mesa) · [Qualcomm GSR2](android-launcher/app/src/main/assets/licenses/Snapdragon-GSR2.txt).
- [illusion & TL431](https://github.com/illusionyy/PS-Game-Patch/blob/main/patches/xml/GodOfWar-Orbis.xml) — FPS, TAA, resolution.
- [vjt](https://github.com/vjt/shadPS4) — CUSA07410. [Bachata S4](https://github.com/JICA98/Bachata-S4) — GodOfWar2018.xml, CUSA07408.
- [TLOU Remastered](https://github.com/erickmendes22/tlou-remastered-android) · [Driveclub](https://github.com/erickmendes22/driveclub-recomp-Arm64-Aot-) · [GOW2018.md](GOW2018.md).

- **erickmendes22 / Daedalus Emulator** — fork maintenance and Android adaptations.
- **[zFitness/gow3_android](https://github.com/zFitness/gow3_android)** — Android project used as the base.
- **[ducvd89/Bloodborne-Android](https://github.com/ducvd89/Bloodborne-Android)** — Android/Bionic infrastructure adapted for Vulkan driver loading, AHardwareBuffer presentation, native preparation and dependency builds.
- **[FelipePrado0/gow3_pc](https://github.com/FelipePrado0/gow3_pc)** and **[R-V-L/gow3_pc](https://github.com/R-V-L/gow3_pc)** — upstream projects and port improvements.
- **[deadinside28/bloodborne_pc](https://github.com/deadinside28/bloodborne_pc)** — project underlying the chain of ports.
- **[cuesta4/shadPS4](https://github.com/cuesta4/shadPS4)** and **[the shadPS4 team](https://github.com/shadps4-emu/shadPS4)** — renderer and graphics fixes.
- **[fexdroid](https://github.com/cobrabm12/fexdroid)** — Android infrastructure used by the original project.
- **kvicken, cuesta4 and illusion0001** — patches and work underlying the resolution, texture, video and frame rate adaptations.
- **[Alpish08/gow3_android_daedalus_fork](https://github.com/Alpish08/gow3_android_daedalus_fork)** — reference implementation for read-only shader uniform buffers (UBO), adapted from [commit 8290c9f](https://github.com/Alpish08/gow3_android_daedalus_fork/commit/8290c9faa91e6997439fa6e5592e87570cd0bce6).
- **[contatg/PistonPort-Android](https://github.com/contatg/PistonPort-Android)** — reference port for Mali performance work, especially on-demand shader indexing and lazy loading of compatible shader metadata.
- **[JICA98/Bachata-S4](https://github.com/JICA98/Bachata-S4)** and **[zenithblue-oss/shadps4-arm64](https://github.com/zenithblue-oss/shadps4-arm64)** — Mali/PanVK compatibility references, including descriptor-set fallbacks, image operations and shader resource handling.
- **StevenMXZ, WinNative-Emu and Mesa/Turnip contributors** — bundled drivers and their fixes.

Further attribution is available in the [Bionic runtime notices](tools/android/bionic/NOTICE.txt) and the licenses of the included components.

## License

**GNU GPL v2 or later.** See [LICENSE](LICENSE). Third-party components retain their respective licenses.

No game files are distributed. This project is not affiliated with Sony Interactive Entertainment or Santa Monica Studio.
