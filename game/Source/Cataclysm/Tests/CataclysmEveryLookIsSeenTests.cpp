// Copyright Stephen Dubois. All Rights Reserved.

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmBasicAttack.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmSkillVisualRows.h"
#include "Items/CataclysmWeaponSlotsComponent.h"
#include "Tests/CataclysmWarLooksStage.h"

/**
 * NO LOOK STANDS IN THE TABLES WITHOUT EVER BEING ASKED FOR. Blood Pyre had a row for its splash that was written and read twice, and no use of
 * the skill ever asked for it (found 2026-12-24). So every skill with a look of its own, of all four Cataclysms, is used here in the ways a
 * player uses it, and whatever a row names must have been asked for by one of them.
 *
 * WHAT THESE USES CANNOT REACH STANDS IN `NotReachedHere` WITH THE REASON. An entry whose looks are all asked for after all is reported too, so
 * that the list cannot grow old. `tools/tests/test_every_look_is_seen.py` holds each entry to a test of its own that names it.
 */
namespace CataclysmEveryLookIsSeenTest
{
	using namespace CataclysmWarLooksStage;

	struct FNotReached
	{
		/** The end of the names it is for: a whole row's name, or what several end with. */
		const TCHAR* Row;
		EMoment Moment;
		const TCHAR* MomentsName;
		const TCHAR* Why;
	};

	const TCHAR* const Enchantment = TEXT("only a skill enchantment asks for it");
	const TCHAR* const Tree = TEXT("only a node of a class tree asks for it");
	const TCHAR* const AnyRow = TEXT("");

#define CATACLYSM_NOT_REACHED(Row, Moment, Why) FNotReached{Row, EMoment::Moment, TEXT(#Moment), Why}
	const FNotReached NotReachedHere[] = {
		// WHAT AN ENCHANTMENT ADDS, whatever skill has a look for it.
		CATACLYSM_NOT_REACHED(AnyRow, Crossed, Enchantment),
		CATACLYSM_NOT_REACHED(AnyRow, Step, Enchantment),
		CATACLYSM_NOT_REACHED(AnyRow, Fester, Enchantment),
		CATACLYSM_NOT_REACHED(AnyRow, Round, Enchantment),
		CATACLYSM_NOT_REACHED(AnyRow, Wave, Enchantment),
		CATACLYSM_NOT_REACHED(AnyRow, Back, Enchantment),
		CATACLYSM_NOT_REACHED(AnyRow, LeftBehind, Enchantment),
		CATACLYSM_NOT_REACHED(AnyRow, AtAPlace, Enchantment),
		CATACLYSM_NOT_REACHED(AnyRow, HeldOn, Enchantment),
		CATACLYSM_NOT_REACHED(AnyRow, Answers, Enchantment),
		// WHAT NEEDS MORE THAN ENEMIES ON AN EMPTY FLOOR.
		CATACLYSM_NOT_REACHED(AnyRow, OnHeavyArmour, TEXT("only an enemy in heavy armor shows it")),
		CATACLYSM_NOT_REACHED(AnyRow, AtTheWall, TEXT("only a wall in the way shows it")),
		CATACLYSM_NOT_REACHED(AnyRow, Blocked, TEXT("only a blocked blow shows it")),
		CATACLYSM_NOT_REACHED(AnyRow, Stuck, TEXT("only a shot that a raised wall stops shows it")),
		// ROWS OF ANY STRIKE, which belong to no skill.
		CATACLYSM_NOT_REACHED(TEXT("_AnyStrike"), HalfRound, Enchantment),
		CATACLYSM_NOT_REACHED(TEXT("_AnyStrike"), AllRound, Enchantment),
		CATACLYSM_NOT_REACHED(TEXT("_AnyStrike"), StruckAgain, Enchantment),
		CATACLYSM_NOT_REACHED(TEXT("_AnyStrike"), Phantom, Enchantment),
		CATACLYSM_NOT_REACHED(TEXT("_AnyStrike"), Blast, Enchantment),
		CATACLYSM_NOT_REACHED(TEXT("_AnyStrike"), FireLeaps, Enchantment),
		CATACLYSM_NOT_REACHED(TEXT("_AnyStrike"), Mad, TEXT("only madness asks for it")),
		// WHAT TRAPS AND GADGETS DO THAT CARRY MORE THAN A SKILL.
		CATACLYSM_NOT_REACHED(TEXT("_Device"), DeviceBursts, Tree),
		CATACLYSM_NOT_REACHED(TEXT("_Device"), DeviceHolds, Tree),
	};
#undef CATACLYSM_NOT_REACHED

