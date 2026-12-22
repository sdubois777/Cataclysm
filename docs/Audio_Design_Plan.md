# Audio Implementation Plan

How the audio design in section XIII of `Cataclysm_GDD_v2.md` gets built: what
system plays it, what things are called, how they are mixed, and how a telegraph
cue is authored so it stays lined up with the animation it belongs to.

**The buses and the first 28 sounds are built, since 2026-12-21; nobody has listened
to them.** Section 7 says what is built and lists every sound. The rest is still the
plan implementation is built to. It answers issue #33.

---

## 1. MetaSounds, and no middleware

**Use Unreal's own MetaSounds. Do not license Wwise or FMOD.**

| | MetaSounds | FMOD | Wwise |
| :-- | :-- | :-- | :-- |
| Cost | Free with the engine. No licensing, no per-platform fee, no revenue threshold | Budget and revenue tiered, per title | Budget-gated free indie licence, then commercial licensing |
| Procedural audio | A full synthesis environment, node based, generating sound at runtime | Primarily sample based | Primarily sample based |
| Cost of entry | Engineering time — you build what the other two ship | Works out of the box | Works out of the box |

**Three reasons, in order of weight:**

1. **This project has no audio budget line and no audio person.** A per-title
   licence tied to budget or revenue is a commitment made before there is a
   product, and issue #501 has not even settled whether the game is sold. Free
   with the engine removes a decision that cannot be made yet.
2. **The engine version is already committed.** The project is Unreal 5.8, and
   Audio Insights — the profiling and debugging view for audio — became production
   ready in 5.8. That is the tooling gap that historically argued for middleware,
   and it closed in the version this project already uses.
3. **The design wants procedural variation more than it wants a mixing desk.**
   The one case that dominates everything is twenty Imps attacking at once. Twenty
   copies of one sample is a machine-gun artefact; twenty procedurally varied
   instances is a crowd. That is what MetaSounds is best at and what sample-based
   middleware needs work to fake.

**No MetaSound exists yet.** The first sounds are recordings that came with the bought
art packs, played as they are, with a random file and a small random change of pitch
each time (section 7). A MetaSound is still the answer where that is not enough.

**What this costs.** Engineering time, and it is real. MetaSounds gives no
authoring application for a non-programmer sound designer to work in, so anyone
brought in later works inside the editor rather than in a tool they already know.

**What would change this.** Hiring a sound designer who works in Wwise, or
shipping to a platform MetaSounds handles badly. Neither is true today, and both
would be visible well before they bite.

---

## 2. Mixing buses

Six buses, matching the priority order in section XIII. **The order is the
design, so it belongs in the bus structure rather than in per-sound volume
values**, which drift.

```
Master
├── Telegraph        enemy attack wind-ups. Ducks everything below it.
├── PlayerState      low health, damage taken, class resource
├── Combat           hit confirmation, impacts, deaths
├── Voice            enemy vocalisations
├── World            ambience, footsteps, loot, empire events
└── Music            ducked first, restored last
```

**`Telegraph` ducks every bus below it.** That is the whole point of separating
it: in the twenty-Imp case the telegraph is the sound that must survive, and the
crowd is on `Combat` and `Voice` where it can be pushed down.

**Empire events sit on `World` but bypass its ducking.** A surge warning has to
arrive during a fight, which is exactly when `World` is quietest. This is the one
exception in the structure and it is deliberate; if a second exception appears,
the structure is wrong and should be revisited rather than extended.

---

## 3. Naming

`AudioCategory_Subject_Variant`, matching the existing asset conventions in
`game/docs/content-layout.md`.

```
MS_Telegraph_Brute_Stomp          a MetaSound source
MS_Telegraph_Sentinel_Fire
MS_Voice_Imp_Attack_01            numbered variants for procedural selection
MS_Voice_Imp_Death_01
MS_Player_LowHealth
MS_Empire_SurgeWarning
SB_Telegraph                      a sound bus
SC_Demonic                        a sound class carrying damage-type identity
```

