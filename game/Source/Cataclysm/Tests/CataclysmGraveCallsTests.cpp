// Copyright Cataclysm project. All rights reserved.

/**
 * THE DEATH DELIVERY BATCH 3, accepted by the coordinating session 2026-12-19: five Death skill enchantments that change
 * how Grave Mouth, Death Warrant, Hemlock, Death Grip and Grave Muster reach enemies. Group `Cataclysm.GraveCalls.`.
 *
 * - Grave Mouth (DTH-STF-S-6, `summon_released_by_your_hits`): no wisp on the timer; one at each enemy a hit strikes,
 *   up to the use's 8 in all.
 * - Death Warrant (DTH-SW-S-2, `debuff_signed_on_within_metres` 4 with `shape_max_targets` 3): every enemy within 4 m
 *   of its target, up to 4.
 * - Hemlock (DTH-FST-P-3, `buff_set_on_enemy_within_metres` 8): set on the enemy nearest the aim within 8 m; every blow
 *   on it, yours, a minion's or an ally's, Poisons it; yours lay nothing elsewhere; with none in reach, the caster's.
 * - Death Grip (DTH-WHP-P-6, `blows_throw_instead_of_drag_metres` 1 and `thrown_into_wall_damage_percent` 100): a throw
 *   1 m away, half as far within 5 s, and one impact when something solid stops it.
 * - Grave Muster (DTH-GS-P-6, `aura_becomes_one_call` 1): one call, Cripple for 4 s on the enemies in reach, and +25%
 *   carried by each minion in reach for 8 s wherever it goes; an ally that is not a minion gets nothing.
 *
 * Each test has a control lane without the row, so a test that passes is not passing on what the skill already did.
 */

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAilments.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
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
#include "Components/BoxComponent.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

namespace CataclysmGraveCallsTest
{
	constexpr float M = 100.0f;
	constexpr float Health = 100000.0f;
	constexpr float LaneApart = 60.0f * M;

	/** The five skills' cells and tags, verbatim from `game/Data/WeaponSkills.csv`, and each row's tag line. */
	constexpr const TCHAR* GraveMouthCell = TEXT("Range=12; Radius=3; Count=1; Duration=4; Interval=0.5; MaxActive=8; "
												 "Minions=Wisp:1; FervourReserve=2; CollapseBursts=1");
	constexpr const TCHAR* GraveMouthTags =
		TEXT("Item.Weapon.Staff, Element.Death, Type.Minion, Type.Summon, Keyword.Summon, Slot.Special");
	constexpr const TCHAR* GraveMouthRowTags = TEXT("Item.Weapon.Staff, Element.Death, Slot.Special");

	constexpr const TCHAR* DeathWarrantCell = TEXT("Range=15; Radius=1.5; MaxTargets=1; EffectDuration=10; Effect=Cripple; "
												   "EffectMagnitude=30; OnDeath=SpreadDebuff; OnDeathRange=10; KillFervour=10");
	constexpr const TCHAR* DeathWarrantTags = TEXT("Item.Weapon.Sword, Element.Death, Type.Debuff, Stat.Resource.ClassResource, "
												   "Trigger.OnDeath, Type.Ranged, Keyword.CC, Slot.Special");
	constexpr const TCHAR* DeathWarrantRowTags = TEXT("Item.Weapon.Sword, Element.Death, Slot.Special");

	constexpr const TCHAR* HemlockCell = TEXT("Duration=6; Ailment=Poison; EveryBlow=1");
	constexpr const TCHAR* HemlockTags =
		TEXT("Item.Weapon.Fist, Element.Death, Type.Buff, Keyword.DoT.Poison, Trigger.OnHit, Slot.Support");
	constexpr const TCHAR* HemlockRowTags = TEXT("Item.Weapon.Fist, Element.Death, Slot.Support");

	constexpr const TCHAR* DeathGripCell = TEXT("Duration=6; ForcedMovement=Pull; ForcedMovementDistance=1; EveryBlow=1");
	constexpr const TCHAR* DeathGripTags =
		TEXT("Item.Weapon.Whip, Element.Death, Type.Buff, Keyword.CC, Trigger.OnHit, Slot.Support");
	constexpr const TCHAR* DeathGripRowTags = TEXT("Item.Weapon.Whip, Element.Death, Slot.Support");

	constexpr const TCHAR* GraveMusterCell =
		TEXT("Radius=8; Duration=8; Interval=1; Effect=Cripple; EffectMagnitude=20; AllyIncreasedDamage=25");
	constexpr const TCHAR* GraveMusterTags = TEXT("Item.Weapon.Greatsword, Element.Death, Type.Buff, Type.AOE.Aura, "
												  "Type.Debuff, Keyword.Summon, Stat.Offense.Global, Keyword.CC, Slot.Support");
	constexpr const TCHAR* GraveMusterRowTags = TEXT("Item.Weapon.Greatsword, Element.Death, Slot.Support");

