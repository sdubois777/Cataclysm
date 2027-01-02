"""Work hung on a hook no automation test can reach is actually called.

WHY THIS EXISTS. Three functions in this project are where work gets hung that
happens because something occurred rather than because a character acted:

  ACataclysmCharacterBase::RegenerationStep     time passed
  ACataclysmEnemyCharacter::HandleDeath         a creature died
  UCataclysmVitalAttributeSet::NotifyHealthChanged   health moved

Each job on them is a free function taking the character, so
`game/Source/Cataclysm/Tests/` can call one directly and check what it does.
None of those tests says anything about whether the hook calls it.

NEITHER HOOK CAN BE WATCHED BY AN AUTOMATION TEST, which is the reason this file
reads source text instead. `RegenerationStep` is driven by a timer, and a world
built by `UWorld::CreateWorld` is never ticked --
`ACataclysmCharacterBase::IsRegenerating`'s own comment says a test "can ask
whether the timer is running but can never watch it fire". `HandleDeath` needs a
possessed player pawn, a loot table and an enemy score before it reaches its last
few lines, so getting there costs far more scaffolding than the one line each job
occupies.

Deleting a call from either would therefore leave every test passing while the
feature did nothing in play. That is exactly what issue #1054 turned out to be:
twenty tests of the passive tree each performed by hand the step the game was
missing, so a spent passive point changed nothing and all twenty passed.

It has the second benefit every check in this directory has: continuous
integration compiles no C++, so nothing under `game/Source/Cataclysm/Tests/` runs
on a pull request and this does.

WHAT IS NOT CHECKED HERE. Whether each job does the right thing when it runs.
That is what the automation tests are for, and they are thorough about it. This
file checks one thing only: that the call is present, inside the hook, and not
commented out.
"""

from __future__ import annotations

import pathlib
import re

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
CHARACTER = REPO_ROOT / "game" / "Source" / "Cataclysm" / "Character"
ABILITY_SYSTEM = REPO_ROOT / "game" / "Source" / "Cataclysm" / "AbilitySystem"