	/** The last moment there is. A row with a later one is reported, so that this is moved with the list. */
	constexpr EMoment LastMoment = EMoment::ReachesOut;

	enum class EUse { OnEnemies, OnNobody, Kills, OutOfATrap, OutOfAGadget };

	struct FSceneOfUses
	{
		FSceneOfUses(const FString& Weapon, const FString& Type, const FVector& InAim, EUse Use) : Stage(*Weapon, *Type), Aim(InAim)
		{
			if (Use != EUse::OnNobody && Stage.System)
			{
				// ONE WHERE THE SKILL IS AIMED, one beside it, one farther on and one behind the user.
				for (const FVector& At : {Aim, Aim + FVector(0.6f * M, 1.6f * M, 0.0f), Aim + FVector(2.5f * M, 0.0f, 0.0f), FVector(-1.5f * M, 0.0f, 0.0f)})
				{
					ACataclysmEnemyCharacter* const One = Stage.EnemyAt(At);
					Enemies.Add(One);
					if (One && Use == EUse::Kills)
					{
						One->SetHealth(1.0f);
					}
				}
			}
		}

		/** What some skills ask for: enemies that burn and carry a curse, and a creature of the user's near the aim. */
		void Prepare(const UCataclysmSkillTemplate& Skill, bool bAlight)
		{
			for (ACataclysmEnemyCharacter* const One : Enemies)
			{
				if (One && (bAlight || Skill.Params.Requires.Contains(TEXT("Burning"))))
				{
					UCataclysmSkillEffects::ApplyBurn(Stage.Player, One, 100.0f, /*bScalesWithInstigator=*/true, /*bBurnIsDesigned=*/true);
					UCataclysmSkillEffects::ApplyNamedEffect(Stage.Player, One, UCataclysmSkillShapes::StatusTagFor(TEXT("Shred")), 20.0f, 20.0f, TEXT("Demonic"));
				}
			}
			ACataclysmMinion::Spawn(Stage.Player, Aim - FVector(0.0f, 1.2f * M, 0.0f), /*Lifetime=*/20.0f, /*bBurns=*/false);
		}

		/** Timers, whatever flies, and a user that a charge carries: the test world's clock moves no body. */
		void Run(float Seconds, const FCataclysmSkillShapeParams* Charge = nullptr)
		{
			constexpr float Step = 0.05f;
			const float Lasts = Charge && Charge->MovementMode == ECataclysmMovementMode::Charge ? Charge->Duration : 0.0f;
			for (float Gone = 0.0f; Gone < Seconds; Gone += Step)
			{
				if (Gone < Lasts)
				{
					Stage.Player->SetActorLocation(Stage.Player->GetActorLocation() + Aim.GetSafeNormal2D() * (Charge->RangeCm / Lasts * Step));
				}
				Stage.Wait(Step);
				Stage.Fly(Step);
			}
		}

		FStage Stage;
		FVector Aim;
		TArray<ACataclysmEnemyCharacter*> Enemies;
	};

	using FSeen = TSet<TPair<FName, EMoment>>;

	void Note(const FSceneOfUses& Scene, FSeen& Seen)
	{
		for (const FCataclysmSkillVisuals::FAsked& One : Scene.Stage.Answer.Asked)
		{
			Seen.Add({One.SkillRow, One.Moment});
		}
	}

