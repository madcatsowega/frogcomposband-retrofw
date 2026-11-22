# FrogComposband on RetroFW (RS-97 Plus)

Handheld-only port (no mouse/keyboard). SDL 1.2, mipsel-uclibc.

**OPK:** `~/Downloads/frogcomposband.opk`  
**Saves:** `~/.frogcomposband/` on device  

If UI prefs look wrong after upgrade, delete  
`/media/data/local/home/.frogcomposband/user/sdlinit.txt`

---

## Controls (v2.0 — Gamepad Native UI)

### Dungeon Command Mode

| Button | Role |
|--------|------|
| **D-pad** | **4-way walk** + **8-way chorded diagonals** (press two perpendicular directions together within 35ms, e.g. Up+Left = NW) |
| **A** | Confirm / Open stock command menu |
| **B** | Cancel / Escape |
| **Y** | **Gear Browser** (unified `Inventory \| Equipment \| Quiver \| Floor` with D-pad item highlight & context action popup) |
| **X** | **Quick Magic / Powers / Look** popup (`Cast`, `Racial/Class Power`, `Look`, `Target`, `8-Way Step Compass`, `Fire`, `Devices`, `Browse`, `Study`, `Pets`) |
| **Select** | **Quick Actions** menu (`Get`, `Auto-get`, `8-Way Step Compass`, `Rest`, `Wait`, `Open`, `Search`, `Stairs`, `Disarm`, `Tunnel`, `Map`) |
| **Start** | **System** menu (`Controls help`, `Character sheet`, `Quests`, `Messages`, `Knowledge`, `Options`, `Save`, `Quit`) |
| **L** | Toggle on-screen keyboard (for names / inscriptions / notes) |
| **R** | Toggle full paged command browser |

---

### In-Game Menus & Screens

#### 1. Gear / Inventory / Equipment / Floor (`Y` button or `i` / `e`)
- **D-pad Up / Down**: Move the yellow `>` highlight across items (auto-scrolls pages).
- **D-pad Left / Right**: Switch tabs (`Inventory` ↔ `Equipment` ↔ `Quiver` ↔ `Floor` ↔ Special packs).
- **A**:
  - In **Gear Browser (`Y` / `i` / `e`)**: Opens a **Context-Sensitive Item Action Menu** tailored to the highlighted item (`Quaff`, `Read`, `Wield/Wear`, `Take off`, `Activate`, `Use/Aim/Zap`, `Cast/Browse/Study`, `Fire`, `Throw`, `Pick up`, `Examine`, `Drop`, `Destroy`, `Inscribe`, `Uninscribe`).
  - In **verb prompts** (*"Quaff which potion?"*, *"Wield which item?"*, etc.): Immediately selects the highlighted item.
- **X**: Immediately **Examine / Inspect** the highlighted item inline.
- **Y**: Select **All (`*`)** when prompted (e.g. floor pickup / identify all).
- **B**: Close / Back.

#### 2. Spells, Prayers, Racial/Class Powers & Choice Menus (`X` → Cast / Power)
- **D-pad Up / Down** (and **Left / Right** on 2-column power lists): Move the `>` cursor across spells or powers.
- **Live Description Preview**: The bottom of the menu automatically displays the highlighted spell or ability's description and effect stats as you move the cursor.
- **A**: Cast / Use / Study the highlighted spell or ability.
- **X**: Toggle Browse mode.
- **B**: Cancel.

#### 3. Caves of Qud–Style 8-Way Aiming & Diagonal Step Compass
- **Automatic on `Direction?` prompts** (aiming wands/rods/spells/bows, opening doors, disarming traps, tunneling):
  - Shows a **3×3 8-Way Compass** (`NW N NE / W Tg E / SW S SE`) and moves the yellow map cursor across the 8 tiles around `@`.
  - **D-pad**: Move aim across all 8 directions (including diagonals: e.g. Up then Left aims `NW`).
  - **A**: Confirm aimed direction (or fire at current target when on center `Tg`).
  - **X / Y**: Open monster targeter (`*`).
  - **B**: Cancel.
- **On-Demand 8-Way Step Compass** (via `X` or `Select` → `8-Way Step Compass`):
  - **D-pad**: Highlight any of the 8 surrounding directions (or `Stay`).
  - **A**: Step/attack once in that direction and close.
  - **Y**: Step/attack in that direction and **keep the compass open** for repeated diagonal movement.
  - **B**: Close.

#### 4. Shops, Home & Museum
- **D-pad Up / Down**: Highlight store or home items (`>`).
- **D-pad Left / Right**: Change page.
- **A**: Open **Shop / Home Action Menu** (`Buy highlighted item`, `Take highlighted item`, `Examine highlighted item`, `Sell / Drop from pack`, `Inventory / Equipment`, `Reserve item`, `Shuffle stock`, `Buyout`, `Leave`).
- **Y**: Directly open **Sell / Drop from pack**.
- **X**: Directly **Examine** the highlighted store/home item.
- **Quantity Prompts**: **D-pad Up/Down** (`±1`), **Left/Right** (`±5`), **Y** (`Max`), **A** (`Confirm`), **B** (`Cancel`).

#### 5. Look / Target Mode (`l` or `*`)
- **D-pad**: Move between targets (or move free-look cursor).
- **A**: Lock target / confirm.
- **X**: Cycle to next interesting monster/grid (`+`).
- **Y**: Toggle between Snap-to-Monster mode and Free-Look tile cursor (`o` / `m`).
- **B**: Exit.

---

## Display

- 480×320, font **8×12 bold**
- No mouse cursor / desktop status bar  

## Build

```bash
source ~/retrofw-dev/env.sh
cd ~/frogcomposband
make -f Makefile.retrofw
```
