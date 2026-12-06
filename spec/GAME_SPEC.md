# Vertical STG: Game Spec (v0.2)

Translated and structured from the original Chinese draft. **Numbers live in `spec/data/*.csv`; this file explains the rules.** Items tagged **[A#]** are assumptions that were not in the draft (list at the bottom). Change an assumption by editing the CSV and the note, not by changing code.

## Changes

- **v1.4 (2026-12-06, machine-gun boss):** more aimed lines that cross: 5 muzzles across the boss, 50 m apart (new `BossGridMuzzles`; `BossGridSpacing_m` 50), each fire the 5 deg aimed pair (`BossGridLines` is now rows per muzzle), so 10 lines converge on the player and cross as they close in.
- **v1.3 (2026-12-06, machine-gun boss):** the first phase (boss grid) becomes **aimed rows**: 2 rows of long bullets from the nose, aimed at the player, 5 deg apart (2.5 deg either side of the aim), a dash every 0.25 s each (`BossGridLines` 2, `BossGridSpacing_m` 0, `BossGridAngle_deg` 5 is now the angle between rows). The screen grid is unchanged.
- **v1.2 (2026-12-06, machine-gun boss):** alternates 10 s of the boss grid (7 lines each way from across the boss, 35 m apart, 30 deg either side of its facing, crossing just under it) with 14 s of the v1.1 screen grid, no pause between (section 6). The screen-grid columns are renamed `ScreenGrid*`; new `BossGrid*` and phase columns. Peak about 940 live bullets just after a switch (+0.2 ms game thread versus wave 9).
- **v1.1 (2026-12-05, machine-gun boss):** the long-bullet rows are replaced by a crossfire grid over the whole screen from side cannons just outside the view: lines 80 m apart, 30 deg either side of straight down, a dash every 0.25 s [A24] (`GridSpacing_m`, `GridAngle_deg`, `GridInterval_s` replace `Rows`, `RowSpacing_m`, `CrossAngle_deg`, `RowFireInterval_s`). The v0.8 larger gaps between long bullets are reversed: the dashes are 50 m apart so the lines read as a grid.
- **v1.0 (2026-12-05, audio):** sound effects for shooting, player hit, enemy explosion, orb and trophy pickup and the bomb; space background music and a tense boss track (section 8).
- **v0.9 (2026-12-05, enemies):** enemies cannot be hit until they reach their seat and start firing [A26]: player bullets pass through entering enemies (no orb), and the laser and bomb skip them.
- **v0.8 (2026-12-05, bosses):** shotgun boss: each aimed shot is a spread of 3 long bullets 10 deg apart (middle one at the player), every 1.5 s (was 1 bullet every 3 s); `AimedLongCount`, `AimedLongSpread_deg`. Machine-gun boss: long bullets never stop; the rows fire in a ripple, one left/right row pair every 0.3 s (`RowFireInterval_s`, replaces `VolleyInterval_s`), so each row repeats every 1.5 s (was all rows every 1 s) and bullets in a row are about 300 m apart (were 200 m); rows 25 m apart (were 15 m).
- **v0.7 (2026-12-05, balance and input):** keyboard fire **N** and laser charge **M** (the mouse buttons still work); the mouse-movement toggle moves from M to **T** [A1]; XP needed per level x3 (600 / 1500 / 3000 / 6000 / 12000, total 57300, was 19100); player fire rate /3 (5 shots/s, was 15); the ship grows by 0.25 of its form-1 size each time it changes form (x1, 1.25, 1.5, 1.75, 2; `ShipScale` in `player_levels.csv`): hull mesh, hull circle and muzzles scale, the core stays 5 m; giant (laser) enemy HP x3 (base 360, +4200 per boss defeat; were 120 / +1400).
- **v0.6 (2026-11-19, balance):** "pink orb" is now the **yellow orb** and drops when the core is within the pickup magnet range (150 m, was 20 m) of the enemy hull edge [A3, A25]; enemy bullet damage x2 (10, was 5) and its growth per boss defeat x4 (+20, was +5); normal-enemy HP growth per boss defeat x7 more (small +350, medium +700, large +1050, giant +1400); boss HP x9 (16200, was 1800; still no growth per defeat [A11]); XP needed per level x2 (total 19100, was 9550).
- **v0.5 (2026-11-19, balance):** player fire rate x3 (15 shots/s, was 5); enemy bullet speeds /2.5 (round 50, long 200 m/s; were 125/500); normal-enemy HP growth per boss defeat x10 (small +50, medium +100, large +150, giant +200; were 5/10/15/20); player laser tick damage x2.5 (5 at level 1, +2.5 per level; was 2, +1); new pickup magnet: orbs and trophies within 150 m fly to the ship [A25]. Numbers live in `world_config.csv`, `bullets.csv`, `enemies.csv` and `player_levels.csv` (via `tools/gen_player_levels.py`).
- **v0.4 (2026-11-19):** tilted camera (section 2: `CameraProjection`, `CameraPitchDeg`, `CameraFovDeg`, `ViewEdgeMargin`); spawn and cull follow the camera view; bullets are low-poly spheres and capsules at their collision size, lasers are round beams.
- **v0.3 (2026-11-18):** scrolling background built (section 7, `Bg*` keys in `world_config.csv`); mouse movement mode and pause added (A1).
- **v0.2 (2026-11-18, playtest):** normal enemy sizes x1.5 (small 45, medium 75, large 120, giant 195 m; were 30/50/80/130); enemy bullet speeds /4 (round 125, long 500 m/s; were 500/2000). Bosses unchanged (220 m). Numbers live in `enemies.csv` and `bullets.csv`.

## 1. Units, axes, scale

- 1 spec-meter = 100 Unreal units. 1 Blender unit = 1 m.
- Play plane is Unreal Z = 0. **+X = up the screen ("forward"), +Y = right ("lateral").** Camera looks straight down.
- Origin = center of the battlefield. All gameplay numbers below use meters and seconds.

## 2. Screen and camera

- Full screen is landscape 16:9. The battle window is centered, aspect **8:9** (960x1080 at 1080p, half the screen width). It shows **800 m x 900 m**.
- Left HUD strip, top to bottom: HP bar, laser charge bar, bomb cooldown bar.
- Right HUD strip, top to bottom: score, XP and level, trophy level.
- The battlefield is **1200 m wide**, wider than the window. The camera follows the player sideways (`CameraFollowRatio`, clamp +/-200 m). There is no vertical scroll; the background scrolls instead.
- **Camera** (`CameraProjection` 1 perspective / 0 orthographic, `CameraPitchDeg`, `CameraFovDeg`; model in `Source/stg/Core/StgCamera.h`). The camera looks forward (up the screen) and down at `CameraPitchDeg` (-90 = straight down); `CameraFovDeg` is the vertical field of view of the 8:9 window (perspective only). Its height and position are computed, not stored: the window's bottom edge always shows the play plane at forward -450 m, 800 m wide, exactly like the straight-down view; tilting shows more of the field further up (perspective: wider toward the top). At -90 both projections show the original 800 x 900 m window.
- **Derived from the view** (gameplay rules unchanged): enemies spawn straight above their seat at `max(EnemySpawnForward, view top + their radius + ViewEdgeMargin)`, so they never pop in on screen; with a tilted camera they spawn further up and need longer to reach their seat. Bullets are culled outside a box that covers the whole view at every camera follow position plus `ViewEdgeMargin` and the longest bullet, never tighter than `CullForward` / `CullLateral`. The player laser reaches the top of that box. Pickups still leave at the window's bottom edge (forward -450 m), which does not move. The background sizes its star plane and chunk ring from the view at each layer's depth.
- Player movement limit: +/-560 m lateral, +/-410 m forward from the window center.

## 3. Player

### Core and damage
- The ship has a **blinking core at its center**. The blink is visual only; the core is always hittable. **Only a hit on the core damages the player** (radius 5 m). The rest of the ship (hull, 18 m radius in form 1) takes no damage from bullets or lasers.
- **Ship size by form (v0.7):** each form change (every 3 levels) adds 0.25 of the form-1 size: `ShipScale` 1, 1.25, 1.5, 1.75, 2 for forms 1-5. The hull mesh (seen from above), the hull circle (18 m x `ShipScale`, so 36 m in form 5) and the muzzle positions scale; the core keeps its 5 m radius and look. Lane spacing, pickup radius and move limits do not change.
- Hull vs enemy hull: they block each other, no damage, the player is knocked back slightly [A4].
- A bullet hit on the core: damage per `BulletDamage`, trophy level -1 (minimum 1), then 1 s invulnerability [A4]. Laser: damage ticks continue; trophy level -1 once each time a laser beam hits the core after missing it, not per tick [A4].
- HP 0 -> game-over screen with score and a Retry button.

### Leveling (`player_levels.csv`)
- 15 levels. 5 ship forms; the form changes every 3 levels (levels 1-3 form 1, 4-6 form 2, ...); the ship grows with each form (see Core and damage).
- Per level: max HP +50 (start 100) [A5: also heals 50], bullet damage +1, laser tick damage +2.5 (5 at level 1; x2.5 in v0.5), laser width +1 m, bomb damage +10, bomb cooldown -5 s.
- XP to next level: 600 (levels 1-3), 1500 (4-6), 3000 (7-9), 6000 (10-12), 12000 (13-14) (x2 in v0.6, x3 more in v0.7). Level 15 is the maximum. Total XP 1 -> 15 is 57300.

### Machine gun (left mouse or N, hold)
- Blue bullets, 5 shots per second at every level (5 in the draft; x3 in v0.5, /3 in v0.7), damage = player level, 1500 m/s [A2], lanes 10 m apart [A3].
- Lanes by level: 1: 1 vertical. 3: 2. 6: 4. 9: 4 vertical plus 2 at +15 deg and 2 at -15 deg. 12: 6 vertical plus 3 per side. 15: 6 vertical plus 6 per side.

### Laser (right mouse or M, hold to charge, release to fire)
- Charge up to 3 s. On release the beam extends forward at 1000 m/s and **fires for as long as it was charged**. At full charge it fires automatically.
- Cannot charge while firing. Cannot fire machine gun and laser together.
- Damage: 2 per 0.2 s tick at level 1, +1 per level. Width 5 m at level 1, +1 m per level.
- The beam destroys enemy bullets (not enemy lasers). It pierces enemies.
- The laser charge bar fills while charging.

### Bomb (Space)
- A large red ring appears at the window center (450 m radius). It clears all bullets in range and deals damage to all enemies in range (40 +10 per level). It does not remove giant-enemy lasers [A13].
- Cooldown 120 s at level 1, -5 s per level. The bomb cooldown bar fills; at 100% Space fires it. The bomb is ready at run start [A13].

### Input [A1]
- Move: WASD or arrow keys. Fire: left mouse or N. Charge laser: right mouse or M. Bomb: Space. Mouse movement on/off: T. Pause: P.

## 4. Pickups, XP, trophies

- Every player bullet hit on an enemy drops a **blue orb** (+1 XP).
- If the player core is within the **pickup magnet range (150 m) of the enemy hull edge** [A3, A25] when it hits, a **yellow orb** drops instead (+1 XP and +1 HP).
- Orbs and trophies fall straight down at 120 m/s [A7]. Within `PickupMagnetRadius` (150 m) of the ship they fly straight to it at `PickupMagnetSpeed` (600 m/s) instead [A25]. The player picks them up when they come within `PlayerPickupRadius` (20 m) of the hull center [A3].
- **Trophy level** (1-6, start 1) multiplies XP and HP from orbs. Example: level 3, one yellow orb = 3 XP and 3 HP.
- Medium, large and giant enemies have a 20% chance to drop a trophy. **By default this rolls once when the enemy is killed** [A6]. The draft says "on hit"; set `TrophyDropOnHit=1` to get that behavior, but expect trophies on almost every shot.
- Picking up a trophy: trophy level +1. Trophy form (5 art variants) matches the player's trophy level when it dropped (level 6 uses form 5).
- A dropped trophy that leaves the bottom of the window uncollected: trophy level -1. A core hit: trophy level -1. Minimum 1.
- Boss kill: drops 6 trophies directly.

## 5. Enemies (`enemies.csv`, `waves.csv`)

- Waves 1-9 spawn the mix in `waves.csv`; wave 10 is the boss. Next wave starts 2 s after the previous is cleared [A8]. After the boss, the waves repeat from 1 with the **boss-defeat counter +1** [A12].
- Enemies enter from the top, move to a random seat in the seating zone (lateral +/-400 m, forward +100 to +380 m), never overlapping (20 m gap), then **hold position**.
- **While entering, an enemy cannot be hit** [A26]: it takes no damage from player bullets, the laser or the bomb until it is seated (the same moment it starts firing, A18). Player bullets pass through it without dropping orbs. Its hull still blocks the player.
- They start facing forward and slowly turn to face the player. Smaller turns faster [A9]. The giant can turn while charging, not while firing.
- Enemies deal no collision damage. They have collision volume (circle of size/2) [A16].
- Bullets: round (50 m/s, 8 m) and long (200 m/s, 30 x 5 m), damage 10 (x2 in v0.6), red. (Speeds were 500 / 2000 in the draft; reduced 4x after playtest and 2.5x more in v0.5, see Changes.)

| Type | Size | HP | Fire |
|---|---|---|---|
| Small | 45 m | 10 | 1 vertical long lane every 2 s |
| Medium | 75 m | 40 | 3 vertical round lanes every 1 s |
| Large | 120 m | 80 | 4 round lanes from the center every 0.5 s, plus 1 long lane on each side every 1 s |
| Giant | 195 m | 360 (x3 in v0.7) | Laser only: 3 s charge (white translucent warning beam, same width and shape), 6 s fire, 10 s cooldown, then repeat. Width 15 m, 2 damage per 0.2 s. Cannot be shot down; disappears if the giant dies |

### Scaling per boss defeat (no cap)
- Round and long bullet intervals: -0.1 s each defeat. Floors: small 0.5 s, medium and large 0.1 s.
- Bullet damage +20 (x4 in v0.6). Laser tick damage +2. Laser cooldown -2 s (minimum 2 s).
- HP: small +350, medium +700, large +1050, giant +4200 (x10 in v0.5, x7 more in v0.6; giant x3 more in v0.7). Bosses do not grow [A11].

## 6. Bosses (`bosses.csv`)

- Two bosses, **alternating**; the first one is random. 16200 HP each (x9 in v0.6), 220 m wide, turn very slowly (5 deg/s) [A9], drop 6 trophies. Bullet damage and speed match normal enemies.
- **Shotgun boss:** non-stop fan of 12 round-bullet lanes over 120 deg, one volley per second. Every 1.5 s, an aimed shot of 3 long bullets 10 deg apart, the middle one aimed at the player (v0.8; was 1 bullet every 3 s). Each defeat of this boss: aimed-shot interval -0.2 s. Other rates unchanged.
- **Machine-gun boss:** alternates two long-bullet patterns with no pause (v1.2): **10 s aimed rows** (v1.3; was the boss grid), then **14 s screen grid**, repeating from the moment it settles (`BossGridPhase_s`, `ScreenGridPhase_s`). The old pattern's bullets keep flying after a switch, so long bullets never stop; the screen grid filling in from the top is its warning.
  - **Aimed rows** (v1.3, v1.4): 5 muzzles across the boss, 50 m apart (`BossGridMuzzles`, `BossGridSpacing_m`), each firing 2 rows of long bullets (`BossGridLines`), 5 deg apart and centered on the player's core (`BossGridAngle_deg` is the angle between neighbouring rows), each row firing every 0.25 s (`BossGridInterval_s`). Every muzzle aims at the core, so the 10 lines converge and cross into a lattice as they close in on the player. Every shot is re-aimed, so the rows track the player; standing still leaves the core inside every pair.
  - **Screen grid** (v1.1): side cannons just outside the view fire two families of parallel lines, 30 deg either side of straight down (`ScreenGridAngle_deg`), 80 m apart (`ScreenGridSpacing_m`; 69 m measured square to the lines); each cannon fires every 0.25 s (`ScreenGridInterval_s`), so each line is a row of dashes 50 m apart with 20 m gaps. The families cross into a diamond grid over the whole screen that drifts down [A24].
  - Every 1 s, one round bullet straight ahead from a random lateral position along the boss [A14], in both phases. Each defeat of this boss: that round-bullet interval -0.2 s. Other rates unchanged.
- Boss HP does not grow per defeat [A11]. Interval floors 0.5 s [A11].

## 7. Background (visual only)

Built from the user's sheets in `art/refs/bg_*.jpg`; all numbers are `Bg*` keys in `world_config.csv`. Nothing in gameplay reads it, and it has no collision.

- **Two layers below the play plane.** Stars at `BgStarDepth` (-50 m); stations at about -30 m (connectors `BgConnectorDepth` under platforms `BgPlatformDepth` under decorations `BgDecorDepth`). Ships, bullets, orbs and trophies always draw on top.
- **Star field.** One fixed plane, `BgChunkWidth` wide, whose texture (a seamless 2048 px tile rebuilt from the photo without its bright cluster) repeats every `BgStarTileSize` and scrolls down at `BgStarSpeed` (20 m/s).
- **Station layer.** A ring of chunks, each `BgChunkLength` (900 m, the window height) tall and `BgChunkWidth` (1500 m) wide, so the window is covered with the camera at +/-200 m. Chunks scroll down at `BgStationSpeed` (45 m/s); a chunk that has left the window is refilled with the next chunk index and moved to the top. Chunk k's content is a pure function of (`BgSeed`, k): the same seed always gives the same layout.
- **Layout of a chunk.** Three lanes at `BgLaneLateral1..3` (-400, 0, +400 m). Platforms walk up each lane with a gap of `BgLaneGapMin..Max`; the lane line always crosses deck on a platform's top and bottom edge. Consecutive platforms are joined by straight connectors laid along the lane, ends tucked `BgConnectorTuckMin..Max` under the platform edges; pieces are never stretched (long gaps get several evenly overlapping segments). The last link of each lane reaches into the next chunk's first platform, so lanes run on across chunk seams. Up to `BgBridgesPerLanePair` bridges join neighbouring lanes per chunk where two platforms line up, from deck edge to deck edge; a bridge of 3+ segments gets a junction piece in the middle with chance `BgJunctionChance`. Each platform gets `BgDecorMin..Max` (3-8) decorations on walkable deck only (at least `BgDeckRim` in from the rim, on a `BgMaskCell` grid), rotated in 90 degree steps, never overlapping (gap `BgDecorMargin`).
- **Scale.** 20 m per grid cell on all sheets (`art/bg_pieces.csv`); decorations are placed at `BgDecorScale` (0.15) because the decor sheet is drawn much larger than the others.
- **Readability.** The station layer is multiplied by `BgBrightness` (0.42) and desaturated to `BgSaturation` (0.5); the stars by `BgStarBrightness` / `BgStarSaturation`. Materials are unlit with values below 1 (no glow, no emissive maps).
- **Cost.** One star quad plus one instanced mesh per chunk (4 chunks, about 490 quads), one atlas texture and two materials. Measured with scenario PERF (wave 9, 151 bullets): about +0.25 ms game thread, +0.1 ms render thread and +0.15 ms GPU versus no background.
- **Pause and game over.** The scroll stops while the game is paused and after game over.
- **Pieces in use.** `art/bg_curated.csv` (8 platforms, 10 connectors with roles link / bridge / junction / spare, 20 decorations; enemy-like turrets, tanks and guns and orb-like glowing discs are left out).

## 8. Audio (presentation only)

All sounds are generated by `tools/gen_audio.py` (listed under `audio:` in `art/manifest.yaml`) and can be replaced by files of the same name. Volumes, pitch variation and rate limits are presentation settings in `UStgSettings` (`Config/DefaultGame.ini`), not rules. Nothing in gameplay depends on audio.

| Sound | Plays when |
|---|---|
| Shoot | each machine-gun volley (once per volley, not per bullet) |
| Player hit | a bullet damages the core (not during the 1 s invulnerability), or a giant laser starts touching the core (once per contact, like its trophy cost) |
| Enemy explosion | an enemy dies; a boss plays it lower and deeper |
| Orb | a blue or yellow orb is collected (same chime). At most one chime per 0.05 s; orbs arriving within 0.35 s of each other raise it one semitone each, up to an octave |
| Trophy | a trophy is collected |
| Bomb | the bomb goes off |

- **Music.** The space track plays during normal waves. The boss track starts when the boss wave starts and crossfades (1.5 s) back to the space track when the boss dies. At game over the music fades out; Retry starts the space track again.
- **Pause.** Sound effects pause with the game; the music keeps playing at reduced volume.

## 9. Assumptions to confirm

- **A1** Input scheme (WASD or arrows). Added 2026-12-05 (v0.7): **N** fires and **M** charges the laser, alongside the mouse buttons; the mouse-movement toggle moved from M to **T**. Added 2026-11-18: **T** (was M) switches movement to the mouse (the ship flies toward the crosshair cursor at `PlayerMoveSpeed`, inside the normal move limits; held movement keys still win). **P** or **Pause** pauses and resumes the game (keyboard only, so it works in mouse mode; not Esc, which ends Play-In-Editor).
- **A2** Player bullet speed 1500 m/s.
- **A3** Lane spacing 10 m; hull radius 18 m; pickup radius 20 m; yellow orbs (was pink) drop when the core is within the pickup magnet range of the enemy hull edge (20 m before v0.6).
- **A4** After a core hit: 1 s invulnerability; hull knockback 150 m/s for 0.15 s; laser costs trophy level once per contact.
- **A5** Level-up raises max HP by 50 and heals 50.
- **A6** Trophy roll happens on kill, not on every hit.
- **A7** Orbs and trophies fall at 120 m/s; missed orbs vanish silently, only missed trophies cost a level.
- **A8** 2 s between waves.
- **A9** Turn rates (deg/s): small 90, medium 60, large 40, giant 25, boss 5.
- **A10** Score per kill: 100 / 300 / 600 / 1500 / 10000 (small / medium / large / giant / boss).
- **A11** Boss HP is fixed (16200 since v0.6; no per-defeat growth); boss interval floor 0.5 s.
- **A12** Endless loop of waves 1-10; each boss kill increments the shared defeat counter.
- **A13** Bomb is ready at start; it does not remove giant lasers; damage is applied instantly at activation.
- **A14** Machine-gun boss "random position" = random lateral muzzle offset. (Its "5 rows" became the v1.1 crossfire grid, see A24.)
- **A15** Normal-enemy scaling uses the shared defeat counter; each boss's own interval scaling uses that boss's own defeat count.
- **A16** Hull collision is a circle of radius size/2 (replace with custom shapes later).
- **A26** Enemies (and bosses) cannot be hit while flying to their seat (user request 2026-12-05). Player bullets pass through instead of being used up, so they can still hit a seated enemy behind. The laser and bomb skip entering enemies too; hull blocking still applies.
- **A25** Pickup magnet (v0.5, user request "attract orbs and trophies"): radius 150 m from the hull center, pull speed 600 m/s (faster than the ship's 400 m/s so pickups catch a moving ship). Pulled pickups ignore falling; a missed trophy still costs a level only if it leaves the bottom of the window.

Added with the greybox build (numbers in `world_config.csv` / `enemies.csv`):
- **A17** Player spawns at forward -300 m, lateral 0 (`PlayerStartForward`).
- **A18** Enemies fly from spawn to their seat at 150 m/s (`EnemyEntrySpeed`) and only fire once seated.
- **A19** Parallel enemy lanes are 10 m apart (`EnemyLaneSpacing`). Large: the 4 round lanes are parallel around the center line; the 2 long lanes come from the hull edges (+/- size/2). Enemies start facing down the screen (-X).
- **A20** Which enemies can drop trophies is the `DropsTrophy` column in `enemies.csv` (medium, large, giant = 1).
- **A21** The machine gun is blocked only while the laser is firing (charging and shooting at the same time is allowed).
- **A22** During the 1 s invulnerability, enemy bullets pass through the core (not consumed).
- **A23** Bosses take the seat at the center of the seating zone. Boss trophies (6) spawn spread across the boss width and fall like normal trophies.
- **A24** Machine-gun boss grid (v1.1, user request "cross fire like a grid"): lines that start on the boss can only cross just under it, so the grid comes from side cannons just outside the view, which the user approved. Lines are fixed to the field (they stay straight while the camera follows); the second family is shifted half a spacing. Only lines near the current view fire; each cannon sits where its line enters the area just outside the view (top edge, or a side edge for lines heading to the bottom corners), timed so all lines stay in step. About 400 long bullets in the window and 900 alive in total (measured: +0.2 ms game thread, +0.1 ms render versus wave 9). The random round bullet fires along the boss facing from a random lateral offset within its width.