	/** Out of a trap or a gadget, for a skill one may hold. */
	void UseFromADevice(const FString& Weapon, const FString& Type, FName Row, EUse Use, FSeen& Seen)
	{
		const FVector DeviceAt(0.0f, 6.0f * M, 0.0f);
		FSceneOfUses Scene(Weapon, Type, DeviceAt + FVector(1.2f * M, 0.0f, 0.0f), Use);
		UCataclysmWeaponSlotsComponent* const Slots = Scene.Stage.Player ? Scene.Stage.Player->FindComponentByClass<UCataclysmWeaponSlotsComponent>() : nullptr;
		if (!Slots || !Scene.Stage.System)
		{
			return;
		}
		Slots->SetDamageType(Type);
		Slots->EquipWeaponType(Weapon);
		const FCataclysmWeaponSkill* const Skill = Slots->GetAvailableSkills().FindByPredicate(
			[Row](const FCataclysmWeaponSkill& One) { return (One.RowName.IsNone() ? One.LooksName : One.RowName) == Row; });
		if (!Skill || !ACataclysmMinion::SkillGadgetMayCast(*Skill))
		{
			return;
		}
		const bool bTrap = Use == EUse::OutOfATrap;
		const ECataclysmAbilitySlot Slot = Skill->Slot;
		const bool bBuff = Skill->Shape == ECataclysmSkillShape::SelfBuff;
		// AND A TRAP DRAWS ENEMIES IN, and its shockwave arms a second one.
		Scene.Stage.Wears({{bTrap ? UCataclysmAbilitySystemComponent::SkillSlotIsATrapStat : UCataclysmAbilitySystemComponent::SkillSlotIsAGadgetStat, 1.0f},
						   {ACataclysmMinion::TrapPullRadiusStat, bTrap ? 4.0f : 0.0f}});
		ACataclysmMinion* const Device = bTrap ? ACataclysmMinion::PlaceSkillTrap(Scene.Stage.Player, Slot, DeviceAt)
											   : ACataclysmMinion::PlaceSkillGadget(Scene.Stage.Player, Slot, DeviceAt);
		if (Device && bTrap)
		{
			ACataclysmMinion::PlaceSkillTrap(Scene.Stage.Player, Slot, DeviceAt - FVector(3.0f * M, 0.0f, 0.0f));
			ACataclysmMinion::ArmSkillTrapsNear(Scene.Stage.Player, DeviceAt, 5.0f * M, /*bNearestOnly=*/false, Device);
			Device->TriggerSkillTrap(Scene.Enemies[0], /*bEvenForADeadPlayer=*/false, /*bEvenWhileItWaits=*/true);
		}
		else if (Device)
		{
			Device->CastPlayersSkillFromHere(/*bEvenForADeadPlayer=*/false, bBuff ? nullptr : Scene.Enemies[0]);
		}
		Scene.Run(1.5f);
		Note(Scene, Seen);
	}

