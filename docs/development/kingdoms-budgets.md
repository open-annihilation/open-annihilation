# Kingdoms frame time and memory

## What the castle test measures

The test loads `castle.tnt` (8,704 × 8,704 pixels) and requests a 1,024 × 768 view starting at graphic unit (12, 124). The cache decodes each of the ten JPEGs once for that request and keeps 768 units of 32 × 32 pixels as 16-bit samples. It evicts the least recently used units when full. Keeping the whole map as one 16-bit picture would cost 151,519,232 bytes.

Each cache size runs in a fresh process. Peak RSS covers startup, archive discovery, map loading, the cache allocation and both requests. The test reads the lifetime high water mark with `getrusage` on Linux and macOS or the peak working set from `GetProcessMemoryInfo` on Windows. The initial peak is printed separately and never subtracted. The slot reservation and 1,572,864 bytes of occupied samples describe the cache within that process. Do not add them to RSS. The unit, presentation and JPEG estimates in the output are planning figures only.

Cold time starts with compressed pictures already in memory and includes decoding and storing the units. The steady measurement times **only a second cache lookup pass** over the same window. It must reuse every unit without decoding.

### Farm results

Both rows come from one Check run on 14 December 2026 (Brisbane), Linux x86-64, AWS farm-2, c8i.16xlarge, Intel Xeon 6975P-C, commit `3ee63e10c`. Run the following with the Kingdoms installation configured.

```sh
oa-build -- oa-kingdoms-terrain-cache-castle oa-kingdoms-present-terrain-cache-test
oa-ctest -V -R 'kingdoms-(present-)?terrain-cache'
```

| Slots | Cold µs | Steady lookup µs | Peak RSS bytes | Reserved slot bytes | Source |
|---:|---:|---:|---:|---:|---|
| 4,096 | 42,308 | 384 | 20,017,152 | 8,454,144 | farm-2, castle-data |
| 16,384 | 89,380 | 256 | 45,383,680 | 33,816,576 | farm-2, castle-large-data |

The Linux x86-64 Check limits allow about three to four times these cold times, extra scheduling time for the short lookup and about twice the observed peak. These are regression thresholds for the test process.

| Slots | Cold µs | Steady lookup µs | Peak RSS | Basis |
|---:|---:|---:|---:|---|
| 4,096 | 125,000 | 5,000 | 40 MiB | farm-2 small run above |
| 16,384 | 350,000 | 5,000 | 90 MiB | farm-2 large run above |

Other builds use the Raspberry Pi 4 and macOS targets below for the small and large configurations respectively, with the frame target as an upper bound on lookup alone. To exercise each failure independently, set one of `OA_CASTLE_DECODE_US`, `OA_CASTLE_LOOKUP_US` or `OA_CASTLE_PEAK_BYTES` to `1` in the environment of CTest on the test host. Unset it for the normal run.

## Platform targets

All entries below are design targets from the terrain cache's `kBudgets` table. The frame goal is 30 frames per second. No platform has a measured 500-unit battle here. Whole-frame time and game peak RSS need a playable Kingdoms skirmish, which the engine does not have yet. Run with 500 units total on `castle.tnt`, time complete frames including simulation and drawing, and read the game process peak after loading and during play. The separate estimate for eight seats of 500 slots each does not describe that scenario.

No Raspberry Pi ran the test. A Pi 4 measurement needs a native build and the installed data on a Pi 4, followed by a skirmish played on the Pi 4 at normal speed. The large farm cache likewise gives no macOS measurement.

| Platform | Battle peak | Whole steady frame | Cold view | Terrain cache | Source and status |
|---|---:|---:|---:|---:|---|
| macOS | 1,610,612,736 bytes | 33.333 ms | 500 ms | 16,384 units, at most 34,078,720 bytes | Target only, unmeasured |
| Windows 64-bit | 1,610,612,736 bytes | 33.333 ms | 500 ms | 16,384 units, at most 34,078,720 bytes | Target only, unmeasured |
| Windows ARM | 1,610,612,736 bytes | 33.333 ms | 500 ms | 16,384 units, at most 34,078,720 bytes | Target only, unmeasured |
| Linux 64-bit | 1,610,612,736 bytes | 33.333 ms | 500 ms | 16,384 units, at most 34,078,720 bytes | Target only, unmeasured |
| Steam Deck | 2,147,483,648 bytes | 33.333 ms | 500 ms | 16,384 units, at most 34,078,720 bytes | Target only, unmeasured |
| iOS | 536,870,912 bytes | 33.333 ms | 2,000 ms | 8,192 units, at most 17,039,360 bytes | Target only, unmeasured |
| iPadOS | 536,870,912 bytes | 33.333 ms | 2,000 ms | 8,192 units, at most 17,039,360 bytes | Target only, unmeasured |
| Windows 32-bit | 536,870,912 bytes | 33.333 ms | 2,000 ms | 4,096 units, at most 8,519,680 bytes | Target only, unmeasured |
| Raspberry Pi 4 | 402,653,184 bytes | 33.333 ms | 2,000 ms | 4,096 units, at most 8,519,680 bytes | Target only, unmeasured |
| Raspberry Pi 2 and Pi 3 | 201,326,592 bytes | 33.333 ms | 4,000 ms | 2,048 units, at most 4,259,840 bytes | Target only, unmeasured |
| Windows XP | 167,772,160 bytes | 33.333 ms | 4,000 ms | 2,048 units, at most 4,259,840 bytes | Target only, unmeasured |