#: Each hook, the file it lives in, and every job it is expected to run.
#:
#: THE CALL AS IT IS WRITTEN, not the function name alone, so a mention in a
#: comment cannot satisfy it. Each entry is matched against the hook's body with
#: comment lines stripped out first.
#:
#: `questions` NAMES WHAT THE HOOK ASKS RATHER THAN WHAT IT DOES, so that the
#: completeness check below can tell a job nobody listed from a lookup.
HOOKS = {
    "ACataclysmCharacterBase::RegenerationStep": {
        "file": CHARACTER / "CataclysmCharacterBase.cpp",
        "jobs": {
            "UCataclysmRegeneration::ApplyStep":
                "health, mana and energy shield coming back",
            "UCataclysmLeech::PayOutStep":
                "what leech owes the character being paid out",
            "UCataclysmRegeneration::PayDelayedHealsStep":
                "heals held back by 'Healing you receive arrives over 4 "
                "seconds instead of at once' being paid out, the new-code "
                "drawbacks' slice 4, 2026-12-18. Deleting it leaves every "
                "held-back heal unpaid: the row would stop healing",
            "UCataclysmHealthDebt::DrainIfDue":
                "a deferred health cost draining out of health, issue #1120",
            "UCataclysmHealthDebt::DrainWhileDebtExceedsHealth":
                "a character bleeding out while it owes more health than it "
                "has, issue #1120",
            "UCataclysmDelayedDamage::DrainStep":
                "the share of blows already taken that a worn row delayed "
                "draining out of health, ruled 2026-10-12 for '25%-50% of "
                "damage taken is dealt over 4-8 seconds'. Deleting it leaves "
                "the share taken off every blow and never taken from health: "
                "the row would be a plain reduction of damage taken",
            "ACataclysmMinion::GadgetStep":
                "what a summoner's rows make a gadget do because time "
                "passed, ruled 2026-10-13: the clock of the volley a gadget "
                "fires at every enemy within its reach is looked at here, "
                "the window in which a gadget takes no damage is renewed "
                "here, and the health a gadget loses each second is taken "
                "here. Deleting it leaves every gadget with those rows "
                "firing no volley, taking damage a second after it is "
                "placed and losing nothing, while each test of them, which "
                "calls the step directly, still passes",
            "UCataclysmFervour::GainPerSecondStep":
                "the Fervour that arrives from the passage of time",
            "UCataclysmFervour::DecayStep":
                "the Fervour a Ravager loses once it has been out of "
                "contact for three seconds, issue #1515",
            "UCataclysmFervour::KillDecayStep":
                "the Fervour a Soul Collector or a Shadow loses once the "
                "seconds after its last kill have run out (the Death trees' "
                "kill generator, 2026-11-24). Deleting it leaves the pool "
                "never draining between kills, while each test of the decay, "
                "which calls the step directly, still passes",
            "UCataclysmAreaStrikes::StandingStillDraws":
                "the enemies within 10 metres drawn to a player who stands "
                "still, the Singularity's Fixed Star (2026-12-22). Without "
                "the call nobody is drawn, while its test, which calls the "
                "step directly, still passes",
            "UCataclysmOrbit::Step":
                "who holds the Singularity's Orbit, and the caught shots that "
                "damage the first enemy within 3 metres (2026-12-22). Without "
                "the call no shot is ever caught",
            "UCataclysmFervour::MoveDecayStep":
                "the Fervour a Singularity loses once 4 seconds have passed "
                "since it last moved an enemy or hit a Boss (the Singularity's "
                "tree, 2026-12-21). Without the call its pool never empties by "
                "itself",
            "UCataclysmFervour::HungerStep":
                "the 2 Fervour a second hunger takes from a Maw in a dungeon "
                "(The Maw's tree, 2026-12-22). Without the call its pool "
                "never empties by itself, while its test, which calls the "
                "step directly, still passes",
            "UCataclysmBelly::Step":
                "the time of the meals in a Maw's belly, and the digesting of "
                "those whose time is over (The Maw's tree, step 2, "
                "2026-12-22). Without the call no meal is ever digested by "
                "itself",
            "UCataclysmBelly::ActStep":
                "what a Maw does by itself: All of It, Jaws of the Abyss and "
                "Drawn Breath (the same step). Without the call none of the "
                "three does anything",
            "UCataclysmMawPrey::Step":
                "what a Maw's skills have pulled, the mouths its area skills "
                "opened and its walking through enemies (The Maw's tree, step "
                "3, 2026-12-22). Without the call Long Tongue and Mouth in the "
                "Ground eat nobody and Lean opens no way",
            "FCataclysmSiphon::Step":
                "the Soul Collector's Siphon (the Death trees' slice C2, "
                "2026-11-25): who is in it, the cut to what each member deals "
                "and its slow, and once a second Drain's damage, Necrotic "
                "Siphon's chance, Life Siphon's health and Living Harvest's "
                "Fervour. Deleting it leaves the Siphon empty, so every node "
                "of its limb does nothing, while each test that calls the "
                "step directly still passes",
            "FCataclysmWadeIn::Step":
                "the damage a Ravager holding Wade In deals once a second to "
                "every enemy within 4 metres (the Ravager tree edit, "
                "2026-12-21). Deleting it leaves the option dealing nothing, "
                "while its test, which calls the step directly, still passes",
            "UCataclysmNova::Step":
                "the nova a character at very low health releases, issue #1050",
            "UCataclysmContagion::AuraStep":
                "the aura that puts a debuff on whatever stands near, #1057",
            "UCataclysmContagion::CopyEveryDebuff":
                "once a second, every debuff on a character put on each enemy "
                "near it, Doctrine Made Flesh, the owner's Masochist tree edit "
                "of 2026-12-21",
            "UCataclysmNova::EachSecond":
                "once a second, the novas of Communion of Pain, Doctrine of "
                "Pain and Wounds That Feed, the owner's Masochist tree edit "
                "of 2026-12-21",
            "UCataclysmSkillTemplate::RecountFervourHeld":
                "a running buff that counts the Fervour held counting it again, "
                "because Low Life's second count moves with health, the owner's "
                "Masochist tree edit of 2026-12-21",
            "UCataclysmDebuffs::HoldStep":
                "the debuffs on a character being held still rather than "
                "counting down, issue #1070",
            "UCataclysmDebuffs::HoldAppliedNearbyStep":
                "the Cripples and Weakens a character applied being held still "
                "on enemies near it, No Second Wind, issue #1515",
            "UCataclysmDebuffs::GroundDownStep":
                "the creatures near a character being slowed, Ground Down, "
                "issue #1515",
            "UCataclysmDebuffs::NowhereToRunStep":
                "the creatures near a character being held from moving away, "
                "Nowhere to Run, issue #1515",
            "UCataclysmDebuffs::ImmunityStep":
                "the debuffs a character already carried being removed once a "
                "worn row makes it immune to debuffs, ruled 2026-10-13 for "
                "'You are immune to debuffs but also cannot apply them'. "
                "Deleting it leaves what was carried when the row was put on "
                "to run out, or to stay for ever under Ceaseless Penance",
            "UCataclysmSecondSelf::Step":
                "A Second Self choosing the character's longest-held minion "
                "or thrall and giving it the character's maximum health and "
                "spell damage, issue #1515",
            "UCataclysmSharedBuffs::Step":
                "the allies near a character being given the More damage its "
                "running buffs grant it, and 'Nearby allies gain 10-20% more "
                "damage', and having it taken back when they leave or the buff "
                "ends, issue #1833 group E part 4a",
            "UCataclysmEnemyModifiers::AuraStep":
                "the burning aura a creature carrying the Hellfire Aura "
                "enemy modifier lays on whoever stands within six metres, "
                "and the resistance the Abyssal Aura one cuts, issue #742. "
                "The first job here that belongs to a creature rather than "
                "to a player's passive tree",
            "UCataclysmEnemyModifiers::PhaseStep":
                "the short teleport a creature carrying the Phasewalker "
                "enemy modifier makes every few seconds, issue #742",
            "UCataclysmEnemyModifiers::TimedStep":
                "the three Demonic enemy modifiers that act on a timer of "
                "their own -- Infernal Sacrifice eating an ally, Unholy "
                "Sigils laying a sigil, and Inferno Charge setting off, "
                "issue #742",
            "UCataclysmMovement::SampleStep":
                "comparing the character's position with the last sample, so "
                "it knows whether it is moving, how long it has stood still "
                "and how far it has walked. Deleting it leaves every one of "
                "those readings frozen at its starting value, which reads as "
                "a character that never moves: no passive node or floor rule "
                "asking about movement would ever fire, and the two dungeon "
                "modifiers that watch it would do nothing. Issue #41, "
                "slice 2",
            "UCataclysmGroundPound::Step":
                "Brute's Heart's ten-piece Ground Pound: its clock started, "
                "kept or forgotten, and the pound fired once ready and an "
                "enemy is within its radius, ruled 2026-10-17 (#5: it fires "
                "by itself). Deleting it leaves the rows worn and the pound "
                "never firing",
            "UCataclysmTauntAura::Step":
                "Brute's Heart's six-piece taunt aura: below the share of "
                "health a row states, every enemy within its radius taunted "
                "by the wearer once a beat, ruled 2026-10-18 (Q1-Q4). "
                "Deleting it leaves the rows worn and nobody ever taunted",
            "UCataclysmTimeLockRift::Step":
                "Chronomancer's Time-Lock's ten-piece temporal rift: its "
                "clock started, kept or forgotten, the rift placed once ready "
                "and an enemy is within its radius, and every enemy coming "
                "into it caught, ruled 2026-10-19 (K4, K5). Deleting it leaves "
                "the rows worn and no rift ever placed",
            "UCataclysmSkillEffects::DealAtOnceWhatWouldKill":
                "the rest of a damage over time dealt at once to an enemy it is "
                "enough to kill, Flagellant, the owner's Masochist tree edit of "
                "2026-12-21. Deleting it leaves the keystone doing nothing",
        },
        "questions": {
            "UCataclysmSkillEffects::IsDead",
            "UCataclysmTargeting::AbilitySystemOf",
            # Reads health either side of the regeneration step, for `OnHealthRegenerated` (a boss's Relentless line,
            # 2026-12-06). It reads a value and does no job.
            "UCataclysmVitalAttributeSet::GetHealthAttribute",
        },
    },
    "ACataclysmEnemyCharacter::HandleDeath": {
        "file": CHARACTER / "CataclysmEnemyCharacter.cpp",
        "jobs": {
            "UCataclysmSaveWriter::NoteTriggerIn":
                "recording that a creature died, for the save",
            "UCataclysmDropSpawner::SpawnDropsFor":
                "what the creature dropped",
            "UCataclysmDropSpawner::SpawnGoldFor":
                "the gold piles the creature dropped, after its items, issue #2742",
            "UCataclysmDropSpawner::SpawnTheTreesExtraDropsFor":
                "the empire upgrade tree's extra drops, after the gold: an Elite's one more "
                "item, any kill's one more material, a boss's Legendary or rarer item, "
                "issue #2741 slice 5b",
            "UCataclysmDropSpawner::SpawnGemsFor":
                "the gems the creature dropped, from a stream of their own, issue #46 slice G5",
            "UCataclysmDropSpawner::SpawnTheCataclysmBossesPieceFor":
                "the Cataclysm Boss's one piece of the next tier's best rarity, last, after the gems, "
                "and nothing for any other rung, issue #2853 (the owner's ruling of 2026-11-24)",
            "UCataclysmHealthDebt::ClearOnKill":
                "a kill clearing what the killer owes, issue #997",
            "UCataclysmStacks::NoteEnemyKilled":
                "the stack a kill may build, issue #1004",
            "UCataclysmPotions::NoteEnemyKilled":
                "a kill filling every potion slot by the creature's rarity, "
                "issue #806",
            "UCataclysmContagion::SpreadOnDeath":
                "this creature's debuffs passing to whatever stands by its "
                "body, issue #1060",
            "UCataclysmContagion::AnnounceAfflictedDeath":
                "whoever has a damage over time ailment on this creature hearing "
                "that it died, ruled 2026-10-07",
            "UCataclysmContagion::SpreadFromTheDying":
                "this creature's Disease passing to the two nearest enemies, "
                "and whatever a row adds to that, issue #919",
            "UCataclysmDebuffs::PassCrippleAndWeakenOnDeath":
                "a Cripple and a Weaken on this creature passing to the "
                "nearest enemy of whoever applied them, for the Ravager's "
                "Deeper Hurt, the Demonic tree rework of 2026-11-24",
            "UCataclysmEnemyModifiers::RallyAlliesOnDeath":
                "a creature carrying the Horde Leader enemy modifier buffing "
                "the rest of its pack as it dies, issue #742",
            "UCataclysmSkillTemplate::NoteKill":
                "telling the killer's running skills that it killed something, "
                "which is what feeds the Axe's Butcher's Heat, issue #37",
            "UCataclysmMadnessSpread::NoteDeath":
                "a mad enemy's death maddening the nearest (Contagious) and ending the madness of the other of the two "
                "that fight only each other (Folie a Deux), 2026-12-22",
            "UCataclysmEnemyModifiers::NoteDeathOfACarrier":
                "Death's Final Curse cursing the player, a creature Shadow Step hid "
                "being shown as it falls, and one Spectral Shift had out of existence "
                "coming back, 2026-11-24",
            "UCataclysmRisenImps::RiseOnDeath":
                "a creature dying carrying a curse a Ritualist laid rising as "
                "an imp for that Ritualist, issue #1479",
            "UCataclysmRisingCurse::RiseFromDying":
                "a creature dying under a rising curse -- Death Rattle's -- "
                "rising as the kind its row names for whoever laid it, issue "
                "#2885 (the Death draft's N5)",
            "UCataclysmNecromancerArmy::EnemyDied":
                "an enemy a Necromancer's army killed rising as a husk (Carrion "
                "Host, Harvest of the Host) or a weak skeleton (The Restless "
                "Dead) for it, the Death line's finishing slice B, 2026-11-26",
            "FCataclysmHitLog::CreatureDeathLine":
                "the log line saying the creature died, with its health and who "
                "struck it last, so a play session's log shows a death among the "
                "blows around it, issue #2874",
        },
        "questions": {
            "UCataclysmSkillEffects::MarkDead",
            # THE HEALTH AND ITS MAXIMUM, READ FOR THE DEATH LINE ABOVE. Issue #2874.
            "UCataclysmVitalAttributeSet::GetHealthAttribute",
            "UCataclysmVitalAttributeSet::GetMaxHealthAttribute",
            "UCataclysmDropSpawner::PlayerLootStats",
            # WHETHER THIS KILL DROPS GOLD: the character playing has a balance to put it in. Issue #2742.
            "UCataclysmDropSpawner::GoldDropsIn",
            "UCataclysmEnemyScore::ExperienceForAKill",
            "UCataclysmEnemyScore::FloorIn",
            # A QUESTION AND NOT A JOB, for the same reason `PlayerLootStats` beside
            # it is one: it answers what magic find the drop roll should use, given
            # what the player carries, whether this creature was a boss and what the
            # floor grants. The JOB is `SpawnDropsFor`, which is already listed.
            #
            # DELETING THIS CALL WOULD FAIL NO TEST, AND THAT IS NOT AN OVERSIGHT.
            # Judgment Zones' bonus reaches this handler through
            # `ACataclysmDungeonGameMode::JudgmentZonesMagicFindIn`, which finds the
            # floor with `UWorld::GetAuthGameMode` -- and a world built by
            # `UWorld::CreateWorld` has no authority game mode, so no automation test
            # can make it answer. `UCataclysmEnemyScore::FloorIn` above carries the
            # identical gap for the floor number. The arithmetic itself IS tested, by
            # `Cataclysm.DungeonModifierEffects.TheBonusIsAddedForABossKillAndNot`
            # `AnOrdinaryOne`, because it takes its inputs as arguments.
            "UCataclysmDungeonModifierEffects::JudgmentZonesMagicFindFor",
        },
    },
    # A BUTTON'S CLICK HANDLER IS THE SAME KIND OF HOOK. Issue #1064. It is bound
    # to the button by reflection and the automation command passes `-nullrhi`,
    # so no widget draws and no test can press one. `TouchNode` is public and is
    # covered by an automation test; this is what says the button reaches it.
    #
    # WHAT WAS WRONG BEFORE. This handler read `SpendInto(Node)`, so clicking a
    # capstone always tried to spend a point, which is refused until one of its
    # three options is taken. No capstone in any tree could be taken from the
    # screen at all.
    #
    # ITS BODY CALLS NO FREE FUNCTION, so `test_the_jobs_are_pinned` below finds
    # nothing to complain about and passes on an empty set. That is correct
    # rather than a hole: the check exists to catch a job nobody listed, and a
    # one-line handler has no room for one.
    "UCataclysmPassiveTreeWidget::HandleNodeClicked": {
        "file": (REPO_ROOT / "game" / "Source" / "Cataclysm" / "Interface"
                 / "CataclysmPassiveTreeWidget.cpp"),
        "jobs": {
            "TouchNode(Node)":
                "the decision between spending a point and offering a "
                "capstone's three options, issue #1064",
        },
        "questions": set(),
    },
    # THE TREE LIST'S CLICK, AND THE EMPIRE TREE'S BRANCH LIST'S, ARE THE SAME KIND OF HOOK. Since 2026-12-02 each
    # list holds Confirm, Cancel and Back beside a capstone's options -- the owner: "yes, show the chosen option and
    # confirm" -- and every press goes to a public `PressListEntry`, which automation tests drive. This says the
    # buttons reach it. `TGuardValue` is not a `UCataclysm` call, so the pinned-jobs check has nothing else to find.
    "UCataclysmPassiveTreeWidget::HandleTreeClicked": {
        "file": (REPO_ROOT / "game" / "Source" / "Cataclysm" / "Interface"
                 / "CataclysmPassiveTreeWidget.cpp"),
        "jobs": {
            "PressListEntry(Tree)":
                "a tree shown, a capstone's option asked about before it is taken, Confirm, Cancel and Back",
        },
        "questions": set(),
    },
    # THE RESPEC BUTTONS OF THE CLASS TREE SCREEN AND THE CHARACTER SHEET, 2026-12-21: `Cataclysm.Respec.` drives
    # `PressRespec` on both, and these say the buttons reach it.
    "UCataclysmPassiveTreeWidget::HandleRespecClicked": {
        "file": (REPO_ROOT / "game" / "Source" / "Cataclysm" / "Interface"
                 / "CataclysmPassiveTreeWidget.cpp"),
        "jobs": {
            "PressRespec()":
                "the Respec button's two presses, 2026-12-21",
        },
        "questions": set(),
    },
    "UCataclysmCharacterSheetWidget::HandleRespecClicked": {
        "file": (REPO_ROOT / "game" / "Source" / "Cataclysm" / "Interface"
                 / "CataclysmCharacterSheetWidget.cpp"),
        "jobs": {
            "PressRespec()":
                "the Respec button's two presses, 2026-12-21",
        },
        "questions": set(),
    },
    "UCataclysmEmpireTreeWidget::HandleBranchClicked": {
        "file": (REPO_ROOT / "game" / "Source" / "Cataclysm" / "Interface"
                 / "CataclysmEmpireTreeWidget.cpp"),
        "jobs": {
            "PressListEntry(Value)":
                "a view shown, a capstone's option chosen, a purchase confirmed or cancelled, and Back",
        },
        "questions": set(),
    },
    # A FOURTH HOOK, AND IT IS AN ATTRIBUTE SET'S NOTIFICATION. Issue #1070. It
    # fires on every write to health, which is what a health THRESHOLD BEING
    # CROSSED needs, and two capstone options now hang off it: one watches half
    # health and one watches a fifth of it.
    #
    # A HEADLESS TEST CAN DRIVE IT SINCE ISSUE #1072, AND THIS ENTRY IS STILL
    # WORTH KEEPING. The paragraph that stood here said no test could reach it,
    # because both calls were inside `PostGameplayEffectExecute` and getting
    # there meant building and applying a real gameplay effect spec. The hook
    # below now also runs it on any direct write, so the crossing tests do reach
    # it. What those tests cannot see is one of the jobs being deleted while the
    # others still run, which is what this entry and the next one check.
    "UCataclysmVitalAttributeSet::NotifyHealthChanged": {
        "file": ABILITY_SYSTEM / "CataclysmVitalAttributeSet.cpp",
        "jobs": {
            "UCataclysmHealthDebt::NoteHealthLevelMoved":
                "every rule on a line of health being told that health moved",
        },
        "questions": set(),
    },
    # WHAT THE HOOK ABOVE CALLS, since 2026-12-21: what a character owes can
    # carry it over a line of health as well (the Masochist's Deficit), so the
    # rules on such a line are told by one function that both writes call.
    "UCataclysmHealthDebt::NoteHealthLevelMoved": {
        "file": ABILITY_SYSTEM / "CataclysmHealthDebt.cpp",
        "jobs": {
            "UCataclysmDamageConversion::NoteHealthChanged":
                "the drop below half health that turns damage into Bleeding, "
                "issue #985",
            "UCataclysmLowHealthRelief::NoteHealthChanged":
                "the drop to low health that clears a debt and grants "
                "Fervour, issue #1069",
            "NoteHealthForCrossing()":
                "the worn rows on a fall below a share of maximum health, "
                "issue #1833",
        },
        "questions": set(),
    },
    # A FIFTH HOOK, AND IT IS WHAT MAKES THE FOURTH TRUE. Issues #971 and #1072.
    # The engine calls this for every write to an attribute's base value, which
    # is where `ApplyModToAttribute` and `SetNumericAttributeBase` both end up.
    # Until it existed, a health cost and a debt falling due wrote health without
    # telling anything: the character crossed every threshold in silence, and
    # reaching zero did not kill it. The project owner played that on 2026-08-31
    # and reported standing at zero health with every skill refused.
    #
    # ITS TWO JOBS ARE MEMBER CALLS AND NOT FREE FUNCTIONS, unlike every other
    # entry in this file, so they are written with their brackets the way
    # `HandleNodeClicked`'s job above is. `test_the_jobs_are_pinned` finds
    # nothing for the same reason -- it looks for `UCataclysm...::` calls -- and
    # passing on an empty set is correct rather than a hole.
    #
    # WHY THIS IS NOT COVERED BY THE AUTOMATION TESTS ALONE. Deleting either
    # call fails several of them, which is the guard proof recorded in the pull
    # request. Continuous integration compiles no C++, so nothing under
    # `game/Source/Cataclysm/Tests/` runs on a pull request and this does.
    "UCataclysmVitalAttributeSet::PostAttributeBaseChange": {
        "file": ABILITY_SYSTEM / "CataclysmVitalAttributeSet.cpp",
        "jobs": {
            "NotifyIfHealthReachedZero()":
                "a character brought to zero health by anything other than a "
                "blow dying, issue #971",
            "NotifyHealthChanged()":
                "a health threshold crossed by anything other than a blow "
                "being noticed at all, issue #1072",
        },
        "questions": set(),
    },
    # TWO HOOKS IN THE CREATURE BRAIN, AND THEY ARE WHERE A CREATURE'S ABILITY
    # BEGINS. Issue #41, slice 4. No creature ability goes through the skill
    # template's `CommitAndBegin`, which is where a player's skill is announced,
    # so the brain announces it straight after each of its two
    # `UseEnemyAbility` calls: one after a wind-up and one with none. Getting a
    # creature's brain to choose and use an ability in an automation test takes
    # a whole fight's scaffolding, so this reads the two calls instead.
    #
    # THEY ANSWER `bool` AND `ECataclysmBrainAction`, not `void` like every hook
    # above, which is what the `returns` key is for.
    "ACataclysmEnemyController::ContinueWindUp": {
        "file": CHARACTER / "CataclysmEnemyController.cpp",
        "returns": "bool",
        "jobs": {
            "UCataclysmCombatEvents::NoteCreatureAbility":
                "announcing a creature's telegraphed ability as a skill "
                "used, which the movement state reads to know when a "
                "creature last attacked, issue #41",
            "UCataclysmMadness::NoteAttackConnects":
                "a creature's attack striking the creature itself when its stacks of madness ask for it, whether or not "
                "the attack hit anybody (Broken Mind of the Avatar of Madness), 2026-12-22",
        },
        "questions": set(),
    },
    "ACataclysmEnemyController::UseAbilitiesOn": {
        "file": CHARACTER / "CataclysmEnemyController.cpp",
        "returns": "ECataclysmBrainAction",
        "jobs": {
            "UCataclysmCombatEvents::NoteCreatureAbility":
                "announcing a creature's ability with no wind-up as a "
                "skill used, issue #41",
            "UCataclysmCombatEvents::NoteCreatureBeginsAttack":
                "announcing a creature beginning an attack, wound up or not, "
                "which its voice begins with, issue #2817",
            "UCataclysmEnemyModifiers::RevealForShadowStep":
                "a creature carrying Death's Shadow Step being seen as its "
                "ability with no wind-up begins, 2026-11-24",
            "UCataclysmMadness::NoteAttackConnects":
                "a creature's attack striking the creature itself when its stacks of madness ask for it, whether or not "
                "the attack hit anybody (Broken Mind of the Avatar of Madness), 2026-12-22",
        },
        "questions": {
            "UCataclysmCommand::AttackIntervalScaleFor",
        },
    },
    # EVERY WIND-UP'S BEGINNING, the brain's own and one a rule orders. Out of `UseAbilitiesOn` since 2026-12-23.
    "ACataclysmEnemyController::BeginTheWindUp": {
        "file": CHARACTER / "CataclysmEnemyController.cpp",
        "jobs": {
            "UCataclysmCombatEvents::NoteCreatureBeginsAttack":
                "announcing a creature beginning a wound-up attack, which "
                "its voice begins with, issue #2817",
            "UCataclysmCombatEvents::NoteWarning":
                "announcing a wound-up attack that marked nothing on the "
                "ground, which plays the cast sound, issue #2817",
            "UCataclysmEnemyModifiers::RevealForShadowStep":
                "a creature carrying Death's Shadow Step being seen as its "
                "wind-up begins, 2026-11-24",
            "UCataclysmMinionThreat::NoteAttackBegun":
                "the minion threat table hearing an attack begun at the "
                "player or one of its minions as its wind-up starts, 2026-12-09",
        },
        "questions": {
            "UCataclysmCombatEvents::In",
        },
    },
    # A CREATURE'S OWN FRAME, WHICH NO AUTOMATION TEST TICKS. Issue #783. The
    # Brute's, the Imp's and the Abyssal Warden's ordinary blow waits for its
    # swing to connect and is landed from here. Their tests move the world
    # clock and call `LandPendingBasicAttack` by hand, because a world built by
    # `UWorld::CreateWorld` is never ticked -- so deleting this call would leave
    # every one of them passing while those three creatures dealt no ordinary
    # damage at all in play.
    #
    # ITS JOB IS A MEMBER CALL, written with its brackets the way
    # `PostAttributeBaseChange`'s are, so `test_the_jobs_are_pinned` finds no
    # `UCataclysm...::` call to complain about and passes on an empty set.
    "ACataclysmEnemyCharacter::Tick": {
        "file": CHARACTER / "CataclysmEnemyCharacter.cpp",
        "jobs": {
            "LandPendingBasicAttack()":
                "an ordinary blow that waited for its swing being dealt when "
                "the swing connects, or dropped when the creature lost its "
                "attack, issue #783",
            # Issue #2808: a wind-up lands on the frame it is due, not on the
            # next quarter-second thinking pass. The tests call it by hand.
            "LandWindUpIfDue()":
                "a wound-up ability landing at its own length, on the frame it "
                "is due, issue #2808",
        },
        "questions": set(),
    },
    # THE PLAYER CONTROLLER'S FRAME, WHICH NO AUTOMATION TEST HAS. Issue #1515,
    # Shoulder Through. The tests run with no player controller, so they drive
    # `UCataclysmShoulderThrough::Step` directly with the direction this hook
    # would pass, and deleting the call here would leave every one of them
    # passing while walking into an enemy did nothing.
    "ACataclysmPlayerController::PostProcessInput": {
        "file": (REPO_ROOT / "game" / "Source" / "Cataclysm" / "Player"
                 / "CataclysmPlayerController.cpp"),
        "jobs": {
            "UCataclysmShoulderThrough::Step":
                "Shoulder Through: walking into an enemy pushes it aside and "
                "strikes it, issue #1515",
            "UCataclysmNeverLetsGo::Step":
                "Never Lets Go: walking away from an enemy that carries the "
                "player's Cripple drags it along, 2026-12-22",
            # A member call, written with its brackets.
            "StepUltimateCooldown()":
                "Thronged: the Ultimate's cooldown held still on every frame, so "
                "the skill bar's tenths do not move to and fro, 2026-12-22",
            # Issue #2805: what the player can see of the floor, for the map Tab
            # shows. A member call, written with its brackets.
            "RefreshFloorMapSeen()":
                "the floor map's record of what the player has seen, issue #2805",
            # On a paused frame, where the engine does not run `PlayerTick` below.
            "ApplyThePause()":
                "the engine's pause set to what the pause rule wants while the "
                "game is paused, so a dungeon runs again once a screen's own "
                "Close button has taken the screen away, 2026-12-21",
        },
        "questions": {
            "UCataclysmMovementSkill::AdvanceDirectionFor",
            # Whose Ultimate's cooldown the job above holds still.
            "UCataclysmTargeting::AbilitySystemOf",
            # Whether the player is feared, and which way it walks them: the
            # JOB is the engine's AddMovementInput beside them. Fear, 2026-09-25.
            "UCataclysmFear::FleeDirectionFor",
            "UCataclysmFear::IsFeared",
            # Whether the player is dead, which decides that this frame's skill
            # presses are cleared rather than acted on, as a stunned player's are.
            # Issue #3216; `Cataclysm.DeadPlayer.ADeadPlayersSkillPressStartsNothing`
            # calls this frame by hand.
            "UCataclysmSkillEffects::IsDead",
        },
    },
    # THE PLAYER CONTROLLER'S WHOLE FRAME, WHICH THE ENGINE RUNS ONLY FOR A
    # CONTROLLER WITH A LOCAL PLAYER, and only while the game runs. Issue #3204:
    # a menu screen open in a dungeon pauses the game, and every frame sets the
    # engine's pause to what the rule wants. This call is the one that pauses;
    # a paused frame's, in `PostProcessInput` above, is the one that lets the
    # game run again.
    "ACataclysmPlayerController::PlayerTick": {
        "file": (REPO_ROOT / "game" / "Source" / "Cataclysm" / "Player"
                 / "CataclysmPlayerController.cpp"),
        # A member call, written with its brackets.
        "jobs": {
            "ApplyThePause()":
                "the engine's pause set to what the pause rule wants, every "
                "frame, issue #3204",
            "UseWhatUsesItselfWhenReady(AutomaticUseIsAllowed(":
                "the movement skill and the ultimate pressed for the player "
                "whenever they are ready and the character holds the drawback "
                "that asks it (D1-4, D2-1, the new-code drawbacks' slice 3, "
                "2026-12-18); its automation tests call it directly, so only "
                "this entry fails when the frame stops calling it",
        },
        # Whether the automatic use above is allowed this frame: a dead
        # character uses nothing by itself.
        "questions": {"UCataclysmSkillEffects::IsDead"},
    },
    # THE HEADS-UP DISPLAY'S FRAME, WHICH NEVER RUNS UNDER -nullrhi. Issue #2805.
    # The floor map's tests hold the statics it draws from; deleting this call
    # would leave every one of them passing while Tab drew nothing.
    "ACataclysmHUD::DrawHUD": {
        "file": (REPO_ROOT / "game" / "Source" / "Cataclysm" / "Interface"
                 / "CataclysmHUD.cpp"),
        "jobs": {
            "DrawFloorMap()":
                "the map of the current floor Tab shows, issue #2805",
            "DrawLightArrow()":
                "the arrow at the screen's edge toward the nearest light while voidlings cling to the player, step 5b "
                "of the Void plan (2026-12-21)",
            "UCataclysmHudScale::For":
                "the display's scale every size and word is drawn at, the heads-up display scaling's second slice "
                "(2026-12-17): deleted, every frame would be drawn at the scale left by the one before it",
        },
        # Whether each other part of the display is switched on. Each part's
        # own tests own its drawing; this entry is the floor map's.
        "questions": {
            "UCataclysmBossBar::Enabled",
            "UCataclysmCombatOverlay::OverheadBarsEnabled",
            "UCataclysmCombatOverlay::PlayerVitalsEnabled",
            "UCataclysmCombatOverlay::RarityNamesEnabled",
            "UCataclysmCreaturePanel::CreaturePanelEnabled",
            "UCataclysmEmpireStatusBar::Enabled",
            "UCataclysmOffScreenArrow::Enabled",
            "UCataclysmPotions::Enabled",
            "UCataclysmSkillBar::Enabled",
        },
    },
    # THE FLOOR MAP'S OWN DRAWING, WHICH NEVER RUNS UNDER -nullrhi EITHER. Issue #3031. The floor map's tests hold
    # `DropsToMark` and the statics it reads; deleting the call would leave every one of them passing while Tab marked
    # no Legendary drop.
    "ACataclysmHUD::DrawFloorMap": {
        "file": (REPO_ROOT / "game" / "Source" / "Cataclysm" / "Interface"
                 / "CataclysmHUD.cpp"),
        "jobs": {
            "UCataclysmFloorMap::DropsToMark":
                "the drops of Legendary rarity and above the map marks, issue #3031",
            "UCataclysmFloorMap::StairsToMark":
                "the stairs the map draws, after five minutes or once seen, outlined while sealed (the owner, "
                "2026-12-16)",
            "UCataclysmFloorMap::ObjectivesToMark":
                "what still holds the stairs, marked with an X, and the direction arrow (the owner, 2026-12-16)",
            "UCataclysmFloorMap::ProcessionToMark":
                "Funereal Procession's coffin, which the map shows from the moment the floor begins, issue #3025",
            "UCataclysmFloorMap::SupplyWagonToMark":
                "Supply Lines' wagon, which the player must come back to wherever they are, 2026-12-23",
            "UCataclysmFloorMap::MarkedPreyToMark":
                "the one enemy the empire tree's Marked Prey marks, 2027-01-01",
            "UCataclysmFloorMap::TheRestToMark":
                "the floor's last enemies once 80% are dead, the empire tree's Clean Sweep, 2027-01-01",
        },
        # The colours the map is drawn in, from their hex.
        "questions": {
            "UCataclysmCombatOverlay::ColourFromHex",
        },
    },
    # THE ARROW TO THE NEAREST LIGHT, WHICH NEVER RUNS UNDER -nullrhi EITHER. Step 5b of the Void plan, 2026-12-21.
    # `Cataclysm.Voidling.AnArrowPointsAtTheNearestLightWhileOneClings` holds which light it is; deleting either call
    # would leave it passing while a player whom voidlings cling to was shown no way.
    "ACataclysmHUD::DrawLightArrow": {
        "file": (REPO_ROOT / "game" / "Source" / "Cataclysm" / "Interface"
                 / "CataclysmHUD.cpp"),
        "jobs": {
            "UCataclysmOffScreenArrow::LightToPointAt":
                "which light it points at, and whether it points at any",
            "DrawEdgeArrowTo(":
                "the arrow itself, the one the headstones' are drawn with",
        },
        # The colour the light itself is drawn in.
        "questions": {
            "UCataclysmElementVisuals::ColoursFor",
        },
    },
}


