// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAllResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "AbilitySystemComponent.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameplayEffect.h"
#include "HAL/IConsoleManager.h"
#include "Items/CataclysmWeaponSlotsComponent.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * The volley of a gadget that casts one of its player's skills. Ruled 2026-12-21 by the coordinating session, for the
 * timed volley ("Gadgets fire at all enemies within range simultaneously every 5-8 seconds") and for Phalanx Stance's
 * (WAR-SPR-P-1) alike:
 *
 *  1. Such a gadget casts its skill at full damage at every enemy within the skill's reach, one cast for each enemy that no
 *     earlier cast of the same volley has already damaged; its own casting clock is not moved.
 *  2. An enemy takes damage from only one cast of a volley, the first whose blow lands on it: the shots of the others fly
 *     on through it, their blasts and curses leave it out, and where patches of ground from several casts overlap it takes
 *     the damage of one patch.
 *
 * Until then its volley dealt nothing, because a skill gadget's own blow is nought. The group `Cataclysm.GadgetVolley.` is
 * the volley of a gadget with a blow of its own, and is older.
 *
 * THE RIG IS THAT OF `Cataclysm.SkillGadget.`, shortened: a possessed player character holding one weapon, given a weapon
 * damage of 100 by hand, and every stat granted by hand. NOTHING HERE WAITS ON A TICK: the world's clock is moved by hand,
 * and a gadget's step, a trap's step, a shot's flight and a patch's sweep are each called directly. Critical strikes are
 * off in every test world (`CataclysmTestWorld`), so two blows of one skill are the same figure.
 */
namespace CataclysmSkillGadgetVolleyTest
{
	/** Centimetres in a metre. */
	constexpr float M = 100.0f;

	/** A world for one test, destroyed when the test ends. */
	struct FVolleyTestWorld
	{
		FVolleyTestWorld() : World(CataclysmTestWorld::MakeWorldThatHasBegunPlay()) {}
		~FVolleyTestWorld()
		{
			if (World)
			{
				World->DestroyWorld(false);
			}
		}
		UWorld* World = nullptr;
	};