	struct FRow
	{
		const TCHAR* Stat;
		float Value;
		const TCHAR* Tags;
	};

	UCataclysmAbilitySystemComponent* SystemOf(const AActor* Actor)
	{
		return Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Actor));
	}

	/** Stop `Body`'s AI controller, if it has one, so it neither attacks nor walks while a test runs the clock. */
	void StopBrain(APawn* Body)
	{
		if (AController* Brain = Body ? Body->GetController() : nullptr)
		{
			Brain->UnPossess();
		}
	}

	/** A character on `Team`'s side at `Where`, with `Health`, 100 attack damage on the players' side, and pools. */
	ACataclysmEnemyCharacter* BodyAt(UWorld* World, const FVector& Where, ECataclysmTeam Team)
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(
			ACataclysmEnemyCharacter::StaticClass(), Where, FRotator::ZeroRotator, Spawn);
		if (Made)
		{
			// EVERY BODY'S OWN BRAIN STOPPED, the user's and the enemies': each is a creature's body, and its brain would
			// attack or walk while the clock runs, a blow no skill dealt (which would let Grave Mouth's wisps out) or a
			// move that changes a measured distance. Unpossessing clears the brain's timer
			// (`ACataclysmEnemyController::OnUnPossess`).
			StopBrain(Made);
			Made->SetGenericTeamId(UCataclysmTeams::IdFor(Team));
			Made->SetHealth(Health);
			Made->SetAttackDamage(Team == ECataclysmTeam::Players ? 100.0f : 0.0f);
			if (UAbilitySystemComponent* System = Made->GetAbilitySystemComponent())
			{
				System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
				System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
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

	ACataclysmEnemyCharacter* EnemyAt(UWorld* World, const FVector& Where)
	{
		return BodyAt(World, Where, ECataclysmTeam::Monsters);
	}

	float LostBy(const AActor* Actor)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Actor);
		return System ? System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute())
				- System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute())
					  : -1.0f;
	}

	float Apart(const AActor* Actor, const FVector& Where)
	{
		return Actor ? static_cast<float>(FVector::Dist2D(Actor->GetActorLocation(), Where)) : -1.0f;
	}

	/** Give `Who` flat stat lines, each scoped by a tag cell. Replaces every line it carried. */
	void Carry(const AActor* Who, std::initializer_list<FRow> Rows)
	{
		UCataclysmAbilitySystemComponent* System = SystemOf(Who);
		if (!System)
		{
			return;
		}
		TMap<FName, FCataclysmStatInputs> Inputs;
		for (const FRow& Each : Rows)
		{
			FCataclysmStatModifier Row;
			Row.Bucket = ECataclysmStatBucket::Flat;
			Row.Source = ECataclysmModifierSource::Enchantment;
			Row.Value = Each.Value;
			Row.RequiredTags = UCataclysmSkillShapes::TagsFromCell(Each.Tags);
			FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(Each.Stat));
			Line.Base = 0.0f;
			Line.Modifiers.Add(Row);
		}
		System->SetStatInputs(MoveTemp(Inputs));
	}

	template <typename T>
	T* Grant(const AActor* Who, ECataclysmAbilitySlot Slot, const TCHAR* Cell, const TCHAR* Tags, const TCHAR* Name)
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
			Granted->FervourCostOverride = 0.0f;
		}
		return Granted;
	}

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

	/** One landed blow of `Who`'s on `Struck`, told to `Who`'s running skills as `HitTargets` tells them. */
	void LandABlow(AActor* Who, AActor* Struck)
	{
		UCataclysmSkillTemplate::NoteBlowLanded(Who, Struck, Struck->GetActorLocation(), /*bFromBehind=*/false,
												/*bCritical=*/false);
	}

	bool Crippled(const AActor* Actor)
	{
		return UCataclysmSkillEffects::HasTag(Actor, UCataclysmSkillShapes::StatusTagFor(TEXT("Cripple")));
	}

	bool Poisoned(AActor* Carrier)
	{
		const FCataclysmAilmentKind* Poison = UCataclysmAilments::KindNamedInASkillRow(TEXT("Poison"));
		const FGameplayTag Tag =
			Poison ? FGameplayTag::RequestGameplayTag(FName(Poison->TagName), /*ErrorIfNotFound=*/false) : FGameplayTag();
		UCataclysmSkillEffects::FRunningAilment Running;
		return Tag.IsValid() && UCataclysmSkillEffects::RunningAilmentOn(Carrier, Tag, Running)
			&& Running.DamagePerSecond > 0.0f;
	}

	int32 MinionsWithin(const UCataclysmSummonSkill* Skill, const FVector& Where, float Cm)
	{
		int32 Found = 0;
		for (const ACataclysmMinion* Each : Skill->Minions)
		{
			Found += IsValid(Each) && FVector::Dist2D(Each->GetActorLocation(), Where) <= Cm ? 1 : 0;
		}
		return Found;
	}

	/** The increased damage a body carries from skill buffs, the bucket and source a helping aura gives. */
	float IncreasedFromSkillBuffs(const AActor* Actor)
	{
		const UCataclysmAbilitySystemComponent* System = SystemOf(Actor);
		float Sum = 0.0f;
		if (System)
		{
			for (const FCataclysmStatModifier& Each : System->GetStatModifiers())
			{
				if (Each.Bucket == ECataclysmStatBucket::Increased && Each.Source == ECataclysmModifierSource::SkillBuff)
				{
					Sum += Each.Value;
				}
			}
		}
		return Sum;
	}

	/** A solid face across the floor whose near side is at `NearFace`, facing `Facing`. */
	AActor* WallFacing(UWorld* World, const FVector& NearFace, const FVector& Facing)
	{
		const FVector Out = Facing.GetSafeNormal2D();
		const FVector Centre = NearFace - Out * 20.0f;
		const FRotator Turned = Out.Rotation();
		AActor* Wall = World->SpawnActor<AActor>(Centre, Turned);
		if (!Wall)
		{
			return nullptr;
		}
		UBoxComponent* Solid = NewObject<UBoxComponent>(Wall);
		Solid->InitBoxExtent(FVector(20.0f, 20.0f * M, 5.0f * M));
		Solid->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		Solid->SetCollisionObjectType(ECC_WorldStatic);
		Solid->SetCollisionResponseToAllChannels(ECR_Block);
		Wall->SetRootComponent(Solid);
		Solid->RegisterComponent();
		Wall->SetActorLocationAndRotation(Centre, Turned);
		return Wall;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGraveCallsGraveMouthReleasesAtEachEnemyStruckTest,
	"Cataclysm.GraveCalls.GraveMouthLetsAWispOutAtEachEnemyItsCastersHitsStrike",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row: after a second of the open use, no wisp is out (the timer would have made two); then one blow on each of
 * three enemies lets three out, each at the feet of the enemy struck; when the use closes, nothing is left and the
 * caster's hits let nothing more out. CONTROL, no row, in a second lane: the timer lets wisps out at the aimed point, and
 * a blow lets none out.
 */
bool FCataclysmGraveCallsGraveMouthReleasesAtEachEnemyStruckTest::RunTest(const FString&)
{
	using namespace CataclysmGraveCallsTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	ACataclysmEnemyCharacter* User = UserAt(World, FVector::ZeroVector);
	ACataclysmEnemyCharacter* E1 = EnemyAt(World, FVector(3.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* E2 = EnemyAt(World, FVector(-3.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* E3 = EnemyAt(World, FVector(0.0f, 5.0f * M, 0.0f));
	const FVector Control(LaneApart, 0.0f, 0.0f);
	ACataclysmEnemyCharacter* Plain = UserAt(World, Control);
	ACataclysmEnemyCharacter* PlainEnemy = EnemyAt(World, Control + FVector(3.0f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("every body spawned"), User && E1 && E2 && E3 && Plain && PlainEnemy))
	{
		return false;
	}
	Carry(User, {{UCataclysmSummonSkill::SummonReleasedByYourHitsStat, 1.0f, GraveMouthRowTags}});
	UCataclysmSummonSkill* Mouth =
		Grant<UCataclysmSummonSkill>(User, ECataclysmAbilitySlot::Special, GraveMouthCell, GraveMouthTags, TEXT("Grave Mouth"));
	UCataclysmSummonSkill* PlainMouth = Grant<UCataclysmSummonSkill>(Plain, ECataclysmAbilitySlot::Special, GraveMouthCell,
																	 GraveMouthTags, TEXT("Grave Mouth"));
	if (!TestTrue(TEXT("both skills granted"), Mouth && PlainMouth))
	{
		return false;
	}

	TestTrue(TEXT("the use opens"), UseAimedAt(User, Mouth, FVector(8.0f * M, 0.0f, 0.0f)));
	TestTrue(TEXT("CONTROL: the plain use opens"), UseAimedAt(Plain, PlainMouth, Control + FVector(8.0f * M, 0.0f, 0.0f)));
	TestTrue(TEXT("the use is let out by its caster's hits"), Mouth->bReleasedByHitsThisUse);
	TestFalse(TEXT("CONTROL: the plain use is not"), PlainMouth->bReleasedByHitsThisUse);

	CataclysmTestWorld::RunClock(World, 1.1f);
	TestEqual(TEXT("a second in, the timer has let no wisp out"), Mouth->Minions.Num(), 0);
	TestTrue(TEXT("CONTROL: a second in, the plain timer has let wisps out"), PlainMouth->Minions.Num() > 0);

	LandABlow(User, E1);
	LandABlow(User, E2);
	LandABlow(User, E3);
	TestEqual(TEXT("three blows let three wisps out"), Mouth->Minions.Num(), 3);
	TestEqual(TEXT("one rose at the first enemy struck"), MinionsWithin(Mouth, E1->GetActorLocation(), 1.5f * M), 1);
	TestEqual(TEXT("one rose at the second enemy struck"), MinionsWithin(Mouth, E2->GetActorLocation(), 1.5f * M), 1);
	TestEqual(TEXT("one rose at the third enemy struck"), MinionsWithin(Mouth, E3->GetActorLocation(), 1.5f * M), 1);

	const int32 PlainBefore = PlainMouth->Minions.Num();
	LandABlow(Plain, PlainEnemy);
	TestEqual(TEXT("CONTROL: a blow lets no wisp out of the plain use"), PlainMouth->Minions.Num(), PlainBefore);

	CataclysmTestWorld::RunClock(World, 3.2f);
	TestEqual(TEXT("closed: nothing the use made is left"), Mouth->Minions.Num(), 0);
	TestFalse(TEXT("closed: the caster's hits let nothing more out"), Mouth->bReleasedByHitsThisUse);
	LandABlow(User, E1);
	TestEqual(TEXT("and a blow after the close lets nothing out"), Mouth->Minions.Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGraveCallsGraveMouthCapTest,
	"Cataclysm.GraveCalls.GraveMouthLetsNoMoreThanEightOutInAUse",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** With the row: twelve blows on one enemy within the use let eight out, the skill's own "8 in all", and no more. */
bool FCataclysmGraveCallsGraveMouthCapTest::RunTest(const FString&)
{
	using namespace CataclysmGraveCallsTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	ACataclysmEnemyCharacter* User = UserAt(World, FVector::ZeroVector);
	ACataclysmEnemyCharacter* Struck = EnemyAt(World, FVector(3.0f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("every body spawned"), User && Struck))
	{
		return false;
	}
	Carry(User, {{UCataclysmSummonSkill::SummonReleasedByYourHitsStat, 1.0f, GraveMouthRowTags}});
	UCataclysmSummonSkill* Mouth =
		Grant<UCataclysmSummonSkill>(User, ECataclysmAbilitySlot::Special, GraveMouthCell, GraveMouthTags, TEXT("Grave Mouth"));
	if (!TestNotNull(TEXT("the skill granted"), Mouth))
	{
		return false;
	}
	TestTrue(TEXT("the use opens"), UseAimedAt(User, Mouth, FVector(8.0f * M, 0.0f, 0.0f)));
	for (int32 Blow = 0; Blow < 12; ++Blow)
	{
		LandABlow(User, Struck);
	}
	TestEqual(TEXT("twelve blows let eight out, the use's total"), Mouth->Minions.Num(), 8);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGraveCallsDeathWarrantTest,
	"Cataclysm.GraveCalls.DeathWarrantIsSignedOnEveryEnemyWithinFourMetresOfItsTargetUpToFour",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row: the target at the aim, and enemies 2, 3, 3.5 and 3.8 m from it and one 5 m from it. The target and the
 * three nearest it are Crippled; the one at 3.8 m is within 4 m but past the four; the one at 5 m is past the 4 m.
 * CONTROL, no row: only the target is Crippled, and the enemy 1 m from it, inside the skill's own 1.5 m, is not, because
 * the skill takes one.
 */
bool FCataclysmGraveCallsDeathWarrantTest::RunTest(const FString&)
{
	using namespace CataclysmGraveCallsTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FVector At(10.0f * M, 0.0f, 0.0f);
	ACataclysmEnemyCharacter* User = UserAt(World, FVector::ZeroVector);
	ACataclysmEnemyCharacter* Target = EnemyAt(World, At);
	ACataclysmEnemyCharacter* A = EnemyAt(World, At + FVector(0.0f, 2.0f * M, 0.0f));
	ACataclysmEnemyCharacter* B = EnemyAt(World, At + FVector(0.0f, -3.0f * M, 0.0f));
	ACataclysmEnemyCharacter* C = EnemyAt(World, At + FVector(3.5f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* D = EnemyAt(World, At + FVector(0.0f, 3.8f * M, 0.0f));
	ACataclysmEnemyCharacter* F = EnemyAt(World, At + FVector(0.0f, -5.0f * M, 0.0f));
	const FVector Control(LaneApart, 0.0f, 0.0f);
	ACataclysmEnemyCharacter* Plain = UserAt(World, Control);
	ACataclysmEnemyCharacter* PlainTarget = EnemyAt(World, Control + At);
	ACataclysmEnemyCharacter* PlainNear = EnemyAt(World, Control + At + FVector(0.0f, 1.0f * M, 0.0f));
	if (!TestTrue(TEXT("every body spawned"), User && Target && A && B && C && D && F && Plain && PlainTarget && PlainNear))
	{
		return false;
	}
	Carry(User, {{UCataclysmDebuffSkill::DebuffSignedOnWithinMetresStat, 4.0f, DeathWarrantRowTags},
				 {TEXT("shape_max_targets"), 3.0f, DeathWarrantRowTags}});
	UCataclysmDebuffSkill* Warrant = Grant<UCataclysmDebuffSkill>(User, ECataclysmAbilitySlot::Special, DeathWarrantCell,
																  DeathWarrantTags, TEXT("Death Warrant"));
	UCataclysmDebuffSkill* PlainWarrant = Grant<UCataclysmDebuffSkill>(Plain, ECataclysmAbilitySlot::Special,
																	   DeathWarrantCell, DeathWarrantTags,
																	   TEXT("Death Warrant"));
	if (!TestTrue(TEXT("both skills granted"), Warrant && PlainWarrant))
	{
		return false;
	}
	TestTrue(TEXT("signed"), UseAimedAt(User, Warrant, At));
	TestTrue(TEXT("CONTROL: signed"), UseAimedAt(Plain, PlainWarrant, Control + At));
	CataclysmTestWorld::RunClock(World, 0.2f);

	TestTrue(TEXT("the target is Crippled"), Crippled(Target));
	TestTrue(TEXT("the enemy 2 m from it is Crippled"), Crippled(A));
	TestTrue(TEXT("the enemy 3 m from it is Crippled"), Crippled(B));
	TestTrue(TEXT("the enemy 3.5 m from it is Crippled"), Crippled(C));
	TestFalse(TEXT("the enemy 3.8 m from it is past the four and is not"), Crippled(D));
	TestFalse(TEXT("the enemy 5 m from it is past 4 m and is not"), Crippled(F));
	TestTrue(TEXT("CONTROL: the plain target is Crippled"), Crippled(PlainTarget));
	TestFalse(TEXT("CONTROL: the enemy 1 m from it is not, the skill takes one"), Crippled(PlainNear));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGraveCallsHemlockTest,
	"Cataclysm.GraveCalls.HemlockSetOnAnEnemyIsPoisonedByEveryonesBlowsAndNotTheCastersElsewhere",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Four lanes with the row, each its own caster and host, so one lane's Poison cannot answer for another's:
 * - YOU: the host 6 m off, nearest the aim, is chosen over an enemy 3 m off; the caster's hit on the host Poisons it;
 *   the caster's blow on the other enemy lays nothing, because the buff is the host's;
 * - AN ALLY that is not a minion hits the host: Poisoned;
 * - A MINION of the caster's strikes the host: Poisoned;
 * - NONE IN REACH: the only enemy is 12 m off, past 8 m; the buff is the caster's, and the caster's blow Poisons.
 */
bool FCataclysmGraveCallsHemlockTest::RunTest(const FString&)
{
	using namespace CataclysmGraveCallsTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	struct FLane
	{
		ACataclysmEnemyCharacter* Caster = nullptr;
		ACataclysmEnemyCharacter* Host = nullptr;
		UCataclysmSelfBuffSkill* Hemlock = nullptr;
	};
	const auto MakeLane = [&](int32 Index, float HostMetres) -> FLane
	{
		FLane Lane;
		const FVector Origin(Index * LaneApart, 0.0f, 0.0f);
		Lane.Caster = UserAt(World, Origin);
		Lane.Host = EnemyAt(World, Origin + FVector(HostMetres * M, 0.0f, 0.0f));
		if (Lane.Caster)
		{
			Carry(Lane.Caster, {{UCataclysmSelfBuffSkill::BuffSetOnEnemyWithinMetresStat, 8.0f, HemlockRowTags}});
			Lane.Hemlock = Grant<UCataclysmSelfBuffSkill>(Lane.Caster, ECataclysmAbilitySlot::Support, HemlockCell,
														   HemlockTags, TEXT("Hemlock"));
		}
		return Lane;
	};
	FLane You = MakeLane(0, 6.0f);
	FLane Ally = MakeLane(1, 6.0f);
	FLane Minion = MakeLane(2, 6.0f);
	FLane None = MakeLane(3, 12.0f);
	ACataclysmEnemyCharacter* Aside = EnemyAt(World, FVector(0.0f, -3.0f * M, 0.0f));
	ACataclysmEnemyCharacter* Helper = UserAt(World, Ally.Host ? Ally.Host->GetActorLocation() + FVector(0.0f, 2.0f * M, 0.0f)
															   : FVector::ZeroVector);
	if (!TestTrue(TEXT("every lane spawned"), You.Hemlock && Ally.Hemlock && Minion.Hemlock && None.Hemlock && Aside
											   && Helper))
	{
		return false;
	}
	for (FLane* Lane : {&You, &Ally, &Minion, &None})
	{
		TestTrue(TEXT("Hemlock is used"), UseAimedAt(Lane->Caster, Lane->Hemlock, Lane->Host->GetActorLocation()));
	}

	TestTrue(TEXT("YOU: the host nearest the aim holds it, not the nearer enemy"),
			 You.Hemlock->SetOnEnemyThisCast.Get() == You.Host);
	TestFalse(TEXT("YOU: the host is not Poisoned before a blow"), Poisoned(You.Host));
	UCataclysmSkillEffects::ApplyHit(You.Caster, You.Host, 100.0f);
	TestTrue(TEXT("YOU: the caster's hit on the host Poisons it"), Poisoned(You.Host));
	LandABlow(You.Caster, Aside);
	TestFalse(TEXT("YOU: the caster's blow on another enemy lays nothing"), Poisoned(Aside));
	TestEqual(TEXT("YOU: the buff laid its riders with no blow"), You.Hemlock->BlowsLaidOn, 0);

	UCataclysmSkillEffects::ApplyHit(Helper, Ally.Host, 100.0f);
	TestTrue(TEXT("ALLY: an ally's hit on the host Poisons it"), Poisoned(Ally.Host));

	ACataclysmMinion* Raised = ACataclysmMinion::Spawn(Minion.Caster, Minion.Host->GetActorLocation()
																		 + FVector(0.0f, 1.5f * M, 0.0f),
													   /*Lifetime=*/60.0f, /*bBurns=*/false, TEXT("BarrowGuard"));
	if (TestNotNull(TEXT("MINION: a minion of the caster's"), Raised))
	{
		StopBrain(Raised); // its one blow is the test's own `AttackTarget` below
		TestTrue(TEXT("MINION: it deals a blow of its own"), Raised->OwnDamagePerHit > 0.0f);
		Raised->AttackTarget(Minion.Host);
		TestTrue(TEXT("MINION: its blow on the host Poisons it"), Poisoned(Minion.Host));
	}

	TestFalse(TEXT("NONE IN REACH: the buff is the caster's"), None.Hemlock->SetOnEnemyThisCast.IsValid());
	LandABlow(None.Caster, None.Host);
	TestTrue(TEXT("NONE IN REACH: the caster's blow Poisons, as without the row"), Poisoned(None.Host));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGraveCallsDeathGripTest,
	"Cataclysm.GraveCalls.DeathGripThrowsWhatItHitsAwayAndSomethingSolidStrikesIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row: a blow on an enemy 2 m off throws it 1 m away, to 3 m; a second within 5 s throws it half as far, to
 * 3.5 m. An enemy with a wall 0.5 m behind it is stopped short and takes one impact; the enemy in the open takes none.
 * CONTROL, no row: the blow drags the enemy 1 m toward the holder, to 1 m.
 */
bool FCataclysmGraveCallsDeathGripTest::RunTest(const FString&)
{
	using namespace CataclysmGraveCallsTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	ACataclysmEnemyCharacter* User = UserAt(World, FVector::ZeroVector);
	ACataclysmEnemyCharacter* Open = EnemyAt(World, FVector(2.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Walled = EnemyAt(World, FVector(0.0f, 2.0f * M, 0.0f));
	const FVector Control(LaneApart, 0.0f, 0.0f);
	ACataclysmEnemyCharacter* Plain = UserAt(World, Control);
	ACataclysmEnemyCharacter* Dragged = EnemyAt(World, Control + FVector(2.0f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("every body spawned"), User && Open && Walled && Plain && Dragged))
	{
		return false;
	}
	TestNotNull(TEXT("a wall 0.5 m behind the walled enemy"),
				WallFacing(World, Walled->GetActorLocation() + FVector(0.0f, 0.5f * M + Walled->GetSimpleCollisionRadius(),
																		   0.0f),
						   FVector(0.0f, -1.0f, 0.0f)));
	Carry(User, {{UCataclysmSelfBuffSkill::BlowsThrowInsteadOfDragMetresStat, 1.0f, DeathGripRowTags},
				 {UCataclysmSelfBuffSkill::ThrownIntoWallDamagePercentStat, 100.0f, DeathGripRowTags}});
	UCataclysmSelfBuffSkill* Grip = Grant<UCataclysmSelfBuffSkill>(User, ECataclysmAbilitySlot::Support, DeathGripCell,
																   DeathGripTags, TEXT("Death Grip"));
	UCataclysmSelfBuffSkill* PlainGrip = Grant<UCataclysmSelfBuffSkill>(Plain, ECataclysmAbilitySlot::Support,
																		DeathGripCell, DeathGripTags, TEXT("Death Grip"));
	if (!TestTrue(TEXT("both skills granted"), Grip && PlainGrip))
	{
		return false;
	}
	TestTrue(TEXT("Death Grip is used"), UseAimedAt(User, Grip, Open->GetActorLocation()));
	TestTrue(TEXT("CONTROL: Death Grip is used"), UseAimedAt(Plain, PlainGrip, Dragged->GetActorLocation()));

	LandABlow(User, Open);
	TestEqual(TEXT("the blow throws the enemy 1 m away, to 3 m"), Apart(Open, FVector::ZeroVector), 3.0f * M, 10.0f);
	LandABlow(User, Open);
	TestEqual(TEXT("a second within 5 s throws it half as far, to 3.5 m"), Apart(Open, FVector::ZeroVector), 3.5f * M,
			  10.0f);
	TestEqual(TEXT("the enemy in the open takes no impact"), LostBy(Open), 0.0f, 0.01f);

	LandABlow(User, Walled);
	TestTrue(TEXT("the walled enemy is stopped short of 1 m"), Apart(Walled, FVector::ZeroVector) < 2.9f * M);
	TestTrue(TEXT("and takes the impact"), LostBy(Walled) > 0.0f);
	TestEqual(TEXT("one impact"), Grip->WallImpactsStruck, 1);
	TestEqual(TEXT("three throws"), Grip->ThrowsMade, 3);

	LandABlow(Plain, Dragged);
	TestEqual(TEXT("CONTROL: the blow drags the enemy 1 m toward the holder"), Apart(Dragged, Control), 1.0f * M, 10.0f);
	TestEqual(TEXT("CONTROL: no throw"), PlainGrip->ThrowsMade, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGraveCallsGraveMusterTest,
	"Cataclysm.GraveCalls.GraveMusterCalledOnceCripplesForFourSecondsAndItsMinionsCarryTheIncrease",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row: enemies 3 m and 7 m off are Crippled at once and an enemy 10 m off is not; at 3.8 s they are still
 * Crippled and at 4.3 s they are not. The ability has ended. A minion 4 m off carries +25% and still carries it 20 m away
 * at 7.8 s, and not at 8.3 s. An ally 4 m off that is not a minion carries nothing. CONTROL, no row: the aura is still
 * running a second in, and the ally inside it carries +25%.
 *
 * REMOVED LANE, asked by the coordinating session after the window: a second caster with the row calls once, giving
 * two minions the increase; one of them has a lifetime of 3 s and is destroyed when it ends. At 1.1 s the caster's
 * Grave Muster is taken away, and its object is gone. The minion left still carries +25% at 7.8 s and nothing at
 * 8.3 s, and the run does not crash on the minion that is gone.
 */
bool FCataclysmGraveCallsGraveMusterTest::RunTest(const FString&)
{
	using namespace CataclysmGraveCallsTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	ACataclysmEnemyCharacter* User = UserAt(World, FVector::ZeroVector);
	ACataclysmEnemyCharacter* Near = EnemyAt(World, FVector(3.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Edge = EnemyAt(World, FVector(0.0f, 7.0f * M, 0.0f));
	ACataclysmEnemyCharacter* Far = EnemyAt(World, FVector(0.0f, -10.0f * M, 0.0f));
	ACataclysmEnemyCharacter* Ally = UserAt(World, FVector(-4.0f * M, 0.0f, 0.0f));
	const FVector Control(LaneApart, 0.0f, 0.0f);
	ACataclysmEnemyCharacter* Plain = UserAt(World, Control);
	ACataclysmEnemyCharacter* PlainAlly = UserAt(World, Control + FVector(-4.0f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("every body spawned"), User && Near && Edge && Far && Ally && Plain && PlainAlly))
	{
		return false;
	}
	ACataclysmMinion* Raised = ACataclysmMinion::Spawn(User, FVector(0.0f, 4.0f * M, 0.0f), /*Lifetime=*/60.0f,
													   /*bBurns=*/false, TEXT("BarrowGuard"));
	if (!TestNotNull(TEXT("a minion of the caster's"), Raised))
	{
		return false;
	}
	StopBrain(Raised); // it stays where the test puts it
	Carry(User, {{UCataclysmAuraSkill::AuraBecomesOneCallStat, 1.0f, GraveMusterRowTags}});
	UCataclysmAuraSkill* Muster = Grant<UCataclysmAuraSkill>(User, ECataclysmAbilitySlot::Support, GraveMusterCell,
															 GraveMusterTags, TEXT("Grave Muster"));
	UCataclysmAuraSkill* PlainMuster = Grant<UCataclysmAuraSkill>(Plain, ECataclysmAbilitySlot::Support, GraveMusterCell,
																  GraveMusterTags, TEXT("Grave Muster"));
	if (!TestTrue(TEXT("both skills granted"), Muster && PlainMuster))
	{
		return false;
	}

	const FVector Removed(-LaneApart, 0.0f, 0.0f);
	ACataclysmEnemyCharacter* Leaver = UserAt(World, Removed);
	ACataclysmMinion* Stays = Leaver ? ACataclysmMinion::Spawn(Leaver, Removed + FVector(0.0f, 4.0f * M, 0.0f),
																/*Lifetime=*/60.0f, /*bBurns=*/false, TEXT("BarrowGuard"))
									 : nullptr;
	ACataclysmMinion* Expires = Leaver ? ACataclysmMinion::Spawn(Leaver, Removed + FVector(0.0f, -4.0f * M, 0.0f),
																  /*Lifetime=*/3.0f, /*bBurns=*/false, TEXT("BarrowGuard"))
									   : nullptr;
	if (!TestTrue(TEXT("REMOVED LANE: the caster and both its minions spawned"), Leaver && Stays && Expires))
	{
		return false;
	}
	StopBrain(Stays);
	StopBrain(Expires);
	Carry(Leaver, {{UCataclysmAuraSkill::AuraBecomesOneCallStat, 1.0f, GraveMusterRowTags}});
	UCataclysmAuraSkill* LeaverMuster = Grant<UCataclysmAuraSkill>(Leaver, ECataclysmAbilitySlot::Support, GraveMusterCell,
																   GraveMusterTags, TEXT("Grave Muster"));
	if (!TestNotNull(TEXT("REMOVED LANE: granted"), LeaverMuster))
	{
		return false;
	}
	const FGameplayAbilitySpecHandle LeaverHandle = LeaverMuster->GetCurrentAbilitySpecHandle();
	const TWeakObjectPtr<UCataclysmAuraSkill> LeaverMusterHeld(LeaverMuster);
	const TWeakObjectPtr<ACataclysmMinion> ExpiresHeld(Expires);
	TestTrue(TEXT("REMOVED LANE: called"), UseAimedAt(Leaver, LeaverMuster, Removed + FVector(3.0f * M, 0.0f, 0.0f)));
	TestEqual(TEXT("REMOVED LANE: the minion that stays carries +25%"), IncreasedFromSkillBuffs(Stays), 25.0f, 0.01f);
	TestEqual(TEXT("REMOVED LANE: the minion that expires carries +25%"), IncreasedFromSkillBuffs(Expires), 25.0f,
			  0.01f);

	TestTrue(TEXT("called"), UseAimedAt(User, Muster, Near->GetActorLocation()));
	TestTrue(TEXT("CONTROL: raised"), UseAimedAt(Plain, PlainMuster, Control + FVector(3.0f * M, 0.0f, 0.0f)));

	TestTrue(TEXT("the enemy 3 m off is Crippled at once"), Crippled(Near));
	TestTrue(TEXT("the enemy 7 m off is Crippled at once"), Crippled(Edge));
	TestFalse(TEXT("the enemy 10 m off is not"), Crippled(Far));
	TestFalse(TEXT("the call has ended its ability"), Muster->IsActive());
	TestEqual(TEXT("the minion carries +25%"), IncreasedFromSkillBuffs(Raised), 25.0f, 0.01f);
	TestEqual(TEXT("the ally that is not a minion carries nothing"), IncreasedFromSkillBuffs(Ally), 0.0f, 0.01f);

	CataclysmTestWorld::RunClock(World, 1.1f);
	if (UCataclysmAbilitySystemComponent* LeaverSystem = SystemOf(Leaver))
	{
		LeaverSystem->ClearAbility(LeaverHandle);
		TestNull(TEXT("REMOVED LANE: 1.1 s in, the caster no longer has the skill"),
				 LeaverSystem->FindAbilitySpecFromHandle(LeaverHandle));
	}
	LeaverMuster = nullptr;
	TestFalse(TEXT("REMOVED LANE: and the skill's object is gone, so the timer cannot reach it"),
			  LeaverMusterHeld.IsValid());
	TestTrue(TEXT("CONTROL: the plain aura is still running a second in"), PlainMuster->IsActive());
	TestEqual(TEXT("CONTROL: the ally inside the plain aura carries +25%"), IncreasedFromSkillBuffs(PlainAlly), 25.0f,
			  0.01f);

	Raised->SetActorLocation(FVector(20.0f * M, 20.0f * M, Raised->GetActorLocation().Z));
	CataclysmTestWorld::RunClock(World, 2.7f);
	TestTrue(TEXT("3.8 s in, the enemy 3 m off is still Crippled"), Crippled(Near));
	CataclysmTestWorld::RunClock(World, 0.5f);
	TestFalse(TEXT("4.3 s in, its Cripple has run out"), Crippled(Near));
	TestFalse(TEXT("REMOVED LANE: 4.3 s in, the minion whose lifetime ran out is gone"), ExpiresHeld.IsValid());
	CataclysmTestWorld::RunClock(World, 3.5f);
	TestEqual(TEXT("7.8 s in, the minion 20 m away still carries +25%"), IncreasedFromSkillBuffs(Raised), 25.0f, 0.01f);
	TestEqual(TEXT("REMOVED LANE: 7.8 s in, the minion that stays still carries +25%"), IncreasedFromSkillBuffs(Stays),
			  25.0f, 0.01f);
	CataclysmTestWorld::RunClock(World, 0.5f);
	TestEqual(TEXT("8.3 s in, it carries nothing"), IncreasedFromSkillBuffs(Raised), 0.0f, 0.01f);
	TestEqual(TEXT("and the call keeps no minion"), Muster->CarriedByMinions.Num(), 0);
	TestEqual(TEXT("REMOVED LANE: 8.3 s in, with the skill gone, the minion that stays carries nothing"),
			  IncreasedFromSkillBuffs(Stays), 0.0f, 0.01f);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
