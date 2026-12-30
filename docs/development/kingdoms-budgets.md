# Kingdoms frame time and memory

## What the castle test measures

The test loads `castle.tnt` (8,704 × 8,704 pixels) and draws a 1,024 × 768 view starting at the 32-pixel square (12, 124). The view lies in 20 of the map's 524 ground sections, cut from ten JPEGs. Each section is 256 × 256 palette indices, 65,536 bytes. The test keeps them as a match does, within the terrain budget of a machine of 256 MiB.

Peak RSS covers startup, archive discovery, map loading and both passes. The test reads the lifetime high water mark with `getrusage` on Linux and macOS or the peak working set from `GetProcessMemoryInfo` on Windows. The initial peak is printed separately and never subtracted.

Cold time covers reading the ten pictures from the archives, decoding them and keeping the sections. The steady measurement times **only a second pass** over the same view. It must load nothing.

### Farm results

One Check run on 22 December 2026, Linux x86-64. Run the following with the Kingdoms installation configured.

```sh
oa-build -- oa-kingdoms-terrain-cache-castle oa-kingdoms-present-terrain-cache-test
oa-ctest -V -R 'kingdoms-(present-)?terrain-cache'
```

| | Cold µs | Steady pass µs | Peak RSS bytes | Kept bytes |
|---|---:|---:|---:|---:|
| Measured | 91,481 | 3 | 13,406,208 | 1,310,720 |
| Linux x86-64 Check limit | 350,000 | 5,000 | 41,943,040 | |

The limits are regression thresholds for the test process. Other builds use the Raspberry Pi 4 targets below, with the frame target as an upper bound on the steady pass alone. To exercise each failure independently, set one of `OA_CASTLE_DECODE_US`, `OA_CASTLE_LOOKUP_US` or `OA_CASTLE_PEAK_BYTES` to `1` in the environment of CTest on the test host. Unset it for the normal run.

## A 30-minute skirmish on castle.tnt

`native-kingdoms-castle-budget` runs the Kingdoms game on `castle.tnt` for 54,000 ticks (30 minutes at 30 ticks a second), seed 7. The check's preferences file sets `GameOptions\FavoriteUnitsPerPlayer` to 500, and only that check copies the value onto the match. A `--terrain` start otherwise keeps the standard pool: the skirmish screen is what applies the option in play. Before the ticks the check places one mobile unit from the installation on a grid until the local seat holds that limit.

Every tick pump uses the desktop output a snapshot match uses without the check, so each pump draws the software battle view. `slowest` is the slowest of those pumps whose terrain sections were already uploaded, in microseconds: simulation plus that one draw, not a percentile. That is the frame `frame_microseconds` names. A pump that decodes new sections is the cold view; the line's `cold` field is the slowest of those, checked against the cold-view budget (the smaller of 4,000,000 and 2,000,000 microseconds). While the camera script is delivering one arrow key per tick the pump advances one tick; after the script it advances the usual two. The script holds Right for 200 ticks and Left for the next 200, the same key events the campaign checks use, so the view crosses the map. For this check the ground keeps to the terrain budget of a machine of 256 MiB: 4 MiB, 64 sections, or 4,096 squares of 32 pixels. Sections the current view draws are not released. The process prints:

```text
Castle budget: peak <bytes> slowest <microseconds> units <live> cache <kept>/4096 evict <count> pool 500 cold <microseconds>
```

`peak` is the process peak working set in bytes. `cache` is the 32-pixel squares of ground still uploaded, over that budget. `evict` is sections released to stay inside it. `cold` is the slowest drawn pump that uploaded terrain. The commit is printed on the next line, `Castle budget commit:`, from the engine build stamp, and is not part of the pass line. The check fails when the peak exceeds the smaller of the Windows XP and Raspberry Pi 4 rows (268,435,456 and 402,653,184 bytes), when `slowest` exceeds their frame budget (33,333 microseconds), when `cold` exceeds their cold-view budget, when no section was evicted, or when the squares kept exceed 4,096. It also draws the frame at two ticks and requires those pictures to match a second run of the same seed, population and camera that uploaded the whole map. Set `OA_CASTLE_PEAK_BYTES` or `OA_CASTLE_FRAME_US` to `1` to fail that one ceiling.

On Linux x86-64 the check printed:

```text
Castle budget: peak 151322624 slowest 17055 units 408 cache 4096/4096 evict 48 pool 500 cold 55758
```

`slowest` is under 33,333 microseconds and `cold` is under 2,000,000. The pictures at the two sampled ticks matched the whole-map upload. The build before, whose cache kept 32 sections there, printed the same pictures on the same machine:

```text
Castle budget: peak 148463616 slowest 17425 units 408 cache 2048/2048 evict 168 pool 500 cold 92657
```

An earlier build with every section uploaded, same seed, 54,000 ticks and pool of 500, peaked at 178,937,856 bytes, about 34 MB more than with only the visible sections. Kingdoms' ceiling on Windows XP is 256 MiB (268,435,456 bytes), the period machine's whole memory.

## Opening a chapter from the menu

`native-kingdoms-campaign-memory` (Linux 64-bit builds without the sanitizers) opens the first chapter of the Book of Darien and a skirmish on Abnar's Terrace from the main menu, as a player does, plays 300 ticks of each and reads the memory each run takes. It fails when the game's private memory passes 108,764 KiB in the chapter or 103,800 KiB in the skirmish: the highest of 96 runs of each, 32 on each of three farm machines on 27 December 2026, plus 4 MiB. It also fails when the resident memory passes 256 MiB.

| Battle | Private memory, lowest and highest run | Ceiling | Resident memory, lowest and highest run |
|---|---:|---:|---:|
| Darien chapter 1 | 103,892 to 104,668 KiB | 108,764 KiB | 133,432 to 137,372 KiB |
| Abnar's Terrace | 99,176 to 99,704 KiB | 103,800 KiB | 129,840 to 133,836 KiB |

