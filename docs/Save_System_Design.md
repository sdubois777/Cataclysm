# Save System and Empire Persistence

This is the design for what the game writes to disk, how it is partitioned, and
what happens when the schema changes. It answers issue #21.

**What is built, as of 2026-08-20.** The whole of the writing half: the three
records, the partition rule, JSON reading and writing, the version check (the
migration chain it replaced on 2026-11-27, section 5), the clock and the write triggers,
and reading a live floor into a record and putting it back. Issues #529, #750
and #751.

**Of the choosing half, only a console command is built.** Since 2026-10-30,
`Cataclysm.LoadCharacter <character id>` (`FCataclysmSaveLoad`) reads a
character and the run it names back into the running game (#753). There is
still no new-game flow, no continue flow and no character select screen (#49).
A run saved inside an empire dungeon is loaded by entering the dungeon again at
its floor, since the same day, and is refused where that cannot be done; the
dungeon's and the floor's rule state is not restored yet (section 6). And
`ACataclysmGameMode` still begins a fresh run every session, which the command
then replaces.

| Section | Built? |
| :-- | :-- |
| 1 and 2, the three records | The record classes exist. **Many of the fields listed had no source when they were written**, because nothing in the game then produced a character level, an attribute allocation, a passive tree, the 19 equipped slots, a stash, an empire graph or a dungeon timer. Several have one now -- the 19 equipped slots since 2026-09-24, as `WornGear` -- and each record says which of its fields are still absent and why |
| 3, partitioning | Built. `UCataclysmSavePartition` |
| 4, storage format | Built. `FCataclysmSaveStorage` |
| 5, versioning | Built. `FCataclysmSaveVersion`, which reads only the current version (2026-11-27), and `game/Tests/SaveFixtures/` |
| 6, when a save is written | Built. `UCataclysmSaveWriter` holds the clock and the triggers, `FCataclysmSaveGather` reads a floor and `FCataclysmSaveApply` puts one back. **Reading back** is `FCataclysmSaveLoad`, reached only by the console command `Cataclysm.LoadCharacter`; nothing chooses a run at start-up yet |

---

## 1. Three records, not one save file

The design forces three separate persistence scopes, because three different
things have three different lifetimes and, in co-operative play, three different
owners.

| Record | Lifetime | Owner in co-op | Roughly one per |
| :-- | :-- | :-- | :-- |
| **Account** | Permanent | Each player has their own | Lethality mode |
| **Character** | Permanent, survives a failed run | Each player has their own | Character |
| **Run** | Discarded when the run ends | **Shared by the party** | Active run |

Putting these in one file makes co-operative play impossible to retrofit, which
is the specific risk issue #21 raises. Keeping them apart costs nothing now.

### Why the run record is separate and shared

`docs/Cataclysm_GDD_v2.md`, section "Co-operative Play", states that the death
penalty "is paid once for the party, not once per player" and is "charged once
against the **shared empire clock**". Section XVI's risk table states the intent
directly: "Design empire as shared resource in co-op with individual character
builds."

So the empire, the day count and the dungeon timers belong to the run, and the
run belongs to the party. Character level, passive tree, inventory and equipment
belong to the individual and travel with them out of somebody else's session.

**That split is the co-op split.** It is not an extra feature bolted on for
Phase 2; it is the same boundary the solo game already has, with more than one
character record attached to one run record.

---

## 2. What each record holds

### Account record — permanent

One per lethality mode per player, see the partition rules in section 3.

- Empire upgrade points, banked and unspent
- Empire upgrade tree allocation
- Shared stash contents
- The list of characters belonging to this partition
- Schema version

### Character record — permanent, and it survives a failed run

Issue #315 settled that **nothing in the design destroys a character**. A run
ending — defeating the boss dungeon, losing the capital, dying in the Last Stand,
or being killed by the corrupted double — costs the run and not the character. So
this record is never deleted as a consequence of play.

- Character level and experience
- Each skill's total experience, by skill row, since version 10 (issue #2764): a skill levels as it is used, and its
  level is read from this and the character's level, so the level itself is not written
- Attribute allocation
- Passive class tree allocation
- Class resource state where it persists between runs
- Inventory contents
- Equipped items, all 19 slots, with their rolled affixes and, on a weapon,
  the damage types it carries
- Cataclysmic Residue held
- **Lethality mode**, set at creation, never changes
- **Solo Self-Found flag**, set at creation, never comes off
- **Offline or online flag**, set at creation, never changes, from #505
- For a Solo Self-Found character only: its own private empire upgrade points and
  tree allocation, because it shares a tree with no other character at all
- For a Solo Self-Found character only: its own private stash, 600 slots in six
  tabs, for the same reason. An ordinary character's stash is in an account
  record instead
- Schema version

### Run record — discarded when the run ends

- Current day
- Empire graph: which cities stand, each city's population, defence, and its
  filled upgrade slots — 3 slots, or 2 under Heretic
- Active dungeons, their modifiers, their depth and their resolve timers
- Surge schedule and pending surges
- **Where the run's one source of chance had got to.** A run is generated from a
  single seeded random stream, so restoring the board without the stream's
  position would put the same cities and the same dungeons back and then roll a
  different future onto them. **The position reached is saved, not the seed the
  run started from**, and the two are not interchangeable: restoring the seed
  replays every surge the run has already generated
- Cataclysm quest progress, for example rifts sealed of the ten Hell on Earth
  requires
- **The Cataclysm boss dungeon's arenas and contributions**, since 2026-12-04
  (issue #3037, slice S2): the arenas on the boss dungeon, one per active
  Cataclysm in order, and every ordinary dungeon defeated with its sender and
  sub-type. No version was raised: a file without them is converted on load,
  each ordinary dungeon it counted becoming a contribution with no sender, and
  the boss given one arena per active Cataclysm
- The identifiers of the character records taking part, one in solo play and up
  to four in co-operative play
- **The floor being fought on, as it stands**: where each character is, the
  health of every creature still alive, each creature's rarity and modifiers,
  and items lying on the floor that were not picked up. This is what lets a
  player who was cut off come back into the same fight rather than to the
  start of it. Section 6 says exactly how much of a fight is restored, and
  what is deliberately not
- Schema version

---

## 3. How saves are partitioned

Partitioning is not a storage convenience here. It is a rule the design already
made, and the save layout has to enforce it because it is the only place it can
be enforced.

`docs/Cataclysm_GDD_v2.md`, section "Difficulty Options":

> **Each lethality mode has its own empire upgrade tree.** A character's empire
> meta-progression is shared with every other character in the same mode and with
> no character in another one.

> **The shared stash and the auction house are partitioned the same way.**
> Standard characters share one stash and one market, Hardcore characters share a
> second pair, and Heretic characters share a third. Nothing moves between them.

> **Solo Self-Found is stricter than that** [...] A Solo Self-Found character has
> its own empire upgrade tree shared with no other character at all — not with the
> others in its lethality mode, and not with another Solo Self-Found character.

### The rule as it applies to storage

| Character is | Reads and writes which account record | Stash |
| :-- | :-- | :-- |
| Online Standard, not Solo Self-Found | The online Standard account record | Shared online Standard stash |
| Online Hardcore, not Solo Self-Found | The online Hardcore account record | Shared online Hardcore stash |
| Online Heretic, not Solo Self-Found | The online Heretic account record | Shared online Heretic stash |
| Offline Standard, not Solo Self-Found | The offline Standard account record | Shared offline Standard stash |
| Offline Hardcore, not Solo Self-Found | The offline Hardcore account record | Shared offline Hardcore stash |
| Offline Heretic, not Solo Self-Found | The offline Heretic account record | Shared offline Heretic stash |
| Any mode, either population, **Solo Self-Found** | **None.** Its empire tree lives in its own character record | **Its own private stash**, 600 slots, shared with nobody. It lives in the same character record |

**A Solo Self-Found character touches no account record at all.** That is the
cleanest expression of the design rule, and it means the strictest mode is also
the simplest to store: one file, self-contained. The private stash does not
change that, because it lives in the character record beside the private empire
tree rather than in an account record.

**It does make that file much larger**, and anybody implementing this should
expect it. An ordinary character record holds a bag of 240 cells, which is about 48
pieces and never more than 240, each with the cell its top left corner is in, and 19 equipped
items; a Solo Self-Found one holds those plus 600 stash slots, so the worst case
is about ten times the item data. Every one of those items carries its rolled
affixes.

### The offline and online split

#505, landed 2026-08-10, settled that a character is created offline or online
and never changes in either direction, and that offline characters have no
auction house and no ladder. The reasoning follows Last Epoch and Diablo II's
open and closed realms: local files can be edited, so the two populations are
kept permanently non-transferable.

**#505 did not say whether the two populations also have separate stashes and
separate empire trees, and neither did the design document.** That was issue
#528, and it was answered by the project owner on 2026-08-14: **separate.** An
offline character and an online character share no empire upgrade tree, no
stash, no market and no balance of gold, whatever their lethality mode.
`docs/Cataclysm_GDD_v2.md` states it in section II beside the lethality mode
partition rules, and `docs/DECISIONS.md` carries the reasoning and the sources.

The answer was forced rather than chosen. A shared stash that both an offline and
an online character can reach is a transfer route between the two populations,
which is exactly what the non-transferability rule exists to prevent: an item
edited into a local save would reach the auction house and the ladder through it.

So the partition key is **offline-or-online × lethality mode**, giving up to
six account records per player, plus one self-contained record per Solo
Self-Found character.

**Both halves of that are bounded.** An account holds 24 characters as one pool
across both populations and all three lethality modes, so the worst case is six
account records and 24 character records, of which at most 24 are Solo
Self-Found. That matters to the format because a Solo Self-Found character record
is the largest object in it: it carries a private 600-slot stash and a private
empire upgrade tree as well as the ordinary bag of 240 cells and 19 equipped
items.

---

## 4. Storage format

**Use Unreal's `USaveGame` subclasses, serialised as JSON, with an explicit
schema version as the first field.**

### Why `USaveGame` rather than writing files directly

It is the engine's own mechanism, it goes through `ISaveGameSystem`, and it is
the only route that works unchanged on consoles, where raw file access is
restricted. Section XV lists platform ports, so writing straight to a file path
would have to be undone later.

**Not through `UGameplayStatics::SaveGameToSlot`, though, and this cost a cycle
to find out.** That call takes a `USaveGame` object and serialises it with the
engine's binary archive, so using it would throw away the readable file this
section chose JSON for. `SaveDataToSlot` and `LoadDataFromSlot` take raw bytes
and reach the same `ISaveGameSystem` underneath, so the JSON is built here and
the bytes handed to the engine. The platform abstraction is kept and the file
stays readable. Section 6 records the same finding for the asynchronous write.

Mark persisted fields `UPROPERTY(SaveGame)` and serialise with an archive that has
`ArIsSaveGame = true`, so the set of persisted fields is declared on the field
rather than maintained in a separate list that drifts.

### Why JSON rather than the engine's default binary

The two ends of this trade are both occupied by shipped games in this genre.
**Last Epoch writes JSON**, in `AppData\LocalLow\Eleventh Hour Games\Last Epoch\Saves`,
with a short magic prefix. **Grim Dawn writes a custom binary format**, `.gdc`
files under `Documents\My Games\Grim Dawn\save`.

JSON is right here for three reasons specific to this project:

1. **This game will change constantly through development and Early Access**, which
   issue #21 names as the reason to design for change from the start. A readable
   file can be inspected, diffed and tested by hand; a binary one cannot. (The
   migration chain that reason was first given for was removed on 2026-11-27,
   section 5; the reason for a readable file stands.)
2. **The project already follows Last Epoch's architecture.** #505 adopted its
   offline and online split by name. Following its storage choice too is
   consistent, and its offline saves are the closest working example of exactly
   what this document describes.
3. **The cost of JSON is size and load time**, and both are affordable at this
   scale. The largest record is a stash, and the alternative only matters at sizes
   this game does not reach.

`FJsonObjectConverter::UStructToJsonObjectString` and `JsonObjectStringToUStruct`
do the conversion, so the JSON path is engine-supported rather than hand-rolled.

**Binary becomes the right answer if load time is measured and found to be a
problem.** Measure before switching; do not switch on principle.

### Where saves live

`FPlatformMisc::GetProjectSavedDirectory()` — that is `Saved/SaveGames/` under the
project during development, and the platform's own location in a packaged build.
Do not hard-code a path.

Suggested slot names, one record per slot:

```
Account_Online_Standard
Account_Online_Hardcore
Account_Online_Heretic
Account_Offline_Standard
Account_Offline_Hardcore
Account_Offline_Heretic
Character_<guid>
Run_<guid>
```

A character is identified by a generated `FGuid` and not by its name, so renaming
is free and two characters may share a name.

**Each slot can have two companion slots on Windows, since 2026-12-16:**
`<slot>_Previous`, the last record the slot held that was a whole JSON object, and
`<slot>_Writing`, a new record not yet moved into place. A write flushes the new
bytes to `_Writing` and then moves it over the slot, so that a power cut is meant to
leave the old file or the new one rather than a zero-filled one. A slot that is not
a JSON object, or is missing beside a `_Writing` file, is read from `_Previous` with
a warning. Deleting a character deletes the companions too. `docs/DECISIONS.md`
(2026-12-16) has the reasons and what remains unproven: no Microsoft page calls the
move atomic, it has not been tested by cutting power, and the drive's own cache is
outside what the flush promises.

---

## 5. Schema versioning: only the current version is read

**The owner's ruling of 2026-11-27, their chosen option verbatim: "Remove; old saves reset".** Issue #2928
slice 12. The game has not shipped and no player holds an old save, so the 45-step migration chain that
brought older records forward (account at version 8, character at 18, run at 22), its tests and its 48
example files were removed. A record whose version is not this build's is refused, and a future change to a
record needs no upgrade step.

**This section said the opposite until that day.** It opened: "a format that cannot migrate means discarding
player progress at every patch", and required a chain of single-step migrations, each never reading the game's
data tables, a backup written before any step ran, and an example save file committed for every historical
version. That was the rule while the save format was meant to carry players through Early Access; the owner
chose to reset instead while nothing has shipped. Its history is in git and in `docs/DECISIONS.md`.

### The rules

1. **Every record carries an integer `SchemaVersion` as its first field.** First,
   so it can be read without parsing the rest, which is what lets a record of
   another version be refused before it is interpreted.
2. **The version is per record type.** An account record and a character record
   version independently. Bumping one refuses only the old files of that one.
3. **Only this build's version is read** (`FCataclysmSaveVersion`). A record from
   an OLDER build is refused, reported plainly ("written by an older build ... saves
   from before version N are not kept, and the file is left as it is"), listed on
   the character select screen as an unreadable save, and left on disk untouched:
   nothing rewrites or deletes it unless the player deletes it from that screen.
4. **A record from a NEWER build is refused, not guessed at**, as before. Silently
   loading a newer save loses data.
5. **A run of another version refuses its character too.** Beginning a new run
   would write over the character's `CurrentRunId` and lose the run in that file
   (ruled for a newer run on 2026-10-30, and the same for an older one).
6. **Nothing is written back on a read, and no backup is made for a version.**
   Backups existed only for migration. Deleting a character still deletes the
   `_BackupOfVersion<N>` slots an older build's migration left beside it. **The
   `<slot>_Previous` copy is not such a backup:** since 2026-12-16 every write on
   Windows keeps the slot's last whole record beside it, so that a power cut
   during a write is meant to leave a readable copy ("Where saves live", section 4).
   A record of another version is refused and does not fall back to that copy.

### What a version bump means in practice

**A field added to a record does not raise its version when an older file without
it is still read correctly.** Two kinds of field are read correctly from an older
file: one whose default is right when the key is missing, because the reader is not
strict and a missing field keeps its default, and one that a conversion on load
derives from what the older file holds. **The version is raised only when an older
file cannot be read correctly by a default or by a conversion.**

This rule is the coordinating session's ruling of 2026-12-04, made from the owner's
sentence about the boss-room change, verbatim: "Hopefully you can preserve my save
with that change" (issue #3037; `docs/DECISIONS.md` has the entry). From 2026-11-01
until then, every field added raised the version, including one with a sensible
default.

**Every field added without a raise needs two things.**

- Its record's example file in `game/Tests/SaveFixtures/` gains the field, because
  `Cataclysm.SaveRecords.EveryFixtureHoldsEveryFieldItsRecordWrites` requires each
  committed example file to hold every field its record writes.
- A test shows that a file without the field still loads correctly.
  `Cataclysm.SaveRecords.AFileWithoutThePartOfADayStillLoads` is the precedent.

**A raise refuses every save of that record written before.** There is no upgrade
step (the owner's "Remove; old saves reset" of 2026-11-27, at the top of this
section), so raising a
version is the owner's choice. A change worth refusing every old character for
should say so in the change.

### Testing it

**One committed example file per record, at its current version**, in
`game/Tests/SaveFixtures/` (`Account_v8.json`, `Character_v19.json`, `Run_v23.json`),
and its `README.md` says what to do when a version is raised. The files are written
by hand rather than by the code that reads them, because a test that writes a save
with the current code and reads it back proves only that the code agrees with
itself.

**The refusal is tested** by `Cataclysm.SaveVersion.AnOlderRecordIsRefusedAndACurrentOneLoads`:
a character record one version older is refused by the check, by a read from its
slot (which leaves the file byte for byte as it was, with no backup) and by the
character list, while the same record at the current version reads whole. And
`Cataclysm.SaveVersion.ARecordFromANewerBuildIsRefusedRatherThanGuessedAt` and
`ARecordWithNoUsableVersionIsRefused` hold the other two refusals.

---

## 6. When a save is written, and what quitting costs

**The game saves itself, often, and there is no manual save.** The project owner
set this on 2026-08-20: a Hardcore character must not be able to leave a losing
boss fight by closing the game, and a player who is cut off must come back where
they were.

### What resuming restores, and what it does not

Decided 2026-08-20: **a neutral restart with the damage kept.**

| Restored | Not restored |
| :-- | :-- |
| Which floor, and where on it the character is standing | Any wind-up in progress. Every creature resumes from a still moment |
| The character's health, mana and energy shield | Projectiles and ground effects already in flight |
| Every creature that was alive, with the health it had. **A boss keeps every point taken off it** | How far through its attack cycle each creature was |
| Each creature's rarity and its modifiers, which of them the floor gave (Unstable Dimensions' reality), and how far it sees, since 2026-10-30 | Remaining durations on buffs and debuffs |
| Items lying on the floor that were not picked up | The ability the character was casting |
| The charges in each potion slot, and the drinks taken this walk, since 2026-10-30 | **One floor's rule state, for now**: its altars, boxes, totems and the rest, the tithe angels, and the echoes standing. A load inside an empire dungeon builds the floor as a floor starting, with the creatures its rules raise placed fresh. Every one whose use pays a reward or charges a cost must be saved, because quitting buys a breather and not a reset; #753's Group 3 does it. Decided 2026-10-30. **The rebuilt floor is the floor that was saved, since Group 3a:** its pillars and pits stand, a Horde arena past its first wave is carved with its objects, and its objects are placed without regard to what stood before them, so each is found again by its rule and placement index. **The objects a choice is made at come back used, since Group 3b:** each used one is saved by its rule, the order its rule placed it in and the choice, and a load marks it used without its reward or cost again; the angels a tithe owes, the pact offer, the gate opened, the banner's hold and the rifts' gift and chamber come back with them. Pandora's Box rolls from the floor's seed and the box's placement index. **The rules' creatures and counters come back too, since Group 3c-1:** the Heavenly Core, Quarantine Breach (and its patches at the burn charged), the Infection Bloom, the Abyssal Rifts (each rift's health left and seconds stood, and its hunters as records of their rift, since issue #2864 and run record version 18; until then the one rift's state, an open one loading closed and failed), Infested Veins, the Pestilent beacons, Obsidian Sarcophagi, the Angelic statues and the Soul Chains bearers and gates, each by its place in its rule's list and without any death's reward or cost again. **And what is held and attached, since Group 3c-2:** Warzone's seconds at each point and its captured points with their shortcuts open, the Labrynth's gates and the stream its swaps are drawn on, and the voidlings attached; Warzone's wave clock and the Labrynth's seconds to its next swap are timers and restart. **And the roles the rules give floor creatures, since Group 3d-1:** each creature's Lightforged Walls section, the Plaguebearer and its stacks, Quarantine Breach's released creatures, and Famished Beasts' eaters; and Echoes of the Past saved as struck, so echoes that struck before a save do not strike again, while a strike still pending is kept and its clock restarts. **And, since Group 3d-2:** Morale Break's groups, leaders, panicked and escaped, the Plague Harbingers and their trails at the burn charged, Grim Totems' cleanse on each creature, the Reality chamber's rift left unarmed after a carry, and Carrion Feast's count of carcasses eaten; Morale Break's flight and time away restart. **And the creatures a floor object raised, since Group 3d-3a:** a refused tithe's angels, an activated relic's spirits, an embraced totem's Elites, a planted banner's assailants and a Pandora's Box's standing wave, each saved as a record with a tag naming its rule, its health kept, put back into its rule's list and counted by the stairs and the clear as before; the box's waves not yet come by how many have come. **And, since Group 3d-3b:** a woken statue's warden, Warzone's attackers and allies (the allies still the player's), voidlings, and Carrion Feast's feeders with their own maximum, as records; its carcasses as positions, their seconds lain restarting. **And, since Group 3d-4a:** Plague Convergence's start, stacks and creatures; a standing Infection Bloom's waves, spread and health; a trick's pair; an Unstable Portal's Warden; and a raised creature's mark on its drop. **And, since Group 3d-4b:** the Reaper, still unable to be hurt; the Corrupted Stalker standing and where, raised again at once there; and Portal Unleashing's creatures, each with its portal |
| What the dungeon's rules have built up across its floors: the Starvation Curse's and Chaos Touched's stacks, the Pact of Temptation's buff and curses, Blood Debt, Blood Price, Wasting Sickness, Infernal Beacons and the rest of #753's Group 1, since 2026-10-30. Written back after the floor is rebuilt, because a floor's start adds to some of them itself | **For now, a scrap trap, a warhound, Tyrant's minion, the two Bone Giants, and a re-summon still waiting at the save** (Press-Ganged, Rekindled): a known gap, which the next change closes (ruled 2026-12-04); and the moment a thrall came under command, a time |
| A creature the player commands, a thrall, under the player's command, with the Fervour it holds back and its health as it was; the souls Soul Harvest's creatures hold, a soul still floating counted as arrived at the creature it was bound for (since 2026-11-17, #1671; the soul itself is not restored, as a projectile is not); the boss Nothing Is Forgotten fed; the Corrupted Stalker's hunt, Echoes of the Past's lists and Nihil's Embrace's walked distance; and the player's class resource, since 2026-10-30 (#753, Group 2). A thrall is re-linked, not taken again, because taking one heals it to full. The Imps a taken Gatekeeper called come back on the player's side, beside their Gatekeeper when it lives, since 2026-12-21; until then they came back as enemies | |
| The minions, gadgets and traps the player commands, since 2026-12-04, on the owner's ruling "Keep them (Recommended)": where each stood, with its health, the Fervour it holds back and the time it had left, and linked again to the skill that made it when the character still holds that skill. One whose skill is not held comes back all the same, except a trap that casts its skill's own row, which has no row to cast without the skill and is not put back. What its placing did (events, Fervour gained, a bolting) is not done again, and its interval clocks restart, as every creature resumes from a still moment | |

**What a player gains by quitting mid-fight is a breather, not a reset.** They
come back at the health they had, standing in front of a boss at the health it
had.

**A creature also carries what full health would be**, which the table above does
not say and which is not redundant. A creature’s maximum health belongs to the
ENCOUNTER rather than to the species -- the same Brute is tougher deeper in a
dungeon -- so a restored creature that fell back on its class default would have
the wrong maximum, and the health left would be clamped down to it. That was a
real failure caught by a test: a boss with 137 health left came back with 100.

**Why the mid-blow state is deliberately left out.** It is the data most likely to
change shape with every patch — a creature's brain, how far into a wind-up it is,
a projectile's flight — and a persisted field whose shape changes takes a version
bump, which refuses every older save (section 5). Persisting combat choreography would
mean refusing saves every patch for state nobody wants preserved, which is the cost with none of the
benefit. Keeping the damage and dropping the choreography removes what the escape
is worth while leaving the save format stable.

**It can be tightened later without changing anything else.** If play shows the
breather is worth having, individual pieces of the right-hand column can move to
the left one at a time, each as its own schema bump.

### When a save is written

Two triggers, and both are needed:

1. **On a clock**, so nothing is ever far from being written.
2. **On events that matter, immediately.** A fight starting, a creature dying, the
   character's health falling through a threshold, changing floor, an item
   entering or leaving the inventory, a character being created.

The second is what makes the gap inside a fight near zero without writing
constantly while a player walks around a city. **The interval and the health
threshold are tuning constants and only playing settles them.**

**What counts as a fight starting**, since 2026-12-21. A creature or a minion that
had no target finds one, and one of these is true:

1. **It is a boss**, whoever else is already fighting: a Gatekeeper of any kind, a
   Cataclysm arena's boss, or any creature at the Boss rung or above. Leaving a
   losing boss fight is what the frequent saving is there to stop, so a boss's
   start never waits for the next event or the clock. A boss that finds one of the
   player's minions first counts too. One the player commands does not.
2. **It found the player, and nobody else was fighting that player.**
3. **It found anybody else, and nobody at all was fighting.** This is the player's
   minions starting a fight of their own.

The second creature of a pack to notice the player is therefore not a fight
starting, nor is a minion finding its next target while others fight. **Nor is
going from a target that died straight to the next one**: the kill has just been
saved. Until 2026-12-21 every creature and every minion that found a target
counted, so one pack wrote the whole run record once for each of its members.

### What raises each trigger today

| Trigger | What raises it |
| :-- | :-- |
| The clock | `UCataclysmSaveWriter::Tick`, every 15 seconds. **A starting figure, not a measured one** |
| A fight starting | `ACataclysmEnemyController::Think`, the moment a creature or a minion notices somebody it could not see before, when `StartsAFight` says that starts a fight: the three rules above |
| A creature dying | `ACataclysmEnemyCharacter::HandleDeath` |
| Health falling through the threshold | `UCataclysmSaveWriter::Tick`, sampling once a frame at half of maximum health. **Also a starting figure** |
| Changing floor | `ACataclysmDungeonGameMode::GoToFloor` calls `UCataclysmSaveWriter::SetFloor`, while the writer is writing, with the dungeon's name, the floor number, whether the floor is the dark floor a fall leads to, and the floor fallen from. `ACataclysmDungeonGameMode::LeaveEmpireDungeon` calls it as well when the dungeon is left from the dark floor. `SetFloor` raises the trigger when any of the four differs from what the writer holds. **And a walk begun on arriving from the capital** raises it once the dungeon is entered, since 2026-11-17 (#2733 slice 3), because floor 1 of the dungeon is the floor the level already held and `SetFloor` would not |
| An item entering or leaving the inventory | `UCataclysmInventoryComponent`, on adding an item, stacking a material and emptying a slot. **And gold picked up**, since issue #2742's first slice: `UCataclysmDropPickup::BankGold`, because the run record's floor loses the piles and a Solo Self-Found character's own gold is in its character record |
| The account record changing | `ACataclysmDungeonGameMode::BankTheDefeatsEmpirePoints`, banking a defeated dungeon's empire upgrade points; `UCataclysmDropPickup::BankGold`, when gold picked up went to the account; `UCataclysmCityUpgradePurchase::Buy`, when the account paid for a city upgrade; and `UCataclysmGameInstance::NoteTheEmpireTreeChanged`, for a lethality mode's empire upgrade tree, when a point is bought, an option chosen or the tree respecced (issue #2741 slices 1b and 1c; a Solo Self-Found character's own tree raises the last row's trigger instead). The account record only, asynchronously |
| A city upgrade being bought | `UCataclysmCityUpgradePurchase::Buy`, once it has taken the price and the run has recorded the upgrade: the run record, which holds the city's upgrade, and the character record, which holds a Solo Self-Found character's own gold, asynchronously. Since issue #2742's second slice; until then nothing raised a save for a purchase, and the upgrade waited for the clock |
| A character being created | `ACataclysmGameMode::MakeThePendingCharacter`, once a character made on the front end's new-character screen has its name, partition and creation choice applied when its level begins. The character record and the run record, asynchronously, so the select screen lists it at once. Since select-screen step 4a (#753) |
| The character dying | `ACataclysmPlayerCharacter::HandleDeath`, **before the character is marked dead**, so the record holds it where it fell rather than a floor with nobody on it |
| A death having been paid for | `ACataclysmPlayerCharacter::Revive`, last: after the dungeon is ended, the death's days are charged and the character stands. The run record only, asynchronously. Since 2026-10-30 (#753) |
| The character leaving the level | `UCataclysmSaveWriter::HandOver`, called when the player travels: the capital's Walk, the last floor's stairs, and a death that ended a walk. The character record and the run record, **synchronously**, with no floor held, and then the departing level writes nothing more. The next level loads the character from them. Since 2026-11-17 (#2733 slice 3) |
| The empire upgrade tree being respecced | `UCataclysmGameInstance::RespecEmpireTree`, after the days the respec cost have passed in the run and after the record that holds the tree is written: so the run record holds those days. The run record only, asynchronously, and **written even when an earlier write in the frame wrote the run record**, because that write gathered the run before the days passed. Since issue #2741 slice 1b |
| A Solo Self-Found character's own empire points or tree changing | `UCataclysmGameInstance::NoteTheEmpireTreeChanged`, for such a character: a defeated dungeon's award banked (`ACataclysmDungeonGameMode::BankTheDefeatsEmpirePoints`), a point bought, an option chosen, and a respec (which raises the row above after it). The character record, which holds the character's own bank and tree, and the run record, asynchronously. The run record's write obeys the once-a-frame rule; the character record's does not depend on it, since `UCataclysmSaveWriter::NoteTrigger` asks for each record on its own. Since issue #2741 slice 1c |
| The class passives or the attribute points being respecced for days | `FCataclysmBuildRespec::Respec`, after the days have passed in the run and the points are back. The run record, which holds the days, and then the character record, which holds the points, asynchronously, and **the run record is written even when an earlier write in the frame wrote it**. They are two files: a crash after the first is written and before the second is loses the days and gives no points, and never the reverse. Since 2026-12-21 |
| The character's passive tree, attribute points or skill choices changing | `ACataclysmPlayerState`, when the player changes the build: `SpendPassivePoint`, `ChoosePassiveOption`, `ResetPassivePoints`, `SpendAttributePoints`, `ResetAttributePoints`, `ChooseSkill` and `ForgetSkillChoice`, which the skill screen and `Cataclysm.AssignSkill` call, and `ChooseBasicAttackWeapon`, which the skill screen's Basic column calls (since 2026-12-03). **Never by a load**: a load puts saved choices back through `AssignSkill` and the `Restore` functions, which raise nothing. The character record, which holds all of it, and the run record, asynchronously, one write for each act; the run record's write obeys the once-a-frame rule. Since issue #2763; until then nothing wrote a point spent until the next item, death or trip, and the project owner lost passive points by stopping Play In Editor in a dungeon on 2026-11-19 |

**The run record is written at most once a frame**, unless it is a death, the
paying for one, a run won, a character created, the character leaving the level,
a change of floor, a city upgrade bought, a craft at the forge, or a respec of the
empire upgrade tree, the class passives or the attribute points, each of which replaces what an earlier write that frame put on disk. A change of
floor joined them on 2026-11-18 (#2733 slice 3), after a walk begun on arrival was
found skipped behind an earlier write in its frame. A city upgrade bought joined
them the same day (#2742's second slice): its gold is written apart, with the
account record, so a skipped run record would keep the gold spent and lose the
upgrade. A respec of the empire upgrade tree joined them the same day too (#2741
slice 1b), for the same reason: its points are written apart, and a skipped run
record would keep the points returned and lose the days the respec cost. This
sentence left the respec out until slice 1c, and the forge's craft, which joined
on 2026-11-19, until 2026-12-21, when the character's own two respecs joined: a
skipped run record would keep their points and lose their days. **The rule skips the run record's
write and nothing else**: a trigger that also writes the character record or the
account record writes it whatever the run record's write did.
Several creatures dying together raise several triggers in one frame, and each
write but the last would be overwritten before it reached the disk.

**The health threshold is sampled once a frame rather than checked inside the
damage calculation.** That is at most one frame later than the blow that
caused it, and it keeps the save system out of the path every hit in the game
runs through.

**A paused game writes nothing, and no record holds a pause.** Esc pauses the
game since 2026-11-24 (the design document's Pausing, under Controls and Key
Bindings). The clock stops with it: `UCataclysmSaveWriter` is a tickable world
subsystem, and the engine does not tick one while the world is paused. The
events in the table above come from play, which has stopped, so play raises
none during a pause; a console command that changes the character still writes
it, as the character is. The pause itself belongs to the world (its pauser),
which no record gathers, so a character continued or loaded always starts
running, and quitting from a pause keeps what the last write held, as quitting
at any other moment does.

### Death is written first, and synchronously

The one rule that cannot be relaxed. For a Hardcore character, death is the event
this whole feature exists to make stick, so it is written in the same frame the
health reaches zero, through the synchronous write, before the death is otherwise
processed. Everything else may be written asynchronously. Since 2026-12-26 an
asynchronous write that has a newer one for its slot behind it writes nothing,
and the game waits for the writes still under way as it closes.

**The hand-over before a level change is the one other synchronous write.** A trip
between the capital and a dungeon is a save and a load: the departing level writes
the character record and the run record, and the next level loads the character
from them by the identifier the game instance carries across. An asynchronous
write could still be in flight when that load reads the slot, so this one is
written before the level changes; a loading screen follows it, so the stall is not
seen. It waits for any earlier write to the same slot to finish, so it lands last,
and the departing level writes nothing after it. Decided 2026-11-17 (#2733 slice
3), by the coordinating session.

**A record with no floor puts the character back without its place.** The capital
has no floor, and the hand-over is written with none, so on such a record the load
puts back health, mana, energy shield, the class resource and the potions, and
leaves the character at the level's own start: the capital's player start, or the
dungeon's entrance once its walk begins. A place saved in one level means nothing
in another. Decided 2026-11-17 (#2733 slice 3).

**A record with a floor puts the character back where it stood, and the level's start leaves it there.** Continue on
a character saved inside a dungeon loads it inside the dungeon level's start (in `ACataclysmGameMode::StartPlay`, which
`ACataclysmDungeonGameMode::StartPlay` calls once it has built a floor), and until 2026-11-24 the dungeon level's start then stood the
character at the floor's entrance: in a launched game the engine spawns the player's pawn at login, before play begins,
so that move reached the character the load had just put back. Every resume inside a dungeon came back at the floor's
start while the log said "placed where it was saved" (#2858). The level's start now asks whether the load put the
character in its place (`ACataclysmGameMode::PendingLoadPutTheCharacterWhereSaved`) and leaves it there. **Nor does it
start the floor a second time**: the resumed floor's own start reaches the character before its place and health are
put back, and the level's start no longer raises `floor_start` afterwards, so "You start every dungeon floor at 30%-50%
of your maximum HP" does not cap the health a resume put back. Ruled a defect by the coordinating session on
2026-11-24. **Each run
record write logs the place it holds and the trigger that raised it, and a load logs where the character stands just
after the put-back and again a second later**, so a playtest log can tell a save that held the wrong place from a load
that moved the character afterwards.

**Paying for a death is written too, and it is an ordinary write.**
`ACataclysmPlayerCharacter::Revive` raises `DeathProcessed` once the dungeon is
ended, the death's days are charged and the character stands, so the record on
disk stops holding a death that has been paid for. Without it a crash before the
next clock write would leave the unpaid death on disk, and a load, which runs the
death again from such a record, would charge it a second time. It is
asynchronous, like every write but the death's: the rule above is about the
death itself, and this write only closes the gap after the penalty. Like the
death, it is written even when another write took the run record in the same
frame. Decided 2026-10-30 (#753).

### Writing must not stall the frame

`UGameplayStatics::AsyncSaveGameToSlot` takes a `USaveGame` object and serialises
it with the engine's binary archive, which would throw away the readable file
section 4 chose JSON for. The route that keeps both, and it is the engine's own:
gather the state on the game thread, then do the rest away from it.

**Since 2026-12-21 the JSON is built away from the game thread too.** The game
thread gathers the record and copies its persisted fields; the save's own task
turns the copy into text and writes it, and its callback returns on the game
thread. The copy is what makes that safe: the next frame gathers into the same
record. **So no persisted field may point at an object**, because a copy does not
keep the object alive; `Cataclysm.SaveCost.NoRecordPersistsAPointerToAnObject`
checks every one. The two synchronous writes, a death and the hand-over, still do
all of it on the game thread before they return.

**How long a fight can go unsaved did not change on 2026-12-21.** The longest is
the clock's 15 seconds, in a fight where nothing dies, nothing is picked up and the
character's health crosses no threshold. That was already so for a fight against one
creature, which raises "a fight starting" once. What went is the repeated write as
each further creature of a pack noticed the player.

### The three records already pay for this

The thing that changes constantly is the run. The thing that is large is the
account record's 600-slot stash. They are separate records, so they are written on
separate triggers: the run record on the cadence above, the account record only
when it actually changes. That split was made in section 1 for a different reason
and it is what makes a frequent save affordable.

### What this does not prevent, said plainly

**An offline save file can be copied before a boss and put back afterwards.** No
arrangement of writes prevents that. Section 7 already accepted that local files
can be edited, from #505, and this does not change it.

**Full enforcement exists only for an online character**, whose record is held
where the player cannot reach it. An offline Hardcore character is on its honour.
The game should say so plainly rather than implying a guarantee it does not have.

### The escape moves to whatever other way out exists

Path of Exile 2 removed logout macros, and players on its official forum report
that the escape simply moved: a boss fight can be paused, and "Respawn at
Checkpoint" taken instead. **So every other way out of a fight has to answer the
same rule or this work buys nothing.** In this design that means the Last Stand
and any town portal or dungeon exit. It is named here because it is the failure
this feature is most likely to have.

---

## 7. What this design deliberately does not settle

- **Whether an offline character can be converted to an online one**, one way,
  leaving everything behind. Diablo II allows the safe direction and blocks the
  unsafe one. Nobody has asked for it and nothing here depends on it.
- **Anti-tamper for offline saves.** #505 accepted that local files can be edited
  and answered it by making offline and online populations non-transferable, so
  the save format does not need to resist editing. If a checksum is wanted anyway,
  it is additive and does not change anything above.
- **Cloud saves and how conflicts resolve.** Depends on the answer to #501, the
  business model question. Not designed here.
- **Auction house and ladder storage.** Server-side, not a save file, and
  downstream of #501. #57, #58 and #179 cover them.
- **The exact autosave interval, in seconds.** Section 6 settles that there IS
  one, that it is joined by writes on events, and that death is written
  synchronously. The number itself is a tuning constant that needs a measured
  write cost, and there is still nothing to measure.

---

## Sources

The format comparison was taken from how shipped games in the genre solve it:

- Last Epoch's offline saves are JSON, at `AppData\LocalLow\Eleventh Hour Games\Last Epoch\Saves`
  — [save file location](https://steamcommunity.com/app/899770/discussions/0/4338725580143851622/),
  [save editor thread describing the JSON format](https://fearlessrevolution.com/viewtopic.php?t=17089)
- Grim Dawn uses a custom binary `.gdc` format, at `Documents\My Games\Grim Dawn\save`
  — [PCGamingWiki](https://www.pcgamingwiki.com/wiki/Grim_Dawn)

The rules in section 6 about quitting a fight were taken from what shipped
games do about it:

- Diablo IV hardcore holds the character in the world for **10 seconds** after
  a logout is started, and it can die during them: "Leaving the game instantly
  is NOT an easy escape of your inevitable doom". A Scroll of Escape is
  consumed automatically if the player disconnects while monsters are attacking
  them — [Maxroll hardcore guide](https://maxroll.gg/d4/resources/hardcore-guide)
- Path of Exile 1 permits instant logout as a defensive technique, and a
  single-button logout macro is explicitly allowed
- Path of Exile 2 removed logout macros and its players report the escape moved
  rather than closed, to pausing in a boss fight and taking "Respawn at
  Checkpoint" — [What is the future of Hardcore Logouts, pathofexile.com](https://www.pathofexile.com/forum/view-thread/3828741).
  There is no developer reply in that thread; it is player feedback and is
  recorded as such
- Hades autosaves between rooms and does **not** save during combat, so quitting
  mid-fight costs the room rather than saving the player

**Two numbers that are widely quoted for Path of Exile were NOT used**, because
the page carrying them is on Fandom and it refused to serve the page: a 6 second
delay before the server logs out a client whose connection was lost, and a 40
second timer at the start of a new area. Neither is cited above and nothing here
rests on them.

The partition rules are not from research. They are read directly out of
`docs/Cataclysm_GDD_v2.md`, section "Difficulty Options", and `docs/DECISIONS.md`,
the 2026-08-10 entry on offline play.
