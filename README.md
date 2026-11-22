# FrogComposband for RetroFW (RS-97 Plus)

> [!WARNING]
> **Early Development / Pre-Release Port**: This is an active early-dev handheld port. There may be bugs, untested edge cases, or secondary screens/prompts that haven't been fully adapted to gamepad UI yet. If you ever run into an unmapped prompt or key, press **L** at any time to toggle the built-in **on-screen keyboard** as a fallback, or **R** for the full command browser.

A gamepad-native handheld port of **FrogComposband 7.1.salmiak** for the **RS-97 Plus** and other **RetroFW 2.3** (`mipsel-uclibc`, SDL 1.2) devices—redesigned so you can play a full traditional roguelike comfortably without a keyboard or mouse.

---

## Highlights (v2.0 — Gamepad Native UI)

- **Unified Gear Browser + Context-Sensitive Item Action Popup**: Press **Y** to browse `Inventory | Equipment | Quiver | Floor` (plus race/class bonus packs) with a D-pad cursor. Press **A** on any item to pop up only the valid actions for that item (`Quaff`, `Read`, `Wield/Wear`, `Take off`, `Activate`, `Use/Aim/Zap`, `Cast/Browse/Study`, `Fire`, `Throw`, `Pick up`, `Examine`, `Drop`, `Destroy`, `Inscribe`) and run it immediately without re-selecting the item.
- **Gamepad Spells, Prayers, Racial/Class Powers & Slot Menus**: D-pad `>` cursor navigation (including 2-column Left/Right navigation on long power lists) with **live description previews** as you highlight spells and abilities.
- **Caves of Qud–Style 8-Way Movement & Aiming**:
  - **35ms D-Pad Chord Window** for fast diagonal movement (`Up+Left`, `Up+Right`, `Down+Left`, `Down+Right`).
  - **Automatic 3×3 8-Way Compass & Map Reticle** on all `Direction?` prompts (wands, rods, bows, spells, doors, traps, tunneling).
  - **On-Demand 8-Way Step Compass** for guaranteed diagonal steps/attacks (with a pinned mode to keep stepping diagonally).
- **Gamepad-Native Shops, Home, Museum & Quantity Prompts**: Highlight store/home items with D-pad, press **A** for a Shop/Home action menu (`Buy`, `Examine`, `Sell`, `Reserve`, `Shuffle`, `Buyout`), and adjust stack quantities with D-pad (`±1` / `±5` / `Max`)—plus **A = Yes / B = No** on confirmations.
- **Streamlined Target / Look Mode**: One-button target cycling (**X**), Snap-to-Monster vs. Free-Look toggle (**Y**), and **A** to confirm.
- **480×320 Fullscreen Layout**: Crisp **8×12 bold** font (`8x12xb.fon`), no desktop chrome or mouse bar.

---

## Installation (RetroFW 2.3 / RS-97 Plus)

1. Download `frogcomposband.opk` from the [Releases](https://github.com/madcatsowega/frogcomposband-retrofw/releases) page.
2. Copy `frogcomposband.opk` to your SD card's `apps/` folder (e.g. `/media/data/apps/`).
3. Launch **FrogComposband** from the **Games** section in GMenuNX / RetroFW.

- **Saves & user data** are stored on the device in `~/.frogcomposband/` (`/media/data/local/home/.frogcomposband/`).
- If upgrading from an older desktop/SDL install and layout looks off, delete `/media/data/local/home/.frogcomposband/user/sdlinit.txt`.

---

## Controls

### Dungeon Command Mode

| Button | Role |
|--------|------|
| **D-pad** | **4-way walk** + **8-way chorded diagonals** (press two perpendicular directions together within 35ms, e.g. Up+Left = NW) |
| **A** | Confirm / Open stock command menu |
| **B** | Cancel / Escape |
| **Y** | **Gear Browser** (`Inventory \| Equipment \| Quiver \| Floor` + context item action popup) |
| **X** | **Quick Magic / Powers / Look** menu (`Cast`, `Racial/Class Power`, `Look`, `Target`, `8-Way Compass`, `Fire`, `Devices`, `Browse`, `Study`, `Pets`) |
| **Select** | **Quick Actions** menu (`Get`, `Auto-get`, `8-Way Compass`, `Rest`, `Wait`, `Open`, `Search`, `Stairs`, `Disarm`, `Tunnel`, `Map`) |
| **Start** | **System** menu (`Controls help`, `Character sheet`, `Quests`, `Messages`, `Knowledge`, `Options`, `Save`, `Quit`) |
| **L** | Toggle on-screen keyboard (for custom names, inscriptions, notes) |
| **R** | Toggle full paged command browser |

### In-Game Menus

- **Gear / Item Prompts (`Y` / `i` / `e` / item verbs)**:
  - **D-pad Up/Down**: Move `>` highlight (auto-scrolls pages)
  - **D-pad Left/Right**: Switch tabs (`Inventory` ↔ `Equipment` ↔ `Quiver` ↔ `Floor`)
  - **A**: Open item action menu (in Gear) or select highlighted item (in verb prompts)
  - **X**: Examine highlighted item inline
  - **Y**: Select All (`*`) when supported (e.g. floor pickup / mass identify)
  - **B**: Back / Close
- **Spells, Prayers & Powers**:
  - **D-pad**: Move `>` cursor (bottom panel live-previews description & info)
  - **A**: Cast / Use / Study | **X**: Toggle Browse mode | **B**: Cancel
- **8-Way Aiming & Diagonal Compass**:
  - **D-pad**: Move reticle across all 8 surrounding tiles around `@`
  - **A**: Confirm direction (or fire at current target on center `Tg`)
  - **X / Y**: Open monster targeter (`*`) — or in Step Compass, **Y** steps & keeps compass open
  - **B**: Cancel
- **Shops, Home & Museum**:
  - **D-pad Up/Down**: Highlight item | **Left/Right**: Change page
  - **A**: Shop/Home action popup (`Buy`, `Take`, `Examine`, `Sell/Drop`, `Reserve`, `Shuffle`, `Buyout`)
  - **Y**: Sell / Drop from pack | **X**: Examine highlighted item | **B**: Exit
  - **Quantity Prompts**: **Up/Down** (`±1`), **Left/Right** (`±5`), **Y** (`Max`), **A** (`OK`), **B** (`Cancel`)
- **Look / Target Mode (`l` / `*`)**:
  - **D-pad**: Move between targets / free-look cursor | **A**: Lock target | **X**: Next target | **Y**: Toggle Snap / Free-Look | **B**: Exit

---

## Building from Source

Requires the RetroFW 2.3 `mipsel-linux` (`uclibc`) cross-compilation SDK with SDL 1.2 (`SDL`, `SDL_ttf`, `SDL_image`) and `mksquashfs`.

```bash
source ~/retrofw-dev/env.sh
make -f Makefile.retrofw configure   # first time only
make -f Makefile.retrofw             # compiles, strips, and packages dist/frogcomposband.opk
```

See [Makefile.retrofw](Makefile.retrofw) and [README.RETROFW.md](README.RETROFW.md) for details.

---

## Credits & License

- **Upstream Game**: [FrogComposband](https://github.com/sulkasormi/frogcomposband) (7.1.salmiak), derived from PosChengband / Chengband / Hengband / Zangband / Angband. See [readme.txt](readme.txt) for upstream documentation and disclaimers.
- **License**: Distributed under the Angband / GNU GPL v2 license terms inherited from upstream FrogComposband.