Private memory repeats to 28 KiB on one machine. A build with the graphics packs' shader compiler in it takes about 800 KiB more in the chapter and 500 KiB more in the skirmish than one without.

Until 27 December 2026 the ceilings were on the peak resident memory: 129,760 and 122,760 KiB from 19 December, 138,192 and 132,000 KiB from 23 December. That figure also counts the pages of the game's own file that are mapped, so it moves by 2 to 4 MiB between runs of one build, falls after a restart of the machine and rises with the size of the program. By 27 December the skirmish's ceiling lay inside that swing. Since 23 December the median skirmish had gained about 7,400 KiB of mapped pages and 2,300 KiB of private memory on one machine, the chapter 6,700 and 1,100 KiB. On the heap, the full models' table of polygon orders (576 KiB) was made at the start of the program and held for nothing by a battle that draws none: it is now made with the first order kept. The largest of what stays are the text fonts of Open Annihilation's own screens (about 350 KiB) and the app icon they show (256 KiB).

By 23 December the skirmish's median peak had grown by about 7,500 KiB on one machine, about 2,700 KiB of it private memory and most of the rest mapped pages of a larger program. On the heap, the relay's resend ring (519 KiB) and the menus' decoded button icons (512 KiB) were held through the battle for nothing: the ring is now made with the first record sent, and the icons go when a battle loads. What stays is the War Room's screens, made at the start of the program (about 430 KiB), the shared model texture index (364 KiB) and the full skirmish room's controls (about 350 KiB).

These are regression ceilings, far under the 256 MiB a Kingdoms battle may use on the period Windows XP machine; before the feature pictures were decoded on first use and the menu's clips and pictures were released, the chapter peaked at about 240,000 KiB and the skirmish at about 145,000 KiB on the same build.

## Eight seats at the highest unit limit

`native-kingdoms-unit-limit` plays eight seats of 1,500 units for 2,000 ticks from the battle room. On Linux 64-bit builds without the sanitizers it fails when the game's private memory passes 121,568 KiB: the highest of 96 runs, 32 on each of three farm machines on 24 December 2026, plus 4 MiB. It also fails when the resident memory passes 256 MiB.

| Memory | Lowest run | Highest run |
|---|---:|---:|
| Private | 117,188 KiB | 117,472 KiB |
| Resident, with the mapped pages of the program and its libraries | 142,272 KiB | 144,600 KiB |

Private memory repeats to 8 KiB on one machine and stays at its highest from the battle's start to the end of the run, so reading it every 10 ms does not miss it. Resident memory moves by about 2 MiB between runs of one build on one machine. Its earlier ceiling of 144,024 KiB came to lie inside that range as the program grew: from 22 to 24 December the median run gained about 2,500 KiB of private memory and about 5,600 KiB of mapped pages on one machine.

## Platform targets

The entries below are the table of machines. The frame goal is 30 frames per second. The castle check above is the Linux x86-64 run, with the terrain budget of a 256 MiB machine. A Raspberry Pi 4 run and an oldest-iPad run of that check are still owed. The Windows XP run is the same check in the period virtual machine (one core without SSE2, 256 MB); Kingdoms' battle peak ceiling there is the machine's 256 MiB, while Total Annihilation keeps its own Windows XP target. That case needs a Windows x86 engine package, which the farm does not build, so that run is still owed too.

| Platform | Battle peak | Whole steady frame | Cold view | Source and status |
|---|---:|---:|---:|---|
| macOS | 1,610,612,736 bytes | 33.333 ms | 500 ms | Target only, unmeasured |
| Windows 64-bit | 1,610,612,736 bytes | 33.333 ms | 500 ms | Target only, unmeasured |
| Windows ARM | 1,610,612,736 bytes | 33.333 ms | 500 ms | Target only, unmeasured |
| Linux 64-bit | 1,610,612,736 bytes | 33.333 ms | 500 ms | Target only, unmeasured |
| Steam Deck | 2,147,483,648 bytes | 33.333 ms | 500 ms | Target only, unmeasured |
| iOS | 536,870,912 bytes | 33.333 ms | 2,000 ms | Target only, unmeasured |
| iPadOS | 536,870,912 bytes | 33.333 ms | 2,000 ms | Target only, unmeasured |
| Windows 32-bit | 536,870,912 bytes | 33.333 ms | 2,000 ms | Target only, unmeasured |
| Raspberry Pi 4 | 402,653,184 bytes | 33.333 ms | 2,000 ms | Target only, unmeasured |
| Raspberry Pi 2 and Pi 3 | 201,326,592 bytes | 33.333 ms | 4,000 ms | Target only, unmeasured |
| Windows XP | 268,435,456 bytes | 33.333 ms | 4,000 ms | Target only, unmeasured |

## The terrain budget

One budget covers a map's terrain pictures in both games: `terrain_picture_budget`, 192 MiB (`src/present/gpu-world/include/oa/present/gpu_world/terrain_pictures.hpp`). Kingdoms reads its ground from files, so its sections take `terrain_budget` from the same header: that budget, or a sixty-fourth of the machine's memory where that is less.

| Memory | Budget | Sections of Kingdoms' ground |
|---:|---:|---:|
| 256 MiB | 4 MiB | 64 |
| 1 GiB | 16 MiB | 256 |
| 4 GiB | 64 MiB | 1,024 |
| 12 GiB and more | 192 MiB | 3,072 |

A map whose sections all fit is loaded whole as the match starts. `castle.tnt` has the most of the installed game's built-in maps: 524 sections, 32.75 MiB. A larger map loads its sections as the view reaches them.
