# TLOU2 Android compatibility branch

Experimental ARM64/Bionic runtime based on GOW 2018 at 6121a584. The launcher uses the separate com.daedalus.tlou2 package. Device boot, frame output, GPU stability and fog rendering remain unverified. This branch contains no game files.

## Title profiles

The merged game directory determines the title and version. TLOU2 skips the GOW version check, WAD path, resolution writes and driver generation selection. The runtime prepares a separate linked image and graphics cache. It reads the requested flexible memory from the process parameters. The default Pro model is a working assumption. Set DAEDALUS_RETAIL_MEMORY=base for comparison.

- CUSA07820 01.09 uses Mobile 720p with a 30 FPS target. TLOU2_RESOLUTION=native opts out.
- CUSA07820, CUSA10249, CUSA13986 and CUSA14006 01.09 use the idle-worker sleep policy. TLOU2_JOB_SPIN=1 opts out.
- Each patch group requires every expected value in the decoded ELF and the linked image. A mismatch skips the entire affected group. Other revisions use neither patch group.
- Dynamic image tables depend on the Vulkan device features. The title profile checks whether a light record contains a texture before fetching its descriptor. Existing pitch, mapping and format checks remain in place.

## Reference and validation

The reference is [Bachata S4 v0.2.8](https://github.com/JICA98/Bachata-S4/releases/tag/v0.2.8), including TheLastOfUsPartII_Resolution720.xml, the Mobile 720p preset and the behavior of ApplyLastOfUs2JobWorkerSleep and GetTableSharp. This is an independent adaptation to Daedalus. The release source revision 6196df92e was unavailable for a source comparison. Memory accounting follows the public [ARM64 core](https://github.com/zenithblue-oss/shadps4-arm64/tree/be6bc2e9c60799e071dd2fafa6216e8d80ec619c). Integer comparison dispatch extends the existing Daedalus translator.

Run `bash tests/tlou2/check.sh .` from the repository root on Linux with Python 3, GCC and C++20. The suite uses synthetic images, memory maps, flag combinations and a CPU model of shader comparisons. It cannot validate Android execution. Before distribution, check the actual imports, memory budget, applied group counts, first frame and lighting on device.

## R2 GPU compatibility

The Bionic launcher selects DAEDALUS_TLOU2_GPU and fresh gpu-r2 and mesa-r2 caches for the TLOU2 profile. The reference APK is Bachata S4 v0.2.8 (SHA-256 484c11d66e236a62b2e88e9c6013bd4eaa50dcf1793ad62594aad9bfadab3b9f).

- The fog shader matches the upper hash word 0x68c5b04e. Before resource tracking, replace its scalar U32, scalar F32 and formatted F32 buffer reads with the full-range HTile encoding 0xfffc000f. The formatted vector has zeroes in the remaining lanes. HTile fills use the same encoding throughout this profile.
- The list guard matches the lower hash word 0x4418b57b. Skip that compute dispatch only with at least two user words and a captured word 16 above 128.
- Reject unsupported color and vertex formats. The Daedalus draw path also keeps a copy of the checked vertex descriptors through recording and uses the runtime fault handler for indirect descriptor loads. Rejected work can cause missing geometry or effects. Check those cases on device.

Run `bash tests/tlou2/check_gpu.sh` on Linux with GCC 14, the GPU dependencies and initialized submodules. Pass extra include paths as absolute -I arguments. Set FMT_SOURCE to the absolute path of fmt/src/format.cc to build fmt from source. The harness uses the real IR and vertex fetch code with both profile states. On Linux x86-64 it also tests an inaccessible descriptor page. It does not execute Vulkan or verify which shader variants the game submits.

## R3 depth metadata

Bachata's HandOverHtileMeta preserves HTile ownership during an alias swap. In Daedalus the TLOU2 profile transfers the live slice mask and ownership after a depth overlap copy or image expansion, before the old image is freed. The guest image address must match, the destination HTile address must match or be unset, and the source must still own the record. Rebinding to a different HTile address releases the previous owned record. The GPU suite tests the transfer using a robin map, including conflicting addresses, stale owners and partially cleared slices. Device validation still needs a scene that reuses depth memory.

## R5 and R6

R5 accounts for the loaded image against flexible memory before guest entry.
For CUSA07820 01.09 the linked modules occupy 77,447,168 bytes of the 206 MiB
request. The remaining 138,559,488 bytes avoid the unsigned startup underflow.

R6 selects Precise buffer readbacks (2) for the TLOU2 launcher. In the reference
0.2.8 ARM64 runtime, Core::Emulator::Run enables tlou2_uc4_paths for IsLastOfUs2
unless nd_uc4_off is set. IsUncharted4Engine then selects the precise override
unless uc4_readbacks_relaxed is set. GetReadbacksMode returns 2 for that override.
This is independent of linear image downloads. Daedalus handles a CPU read fault
through PageManager, Rasterizer::ReadMemory and BufferCache::ReadMemory. Confirm
GPU completion, stalls and first frame on a device. Audio3D and Vdecsw imports
remain unresolved and may stop execution if called.

The reference meta_write_run path also updates metadata clear state without
consuming the dispatch. R6 keeps that compute work for TLOU2 and visits every
written metadata target. The CPU harness checks both profile states, two
outputs, metadata reads and the existing XOR exclusion.

## R7 fiber startup

The R5 device log confirmed 63.86 MiB of code and global data and reached
CreateFiber line 455 after mapping all 100 stacks. The guest did not log
the exact return code. On CUSA07820 01.09 only, a fingerprinted FEX hook at
0x328a constructs the name and default options natively and calls the fiber
service directly. It resumes at the original result test at 0x32ea. No error
is forced to success. The hook only changes the in-memory guest mapping.
Check for bridge=active, successful creations 1, 36, 37 and 100, or a failure
code. The host test simulates the dispatcher and does not exercise FEX JIT.