def body_of(path: pathlib.Path, signature: str, returns: str = "void") -> str:
    """The body of one function, with every line comment removed.

    COMMENTS ARE STRIPPED BECAUSE THESE FUNCTIONS ARE MOSTLY COMMENT. Each job
    carries a paragraph saying why it belongs on the hook rather than on a timer
    of its own, and those paragraphs name the neighbouring jobs. A plain search
    would find `UCataclysmNova::Step` in the paragraph that explains the aura and
    pass with the call itself deleted.

    `returns` DEFAULTS TO `void` BECAUSE EVERY HOOK ABOVE IS ONE. The death-log
    check below reads `DrainWhileDebtExceedsHealth`, which answers `float`, and
    without this it reported the function as missing rather than as the wrong
    shape -- which reads like the function was renamed.
    """
    if not path.is_file():
        pytest.skip(f"{path.name} is not present")

    text = path.read_text(encoding="utf-8")

    # THE OPENING BRACKET AND NOT AN EMPTY PAIR, because a hook may take an
    # argument. `HandleNodeClicked` takes the node that was clicked, and
    # searching for "()" found nothing and reported the function as missing.
    opening = text.find(f"{returns} {signature}(")
    assert opening != -1, (
        f"{path.name} no longer defines {signature}. If it was renamed, rename "
        "it here; if the hook is gone, every job listed for it needs a new home "
        "and this check needs rewriting.")

    brace = text.find("{", opening)
    assert brace != -1, f"{signature} has no body"

    depth = 0
    end = brace
    for index in range(brace, len(text)):
        if text[index] == "{":
            depth += 1
        elif text[index] == "}":
            depth -= 1
            if depth == 0:
                end = index
                break
    else:  # pragma: no cover - only reachable on an unbalanced file
        pytest.fail(f"{signature}'s body is never closed")

    # Line comments only. There are no block comments in either function, and a
    # naive block-comment strip would be more machinery than this needs.
    return "\n".join(re.sub(r"//.*$", "", line)
                     for line in text[brace:end].splitlines())