	/** By the player: once, then a second press of the same key, then a blow each way for what waits for one. */
	bool UseByThePlayer(const FString& Weapon, const FString& Type, FName Row, EUse Use, FSeen& Seen)
	{
		const bool bBasic = Row.ToString().EndsWith(TEXT("_Basic"));
		FCataclysmWeaponSkill Known;
		const bool bKnown = bBasic || UCataclysmWeaponSkills::SkillOfRow(UCataclysmWeaponSkills::LoadGeneratedTable(), Row, Known);
		const bool bNear = bBasic || Known.Shape == ECataclysmSkillShape::Strike;
		FSceneOfUses Scene(Weapon, Type, FVector((bNear ? 1.3f : 5.0f) * M, 0.0f, 0.0f), Use);
		if (!bKnown || !Scene.Stage.System)
		{
			return false;
		}
		bool bUsed = false;
		if (bBasic)
		{
			// THREE IN TURN, because the swings alternate.
			for (int32 Swing = 0; Swing < 3; ++Swing)
			{
				bUsed |= UCataclysmBasicAttack::Swing(Scene.Stage.System, Scene.Enemies.IsEmpty() ? nullptr : Scene.Enemies[0]);
				Scene.Run(1.0f);
			}
			Note(Scene, Seen);
			return bUsed;
		}
		UCataclysmSkillTemplate* const Skill = Scene.Stage.Learn(*Row.ToString());
		if (!Skill)
		{
			return false;
		}
		Scene.Prepare(*Skill, Use == EUse::OnEnemies);
		bUsed = Scene.Stage.Uses(Skill, Scene.Aim);
		Scene.Run(Skill->Params.ChargeTime + 1.2f, &Skill->Params);
		Scene.Stage.Uses(Skill, Scene.Aim);
		Scene.Run(0.6f);
		if (UCataclysmSelfBuffSkill* const Buff = Cast<UCataclysmSelfBuffSkill>(Skill); Buff && !Scene.Enemies.IsEmpty() && IsValid(Scene.Enemies[0]))
		{
			Buff->NoteBlowLanded(Scene.Enemies[0], Scene.Enemies[0]->GetActorLocation(), /*bFromBehind=*/false, /*bCritical=*/false);
			UCataclysmSkillEffects::ApplyHit(Scene.Enemies[0], Scene.Stage.Player, 100.0f);
		}
		Scene.Run(1.0f);
		Note(Scene, Seen);
		return bUsed;
	}