**A telegraph is named after the ability it belongs to, not after the sound it
makes.** `MS_Telegraph_Brute_Stomp` can be found from the ability; a name
describing the sound cannot, and the thing anyone searching for it will know is
the ability.

**Damage-type identity lives in a sound class, one per damage type**, so that the
eight are a set that can be compared and adjusted against each other rather than
eight unrelated decisions spread across every skill.

---

## 4. Authoring a telegraph alongside its animation

This is the part with a real trap in it, and it is the same trap the visual
telegraph work already hit.

**A telegraph cue is fired by an animation notify, not by a timer in code.** The
notify sits on the wind-up animation at the frame the wind-up begins. That is the
only way the cue and the marker stay together when the animation is retimed, and
animations here are retimed constantly: an enemy's attack animation is played to
fit its designed attack interval, at a rate of `clip length / attack interval`,
so the same clip runs at different speeds on different enemies.

**A cue fired by a timer would drift the moment a play rate changed, and nothing
would report it.**

**The two general warning sounds of 2026-12-21 use neither.** What draws the warning
announces it: the marker on the ground as it appears, or the light of a quick cast. So
the sound and the sight begin together whatever the animation does. A sound of one
attack's own, made to fit its animation, still needs the notify.

### The rule the cue has to satisfy

Section X caps an enemy's wind-up at **half its attack interval**. A cue placed by
notify inherits the animation's play rate, so its position in real time is
`notify time / play rate`. The Corrupted Sentinel plays `Fire_Planted` at 1.20, so
a notify at 1.30 seconds inside the clip fires at 1.08 seconds in play — over its
1.0 second allowance.

**So the check is on the scaled time, not the authored time.**

### What blocks this today

**Nothing measures where inside a clip the damage lands**, for any of the seven
vertical slice enemies. `game/docs/enemy-source-assets.md` says so plainly:
`SequenceLength` gives the whole animation, not the moment inside it. That is
issue #526.

**Audio telegraph authoring is blocked on #526** for the same reason the visual
telegraph is. The wind-up window cannot be filled before it is measured. This is
worth knowing before anyone starts: the sound design is not the blocker, the
measurement is.

---

## 5. What to build first

In this order, because each one makes the next testable.

1. **The bus structure and the six sound classes.** Silent, but it is the thing
   everything else attaches to, and getting it wrong later means re-routing every
   asset. **Built 2026-12-21**, the ducking too.
2. **The low-health cue.** **Built 2026-12-21.** It is the single highest-value sound in the game: in
   Heretic it is the only warning a player gets that they are about to die, and it
   needs no animation work and no measurement.
