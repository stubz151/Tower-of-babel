# Tower of Babel: combat demo

Unreal Engine 5.8, C++ first, Gameplay Ability System. First target: **Brawn Sterkfoot vs an AI rival** in a greybox of Floor 2, The Kilns. Slow, deliberate, Elden Ring style combat in a Diablo/Hades style isometric view.

Target look: [`Docs/ReferenceArt/`](Docs/ReferenceArt).

> This code has **not been compiled yet**. It was written without access to an Unreal install. Expect a few small errors on the first build; paste them back to Claude and they get fixed.

## First run

1. Install **UE 5.8** and **Visual Studio 2022 17.14+** (workload "Game development with C++", MSVC v14.38+, Windows SDK 10.0.22621+).
2. Clone this repo, right-click `TowerOfBabel.uproject` → **Generate Visual Studio project files**.
3. Double-click `TowerOfBabel.uproject`. Say **Yes** when it asks to rebuild the `TowerOfBabel` module. If the build fails, open `TowerOfBabel.sln`, build `Development Editor | Win64`, and copy the errors from the Output window.
4. In the editor: **Add → Add Feature or Content Pack → Third Person**. This gives the mannequin and its animations, which the characters load automatically.
5. **File → New Level → Empty Level**, save it as `Content/Maps/Duel`, set it as the Editor Startup Map and Game Default Map (Project Settings → Maps & Modes).
6. Press **Play**. The game mode builds the greybox Kilns arena, spawns Brawn and the rival, and starts the duel.

Command-line build (editor closed):

```
"C:\Program Files\Epic Games\UE_5.8\Engine\Build\BatchFiles\Build.bat" TowerOfBabelEditor Win64 Development -Project="%CD%\TowerOfBabel.uproject" -WaitMutex
```

Run the tests (damage, dice augments, defense curve, catalog integrity, builds and gear requirements):

```
"C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "%CD%\TowerOfBabel.uproject" -ExecCmds="Automation RunTest Babel;Quit" -unattended -nullrhi -nosplash
```

## Controls

| Action | Keyboard / mouse | Gamepad |
| --- | --- | --- |
| Move | WASD | Left stick |
| Light attack (3-hit chain) | Left mouse | RB |
| Heavy attack (hyper armor) | Right mouse | RT |
| Dodge (i-frames) | Space | B |
| Block, tap to parry | Hold Left Shift | Hold LB |
| Lock on / off | Tab or middle mouse | Right stick click |
| Character sheet | C | View / Select |
| Pick a reward | 1, 2, 3, 4 | D-pad |

Presses during recovery are buffered for 0.3 s, so a quick follow-up comes out as soon as it can.

## How combat works

- **Committed attacks.** Each attack has Windup, then the hit, then Recovery. You can't move, block or dodge until the chain window near the end of Recovery.
- **Light chain.** Brawn's light attack is a 3-hit chain (cut, back-cut, driving thrust). Pause longer than 0.6 s and it starts over. The pips above the action bar show the next hit.
- **Heavy attack.** Slow, costs more stamina, breaks guards, and has hyper armor: it can't be staggered during the wind-up (gold ring).
- **Stamina.** Attacks, dodges and blocked hits cost stamina. You can start an action with any stamina left and go negative, then wait longer for it to refill. Regen starts 0.8 s after the last spend and is slow while blocking.
- **Dodge.** 0.4 s roll, the first 0.28 s ignores hits.
- **Block and parry.** Hold block to take 20% damage from the front and pay stamina instead. Run out and your guard breaks (long stagger). The first 0.18 s of raising the guard is a **parry**: no damage, and the attacker staggers for 1.1 s.
- **Poise and stagger.** Every hit removes poise (the gold line). At 0 you stagger and it refills. It regenerates after 2 s without being hit.
- **Riposte.** Hits on a staggered target deal 1.5x damage.
- **Damage.** `base + small die + stat modifier`, times any riposte bonus, then reduced by the target's resistance to that type (physical, crushing, mystical), always at least 1. The stat modifier is `(stat - 10) / 2`. Brawn's first light hit is `6 + 1d4 + 2 STR` = 9 to 12.
- **Hit feel.** Hit-stop on contact, knockback, and camera shake scaled by how big the moment is.
- **The rival** winds up 40% slower and shows a red ring plus a `!`. It reads your wind-ups after a 0.18 s reaction: it may dodge (better with DEX), block, or time a parry. It punishes your recovery, ripostes when you're staggered, strings 1-2 hit combos, mixes in heavies, and backs off when low on stamina. All of these are tunable on `BabelAIController`.

## The run: a duel ladder up the Tower

Until event-card floors exist, a run is 8 duels, one per floor (Foundations, Kilns, Hanging Terraces, Hall of Scribes, Confusion, Stair of Stars, Unfinished Crown, Summit). Each rival is one of the other six base champions, a level higher each floor, carrying augments from that floor's force and more gear. Their AI also gets sharper: faster reactions, more parries, more punishes.

After each win:
1. **Level up.** Even levels give +1 to your primary stat. Odd levels give a free point you assign (1-4 = STR, DEX, INT, LUCK).
2. **Choose 1 of 3 augments.** You are only offered augments you meet the stat requirements for. The floor's force (angelic, demonic, spirit) is favoured.
3. **Take the rival's spoils.** Pick 1 of 2 items, or leave them. Gear you can't equip yet goes to your bag, with the missing stats shown in red on the sheet.

Lose and the run ends (press 1 to climb again). Beat the Summit and the Architect hears your tongue.

## Stats, gear and augments

