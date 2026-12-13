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

Run the damage tests:

```
"C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "%CD%\TowerOfBabel.uproject" -ExecCmds="Automation RunTest Babel;Quit" -unattended -nullrhi -nosplash
```

## Controls

| Action | Keyboard / mouse | Gamepad |
| --- | --- | --- |
| Move | WASD | Left stick |
| Light attack | Left mouse | RB |
| Heavy attack (staggers) | Right mouse | RT |
| Dodge (i-frames) | Space | B |

Presses during recovery are buffered for 0.3 s, so a quick follow-up comes out as soon as it can.

## How combat works

- **Committed attacks.** Each attack has Windup → hit → Recovery. You can't move or dodge until the chain window near the end of Recovery.
- **Stamina.** Attacks and dodges cost stamina. You can start an action with any stamina left and go negative, then wait longer for it to refill. Regen starts 0.8 s after the last spend.
- **Dodge.** 0.4 s roll, the first 0.28 s ignores hits.
- **Stagger.** Heavy attacks interrupt the target.
- **Damage.** `base + small die + stat modifier`, then reduced by the target's resistance to that type (physical, crushing, mystical), always at least 1. The stat modifier is `(stat − 10) / 2`. Brawn's light attack is `6 + 1d4 + 2 STR` = 9 to 12.
- **The rival** wind-ups are 40% slower and show a red ring plus a `!` so they can be read. It circles, steps in to attack, sometimes dodges your swings (better with DEX), and backs off when its stamina is low.

## Code map

| Path | What it does |
| --- | --- |
| `Combat/BabelCombatTypes` | Stats, attack data, damage roll (pure, unit tested) |
| `GAS/BabelAttributeSet` | Health, stamina, resistances |
| `GAS/BabelGA_Attack`, `BabelGA_Dodge` | The committed attack and the dodge, as gameplay abilities |
| `Characters/BabelCharacter` | Shared champion: hit detection, damage, stagger, death, stamina regen |
| `Characters/BabelPlayerCharacter` | Brawn: isometric camera, input (built in code), input buffer |
| `Characters/BabelRivalCharacter` | The AI rival's stats and attacks |
| `AI/BabelAIController` | Duelist AI, no Behavior Tree or NavMesh needed |
| `Game/BabelGameMode` | Spawns arena and rival, combat log, restarts the duel |
| `Game/BabelArena` | Greybox Kilns arena from engine shapes, fire lighting and fog |
| `UI/BabelHUD` | Health and stamina orbs, rival bar, floating dice damage |

## Animation plan

Everything runs on timers now, so it works with no animations. To make it look right:

1. Import attack, dodge and hit-react animations onto the UE5 Mannequin skeleton (Tripo exports use the same skeleton preset). Turn on **Root Motion** for attacks and dodges.
2. Make Montages and assign them on a Blueprint child of `BabelPlayerCharacter` (Light/Heavy Attack → Montage, Dodge Montage, Hit React Montage). Match the montage hit frame to the attack's Windup time.
3. For locomotion, bring in Epic's **Game Animation Sample** (Motion Matching) and use its anim blueprint as the character's anim class. This is the step that removes foot sliding.
