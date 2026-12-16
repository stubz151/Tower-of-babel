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
6. Press **Play**. The game mode builds the greybox Kilns arena, spawns Brawn, and sends in the first wave. The rival comes after the waves.

Command-line build (editor closed):

```
"C:\Program Files\Epic Games\UE_5.8\Engine\Build\BatchFiles\Build.bat" TowerOfBabelEditor Win64 Development -Project="%CD%\TowerOfBabel.uproject" -WaitMutex
```

Run the tests (damage, dice augments, defense curve, catalog integrity, builds and gear requirements):

```
"C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "%CD%\TowerOfBabel.uproject" -ExecCmds="Automation RunTest Babel;Quit" -unattended -nullrhi -nosplash
```

## The vertical slice (default)

By default the game plays a **vertical slice**: Brawn, one floor (the Kilns), three hand-built waves that teach one thing each, a shrine (a skill and an augment), then the Bard rival duel. Wave 1 is three Kiln Thralls (learn the swing, dodge and parry). Wave 2 adds two Brick Hurlers (learn to close distance and read a lob). Wave 3 brings a Kiln Brute and a Kiln Sapper (hyper armor and a bomb on the floor). The Bard climbs one level and takes a skill and an augment of its own, so the duel is the climax. Skills, augments, the floor rule and the coach tips are on. Magic, Disciplines, Spellcraft, Crossroads, the Broker and the stairs are off. Win the duel and the run ends.

- Every switch is on the game mode under **Babel | Slice** (`bShop`, `bMagic`, `bBoss` and so on).
- Run the whole tower with `?Full` on the map URL (`open Duel?Full`), or untick **Slice → Enabled**. `?Slice` forces it back on.

## Moments

A few beats are staged like a film, then hand straight back to the fight:

- **Floor intro.** Letterbox bars slide in, the camera settles from high above, and the floor's name and rule come up as a title card. The first wave waits for it.
- **Wave clear.** The last enemy drops in slow motion, the camera leans in, and a WAVE CLEARED stamp lands.
- **Rival entrance.** The camera frames the rival, which squares up and holds still while its name card slides in from the left.
- **Finishing blow.** The killing blow on the rival plays in deep slow motion, with a punch-in and a sting.
- **Fallen.** On death the colour drains and time drags before the run summary comes up.
- **Victory.** A warm gold flush, then the camera breathes out.

Input is held only for the first beat of the intro and the entrance. Everything runs on real time, so slow motion never stretches its own moment. Turn them off with **Babel | Feedback → Moments** on the game mode. The curves are in `Game/BabelMoments` (unit tested).

## Damage numbers and multikills

Numbers are knocked off the target. They pop in oversized, snap back and fly up and out on an arc, each thrown its own way so a flurry fans out. Bigger hits get bigger numbers. Crits are gold, larger and shiver. Killing blows read red. Damage you take falls instead of rising, so the two never read the same. The dice stack fades in under each number a beat after it lands.

Kills within 1.1 s of each other chain into a callout: **DOUBLE**, **TRIPLE**, **FOURFOLD**, **KILN-BREAKER**. Each step pays a little gold (10, 20, 35, 55 in total). From TRIPLE up, time also breathes for a moment so you see what you did. The rules are in `UI/BabelPopupStyle` (unit tested).

## Feel and debug tools

All of these are console commands (`~`). They change the game live, so tuning needs no rebuild.