3. **Hit confirmation.** **Built 2026-12-21, with twelve creatures' attack and death
   voices.** The vertical slice's combat has never been judged by play
   (#525), and one reason is that a player cannot tell a hit landed — #518 covers
   the visual half. Audio is the cheaper half of the same problem.
4. **One enemy's telegraph, end to end**, once #526 has measured its wind-up. The
   Brute, because it is the enemy with a finished ability design and it is not the
   timing-risky one.
5. **The remaining six**, following the path the first one proved.

**Before 4 and 5, one sound for every marked attack and one for every quick cast are
built, since 2026-12-21** (section 7). They say that an attack is coming and from where,
not which one.

Music and ambience come after all of it. Nothing in them is load-bearing, and
they are the first thing ducked.

---

## 6. What this plan does not settle

- **Who authors the sound.** There is no audio person on this project and
  MetaSounds does not change that. Whether sound is commissioned, licensed from a
  library, or generated is an open question and overlaps the asset generation
  decision in issue #17.
- **A subtitle or visual equivalent for every audio cue.** Section XIII commits to
  accessibility as removing barriers of perception, which cuts both ways: a player
  who cannot hear needs the telegraph too. The visual telegraph already exists for
  combat, so the gap is the empire layer, where a surge warning may be audio only.
  Not designed here.
- **Loudness targets and platform compliance.** These matter at ship and are
  measured, not argued. Nothing to decide yet.

---

## 7. What is built

Since 2026-12-21. `docs/DECISIONS.md` of that date has the reasons.

- **One table** of sounds, `Audio/CataclysmSoundCues.cpp`: which files, which bus, how
  loud, how often. Nothing else in the game names a sound file. To change a sound,
  change its row.
- **One listener**, `UCataclysmSounds`. It hears the game's own announcements of hits,
  deaths and abilities, and looks at the player's health ten times a second. No
  ability and no creature knows that it exists.
- **The buses are engine sound classes made in C++**, with no asset
  (`FCataclysmSoundBuses`).
- **Limits:** at most four sounds of one bus at once, six for `Combat`, one for `PlayerState` and
  `Music`, eight for `Telegraph`, which is more than its sounds can ask for, and each sound has a shortest time between two starts. A place more than
  35 m from the player is not heard. **A warning always is:** from an enemy further
  than 14 m away it is placed 14 m from the player, on that enemy's side.
- **A full `Combat` bus refuses nothing** (2026-12-22): its oldest sound of the same kind
  fades out in 0.03 s and the new one begins. Blows less than 0.05 s apart are one moment
  and make one sound.
- **Every skill of the player's is heard as it is used,** hit or miss, the basic attack
  included, before anything lands. Which sound: a melee attack is a swing, heavy with a
  greatsword, a greataxe or a warhammer; a projectile that is no spell is a shot; everything
  else is a cast.
- **The swing, the shot and the cast are 8 dB under the blow that lands.**
- **Five of the `Combat` sounds are our own recordings,** made by `tools/generate_sounds.py`
  and imported by `tools/generate_sound_assets.py`. A blow is loudest within 0.01 s of its
  start.
- **The start of every file's sound data is kept in memory** once the level has begun, so
  that the first play of a file does not wait for the disk.
- **Loudness:** each file set is brought to its bus's level, 16 dB below full scale for
  `Telegraph` and `PlayerState` and 20 dB for the others, from its measured loudest
  tenth of a second.
- **The pause screen has three volumes:** Master, Combat and Voices, 0% to 100% in
  steps of 10, saved for the machine. `Telegraph` and `PlayerState` follow Master
  alone.
- **A checkout or a package without a bought pack is silent there**, with no error.
- **To listen:** in the game's console, `Cataclysm.PlaySound` lists every sound, and
  `Cataclysm.PlaySound Combat_Hit` plays one. A number after the name picks one of its
  files.

**Silent on purpose or for want of a sound:** the Imp, the Voidling and the Corrupted
Sentinel (their pack has no sounds), the Rift Duelist (its pack has none either), the
Wraith, the Lich and the Psyker (their packs have no voice),
damage taken, a skill or an attack of a follower's as it begins, class resource, ambience, loot, the empire and music.

- **While a telegraph sounds, the other five buses are at half**, 6 dB down.

**A creature's attack voice begins with its wind-up** (2026-12-22), or as it acts for an attack
with none, and it is not stopped when the wind-up is interrupted. It is not a warning. The two `Telegraph` sounds are.

**What the warning sounds do not do yet,** against "The telegraph rule" of section XIII:
they start with the marker and do not last until it ends; they are the same for all
eight damage types; and a second marker drawn within 0.4 s of another has no sound of
its own.

**Every sound in the game.** "Longest" is the longest of its files. "Loudest" is the
loudest tenth of a second in any of them, below full scale. Both were measured from the
files. A `Telegraph` file is longer than its figure and is faded out over that time.

| Sound | Bus | Asked for when | Files | Longest | Loudest | At least this long between two |
| :-- | :-- | :-- | :-- | --: | --: | --: |
| `Combat_Hit` | Combat | the player's own blow gets through | Sounds: `SFX_Hit_` 01, 02, 03, 04 | 0.22 s | -16.1 dB | 0.05 s |
| `Combat_HitShockwave` | Combat | never: the hit sound until 2026-12-22, kept for the owner to compare | Vefects: `SFX_Vefects_Shockwave_` 04_500ms, 05_500ms, 07_500ms | 0.52 s | -6.7 dB | 0.05 s |
| `Combat_SwingLight` | Combat | the player uses a melee skill or attack, with any other weapon | Sounds: `SFX_SwingLight_` 01, 02, 03, 04 | 0.24 s | -13.9 dB | none |
| `Combat_SwingHeavy` | Combat | the same with a greatsword, a greataxe or a warhammer | Sounds: `SFX_SwingHeavy_` 01, 02, 03, 04 | 0.44 s | -12.8 dB | none |
| `Combat_Shot` | Combat | the player fires a projectile that is no spell | Sounds: `SFX_Shot_` 01, 02, 03, 04 | 0.20 s | -15.2 dB | none |
| `Combat_Cast` | Combat | the player uses any other skill | Sounds: `SFX_Cast_` 01, 02, 03, 04 | 0.36 s | -12.1 dB | none |
| `Player_LowHealth` | PlayerState | health is below a fifth | ParagonKwang: `Kwang_Effort_BreathingLowHealth_` 01 | 7.47 s | -19.2 dB | 8.0 s |
| `Telegraph_GroundMarker` | Telegraph | an enemy's attack is marked on the ground | Vefects: `SFX_Vefects_Zap_Medium_` 01 | 1.20 s | -8.9 dB | 0.4 s |
| `Telegraph_QuickCast` | Telegraph | an enemy begins an attack that marks nothing on the ground as it begins: a bolt, an arrow, a gunshot | Vefects: `SFX_Vefects_Zap_Small_` 01 | 1.00 s | -9.9 dB | 0.3 s |
| `Voice_Brute_Attack` | Voice | that creature begins an attack | ParagonRampage: `Rampage_Effort_Attack_` 01, 03, 04 | 1.36 s | -13.8 dB | 1.2 s |
| `Voice_Brute_Death` | Voice | that creature dies | ParagonRampage: `Rampage_Effort_Death_` 06, 07, 18 | 2.50 s | -9.6 dB | 0.25 s |
| `Voice_AbyssalWarden_Attack` | Voice | that creature begins an attack | ParagonGrux: `Grux_Effort_Attack_` 01, 02, 03 | 1.96 s | -14.8 dB | 1.2 s |
| `Voice_AbyssalWarden_Death` | Voice | that creature dies | ParagonGrux: `Grux_Effort_Death_` 01, 02, 03 | 2.88 s | -16.6 dB | 0.25 s |
| `Voice_Gatekeeper_Attack` | Voice | that creature begins an attack | ParagonSevarog: `Sevarog_Effort_Attack_` 01, 02, 03 | 2.51 s | -15.6 dB | 1.2 s |
| `Voice_Gatekeeper_Death` | Voice | that creature dies | ParagonSevarog: `Sevarog_Effort_Death_` 01, 02, 03 | 5.16 s | -15.9 dB | 0.25 s |
| `Voice_Succubus_Attack` | Voice | that creature begins an attack | ParagonCountess: `Countess_Effort_Attack_` 01, 02, 03 | 1.20 s | -10.2 dB | 1.2 s |
| `Voice_Succubus_Death` | Voice | that creature dies | ParagonCountess: `Countess_Effort_Death_` 01, 02, 03 | 3.20 s | -11.3 dB | 0.25 s |
| `Voice_Hellhound_Attack` | Voice | that creature begins an attack | ParagonIggyScorch: `IggyScorch_Effort_Attack_` 010, 011, 012, 013, 014 | 2.08 s | -19.2 dB | 1.2 s |
| `Voice_Hellhound_Death` | Voice | that creature dies | ParagonIggyScorch: `IggyScorch_Effort_Death_` 010, 011, 012, 013, 014 | 2.52 s | -23.5 dB | 0.25 s |
| `Voice_Shieldbearer_Attack` | Voice | that creature begins an attack | ParagonTerra: `Terra_Effort_Attack_` 010, 011, 012, 013, 014 | 1.93 s | -16.9 dB | 1.2 s |
| `Voice_Shieldbearer_Death` | Voice | that creature dies | ParagonTerra: `Terra_Effort_Death_` 010, 011, 012, 013, 014 | 5.00 s | -16.0 dB | 0.25 s |
| `Voice_Archer_Attack` | Voice | that creature begins an attack | ParagonSparrow: `Sparrow_Effort_Attack_` 010, 011, 012, 013, 014 | 1.66 s | -14.3 dB | 1.2 s |
| `Voice_Archer_Death` | Voice | that creature dies | ParagonSparrow: `Sparrow_Effort_Death_` 010, 011, 012 | 3.72 s | -17.1 dB | 0.25 s |
| `Voice_Legionary_Attack` | Voice | that creature begins an attack | ParagonFengMao: `FengMao_Effort_Attack_` 01, 02, 03 | 1.13 s | -15.9 dB | 1.2 s |
| `Voice_Legionary_Death` | Voice | that creature dies | ParagonFengMao: `FengMao_Effort_Death_` 01, 02, 03, 04 | 2.85 s | -13.4 dB | 0.25 s |
| `Voice_Gunner_Attack` | Voice | that creature begins an attack | ParagonMurdock: `Murdock_Effort_Attack_` 01, 02, 03, 04, 05, 06, 07 | 1.38 s | -16.6 dB | 1.2 s |
| `Voice_Gunner_Death` | Voice | that creature dies | ParagonMurdock: `Murdock_Effort_Death_` 01, 02, 03, 04 | 3.25 s | -19.1 dB | 0.25 s |
| `Voice_Diver_Attack` | Voice | that creature begins an attack | ParagonSerath: `Serath_Effort_Attack_` 01, 02, 03 | 1.68 s | -13.0 dB | 1.2 s |
| `Voice_Diver_Death` | Voice | that creature dies | ParagonSerath: `Serath_Effort_Death_` 01, 02, 03 | 1.89 s | -12.7 dB | 0.25 s |
| `Voice_Centurion_Attack` | Voice | that creature begins an attack | ParagonKwang: `Kwang_Effort_Attack_` 01, 02, 03 | 1.32 s | -13.4 dB | 1.2 s |
| `Voice_Centurion_Death` | Voice | that creature dies | ParagonKwang: `Kwang_Effort_Death_` 01, 02, 03 | 3.19 s | -12.1 dB | 0.25 s |
| `Voice_Warlord_Attack` | Voice | that creature begins an attack | ParagonGreystone: `Greystone_Effort_Attack_` 010, 011, 012, 013, 014 | 2.16 s | -18.4 dB | 1.2 s |
| `Voice_Warlord_Death` | Voice | that creature dies | ParagonGreystone: `Greystone_Effort_Death_` 010, 011, 012, 013 | 4.27 s | -17.6 dB | 0.25 s |

---

## Sources

- Middleware comparison for Unreal 5 projects, 2026:
  [Wwise vs FMOD vs MetaSounds, StraySpark](https://www.strayspark.studio/blog/wwise-fmod-metasounds-audio-middleware-comparison),
  [MetaSounds vs Wwise, Aircada](https://aircada.com/blog/metasounds-vs-wwise),
  [MetaSounds vs FMOD, Aircada](https://aircada.com/blog/metasounds-vs-fmod)
- Audio telegraphing and readability in action role-playing games:
  [Designing for Difficulty: Readability in ARPGs, Game Developer](https://www.gamedeveloper.com/game-platforms/designing-for-difficulty-readability-in-arpgs),
  [Sound design for Wolcen: Lords of Mayhem, Oliver Smith](https://www.oliversmithsound.com/blog/sound-design-for-an-arpg-wolcen-lords-of-mayhem)
- Positional audio for off-screen threats and accessibility:
  [Xbox Accessibility Guideline 103, Microsoft](https://learn.microsoft.com/en-us/gaming/accessibility/xbox-accessibility-guidelines/103)

The two facts that decide the priority order are not from research. They are read
out of `Cataclysm_GDD_v2.md`: the lethality mode table, where Heretic hides the
heads-up display, and the wind-up cap in section X.
