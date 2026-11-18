# Vertical STG: Game Spec (v0.1)

Translated and structured from the original Chinese draft. **Numbers live in `spec/data/*.csv`; this file explains the rules.** Items tagged **[A#]** are assumptions that were not in the draft (list at the bottom). Change an assumption by editing the CSV and the note, not by changing code.

## 1. Units, axes, scale

- 1 spec-meter = 100 Unreal units. 1 Blender unit = 1 m.
- Play plane is Unreal Z = 0. **+X = up the screen ("forward"), +Y = right ("lateral").** Camera looks straight down.
- Origin = center of the battlefield. All gameplay numbers below use meters and seconds.

## 2. Screen and camera

- Full screen is landscape 16:9. The battle window is centered, aspect **8:9** (960x1080 at 1080p, half the screen width). It shows **800 m x 900 m**.
- Left HUD strip, top to bottom: HP bar, laser charge bar, bomb cooldown bar.
- Right HUD strip, top to bottom: score, XP and level, trophy level.
- The battlefield is **1200 m wide**, wider than the window. The camera follows the player sideways (`CameraFollowRatio`, clamp +/-200 m). There is no vertical scroll; the background scrolls instead.
- Player movement limit: +/-560 m lateral, +/-410 m forward from the window center.

## 3. Player

### Core and damage
- The ship has a **blinking core at its center**. The blink is visual only; the core is always hittable. **Only a hit on the core damages the player** (radius 5 m). The rest of the ship (hull, 18 m radius) takes no damage from bullets or lasers.
- Hull vs enemy hull: they block each other, no damage, the player is knocked back slightly [A4].
- A bullet hit on the core: damage per `BulletDamage`, trophy level -1 (minimum 1), then 1 s invulnerability [A4]. Laser: damage ticks continue; trophy level -1 once each time a laser beam hits the core after missing it, not per tick [A4].
- HP 0 -> game-over screen with score and a Retry button.

### Leveling (`player_levels.csv`)
- 15 levels. 5 ship forms; the form changes every 3 levels (levels 1-3 form 1, 4-6 form 2, ...).
- Per level: max HP +50 (start 100) [A5: also heals 50], bullet damage +1, laser tick damage +1, laser width +1 m, bomb damage +10, bomb cooldown -5 s.
- XP to next level: 100 (levels 1-3), 250 (4-6), 500 (7-9), 1000 (10-12), 2000 (13-14). Level 15 is the maximum. Total XP 1 -> 15 is 9550.

### Machine gun (left mouse, hold)
- Blue bullets, 5 shots per second, damage = player level, 1500 m/s [A2], lanes 10 m apart [A3].
- Lanes by level: 1: 1 vertical. 3: 2. 6: 4. 9: 4 vertical plus 2 at +15 deg and 2 at -15 deg. 12: 6 vertical plus 3 per side. 15: 6 vertical plus 6 per side.

### Laser (right mouse, hold to charge, release to fire)
- Charge up to 3 s. On release the beam extends forward at 1000 m/s and **fires for as long as it was charged**. At full charge it fires automatically.
- Cannot charge while firing. Cannot fire machine gun and laser together.
- Damage: 2 per 0.2 s tick at level 1, +1 per level. Width 5 m at level 1, +1 m per level.
- The beam destroys enemy bullets (not enemy lasers). It pierces enemies.
- The laser charge bar fills while charging.

### Bomb (Space)
- A large red ring appears at the window center (450 m radius). It clears all bullets in range and deals damage to all enemies in range (40 +10 per level). It does not remove giant-enemy lasers [A13].
- Cooldown 120 s at level 1, -5 s per level. The bomb cooldown bar fills; at 100% Space fires it. The bomb is ready at run start [A13].

### Input [A1]
- Move: WASD or arrow keys. Fire: left mouse. Charge laser: right mouse. Bomb: Space.

## 4. Pickups, XP, trophies

- Every player bullet hit on an enemy drops a **blue orb** (+1 XP).
- If the player core is within **20 m of the enemy hull edge** [A3] when it hits, a **pink orb** drops instead (+1 XP and +1 HP).
- Orbs and trophies fall straight down at 120 m/s [A7]. The player picks them up when they come within `PlayerPickupRadius` (20 m) of the hull center [A3].
- **Trophy level** (1-6, start 1) multiplies XP and HP from orbs. Example: level 3, one pink orb = 3 XP and 3 HP.
- Medium, large and giant enemies have a 20% chance to drop a trophy. **By default this rolls once when the enemy is killed** [A6]. The draft says "on hit"; set `TrophyDropOnHit=1` to get that behavior, but expect trophies on almost every shot.
- Picking up a trophy: trophy level +1. Trophy form (5 art variants) matches the player's trophy level when it dropped (level 6 uses form 5).
- A dropped trophy that leaves the bottom of the window uncollected: trophy level -1. A core hit: trophy level -1. Minimum 1.
- Boss kill: drops 6 trophies directly.

## 5. Enemies (`enemies.csv`, `waves.csv`)

- Waves 1-9 spawn the mix in `waves.csv`; wave 10 is the boss. Next wave starts 2 s after the previous is cleared [A8]. After the boss, the waves repeat from 1 with the **boss-defeat counter +1** [A12].
- Enemies enter from the top, move to a random seat in the seating zone (lateral +/-400 m, forward +100 to +380 m), never overlapping (20 m gap), then **hold position**.
- They start facing forward and slowly turn to face the player. Smaller turns faster [A9]. The giant can turn while charging, not while firing.
- Enemies deal no collision damage. They have collision volume (circle of size/2) [A16].
- Bullets: round (500 m/s, 8 m) and long (2000 m/s, 30 x 5 m), damage 5, red.

| Type | Size | HP | Fire |
|---|---|---|---|
| Small | 30 m | 10 | 1 vertical long lane every 2 s |
| Medium | 50 m | 40 | 3 vertical round lanes every 1 s |
| Large | 80 m | 80 | 4 round lanes from the center every 0.5 s, plus 1 long lane on each side every 1 s |
| Giant | 130 m | 120 | Laser only: 3 s charge (white translucent warning beam, same width and shape), 6 s fire, 10 s cooldown, then repeat. Width 15 m, 2 damage per 0.2 s. Cannot be shot down; disappears if the giant dies |

### Scaling per boss defeat (no cap)
- Round and long bullet intervals: -0.1 s each defeat. Floors: small 0.5 s, medium and large 0.1 s.
- Bullet damage +5. Laser tick damage +2. Laser cooldown -2 s (minimum 2 s).
- HP: small +5, medium +10, large +15, giant +20.

## 6. Bosses (`bosses.csv`)

- Two bosses, **alternating**; the first one is random. 1800 HP each, 220 m wide, turn very slowly (5 deg/s) [A9], drop 6 trophies. Bullet damage and speed match normal enemies.
- **Shotgun boss:** non-stop fan of 12 round-bullet lanes over 120 deg, one volley per second. Every 3 s, one long bullet aimed at the player. Each defeat of this boss: aimed-bullet interval -0.2 s. Other rates unchanged.
- **Machine-gun boss:** from the left side, 5 rows of long bullets angled 45 deg toward the right; from the right side the mirror; one volley per second. Every 1 s, one round bullet straight ahead from a random lateral position along the boss [A14]. Each defeat of this boss: that round-bullet interval -0.2 s. Other rates unchanged.
- Boss HP does not grow per defeat [A11]. Interval floors 0.5 s [A11].

## 7. Background (optional, last priority)

- Star-field texture scrolls. Parallel platforms are placed on it, linked by connector pieces, with decorations on top (see `art/refs/bg_*.jpg`).

## 8. Assumptions to confirm

- **A1** Input scheme (WASD or arrows).
- **A2** Player bullet speed 1500 m/s.
- **A3** Lane spacing 10 m; hull radius 18 m; pickup radius 20 m; "within 20 m" for pink orbs measured from core to enemy hull edge.
- **A4** After a core hit: 1 s invulnerability; hull knockback 150 m/s for 0.15 s; laser costs trophy level once per contact.
- **A5** Level-up raises max HP by 50 and heals 50.
- **A6** Trophy roll happens on kill, not on every hit.
- **A7** Orbs and trophies fall at 120 m/s; missed orbs vanish silently, only missed trophies cost a level.
- **A8** 2 s between waves.
- **A9** Turn rates (deg/s): small 90, medium 60, large 40, giant 25, boss 5.
- **A10** Score per kill: 100 / 300 / 600 / 1500 / 10000 (small / medium / large / giant / boss).
- **A11** Boss HP is fixed at 1800 (no per-defeat growth); boss interval floor 0.5 s.
- **A12** Endless loop of waves 1-10; each boss kill increments the shared defeat counter.
- **A13** Bomb is ready at start; it does not remove giant lasers; damage is applied instantly at activation.
- **A14** Machine-gun boss "5 rows" = 5 parallel streams 15 m apart; "random position" = random lateral muzzle offset.
- **A15** Normal-enemy scaling uses the shared defeat counter; each boss's own interval scaling uses that boss's own defeat count.
- **A16** Hull collision is a circle of radius size/2 (replace with custom shapes later).
