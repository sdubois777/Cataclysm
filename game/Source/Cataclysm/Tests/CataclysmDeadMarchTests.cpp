// Copyright Cataclysm project. All rights reserved.

/**
 * THE DEATH DELIVERY BATCH 4, accepted by the coordinating session 2026-12-19. Group `Cataclysm.DeadMarch.`.
 *
 * - DTH-SW-U-4, "Your minions dance with you: at each arrival one of your minions appears beside the enemy you struck".
 *   `movement_arrival_brings_a_minion`.
 * - DTH-GS-U-4, "Your Barrow Guards charge the farthest enemy within 12 meters as they rise, with 100% Cripple chance
 *   against everything in their path". `summon_charges_farthest_within_metres`.
 * - DTH-GS-S-5, "Shades of your Wailing Host pass through enemies, striking each one they pass, instead of stopping at
 *   one". `summon_passes_through_enemies`.
 *
 * EACH SKILL IS ITS WEAPON SKILLS CELL AND TAG CELL, VERBATIM, and each row is scoped by the skill's three tags, as the
 * workbook's row will be. EVERY BODY IS A REAL CHARACTER, AND EVERY BRAIN IS STOPPED: the user's, the enemies' and every
 * minion's, so nothing walks, turns or attacks but what the test drives. THE TEST CLOCK MOVES NO ACTOR, so a minion's
 * charge is driven a sixtieth of a second at a time through `ACataclysmMinion::AdvanceMinionCharge`, as its tick would.
 * The helpers are in a namespace of this file's own, and every `using` is inside a test, since a unity build joins .cpp
 * files.
 */

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

namespace CataclysmDeadMarchTest
{
	constexpr float M = 100.0f;
	constexpr float Health = 100000.0f;
	constexpr float Sixtieth = 1.0f / 60.0f;

	/** Danse Macabre, the Death Sword's ultimate, verbatim. */
	constexpr const TCHAR* DanseCell = TEXT("Mode=Flicker; Range=10; Duration=4; Interval=0.33; RearHits=1; Untargetable=1; "
											"DurationPer=0.5; ScalingSource=Kill; MaxDuration=8; KillFervour=5");
	constexpr const TCHAR* DanseTags = TEXT("Item.Weapon.Sword, Element.Death, Type.Strike, Type.Melee, Stat.Defense.Evasion, "
											"Stat.Resource.ClassResource, Trigger.OnKill, Slot.Ultimate");
	constexpr const TCHAR* DanseRowTags = TEXT("Item.Weapon.Sword, Element.Death, Slot.Ultimate");

	/** Barrow Guard, the Death Greatsword's ultimate, verbatim, and its 300%. */
	constexpr const TCHAR* BarrowCell = TEXT("Count=2; Radius=5; Minions=BarrowGuard:2; FervourReserve=10; Permanent=1; "
											 "Effect=Cripple; EffectMagnitude=30; EffectDuration=4; Taunts=1");
	constexpr const TCHAR* BarrowTags = TEXT("Item.Weapon.Greatsword, Element.Death, Type.Minion, Type.Summon, Keyword.Summon, "
											 "Type.AOE.PointBlank, Type.Debuff, Stat.Resource.ClassResource, Keyword.CC, "
											 "Slot.Ultimate");
	constexpr const TCHAR* BarrowRowTags = TEXT("Item.Weapon.Greatsword, Element.Death, Slot.Ultimate");

	/** Wailing Host, the Death Greatsword's special, verbatim. It states no damage: a shade's blow is its own. */
	constexpr const TCHAR* HostCell = TEXT("Range=10; Radius=3; Count=5; Duration=6; Minions=Shade:5; FervourReserve=3");
	constexpr const TCHAR* HostTags =
		TEXT("Item.Weapon.Greatsword, Element.Death, Type.Minion, Type.Summon, Keyword.Summon, Slot.Special");
	constexpr const TCHAR* HostRowTags = TEXT("Item.Weapon.Greatsword, Element.Death, Slot.Special");

