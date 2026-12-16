# Animation pipeline: from greybox to real Brawn

Goal: Brawn moves like a heavy, real person. Feet never slide, swings land on the frame the code expects, and dodges and parries line up with their i-frames and parry frames.

There are three parts. **Locomotion** comes from Epic's Game Animation Sample (motion matching). **Combat moves** are montages polished in Cascadeur. **The body** is a Tripo mesh on the UE5 Mannequin skeleton. The code already reads all of it: you fill in data assets, and two console commands check your work.

> Menu names below are from UE 5.6–5.8 and the current Tripo and Cascadeur releases. If a button has moved, search the editor or app for the bold word.

## 0. What the code expects

| Thing | Where it goes | Why |
| --- | --- | --- |
| Skeleton | UE5 Mannequin (`SK_Mannequin`) or a retarget of it | Foot IK traces `foot_l` / `foot_r`; montages share one skeleton |
| Attack montage | `BabelAnimSet` → **Light Combo** (one per hit), **Heavy Attack**, **Weapon Art** | The attack ability plays it |
| `Event.Attack.Hit` | A **Babel Gameplay Event** notify on the impact frame | Damage lands here, and the play rate is fitted to it |
| `Event.Attack.ChainOpen` | A **Babel Gameplay Event** notify where the next hit may start | Combo cancel window |
| `State.HyperArmor` | **Babel: Grant Tag Window** over a heavy's armoured frames | Heavy can't be interrupted |
| `State.Invulnerable` | **Babel: Grant Tag Window** over a dodge's i-frames | Dodge invulnerability |
| `State.Parrying` | **Babel: Grant Tag Window** over a block's first frames | Parry window |
| Root motion | On for attacks and dodges | Body travel matches the feet |

**Fitting the play rate.** With `babel.Feel.FitMontages 1` (the default), each attack's montage is sped up or slowed down so its `Event.Attack.Hit` lands at the design wind-up time. The rate is kept between 0.6x and 1.6x. You can animate at whatever pace looks right, and the game keeps the timing it was tuned with. Set it to 0 to play montages at their authored speed.

**Checking.** Play, then open the console (`~`) and run `babel.AnimAudit`. It lists every montage in Brawn's current anim set and flags any that are missing hit events, chain windows, i-frames, parry frames or root motion.

## 1. Locomotion: Game Animation Sample

1. In the Epic Games Launcher, go to **Fab** (or **Samples**) → **Game Animation Sample Project**. Create a **separate** project from it, in UE 5.8.
2. Open it once so it compiles. Check that the sample character runs, walks and stops cleanly.
3. In the sample's Content Browser, right-click `Content/Blueprints` and the `Characters` animation folders → **Asset Actions → Migrate…**. Point it at this repo's `Content` folder. Migrate takes the dependencies (pose search databases, chooser tables, the anim blueprint) with it.
4. Back in Tower of Babel, open the sample's anim blueprint (for example `ABP_SandboxCharacter`) → **Class Settings → Parent Class** → `BabelAnimInstance`. It keeps working, and now it can also read the Babel variables.
5. Wire in the Babel variables. Read the README's *Animation plan* for the full list. The ones that matter for the slice:
   - `bIsLockedOn`: switch to the strafe pose-search database.
   - `bIsBlocking`: a **Layered blend per bone** from `spine_01` with the guard pose.
   - `WindupAlpha`: an additive coil.
   - `HitReactDirection` / `HitReactAlpha`: a directional additive flinch.
   - `RootYawOffset`: feed it into **Rotate Root Bone**.
   - `FootOffsetL/R` and `PelvisOffset`: feed them into the sample's leg IK, or into two **Two Bone IK** nodes.
6. Motion matching drives the capsule's *animation*, but `BabelMovementComponent` drives the capsule itself. Keep the sample's **trajectory** generation, which reads the character's velocity and acceleration. Turn off its own movement-component settings so ours stays in charge.

## 2. The body: Brawn from Tripo