#: (hook, call, description) for every job, flattened so each is its own test.
EVERY_JOB = [
    (hook, call, what)
    for hook, spec in sorted(HOOKS.items())
    for call, what in sorted(spec["jobs"].items())
]


@pytest.mark.parametrize("hook,call,what_it_does", EVERY_JOB)
def test_the_hook_runs_this_job(hook: str, call: str, what_it_does: str) -> None:
    body = body_of(HOOKS[hook]["file"], hook, HOOKS[hook].get("returns", "void"))
    assert call in body, (
        f"{hook} does not call {call}, which is {what_it_does}. Nothing else "
        f"calls it, so the feature does nothing in play. Every automation test "
        f"for it calls it directly and would still pass.")


@pytest.mark.parametrize("hook", sorted(HOOKS))
def test_the_jobs_are_pinned(hook: str) -> None:
    """Each hook runs the jobs this file knows about and no others.

    A JOB ADDED WITHOUT AN ENTRY HERE IS THE CASE THIS CATCHES. The whole point
    of the file is that a deleted call fails a test; a job nobody listed gets no
    such protection, and the person adding the next one should be told to add it
    here rather than finding out later.
    """
    spec = HOOKS[hook]
    body = body_of(spec["file"], hook, spec.get("returns", "void"))

    called = {name.rstrip("( \t")
              for name in re.findall(r"\bUCataclysm\w+::\w+\s*\(", body)}

    unexpected = called - set(spec["jobs"]) - spec["questions"]
    assert not unexpected, (
        f"{hook} calls something this file does not know about: "
        f"{sorted(unexpected)}. Add it to `jobs` with a plain description of "
        "what it does, so that deleting the call fails a test, or to "
        "`questions` if it only decides whether a job should run.")


