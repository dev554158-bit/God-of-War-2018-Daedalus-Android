# God of War (2018) — Daedalus Android

[English](README.en.md) · [Português](README.pt-BR.md) · [Release notes v0.1.0](RELEASE_NOTES.md) · [Releases](https://github.com/erickmendes22/God-of-War-2018-Daedalus-Android/releases) · [YouTube](https://www.youtube.com/@daedalusemulator) · [♥ Donate / Apoie](https://erickmendes22.github.io/Daedalus-Emulator/)

Experimental Android ARM64 port of **God of War (2018)** by [Erick Mendes · Daedalus Emulator](https://github.com/erickmendes22). The app prepares your PS4 copy on your device, runs x86-64 code through FEX on Android Bionic and renders with Vulkan.

## Requirements and compatibility · v0.1.0

**Android 11+ · ARM64 · Vulkan**

Use your own PS4 copy with update **1.35** for `CUSA07408`, `CUSA07410`, `CUSA07411`, `CUSA07412`. A compatible **1.36** executable is also supported for `CUSA07410`. Patch compatibility depends on the executable.

## Installation

1. Install the signed APK. If you already play on this device, export your saves from **Files** before updating.
2. Choose **Install PKG** and select the base PKG from local storage. Pick a location for the game. The app creates `GOW 18` automatically. If that folder already contains files, select the existing game or choose another location.
3. When installation finishes, choose **Install update PKG** and select the matching regional update. The update replaces matching files in the game folder. If you choose **Not now**, you can install it later from **Files**.
4. Open **Graphics**, choose a resolution and launch the game. Start with 720p and automatic driver selection.

**Already extracted the game?** Select the folder containing `eboot.bin`, `sce_sys`, `sce_module` and the game data. Skip the base PKG installation.

## Features

- **Graphics** — 360p, 540p, 720p and 1080p, optional Snapdragon GSR2, fullscreen and 30 or 60 FPS caps.
- **Visual settings** — Model detail, texture filtering, shadows, fog, reflections, ambient occlusion and depth of field.
- **Vulkan** — System driver, bundled Turnip R73 for compatible Adreno GPUs and custom driver ZIP import on supported devices.
- **Controls** — Classic and Action touch layouts, with separate L3 and R3 buttons in Classic mode.
- **Game management** — Local PKG installation, in-place updates, extracted game folders, save import and export.
- **Tools** — Offline shader preparation, configurable performance HUD and diagnostic log export.

## Resolution and GSR2

| Output | Available modes |
| --- | --- |
| 360p / 540p | GSR2 off |
| 720p | Off, Ultra Quality, Performance |
| 1080p | Off, Quality, Performance |

The output resolution determines which presets appear. Changes take effect at game launch. Actual frame rates depend on the device and scene.

## Troubleshooting

Shader compilation can cause stutter when entering an area for the first time. Offline preparation is available under **Graphics**. If problems persist, [report the issue](https://github.com/erickmendes22/God-of-War-2018-Daedalus-Android/issues) with your device, Android version, driver, game region, update version and steps to reproduce. Export diagnostics from **Files** and keep logs, shaders and game files private.

## Building

The [launcher workflow](.github/workflows/launcher.yml) reuses the signed runtime, verifies native files byte for byte and tests the interface on an emulator. The [signing workflow](.github/workflows/sign.yml) uses the project key in GitHub Actions. If native sources change or the artifact expires, produce a new baseline with the [Bionic workflow](.github/workflows/bionic-apk.yml) and refresh the launcher references.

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