	bool EveryLookOf(FAutomationTestBase& Test, const FString& Type)
	{
		// EVERY NAME A LOOK CAN STAND UNDER: the effects' table, and the skills, for those made of models only.
		TSet<FName> Rows;
		for (const FCataclysmSkillVisual& Visual : FCataclysmSkillVisuals::Table())
		{
			const FString Name(Visual.SkillRow);
			if (Name.StartsWith(Type + TEXT("_")))
			{
				Rows.Add(FName(*Name));
				Test.TestTrue(*(Name + TEXT(": its moment is one this test knows")), Visual.Moment <= LastMoment);
			}
		}
		for (const FCataclysmWeaponSkill& Skill : UCataclysmWeaponSkills::SkillsOfDamageType(UCataclysmWeaponSkills::LoadGeneratedTable(), Type))
		{
			Rows.Add(Skill.RowName);
		}

		TArray<TPair<FName, EMoment>> Due;
		FSeen Seen;
		int32 Used = 0;
		for (const FName Row : Rows)
		{
			const int32 Before = Due.Num();
			{
				FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
				for (int32 Moment = 0; Moment <= static_cast<int32>(LastMoment); ++Moment)
				{
					if (FCataclysmSkillVisuals::HasFor(Row, static_cast<EMoment>(Moment)))
					{
						Due.Add({Row, static_cast<EMoment>(Moment)});
					}
				}
			}
			TArray<FString> Parts;
			Row.ToString().ParseIntoArray(Parts, TEXT("_"));
			if (Due.Num() == Before || Parts.Num() < 3)
			{
				continue;
			}
			// AN AURA IS HELD WITH ANY WEAPON.
			const FString Named = FString::Join(MakeArrayView(Parts).Slice(1, Parts.Num() - 2), TEXT("_"));
			const FString Weapon = Named == TEXT("All") ? FString(TEXT("Fist")) : Named;
			bool bUsed = false;
			for (const EUse Use : {EUse::OnEnemies, EUse::OnNobody, EUse::Kills})
			{
				bUsed |= UseByThePlayer(Weapon, Type, Row, Use, Seen);
			}
			for (const EUse Use : {EUse::OutOfATrap, EUse::OutOfAGadget})
			{
				UseFromADevice(Weapon, Type, Row, Use, Seen);
			}
			Test.TestTrue(*FString::Printf(TEXT("%s: set-up: it is used"), *Row.ToString()), bUsed);
			++Used;
		}

		const auto IsFor = [](const FNotReached& Entry, const TPair<FName, EMoment>& Look)
		{
			return Entry.Moment == Look.Value && Look.Key.ToString().EndsWith(Entry.Row);
		};
		int32 Shown = 0;
		TArray<FString> Excused;
		for (const TPair<FName, EMoment>& Look : Due)
		{
			if (Seen.Contains(Look))
			{
				++Shown;
				continue;
			}
			if (const FNotReached* const Entry = MakeArrayView(NotReachedHere).FindByPredicate([&](const FNotReached& One) { return IsFor(One, Look); }))
			{
				Excused.Add(FString::Printf(TEXT("%s %s (%s)"), *Look.Key.ToString(), Entry->MomentsName, Entry->Why));
			}
			else
			{
				Test.AddError(FString::Printf(TEXT("%s HAS A LOOK THAT NO USE ASKED FOR: moment %d of ECataclysmVisualMoment, counted from 0"),
											  *Look.Key.ToString(), static_cast<int32>(Look.Value)));
			}
		}
		for (const FNotReached& Entry : NotReachedHere)
		{
			const TArray<TPair<FName, EMoment>> Its = Due.FilterByPredicate([&](const TPair<FName, EMoment>& Look) { return IsFor(Entry, Look); });
			const bool bAllSeen = !Its.IsEmpty() && !Its.ContainsByPredicate([&](const TPair<FName, EMoment>& Look) { return !Seen.Contains(Look); });
			Test.TestFalse(*FString::Printf(TEXT("the list of what is not reached names '%s' at moment %s (%s), and a use asked for each of them"), Entry.Row,
											Entry.MomentsName, Entry.Why), bAllSeen);
		}
		// NAMED, BECAUSE ONE WHOSE MOMENT ORDINARY USES ASK FOR AS WELL COULD STAND HERE UNSEEN. A reader decides which of them needs a use of its own.
		Test.AddInfo(FString::Printf(TEXT("%s, excused by the list alone, %d: %s"), *Type, Excused.Num(), *FString::Join(Excused, TEXT("; "))));
		Test.AddInfo(FString::Printf(TEXT("%s: %d skills used, %d looks, %d of them asked for."), *Type, Used, Due.Num(), Shown));
		return Test.TestTrue(TEXT("control: most of the looks were asked for"), Used >= 5 && Shown * 2 > Due.Num());
	}
}

// ONE TEST FOR EACH CATACLYSM, so that the editors of a whole run share them.
#define CATACLYSM_EVERY_LOOK_TEST(Class, Name, Type) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, Name, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool Class::RunTest(const FString&) { return CataclysmEveryLookIsSeenTest::EveryLookOf(*this, TEXT(Type)); }

CATACLYSM_EVERY_LOOK_TEST(FCataclysmEveryDemonicLookTest, "Cataclysm.EveryLookIsSeen.EveryLookOfTheDemonicSkillsIsAskedForByAUse", "Demonic")
CATACLYSM_EVERY_LOOK_TEST(FCataclysmEveryDeathLookTest, "Cataclysm.EveryLookIsSeen.EveryLookOfDeathsSkillsIsAskedForByAUse", "Death")
CATACLYSM_EVERY_LOOK_TEST(FCataclysmEveryVoidLookTest, "Cataclysm.EveryLookIsSeen.EveryLookOfTheVoidsSkillsIsAskedForByAUse", "Void")
CATACLYSM_EVERY_LOOK_TEST(FCataclysmEveryWarLookTest, "Cataclysm.EveryLookIsSeen.EveryLookOfWarsSkillsIsAskedForByAUse", "War")

#undef CATACLYSM_EVERY_LOOK_TEST

#endif // WITH_AUTOMATION_TESTS
