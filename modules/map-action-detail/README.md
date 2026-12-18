# Detailed patrols

`map-action-detail` depends on `map-action` and uses the same source models.
It renders twice as many pixels per axis from the supersampled geometry.
The upper three quarters of each texture mirror the base patrol sheet. The
last quarter contains the higher resolution cloth frames. Patrol markers
use the same normalized coordinates at either resolution, including the
Goomba chase in the rescue scene.

Build the plan normally. To refresh a private prepared cache, run
`python3 scenery/action/action.py` followed by
`python3 modules/map-action-detail/detail.py` from the project root with
the regular input paths and `NSMB_DUAL_OUT` configured. Then run
`python3 modules/map-action-detail/test_detail.py` and rebuild the plan.
The generator links the same C++ texture compressor as the layout tools.

The builder copies eight files to `romfs/Demo/Actor/W1.bin` through
`W8.bin`. Each file has a 16-byte little-endian TAC1 header containing
the magic number, region, byte count and payload CRC32, followed by a
256 × 256 ETC1A4 texture. Disk use is 524,416 bytes. The layout archives
retain the normal event textures and dimensions. World 9 has no patrols.

Map arrival may allocate one 64 KiB page in the system heap. Only the
selected picture materials reference that page. The pole, opening doors,
weather, player sheets and HUD keep their existing textures. If the file
is missing or damaged, the data cannot be read, or there is no suitable
contiguous allocation, the original map actions still draw. Once installed,
the page remains owned until `releaseMapTextures()` performs synchronized
cleanup. The course name handler never releases or replaces this buffer.

The test program checks the eight generated payloads and exercises the
runtime header with a host heap and file double. It covers truncated input,
invalid headers, a modified payload, allocation failure, physical address
discontinuity, missing files, wrong texture formats and duplicate cleanup.