1. In Tripo, generate Brawn from the A-pose model sheet in the design canvas. A front plus three-quarter view gives the best topology. Keep the A-pose.
2. **Rig → Auto Rig**, and choose the **UE5 Mannequin** (or "Unreal Engine 5") skeleton preset. Export as **FBX**, with textures embedded or as PBR maps.
3. In Unreal, **Import** the FBX into `Content/Characters/Brawn`, with **Skeleton** set to `SK_Mannequin`. If the bone names match exactly, it shares the skeleton and every Mannequin and sample animation plays on it directly.
4. If Tripo's bones don't match exactly, create an **IK Rig** for Brawn (auto-generate the retarget chains). Then create an **IK Retargeter** from `IK_Mannequin` to Brawn, and **Export Selected Animations** for the locomotion set.
5. Check the feet. Play the run in the anim editor with **Show → Bones**. If the feet slide, the root is moving but the mesh's scale is off. Re-import at the correct unit scale (centimetres).
6. Make `BP_Brawn` (a child of `BabelPlayerCharacter`): set **Mesh** to Brawn, **Anim Class** to your reparented anim blueprint, and **Default Anim Set** to `DA_Brawn_Fists` or `DA_Brawn_Maul` (step 4).

## 3. Combat moves: Cascadeur

Cascadeur is for weight: its AutoPhysics fixes floaty jumps and swings that have no follow-through.

1. Export the Mannequin (or Brawn) skeleton from Unreal as FBX. In Cascadeur, **File → Import → FBX** it, then **Quick Rigging Tool** → choose the Unreal Mannequin preset.
2. Block each move with **key poses only**. Each attack's real **Windup** and **Recovery** are on `BP_Brawn` (Light Combo entries and Heavy Attack). The code defaults are a guide:

| Move | Wind-up to hit (s) | Recovery (s) | Notes |
| --- | --- | --- | --- |
| Any attack (code default) | 0.35 | 0.45 | Read each entry's own values on `BP_Brawn` |
| Last light hit | longer | longer | The finisher: bigger, with root motion forward |
| Heavy (uncharged) | longest | longest | Hyper armor from wind-up to hit |
| Dodge roll | — | — | i-frames 0.28 s (`BabelGA_Dodge` Invulnerable Time) |
| Block raise | — | — | Parry frames for the first 0.18 s (`BabelGA_Block` Parry Window) |
| Stagger | — | about 1 s | Big lean back, catch with a step |

With FitMontages on, the hit frame only needs to be close: the rate is fitted to it.

3. Turn on **AutoPhysics** to add follow-through, weight shift and the hips leading the arms. Then use **Secondary Motion** on the arms and head.
4. Export each move as FBX with **root motion baked**. Leave the root on the floor under the hips.
5. In Unreal, import onto `SK_Mannequin` and tick **Enable Root Motion**. Right-click the sequence → **Create → Create AnimMontage**.

## 4. Montages and the anim set

For every attack montage:

1. Find the frame where the weapon or fist meets the target. Right-click the Notifies track → **Add Notify → Babel Gameplay Event**, and set **Event Tag** to `Event.Attack.Hit`.
2. A few frames after the hit, where a skilled player would start the next swing, add another with `Event.Attack.ChainOpen`.
3. On heavies, right-click → **Add Notify State → Babel: Grant Tag Window**, with **Tag** `State.HyperArmor`. Stretch it from the wind-up's start to the hit.
4. Optional: add **Babel Sound Cue** notifies for whooshes and **Babel Footstep** on the plant frames.

Dodges get a **Grant Tag Window** with `State.Invulnerable` over the roll. The block raise gets one with `State.Parrying` over its first few frames.

Then **right-click → Miscellaneous → Data Asset → BabelAnimSet**, one per weapon family. Fill in **Light Combo** (in order), **Heavy Attack**, **Weapon Art**, **Dodge** (plus **DodgeForward/Back/Left/Right** if you have them), **Block**, **Block Impact**, the four **Hit React** sides, **Stagger** and **Pivot Left/Right**. Leave **Montages Drive Timing** on. On `BP_Brawn`, add each set to **Anim Sets** under its weapon family.

## 5. Check it

1. Play, then run `babel.AnimAudit` in the console. Fix anything it lists.
2. Run `babel.SlowMo 0.25` and swing at a Kiln Thrall. The spark and hit-stop should land on the contact frame. If they're early or late, move the `Event.Attack.Hit` notify, not the code.
3. Run `babel.ShowFeel 1` for the live feel overlay. Try `babel.Feel.Preset Weighty` and `Snappy` to see whether the animation suits a heavier or lighter tune.
4. If a montage looks rushed or sluggish, check its fitted rate. Hits authored far from the design wind-up get clamped to 0.6x or 1.6x. Re-time the animation instead of fighting the clamp.