# ---------------------------------------------------------------------------
# A log line is the same kind of thing as a hook's job
# ---------------------------------------------------------------------------

#: (file, return type, function, the wording, the state it must name, why)
#:
#: THE THIRD ENTRY IS NOT A DEATH AND BELONGS HERE ANYWAY. Issue #1112. It is
#: the same failure one step earlier: a number the running game works out, that
#: no test can watch, and whose absence is silent. The project owner reported
#: losing about 2,500 health to one key press and nothing could say which skill
#: ran or what it charged. A health cost is what kills before the death is.
DEATHS_THAT_MUST_BE_LOGGED = [
    (CHARACTER / "CataclysmPlayerCharacter.cpp", "void",
     "ACataclysmPlayerCharacter::HandleDeath",
     "died at",
     "owing",
     "a player dying, with the health it had and the health it owed"),
    (ABILITY_SYSTEM / "CataclysmHealthDebt.cpp", "float",
     "UCataclysmHealthDebt::DrainWhileDebtExceedsHealth",
     "bled out",
     "owed",
     "a character killed by owing more health than it had"),
    (ABILITY_SYSTEM / "CataclysmSkillTemplate.cpp", "void",
     "UCataclysmSkillTemplate::TakeHealthCost",
     "cost %.1f health",
     "deferred",
     "what a skill charged in health, and how much of it was put off"),
]


