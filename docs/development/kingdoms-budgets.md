# Kingdoms frame time and memory

## What the castle test measures

The test loads `castle.tnt` (8,704 × 8,704 pixels) and requests a 1,024 × 768 view starting at graphic unit (12, 124). The cache decodes each of the ten JPEGs once for that request and keeps 768 units of 32 × 32 pixels as 16-bit samples. It evicts the least recently used units when full. Keeping the whole map as one 16-bit picture would cost 151,519,232 bytes.

Each cache size runs in a fresh process. Peak RSS covers startup, archive discovery, map loading, the cache allocation and both requests. The test reads the lifetime high water mark with `getrusage` on Linux and macOS or the peak working set from `GetProcessMemoryInfo` on Windows. The initial peak is printed separately and never subtracted. The slot reservation and 1,572,864 bytes of occupied samples describe the cache within that process. Do not add them to RSS. The unit, presentation and JPEG estimates in the output are planning figures only.

Cold time starts with compressed pictures already in memory and includes decoding and storing the units. The steady measurement times **only a second cache lookup pass** over the same window. It must reuse every unit without decoding.

### Farm results

Both rows come from one Check run on 14 December 2026, Linux x86-64, commit `3ee63e10c`. Run the following with the Kingdoms installation configured.

```sh
oa-build -- oa-kingdoms-terrain-cache-castle oa-kingdoms-present-terrain-cache-test
oa-ctest -V -R 'kingdoms-(present-)?terrain-cache'
```

| Slots | Cold µs | Steady lookup µs | Peak RSS bytes | Reserved slot bytes | Source |
|---:|---:|---:|---:|---:|---|
| 4,096 | 42,308 | 384 | 20,017,152 | 8,454,144 | Linux x86-64, castle-data |
| 16,384 | 89,380 | 256 | 45,383,680 | 33,816,576 | Linux x86-64, castle-large-data |

The Linux x86-64 Check limits allow about three to four times these cold times, extra scheduling time for the short lookup and about twice the observed peak. These are regression thresholds for the test process.

| Slots | Cold µs | Steady lookup µs | Peak RSS | Basis |
|---:|---:|---:|---:|---|
| 4,096 | 125,000 | 5,000 | 40 MiB | Linux x86-64 small run above |
| 16,384 | 350,000 | 5,000 | 90 MiB | Linux x86-64 large run above |

Other builds use the Raspberry Pi 4 and macOS targets below for the small and large configurations respectively, with the frame target as an upper bound on lookup alone. To exercise each failure independently, set one of `OA_CASTLE_DECODE_US`, `OA_CASTLE_LOOKUP_US` or `OA_CASTLE_PEAK_BYTES` to `1` in the environment of CTest on the test host. Unset it for the normal run.

## A 30-minute skirmish on castle.tnt

`native-kingdoms-castle-budget` runs the Kingdoms game on `castle.tnt` for 54,000 ticks (30 minutes at 30 ticks a second), seed 7. The check's preferences file sets `GameOptions\FavoriteUnitsPerPlayer` to 500, and only that check copies the value onto the match. A `--terrain` start otherwise keeps the standard pool: the skirmish screen is what applies the option in play. Before the ticks the check places one mobile unit from the installation on a grid until the local seat holds that limit.

Every tick pump uses the desktop output a snapshot match uses without the check, so each pump draws the software battle view. `slowest` is the slowest of those pumps whose terrain sections were already uploaded, in microseconds: simulation plus that one draw, not a percentile. That is the frame `frame_microseconds` names. A pump that decodes new sections is the cold view; the line's `cold` field is the slowest of those, checked against the cold-view budget (the smaller of 4,000,000 and 2,000,000 microseconds). While the camera script is delivering one arrow key per tick the pump advances one tick; after the script it advances the usual two. The script holds Right for 200 ticks and Left for the next 200, the same key events the campaign checks use, so the view crosses the map. For this check the cache row is forced to Windows XP's 2,048 graphic units. Sections the current desktop pass has already pinned are not released. The process prints:

```text
Castle budget: peak <bytes> slowest <microseconds> units <live> cache <resident>/2048 evict <count> pool 500 cold <microseconds>
```

`peak` is the process peak working set in bytes. `cache` is graphic units still uploaded, over the forced row. `evict` is sections released to stay inside that row. `cold` is the slowest drawn pump that uploaded terrain. The commit is printed on the next line, `Castle budget commit:`, from the engine build stamp, and is not part of the pass line. The check fails when the peak exceeds the smaller of the Windows XP and Raspberry Pi 4 rows (268,435,456 and 402,653,184 bytes), when `slowest` exceeds their frame budget (33,333 microseconds), when `cold` exceeds their cold-view budget, when no section was evicted, or when the resident units exceed 2,048. It also draws the frame at two ticks and requires those pictures to match a second run of the same seed, population and camera that uploaded the whole map. Set `OA_CASTLE_PEAK_BYTES` or `OA_CASTLE_FRAME_US` to `1` to fail that one ceiling.

On Linux x86-64 the check printed:

```text
Castle budget: peak 145154048 slowest 20859 units 481 cache 2048/2048 evict 168 pool 500 cold 94649
```

`slowest` is under 33,333 microseconds and `cold` is under 2,000,000. The pictures at the two sampled ticks matched the whole-map upload. Resident units stayed at 2,048, and 168 sections were released.

The same check with every section uploaded, same seed, 54,000 ticks, pool of 500 and the same drawing, peaked at 178,937,856 bytes. Its slowest cached pump was 20,920 microseconds. That was 11,165,696 bytes over the Windows XP row of the time, 167,772,160 bytes. Kingdoms' ceiling on Windows XP is now 256 MiB (268,435,456 bytes), the period machine's whole memory, which both peaks are under; keeping only the visible sections still saves about 34 MB.

A build from `kingdoms-support` (`3f190681d`) of the same seed and tick count draws each snapshot frame, keeps the standard pool of 150, and does not scroll. Its process peak was 168,656,896 bytes, over the Windows XP row of the time, with 58 live units. That run is not the same population.

## Opening a chapter from the menu

`native-kingdoms-campaign-memory` (Linux 64-bit builds without the sanitizers) opens the first chapter of the Book of Darien and a skirmish on Abnar's Terrace from the main menu, as a player does, plays 300 ticks of each and reads each run's peak resident memory. It fails when the chapter passes 129,760 KiB or the skirmish 122,760 KiB: the highest of five farm runs plus 8 MiB. These are regression ceilings, far under the 256 MiB a Kingdoms battle may use on the period Windows XP machine; before the feature pictures were decoded on first use and the menu's clips and pictures were released, the chapter peaked at about 240,000 KiB and the skirmish at about 145,000 KiB on the same build.

## Platform targets

The entries below are the terrain cache's budget table. The frame goal is 30 frames per second. The castle check above is the Linux x86-64 run, with the cache row forced to the Windows XP size. A Raspberry Pi 4 run and an oldest-iPad run of that check are still owed. The Windows XP run is the same check in the period virtual machine (one core without SSE2, 256 MB); Kingdoms' battle peak ceiling there is the machine's 256 MiB, while Total Annihilation keeps its own Windows XP target. That case needs a Windows x86 engine package, which the farm does not build, so that run is still owed too.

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
| Windows XP | 268,435,456 bytes | 33.333 ms | 4,000 ms | 2,048 units, at most 4,259,840 bytes | Target only, unmeasured |