	/** A creature of the monsters' side with 50,000 health and no armour, evasion, block or resistance. It deals nothing. */
	ACataclysmEnemyCharacter* VolleyTestEnemy(UWorld* World, float XMetres, float YMetres)
	{
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(
			FVector(XMetres * M, YMetres * M, 0.0f), FRotator::ZeroRotator);
		UAbilitySystemComponent* Its = Made ? Made->GetAbilitySystemComponent() : nullptr;
		if (!Its)
		{
			return nullptr;
		}
		Made->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
		Made->SetHealth(100000.0f);
		Made->SetArmour(0.0f);
		Made->SetAttackDamage(0.0f);
		Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetArmorAttribute(), 0.0f);
		Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
		Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 0.0f);
		Its->SetNumericAttributeBase(UCataclysmAllResistanceAttributeSet::GetAllResistanceAttribute(), 0.0f);
		Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 50000.0f);
		return Made;
	}

	float VolleyTestHealthOf(const AActor* Who)
	{
		const UAbilitySystemComponent* Its = UCataclysmTargeting::AbilitySystemOf(Who);
		return Its ? Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) : -1.0f;
	}

	/** What each of some enemies has lost since this was made or last asked. */
	struct FVolleyTestLosses
	{
		explicit FVolleyTestLosses(const TArray<ACataclysmEnemyCharacter*>& InWho) : Who(InWho)
		{
			for (const ACataclysmEnemyCharacter* Each : Who)
			{
				Held.Add(VolleyTestHealthOf(Each));
			}
		}

		/** The loss of each since the last time, in their order; what they hold now is what the next is read against. */
		TArray<float> Since()
		{
			TArray<float> Lost;
			for (int32 Index = 0; Index < Who.Num(); ++Index)
			{
				const float Now = VolleyTestHealthOf(Who[Index]);
				Lost.Add(Held[Index] - Now);
				Held[Index] = Now;
			}
			return Lost;
		}

		TArray<ACataclysmEnemyCharacter*> Who;
		TArray<float> Held;
	};

	/** One flat row a test's player holds, requiring one tag. */
	struct FVolleyTestRow
	{
		const TCHAR* Stat = nullptr;
		float Value = 0.0f;
		const TCHAR* RequiredTag = nullptr;
	};

	/** The slot's flag: a flat 1 on `skill_slot_is_a_gadget` requiring the slot's tag. */
	FVolleyTestRow VolleyTestConverts(const TCHAR* SlotTag)
	{
		return FVolleyTestRow{UCataclysmAbilitySystemComponent::SkillSlotIsAGadgetStat, 1.0f, SlotTag};
	}

	/** A possessed player character 60 m to the side holding one weapon, its ability system and its weapon slots. */
	struct FVolleyTestRig
	{
		FVolleyTestRig(UWorld* World, const TCHAR* DamageType, const TCHAR* WeaponType,
					   const FVector& Where = FVector(0.0f, -60.0f * M, 0.0f))
		{
			ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
			APlayerController* Controller = World->SpawnActor<APlayerController>();
			Player = World->SpawnActor<ACataclysmPlayerCharacter>(Where, FRotator::ZeroRotator);
			if (!State || !Controller || !Player)
			{
				return;
			}
			Controller->SetPlayerState(State);
			Controller->Possess(Player);
			System = State->GetCataclysmAbilitySystemComponent();
			Slots = Player->FindComponentByClass<UCataclysmWeaponSlotsComponent>();
			if (!System || !Slots)
			{
				return;
			}
			Slots->SetDamageType(DamageType);
			Slots->EquipWeaponType(WeaponType);
			GiveFigures();
		}

		/**
		 * The figures these tests are read against. BY HAND, so a refresh of the player's gear writes others over them, worked
		 * out from the weapon it starts with.
		 */
		void GiveFigures() const
		{
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 10000.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 10000.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
			// ROOM FOR WHAT A TRAP RESERVES.
			System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 100.0f);
			System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 100.0f);
			System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
		}

		/** Whether everything was made and the weapon's skill in `Slot` is the one named. Reports why not. */
		bool Holds(FAutomationTestBase& Test, ECataclysmAbilitySlot Slot, const TCHAR* SkillName) const
		{
			const FCataclysmWeaponSkill* Held = Player && System && Slots
				? Slots->GetAvailableSkills().FindByPredicate(
					  [Slot](const FCataclysmWeaponSkill& Skill) { return Skill.Slot == Slot; })
				: nullptr;
			return Test.TestEqual(TEXT("set-up: the skill the weapon holds for the slot"), Held ? Held->Name : FString(),
								  FString(SkillName));
		}

		/** One row as the modifier it is: flat, an enchantment's, requiring its tag when it has one. */
		static FCataclysmStatModifier ModifierOf(const FVolleyTestRow& Each)
		{
			FCataclysmStatModifier Row;
			Row.Bucket = ECataclysmStatBucket::Flat;
			Row.Source = ECataclysmModifierSource::Enchantment;
			Row.Value = Each.Value;
			if (Each.RequiredTag)
			{
				Row.RequiredTags.AddTag(
					FGameplayTag::RequestGameplayTag(FName(Each.RequiredTag), /*ErrorIfNotFound=*/false));
			}
			return Row;
		}

		/** REPLACES THE WHOLE STAT LINE with these rows. For a player that uses no skill itself: see the next. */
		void Wears(const TArray<FVolleyTestRow>& Rows) const
		{
			TMap<FName, FCataclysmStatInputs> Stats;
			for (const FVolleyTestRow& Each : Rows)
			{
				FCataclysmStatInputs& Line = Stats.FindOrAdd(FName(Each.Stat));
				Line.Base = 0.0f;
				Line.Modifiers.Add(ModifierOf(Each));
			}
			System->SetStatInputs(MoveTemp(Stats));
		}

		/**
		 * The same rows AS LINES THE GEAR REFRESH GATHERS (`AddSkillBuffStatLine`), for a player that uses a skill whose row
		 * grants something, as `Cataclysm.ThrownSmoke.`'s are. Laying a grant writes the whole stat line again from what that
		 * refresh gathers (`UCataclysmEquipmentComponent::RefreshAttributes`), and a row given by `Wears` is gone: Phalanx
		 * Stance's grant did that before the stance asked for its own row, in the run of 2026-12-21 at 7e13487c2. In play the
		 * rows are enchantments on worn gear, which the refresh gathers too. IT WRITES THE PLAYER'S FIGURES AS WELL, so they
		 * are given again here, and by the test once the skill has been used.
		 */
		void WearsThroughARefresh(const TArray<FVolleyTestRow>& Rows) const
		{
			for (const FVolleyTestRow& Each : Rows)
			{
				System->AddSkillBuffStatLine(FName(Each.Stat), ModifierOf(Each));
			}
			GiveFigures();
		}

		ACataclysmPlayerCharacter* Player = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
		UCataclysmWeaponSlotsComponent* Slots = nullptr;
	};

	/** A skill gadget for this rig's `Slot`, or null with the reason reported. */
	ACataclysmMinion* VolleyTestPlace(FAutomationTestBase& Test, const FVolleyTestRig& Rig, ECataclysmAbilitySlot Slot,
									  float XMetres = 0.0f, float YMetres = 0.0f)
	{
		ACataclysmMinion* Made =
			ACataclysmMinion::PlaceSkillGadget(Rig.Player, Slot, FVector(XMetres * M, YMetres * M, 0.0f));
		Test.TestNotNull(TEXT("set-up: a skill gadget (DT_MinionTypes needs its SkillGadget row)"), Made);
		return Made;
	}

	/** Move the world's clock forward by hand. No timer fires and nobody thinks. */
	void VolleyTestPass(UWorld* World, float Seconds)
	{
		World->TimeSeconds += Seconds;
	}

	/**
	 * Fly each shot in the air to its end, one after another, in the order they were fired or in the opposite one. How many
	 * there were. A use's number is one above the last one's, so it says which was fired first.
	 */
	int32 VolleyTestLandTheShots(UWorld* World, bool bTheLastFiredFirst = false)
	{
		TArray<ACataclysmProjectile*> Flying;
		for (TActorIterator<ACataclysmProjectile> It(World); It; ++It)
		{
			if (IsValid(*It) && !It->bFinished)
			{
				Flying.Add(*It);
			}
		}
		Flying.Sort([bTheLastFiredFirst](const ACataclysmProjectile& A, const ACataclysmProjectile& B)
		{
			return bTheLastFiredFirst ? A.UseNumberItCarries() > B.UseNumberItCarries()
									  : A.UseNumberItCarries() < B.UseNumberItCarries();
		});
		for (ACataclysmProjectile* Shot : Flying)
		{
			for (int32 Step = 0; Step < 200 && IsValid(Shot) && Shot->Step(0.05f); ++Step)
			{
			}
		}
		return Flying.Num();
	}

	/** How many gameplay effects are laid on `Who` while this is alive. */
	struct FVolleyTestEffectsLaid
	{
		explicit FVolleyTestEffectsLaid(const AActor* Who) : Its(UCataclysmTargeting::AbilitySystemOf(Who))
		{
			if (Its)
			{
				Handle = Its->OnGameplayEffectAppliedDelegateToSelf.AddLambda(
					[this](UAbilitySystemComponent*, const FGameplayEffectSpec&, FActiveGameplayEffectHandle) { ++Count; });
			}
		}
		~FVolleyTestEffectsLaid()
		{
			if (Its)
			{
				Its->OnGameplayEffectAppliedDelegateToSelf.Remove(Handle);
			}
		}
		FVolleyTestEffectsLaid(const FVolleyTestEffectsLaid&) = delete;
		FVolleyTestEffectsLaid& operator=(const FVolleyTestEffectsLaid&) = delete;

		UAbilitySystemComponent* Its = nullptr;
		int32 Count = 0;
		FDelegateHandle Handle;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillGadgetVolleyStrikeTest,
	"Cataclysm.SkillGadgetVolley.AStrikeIsCastAtEveryEnemyInItsReachAndStrikesEachOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A Heavy gadget of Searing Lash, a cone of 5 m and 45 degrees. Three enemies stand in one cone ahead of it, at 3, 3.7 and
 * 4.1 m; one 4.5 m behind it; and one 7 m to its side, beyond the lash and within the 15 m of the gadget's own type.
 *
 * AN ORDINARY CAST FIRST, which strikes the three ahead: its blow is what every later one is read against. Then the volley
 * casts twice, at the nearest and at the one behind, and each of the four takes one blow. Cast at each enemy and leaving
 * nobody out, it would strike each of the three ahead three times.
 */
bool FCataclysmSkillGadgetVolleyStrikeTest::RunTest(const FString&)
{
	using namespace CataclysmSkillGadgetVolleyTest;

	FVolleyTestWorld Scope;
	if (!TestNotNull(TEXT("a world"), Scope.World))
	{
		return false;
	}
	UWorld* World = Scope.World;
	FVolleyTestRig Rig(World, TEXT("Demonic"), TEXT("Whip"));
	if (!Rig.Holds(*this, ECataclysmAbilitySlot::Heavy, TEXT("Searing Lash")))
	{
		return false;
	}
	Rig.Wears({VolleyTestConverts(TEXT("Slot.Heavy"))});
	ACataclysmMinion* Gadget = VolleyTestPlace(*this, Rig, ECataclysmAbilitySlot::Heavy);
	const TArray<ACataclysmEnemyCharacter*> Enemies = {
		VolleyTestEnemy(World, 3.0f, 0.0f), VolleyTestEnemy(World, 3.6f, 1.0f), VolleyTestEnemy(World, 4.0f, -1.0f),
		VolleyTestEnemy(World, -4.5f, 0.0f), VolleyTestEnemy(World, 0.0f, 7.0f)};
	if (!Gadget || !TestFalse(TEXT("set-up: five enemies"), Enemies.Contains(nullptr)))
	{
		return false;
	}
	FVolleyTestLosses Losses(Enemies);

	TestTrue(TEXT("set-up: the gadget makes an ordinary cast"), Gadget->CastPlayersSkillFromHere());
	const TArray<float> Ordinary = Losses.Since();
	const float OneBlow = Ordinary[0];
	AddInfo(FString::Printf(TEXT("VOLLEY strike: one blow %.2f"), OneBlow));
	if (!TestTrue(TEXT("control: an ordinary cast strikes the nearest"), OneBlow > 0.0f)
		|| !TestEqual(TEXT("control: and the second in its cone"), Ordinary[1], OneBlow, 0.01f)
		|| !TestEqual(TEXT("control: and the third"), Ordinary[2], OneBlow, 0.01f)
		|| !TestEqual(TEXT("control: and nobody behind"), Ordinary[3], 0.0f, 0.01f))
	{
		return false;
	}

	TestEqual(TEXT("A VOLLEY IS FIRED AT THOSE WITHIN THE SKILL'S REACH, not within the gadget type's"),
			  Gadget->VolleyTargets().Num(), 4);
	TestEqual(TEXT("IT CASTS TWICE: at the nearest and at the one behind, the other two being struck already"),
			  Gadget->FireVolley(), 2);
	TestEqual(TEXT("each cast counted as a cast of the gadget's"), Gadget->SkillGadgetCastsMade, 3);
	TArray<float> Volley = Losses.Since();
	for (int32 Index = 0; Index < 4; ++Index)
	{
		TestEqual(*FString::Printf(TEXT("EACH ENEMY IN REACH TAKES ONE BLOW, AT FULL DAMAGE: enemy %d"), Index),
				  Volley[Index], OneBlow, 0.01f);
	}
	TestEqual(TEXT("and the one beyond the lash takes nothing"), Volley[4], 0.0f, 0.01f);

	// THE RECORD IS ONE VOLLEY'S: the next strikes everybody again, and an ordinary cast is held to nothing.
	TestEqual(TEXT("a second volley casts twice again"), Gadget->FireVolley(), 2);
	Volley = Losses.Since();
	for (int32 Index = 0; Index < 4; ++Index)
	{
		TestEqual(*FString::Printf(TEXT("and strikes each once more: enemy %d"), Index), Volley[Index], OneBlow, 0.01f);
	}
	TestTrue(TEXT("an ordinary cast after it"), Gadget->CastPlayersSkillFromHere());
	const TArray<float> After = Losses.Since();
	TestEqual(TEXT("strikes the three ahead as before"), After[0] + After[1] + After[2], OneBlow * 3.0f, 0.03f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillGadgetVolleyShotTest,
	"Cataclysm.SkillGadgetVolley.AShotFliesOnThroughAnEnemyAnotherCastOfItsVolleyStruck",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A Heavy gadget of Malefice, a bolt that stops in the first enemy it meets, with one enemy at 4 m and one at 8 m on one
 * line. An ordinary cast's bolt strikes the near one and not the far one. The volley fires one bolt at each, both along
 * that line. LANE 0 flies the first bolt to its end and then the second; LANE 1 the second and then the first, so the bolt
 * aimed at the near enemy finds it struck by the other. Either way each enemy takes one bolt's blow, after the casts that
 * fired them have ended.
 */
bool FCataclysmSkillGadgetVolleyShotTest::RunTest(const FString&)
{
	using namespace CataclysmSkillGadgetVolleyTest;

	for (int32 Lane = 0; Lane < 2; ++Lane)
	{
		FVolleyTestWorld Scope;
		if (!TestNotNull(TEXT("a world"), Scope.World))
		{
			return false;
		}
		UWorld* World = Scope.World;
		FVolleyTestRig Rig(World, TEXT("Demonic"), TEXT("Wand"));
		if (!Rig.Holds(*this, ECataclysmAbilitySlot::Heavy, TEXT("Malefice")))
		{
			return false;
		}
		Rig.Wears({VolleyTestConverts(TEXT("Slot.Heavy"))});
		ACataclysmMinion* Gadget = VolleyTestPlace(*this, Rig, ECataclysmAbilitySlot::Heavy);
		const TArray<ACataclysmEnemyCharacter*> Enemies = {
			VolleyTestEnemy(World, 4.0f, 0.0f), VolleyTestEnemy(World, 8.0f, 0.0f)};
		if (!Gadget || !TestFalse(TEXT("set-up: two enemies"), Enemies.Contains(nullptr)))
		{
			return false;
		}
		FVolleyTestLosses Losses(Enemies);

		TestTrue(TEXT("set-up: the gadget makes an ordinary cast"), Gadget->CastPlayersSkillFromHere());
		TestEqual(TEXT("set-up: which fires one bolt"), VolleyTestLandTheShots(World), 1);
		const TArray<float> Ordinary = Losses.Since();
		const float OneBlow = Ordinary[0];
		AddInfo(FString::Printf(TEXT("VOLLEY shot lane %d: one blow %.2f"), Lane, OneBlow));
		if (!TestTrue(TEXT("control: the bolt strikes the near enemy"), OneBlow > 0.0f)
			|| !TestEqual(TEXT("control: and stops in it"), Ordinary[1], 0.0f, 0.01f))
		{
			return false;
		}

		TestEqual(TEXT("the volley casts at each"), Gadget->FireVolley(), 2);
		TestEqual(TEXT("which puts two bolts in the air"), VolleyTestLandTheShots(World, /*bTheLastFiredFirst=*/Lane == 1),
				  2);
		const TArray<float> Volley = Losses.Since();
		TestEqual(TEXT("THE NEAR ENEMY TAKES ONE BOLT"), Volley[0], OneBlow, 0.01f);
		TestEqual(TEXT("AND THE OTHER FLIES ON THROUGH IT INTO THE FAR ONE"), Volley[1], OneBlow, 0.01f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillGadgetVolleyCurseTest,
	"Cataclysm.SkillGadgetVolley.ACurseIsLaidOnceOnEachEnemyHoweverManyOneCastTakes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A Support gadget of Hex of Cinders, which deals no damage, for a player whose hex takes two enemies. Two stand side by
 * side at 4 and 5.5 m, one 8 m behind and one 9 m ahead, all within the hex's 12. The volley's first cast takes the pair, so
 * none is made for the second of them; its other cast, at the one behind, leaves the pair out and takes the one 9 m ahead
 * with it: two casts, and all four are hexed. Were the pair not left out, that cast would take the nearest of them, 12 m from
 * the one behind and not 17, and a third cast would be made for the last. SO THE CASTS ARE COUNTED: a hex laid again on an
 * enemy that carries it adds no effect, and a count of effects cannot tell.
 */
bool FCataclysmSkillGadgetVolleyCurseTest::RunTest(const FString&)
{
	using namespace CataclysmSkillGadgetVolleyTest;

	FVolleyTestWorld Scope;
	if (!TestNotNull(TEXT("a world"), Scope.World))
	{
		return false;
	}
	UWorld* World = Scope.World;
	FVolleyTestRig Rig(World, TEXT("Demonic"), TEXT("Wand"));
	if (!Rig.Holds(*this, ECataclysmAbilitySlot::Support, TEXT("Hex of Cinders")))
	{
		return false;
	}
	Rig.Wears({VolleyTestConverts(TEXT("Slot.Support")), {TEXT("shape_max_targets"), 1.0f, TEXT("Slot.Support")}});
	ACataclysmMinion* Gadget = VolleyTestPlace(*this, Rig, ECataclysmAbilitySlot::Support);
	ACataclysmEnemyCharacter* First = VolleyTestEnemy(World, 4.0f, 0.0f);
	ACataclysmEnemyCharacter* Second = VolleyTestEnemy(World, 5.5f, 0.0f);
	ACataclysmEnemyCharacter* Behind = VolleyTestEnemy(World, -8.0f, 0.0f);
	ACataclysmEnemyCharacter* Last = VolleyTestEnemy(World, 9.0f, 0.0f);
	if (!Gadget || !TestTrue(TEXT("set-up: four enemies"), First && Second && Behind && Last))
	{
		return false;
	}
	const FVolleyTestEffectsLaid OnFirst(First);
	const FVolleyTestEffectsLaid OnSecond(Second);
	const FVolleyTestEffectsLaid OnBehind(Behind);
	const FVolleyTestEffectsLaid OnLast(Last);

	TestEqual(TEXT("THE VOLLEY CASTS TWICE FOR FOUR ENEMIES, no cast taking one the other took"), Gadget->FireVolley(), 2);
	AddInfo(FString::Printf(TEXT("VOLLEY curse: effects laid %d, %d, %d, %d"), OnFirst.Count, OnSecond.Count,
							OnBehind.Count, OnLast.Count));
	TestTrue(TEXT("the one behind is hexed"), OnBehind.Count > 0);
	TestEqual(TEXT("and as it is, the first"), OnFirst.Count, OnBehind.Count);
	TestEqual(TEXT("the second"), OnSecond.Count, OnBehind.Count);
	TestEqual(TEXT("and the last"), OnLast.Count, OnBehind.Count);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillGadgetVolleyGroundTest,
	"Cataclysm.SkillGadgetVolley.AnEnemyInThePatchesOfTwoCastsIsBurntByOneAtATime",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A Heavy gadget of Molten Cleave, a cone of 4 m and 120 degrees that leaves a line of burning slag 2 m ahead, 3 m wide and
 * 6.9 m long. One enemy stands 1.6 m ahead along X and one 3 m along Y, so the two casts leave lines that cross, and one
 * stands at 2 m along each, on both lines. LANE 0, THE VOLLEY: swept at one moment, the two patches damage the one on both
 * lines once between them, as much as the one who stands on one line only. LANE 1, CONTROL, two ordinary casts at the same
 * two enemies: it takes both patches' damage.
 */
bool FCataclysmSkillGadgetVolleyGroundTest::RunTest(const FString&)
{
	using namespace CataclysmSkillGadgetVolleyTest;

	for (int32 Lane = 0; Lane < 2; ++Lane)
	{
		const bool bVolley = Lane == 0;
		FVolleyTestWorld Scope;
		if (!TestNotNull(TEXT("a world"), Scope.World))
		{
			return false;
		}
		UWorld* World = Scope.World;
		FVolleyTestRig Rig(World, TEXT("Demonic"), TEXT("Greataxe"));
		if (!Rig.Holds(*this, ECataclysmAbilitySlot::Heavy, TEXT("Molten Cleave")))
		{
			return false;
		}
		Rig.Wears({VolleyTestConverts(TEXT("Slot.Heavy"))});
		ACataclysmMinion* Gadget = VolleyTestPlace(*this, Rig, ECataclysmAbilitySlot::Heavy);
		ACataclysmEnemyCharacter* AlongX = VolleyTestEnemy(World, 1.6f, 0.0f);
		ACataclysmEnemyCharacter* AlongY = VolleyTestEnemy(World, 0.0f, 3.0f);
		ACataclysmEnemyCharacter* OnBoth = VolleyTestEnemy(World, 2.0f, 2.0f);
		if (!Gadget || !TestTrue(TEXT("set-up: three enemies"), AlongX && AlongY && OnBoth))
		{
			return false;
		}
		if (bVolley)
		{
			TestEqual(TEXT("the volley casts at the one along X, which strikes the one between, and at the one along Y"),
					  Gadget->FireVolley(), 2);
		}
		else
		{
			TestTrue(TEXT("control: an ordinary cast at the one along X"),
					 Gadget->CastPlayersSkillFromHere(/*bEvenForADeadPlayer=*/false, AlongX));
			TestTrue(TEXT("control: and one at the one along Y"),
					 Gadget->CastPlayersSkillFromHere(/*bEvenForADeadPlayer=*/false, AlongY));
		}
		TArray<ACataclysmGroundZone*> Patches;
		for (TActorIterator<ACataclysmGroundZone> It(World); It; ++It)
		{
			if (IsValid(*It))
			{
				Patches.Add(*It);
			}
		}
		if (!TestEqual(TEXT("set-up: two patches of slag, neither merged into the other"), Patches.Num(), 2))
		{
			return false;
		}

		VolleyTestPass(World, 2.0f);
		FVolleyTestLosses Losses({OnBoth, AlongY});
		Patches[0]->Sweep();
		Patches[1]->Sweep();
		TArray<float> Lost = Losses.Since();
		AddInfo(FString::Printf(TEXT("VOLLEY ground lane %d: on both %.2f, on one %.2f"), Lane, Lost[0], Lost[1]));
		if (!TestTrue(TEXT("set-up: a patch burns the one who stands on it alone"), Lost[1] > 0.0f))
		{
			return false;
		}
		TestEqual(bVolley ? TEXT("THE ONE ON BOTH TAKES ONE PATCH'S DAMAGE") : TEXT("control: it takes both patches'"), Lost[0],
				  bVolley ? Lost[1] : Lost[1] * 2.0f, 0.01f);

		// ONE AFTER THE OTHER, YES: a second later they burn it again, once between them.
		VolleyTestPass(World, 1.0f);
		Patches[1]->Sweep();
		Patches[0]->Sweep();
		Lost = Losses.Since();
		TestEqual(bVolley ? TEXT("and once again a second later") : TEXT("control: and both again a second later"), Lost[0],
				  bVolley ? Lost[1] : Lost[1] * 2.0f, 0.01f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillGadgetVolleyPhalanxTest,
	"Cataclysm.SkillGadgetVolley.PhalanxStanceHasASkillGadgetCastAsThePressEndsAndEachTrapStrikesAnotherEnemy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A player with a War spear, whose Heavy skill, Impaler, is a gadget 5 m away. Two enemies stand 1.3 and 1.4 m from it on
 * opposite sides, further apart than the 2 m of Impaler's spikes. LANE 0, with Phalanx Stance's row: the press of Phalanx
 * Stance has the gadget cast Impaler at each, once the stance has begun, because nothing can be cast inside another
 * skill's activation; that is two traps at the gadget's feet. Armed, the first goes off for the nearer enemy, and the second
 * leaves that one alone and goes off for the other: one blow each. Left to itself it would strike the nearer again. LANE 1,
 * CONTROL, no row: the press has the gadget cast nothing.
 */
bool FCataclysmSkillGadgetVolleyPhalanxTest::RunTest(const FString&)
{
	using namespace CataclysmSkillGadgetVolleyTest;

	for (int32 Lane = 0; Lane < 2; ++Lane)
	{
		const bool bRow = Lane == 0;
		FVolleyTestWorld Scope;
		if (!TestNotNull(TEXT("a world"), Scope.World))
		{
			return false;
		}
		UWorld* World = Scope.World;
		FVolleyTestRig Rig(World, TEXT("War"), TEXT("Spear"), FVector(0.0f, -5.0f * M, 0.0f));
		if (!Rig.Holds(*this, ECataclysmAbilitySlot::Heavy, TEXT("Impaler"))
			|| !Rig.Holds(*this, ECataclysmAbilitySlot::Support, TEXT("Phalanx Stance")))
		{
			return false;
		}
		TArray<FVolleyTestRow> Rows = {VolleyTestConverts(TEXT("Slot.Heavy"))};
		if (bRow)
		{
			Rows.Add({UCataclysmSelfBuffSkill::BuffGadgetsVolleyMetresStat, 10.0f, TEXT("Slot.Support")});
		}
		// THE PLAYER USES THE STANCE ITSELF, AND ITS ROW GRANTS LESS MELEE DAMAGE TAKEN.
		Rig.WearsThroughARefresh(Rows);
		ACataclysmMinion* Gadget = VolleyTestPlace(*this, Rig, ECataclysmAbilitySlot::Heavy);
		ACataclysmEnemyCharacter* Nearer = VolleyTestEnemy(World, 1.3f, 0.0f);
		ACataclysmEnemyCharacter* Other = VolleyTestEnemy(World, -1.4f, 0.0f);
		if (!Gadget || !TestTrue(TEXT("set-up: two enemies"), Nearer && Other)
			|| !TestEqual(TEXT("set-up: both within Impaler's reach of the gadget"), Gadget->VolleyTargets().Num(), 2))
		{
			return false;
		}
		const FGameplayTag Key = CataclysmAbilitySlots::Tag(ECataclysmAbilitySlot::Support);
		Rig.System->AbilityInputTagPressed(Key);
		Rig.System->ProcessAbilityInput();
		Rig.System->AbilityInputTagReleased(Key);
		Rig.System->ProcessAbilityInput();
		TestTrue(TEXT("set-up: the press starts Phalanx Stance's cooldown"),
				 Rig.System->HasMatchingGameplayTag(UCataclysmSkillSlots::CooldownTag(ECataclysmAbilitySlot::Support)));
		// A ROW THE REFRESH DOES NOT GATHER IS GONE BY NOW, and this says so by name.
		TestEqual(TEXT("set-up: the stance's row outlasts what the stance grants"),
				  Rig.System->StatForSkill(
					  FName(UCataclysmSelfBuffSkill::BuffGadgetsVolleyMetresStat),
					  FGameplayTagContainer(FGameplayTag::RequestGameplayTag(FName(TEXT("Slot.Support")), false)), 0.0f),
				  bRow ? 10.0f : 0.0f, 0.01f);
		Rig.GiveFigures();

		const TArray<ACataclysmMinion*> Traps = ACataclysmMinion::SkillTrapsOf(Rig.Player);
		AddInfo(FString::Printf(TEXT("VOLLEY Phalanx lane %d: volleys %d, casts %d, traps %d, waiting %d"), Lane,
								Gadget->VolleysFired, Gadget->SkillGadgetCastsMade, Traps.Num(),
								Rig.System->GadgetVolleysWaiting.Num()));
		TestEqual(bRow ? TEXT("ONE PRESS, ONE VOLLEY") : TEXT("control: no row, no volley"), Gadget->VolleysFired,
				  bRow ? 1 : 0);
		TestEqual(bRow ? TEXT("THE GADGET CASTS IMPALER AT EACH ENEMY IN ITS REACH, once the stance has begun")
					   : TEXT("control: and no cast"),
				  Gadget->SkillGadgetCastsMade, bRow ? 2 : 0);
		TestEqual(TEXT("nothing is left waiting"), Rig.System->GadgetVolleysWaiting.Num(), 0);
		if (!TestEqual(bRow ? TEXT("which lays two traps") : TEXT("control: and no trap"), Traps.Num(), bRow ? 2 : 0))
		{
			return false;
		}
		if (!bRow)
		{
			continue;
		}

		FVolleyTestLosses Losses({Nearer, Other});
		VolleyTestPass(World, 2.0f);
		TestTrue(TEXT("armed, the first trap goes off"), Traps[0]->StepSkillTrap());
		TArray<float> Lost = Losses.Since();
		const float OneBlow = Lost[0];
		TestTrue(TEXT("for the nearer enemy"), OneBlow > 0.0f);
		TestEqual(TEXT("and does not reach the other"), Lost[1], 0.0f, 0.01f);
		TestTrue(TEXT("AND THE SECOND GOES OFF"), Traps[1]->StepSkillTrap());
		Lost = Losses.Since();
		TestEqual(TEXT("LEAVING THE NEARER ALONE, struck by the first already"), Lost[0], 0.0f, 0.01f);
		TestEqual(TEXT("AND STRIKING THE OTHER, WITH THE SAME BLOW"), Lost[1], OneBlow, 0.01f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillGadgetVolleyScattershotTest,
	"Cataclysm.SkillGadgetVolley.ScattershotsSecondTrapBelongsToTheCastThatPlacedTheFirst",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Impaler's gadget and the two enemies of the test above, for a player who holds the Saboteur's Scattershot, its roll held at
 * nought: each cast of the volley places its trap and a second one beside it. ALL FOUR SHARE THE VOLLEY'S RECORD, the two of
 * one cast under that cast's number. So once the first cast's trap has struck the nearer enemy, the second one of the OTHER
 * cast leaves that enemy alone and strikes the other. Until 2026-12-22 a second trap was in no volley and struck the nearer
 * again. THE CONTROL: the two traps of an ordinary cast are in none.
 */
bool FCataclysmSkillGadgetVolleyScattershotTest::RunTest(const FString&)
{
	using namespace CataclysmSkillGadgetVolleyTest;

	FVolleyTestWorld Scope;
	IConsoleVariable* const Roll = IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.ScattershotRoll"));
	if (!TestNotNull(TEXT("a world"), Scope.World) || !TestNotNull(TEXT("set-up: Scattershot's roll can be held"), Roll))
	{
		return false;
	}
	Roll->Set(0.0f, ECVF_SetByConsole);
	ON_SCOPE_EXIT
	{
		Roll->Set(-1.0f, ECVF_SetByConsole);
	};
	UWorld* World = Scope.World;
	FVolleyTestRig Rig(World, TEXT("War"), TEXT("Spear"));
	if (!Rig.Holds(*this, ECataclysmAbilitySlot::Heavy, TEXT("Impaler")))
	{
		return false;
	}
	Rig.Wears({VolleyTestConverts(TEXT("Slot.Heavy")),
			   // WITH NO TAG, as Scattershot's own row has none: the chance is asked for with none.
			   {ACataclysmMinion::TrapCopyOnPlaceChanceStat, 10.0f, nullptr}});
	ACataclysmMinion* Gadget = VolleyTestPlace(*this, Rig, ECataclysmAbilitySlot::Heavy);
	ACataclysmEnemyCharacter* Nearer = VolleyTestEnemy(World, 1.3f, 0.0f);
	ACataclysmEnemyCharacter* Other = VolleyTestEnemy(World, -1.4f, 0.0f);
	if (!Gadget || !TestTrue(TEXT("set-up: two enemies"), Nearer && Other)
		|| !TestEqual(TEXT("set-up: the volley casts at each"), Gadget->FireVolley(), 2))
	{
		return false;
	}
	const TArray<ACataclysmMinion*> Traps = ACataclysmMinion::TrapsStandingOf(Rig.Player);
	if (!TestEqual(TEXT("each cast places its trap and a second one"), Traps.Num(), 4))
	{
		return false;
	}
	const FCataclysmCastOfAVolley One = Traps[0]->PlacedByACastOfAVolley;
	const FCataclysmCastOfAVolley Two = Traps[2]->PlacedByACastOfAVolley;
	const auto IsOf = [](const ACataclysmMinion* Trap, const FCataclysmCastOfAVolley& Which)
	{
		return Trap->PlacedByACastOfAVolley.Volley == Which.Volley
			&& Trap->PlacedByACastOfAVolley.CastNumber == Which.CastNumber;
	};
	TestTrue(TEXT("set-up: two casts of one volley"),
			 One.Volley.IsValid() && One.Volley == Two.Volley && One.CastNumber != Two.CastNumber);
	TestTrue(TEXT("THE FIRST CAST'S SECOND TRAP IS THAT CAST'S"), IsOf(Traps[1], One));
	TestTrue(TEXT("AND THE OTHER CAST'S IS THE OTHER'S"), IsOf(Traps[3], Two));

	// THE OTHER CAST'S SECOND TRAP AT THE GADGET'S FEET, where the enemies are in its reach.
	Traps[3]->SetActorLocation(Traps[0]->GetActorLocation());
	VolleyTestPass(World, 2.0f);
	FVolleyTestLosses Losses({Nearer, Other});
	TestTrue(TEXT("armed, the first trap goes off"), Traps[0]->StepSkillTrap());
	TArray<float> Lost = Losses.Since();
	const float OneBlow = Lost[0];
	TestTrue(TEXT("for the nearer enemy"), OneBlow > 0.0f);
	TestTrue(TEXT("THE OTHER CAST'S SECOND TRAP GOES OFF"), Traps[3]->StepSkillTrap());
	Lost = Losses.Since();
	TestEqual(TEXT("LEAVING THE NEARER ALONE, struck by the first cast's already"), Lost[0], 0.0f, 0.01f);
	TestEqual(TEXT("AND STRIKING THE OTHER, WITH THE SAME BLOW"), Lost[1], OneBlow, 0.01f);

	for (ACataclysmMinion* Each : ACataclysmMinion::TrapsStandingOf(Rig.Player))
	{
		Each->Destroy();
	}
	TestTrue(TEXT("control: an ordinary cast"), Gadget->CastPlayersSkillFromHere());
	const TArray<ACataclysmMinion*> Ordinary = ACataclysmMinion::TrapsStandingOf(Rig.Player);
	TestEqual(TEXT("control: places two as well"), Ordinary.Num(), 2);
	for (const ACataclysmMinion* Each : Ordinary)
	{
		TestFalse(TEXT("control: of no volley"), Each->PlacedByACastOfAVolley.Volley.IsValid());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillGadgetVolleyClockTest,
	"Cataclysm.SkillGadgetVolley.TheTimedVolleyCastsTheSkillMovesNoClockAndNeverBeginsForASelfBuff",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A player with a whip whose Heavy skill, Searing Lash, and Support skill, Coil of Embers, are both gadgets, holding the
 * timed volley at 5 seconds. One enemy stands 3 m ahead of the Heavy gadget and one 4.5 m behind. The first step of the
 * Heavy gadget makes its ordinary cast at the nearer enemy and then its first volley, one cast at each: the nearer takes
 * two blows and the other one. Another volley leaves its casting clock where it was. The gadget of Coil of Embers, a self
 * buff with nobody to aim at, fires no volley, on its step or when one is called for.
 */
bool FCataclysmSkillGadgetVolleyClockTest::RunTest(const FString&)
{
	using namespace CataclysmSkillGadgetVolleyTest;

	FVolleyTestWorld Scope;
	if (!TestNotNull(TEXT("a world"), Scope.World))
	{
		return false;
	}
	UWorld* World = Scope.World;
	FVolleyTestRig Rig(World, TEXT("Demonic"), TEXT("Whip"));
	if (!Rig.Holds(*this, ECataclysmAbilitySlot::Heavy, TEXT("Searing Lash"))
		|| !Rig.Holds(*this, ECataclysmAbilitySlot::Support, TEXT("Coil of Embers")))
	{
		return false;
	}
	Rig.Wears({VolleyTestConverts(TEXT("Slot.Heavy")), VolleyTestConverts(TEXT("Slot.Support")),
			   {ACataclysmMinion::GadgetVolleyEverySecondsStat, 5.0f, TEXT("Type.Gadget")}});
	ACataclysmMinion* Lash = VolleyTestPlace(*this, Rig, ECataclysmAbilitySlot::Heavy);
	ACataclysmMinion* Coil = VolleyTestPlace(*this, Rig, ECataclysmAbilitySlot::Support, 0.0f, 2.0f);
	ACataclysmEnemyCharacter* Ahead = VolleyTestEnemy(World, 3.0f, 0.0f);
	ACataclysmEnemyCharacter* Behind = VolleyTestEnemy(World, -4.5f, 0.0f);
	if (!Lash || !Coil || !TestTrue(TEXT("set-up: two enemies"), Ahead && Behind)
		|| !TestEqual(TEXT("set-up: the gadget reads the row's 5 seconds"), Lash->VolleyEverySeconds(), 5.0f, 0.001f))
	{
		return false;
	}
	FVolleyTestLosses Losses({Ahead, Behind});
	VolleyTestPass(World, 0.05f);
	ACataclysmMinion::GadgetStep(Lash);
	TArray<float> Lost = Losses.Since();
	AddInfo(FString::Printf(TEXT("VOLLEY clock: casts %d, lost %.2f and %.2f"), Lash->SkillGadgetCastsMade, Lost[0], Lost[1]));
	TestEqual(TEXT("the first step that finds an enemy fires the first volley"), Lash->VolleysFired, 1);
	TestEqual(TEXT("BESIDE ITS ORDINARY CAST: three casts in all"), Lash->SkillGadgetCastsMade, 3);
	TestTrue(TEXT("the one behind takes the volley's blow"), Lost[1] > 0.0f);
	TestEqual(TEXT("and the one ahead the ordinary cast's and the volley's"), Lost[0], Lost[1] * 2.0f, 0.02f);

	float RemainingBefore = 0.0f;
	float DurationBefore = 0.0f;
	Lash->SkillGadgetClock(RemainingBefore, DurationBefore);
	VolleyTestPass(World, 0.1f);
	TestEqual(TEXT("another volley a tenth of a second later casts at both"), Lash->FireVolley(), 2);
	float RemainingAfter = 0.0f;
	float DurationAfter = 0.0f;
	Lash->SkillGadgetClock(RemainingAfter, DurationAfter);
	TestTrue(TEXT("set-up: its casting clock is running"), RemainingBefore > 0.1f);
	TestEqual(TEXT("AND ITS CASTING CLOCK RAN ON, that tenth of a second"), RemainingAfter, RemainingBefore - 0.1f, 0.01f);

	ACataclysmMinion::GadgetStep(Coil);
	const int32 CoilCasts = Coil->SkillGadgetCastsMade;
	TestEqual(TEXT("A SELF BUFF'S GADGET FIRES NO VOLLEY ON ITS STEP"), Coil->VolleysFired, 0);
	TestEqual(TEXT("and when a volley is called for it casts at nobody"), Coil->FireVolley(), 0);
	TestEqual(TEXT("so it has cast no more"), Coil->SkillGadgetCastsMade, CoilCasts);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