| Command | What it does |
| --- | --- |
| `babel.ShowFeel 1` | Overlay: frame time, time dilation, hit-stops per second, every feel value |
| `babel.Feel.Preset Default / Snappy / Weighty` | Whole-feel presets |
| `babel.Feel.HitStop`, `.Shake`, `.CancelWindow`, `.EnemyWindup` | Multipliers (1 is the tuned value) |
| `babel.Feel.InputBuffer`, `.CameraLag`, `.CameraDistance`, `.CameraPitch` | Overrides (-1 or 0 keeps the character's own value) |
| `babel.Feel.FitMontages 0/1` | Fit attack montage speed so the authored hit lands on the design wind-up |
| `babel.Feel.Dump` | Print every feel value to the log |
| `babel.SlowMo 0.25` | Global slow motion for frame-checking hits (`babel.SlowMo 1` resets) |
| `babel.AnimAudit` | Check Brawn's anim set for missing hit events, i-frames, parry frames and root motion |

## 60 fps

- `babel.Perf.Preset Low / Medium / Demo60 / High / Epic` sets the scalability, Lumen, shadow, TSR and fog settings. Demo60 applies on start; turn that off with `babel.Perf.AutoPreset 0`.
- `stat Babel` shows the game's own cost (character ticks, enemy brains, telegraphs, director, HUD, impact feedback).
- `babel.Perf.Report` prints the frame time and the live counts that cost the most.
- Every one of those scopes also shows in Unreal Insights (`-trace=cpu,frame,gpu`).

## Hit feedback

Every hit plays four layers on the same frame: the sound cue, a Niagara spark, a floor mark for heavy blows, and a short light flash. Blocks, parries, kills, enemy ground slams and boss phase changes each have their own look. The art goes in a **BabelImpactSet** on the game mode. With no art, every hit still gets a coloured flash (at most six at once).

## Real art guides

- [`Docs/AnimationPipeline.md`](Docs/AnimationPipeline.md): motion matching from the Game Animation Sample, Brawn from Tripo, moves polished in Cascadeur, montage notifies, and the anim set.
- [`Docs/KilnsArena.md`](Docs/KilnsArena.md): Fab/Megascans brick and stone, kiln fire, smoke and embers, lighting, the 60 fps budget, and the impact art.

## Controls

| Action | Keyboard / mouse | Gamepad |
| --- | --- | --- |
| Move | WASD | Left stick |
| Light attack (3-hit chain; hold to keep swinging) | Left mouse | RB |
| Heavy attack (hold to charge, release on the gleam) | Right mouse | RT |
| Discipline technique (spends breath) | Hold Left Shift + left mouse | Hold LB + RB |
| Dash (i-frames, charges) | Space | B |
| Sprint | Hold Space (after the roll) | Hold B |
| Block, tap to parry | Hold Left Shift | Hold LB |
| Lock on / off | Tab or middle mouse | Right stick click |
| Weapon art (special) | Q | Y / Triangle |
| Character sheet | C | View / Select |
| Skills 1-4 (in a fight) | 1, 2, 3, 4 | D-pad left, up, right, down |
| Pick a reward (between fights) | 1, 2, 3, 4 | D-pad |
| Reroll a reward screen (restock the Broker for gold) | R | X / Square |
| Drink the best healing draught | H | A / Cross |
| Use the selected belt item (bomb, elixir, ember) | T, or hold Left Shift + H | Hold LB + A |
| Move the belt selection (in a fight) | R | X / Square |
| At the Broker: move / buy or wear / sell / leave | 1 and 3 / 2 / H / 4 | D-pad left and right / up / A / down |
| Ultimate (when Wrath is full) | F | LT / L2 |
| Borrowed move | E | Left stick click |
| Pause menu | Esc or P | Menu / Start |
| Voice Ash, Hush, Gale (or cast book pages 1-3) | Z, X, V | Right stick flick left, up, right |
| Speak the word (or book page 4) | G | Right stick flick down |
| Monster manual (pauses; arrows turn pages) | M | |

Presses during recovery are buffered for 0.3 s, so a quick follow-up comes out as soon as it can.

## How combat works

- **Committed attacks.** Each attack has Windup, then the hit, then Recovery. You can't move, block or dodge until the chain window near the end of Recovery.
- **Light chain.** Brawn's light attack is a 3-hit chain (cut, back-cut, driving thrust). Pause longer than 0.6 s and it starts over. The pips above the action bar show the next hit.
- **Heavy attack.** Slow, costs more stamina, breaks guards, and has hyper armor: it can't be staggered during the wind-up (gold ring).
- **Stamina.** Attacks, dodges and blocked hits cost stamina. You can start an action with any stamina left and go negative, then wait longer for it to refill. Regen starts 0.8 s after the last spend and is slow while blocking.
- **Dodge.** 0.4 s roll, the first 0.28 s ignores hits. Locked on, you keep facing the target and the stick picks the dodge:
  | Dodge | Distance | I-frames | Recovery | Stamina | Use it to |
  | --- | --- | --- | --- | --- | --- |
  | Roll (forward, or any free dodge) | 100% | 100% | 100% | 22 | Pass through an attack |
  | Sidestep (left or right) | 75% | 85% | 70% | 85% | Slip a swing and stay in range to punish |
  | Backstep (back, or no stick) | 55% | 55% | 50% | 70% | Make space cheaply; it won't pass through much |
- **Movement.** Champions have weight: the first steps are quick and the last bit of top speed eases in; turns are tight when slow and wide at a run; reversing at speed plants a **pivot** (hard brake, fast turn) instead of skating; stops take a step or two. Locked on, strafing sideways is 88% speed and backing away 72%.
- **Stick and aim.** The stick has a radial dead zone and a response curve, so half tilt is a deliberate walk. Attacks aim at the enemy you're pushing toward (a 70 degree cone), not just the nearest one. The attack's step-in is magnetised: it carries you to striking distance of that enemy and no further.
- **Landing.** A hard landing costs a short beat (up to 0.18 s) before you can roll again.
- **Sprint.** Keep holding dodge after the roll to sprint at 145% speed for 14 stamina a second. Not while locked on; stamina doesn't refill while you run.
- **Block and parry.** Hold block to take 20% damage from the front and pay stamina instead. Run out and your guard breaks (long stagger). The first 0.18 s of raising the guard is a **parry**: no damage, and the attacker staggers for 1.1 s.
- **Poise and stagger.** Every hit removes poise (the gold line). At 0 you stagger and it refills. It regenerates after 2 s without being hit.
- **Riposte.** Hits on a staggered target deal 1.5x damage.
- **Damage.** `base + small die + stat modifier`, times any riposte bonus, then reduced by the target's resistance to that type (physical, crushing, mystical), always at least 1. The stat modifier is `(stat - 10) / 2`. Brawn's first light hit is `6 + 1d4 + 2 STR` = 9 to 12.
- **Hit feel.** Hit-stop on contact, knockback, and camera shake scaled by how big the moment is.
- **The rival** winds up 40% slower and shows a red ring plus a `!`. It reads your wind-ups after a 0.18 s reaction: it may dodge (better with DEX), block, or time a parry. It punishes your recovery, ripostes when you're staggered, strings 1-2 hit combos, mixes in heavies, and backs off when low on stamina. All of these are tunable on `BabelAIController`.

## The run: waves, then a rival, up the Tower

Until event-card floors exist, each of the 8 floors (Foundations, Kilns, Hanging Terraces, Hall of Scribes, Confusion, Stair of Stars, Unfinished Crown, Summit) is **2 waves of the floor's denizens** (3 from floor 5), then **a rival duel**. You start each floor at full health. Health carries from the waves into the duel, with 25% back when the last wave falls. The Summit is the rival alone. Each rival is one of the other six base champions, a level higher each floor, carrying augments from that floor's force and more gear. Their AI also gets sharper: faster reactions, more parries, more punishes.

**When a floor's last wave falls, the Tower teaches you.** Pick 1 of 3: a new skill for an empty slot on your bar, or another rank in a skill you already have. At least one new skill is offered while you have room. See "Skills" below.

After each rival win:
1. **Level up.** Even levels give +1 to your primary stat. Odd levels give a free point you assign (1-4 = STR, DEX, INT, LUCK).
2. **Choose 1 of 3 augments.** You are only offered augments you meet the stat requirements for. The floor's force (angelic, demonic, spirit) is favoured.
3. **Take the rival's spoils.** Pick 1 of 2 items, or leave them. Gear you can't equip yet goes to your bag, with the missing stats shown in red on the sheet.

Lose and the run ends (press 1 to climb again). Beat the Summit and the Architect hears your tongue.

## Champion select, pause and the run summary

The level opens on **champion select**: 1 and 2 page through the seven, 3 climbs, 4 picks at random. Each card shows stats, starting weapon and skill, dash count and the champion's intrinsic. The pick reloads the level with `?Champion=<Id>` (add `?Seed=<n>` for a repeatable run; turn `bChampionSelect` off on the game mode to skip the screen while testing).

**Esc / P / Menu** pauses: resume, restart the climb, choose another champion, or quit, with the full control list on screen. When a run ends (win or lose) a **summary** shows the floor reached, time, level, kills, rivals, gold, damage dealt and taken, biggest hit, crits, parries, ripostes, perfect dodges, dash strikes, borrowed moves and ultimates, then [1] climb again as the same champion or [2] choose another. The first half minute of floor 1 shows hints for the moves that aren't obvious.

## Flow: mobile melee

Dashes are built for chaining, like the slipperiest duelists in MOBAs and action games, while committed swings stay committed:
- **Dash charges.** 2 (3 at DEX 16+), each refilling in 1.8 s (1.2 s at DEX 20). A perfect dodge gives one back.
- **Chains.** A dash within 0.6 s of the last one costs 70% stamina, then 50%. Dash, dash, strike is a real line.
- **Dash strike.** Attack during a dash's recovery, or within 0.3 s after it, for a fast lunging strike (65% windup, +180 cm reach, +2 damage, +30% poise damage). The light chain carries on from its second hit.
- **Cancels.** Nothing cancels a swing before its hit frame. Once a light attack connects, its recovery can be cut into a dash or a skill (+6 stamina). A heavy that connects can be cut into a dash only. A dash's recovery can be cut into a strike, a skill or another dash.
- **Through bodies.** During a dash's travel you pass through other bodies, and the game knows who you passed (intrinsics use it).
- **Running attacks.** Attack at a sprint and the run goes into the blow instead of stopping dead. A light becomes a **running strike** (the longest reach of any light, +260 cm, 75% windup, +3 damage, +40% poise damage; the chain carries on from its second hit). A tapped heavy becomes a **running heavy**, shoulder first: hyper armor through the wind-up, +320 cm reach, 1.5x knockback and poise damage, but 20% more recovery, so a miss leaves you open. Sprint in, choose: quick poke or the committed charge.

Rivals use it too: from mid range with two dashes they dash in and strike out of it, and a threat mid-combo can be dashed out of once their hit has landed.

## Borrowed moves

**Riposte a champion and you take their best move** (their ultimate, else their weapon art, else a skill), cast with **E / left stick click**. It's one use at half stamina with no cooldown, played with your own body's cast animation. Rivals do the same to you, and they use what they borrow.

## Intrinsics: each champion's trait

| Champion | Intrinsic | What it does | Feeds on |
| --- | --- | --- | --- |
| Bard of Cards | Full House | Three different moves in a row (light, heavy, dash strike, art, skills) complete a hand. The next hit adds 2d6 and takes 2 s off every cooldown. A repeat throws the hand in | A full skill bar, cooldown reduction |
| Slippery Silhouette | Through the Gap | +1 dash. Dashing through an enemy marks it. A dash strike on a mark adds 1d10 and gives a dash back. Kills refill every dash | DEX, crit range, kill rewards |
| Brawn Sterkfoot | Momentum | Dashes and hits build up to 5 stacks (+1 damage each). After a skill, the next dash within 1.5 s is free. At 5 stacks the next heavy spends them all for +1d6 each | Fast weapons, short cooldowns, heavies |
| Aurene | Wild Growth | When an afflicted enemy dies, its burn, chill, sunder and bleed spread 4 m. Area skills heal 2 per enemy caught | Status weapons and augments, big areas |
| Prong | Tongue-Thief | Parries steal too, not just ripostes. Borrowed moves last two casts, gain +2 and +1 die, and each cast takes 3 s off your skills | Parry timing, INT, strong rivals |
| The Fizz | Overcharge | A skill within 2.5 s of another is a weave: no stamina, +1 die. Three weaves turn the next dodge into a blink (further, untouchable the whole way) | A full skill bar, cooldown reduction |
| Lizard | Cold Blood | Dashes body-check whoever you run into (knockback, 20 poise). Below 40% health: 12% lifesteal and half poise damage taken | Max health, armor, lifesteal |

The HUD shows the live state over the skill bar (hand size, momentum, weave count, marks, cold blood). The dash pips sit above the stamina orb, and the borrowed move sits left of the skill bar.

## Crossroads: each champion's own talent forks

At levels 3, 5 and 7 the climb stops at a fork: two roads, both bending your champion's intrinsic, and you keep the one you take for the rest of the run. It comes first in the reward queue, the sheet (C) lists the roads taken and the next fork, and rivals take roads too.

| Champion | Level 3 | Level 5 | Level 7 |
|---|---|---|---|
| Bard (Full House) | Short Deck (2-move hands, 1d6) / High Roller (4-move hands, 4d6) | Forgiving Table (repeats don't break a hand) / All In (a hand refills a dash, +2 s cooldowns) | House Edge (the cash-in rolls max) / Encore (the next hand starts with that move) |
| Silhouette (Through the Gap) | Long Shadow (8 s marks) / Deep Cut (d20 cash-in, 3 s marks) | Ghost Step (+1 dash) / Opportunist (any hit cashes a mark for 1d6) | Clean Exit (cash-ins give 2 dashes) / Coup de Grace (double die under half health) |
| Brawn (Momentum) | Juggernaut (holds 8) / Hot Start (every fight starts full) | Rolling Thunder (+2 per stack, falls twice as fast) / Second Wind (3 s free dash, builds 2) | Wrecking Ball (the big heavy keeps half) / Avalanche (d10s instead of d6s) |
| Aurene (Wild Growth) | Wide Roots (7 m spread) / Deep Roots (+1 stack spread) | Green Mend (4 heal per enemy) / Thorned (+1 damage per affliction) | Bloom (heal 3 per enemy reached) / Rot Bloom (spreads add 2 bleed) |
| Prong (Tongue-Thief) | Silver Tongue (3 casts) / Sharp Tongue (+3, +1 die) | Rote (5 s off skills) / Echo Step (a dash back) | Polyglot (no stamina) / Last Word (the last cast rolls max) |
| Fizz (Overcharge) | Long Fuse (4 s weave window) / Short Circuit (blink after 2 weaves) | Arc Flash (+2 dice per weave) / Blink Strike (+1d12 after a blink) | Feedback (each weave -1 s cooldowns) / Ley Runner (blinks refund a dash, +1 dash) |
| Lizard (Cold Blood) | Thick Hide (below 55%) / Cold Snap (below 30%, 22% lifesteal) | Ram (body-checks refund the dash) / Tail Sweep (body-checks chill 2) | Iron Scales (quarter poise damage) / Predator (+1d6 while cold) |

Every road is a change to one tuning struct the intrinsic reads, so the rules are data and unit tested (`Progression/BabelCrossroads`).

## Cast animations for every ability

Every special move (weapon arts, all 40 skills, ultimates and borrowed moves) has a **cast style**: overhead, slam, sweep, thrust, throw, draw, point, channel, roar, stomp, vanish or charge. A move can name one, or it's picked from its kind and the weapon family: a volley is a bow draw, a staff point or a dagger throw, and a nova is a stomp for claws and a channel for a staff. All 7 ultimates name their own.

The montage is picked in this order: the skill's own override, then the anim set's `CastByStyle` clip, then its `SkillByKind` clip. That means 12 clips per weapon family cover every ability in the game. With no clip, the cast still reads. `BabelCast::Evaluate` gives a pose (lean, twist, crouch, arm raise, reach, both hands, stretch) that eases in through the windup, snaps through the release with an overshoot, holds the follow-through, then settles. The anim instance exposes `CastStyle`, `CastPhase` and `CastPose` for the AnimBP to blend additive poses, and the procedural rig drives the body from the same pose on greybox bodies. The anim instance also exposes `DashChain`, `DashCharges`, `bDashStrike` and `bHasBorrowed`.

## Gold, the Broker and building your champion

A run should feel like a build coming together, so every floor now pays out and every floor ends at a shop.

**Gold.** Kills pay a bounty by threat (elites pay a premium, summoned adds pay 1 so you can't farm a summoner). Clearing a wave pays, and beating a rival pays most. A kill streak (reset when you're hit) adds to each bounty if you carry streak-bounty talismans. **Interest:** when the Broker opens you earn 1 gold per 10 you're holding, up to 8, so saving is a real choice against buying now.

**The Broker** comes last in each floor's rewards. It's a full shop screen with a cursor: 1 and 3 move it, 2 buys (or wears a packed item), H sells from your pack, R restocks the shelves for gold (8, then 14, 20, ...), and 4 leaves. Buy as much as you can afford.

**No visit has everything.** A different keeper minds the table each time, stocks deep on one shelf and thin on the
rest. Restocking keeps the keeper. The same keeper twice in a row is rare.

| Keeper | Deep on |
|---|---|
| The Arms Dealer | four forged pieces and the blind lot |
| The Apothecary | five bottles |
| The Charmwright | four talismans: upgrades for what you carry first |
| The Wayside Temple | one blessing from each tier you can reach, priced by rarity (60 / 110 / 180 / 280, +10 a floor) |
| The Reliquary (floor 3 on) | two vault relics, and the rack's pieces roll rarer |

Everyone else gets one forged piece, one talisman, a healing draught, one service and sometimes a relic. Every keeper
sells a **Fate Token**: +1 reroll for the rest of the climb, 45 gold then +15 each.

**LUCK** is your fortune: +3% gold find per point over 10 (up to +30%, on kills and bounties), rarer forged drops,
richer shops (rarer rack pieces, more blind lots, a better chance at an open vault), the Temple and the Reliquary
more often, and augment offers leaning to rarer tiers. The character sheet shows it under FORTUNE.

The shelves:
1. **Arms:** forged gear (after the first piece, never Common) and maybe the **blind lot**, an unidentified item rolled rarer than the rack that you only see once it's paid for.
2. **Talismans:** something that finishes a recipe you've started, then components or finished pieces.
3. **Supplies:** always a healing draught first. Supplies stay on the shelf until your belt is full.
4. **Services:** one of the physician (half your health now), a **Tome** (+1 stat point, dearer each time), a **Lesson** (a skill gains a rank), a **Blessing** (an augment you qualify for, priced by its tier) or a chance to swap your ultimate; the Temple's tiered blessings; and the Fate Token.
5. **The vault:** luxury relics (below).

Below the shelves sits **your pack**: everything in your backpack and your talismans, each with its sell price. A detail panel shows the full text of whatever the cursor is on.

**Items (Diablo-style).** Every piece of gear that drops or sits on the rack is **forged** from a catalog base: it rolls a rarity, affixes that grow with the floor, and, for legendaries, one power.

| Rarity | Affixes | Power | Rack price on floor 1 |
| --- | --- | --- | --- |
| Common | 0 | - | about 40 |
| Rare | 1 | - | about 90 |
| Epic | 2 | - | about 180 |
| Legendary | 2 | 1 | about 320 |

There are 27 affixes. Prefixes say what it's made of (Mighty, Nimble, Learned, Fortunate, Bronzed, Lapis-inlaid, Rooted, Hale, Searing, Rimed, Serrated, Cleaving, Thundering). Suffixes say who it was made for (of the Leech, of Thorns, of the Hare, of Second Breath, of the Scholar, of the Wellspring, of the Coin, of Wrath, of the Keen Eye, of the Headsman, of Ripostes, of Foresight, of the Bounty, of Echoes). Each affix can only roll on the slots that make sense for it. There are 13 legendary powers. Each one changes how you fight: Kilnheart (heavies quake twice), The Patient Seal, Wirewalker's Coil, Riverbed Treads, The Flayer's Mark, Crown of the Second Verse, Loaded Bones, The Glutton's Cleaver, Mirrorhide, Grave Patience, The Usurer's Ledger, The Red Crown and The Last Wall.

**Items live between stats.** Every affix leans on a stat, and the item asks for that stat on top of its base requirement. A STR greatsword "of the Scholar" needs STR and INT. Every legendary power asks for two stats. Gear you can't wear yet goes to your pack until you can.

**Drops.** A rival's spoils are two forged pieces, rolled a step rarer than the rack. Deeper floors, rivals, the blind lot and LUCK (+4% per point over 10) all push rarity up. Rivals wear forged gear too. Elites have a 20% chance to drop a consumable straight onto your belt.

**Backpack.** It holds 4 items, plus 1 per STR modifier point (STR 16 carries 7), and never fewer than 3. When it's full, gear you can't wear is sold for you, and the log says so. At the Broker you can sell pack items for a third of their rack price, or wear them.

**Sets.** The four original sets keep their bonuses. Four new hybrid sets each ask for two stats on every piece, and their bonuses are data (`Data/BabelSets`):

| Set | Stats | 2 pieces | 4 pieces |
| --- | --- | --- | --- |
| Kilnwright's Regalia | STR + INT | 20% burn, +10 armor | heavies quake twice, shatter chilled foes, fireproof |
| Lapis Choir | INT + LUCK | skills 12% faster, +12 ward | echoes hit for 80%, runed skills +3, skills cost 15% less |
| Foxglove Silks | DEX + LUCK | +8% speed, wider perfect dodge | light blows arc, 20% bleed, bursting afterimages |
| Usurer's Finery | LUCK + STR | +25% gold, streak bounty | crit range +1, crits refund the dodge, first hit rolls max, +5 interest cap |

**The belt (consumables).** It has 3 slots, or 4 at DEX 15, and each slot holds a stack. H drinks your best healing draught. Draughts share a 6 s cooldown, and each one you buy costs 8 more than the last, so healing competes with power for your gold. T uses the selected item, and R in a fight moves the selection. Every climb starts with one Clay Draught.

- **Draughts:** Clay Draught (30%), Kiln-Fired Draught (60% and 40 stamina), Honeyed Wine (15% and lifesteal for 15 s).
- **Elixirs:** Whetstone Oil (+3 per hit, 30 s), Lapis Unguent (+30 defenses), Gambler's Tincture (crit on 18+), Bull's Blood (unstaggerable and a shield), Quicksilver (speed and stamina).
- **Throws** (no wind-up): Kiln Flask (fire and burning ground), Rime Salts (a wide chill), Thunder Jar (crushing knockback).
- **Wrath Ember** (+50 Wrath) and the **Phoenix Plume**: it waits on the belt and burns instead of you the first time you'd die, and you rise at 40%.

**The vault (luxury relics).** One relic sits on the vault shelf each visit, priced 220 to 400 gold plus 15 per floor. Relics take no augment slot and no talisman room, so gold you saved becomes a second build engine. Two of them bend the economy: the Crown of the Usurer (+30% gold, +10 interest room) and the Broker's Thumb (20% off the shelf). The rest are engines: Heart of the First Kiln, The Seventh Choir Stone, Gilded Fate, The Courier's Last Letter, Tongue of Seraphs, Contract in Blood, The Architect's Rule and the Ember of Old Grudges.

**How the money flows.** A floor pays roughly 150 gold early and 250 late, about 1,400 in a full climb. Draughts (40 and up), talismans (25 to 130) and rack gear (40 to 350) compete for it every visit. Interest rewards holding up to 80 (more with relics), and the vault rewards saving well past that.

**Talismans** (6 slots). Cheap components give small stats now. Two components plus a recipe price become a finished talisman with a signature effect. When you buy a finished one, matching components you carry are consumed and their cost is knocked off the price. Rivals shop too: they arrive with a talisman budget that grows each floor.

| Finished talisman | Recipe | Effect |
| --- | --- | --- |
| Siege-Breaker's Charm | Bronze Bracer + Iron Nail + 40g | Every hit has a 15% chance to stagger outright. |
| Leech Idol | Clay Flask + Fox Tooth + 45g | Heal 8% of all damage you deal. |
| Thornwall Aegis | Thorny Vine + Iron Nail + 35g | Melee attackers take 8 damage. +12 armor. |
| Kiln Heart | Ember Coal + Clay Flask + 40g | 20% burn chance, +25 max health, and burning ground can't hurt you. |
| Scholar's Astrolabe | Reed Quill + Lapis Bead + 45g | Skills and weapon arts come back 15% faster. +1 INT, +12 ward. |
| Reaper's Crescent | Fox Tooth + Bronze Bracer + 50g | Your swings splash 35% of their base damage onto enemies near the one you hit. |
| Gambler's Purse | Copper Coin + Weighted Knucklebone + 30g | +30% gold, and +2 gold per kill for every kill in your streak. |
| Hunter's Sandals | Fox Tooth + Copper Coin + 30g | +12% move speed and +1 DEX. |
| Executioner's Ledger | Reed Quill + Weighted Knucklebone + 50g | Hits on enemies under 25% health add 1d8; crit on 19+. |
| Frostglass Lens | Lapis Bead + Clay Flask + 40g | 20% chill chance; heavies shatter chilled targets for 1d8. +8 ward, +15 health. |
| Wrathstone | Ember Coal + Bronze Bracer + 45g | Wrath fills 40% faster. 10% burn chance, +1 STR. |
| Pilgrim's Lantern | Lapis Bead + Weighted Knucklebone + 40g | Enemy telegraphs last 15% longer and perfect dodges come easier. |
| Bramble Crown | Thorny Vine + Fox Tooth + 40g | Hits have a 20% chance to bleed; attackers take 5 damage. |
| Tithe Plate | Copper Coin + Clay Flask + 35g | Every kill heals 6 and pays a little more. |

**Ultimates and Wrath.** At level 4 you choose an ultimate (1 of 3, gated by stats). Wrath fills as you deal damage and faster as you take it, so a losing fight builds toward a comeback. At 100 the ring under your health orb pulses: press F (LT) to unleash it, with a short slow-mo beat. Rivals get ultimates from level 4 too and fire them when you're staggered or recovering.

| Ultimate | School | What it does |
| --- | --- | --- |
| Tower Fall | Might | A huge crushing slam that staggers everything around you |
| Chorus of Tongues | Arcane | Everything near you staggers and is chilled |
| Ascendance | Might | 10 s: +4 per hit, no stagger, 15% lifesteal, faster; heals 25 now |
| The Last Word | Shadow | Blink behind your target: 10 + 2d10 plus 30% of its missing health |
| Fortune's Ledger | Fortune | 8 s: crit on 14+ and +3 per hit |
| Gilded Cage | Fortune | A 4 s zone that chills, sunders and grinds |
| Stampede of Shades | Shadow | An untouchable charge down the arena |

New passive effects behind all of this: lifesteal, thorns, bash (stagger chance), cleave (splash), swiftness, gold find, streak bounty and wrath gain. They stack through the same augment code path, so augments and talismans show up together in the modifier stack on the character sheet, and the sheet now lists your talismans, gold, streak and ultimate.

## Enemies: telegraphed, heavy, dodgeable

Enemies fight like Hades: every attack shows its shape on the ground first, fills up, flashes, then lands hard, then leaves the enemy open.

**Fewer, better fights (the encounter director)**

Waves no longer arrive all at once. Each wave is a threat budget, planned and paced like Hades:
- **Roles.** Every enemy has a job, read from its kit: **Brute** (slow, tough, frontline), **Skirmisher** (fast, charges and leaps, hits and runs), **Ranged** (keeps its distance), **Controller** (novas, crosses, vortexes), **Summoner** (kill it first) and **Elite**.
- **Planned order.** Frontline first, support behind it, the elite last as the wave's crescendo. Every wave of two or more has a melee enemy.
- **Small opening.** Two enemies open a wave (three from floor 5). The rest wait in reserve.
- **Field cap.** Reinforcements only come in while the threat on the field is under the cap (3 on floor 1, +1 every two floors, at most 7), at most one every 3.2 s on floor 1 (2 s late). When the field is down to one enemy the next comes straight away, so there's no dead time.
- **Composition rules on the field.** Ranged never outnumber melee, one summoner, one elite, and a controller per 3 threat of cap.
- **Spawn spots by role.** Brutes rise 5 to 7.5 m from you and walk in; shooters rise 8 to 11 m away. Every spawn shows a violet circle for 1.2 s, with a sound.
- Tunables on the game mode: `FieldThreatScale` (raise it for a Diablo-style horde), `WaveBreather`, `MaxAliveEnemies` (7).

**How they move and choose**
- **Slots.** Enemies spread out around you instead of piling up. Two come from the same side (a 100 degree arc), three take 200 degrees, four or more surround you. Slots are handed out in the order bodies already stand, so nobody crosses the circle.
- **Waiting their turn.** Only a few enemies may wind up at once (attack tokens). The rest **hover just outside reach**, facing you and drifting sideways, so you can see the threat coming. Whoever gets a token closes in.
- **Weight.** Movement intent is smoothed per role: brutes lumber into a turn, skirmishers dart. Near you they face you and strafe; far away they run.
- **Variety.** The attack used last is a third as likely next time, and attacks whose range fits the distance are preferred.
- **Pressure.** After recovering, skirmishers hop back out of reach (hit and run). Brutes (25%) and elites (45%) sometimes press straight into their next attack, which is still telegraphed.

**Reading telegraphs**
- **Red** shape: block, parry (strikes only) or dodge.
- **Orange** shape: unblockable. Dodge it or step out. (Stonewall lets you block it for triple stamina.)
- **Gold rim** and gold attack name: hyper armor. You won't interrupt this one.
- **Ring with a green inner edge:** the hole is safe. Step in, or get out past the edge.
- **Thin pale lines:** projectiles are about to fly along them.
- **Violet circle:** something is about to rise there.
- The enemy crouches and swells during the wind-up and **flashes white just before it lands**. Its attack name shows over its head. After it lands, its bar says **open**: that's the punish window.

**Ways to answer, by build**
- **Dodge** through anything. Dodging in the first 0.2 s before a hit is a **perfect dodge**: the world slows, you get stamina back, and Slipstream, Afterimage and Perfect Read pay out.
- **Interrupt.** Break an enemy's poise during its wind-up and the attack is cancelled ("INTERRUPTED"). Heavy and crushing builds do this.
- **Parry** strikes and projectiles. A parried projectile is destroyed; with **Mirror Ward** it flies back for double damage.
- **Read.** **Foresight** (INT) makes telegraphs last 20% longer and stacks.
- **Bait.** Chargers that hit a wall or pillar are stunned. Afterimages burst where you were.
- **Punish.** **Punisher** adds 1d6 to hits on an enemy in recovery.
- **Hazard Walker** ignores burning ground.

**The twenty enemies** (`Data/BabelEnemyCatalog.cpp`)

| Force | Enemy | Signature attacks |
| --- | --- | --- |
| Kiln | Kiln Thrall | Brick Swipe (cone), Mould Slam (lane, crushing) |
| Kiln | Brick Hurler | Lobbed Bricks (3 circles that land in sequence), Shove |
| Kiln | **Kiln Brute** (elite) | Kiln Leap (jumps onto your spot), Shockwave (ring, safe hole), Furnace Cleave (unblockable cone) |
| Angelic | Choir Lancer | Judgement Charge (unblockable lane charge), Spear Thrust |
| Angelic | Halo Warden | Halo Nova (ring: stand at its feet), Sunburst (punishes standing at its feet) |
| Angelic | Seraph Archer | Volley of Light (3-shot fan, parryable), Judgement Beam (long lane) |
| Demonic | Ember Imp | Spit Cinder (homing), Cinder Dive (leap, leaves fire) |
| Demonic | **Brimstone Hulk** (elite) | Brimstone Rain (7 circles around you, leaves fire), Hellfist, Molten Charge |
| Demonic | Chain Fiend | Chain Lash (long lane), Chain Whirl (unblockable spin) |
| Spirit | Ancestor Shade | Grave Step (vanishes, reappears behind you, cone), Wail (ring) |
| Spirit | Wisp Mother | Wisps (slow homing fan, overshoots a late dodge), Lantern Burst |
| Spirit | Root Totem | Doesn't move. Rootsnap (circle under you), Thorn Ring |
| Kiln | Slag Golem | Slag Cross (4 spokes, leaves fire), Slag Saltire (the same as an X), Slag Fist |
| Kiln | **Kiln Overseer** (elite) | Crack the Whip (calls 2 thralls), Whip Lash (drags you in, bleeds), Overseer's Stomp (ring) |
| Angelic | Censer Bearer | Incense Pull (pulls you in, then bursts: walk out, then dodge out), Censer Swing |
| Angelic | **Throne Wheel** (elite) | Wheel of Eyes (6 spokes), Ophanim Rain (6-circle barrage), Gaze of Judgement (big pull) |
| Demonic | Hellhound | Lunge (short fast charge, bleeds), Bite. Fragile, comes in packs |
| Demonic | Pit Summoner | Open the Pit (calls 2 imps), Hellbolt (burning bolt) |
| Spirit | Mire Hag | Drowning Pull (pull, chills), Bog Drop (circles that leave cold mud) |
| Spirit | **Stone Guardian** (elite) | Glyph Cross, Glyph Saltire (plus, then X), Ground Ring |

**New patterns**
- **Spokes (Cross):** lanes radiate from the enemy. They never track you, so find the gap between two spokes and stand in it.
- **Pulls (Vortex):** the circle at the enemy's feet drags you in while it fills, harder near the end. The pull is slower than you walk, so walk out, or dodge out (i-frames break the pull).
- **Summons:** violet circles show where the help will rise. Interrupt the call (poise damage) and no one comes. Kill the caller first.

**Elite affixes (Diablo style).** From floor 2, elites roll an affix, and from floor 5 they roll two. From floor 4, the odd regular enemy is a "champion" with one affix and 60% more health. Affixes show as coloured words under the enemy's bar.

| Affix | What it does | How to answer |
| --- | --- | --- |
| Molten | Hits burn; it dies into a pool of fire | Hazard Walker, or don't finish it in melee |
| Frozen | Hits chill; it dies into a frost ring | Stand in the hole at its feet, or get out |
| Vampiric | Heals 8% each time an attack lands | Dodge everything; burst it down |
| Hasted | Moves 30% faster, attacks more often (telegraphs stay as long) | Interrupt it; keep a dodge ready |
| Shielded | +40 to every defense, 50% more poise | Sunder and bleed ignore its armor |
| Mortar | Adds a lobbed 3-circle barrage | Keep moving at range |
| Teleporter | Adds a blink behind you | Turn and parry the cone |
| Splitter | Splits into two lesser enemies on death | Save an area skill for the split |
| Vengeful | Explodes where it dies after 1.2 s (unblockable) | Walk away from the body |

Only 2 enemies may wind up at once (3 from floor 5); elites always may. This keeps crowds readable. Every attack has at least a 0.5 s telegraph and a 0.5 s recovery, and a test enforces it.

## Skills: start with one, learn the rest on the climb

Every run starts with **one weapon and one skill**: Brawn has Ground Slam, the Bard has Loaded Toss, Silhouette has Fan of Knives, Aurene has Glyph of Babel, Prong has Ember Lance, the Fizz has Frost Nova, and Lizard has Leap Strike. Everything else is learned on the way up, Diablo style:

- **Skill bar:** 4 slots on 1-4. Slot 1 is your starting skill, and each floor's shrine can fill another.
- **Requirements:** you're only offered skills your stats qualify for, so where you put stat points decides which moves you can learn. Cross-school skills (Chain Hook, Blink, Caltrops, Gambler's Gambit) ask for two stats.
- **Ranks 1-5:** each rank adds damage, shortens the cooldown and widens the area (or lengthens a buff).
- **Runes:** at rank 3 you pick one of the skill's two runes, and it's locked in. A rune changes how the skill plays, not just its numbers (Aftershock echoes, Molten Ground leaves fire, Split Lance fans out, Chain Hook's Iron Grip sunders).
- **Rivals climb too.** Each rival has taken one skill pick per floor behind them, runes included, and its AI uses them: buffs before engaging, leaps and blinks to close distance, big hits on a staggered target.

| School (stat) | Skill | Kind | What it does | Runes |
| --- | --- | --- | --- | --- |
| Might (STR) | Ground Slam | Burst | Crushing slam around you, big poise damage | Aftershock (hits again for half), Molten Ground (burns 2.5 s) |
| Might | War Cry | Buff | +2 to every hit and +20 defense for 6 s | Battle Trance (no stagger), Rallying Cry (heal 15, +2 s) |
| Might | Leap Strike | Leap | Untouchable arc onto your target, slam on landing | Meteor (bigger, burns), Spring Heel (+200 range, -3 s) |
| Might + DEX | Chain Hook | Lane | Drags everything it catches to your feet | Iron Grip (2 sunder), Gutting Hook (+2, 2 bleed) |
| Arcane (INT) | Ember Lance | Projectile | Hard-hitting fire bolt that burns | Split Lance (3 in a fan), Seeking Flame (homing, -1 s) |
| Arcane | Frost Nova | Burst | Chills everything around you | Deep Freeze (bigger, -2 s), Shatterpoint (+4, poise break) |
| Arcane | Glyph of Babel | Zone | A word on the floor under your target that hurts for 3 s | Unstable Glyph (twice), Warding Glyph (heal per enemy) |
| Arcane + DEX | Blink | Blink | Reappear behind your target with a small burst | Displacement (big chilling burst), Phase Step (-2 s, stamina) |
| Shadow (DEX) | Fan of Knives | Burst | A ring of knives that bleeds | Razor Storm (second fan), Serrated (2 bleed) |
| Shadow | Smoke Bomb | Buff + burst | Chilling smoke; 25% faster and crit on 17+ for 4 s | Vanish (+40 defense), Choking Smoke (lingers) |
| Shadow + LUCK | Caltrops | Zone | Spikes around you, bleeding anyone who walks in for 4 s | Barbed (always bleeds), Wide Scatter (bigger, longer) |
| Shadow | Piercing Lunge | Thrust | Hyper-armored coil, then a 2d6 lunge | Hamstring (chill), Heartseeker (+4, poise) |
| Fortune (LUCK) | Loaded Toss | Projectile | Three bone dice, each rolling a d12 | Double Sixes (five dice), Weighted Bones (+3, d8: steadier) |
| Fortune | Wheel of Fortune | Buff | Crit on 16+ for 6 s | Jackpot (+2 per hit), Lucky Streak (+3 s, heal 10) |
| Fortune | Wild Card | Ring | A ring of cards rolling a d20; the middle is safe | Stacked Deck (+4, d12), The House Always Wins (cooldown and stamina per hit) |
| Fortune + DEX | Gambler's Gambit | Blink | Appear behind your target and cut for 2d8 | Double or Nothing (second cut), Pickpocket (stamina per hit) |
| Might + DEX | Whirlwind | Burst | Two spins, each clipping everything around you | Blade Cyclone (wider, bleeds), Unstoppable (hyper armor, stamina per hit) |
| Might | Earthsplitter | Lane | A long fissure that crushes and sunders 2 | Faultline (stays open 2.5 s), Titan's Reach (+300 range, +3) |
| Might | Bull Rush | Dash | Hyper-armored charge that bowls everyone over | Trample (+60 poise), Gore (+2, 2 bleed) |
| Might | Iron Skin | Buff | +45 defense and no stagger for 5 s, 15% slower | Bastion (heal 20), Thornmail (no slow, +2 per hit) |
| Arcane (INT) | Arc Bolts | Projectile | Three curving bolts | Storm (five bolts), Static (cooldown back per hit) |
| Arcane | Call the Kiln Star | Zone | Long warning, then a burning 2d8 crater at your target | Starfall (second star), Cold Star (chills, -3 s) |
| Arcane | Frost Orb | Projectile | A slow orb that chills 2 | Shatter (+4, poise), Seeking Frost (homing) |
| Arcane | Lapis Ward | Buff | +30 defense for 6 s and 20 stamina back | Mirror Ward (pushes enemies away), Scholar's Focus (crit 18+, +2 s) |
| Shadow (DEX) | Shadow Step | Blink | Appear behind your target with a short cut | Backstab (+4, 2 bleed), Phantom (-2 s, stamina per hit) |
| Shadow + LUCK | Eviscerate | Thrust | A vicious double thrust that bleeds | Exsanguinate (3 bleed), Bloodletter (heal per hit) |
| Shadow | Star Volley | Projectile | Five fast throwing stars that stack bleed | Tight Grouping (all into one), Homing Stars (+2, homing) |
| Shadow + LUCK | Death Mark | Buff | Crit on 17+ and +2 per hit for 5 s | Executioner (+2 more), Swift Hunter (+20% speed, +2 s) |
| Fortune (LUCK) | Rain of Coin | Zone | Gold rains on your target for 3 s, a d6 per coin | Tithe (heal per coin), Gilded Storm (bigger, longer) |
| Fortune + DEX | Snake Eyes | Thrust | A lunge that rolls 2d12 | Weighted Bones (+5, d8s), Snake Venom (2 sunder) |
| Fortune | Lucky Charm | Buff | Heal 12, 25 stamina, crit on 18+ for 5 s | Four-Leaf (heal 15 more), Horseshoe (+25 defense) |
| Fortune + STR | Loaded Quake | Lane | A shockwave rolling 3d6 crushing | Roll Again (second wave), Crooked Die (d8s) |

Skills hit like heavies and can't be parried: you dodge them. Art Mastery shortens skill cooldowns too. War cries, smoke and the wheel show on the HUD above your stats with their time left.

## Weapon arts

Every weapon family has a special move on **Q** (gamepad **Y**). It's big, committed and on a cooldown, and it answers a situation: a crowd, a charger, an enemy that turtles. You need at least Trained in the weapon to use it. Expert training cuts the cooldown by 15% and Master by 25%, and Art Mastery stacks on top. The rival uses its art too, especially on a staggered target.

| Weapon | Art | What it does |
| --- | --- | --- |
| Greatsword, khopesh (steady blades) | Kiln Cleave | Wind up with hyper armor, then a full spin |
| Daggers, sickle (quick blades) | Shadow Step | Dash with i-frames, cutting everything you pass |
| Maul, flail (blunt) | Earthsplitter | A crushing shockwave races down a lane |
| Spear, glaive (polearms) | Skewer | A lunging thrust that applies 2 sunder |
| Staves, wands, tome (focus) | Arcane Volley | Three seeking bolts |
| Card decks | Fifty-Two Pickup | A fan of five cards, each rolling its own dice |
| Bows, thrown | Barrage | Four quick shots |
| Lyre (instruments) | Discord | A chilling ring around you, with a safe hole |
| Claws (natural) | Tail Sweep | A heavy sweep that throws everything back |
| Unarmed | Shoulder Charge | Barrel forward |

## Status effects

| Status | Effect | Sources |
| --- | --- | --- |
| **Burn** | 1 damage per stack every 0.5 s for 3 s, up to 3 stacks | Ember Flail, Kindling, Ember Imp, Brimstone Rain |
| **Chill** | 35% slower, wind-ups 25% longer (easier to read and interrupt) | Frost Sickle, Lyre, Frostbite, Discord, Wisps, Wail |
| **Sunder** | -15 to every defense per stack, up to 3 | Obsidian Glaive, Scribe's Tome, Skewer, Choir Lancer, Kiln Leap |
| **Bleed** | Stacks; the 5th stack bursts for 4 + 2d6, ignoring defense | Hooked Khopesh, Sling of Ur, Hemorrhage, Chain Lash |

Statuses land on clean hits only (not blocks or parries). Burn and bleed kills are credited to whoever applied them.

## Stats, gear and augments

- **Champions** (`Data/BabelCatalog.cpp`): all seven base champions from the design doc, with their stat spreads, starting kits and weapon training. Brawn is STR 17 / DEX 14 / INT 10 / LUCK 12 with a greatsword (9 + 1d6) at Blades: Expert.
- **Stats** run 8-20 with a modifier of (score - 10) / 2. STR adds poise defense and HP per level, DEX stamina and regen, INT ward, LUCK widens the crit range at 16.
- **Weapons** have a shape: steady (high base + small die), quick (low base, many hits, twin daggers strike twice) or swingy (no base, big dice). The light chain and heavy attack are built from the weapon. Focus weapons, cards and bows reach 5 m in a narrow line as a stand-in for projectiles.
- **Training:** Untrained -2 and slower, and no heavy attack. Trained +0. Expert +1 and one die step up. Master +2.
- **Defense:** Armor vs physical, Poise vs crushing, Ward vs mystical. Each cuts damage by R / (R + 100), so 50 = 33% and 100 = 50%. Mystical ignores armor.
- **Crits:** a hidden d20 per hit crits on 20 for 1.5x. LUCK 16+ and Keen Edge widen it.
- **Gear:** 9 slots (main hand, off hand, head, chest, hands, feet, relic, 2 trinkets), every piece with stat requirements. Armor heavier than you're trained for costs 25% stamina regen.
- **Sets:** Seraph's Vigil, Infernal Contract, Ancestor's Breath and Ziggurat Bronze, each with 2-piece and 4-piece bonuses.
- **Status weapons:** Frost Sickle, Ember Flail, Obsidian Glaive, Hooked Khopesh, Scribe's Tome, Bone Dice, Lyre of Babel, Sling of Ur.
- **Skill augments:** Bloodrush (kills take 2 s off every cooldown), Rune Resonance (+2 on runed skills), Echo Chamber (echoes hit for 80%), Follow Through (after a skill, 2 lights add 1d6), Quick Study (shrines offer 4 skills), Wellspring (-30% skill stamina), Keen Mind (skills crit 2 lower).
- **Rerolls:** press **R** (gamepad **X**) on an augment, skill or gear screen to roll it again. You start a run with 1 plus your LUCK modifier, and earn one more for every rival you beat.
- **Combo and status augments:** Kindling, Frostbite, Hemorrhage, Shatter (heavies on chilled targets add 1d8 and break the chill), Executioner (+1d8 under 25% HP), Momentum (+1/+2/+3 through a light chain), Art Mastery, Opportunist (+1d4 per status on the target).
- **Augments:** every dice augment from the design doc (Loaded Die, Second Chance, Weighted Dice, Sixes Explode, Snake Eyes, Heavy Hand, Brutal Rolls, Quick Hands, Perfect Read, Spellblade, Gambler's Edge, Juggernaut's Fortune, Tower's Favor), plus combat and stat augments. The spell-only ones (Arcane Dice, Echo Cast, Trickshot Scholar) are listed but not offered until spells exist.
- **Readable power:** the character sheet (C) shows hit range, average and DPS per attack, crit chance, each defense with its % and effective HP, all gear and set progress, augments, and the modifier stack that explains every number. Every hit's popup shows its dice, e.g. `CRIT 24 PHYSICAL (9 + [6] + 4) x1.5  6! +1`.

## Sound design

Every sound is a **cue** (`EBabelSoundCue`, 33 of them) that code asks for by meaning: footstep, heavy swing, crushing hit, parry, unblockable telegraph and so on. `UBabelAudioSubsystem` decides what plays.

- **Works with no assets.** A built-in synth (`BabelSynth`) renders a placeholder for every cue: thumps with pitch sweeps, filtered noise whooshes, metallic rings for parries and blocks, dice clicks, a war drum for a new wave and a gong when it's cleared. Each cue has four variations.
- **Your sounds replace it cue by cue.** Make a `BabelSoundSet` data asset, fill any cues you have (several variations each), and set it as **Sound Set** on the game mode. Empty cues still use the synth until you turn off `bSynthFallback`.
- **No machine-gunning.** Random variation (never the same one twice in a row), random pitch, a minimum gap per cue, and a cap on how many of a cue can play at once.
- **Impacts say what happened.** Physical, crushing and mystical hits each have their own sound. Bigger hits are louder and deeper. Crits add a bright sting, staggers a groan, and getting hit adds a hurt layer. Blocks clank, guard breaks crack, and parries ring long and clear.
- **Hear what you can't see.** Red telegraphs tick, orange (unblockable) ones sound a rising horn, spawns rumble up out of the floor, and big areas boom when they land even if they miss. A heavy attack's wind-up creaks.
- **Footsteps match the legs.** Steps are timed by distance travelled and stride length (longer strides at a run and on bigger bodies), so they line up with or without animation. Brutes and golems have heavy footfalls; floaters are silent. With real animations, put **Babel Footstep** notifies on the foot plants and tick `bFootstepsFromAnimNotifies`. **Babel Sound Cue** notifies play any cue on any frame.
- **Ducking.** Parries, perfect dodges, crits, guard breaks and explosions dip the music for a moment so the big moment cuts through.
- **Adaptive music.** Give the sound set four looping stems that share a tempo and length: Calm, Combat, Danger and Rival. They play in sync and mix by **combat intensity**, which goes up with how full the field is and how low your health is. Calm and Combat crossfade at equal power, Danger comes in on top when it's bad, and the Rival theme takes over during duels. Intensity rises fast and falls slowly.
- **Low health.** Below 30% health a heartbeat starts and speeds up as you get closer to death, and the music muffles through a closing low-pass filter.

## Floor rules

Every floor has one rule that changes how you fight there (Game/BabelGameMode_FloorRules.cpp).

| Floor | Rule |
|---|---|
| 1 The Foundations | Reform: the dead get up once at 40% health, unless a crit killed them |
| 2 The Kilns | Ember pools rise every 5s, burn whoever stands in them, and spread once if left alone (max 7) |
| 3 The Hanging Terraces | Roots: stand still for 1.8s and vines chill you |
| 4 The Hall of Scribes | Repeat tax: casting the same move twice in a row costs 1.5x stamina and 1.35x cooldown |
| 5 The Confusion | Danger and unblockable telegraph colours can be swapped: trust the sound |
| 6 The Stair of Stars | Light beams sweep through the arena near you |
| 7 The Unfinished Crown | Angels, demons and spirits fight each other as well as you |
| 8 The Summit | The Architect speaks decrees during the duel: Silence, Fervor, Stillness, Clarity |

Hazards hit everyone, rivals and enemies included, so luring a rival into a pool or a beam is a real tactic.

## Stairs between floors

After the Broker you choose one of three stairs to the next floor (Game/BabelPaths, Game/BabelGameMode_Paths.cpp):

| Stair | Effect |
|---|---|
| The Gauntlet Stair | Next floor: +1 wave, +50% gold, a second augment after the rival |
| The Quiet Stair | Next floor: one wave fewer |
| The Training Yard | Your weapon's training rises one step now |
| The Dice Altar | Roll a d20 (luck helps): 1-5 start the next floor at 70% health, 6-14 gold, 15-19 an augment, 20 both |
| The Scribes' Library | Learn or deepen a skill now |
| The Pact Stair | Choose an augment now; the next rival is a level stronger (from floor 3) |
| The Counting House | Gold now, more the higher you are |

Wave stairs never show before the Summit, which has no waves. The HUD shows which stair you took under the floor rule.

## The Architect (final boss)

Beat the Summit's rival and the Architect descends (Data/BabelEnemyCatalog `Bosses()`, Characters/BabelEnemyCharacter boss phases).
It has 750 health, armor and ward, and three phases split at 66% and 33%, each adding new geometry to read:

| Phase | New attacks |
|---|---|
| 1 Measuring | Plumb Lines (a plus of lanes), Set Square (cone), Cornerstone (leap slam) |
| 2 Building | Scaffold Fall (3 great beams), Blueprint (a wide X of lanes), Ruler's Edge (a long charge) |
| 3 Unbuilding | Collapse (pull then burst), Foundations Give Way (ring with a safe heart), Erasure (blinks behind you for one heavy cut) |

Each phase change is a staged sequence (Combat/BabelPhaseShift), five beats you can read:

1. **Reel.** The blow that crossed the line rocks it back; the world slows and the camera jolts.
2. **Rise.** It lifts off the floor, turning, glowing gold (white-hot for the last phase). Every combo field in the
   arena goes out: the floor is wiped clean, yours and its own.
3. **Gather.** It hangs with its arms wide while unblockable rings ripple out from under it, inside out, one after
   another. There's always a gap between two rings wide enough to stand in, and it is outside the dive.
4. **Dive.** It folds and drives itself into the middle: the slam, a big camera kick.
5. **Roar.** Head back, chest out, a line spoken; the new phase's own moves come off cooldown first.

It is untouchable throughout and calls two Kiln Thralls. The last phase is a quarter longer and throws a fourth
ring. The Summit's decrees keep coming during the fight. Floor guardians shift phase the same way.
A full-width boss bar shows the phase notches and the attack being wound up.

## The coach: tips when they matter

No tutorial level. The first time a system matters, one short tip appears above the skill bar (Game/BabelCoach),
once: the first red wind-up, the first perfect dodge, standing in your own field, enemy ground, low health with a
draught on the belt, the first Broker, the first augment card with a prerequisite, the first skill card that combos
with your bar, your first combo, the first boss phase change, and the first time a full pack sold something. One at
a time, in real time (so slow-mo doesn't stretch them). H on the pause menu turns tips off.

## The augment tree: tiers and prerequisites

Augments come in four tiers (Data/BabelAugmentTree). Commons point a build somewhere; **Rares** are the augments
that need a seed planted first; **Epics** (two-stat gates and the far end of a chain) open on floor 2; **Legendaries**
(Concords) open on floor 4. Commons fade as you climb and the rarer tiers grow, and every point of LUCK over 10 leans
the offer 5% further up the ladder. The card shows the tier.

Some augments need another augment first, as well as stats ("any of" lists): Second Chance after Loaded Die or
Weighted Dice; Sixes Explode after Loaded Die or Second Chance; Perfect Read and Afterimage after Slipstream; Retort
after Riposteur; Mirror Ward after Rune Ward; Shatter after Frostbite; Opportunist after any status augment;
Executioner after Bloodthirst or Grudge, and Overkill after Executioner; Echo Chamber and Keen Mind after Rune
Resonance; Afterquake, Reckoning and Overwhelm down the weight line; Arcwire after Momentum or Quick Hands; and a few
more. Cards say what an augment needs ("after Loaded Die or Weighted Dice") and what it opens ("opens Second Chance,
Sixes Explode"), so a pick reads as a step on a path. Once you hold a seed, the branches it opened are 60% more
likely to show up. `Babel.Augments.Tree.*` checks every link is real and reaches a root.

## Combo fields: spells that change each other

Any lingering ground is a **field** with an element (Combat/BabelComboFields): burning ground is fire, chilling
ground is frost, gale words and mystical zones are storm, sundering ground is shadow, bleeding ground is venom, and
ground that heals is light. A move fired from inside one of your fields (or landing in one) is a **finisher**, and
the pair makes something new:

| Field | Burst (bursts, novas) | Leap (leaps, blinks, dashes, thrusts) | Volley | Wave |
|---|---|---|---|---|
| Fire | Emberskin: +3 damage for 6 s, hits burn | Comet: x1.25, burn 3, a second blast | Cinders: hits burn | Firebreak: x1.3, burn 2 |
| Frost | Rime Shell: a 30 shield, hits chill | Frostfall: x1.15, chill 3 | Hail: hits chill | Glacier Push: chill 2, push x1.6 |
| Storm | Static Mantle: +20% speed, crit on 18+ | Thunderstep: a 280 cm second blast | Arc Bolts: x1.3 | Squall: x1.15, push x2 |
| Shadow | Veil: +20 defense for 4 s | Ambush: x1.35, sunder 2 | Hexbolts: hits sunder | Nightfall: sunder 2 |
| Light | Sanctuary: heal 12% | Halo Landing: heal 6% and a shield | Blessed Shot: 10% lifesteal | Dawnwave: heal 5%, x1.1 |
| Venom | Miasma: bleed 2 | Rupture: x1.2, bleed 3 | Barbs: hits bleed | Bloodtide: bleed 2, 8% lifesteal |

So a two-skill bar already has a rotation in it: lay a field, then cash it. Fields glow their element's colour, and
while you stand in one a line above your belt names what each kind of finisher would make of it. One combo per
0.4 s. The floor's own ember pools are fire fields anyone can use.

**Reading it in play.** Skills that lay a field carry a tab in its colour on the skill bar. Standing in a field,
every ready finisher on the bar lights up in the field's colour with the combo it would make right now ("COMET").
Skill cards at the shrine say what part a skill plays ("lays fire, burst finisher") and name the combos it makes
with skills already on your bar ("COMBOS: COMET with Rampart Leap"), so choosing a skill is choosing a rotation.

**Element steps.** Dash out of your own field and the ground goes with you for a moment (one every 2 s): Ember Step
(+2 damage), Rime Step (a small shield), Static Step (+25% speed), Shade Step (+15 defense), Graced Step (heal 3%),
Viper Step (6% lifesteal). Movement is part of the rotation: lay, step, cash.

**Enemy ground.** Enemies leave fields too: a big status slam (circle or ring, 200 cm or wider) leaves its element on
the floor for 2.5 s, at most one such attack per enemy. An enemy attacking out of its own side's ground picks the
element up ("FROST-FED"). Fire a Burst finisher inside an enemy field and you **unmake** it: the ground goes out.

## Augments: slots, duos and filler

Augments that change one of your actions take that action's slot (Data/BabelAugmentSlots): **Attack** (Quick Hands,
Momentum), **Heavy** (Heavy Hand, Shatter), **Skill** (Echo Chamber, Rune Resonance, Wellspring, Keen Mind, Follow
Through, Art Mastery, Bloodrush), **Dash** (Slipstream, Afterimage, Perfect Read) and **Parry** (Mirror Ward,
Riposteur, Stonewall). One per slot: a new one replaces the old, and the card says what it would replace.
Two-stat augments are marked **DUO**, the rare build-defining picks. Plain stat bumps are filler: half as likely,
and never more than one in an offer.

## Combat pacing: not a bullet hell

Fewer, heavier, readable attacks. Enforced by `Babel.Enemies.NotBulletHell` for every enemy and boss: one projectile
per shot and one shooting attack per enemy, barrages of at most 3 big circles spaced at least 0.15 s apart, and
at most 4 spokes, each wide enough to see.

## Champion voices

Each champion has 3-4 lines for 12 moments (Game/BabelBarks): floor start, kills, elite kills, low health, perfect
dodges, big crits, meeting and beating a rival, the Architect, its phase changes, victory and death. Shown as a
subtitle. Rationed so they stay special: 5 s between lines, a cooldown per moment, kills speak a quarter of the time;
rivals, the boss, death and victory always speak.

## Enemy attack animation

Every enemy move has its own body language (Combat/BabelEnemyPose), keyed like an animator would: a
**wind-up** that coils away from the blow (most of it arrives early so it reads, then it trembles in the last
quarter alongside the white flash), a **release** that snaps through and is held for a beat, and a heavy
**recovery** that stays open for most of the punish window before the body pulls itself together.

| Move | Wind-up | Release | Recovery |
|---|---|---|---|
| Strike | weapon coiled over the shoulder | snap across the body | hangs in the follow-through |
| Charge | sprinter's crouch | thrown down the lane | stumbles upright |
| Leap | sinks deep | explodes upward | lands in a crouch |
| Nova / Cross | rises tall, arms high | slams into the ground | bent over the crack |
| Vortex | winds up like a spring | unwinds in one turn | dizzy settle |
| Barrage / Summon | arms raised to call | thrown forward / beckons | lowers |
| Projectile | draws back, aims down the arm | kick of the release | settles |
| Blink | folds in before vanishing | unfolds mid-cut behind you | open |

## Sound design

Every cue has a placeholder synth recipe until real assets exist (Audio/BabelSynth), so nothing is silent.
Added in this pass:
- **Enemy attacks you can read by ear:** a growl when any wind-up starts (pitched by body size: brutes low,
  floaters high), a sharp "now" click at the last fifth of every telegraph, a charge rumble, a leap whoosh,
  ground slams for landings, novas and crosses, vortex suction, blink out and in, a summoning chant, and an
  exhausted out-breath on long recoveries, so the punish window has a sound.
- **Boss:** the Architect's descent (sub swell, choir, bell) and a stone-and-brass roar on every phase change.
- **Floors:** a bell toll for each decree, fire catching for ember pools, light gathering for beams, wood
  creaking when vines are about to root you.
- **The run:** coins for gold, a level-up arpeggio, a purse and chime at the Broker, stone steps when you take a
  stair, menu ticks, and a wordless murmur under champion lines.

## The swing rig (player attacks)

Until real attack clips exist, every light-chain step and heavy has a keyed shape per weapon (Combat/BabelSwingPose),
so a chain reads as forehand, backhand, finisher instead of one nod repeated:

| Weapon | Chain | Heavy |
|---|---|---|
| Blades | slash right, slash left, thrust | overhead chop |
| Blunt | slash right, slash left, overhead | overhead (bigger) |
| Polearms | thrust, slash, thrust | full spin |
| Bows / Thrown / Focus | draw / throw / cast | the same, deeper |
| Instruments | strum | overhead |
| Cards | flick, backhand flick, flick | throw |
| Natural | claw, claw, bite | tail spin |

Wind-up eases into the coil over the attack's real windup (lights coil fast, heavies load slowly), the release is
held for a beat on contact (0.08 s light, 0.14 s heavy), then the body follows through and returns to guard a
little after the recovery so chains blend. Heavies coil deeper and crouch lower. Cancelling out of a wind-up drops
the coil at once. The same pose channels go to the AnimBP (`CastPose`), so authored clips can layer on later.
A dash strike uses the finisher's thrust shape.

## Choosing abilities

Every skill has a role derived from what it does: **DAMAGE**, **MOVEMENT** (dashes, leaps, blinks), **CONTROL**
(zones, rings, pulls, slows) or **GUARD** (war cries, heals, armour). Skill cards show the role. Offers steer
you toward a rounded bar: a new skill whose role you don't have yet is 1.8x as likely, every offer has a new
skill while you have a free slot, and once you know skills, one card always deepens one of them.

## Masteries (rank 5)

When a skill reaches rank 5 it asks one last question: what does it become? You get up to three **Masteries**
(Data/BabelMasteries) and keep one. They change what a skill is for, not just its numbers:

| Mastery | What it does | Fits |
| --- | --- | --- |
| Twin Cast | Strikes again a beat later where it landed; +2s cooldown | hitting bursts, waves, thrusts, volleys, novas, leaps that don't echo yet |
| Quickened | -3s cooldown, +0.3s refund per hit, -2 damage | anything still on a 5s+ cooldown |
| Gravity Well | Pulls everything in and leaves a 2s well; +15% area | bursts, novas, leaps, zones, blinks that hit |
| Bloodbound | Heals 3 per hit, 50% bleed | anything that hits and doesn't heal already |
| Unstoppable | Hyper armor for the whole move, +30 poise damage, -5 stamina | thrusts, dashes, leaps, waves without hyper armor |
| Windborne | +150 travel; each hit returns 6 stamina and 0.5s | dashes, leaps, blinks |
| Shield Hymn | Buff +3s, +20 Armor/Poise/Ward, hyper armor, heal 10 on cast | war cries and buffs |
| Cataclysm | +40% area, +4 damage, +20 poise damage, +3s cooldown | bursts, waves, novas, leaps, zones |
| Seekers | One more projectile, and they home | volleys of three or fewer (never past four) |

Which Masteries are offered depends on the finished move, so the rune you chose at rank 3 changes what rank 5
can be. Offers are stable per skill and rune, so you can plan for them. The Mastery card shows the move's
role change (for example `[DAMAGE > CONTROL] Gravity Well`) and the new numbers. Skill cards at rank 4 say
"MASTERY: choose 1 of 3".

## Concords (two-force augments)

Hold two augments of one force and two of another, and that pair's **Concords** start turning up in augment
offers (at most one per offer, weighted high, on any floor). A Concord fuses an effect from each force into
one legendary pick that takes no slot:

| Forces | Concord | Effect |
| --- | --- | --- |
| Angelic + Demonic | Sentence and Sword | Ripostes +50%, staggers heal 8, hits under 25% HP add 1d8 |
| Angelic + Demonic | Hallowed Pyre | Weapon hits add 1d6 mystical and burn 25%; runed skills +2 |
| Angelic + Spirit | Clear Sight | Telegraphs +25% longer, perfect dodge window +0.08s, perfect dodges set up a max roll |
| Angelic + Spirit | Litany of Echoes | Echoes hit for 80%, skill crits 1 lower, runed skills +3 |
| Demonic + Spirit | Hungry Ghosts | Bleed 30%, chill 20%, +1d4 per different status on the target |
| Demonic + Spirit | Devil's Dice | 6s explode and add +1, crits refund your dodge |

Concords are data: an augment's `Riders` carry its extra effects, and `HasAugment`/`SumAugment` read them, so no
combat code changed. Augment cards tag them `CONCORD`, colour them as a blend of both forces, and name both.

## The build at a glance

The character sheet (C) opens with what the run has become (Progression/BabelBuildProfile): a build name from
your augments, skills and Masteries (Dicebound, Plaguehand, Runewright, Windstep, Bulwark, Bladesworn, or a
hybrid like "Plaguehand / Dicebound"), your augment count per force, the five action slots and what holds
them, Concords held, how many are ready to be offered or the nearest one ("Clear Sight (1 more Angelic/Spirit)"),
your Masteries, and the roles your skill bar is missing.

## Stat builds (breakpoints)

A stat point is a build decision (Progression/BabelStatBreakpoints). Each core stat unlocks a real effect at
15, 18 and 21, and every pair of stats at 15 unlocks a hybrid. Breakpoints carry augment effects, so they run
through the same combat code, they never grant stats, and an augment that only repeats one isn't offered.

| Stat | 15 | 18 | 21 |
| --- | --- | --- | --- |
| STR | Iron Frame: +20 max poise | Heavy Handed: heavy dice can't roll below 3 | Earthshaker: 10% of hits stagger |
| DEX | Light Step: perfect dodge +0.05s | Flowing Chain: light chains build +1 per hit | Quicksilver: +10% speed, +15% stamina regen |
| INT | Warded Mind: +20 Ward | Runic Echo: runed skills +2 | Spoken Edge: weapon hits add 1d6 mystical |
| LUCK | Loaded: 6s add +1 | Second Glance: reroll 5s | Fate's Favourite: crit range +1, +15% gold |

Hybrids: Duelist (STR+DEX, punish recoveries), Battlemage (STR+INT, shatter chills), Iron Luck (STR+LUCK,
cheat death on a 15+), Shadow Scholar (DEX+INT, perfect-dodge afterimages), Cutpurse (DEX+LUCK, crits refund
the dodge, streak gold), Augur (INT+LUCK, longer telegraphs, skill crits). The stat point card says what the
point unlocks ("UNLOCKS HEAVY HANDED") or how far the next one is, and the sheet lists them.

## Hit reactions and deaths

Bodies answer hits by size (Combat/BabelHitReact). The hit against the body's weight (light, medium, heavy,
colossal) picks a twitch, flinch, stagger or knockdown, with a slide along the blow. A committed wind-up or
hyper armor only twitches, brutes stumble instead of falling, and bosses never leave their feet.

The killing blow picks the death: **crumple** (plain), **fling** (heavy or crit), **launch** (big overkill or a
riposte: airborne, spinning, bounces), **shatter** (chilled and crushed), **ember-out** (burning: thrashes and
chars), **bleed-out** (bled: to its knees), **unravel** (mystical overkill: rises and comes apart in light).
All play out on the greybox rig (pose, travel, arc, spin, tint, shrink) inside the 3s before the body goes.

## Every enemy is different

Each of the 20 enemies has one signature rule (Data/BabelEnemyTraits), and its bar shows it with the counter
("FRONT PLATE: get behind it") or its live state (PHASED, SHIELDED, HARDENED, CRACKED, ENRAGED):

| Enemy | Trait | Counter |
| --- | --- | --- |
| Kiln Thrall | Packbound: -15% damage per nearby thrall (max 30%) | split the pack |
| Brick Hurler | Skittish: hops back when hit | corner it |
| Kiln Brute | Front Plate: half damage from the front, +25% behind | get behind it |
| Choir Lancer | Retaliate: 3 hits in 2.5s gives it hyper armor and readies its attacks | hit and step out |
| Halo Warden | Aegis Halo: nearby enemies take 25% less | kill it first |
| Seraph Archer | Fragile Up Close: +50% damage in arm's reach | close the gap |
| Ember Imp | Volatile: a telegraphed burst where it dies | kill it away from you |
| Brimstone Hulk | Armored: -40% until its poise breaks once | break it |
| Chain Fiend | Bloodlust: heals 10% when it lands a hit | don't trade |
| Ancestor Shade | Incorporeal: phased half of every 6s, -65% while phased | wait for it to be solid |
| Wisp Mother | Wisp Shield: absorbs the first hit every 5s | pop it, then commit |
| Root Totem | Deep Roots: barely reacts, regrows when left alone | keep the pressure on |
| Slag Golem | Slag Skin: half from physical, +50% from crushing | bring a hammer |
| Kiln Overseer | Taskmaster: its death staggers every enemy near it | kill it among the crew |
| Censer Bearer | Censer Smoke: heals nearby enemies | priority target |
| Throne Wheel | Momentum: -30% while rolling, +40% while recovering | punish the stop |
| Hellhound | Enrage: 30% faster below 40% HP | finish it fast |
| Pit Summoner | Blink Away: blinks off if you stand on it | bait the blink |
| Mire Hag | Dying Hex: a lingering chill circle where it falls | step off its corpse |
| Stone Guardian | Stone Shell: hardens for 2s at each quarter of HP | time your burst |

No trait adds projectiles; the two death effects are single telegraphed circles.

## Movement feel

Movement/BabelMoveFeel holds the feel rules as pure math (tested in Babel.Movement.Feel):

- **Dash curve.** The dash bursts out at about 1.7x its average speed and eases to about 0.65x as it lands. The distance is the same as before; it just reads as a shove, not a slide.
- **Momentum carry.** Dash where you are steering and the run picks up at full speed when the dash ends. Dash against the stick, or let go of it, and you plant, ready to swing. Backsteps keep less.
- **Banking.** At speed the body leans into turns (up to 9 degrees), on top of the acceleration lean.
- **Skids.** Planting or pivoting from most of top speed scuffs the feet (sound, plus a skid counter the AnimBP can use).
- **Flick-dash grace.** For 0.15 s after the stick springs back, a dash still goes where you flicked.
- **Camera.** It leads your run by up to 170 cm (not when locked on), pulls out 8% at a sprint, and every dash kicks the lens (chained dashes harder).

## Floor guardians (mini bosses)

Floors 2, 4 and 6 end with a guardian after the waves, picked by the floor's force: the **Kilnmother** (neutral), the **Castellan** (angelic), the **Choirmaster** (demonic) or the **Rootmother** (spirit). Each has 4 heavy moves, a boss bar, one phase change at half health that calls help, and a trait of its own. A guardian pays a gold bounty, heals you 30%, and opens a **trophy** choice: one of 3 legendary augments that only that guardian drops (12 in all). Trophies take no augment slot.

## Magic: the old words

The Tower was built to make one language, and its oldest words still work. There are three syllables, **Ash** (fire, force), **Hush** (frost, stillness) and **Gale** (wind, motion). Every set of three is a word, which makes 10 spells:

| Word | Syllables | What it does |
| --- | --- | --- |
| Kilnheart | A A A | Fire bursts out all around you |
| Stillwater | H H H | A pool of cold that slows, chills and wards you |
| Tailwind | G G G | You rush down a lane as the wind, then run 25% faster |
| Slagfall | A A H | Molten slag drops on your target |
| Flarelance | A A G | A long, fast lance of fire |
| Glass Coffin | H H A | Freezes the target, then cracks for the same again |
| Rime Wind | H H G | A wide cone of winter that blows enemies back |
| Dust Devil | G G A | A burning whirlwind that hangs in a lane |
| Veil Step | G G H | Step through mist to behind your target, with a cold burst |
| Firstword | A H G | A ringing wave that answers any residue |

**Reactions.** A word leaves residue on what it hits: Kindled (Ash), Frosted (Hush) or Stirred (Gale), shown over the enemy's bar. A word of a different element reacts with it:

| Residue | + Ash | + Hush | + Gale |
| --- | --- | --- | --- |
| Frosted | Shatter: x1.6 and a stagger | | Undertow: pulls everyone near into a knot |
| Kindled | | Scald: sunders and chills everyone close | Wildfire: the fire jumps to everyone near |
| Stirred | Updraft: x1.35, thrown up and knocked down | Stillwind: frozen in place | |

The new word's residue stays after a reaction, so words chain (frost, fire, frost...). Firstword answers any residue with a stronger reaction.

**Stats shape every word.** INT is power (+6% per modifier point), STR is size (+5% radius and width), DEX is speed (shorter cast and cooldown, more reach), and LUCK is the chance a word surges (x1.5 power, bigger).

**Four schools.** You choose one at the first shrine. Each later shrine offers a spellcraft for your school (or a new word for a book school).

| School | How it plays | Its own rule |
| --- | --- | --- |
| Weaver | Voice syllables, speak the word. Held syllables also help you (Ash: damage, Hush: guard, Gale: speed) | Cadence: each different word in a row is 10% stronger (3 stacks); a repeat resets it |
| Wildmage | A book of 3 random words; every shrine teaches another random word | Surges (bigger, stronger), and Flux: a page may turn into a different word after you cast it |
| Glyphwright | Voice and speak, but words are written on the floor as glyphs that arm for 2 s, then go off 25% stronger | Dash through a glyph to set it off at once, 30% harder |
| Bloodcaller | A book of 3 words you choose | Half cooldowns and +15% power, but each cast costs 6% health (never the last of it); kills with a word heal 4% |

There are 23 perks: syllable ranks for the crafting schools, four or five per school (for example Perfect Pitch, Fluxcraft, Chain Script, Red Tithe), and four shared "tongues", including **Spellblade** (weapon hits leave your last word's residue, so your blade sets up the reaction). Words cast through the same ability as skills, so they get cast poses (four new spell bodies: conjure, utter, inscribe, offering), hyper armor, echoes and telegraphs. Each word is one shape on the floor; the depth is in the order you speak them, never in more projectiles.

## Weaving: speak at the right moment

A word spoken right after a good piece of fighting comes out better, so the real choice is when to spend it:

| Weave | Opened by | Window | What the word gets |
| --- | --- | --- | --- |
| Answer | A parry (or Still Mountain) | 1.2 s | Half the cooldown, 25% harder |
| Slipcast | A perfect dodge | 1.0 s | Wind-up x0.35, 20% harder, hyper armor |
| Follow-through | A Full or Perfect charged heavy that lands | 0.9 s | 30% bigger area, 15% harder |
| Bladecast | Your light chain's last blow landing | 0.7 s | Wind-up x0.6, 15% off the cooldown |

**Drawing a word.** Keep the cast key held through the wind-up and the word waits at the top of the cast and grows, while you stand there open. Past 0.5 s it's Drawn (30% harder, 20% bigger). Let go in the 0.15 s gleam right after (a sting plays, the meter under you says NOW) for a Perfect draw: 50% harder, 30% bigger, and 40% of the cooldown back. Held past 1.2 s it goes by itself. A tap casts exactly as before, so quick casting never waits for a release.

**Cancels.** Once a word (or any skill) has gone off, a dash cuts its recovery, and another word cuts a word's recovery, so casts string together.

One weave per word (the best open window, in that order), and using it closes it. The spell panel shows SPEAK NOW with the time left while a window is open.

The panel also reads the enemy you're aiming at: "Kindled: Hush > SHATTER  Gale > WILDFIRE" tells you which syllable sets off what, so you don't need to remember the table. Words and pages that come off cooldown chime and flash. Reactions now hit-stop and kick the camera. Words wait 0.45 s in the input buffer (swings wait 0.3 s), so a word pressed mid-swing still comes out. Rules: `Magic/BabelSpellFeel` (unit tested).

## Imbues: magic in the weapon

Your weapon has four imbue slots: light, heavy, dash strike, and the Rite (which ties steel to speech). Each holds one imbue with three ranks. Taking a new imbue for a slot replaces the old one; taking the same one again ranks it up. Shrines offer one imbue every time, next to your school's perks.

| Slot | Imbues |
| --- | --- |
| Light | **Ember Edge** (every 3rd hit flares and Kindles), **Rime Edge** (chills; every 3rd Frosts), **Galecut** (every 3rd throws a wind slash down a lane, Stirred), **Stormthread** (every 4th arcs to 2-4 enemies nearby) |
| Heavy | **Kiln Hammer** (a ring of fire around the body), **Glacier Fall** (+30-60% and a freeze on chilled bodies), **Thunderhead** (a lightning circle on the target a beat later), **Sunderweight** (2-4 stacks of sunder) |
| Dash strike | **Cinder Trail** (burning ground under the target), **Mist Cut** (chills, Frosts, and gives a dash back every 3 s), **Tailcut** (+20-50%, throws the body, Stirred) |
| Rite | **Wordsworn Steel** (each word charges your next 2-4 hits with its element and residue), **Steel Cadence** (every hit takes time off every word's cooldown), **Resonant Steel** (a weapon hit on a residue sets off its reaction) |

Imbues use the same residue as words, so melee sets up spells and spells set up melee. A Galecut light leaves Stirred, and your next Ash word is an Updraft. Every imbue triggers on a hit you already landed, or makes at most one telegraphed shape.

## Inflections (one big upgrade per word)

Each word has an Inflection that changes how it works: Second Kiln (Kilnheart leaves burning ground), Deep Still, Slipstream (Tailwind comes back twice as fast), Twin Slag (Slagfall drops twice), Searing Line, Shatterglass, Whiteout (Rime Wind becomes a 140-degree arc), Cyclone, Twinned Veil, and The Name (Firstword +40%). Shrines offer one, half the time, for a word you know or have spoken.

## Attack controls

Three changes make the hands feel like the best isometric action games:

- **Charged heavy.** Hold heavy to coil (you walk at 45% speed and the body winds back). Let go early for the plain heavy. Past the first mark it's Charged (x1.35 damage, +15% reach), past the second it's Full (x1.75, +30% reach, hyper armor, a faster swing because the coil already happened). Let go inside the short gleam right after Full (a bright sting plays and the meter under you says NOW) for a **Perfect** release: x1.25 on top, a quicker recovery and 18 stamina back. Hold too long (1.7 s) and it fires by itself without the Perfect bonus. DEX charges faster (+6% per modifier, 0.8x to 1.4x). Getting hit, dodging or casting drops the coil.
- **Hold light to keep swinging.** Each swing still waits for its own chain window, so holding is never faster than good timing.
- **The swing goes where you aim.** Aim assist only bends a swing onto an enemy within 35 degrees of your stick, so you can choose who to hit. Locked on, swings always go to the target.

All rules live in `Combat/BabelAttackControls` and are unit tested.

## Disciplines: the Open Hand

A martial path learned at the shrines, whatever weapon you hold. Every shrine offers four cards: the first visit gives two Forms and two Techniques; after that, ranks for what you have, a Vow, and roads not taken.

**Breath** (0 to 100) is the resource. Landed swings fill it (6, +2 per extra body, finishers double, heavies +2, kills +5), a perfect dodge gives 25 and a parry 30. It drains when you stop fighting for 4 seconds.

**Forms** rewrite the last blow of your light chain (one at a time, ranks 1 to 3):

| Form | The finisher |
| --- | --- |
| Riverhand | Three quick strikes, then you glide to 1/2/3 more enemies nearby and strike each |
| Bellpalm | A crushing palm; a wave rolls 260/300/340 cm out from the one you hit (50/65/80%) |
| Kestrel Knee | A flying knee that crosses 320/380/440 cm, staggers hard and hands a dash back |
| Emberstep | Sure burn (2/3/4 stacks) that jumps to every enemy standing close |

**Techniques** spend breath with light while holding block ("from guard, strike"):

| Technique | Breath | What it does |
| --- | --- | --- |
| Hundred Strides | 60 | Blink between 4/5/6 enemies, two strikes each, untouchable while moving |
| Tolling Palm | 35 | Marks a body: for 4 s it stores 30/40/50% of your damage, then rings it back out. A killing toll refunds 30 breath |
| Still Mountain | 30 | A counter stance. The first blow from any side is turned aside, its owner staggers and eats a crushing counter. Rank 3 turns even slams. Nothing comes: half the breath back |
| Falling Lantern | 50 | Leap up to 6 m and land as a pillar of light (INT-scaled), untouchable in the air |

**Vows** (one at a time): Long Road (+10% speed, +20% at half breath), Unmoved (12% less damage, 25% at full breath), Coal (light blows burn at half breath or more), Open Eye (breath x1.5, techniques cost 10 less).

The HUD panel above the spell bar shows breath with the half mark and your technique's cost notched in, and a TOLL counter floats over a marked enemy. Rules: `Combat/BabelDiscipline` (unit tested). State and execution: `Combat/BabelDisciplineComponent`.

## Combo chain: variety pays

Every action that lands adds a link (light, finisher, heavy, dash strike, word, reaction, technique, skill). Links within 2.5 s keep the chain alive; a real hit taken (not a block) drops it. Hits are counted, but the bonus comes from **variety**, the number of different kinds in the chain: 3 kinds Flowing (+6% damage), 4 Fluent (+12%), 5 Masterful (+18%), 6+ Unbroken (+25%). Mashing one button builds hits and nothing else.

Recipes are three different links in order, once per chain:

| Recipe | Links | Payoff |
| --- | --- | --- |
| Thread the Needle | finisher > word > dash strike | a dash charge back |
| Anvil Psalm | heavy > word > reaction | every cooldown 2 s shorter |
| River Through Stone | dash strike > technique > light | 25 breath |
| Spellbreaker's Coda | word > reaction > finisher | 25 stamina |

The HUD shows hits, the tier, a pip per kind of link (the dark ones are the hint) and the fuse. Rules: `Combat/BabelCombo` (unit tested).

## Omens: what a hit does

Ten augments change what a hit *does*, not how big its number is. Each one leaves something you can see: an arc jumping between bodies, a seal counting down over an enemy's bar, an aftershock ring on the floor, an EXPOSED tag.

| Omen | Slot | What it does |
| --- | --- | --- |
| Arcwire | Attack | Light blows jump to the 2 nearest other enemies for 1d4+2 mystical |
| Reckoning | Heavy | Heavies plant a seal; your hits feed it; 1.1 s later it bursts for 1d6 + 3 per stack |
| Afterquake | Heavy | Heavies leave a ring that bursts again 0.55 s later (half the heavy + 2d6 crushing) |
| Undertow | Dash | Dash strikes drag every enemy near the one you hit into it |
| Unnerve | Dash | Dash strikes and finishers: the enemy deals 30% less for 4 s |
| Retort | Parry | A parry answers with a crushing shockwave in front of you |
| Laid Bare | passive | Heavies and finishers expose: +20% damage from everything for 3 s |
| Overwhelm | passive | Every 10th landed swing: 6% of your max HP + 6 crushing, staggers |
| Overkill | passive | A killing blow's spare damage carries to the nearest enemy |
| Grudge | passive | Half of what you take comes back on your next landed hit (within 3 s) |

Two new Concords fuse them: **Storm Verdict** (Angelic + Demonic: arcs, seals, and the arcs feed the seals) and **Riptide Furnace** (Spirit + Demonic: undertow, afterquake and overwhelm). Omen hits are marked and never set off other omens. Rules: `Combat/BabelOmens` (unit tested).

## Enemies that read you

**Strings.** 18 attacks across the roster flow into a second part, Diablo-boss style: the Kiln Brute's leap into its shockwave, the Censer Bearer's pull into its swing, the Slag Golem's plus into its X. The second part has its own, shorter telegraph (80%, never under 0.45 s), and the enemy bar names both parts ("Kiln Leap > Shockwave"). Some strings depend on the first part: only if it landed, only if you got away, only if you stayed close. The breath between the parts is *not* an opening; the end of the string is.

**Reading.** The Tower watches what you lean on: holding block, staying far away, rolling through everything, casting from range. Habits fade with an 8 s half-life. Once one is strong, the HUD says so ("THE TOWER READS YOUR GUARD: guard breakers are coming. Move.") and every enemy favours the attacks that answer it (up to 2.5x as likely): guard breakers against a turtle, gap closers against a kiter, barrages and lingering shapes against a roller, quick jabs and blinks against a caster. Change how you fight and they change with you. The monster manual lists each attack's string and the habit it punishes. Rules: `AI/BabelEnemyIntent` (unit tested).

## Four newer denizens

| Enemy | Force | Rule | How to beat it |
| --- | --- | --- | --- |
| Kiln Sapper | Kiln | Fuse: below half health it lights up, sprints at you and bursts 2.5 s later (unblockable ring) | Burst it from full, or bait the run and walk away |
| Penitent | Angelic | Martyr: its death heals the enemies near it 25% and gives them 3 s of hyper armor | Kill it last, or pull it away from the crowd |
| Ashen Brander | Demonic | Brander: its hits brand you for 4 s, and branded you take +25% from everything | Don't get touched: parry, dodge, or kill it first |
| Echo Wraith | Spirit | Echoing: its strikes and rings land again 0.8 s later in the same place, at 75% | Wait out the echo, then punish |

Each comes with a string (the Brander's lunge flows into a searing palm if it brands you). Rules live in `Data/BabelEnemyTraits` (unit tested).

## Reading a telegraph

Every ground warning follows the same rules, so a glance is enough:

- **Two danger colours you can't mix up.** Blood red means block, parry or dodge. Bright amber means unblockable: dodge or leave. Amber outlines also pulse, so they read for colour-blind players and against a burning floor. Burnt-out ground that still lingers is a dull ember, never the live red.
- **The lock flash.** While an enemy is still turning to follow you, its outline is dim. The instant it commits, the outline snaps bright and the enemy twitches. That is the moment a dodge starts to work. Every attack leaves at least 0.3 s between the lock and the hit, even the quicker second part of a string (tested across all enemies, guardians and bosses).
- **The last beat.** The fill whitens over the final 15%, so "now" is always visible.
- **Nothing from where you can't see.** A danger shape forming off screen within 17 m puts an arrow on the screen edge, and standing inside a live shape puts a "!" over your head.

Rules: `Combat/BabelTelegraphRead` (unit tested).

## Ability verbs: charges, recasts, stuns, shields, executes

Skills now use the verbs that make MOBA kits feel good, each one scaled by the skill's own school stat:

- **Charges.** Some skills hold 2 to 4 uses that refill one at a time (pips on the skill bar).
- **Recasts.** Some skills can be cast again within 3.5 s ("AGAIN" bar). The last recast hits harder and can stun.
- **Stuns.** A short hard disable, longer with more of the school stat (capped at 2.5 s, a third as long on bosses). It doesn't go through hyper armor.
- **Shields.** Absorb damage before health for a few seconds, bigger with the stat.
- **Executes.** Extra damage against foes missing health.

Eight new skills, two per school, each with two runes:

| Skill | School (stat) | What it does |
|---|---|---|
| Kiln Breaker | Might (STR) | Thrust with two recasts; the last stuns and hits 1.5x |
| Bulwark Oath | Might (STR) | Warcry: shield yourself and stun those close |
| Binding Glyph | Arcane (INT) | Zone at the target that arms, then stuns |
| Starfall | Arcane (INT) | Volley with 3 charges |
| Twin Fang | Shadow (DEX) | Dash with one recast |
| Last Rites | Shadow (DEX) | Execute thrust under hyper armor |
| Loaded Chamber | Fortune (LUCK) | d10 volley with 4 charges |
| Rigged Table | Fortune (LUCK) | Burst that stuns and shields |

Every skill's main requirement and its damage scaling stay on its school's stat (tested). Rules: `Combat/BabelAbilityKit` (unit tested).

## Spell traditions and the grimoire

Skills now come in seven schools. Might, Arcane, Shadow and Fortune are the original four. Three spell traditions join them, each tied to one of the Tower's forces, so its floors offer it more often:

- **Draconic** (STR, spirit): become the dragon. Cinder Breath, Wyrmclaw, Scale Mantle, Wingbeat, Tail Lash, Ember Spit, Roar of the Old Kiln, Dragonfall.
- **Faith** (LUCK, angelic): protect and punish. Mending Light, Judgement Lance, Aegis of Wings, Hallowed Ground, Halo of Dawn, Choir of Blades, Pillar of Dawn, Seraph's Descent.
- **Infernal** (DEX, demonic): wound, then collect. Hellbrand, Brimstone Hex, Pact of Embers, Chain of Debt, Infernal Step, Soul Harvest, Imp Swarm, Hellmouth.
- **Arcane** gains Lattice Bolts, Gravity Well, Prism Lance and Mirrorstep.

Every spell has a **circle**. Circle I asks for 12 in its stat, circle II for 13 or 14, and circle III for 15 plus a second stat.

**Attunement.** With 2 skills of a school on your bar, that school's skills gain a minor bonus. With 4, they gain a major one too. For example, two Draconic spells mean nothing staggers your casts, and four make them 30% bigger and 25% harder hitting. Skill cards say when a pick would attune. Rules: `Data/BabelAttunement` (unit tested).

**Spellcraft (Arcane paths, Formulas, Links, Keystones).** Every skill shrine adds a spellcraft pick:

- **Arcane paths and Formulas.** Arcane is the deep school. Its 14 spells split into three paths: Kiln (fire and falling stars), Rime (frost and gravity) and Glass (light and mirrors). Certain spells cast in a set order, each within 3 s of the last, complete a **Formula** that empowers the last spell. For example, Gravity Well then Meteor Call is Falling Sky: the meteor drops almost at once and lands half again as wide. Frost Nova, Gravity Well, Binding Glyph is Still Winter: a 2 s hold and 3 s off every cooldown. There are 14 Formulas (3 to 4 per path, plus crossings between paths). Each one takes 1 s off your cooldowns, gets a popup and a hit of slow-mo. Another spell in between, or a pause, breaks the chain. You learn the Formulas, then play the bar like a keyboard.
- **Links** (in the spirit of support gems). Bind one to a skill: Twinned Utterance (it repeats), Scatter (+2 projectiles), Focused (smaller, harder), Widened, Quickened, Hastened Return, Lingering, Proliferate, Siphon, Executioner, Concussive, Banked (+1 charge), Second Verse (+1 recast), Reflex (a perfect dodge finishes its cooldown) and Spite (a big hit finishes it). That's 15. A skill holds one link. Cards show the skill's numbers after linking.
- **Keystones.** One per school, offered once you carry two of it. Most of them change how the whole school plays, and most come with a price. Earthshaker, A Thousand Cuts, All or Nothing, Wyrmblood, Zealot's Oath and Hellbound Contract cover the other six schools. Arcane has three, one per path (Walk the Kiln, Rime or Glass Path). You can walk only one path, and its Formulas pay half again.

Rules: `Data/BabelSpellcraft` (unit tested). Rivals take spellcraft picks too.

**The grimoire (B).** One page per school lists every spell by circle, with its requirement, numbers, role, what it does and whether you know it. It also shows the school's attunement, lit up when you have it. The last page covers the old words: every syllable word and every reaction. Pages turn with 1 and 3.

## Monster manual

Press M (the fight pauses). There is one page per denizen, guardian and the Architect: health, poise, speed, resistances by damage type, the trait, what it is weak to and what it shrugs off, every attack with its telegraph time, damage and how to answer it, and a spell tip naming the reaction that works best. Everything is derived from the enemy catalog and trait table (Data/BabelBestiary), so the manual cannot drift from the game.

## Between runs: the conqueror

The Tower remembers (Game/BabelSaveGame, slot `BabelTower`): climbs, summits and best floor per champion.
When a rival champion kills you, their colours fly over your hall. Champion select shows their banner,
and they wait for you at the Summit one level stronger, until you win a climb and take the hall back.

## Code map

| Path | What it does |
| --- | --- |
| `Combat/BabelCombatTypes` | Stats, attack data, simple damage roll |
| `Movement/BabelMoveFeel` | Dash curve, momentum carry, banking, skids, stick grace, camera look-ahead (pure, unit tested) |
| `Magic/BabelSpells` | Syllables, the 10 words, reactions, schools, perks, stat tuning (pure, unit tested) |
| `Magic/BabelImbues` | Weapon imbues: light, heavy, dash and Rite procs (pure, unit tested) |
| `Magic/BabelSpellFeel` | Weaves (Answer, Slipcast, Follow-through, Bladecast), reaction follow-up hints, ready pings (pure, unit tested) |
| `Combat/BabelCombo` | The combo chain: variety tiers and recipes (pure, unit tested) |
| `Combat/BabelOmens` | Omens: seals, overwhelm, grudge, arc targets, exposure and the omen hits (pure, unit tested) |
| `Progression/BabelCrossroads` | Champion talent forks: 42 roads, the tuning they bend, fork rules (pure, unit tested) |
| `Data/BabelSpellcraft` | Arcane paths and Formulas (with the cast tracker), Links, Keystones, reward options (pure, unit tested) |
| `Data/BabelAttunement` | School attunement (2 and 4 on the bar), school colours, creeds and circles (pure, unit tested) |
| `Combat/BabelTelegraphRead` | How telegraphs read: colours, lock moment, commit window, edge arrows (pure, unit tested) |
| `Combat/BabelAbilityKit` | Charges, recasts, and stat-scaled stuns, shields and executes (pure, unit tested) |
| `AI/BabelEnemyIntent` | Enemy strings and habit reading: what each attack answers, follow-up rules (pure, unit tested) |
| `Combat/BabelAttackControls` | Charged heavy tiers and Perfect release, hold-to-repeat, aim-to-stick (pure, unit tested) |
| `Combat/BabelDiscipline` | Disciplines: breath, Forms, Techniques, Vows, shrine options (pure, unit tested) |
| `Combat/BabelDisciplineComponent` | A champion's Discipline for the run: breath, technique execution, the toll mark |
| `Magic/BabelSpellbookComponent` | A champion's magic for the run: voice, book, cooldowns, Cadence, glyphs, rewards |
| `Data/BabelBestiary` | The monster manual's pages, derived from the catalog (unit tested) |
| `Combat/BabelDice` | The full roll: dice augments, crits, proficiency, extra dice, defense curve (pure, unit tested) |
| `Data/BabelItemTypes`, `BabelAugmentTypes`, `BabelCatalog` | Champions, weapons, armor, trinkets, sets and augments as data |
| `Progression/BabelBuildComponent` | Level, stats, gear, training, augments, set bonuses, modifier stack, reward rolls |
| `GAS/BabelAttributeSet` | Health, stamina, resistances |
| `GAS/BabelGA_Attack`, `BabelGA_Dodge`, `BabelGA_Block` | Committed attack (timer or montage driven), dodge, block/parry, as gameplay abilities |
| `Animation/BabelAnimInstance` | C++ parent for Anim Blueprints: speed, direction, lean, lock-on strafe, combat states, fatigue, gait (start/stop/pivot), turn in place, foot IK |
| `Game/BabelEncounter` | Encounter director rules: enemy roles, wave planning, field threat cap, reinforcement picks, spawn bands |
| `AI/BabelEnemyTactics` | Enemy slots around the target, hover distance, steering weight, attack variety, hit and run, pressing |
| `Audio/BabelAudioTypes`, `BabelAudioSubsystem`, `BabelSynth` | Sound cues and sound sets, the audio subsystem (voices, ducking, adaptive music, heartbeat), placeholder synth |
| `Animation/BabelAnimNotify_Sound` | Babel Footstep and Babel Sound Cue notifies |
| `Movement/BabelMovementComponent` | Champion movement: acceleration curve, speed-aware turning, pivots, strafe speeds, sprint, stop prediction; directional dodge shapes |
| `Animation/BabelAnimNotify_GameplayEvent` | Notify that tells an attack when it hits and when the chain window opens |
| `Characters/BabelCharacter` | Shared champion: hit detection, parry, block, poise, riposte, knockback, death, regen, lock-on |
| `Characters/BabelPlayerCharacter` | Brawn: isometric camera, input (built in code), input buffer |
| `Characters/BabelRivalCharacter` | The AI rival's stats and attacks |
| `AI/BabelAIController` | Duelist AI, no Behavior Tree or NavMesh needed |
| `Game/BabelGameMode` | The run: floors, enemy waves, attack tokens, slow-mo, scaled rivals, level-ups, rewards, run end |
| `Combat/BabelStatusEffects` | Burn, chill, sunder, bleed rules (pure, unit tested) |
| `Combat/BabelWeaponArt`, `GAS/BabelGA_WeaponArt` | Special moves (weapon arts and skills): data, and the one ability that winds up, releases, dashes and leaps |
| `Animation/BabelAnimSet` | One data asset per weapon family holding its whole moveset, skill montages by kind or by skill, and directional hit reacts |
| `Data/BabelSkillTypes`, `BabelSkillCatalog` | Learnable skills, ranks and runes (rank and rune math is pure and unit tested) |
| `Progression/BabelStatBreakpoints` | Stat tiers and hybrids that unlock effects (pure, unit tested) |
| `Combat/BabelHitReact` | Hit reactions and death styles by body weight and killing blow, with their curves (pure, unit tested) |
| `Data/BabelEnemyTraits` | One signature trait per enemy and its damage rules (pure, unit tested) |
| `Data/BabelMasteries` | Rank-5 Masteries: definitions, which fit a move, stable offers (pure, unit tested) |
| `Progression/BabelBuildProfile` | Build name, force counts, slots, Concords ready and nearest, Masteries, missing roles (pure, unit tested) |
| `Movement/BabelFlow` | Dash charges, chain costs, dash strikes and cancel rules (pure, unit tested) |
| `Progression/BabelIntrinsics` | The seven champion intrinsics: definitions, plain state (hand, momentum, weave; unit tested) and the component that runs them |
| `Combat/BabelCastStyle` | Cast styles, the style each kind and family defaults to, and the cast pose curve (pure, unit tested) |
| `Data/BabelEconomyTypes`, `BabelEconomyCatalog` | Gold math (bounties, interest, prices, wrath), talisman recipes, ultimates (unit tested) |
| `Data/BabelLootTypes`, `BabelLoot` | Forged gear: rarity rolls, 27 affixes, 13 legendary powers, two-stat requirements, prices, backpack size (pure, unit tested) |
| `Data/BabelSets` | The four hybrid sets: pieces and data-driven 2 and 4 piece bonuses (unit tested) |
| `Data/BabelConsumables` | Draughts, elixirs, throws, the Phoenix Plume, belt size, shelf stock and elite drops (unit tested) |
| `Data/BabelVault` | The vault's luxury relics and their prices (unit tested) |
| `Combat/BabelTelegraphShapes` | Circle, cone, lane and ring hit tests and indicator meshes (pure, unit tested) |
| `Combat/BabelTelegraphActor` | Ground telegraph: fill, flash, land, linger as burning ground (and as a combo field) |
| `Combat/BabelComboFields` | Combo fields: six elements of lingering ground, four finishers, the 24-combo table, enemy infusion and unmaking |
| `Combat/BabelPhaseShift` | Boss phase change choreography: reel, rise, gather (rings), dive, roar |
| `Game/BabelCoach` | One-time contextual tips, queued one at a time |
| `Data/BabelAugmentTree` | Augment rarity tiers by floor and LUCK, augment prerequisites |
| `Combat/BabelProjectile` | Readable projectiles: homing, dodge-through, block, parry, Mirror Ward reflect |
| `Data/BabelEnemyTypes`, `BabelEnemyCatalog` | Enemy and attack data, the 24 enemies, wave rolling by threat budget, elite affixes |
| `Characters/BabelEnemyCharacter` | Enemy brain (spacing, kiting, attack tokens, wind-up, charge, leap, blink, spokes, pulls, summons, recovery), affixes and their death effects, greybox silhouettes |
| `Animation/BabelProceduralAnimComponent` | Spring-driven lean, bob, anticipation, strike stretch, flinch, stagger wobble, topple |
| `Animation/BabelAnimNotifyState_GrantTag` | Montage window that grants a tag: hyper armor, i-frames, parry frames on exact frames |
| `Game/BabelArena` | Kilns arena: greybox shapes (worn tiles, glowing kiln mouths, rubble), optional real materials, meshes and Niagara fire, smoke and embers, flickering fire lights, fog |
| `UI/BabelPopupStyle` | Damage-number motion (pop, arc, shiver, fall) and multikill callouts (pure, unit tested) |
| `Game/BabelMoments` | Cinematic beats: intro, wave clear, rival entrance, finishing blow, death, victory (pure curves, unit tested) |
| `Game/BabelSlice` | The vertical slice: one champion, one floor, an enemy pool, a rival and feature switches (unit tested) |
| `Core/BabelFeel` | Feel console variables and presets: hit-stop, buffer, shake, camera, cancel windows, enemy wind-ups (unit tested) |
| `Core/BabelPerf` | `stat Babel` scopes, scalability and Lumen presets, the perf report (unit tested) |
| `Animation/BabelMontageTiming` | Reads hit events and tag windows from montages, fits play rate, audits an anim set (unit tested) |
| `Combat/BabelImpactFeedback` | Layered hit feedback: impact set, sparks, floor marks, extra sound, capped light flashes (unit tested) |
| `UI/BabelHUD` | Orbs, rival bar, enemy bars with attack call-outs, wave counter, perfect-dodge flash, low-HP pulse, reward cards, character sheet |

## Animation plan

Everything runs on timers now, so it plays with no animations at all. To make it look right:

1. **Animations.** Import attack, dodge, block, hit-react and stagger animations onto the UE5 Mannequin skeleton (Tripo exports use the same skeleton preset). Turn on **Root Motion** for attacks and dodges.
2. **Montages.** Make a Montage per attack. Add a **Babel Gameplay Event** notify with tag `Event.Attack.Hit` on the impact frame, and one with `Event.Attack.ChainOpen` where the next combo hit may start. With these, the animation decides the timing; without them, the Windup/Recovery numbers do.
3. **Blueprint child.** Create `BP_Brawn` from `BabelPlayerCharacter`. Set the mesh, then fill in each Light Combo entry's Montage, the Heavy Attack Montage, and the Dodge, Block, Block Impact, Hit React and Stagger montages. Set `BP_Brawn` as Default Pawn in a Blueprint child of `BabelGameMode`.
4. **Anim Blueprint.** Reparent the anim blueprint to `BabelAnimInstance`. It exposes `Speed`, `Direction`, `Lean`, `bIsLockedOn` (switch to strafe locomotion), `bIsBlocking` (upper-body guard layer), `bIsDead` and `Fatigue`, and also:
   - `WindupAlpha` to blend an additive "coil" pose during wind-ups, and `bIsInRecovery`.
   - `HitReactDirection`, `HitReactAlpha` and `bHitReactHeavy` to pick a directional additive flinch (front, back, left, right).
   - `LocomotionPlayRate`, `StrideScale`, `OrientationWarpAngle` and `bBackpedal` for the **Stride Warping** and **Orientation Warping** nodes (the Animation Warping plugin is enabled). Play rate covers 0.8-1.25x and stride warping covers the rest, so feet stay planted at any speed. Set `AuthoredRunSpeed` to your run cycle's speed.
   - `bPerfectDodge` for a stylish recovery after a perfect dodge.
   - **Starts, stops and pivots:** `Gait` (Idle, Starting, Moving, Pivoting, Stopping), `GaitTime`, `StartAngle` (pick a start-left/right/back clip), `PivotAngle` (pick the plant foot), and `DistanceToStop` for a **Distance Matching** stop so the feet plant exactly where the capsule ends. `bSprinting` and `AccelLean` for a sprint cycle and a forward lean into starts.
   - **Turn in place:** feed `RootYawOffset` into a **Rotate Root Bone** node. While standing, the capsule can turn (lock-on tracking a target) without the feet skating; past 70 degrees `bTurningInPlace` goes true and the feet step round.
   - **Foot IK:** `FootOffsetL/R`, `FootRotationL/R`, `PelvisOffset` and `FootIKAlpha` from ground traces under `foot_l` / `foot_r`. Apply the pelvis offset, then two-bone IK per leg (or Epic's Leg IK node). Feet sit flat on steps and slopes when standing and fade out at a run.
   - `DodgeKind` (roll, sidestep left/right, backstep). The anim set also takes **DodgeForward / DodgeBack / DodgeLeft / DodgeRight** montages (any missing one falls back to Dodge), stretched to the dodge's real length so feet land when the body does.
5. **Movesets per weapon.** Create a **BabelAnimSet** data asset per weapon family (light combo, heavy, weapon art, dodge, block, front/back/left/right hit reacts, stagger), and fill the character's **Anim Sets** map. Equipping a weapon swaps the whole moveset. Hit reacts play from the side the hit came from. The anim instance also exposes `WeaponFamily` and `bTwoHanded` for stance and idle selection, and `bIsChilled` and `bIsBurning` for status additives. For skills, fill **Skill By Kind** (one slam, one throw, one leap, one blink, one cry covers all 32) and use **Skill Overrides** for signature skills. Until then skills play procedurally: a crouch into slams and leaps, a rear-back into throws and cries. `bInSpecialMove`, `SpecialMoveKind`, `bLeaping` and `bEmpowered` drive cast poses, the airborne tuck and a buff aura.
6. **Combat windows on frames.** Add the **Babel: Grant Tag Window** notify state to montages: `State.HyperArmor` over a heavy swing's armoured frames, `State.Invulnerable` over a roll's i-frames, `State.Parrying` over a parry's active frames.
7. **Secondary motion is already on.** `BabelProceduralAnimComponent` adds lean, a spring flinch away from hits, a white hit flash (overlay material) and a stagger wobble to any mesh. Enemies use it at full strength on their greybox bodies (walk bob, crouch, stretch, landing squash, death topple). On skinned champions it's toned down to sit on top of real animation.
8. **Locomotion.** Bring in Epic's **Game Animation Sample** (Motion Matching) for the base locomotion. This is the step that removes foot sliding. Keep its anim blueprint and feed the Babel variables into it for lock-on strafing and the block layer.
