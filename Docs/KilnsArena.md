# The Kilns arena: from greybox to the reference art

Target: `Docs/ReferenceArt`. The look is a dark kiln floor of worn mudbrick and stone, lit by four fires. Embers drift through warm smoke under a cool moon, the camera is high and isometric, and the duel space is 30 m.

`ABabelArena` already builds the greybox and its lighting. Every art slot is optional, so you can upgrade one piece at a time. Anything left empty stays greybox.

## 1. Get the assets (Fab / Megascans)

In the editor, open **Window → Fab** (or fab.com) and add these to the project. Free Quixel Megascans are fine; pick any close match.

| Need | Search Fab for | Notes |
| --- | --- | --- |
| Floor | "mud brick floor", "worn stone floor", "cobblestone dark" | A tiling surface; you'll blend two |
| Walls | "mud brick wall", "adobe wall", "clay brick" | Tiling surface plus a few modular wall meshes |
| Pillars | "stone column", "ruined pillar" | 3D asset, around 6 m tall |
| Braziers | "brazier", "iron fire bowl", "clay kiln" | 3D asset, around 1 m |
| Rubble and dressing | "rubble", "broken bricks", "clay pots" | Scatter at the edges only: keep the fight floor clear |
| Fire | "fire niagara", or Epic's free **Niagara** content examples | Make or find `NS_KilnFire` |
| Smoke | "smoke niagara" | `NS_KilnSmoke` |
| Embers | "embers niagara", "sparks floating" | `NS_KilnEmbers`, with a spawn box about 3000 × 3000 × 400 cm |

## 2. Materials

1. **Floor.** Make `M_KilnFloor` with **World Aligned Texture** nodes: the floor is one stretched cube, so ordinary UVs would smear. Blend stone and brick with a large noise mask, and add soot darkening near the edges. Expose a scalar called `Tiling`: the arena sets it from **Tiling Per Metre**.
2. **Walls / pillars.** Use the Megascans material instances, or world-aligned ones if you keep the greybox cubes.
3. **Braziers.** Use iron or clay. Keep them **not** emissive: the fire effect and the point light make the glow.

## 3. Wire it up

1. Make `BP_KilnsArena`, a child of `BabelArena`. In **Arena | Art**, set **Floor Material**, **Wall Material**, **Pillar Material** and **Brazier Material**. Optionally swap in the **Wall Mesh**, **Pillar Mesh** and **Brazier Mesh** (each swap keeps the greybox piece's place and is set to unit scale).
2. In **Arena | Effects**, set **Brazier Fire**, **Brazier Smoke** and **Ambient Embers**. Leave **Flicker Amount** around 0.18 so the fire lights breathe out of step.
3. Drop `BP_KilnsArena` into `Content/Maps/Duel`. The game mode only builds a greybox when the level has no arena, so a placed one wins.
4. **Hand-built level instead:** if you build the arena by hand with modular pieces, keep a `BP_KilnsArena` in the middle anyway and tick **Hide Greybox**. That keeps the lights, fog and effects, and drops the greybox shapes and their collision. Keep the 30 m square fight floor flat and clear. Enemies path straight lines.

## 4. Lighting to match the reference

- **Moon** (directional): cool blue-white, low intensity (about 2–3 lux), pitch about -55. It only outlines shapes.
- **Fires**: 4 point lights at about 40 cd, colour `EmberColor`. These are the key light. With **Fire Shadows** on they look right; turn them off on Low.
- **Sky light**: low, with a warm dark lower hemisphere.
- **Fog**: exponential height fog with volumetric fog on, and a warm brown inscatter colour. Embers and smoke read through it.
- **Post process volume** (unbound): exposure fixed or clamped (min = max ≈ 9–10 EV100) so the dark floor stays dark, a slight warm grade, a vignette of about 0.4, and bloom of about 0.6 for the fires.

## 5. Budget (60 fps)

`babel.Perf.Preset Demo60` applies on start (turn it off with `babel.Perf.AutoPreset 0`). Keep within these limits:

| Thing | Budget |
| --- | --- |
| Shadow-casting lights | the 4 fires plus the moon |
| Impact flashes | max 6 live at once (unshadowed; set on the impact set) |
| Niagara | fires and smoke CPU sim, embers GPU sim; fixed bounds on all three |
| Nanite | on for every Megascans mesh |
| Translucency | smoke only; no overlapping big translucent cards over the fight floor |

Check with `stat unit`, `stat gpu`, `stat Babel` and `babel.Perf.Report`. In Insights, run the game with `-trace=cpu,frame,gpu` and look for the `Babel*` scopes.

## 6. Impact art

Make a **BabelImpactSet** data asset (right-click → Miscellaneous → Data Asset → BabelImpactSet) and set it on the game mode's **Impact Set**:

- **Looks**: one per kind (Hit, Heavy, Crit, Block, GuardBreak, Parry, Kill, Slam, PhaseShift). Each look has a Niagara **Spark**, an optional floor **Decal** (for heavies, kills, slams and phase shifts only), an extra **Sound** layer, and a **Flash Color**.
- **Damage Type Sparks**: Physical uses metal sparks, Crushing uses grit and dust, Mystical uses violet motes. These replace the Hit and Heavy spark, so every weapon throws its own burst.

With no impact set, every hit still flashes a short coloured light, so the greybox reads.