	UCataclysmAbilitySystemComponent* SystemOf(const AActor* Actor)
	{
		return Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Actor));
	}

	/** Stop `Body`'s AI controller, so it neither attacks, walks nor turns while the test runs. */
	void StopBrain(APawn* Body)
	{
		if (AController* Brain = Body ? Body->GetController() : nullptr)
		{
			Brain->UnPossess();
		}
	}

	/** A real character on `Team`'s side at `Where`, facing `Yaw`, with `Health`, its brain stopped. */
	ACataclysmEnemyCharacter* BodyAt(UWorld* World, const FVector& Where, ECataclysmTeam Team, float Yaw = 0.0f)
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(
			ACataclysmEnemyCharacter::StaticClass(), Where, FRotator(0.0f, Yaw, 0.0f), Spawn);
		if (Made)
		{
			StopBrain(Made);
			Made->SetActorRotation(FRotator(0.0f, Yaw, 0.0f));
			Made->SetGenericTeamId(UCataclysmTeams::IdFor(Team));
			Made->SetHealth(Health);
			Made->SetAttackDamage(Team == ECataclysmTeam::Players ? 100.0f : 0.0f);
			if (UAbilitySystemComponent* System = Made->GetAbilitySystemComponent())
			{
				System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
				System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
				// A CLASS RESOURCE POOL OF 150 FOR THE USER, so a summon has room to reserve.
				if (Team == ECataclysmTeam::Players)
				{
					if (!System->GetSet<UCataclysmClassResourceAttributeSet>())
					{
						System->AddAttributeSetSubobject(NewObject<UCataclysmClassResourceAttributeSet>(Made));
					}
					System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(),
													150.0f);
					System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(),
													150.0f);
				}
			}
		}
		return Made;
	}

	ACataclysmEnemyCharacter* UserAt(UWorld* World, const FVector& Where)
	{
		return BodyAt(World, Where, ECataclysmTeam::Players);
	}

	/** An enemy at `Where`, facing the user at the origin along -X unless told otherwise. */
	ACataclysmEnemyCharacter* EnemyAt(UWorld* World, const FVector& Where, float Yaw = 180.0f)
	{
		return BodyAt(World, Where, ECataclysmTeam::Monsters, Yaw);
	}

	/** What `Actor` has lost: its maximum health less its health. */
	float LostBy(const AActor* Actor)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Actor);
		return System ? System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute())
				- System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute())
					  : -1.0f;
	}

	/** Whether `Actor` is Crippled now: its movement and attacks are slowed below their whole. */
	bool Crippled(const AActor* Actor)
	{
		return UCataclysmSkillEffects::CrippleMultiplierOn(Actor) < 0.99f;
	}

	/** Whether two bodies stand touching or nearly: centres no farther apart than their radii and `SlackCm`. */
	bool Beside(const AActor* A, const AActor* B, float SlackCm)
	{
		return A && B
			&& FVector::Dist2D(A->GetActorLocation(), B->GetActorLocation())
			<= UCataclysmTargeting::BodyRadiusOf(A) + UCataclysmTargeting::BodyRadiusOf(B) + SlackCm;
	}

	/**
	 * Whether `Minion` stands clear of the caster: its centre farther from the caster's than the larger of their two
	 * radii. A minion put at the caster's feet, rather than beside the enemy struck, stands at the caster's own centre,
	 * which is also within reach of that enemy, since the caster stands touching it; this tells the two apart.
	 */
	bool ClearOfTheCaster(const AActor* Minion, const AActor* Caster)
	{
		return Minion && Caster
			&& FVector::Dist2D(Minion->GetActorLocation(), Caster->GetActorLocation())
			> FMath::Max(UCataclysmTargeting::BodyRadiusOf(Minion), UCataclysmTargeting::BodyRadiusOf(Caster));
	}

	/** One flat stat line on `Who`, scoped by a tag cell, replacing whatever was set before. No base. */
	void Carry(const AActor* Who, const TCHAR* Stat, float Value, const TCHAR* Tags)
	{
		UCataclysmAbilitySystemComponent* System = SystemOf(Who);
		if (!System)
		{
			return;
		}
		TMap<FName, FCataclysmStatInputs> Inputs;
		FCataclysmStatModifier Row;
		Row.Bucket = ECataclysmStatBucket::Flat;
		Row.Source = ECataclysmModifierSource::Enchantment;
		Row.Value = Value;
		Row.RequiredTags = UCataclysmSkillShapes::TagsFromCell(Tags);
		FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(Stat));
		Line.Base = 0.0f;
		Line.Modifiers.Add(Row);
		System->SetStatInputs(MoveTemp(Inputs));
	}

	/** A skill of class `T` on `Who` in `Slot`, given this cell, these tags, this name and this percent, or null. */
	template <typename T>
	T* Grant(const AActor* Who, ECataclysmAbilitySlot Slot, const TCHAR* Cell, const TCHAR* Tags, const TCHAR* Name,
			 float DamagePercent)
	{
		UCataclysmAbilitySystemComponent* System = SystemOf(Who);
		if (!System)
		{
			return nullptr;
		}
		const FGameplayAbilitySpecHandle Handle =
			System->GiveAbilityInSlot(T::StaticClass(), Slot, /*Level=*/1, const_cast<AActor*>(Who));
		FGameplayAbilitySpec* Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
		T* Granted = Spec ? Cast<T>(Spec->GetPrimaryInstance()) : nullptr;
		if (Granted)
		{
			Granted->SkillName = Name;
			Granted->Params = UCataclysmSkillShapes::ParseParams(Cell);
			Granted->SkillTags = UCataclysmSkillShapes::TagsFromCell(Tags);
			Granted->DamagePercentOverride = DamagePercent;
			// AN ULTIMATE COSTS FERVOUR, which these bodies have none of; the cost is not what these tests are about.
			Granted->FervourCostOverride = 0.0f;
		}
		return Granted;
	}

	/** Use `Skill` aimed at `Point`, through an `ATargetPoint` set as its `ClickedTarget`. */
	bool UseAimedAt(const AActor* Who, UCataclysmSkillTemplate* Skill, const FVector& Point)
	{
		UWorld* World = Who ? Who->GetWorld() : nullptr;
		ATargetPoint* There = World ? World->SpawnActor<ATargetPoint>(Point, FRotator::ZeroRotator) : nullptr;
		UCataclysmAbilitySystemComponent* System = SystemOf(Who);
		if (!Skill || !There || !System)
		{
			return false;
		}
		Skill->ClickedTarget = There;
		return System->TryActivateAbility(Skill->GetCurrentAbilitySpecHandle());
	}

	/** `Who`'s living minions, nearest first, each brain stopped. */
	TArray<ACataclysmMinion*> MinionsOf(const AActor* Who)
	{
		TArray<ACataclysmMinion*> Found;
		for (AActor* Follower : UCataclysmCommand::ThingsCommandedBy(Who))
		{
			if (ACataclysmMinion* Minion = Cast<ACataclysmMinion>(Follower))
			{
				StopBrain(Minion);
				Found.Add(Minion);
			}
		}
		return Found;
	}

	/** Drive every one of `Minions`' charges for `Seconds`, a sixtieth at a time, as their ticks would. */
	void DriveCharges(const TArray<ACataclysmMinion*>& Minions, float Seconds)
	{
		for (float Spent = 0.0f; Spent < Seconds; Spent += Sixtieth)
		{
			for (ACataclysmMinion* Minion : Minions)
			{
				if (IsValid(Minion))
				{
					Minion->AdvanceMinionCharge(Sixtieth);
				}
			}
		}
	}

	/** Which of `Enemies` has newly lost health since `Before`; null unless exactly one has. */
	AActor* TheOneNewlyStruck(const TArray<ACataclysmEnemyCharacter*>& Enemies, TArray<float>& Before)
	{
		AActor* Struck = nullptr;
		int32 Count = 0;
		for (int32 Index = 0; Index < Enemies.Num(); ++Index)
		{
			const float Now = LostBy(Enemies[Index]);
			if (Now > Before[Index] + 0.01f)
			{
				Struck = Enemies[Index];
				++Count;
			}
			Before[Index] = Now;
		}
		return Count == 1 ? Struck : nullptr;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDeadMarchDanseBringsMinionsTest,
	"Cataclysm.DeadMarch.DanseMacabreBringsTheNearestMinionBesideEachEnemyItStrikes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Three enemies in a line at 3, 6 and 9 m facing the user, and two of the user's minions behind it on the same line, one
 * 2 m away and one 4 m away, so the first is the nearer from wherever an arrival puts the caster. "Nearest" is measured
 * from the caster where it stands after arriving (ruled 2026-12-19); with the second minion off to the side, the first
 * run of this test found the other one nearer from there. Three arrivals, the cast's and two driven directly. The first moves the nearer minion beside the enemy it
 * struck, the second the farther, which is the only one not yet moved, and the third moves one again, the round having
 * begun again. Each moved minion stands beside the enemy that arrival struck. The first two also stand clear of the
 * caster: each came from the caster's side of the line, away from where the arrival put the caster, behind the enemy.
 * The third is not asked, since it comes from beside an enemy on the line and may step out on the caster's side.
 */
bool FCataclysmDeadMarchDanseBringsMinionsTest::RunTest(const FString&)
{
	using namespace CataclysmDeadMarchTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	ACataclysmEnemyCharacter* User = UserAt(World, FVector::ZeroVector);
	TArray<ACataclysmEnemyCharacter*> Enemies = {
		EnemyAt(World, FVector(3.0f * M, 0.0f, 0.0f)), EnemyAt(World, FVector(6.0f * M, 0.0f, 0.0f)),
		EnemyAt(World, FVector(9.0f * M, 0.0f, 0.0f))};
	ACataclysmMinion* Nearer = ACataclysmMinion::Spawn(User, FVector(-2.0f * M, 0.0f, 0.0f), /*Lifetime=*/60.0f,
													   /*bBurns=*/false, TEXT("Husk"));
	ACataclysmMinion* Farther = ACataclysmMinion::Spawn(User, FVector(-4.0f * M, 0.0f, 0.0f), /*Lifetime=*/60.0f,
														/*bBurns=*/false, TEXT("Husk"));
	if (!TestNotNull(TEXT("a user"), User) || !TestNotNull(TEXT("the nearer minion"), Nearer)
		|| !TestNotNull(TEXT("the farther minion"), Farther) || Enemies.Contains(nullptr))
	{
		return false;
	}
	StopBrain(Nearer);
	StopBrain(Farther);
	TestEqual(TEXT("the user commands its two minions, nearest first"), MinionsOf(User),
			  TArray<ACataclysmMinion*>({Nearer, Farther}));

	Carry(User, UCataclysmMovementSkill::MovementArrivalBringsAMinionStat, 1.0f, DanseRowTags);
	UCataclysmMovementSkill* Danse =
		Grant<UCataclysmMovementSkill>(User, ECataclysmAbilitySlot::Ultimate, DanseCell, DanseTags, TEXT("Danse Macabre"),
									   30.0f);
	if (!TestNotNull(TEXT("Danse Macabre"), Danse))
	{
		return false;
	}
	TestTrue(TEXT("the row is read with Danse Macabre's tags"), Danse->ArrivalBringsAMinion());

	TArray<float> Before = {0.0f, 0.0f, 0.0f};
	TestTrue(TEXT("Danse Macabre is used"), UseAimedAt(User, Danse, Enemies[0]->GetActorLocation()));

	// ARRIVAL 1: THE NEARER MINION.
	AActor* Struck = TheOneNewlyStruck(Enemies, Before);
	TestNotNull(TEXT("arrival 1 struck exactly one enemy"), Struck);
	TestEqual(TEXT("arrival 1 moved the minion nearest the user"), Danse->LastBroughtMinion.Get(), Nearer);
	TestTrue(TEXT("and it stands beside the enemy arrival 1 struck"), Beside(Nearer, Struck, 20.0f));
	TestTrue(TEXT("and not at the caster's feet"), ClearOfTheCaster(Nearer, User));

	// ARRIVAL 2: THE FARTHER, THE ONLY ONE NOT YET MOVED.
	Danse->FlickerOnce();
	Struck = TheOneNewlyStruck(Enemies, Before);
	TestNotNull(TEXT("arrival 2 struck exactly one enemy"), Struck);
	TestEqual(TEXT("arrival 2 moved the other minion"), Danse->LastBroughtMinion.Get(), Farther);
	TestTrue(TEXT("and it stands beside the enemy arrival 2 struck"), Beside(Farther, Struck, 20.0f));
	TestTrue(TEXT("and not at the caster's feet"), ClearOfTheCaster(Farther, User));

	// ARRIVAL 3: THE ROUND BEGINS AGAIN.
	Danse->FlickerOnce();
	Struck = TheOneNewlyStruck(Enemies, Before);
	TestNotNull(TEXT("arrival 3 struck exactly one enemy"), Struck);
	ACataclysmMinion* Third = Danse->LastBroughtMinion.Get();
	TestTrue(TEXT("arrival 3 moved a minion again, the round having begun again"), Third == Nearer || Third == Farther);
	TestTrue(TEXT("and it stands beside the enemy arrival 3 struck"), Beside(Third, Struck, 20.0f));
	TestEqual(TEXT("three arrivals moved three minions in all"), Danse->MinionsBrought, 3);
	TestEqual(TEXT("and the new round holds one"), Danse->BroughtThisRound.Num(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDeadMarchDanseWithNoMinionTest,
	"Cataclysm.DeadMarch.DanseMacabreWithNoMinionIsTheDanceItWas",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** The same three enemies and the row, and no minion: each of three arrivals strikes one enemy and moves nothing. */
bool FCataclysmDeadMarchDanseWithNoMinionTest::RunTest(const FString&)
{
	using namespace CataclysmDeadMarchTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	ACataclysmEnemyCharacter* User = UserAt(World, FVector::ZeroVector);
	TArray<ACataclysmEnemyCharacter*> Enemies = {
		EnemyAt(World, FVector(3.0f * M, 0.0f, 0.0f)), EnemyAt(World, FVector(6.0f * M, 0.0f, 0.0f)),
		EnemyAt(World, FVector(9.0f * M, 0.0f, 0.0f))};
	if (!TestNotNull(TEXT("a user"), User) || Enemies.Contains(nullptr))
	{
		return false;
	}
	Carry(User, UCataclysmMovementSkill::MovementArrivalBringsAMinionStat, 1.0f, DanseRowTags);
	UCataclysmMovementSkill* Danse =
		Grant<UCataclysmMovementSkill>(User, ECataclysmAbilitySlot::Ultimate, DanseCell, DanseTags, TEXT("Danse Macabre"),
									   30.0f);
	if (!TestNotNull(TEXT("Danse Macabre"), Danse))
	{
		return false;
	}
	TestTrue(TEXT("the row is read"), Danse->ArrivalBringsAMinion());

	TArray<float> Before = {0.0f, 0.0f, 0.0f};
	TestTrue(TEXT("Danse Macabre is used"), UseAimedAt(User, Danse, Enemies[0]->GetActorLocation()));
	TestNotNull(TEXT("arrival 1 struck exactly one enemy"), TheOneNewlyStruck(Enemies, Before));
	Danse->FlickerOnce();
	TestNotNull(TEXT("arrival 2 struck exactly one enemy"), TheOneNewlyStruck(Enemies, Before));
	Danse->FlickerOnce();
	TestNotNull(TEXT("arrival 3 struck exactly one enemy"), TheOneNewlyStruck(Enemies, Before));
	TestEqual(TEXT("three arrivals"), Danse->Arrivals, 3);
	TestEqual(TEXT("and with no minion, none was moved"), Danse->MinionsBrought, 0);
	TestNull(TEXT("and none is named as the last moved"), Danse->LastBroughtMinion.Get());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDeadMarchBarrowGuardsChargeTest,
	"Cataclysm.DeadMarch.BarrowGuardsChargeTheFarthestEnemyAndCrippleTheirPath",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The guards rise at the user, at the origin, and their burst reaches 5 m, which no enemy stands within. Enemies on the
 * line ahead at 6 m and 9 m, the farthest within 12 m at 11.5 m, one past reach at 14 m, and one off the line at
 * (8 m, 4 m). Both guards charge the 11.5 m enemy and end beside it, one to each side. The two on the line are Crippled
 * by Barrow Guard's own effect as the guards pass; the one past reach and the one off the line are not.
 */
bool FCataclysmDeadMarchBarrowGuardsChargeTest::RunTest(const FString&)
{
	using namespace CataclysmDeadMarchTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	ACataclysmEnemyCharacter* User = UserAt(World, FVector::ZeroVector);
	ACataclysmEnemyCharacter* AtSix = EnemyAt(World, FVector(6.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* AtNine = EnemyAt(World, FVector(9.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Farthest = EnemyAt(World, FVector(11.5f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* PastReach = EnemyAt(World, FVector(14.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* OffTheLine = EnemyAt(World, FVector(8.0f * M, 4.0f * M, 0.0f));
	if (!TestNotNull(TEXT("a user"), User) || !AtSix || !AtNine || !Farthest || !PastReach || !OffTheLine)
	{
		return false;
	}
	Carry(User, UCataclysmSummonSkill::SummonChargesFarthestWithinMetresStat, 12.0f, BarrowRowTags);
	UCataclysmSummonSkill* Barrow =
		Grant<UCataclysmSummonSkill>(User, ECataclysmAbilitySlot::Ultimate, BarrowCell, BarrowTags, TEXT("Barrow Guard"),
									 300.0f);
	if (!TestNotNull(TEXT("Barrow Guard"), Barrow))
	{
		return false;
	}
	TestEqual(TEXT("the row is read with Barrow Guard's tags: 12 m"), Barrow->ChargesFarthestWithinCm(), 1200.0f, 0.01f);

	TestTrue(TEXT("Barrow Guard is used"), UseAimedAt(User, Barrow, FVector(5.0f * M, 0.0f, 0.0f)));
	const TArray<ACataclysmMinion*> Guards = MinionsOf(User);
	if (!TestEqual(TEXT("two guards rose"), Guards.Num(), 2))
	{
		return false;
	}
	TestEqual(TEXT("they charge the farthest enemy within 12 m"), Barrow->ChargedAtLastUse.Get(),
			  static_cast<AActor*>(Farthest));
	TestFalse(TEXT("CONTROL: the rising burst reached no enemy, so nothing is Crippled before the charge"),
			  Crippled(AtSix) || Crippled(AtNine) || Crippled(Farthest) || Crippled(PastReach) || Crippled(OffTheLine));
	for (const ACataclysmMinion* Guard : Guards)
	{
		TestTrue(TEXT("each guard is charging"), Guard->IsMinionCharging());
	}

	DriveCharges(Guards, 1.5f);

	for (const ACataclysmMinion* Guard : Guards)
	{
		TestFalse(TEXT("each guard's charge has ended"), Guard->IsMinionCharging());
		TestTrue(FString::Printf(TEXT("each guard ends beside the farthest enemy (it stands at %s)"),
								 *Guard->GetActorLocation().ToCompactString()),
				 Beside(Guard, Farthest, 2.0f * UCataclysmTargeting::BodyRadiusOf(Guard) + 30.0f));
	}
	const float SideA = static_cast<float>(Guards[0]->GetActorLocation().Y - Farthest->GetActorLocation().Y);
	const float SideB = static_cast<float>(Guards[1]->GetActorLocation().Y - Farthest->GetActorLocation().Y);
	TestTrue(FString::Printf(TEXT("side by side: one to each side of the line (%.0f cm and %.0f cm)"), SideA, SideB),
			 SideA * SideB < 0.0f);
	// AND NOT INSIDE EACH OTHER: the guards rise on one spot and pass through each other on the way, and the charge's
	// end steps each out of the other (ruled 2026-12-19).
	const float GuardsApart = static_cast<float>(FVector::Dist2D(Guards[0]->GetActorLocation(), Guards[1]->GetActorLocation()));
	const float OneBodyWidth = UCataclysmTargeting::BodyRadiusOf(Guards[0]) + UCataclysmTargeting::BodyRadiusOf(Guards[1]);
	TestTrue(FString::Printf(TEXT("the two guards end at least one body width apart (%.1f cm apart, %.1f needed)"),
							 GuardsApart, OneBodyWidth - 1.0f),
			 GuardsApart >= OneBodyWidth - 1.0f);
	TestTrue(TEXT("the enemy at 6 m on the path is Crippled"), Crippled(AtSix));
	TestTrue(TEXT("the enemy at 9 m on the path is Crippled"), Crippled(AtNine));
	TestFalse(TEXT("the enemy past 12 m is not"), Crippled(PastReach));
	TestFalse(TEXT("the enemy off the line is not"), Crippled(OffTheLine));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDeadMarchShadesPassThroughTest,
	"Cataclysm.DeadMarch.WailingHostShadesPassThroughEnemiesStrikingEachOnePassed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The five shades rise at 3 m ahead of the user. Two enemies stand on the line beyond, at 6 m and 7.5 m. Every shade's
 * first pass runs through the near enemy to 2 m past it, so through the far one as well, and meets the two in that
 * order, striking each. Driven on, a shade makes a second pass, and the near enemy is struck again. Nothing else strikes:
 * the brains are stopped, and a shade that makes passes refuses its brain's attacks.
 */
bool FCataclysmDeadMarchShadesPassThroughTest::RunTest(const FString&)
{
	using namespace CataclysmDeadMarchTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	ACataclysmEnemyCharacter* User = UserAt(World, FVector::ZeroVector);
	ACataclysmEnemyCharacter* Near = EnemyAt(World, FVector(6.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Far = EnemyAt(World, FVector(7.5f * M, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("a user"), User) || !Near || !Far)
	{
		return false;
	}
	Carry(User, UCataclysmSummonSkill::SummonPassesThroughEnemiesStat, 1.0f, HostRowTags);
	UCataclysmSummonSkill* Host =
		Grant<UCataclysmSummonSkill>(User, ECataclysmAbilitySlot::Special, HostCell, HostTags, TEXT("Wailing Host"), -1.0f);
	if (!TestNotNull(TEXT("Wailing Host"), Host))
	{
		return false;
	}
	TestTrue(TEXT("the row is read with Wailing Host's tags"), Host->PassesThroughEnemiesWithRows());

	TestTrue(TEXT("Wailing Host is used"), UseAimedAt(User, Host, FVector(3.0f * M, 0.0f, 0.0f)));
	const TArray<ACataclysmMinion*> Shades = MinionsOf(User);
	if (!TestEqual(TEXT("five shades rose"), Shades.Num(), 5))
	{
		return false;
	}
	for (const ACataclysmMinion* Shade : Shades)
	{
		TestTrue(TEXT("each shade makes passes"), Shade->MakesPasses());
		TestEqual(TEXT("and has begun its first"), Shade->MinionChargesBegun, 1);
	}
	TestEqual(TEXT("CONTROL: nothing has struck the near enemy before the passes run"), LostBy(Near), 0.0f, 0.01f);

	// THE FIRST PASS: 3 m to 8 m at twice the shade's walk speed, well inside half a second. Each shade is driven until
	// its first pass has ended, and no further, so the second has not begun.
	// ONE FRAME OF A PASS IS ONE FRAME'S DISTANCE: at twice its 750 cm/s walk, a shade covers 25.000002 cm in a sixtieth
	// of a second in floating point, more than one 25 cm step. Until 2026-12-19 the 0.000002 cm left over was stepped,
	// moved nothing, and ended the charge as if a wall had stopped it.
	Shades[0]->AdvanceMinionCharge(Sixtieth);
	TestTrue(TEXT("a shade's first frame of its pass leaves it still passing"), Shades[0]->IsMinionCharging());
	TestTrue(FString::Printf(TEXT("and it moved a whole frame's distance, about 25 cm (%.2f cm)"),
							 Shades[0]->MinionChargeTravelledCm),
			 FMath::IsNearlyEqual(Shades[0]->MinionChargeTravelledCm, 25.0f, 0.5f));
	int32 MetBothInOrder = 0;
	for (ACataclysmMinion* Shade : Shades)
	{
		for (int32 Step = 0; Step < 120 && Shade->IsMinionCharging(); ++Step)
		{
			Shade->AdvanceMinionCharge(Sixtieth);
		}
		TestFalse(TEXT("each shade's first pass has ended"), Shade->IsMinionCharging());
		// ITS WHOLE RUN: from 3 m through the near enemy at 6 m to 2 m past it, 5 m. Read as the distance walked, not
		// where it stands, because each shade ends on the same point and steps back out of the ones already there.
		TestTrue(FString::Printf(TEXT("each shade's first pass ran its whole 5 m (%.0f cm)"), Shade->MinionChargeTravelledCm),
				 Shade->MinionChargeTravelledCm >= 490.0f);
		if (Shade->MetThisCharge.Num() == 2 && Shade->MetThisCharge[0].Get() == Near && Shade->MetThisCharge[1].Get() == Far)
		{
			++MetBothInOrder;
		}
	}
	TestTrue(FString::Printf(TEXT("the shades' first passes met the near enemy and then the far one (%d of 5 did)"),
							 MetBothInOrder),
			 MetBothInOrder == 5);
	const float NearAfterFirst = LostBy(Near);
	TestTrue(TEXT("the near enemy was struck"), NearAfterFirst > 0.0f);
	TestTrue(TEXT("the far enemy was struck"), LostBy(Far) > 0.0f);

	// AND EACH PASS STRIKES: driven on, the shades turn for another pass and the near enemy is struck again.
	DriveCharges(Shades, 1.0f);
	int32 PassedAgain = 0;
	for (const ACataclysmMinion* Shade : Shades)
	{
		PassedAgain += Shade->MinionChargesBegun >= 2 ? 1 : 0;
	}
	TestEqual(TEXT("every shade began a second pass"), PassedAgain, 5);
	TestTrue(FString::Printf(TEXT("and the near enemy was struck again (%.1f lost after the first passes, %.1f now)"),
							 NearAfterFirst, LostBy(Near)),
			 LostBy(Near) > NearAfterFirst + 0.01f);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