@pytest.mark.parametrize("path,returns,signature,phrase,detail,what_it_says",
                         DEATHS_THAT_MUST_BE_LOGGED,
                         ids=[entry[2] for entry in DEATHS_THAT_MUST_BE_LOGGED])
def test_a_death_is_written_to_the_log_at_a_level_play_shows(
        path: pathlib.Path, returns: str, signature: str, phrase: str,
        detail: str, what_it_says: str) -> None:
    """A death says so in the log, and at a level a play session records.

    WHY THIS IS IN THIS FILE. It is the same failure the rest of the file
    guards, one step further out: work that only the running game does, that no
    automation test can watch, and whose absence is silent. A test cannot read
    the log, so nothing else would notice this being deleted or quietly dropped
    back to `Verbose`.

    WHAT WENT WRONG. Issue #1101. On 2026-08-31 the project owner asked what had
    killed their character and the play session log could not say: nothing
    recorded a player death at all, and the message saying a debt had killed
    somebody was at `Verbose`, which is dropped. `LogCataclysm` is declared
    `Log, All` in `game/Source/Cataclysm/Cataclysm.h` and no configuration file
    raises it, so `Verbose` reaches nobody who is playing.
    """
    body = body_of(path, signature, returns)

    # `Log` OR `Display`: both reach a play session's log. The player's death
    # line moved to `Display` with issue #2749 (B1), ruled 2026-11-18, so it
    # stands among the hit log's lines, which are at that level.
    assert ("UE_LOG(LogCataclysm, Log," in body
            or "UE_LOG(LogCataclysm, Display," in body), (
        f"{signature} does not log at `Log` or `Display` level. It has to say"
        f" {what_it_says}, and `Verbose` is dropped in a play session, so"
        " anything below `Log` means the next person asking why they died reads"
        " the save file, the passive tree data and the class stat line instead."
        " Issue #1101.")

    assert phrase in body, (
        f"{signature} no longer says \"{phrase}\". That wording is what somebody"
        f" greps a play session log for.")

    assert detail in body, (
        f"{signature} logs a death without saying \"{detail}\", so the line"
        " names the event and not the state that caused it. Health owed is the"
        " number that kills a character holding The Reckoning, and with that"
        " keystone the health bar reads full the whole way down. Issues #1098"
        " and #1100.")
