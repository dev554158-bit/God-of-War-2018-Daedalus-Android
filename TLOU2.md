# TLOU2 Android compatibility branch

Experimental ARM64/Bionic runtime based on GOW 2018 at 6121a584. The launcher and packaging still carry the original project identity. Device boot, frame output, GPU stability and fog rendering remain unverified. This branch contains no game files.

## Title profiles

The merged game directory determines the title and version. TLOU2 skips the GOW version check, WAD path, resolution writes and driver generation selection. The runtime prepares a separate linked image and graphics cache. It reads the requested flexible memory from the process parameters. The default Pro model is a working assumption. Set DAEDALUS_RETAIL_MEMORY=base for comparison.

- CUSA07820 01.09 uses Mobile 720p with a 30 FPS target. TLOU2_RESOLUTION=native opts out.
- CUSA07820, CUSA10249, CUSA13986 and CUSA14006 01.09 use the idle-worker sleep policy. TLOU2_JOB_SPIN=1 opts out.
- Each patch group requires every expected value in the decoded ELF and the linked image. A mismatch skips the entire affected group. Other revisions use neither patch group.
- Dynamic image tables depend on the Vulkan device features. The title profile checks whether a light record contains a texture before fetching its descriptor. Existing pitch, mapping and format checks remain in place.

## Reference and validation

The reference is [Bachata S4 v0.2.8](https://github.com/JICA98/Bachata-S4/releases/tag/v0.2.8), including TheLastOfUsPartII_Resolution720.xml, the Mobile 720p preset and the behavior of ApplyLastOfUs2JobWorkerSleep and GetTableSharp. This is an independent adaptation to Daedalus. The release source revision 6196df92e was unavailable for a source comparison. Memory accounting follows the public [ARM64 core](https://github.com/zenithblue-oss/shadps4-arm64/tree/be6bc2e9c60799e071dd2fafa6216e8d80ec619c). Integer comparison dispatch extends the existing Daedalus translator.

Run `bash tests/tlou2/check.sh .` from the repository root on Linux with Python 3, GCC and C++20. The suite uses synthetic images, memory maps, flag combinations and a CPU model of shader comparisons. It cannot validate Android execution. Before distribution, check the actual imports, memory budget, applied group counts, first frame and lighting on device.
