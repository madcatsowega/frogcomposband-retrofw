# FrogComposband+ (RetroFW 2.3+ / RS-97 Plus)

> **Status: Beta (`v3.0-beta`)** — Actively playable and hardware-verified on RS-97 Plus, with ongoing polish as bugs and QoL ideas come up in playtesting.

A native **SDL 2.30.11 + Vivante GC200** handheld makeover of **FrogComposband 7.1.salmiak** for the **RS-97 Plus** (Ingenic JZ4760B), featuring a **Dungeon Crawl Stone Soup (DCSS) `32×32` 2.5D tileset** across 12 automatic dungeon biomes, switchable **Adam Bolt `16×16`** and crisp **`8×12` Bold ASCII** modes, and a full suite of handheld QoL features while preserving all v2.0 gamepad-native menus (Unified Gear, Spells/Powers, Shops/Home/Museum, Quantity Stepper, Look/Target).

## Requirements

- **RS-97 Plus** (or compatible JZ4760B handheld) running **[RetroFW 2.3+](https://github.com/madcatsowega/retrofw-2.3-plus)** with SDL 2.30.11 / Vivante GC200 support.
- The `.opk` bundles the V-Sync-capable GC200 `libSDL2`, `libSDL2_image`, and `libSDL2_ttf` libraries and uses `-comp gzip` SquashFS compression.

## What's New in FrogComposband+ (`v3.0-beta`)

- **SDL 2.30.11 + Vivante GC200 Renderer**: Tear-free, VBlank-paced double-buffering (`SDL_RENDERER_PRESENTVSYNC` + `>= 18 ms` flip pacing) with zero full-display blips.
- **3 Live Switchable Views (`Start → View`) + 3 Zoom Levels (`Close` / `Medium` / `Wide`)**:
  - **DCSS `32×32` 2.5D (Default)**: 384 unique CC0 sprites packed into a single GC200-safe `1024×1024` sheet covering 188 terrain features, all 1,393 monsters, all 537 item kinds, all 74 playable races (including FrogComposband's monster races!), and **12 automatic dungeon biomes** (Town/Stone, Angband Slate, Castle Brick, Cavern/Mine, Volcanic/Hell, Crypt/Graveyard, Mossy Forest, Glacial Ice, Aquatic/R'lyeh, Marble/Heaven, Slime, and Golden Tomb).
  - **Adam Bolt `16×16`**: Hardware-blitted classic Angband tiles (`lib/xtra/graf/16x16.png` + `graf-new.prf`).
  - **Crisp `8×12` Bold ASCII**: Original full-screen `8x12xb.fon` terminal running tear-free on SDL2.
- **2.5D Atmosphere & Combat Feedback**: `1.28×` tall overlapping dragons/uniques/giants/balrogs, smooth radial warm amber torchlight + cool ambient fog, grounded drop shadows, Unique gold halos, monster status pips (`z`/`!`/`?`/`*`), injured monster HP bars, floating `-N`/`+N`/`KILL!` combat numbers, and 3-layer glowing spell bolts/orbs.
- **Clean Fantasy Multi-Character Title Screen**: Continue any saved hero, create `+ New Character` without overwriting old saves, or delete old saves (`X`).
- **Handheld QoL & Navigation**:
  - **Hold `L` + D-pad**: 45° diagonal movement (`Tap L` = On-Screen Keyboard).
  - **Hold `R` + D-pad**: Auto-Run (`Tap R` = 4-page Command Browser).
  - **Hold `R` + `A`**: Zero-oscillation BFS Auto-Explore (cardinal frontier + visited tracking + oscillation guard).
  - **Overhead Dungeon Map Tap-to-Travel** (`Select → Dungeon Map / Travel`).
  - **Smart Context `A` Button + Live HUD Pill**: Auto-detects Stairs, Shops, Floor Loot, Adjacent Enemies, Closed Doors, Traps, and Search.
  - **Visual `Hold Y` 4-Slot Quick-Action Wheel** (`Tap Y` = Unified Gear `Inventory | Equipment | Quiver | Floor`; `Hold Y + Select` to customize slots).
  - **Procedural SDL2 Retro SFX** (`Start → Sound SFX: On/Off`) using `SDL_QueueAudio`.
- **External SD Persistence**: Saves, scores, and `rfplus.cfg` live on `/media/RETROFW/.frogcomposband/` (with automatic one-time migration from `~/.frogcomposband`).

## Handheld Controls

| Input | Dungeon | Menus / Prompts |
|---|---|---|
| **D-pad** | Move (35 ms 8-way chord supported) | Move cursor |
| **Hold `L` + D-pad** | 45° Diagonal (`Up=NW`, `Right=NE`, `Down=SE`, `Left=SW`) | — |
| **Tap `L`** | On-Screen Keyboard | On-Screen Keyboard |
| **Hold `R` + D-pad** | Auto-Run / Sprint | — |
| **Hold `R` + `A`** | BFS Auto-Explore Level | — |
| **Tap `R`** | All Commands (4 pages) | All Commands |
| **`A`** | Smart Context Action (Stairs/Loot/Open/Disarm/Hit/Search) | Confirm / Yes / More |
| **`B`** | Cancel / Escape | Cancel / Back |
| **Tap `Y`** | Unified Gear Browser (`Inv / Equip / Quiver / Floor`) | All / Toggle (`*`) |
| **Hold `Y`** | 4-Slot Quick-Action Wheel (`D-pad` to trigger, `Select` to edit) | — |
| **`X`** | Magic / Powers / Look Menu | Examine / Browse (`?`) |
| **`Select`** | Explore & Hero Hub (Auto-Explore, Map Travel, Rest, Char Sheet) | Escape |
| **`Start`** | System & Display (View, Zoom, SFX, Help, Save, Save & Quit) | Enter |

## Building

```bash
source ~/retrofw-dev/env.sh
make -f Makefile.retrofw
# Output: dist/frogcomposband.opk (gzip-compressed SquashFS)
```

## Credits & Licenses

- **FrogComposband 7.1.salmiak** — GPL v2 / Angband License (based on PosChengband / Chengband / Hengband / ZAngband / Angband).
- **DCSS `32×32` Tileset** — **CC0 1.0 Public Domain** from [Dungeon Crawl Stone Soup (`crawl/crawl`)](https://github.com/crawl/crawl) / RLTiles (`lib/xtra/tiles/dcss/LICENSE-DCSS-CC0.txt`).
- **Adam Bolt `16×16` Tileset** — Bundled in FrogComposband (`lib/xtra/graf/16x16.png`).
- **RetroFW 2.3+ / RS-97 Plus Port & FrogComposband+ SDL2 Makeover** — Sean Baker (`madcatsowega`).