- **Champions** (`Data/BabelCatalog.cpp`): all seven base champions from the design doc, with their stat spreads, starting kits and weapon training. Brawn is STR 17 / DEX 14 / INT 10 / LUCK 12 with a greatsword (9 + 1d6) at Blades: Expert.
- **Stats** run 8-20 with a modifier of (score - 10) / 2. STR adds poise defense and HP per level, DEX stamina and regen, INT ward, LUCK widens the crit range at 16.
- **Weapons** have a shape: steady (high base + small die), quick (low base, many hits, twin daggers strike twice) or swingy (no base, big dice). The light chain and heavy attack are built from the weapon. Focus weapons, cards and bows reach 5 m in a narrow line as a stand-in for projectiles.
- **Training:** Untrained -2 and slower, and no heavy attack. Trained +0. Expert +1 and one die step up. Master +2.
- **Defense:** Armor vs physical, Poise vs crushing, Ward vs mystical. Each cuts damage by R / (R + 100), so 50 = 33% and 100 = 50%. Mystical ignores armor.
- **Crits:** a hidden d20 per hit crits on 20 for 1.5x. LUCK 16+ and Keen Edge widen it.
- **Gear:** 9 slots (main hand, off hand, head, chest, hands, feet, relic, 2 trinkets), every piece with stat requirements. Armor heavier than you're trained for costs 25% stamina regen.
- **Sets:** Seraph's Vigil, Infernal Contract, Ancestor's Breath and Ziggurat Bronze, each with 2-piece and 4-piece bonuses.
- **Augments:** every dice augment from the design doc (Loaded Die, Second Chance, Weighted Dice, Sixes Explode, Snake Eyes, Heavy Hand, Brutal Rolls, Quick Hands, Perfect Read, Spellblade, Gambler's Edge, Juggernaut's Fortune, Tower's Favor), plus combat and stat augments. The spell-only ones (Arcane Dice, Echo Cast, Trickshot Scholar) are listed but not offered until spells exist.
- **Readable power:** the character sheet (C) shows hit range, average and DPS per attack, crit chance, each defense with its % and effective HP, all gear and set progress, augments, and the modifier stack that explains every number. Every hit's popup shows its dice, e.g. `CRIT 24 PHYSICAL (9 + [6] + 4) x1.5  6! +1`.

## Code map

| Path | What it does |
| --- | --- |
| `Combat/BabelCombatTypes` | Stats, attack data, simple damage roll |
| `Combat/BabelDice` | The full roll: dice augments, crits, proficiency, extra dice, defense curve (pure, unit tested) |
| `Data/BabelItemTypes`, `BabelAugmentTypes`, `BabelCatalog` | Champions, weapons, armor, trinkets, sets and augments as data |
| `Progression/BabelBuildComponent` | Level, stats, gear, training, augments, set bonuses, modifier stack, reward rolls |
| `GAS/BabelAttributeSet` | Health, stamina, resistances |
| `GAS/BabelGA_Attack`, `BabelGA_Dodge`, `BabelGA_Block` | Committed attack (timer or montage driven), dodge, block/parry, as gameplay abilities |
| `Animation/BabelAnimInstance` | C++ parent for Anim Blueprints: speed, direction, lean, lock-on strafe, combat states, fatigue |
| `Animation/BabelAnimNotify_GameplayEvent` | Notify that tells an attack when it hits and when the chain window opens |
| `Characters/BabelCharacter` | Shared champion: hit detection, parry, block, poise, riposte, knockback, death, regen, lock-on |
| `Characters/BabelPlayerCharacter` | Brawn: isometric camera, input (built in code), input buffer |
| `Characters/BabelRivalCharacter` | The AI rival's stats and attacks |
| `AI/BabelAIController` | Duelist AI, no Behavior Tree or NavMesh needed |
| `Game/BabelGameMode` | The duel ladder: floors, scaled rivals, level-ups, augment and gear rewards, run end |
| `Game/BabelArena` | Greybox Kilns arena from engine shapes, fire lighting and fog |
| `UI/BabelHUD` | Orbs, rival bar, floating dice damage, reward cards, character sheet |

## Animation plan

Everything runs on timers now, so it plays with no animations at all. To make it look right:

1. **Animations.** Import attack, dodge, block, hit-react and stagger animations onto the UE5 Mannequin skeleton (Tripo exports use the same skeleton preset). Turn on **Root Motion** for attacks and dodges.
2. **Montages.** Make a Montage per attack. Add a **Babel Gameplay Event** notify with tag `Event.Attack.Hit` on the impact frame, and one with `Event.Attack.ChainOpen` where the next combo hit may start. With these, the animation decides the timing; without them, the Windup/Recovery numbers do.
3. **Blueprint child.** Create `BP_Brawn` from `BabelPlayerCharacter`. Set the mesh, then fill in each Light Combo entry's Montage, the Heavy Attack Montage, and the Dodge, Block, Block Impact, Hit React and Stagger montages. Set `BP_Brawn` as Default Pawn in a Blueprint child of `BabelGameMode`.
4. **Anim Blueprint.** Reparent the anim blueprint to `BabelAnimInstance`. It exposes `Speed`, `Direction`, `Lean`, `bIsLockedOn` (switch to strafe locomotion), `bIsBlocking` (upper-body guard layer), `bIsDead` and `Fatigue`.
5. **Locomotion.** Bring in Epic's **Game Animation Sample** (Motion Matching) for the base locomotion. This is the step that removes foot sliding. Keep its anim blueprint and feed the Babel variables into it for lock-on strafing and the block layer.
