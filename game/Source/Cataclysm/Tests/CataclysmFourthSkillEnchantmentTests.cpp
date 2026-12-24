// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAilments.h"
#include "AbilitySystem/CataclysmAllResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmTriggeredSkill.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/BoxComponent.h"
#include "Dungeon/CataclysmEnemyStrength.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "GameplayEffect.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * The fourth batch of skill enchantments (2026-12-21): a second one for each of ten Heavy skills of the War, Death and
 * Demonic elements, accepted by the coordinating session that day. The sentence each player reads is above its test.
 *
 * All under `Cataclysm.FourthSkillEnchantment.`. EACH SKILL IS ITS WEAPON SKILLS CELL AND TAG CELL, VERBATIM, and each row
 * is scoped by the skill's three tags, as the workbook's row will be. The helpers are
 * `CataclysmThirdSkillEnchantmentTests.cpp`'s, in a namespace of this file's own, since a unity build joins .cpp files.
 * AN ENEMY'S BODY IS 48 CM IN RADIUS, and some searches reach to its near edge and some to its centre, so every distance
 * below that must be inside or outside a reach is so by both measures.
 */
namespace CataclysmFourthSkillEnchantmentTest
{
	constexpr float M = 100.0f;
	constexpr float Health = 100000.0f;
	constexpr float LaneApart = 80.0f * M;

	/** Sundering Arc, the War Greataxe's heavy, verbatim, and its 306%. */
	constexpr const TCHAR* SunderingArcCell = TEXT("Radius=4; Angle=120; Ailment=Bleed; MoreAgainstHeavilyArmoured=20");
	constexpr const TCHAR* SunderingArcTags =
		TEXT("Item.Weapon.Greataxe, Element.War, Type.AOE.PointBlank, Type.Strike, Type.Melee, Keyword.DoT.Bleed, "
			 "Stat.Defense.Armor, Slot.Heavy");
	constexpr const TCHAR* SunderingArcRowTags = TEXT("Item.Weapon.Greataxe, Element.War, Slot.Heavy");

	/** Gut Wire, the War Dagger's heavy, verbatim, and its 284%. */
	constexpr const TCHAR* GutWireCell =
		TEXT("PlacesTrap=1; ArmingSeconds=0; LaidAsWire=1; LaidAhead=1; TriggerRadius=1.25; Radius=1; Angle=360; "
			 "MaxTargets=1; Ailment=Bleed; AilmentMagnitude=2");
	constexpr const TCHAR* GutWireTags =
		TEXT("Item.Weapon.Dagger, Element.War, Type.Strike, Type.Melee, Keyword.DoT.Bleed, Stat.Offense.Global, Type.Trap, "
			 "Slot.Heavy");
	constexpr const TCHAR* GutWireRowTags = TEXT("Item.Weapon.Dagger, Element.War, Slot.Heavy");

	/** Molten Crush, the Demonic Warhammer's heavy, verbatim, and its 300%. */
	constexpr const TCHAR* MoltenCrushCell = TEXT("Radius=3.5; Angle=80; Knockback=3; Burn=1");
	constexpr const TCHAR* MoltenCrushTags =
		TEXT("Item.Weapon.Warhammer, Element.Demonic, Type.Strike, Type.Melee, Keyword.Stagger, Keyword.DoT.Burn, "
			 "Keyword.CC, Slot.Heavy");
	constexpr const TCHAR* MoltenCrushRowTags = TEXT("Item.Weapon.Warhammer, Element.Demonic, Slot.Heavy");

	/** Emberpierce, the Demonic Dagger's heavy, verbatim, and its 261%. */
	constexpr const TCHAR* EmberpierceCell = TEXT("Radius=2.5; Angle=60; MaxTargets=1; Burn=1; MoreDamageFromBehind=40");
	constexpr const TCHAR* EmberpierceTags =
		TEXT("Item.Weapon.Dagger, Element.Demonic, Type.Strike, Type.Melee, Stat.Offense.Global, Keyword.DoT.Burn, "
			 "Slot.Heavy");
	constexpr const TCHAR* EmberpierceRowTags = TEXT("Item.Weapon.Dagger, Element.Demonic, Slot.Heavy");

	/** Molten Cleave, the Demonic Greataxe's heavy, verbatim, and its 209%. */
	constexpr const TCHAR* MoltenCleaveCell =
		TEXT("Radius=4; Angle=120; Burn=1; GroundRadius=1.5; GroundAcrossArc=1; GroundDuration=6; GroundPercent=16.7");
	constexpr const TCHAR* MoltenCleaveTags =
		TEXT("Item.Weapon.Greataxe, Element.Demonic, Type.AOE.PointBlank, Type.Strike, Type.Melee, Keyword.DoT.Burn, "
			 "Type.AOE.Persistent, Slot.Heavy");
	constexpr const TCHAR* MoltenCleaveRowTags = TEXT("Item.Weapon.Greataxe, Element.Demonic, Slot.Heavy");

	/** Searing Hook, the Demonic Fist's heavy, verbatim, and its 287%. */
	constexpr const TCHAR* SearingHookCell =
		TEXT("Radius=2.5; Angle=60; MaxTargets=1; Knockback=4; Burn=1; IncreasedDamagePer=1; ScalingSource=HealthMissing");
	constexpr const TCHAR* SearingHookTags =
		TEXT("Item.Weapon.Fist, Element.Demonic, Type.Strike, Type.Melee, Keyword.Stagger, Keyword.DoT.Burn, "
			 "Trigger.LowLife, Keyword.CC, Slot.Heavy");
	constexpr const TCHAR* SearingHookRowTags = TEXT("Item.Weapon.Fist, Element.Demonic, Slot.Heavy");

	/** Soul Lash, the Death Whip's heavy, verbatim, and its 225%. */
	constexpr const TCHAR* SoulLashCell =
		TEXT("Radius=5; Angle=45; Ailment=Necrosis; ForcedMovement=Pull; ForcedMovementDistance=2");
	constexpr const TCHAR* SoulLashTags =
		TEXT("Item.Weapon.Whip, Element.Death, Type.Strike, Type.Melee, Keyword.DoT.Necrosis, Keyword.CC, Slot.Heavy");
	constexpr const TCHAR* SoulLashRowTags = TEXT("Item.Weapon.Whip, Element.Death, Slot.Heavy");

	/** Backswing, the Demonic Greatsword's heavy, verbatim, and its 191%, the least it lands for. */
	constexpr const TCHAR* BackswingCell =
		TEXT("Radius=4.5; Angle=140; Burn=1; ChargeTime=2; MinDamagePercent=191; MaxDamagePercent=382; "
			 "ChargeBreaksOn=Stagger");
	constexpr const TCHAR* BackswingTags =
		TEXT("Item.Weapon.Greatsword, Element.Demonic, Type.Strike, Type.Melee, Type.AOE.PointBlank, Keyword.DoT.Burn, "
			 "Slot.Heavy");
	constexpr const TCHAR* BackswingRowTags = TEXT("Item.Weapon.Greatsword, Element.Demonic, Slot.Heavy");

	/** Compel, the Demonic Staff's heavy, verbatim, and its 195%. */
	constexpr const TCHAR* CompelCell = TEXT("Range=14; Radius=1.5; Pierce=0; Speed=0; Burn=1; CommandStrike=1");
	constexpr const TCHAR* CompelTags =
		TEXT("Item.Weapon.Staff, Element.Demonic, Type.Spell, Type.Projectile, Keyword.Summon, Keyword.DoT.Burn, "
			 "Stat.Offense.Global, Type.Ranged, Slot.Heavy");
	constexpr const TCHAR* CompelRowTags = TEXT("Item.Weapon.Staff, Element.Demonic, Slot.Heavy");

	/** Marrow Lance, the Death Staff's heavy, verbatim, and its 143%. */
	constexpr const TCHAR* MarrowLanceCell =
		TEXT("Range=14; Radius=1.2; Pierce=99; Speed=2400; Ailment=Necrosis; Detonates=1");
	constexpr const TCHAR* MarrowLanceTags =
		TEXT("Item.Weapon.Staff, Element.Death, Type.Spell, Type.Projectile, Keyword.DoT.Necrosis, Keyword.Summon, "
			 "Type.Ranged, Slot.Heavy");
	constexpr const TCHAR* MarrowLanceRowTags = TEXT("Item.Weapon.Staff, Element.Death, Slot.Heavy");

	/** One line of a worn enchantment, scoped by a tag cell. Flat, as every row of this batch is. */
	struct FRow
	{
		const TCHAR* Stat;
		float Value;
		const TCHAR* Tags;
	};

	FCataclysmStatModifier LineOf(const FRow& Row)
	{
		FCataclysmStatModifier Line;
		Line.Bucket = ECataclysmStatBucket::Flat;
		Line.Source = ECataclysmModifierSource::Enchantment;
		Line.Value = Row.Value;
		Line.RequiredTags = UCataclysmSkillShapes::TagsFromCell(Row.Tags);
		return Line;
	}

	UCataclysmAbilitySystemComponent* SystemOf(const AActor* Actor)
	{
		return Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Actor));
	}

	void Set(const AActor* Who, const FGameplayAttribute& Attribute, float Value)
	{
		if (UCataclysmAbilitySystemComponent* System = SystemOf(Who))
		{
			System->SetNumericAttributeBase(Attribute, Value);
		}
	}

	float Read(const AActor* Who, const FGameplayAttribute& Attribute)
	{
		const UCataclysmAbilitySystemComponent* System = SystemOf(Who);
		return System ? System->GetNumericAttribute(Attribute) : -1.0f;
	}

	/**
	 * A character on `Team`'s side at `Where`, facing +X, with no defence of any kind, 100 attack damage for a user, mana
	 * and 150 Fervour. ITS BRAIN'S TIMER STOPPED, so no blow lands that no skill dealt.
	 */
	ACataclysmEnemyCharacter* BodyAt(UWorld* World, const FVector& Where, ECataclysmTeam Team)
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(
			ACataclysmEnemyCharacter::StaticClass(), Where, FRotator::ZeroRotator, Spawn);
		UAbilitySystemComponent* System = Made ? Made->GetAbilitySystemComponent() : nullptr;
		if (!System)
		{
			return nullptr;
		}
		Made->SetGenericTeamId(UCataclysmTeams::IdFor(Team));
		Made->SetHealth(Health);
		Made->SetArmour(0.0f);
		Made->SetAttackDamage(Team == ECataclysmTeam::Players ? 100.0f : 0.0f);
		if (const AController* Brain = Made->GetController())
		{
			World->GetTimerManager().ClearAllTimersForObject(Brain);
		}
		Set(Made, UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
		Set(Made, UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 0.0f);
		Set(Made, UCataclysmAllResistanceAttributeSet::GetAllResistanceAttribute(), 0.0f);
		Set(Made, UCataclysmVitalAttributeSet::GetMaxEnergyShieldAttribute(), 0.0f);
		Set(Made, UCataclysmVitalAttributeSet::GetEnergyShieldAttribute(), 0.0f);
		Set(Made, UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
		Set(Made, UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
		if (!System->GetSet<UCataclysmClassResourceAttributeSet>())
		{
			System->AddAttributeSetSubobject(NewObject<UCataclysmClassResourceAttributeSet>(Made));
		}
		Set(Made, UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 150.0f);
		Set(Made, UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 150.0f);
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

	/** What `Actor` has lost: its maximum health less its health. */
	float LostBy(const AActor* Actor)
	{
		return Read(Actor, UCataclysmVitalAttributeSet::GetMaxHealthAttribute())
			- Read(Actor, UCataclysmVitalAttributeSet::GetHealthAttribute());
	}

	/** How far `Actor` stands from `Where` along the ground, in centimetres; a very large figure for none. */
	float Apart(const AActor* Actor, const FVector& Where)
	{
		return IsValid(Actor) ? static_cast<float>(FVector::Dist2D(Actor->GetActorLocation(), Where)) : 1.0e9f;
	}

	/** Every row in `Rows` on a creature, at once, since setting the inputs replaces what was set before. No base. */
	void Wear(const AActor* Who, std::initializer_list<FRow> Rows)
	{
		if (UCataclysmAbilitySystemComponent* System = SystemOf(Who))
		{
			TMap<FName, FCataclysmStatInputs> Inputs;
			for (const FRow& Row : Rows)
			{
				Inputs.FindOrAdd(FName(Row.Stat)).Modifiers.Add(LineOf(Row));
			}
			System->SetStatInputs(MoveTemp(Inputs));
		}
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
		}
		return Granted;
	}

	/** Use `Skill` with its mana paid for and no cooldown standing in the way, so a second use is not refused. */
	bool UseAfresh(AActor* Who, const UGameplayAbility* Skill, ECataclysmAbilitySlot Slot)
	{
		UCataclysmAbilitySystemComponent* System = SystemOf(Who);
		Set(Who, UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
		UCataclysmSkillEffects::RemoveEffectsGranting(Who, UCataclysmSkillSlots::CooldownTag(Slot));
		return System && Skill && System->TryActivateAbility(Skill->GetCurrentAbilitySpecHandle());
	}

	/** `UseAfresh`, aimed at `Point`: a creature that uses a skill unaimed aims it at its own feet. */
	bool UseAfreshAt(AActor* Who, UCataclysmSkillTemplate* Skill, ECataclysmAbilitySlot Slot, const FVector& Point)
	{
		ATargetPoint* There =
			Who ? Who->GetWorld()->SpawnActor<ATargetPoint>(Point, FRotator::ZeroRotator) : nullptr;
		if (!Skill || !There)
		{
			return false;
		}
		Skill->ClickedTarget = There;
		return UseAfresh(Who, Skill, Slot);
	}

	/** An imp of `Commander`'s at `Where` for 20 seconds, its brain's timer stopped, so it strikes only when ordered. */
	ACataclysmMinion* ImpAt(ACataclysmEnemyCharacter* Commander, const FVector& Where)
	{
		ACataclysmMinion* Imp =
			ACataclysmMinion::Spawn(Commander, Where, /*Lifetime=*/20.0f, /*bBurns=*/false, TEXT("Imp"));
		if (const AController* Brain = Imp ? Imp->GetController() : nullptr)
		{
			Imp->GetWorld()->GetTimerManager().ClearAllTimersForObject(Brain);
		}
		if (Imp)
		{
			// UP ALREADY, for one that still climbs out of the ground is not ordered to strike.
			Imp->StandsReady();
		}
		return Imp;
	}

	/** Every projectile `Firer` has fired in `World`, finished or not. */
	TArray<ACataclysmProjectile*> ShotsOf(UWorld* World, const AActor* Firer)
	{
		TArray<ACataclysmProjectile*> Shots;
		for (TActorIterator<ACataclysmProjectile> It(World); It; ++It)
		{
			if (It->GetOwner() == Firer)
			{
				Shots.Add(*It);
			}
		}
		return Shots;
	}

	/**
	 * Step what `Firer` has in the air, sixty steps a second and with no clock, until nothing is: what a finishing projectile
	 * fires is stepped from the next round. The test clock moves no projectile.
	 */
	void FlyEveryShotOf(UWorld* World, const AActor* Firer)
	{
		bool bAnyInTheAir = true;
		for (int32 Steps = 0; bAnyInTheAir && Steps < 1200; ++Steps)
		{
			bAnyInTheAir = false;
			for (ACataclysmProjectile* Shot : ShotsOf(World, Firer))
			{
				if (!Shot->bFinished)
				{
					bAnyInTheAir = true;
					Shot->Step(1.0f / 60.0f);
				}
			}
		}
	}

	bool Burns(const AActor* Actor)
	{
		return UCataclysmSkillEffects::HasTag(Actor, UCataclysmSkillEffects::BurnTag());
	}

	/** Whether `Actor` carries the ailment a skill row writes as `Name`. */
	bool Carries(const AActor* Actor, const TCHAR* Name)
	{
		const FCataclysmAilmentKind* Kind = UCataclysmAilments::KindNamedInASkillRow(Name);
		return Kind
			&& UCataclysmSkillEffects::HasTag(
				Actor, FGameplayTag::RequestGameplayTag(FName(Kind->TagName), /*ErrorIfNotFound=*/false));
	}

	/** `By` lays the ailment a skill row writes as `Name` on `On`, at `Times` its normal strength. */
	bool Lay(AActor* By, AActor* On, const TCHAR* Name, float Times)
	{
		const FCataclysmAilmentKind* Kind = UCataclysmAilments::KindNamedInASkillRow(Name);
		return Kind && UCataclysmAilments::Apply(By, On, *Kind, Times);
	}

	/** `Who` lands a hit on `Struck` as a creature's attack does, of 10 before defences. Whether it cost any health. */
	bool LandAHitOn(ACataclysmEnemyCharacter* Who, AActor* Struck)
	{
		Who->SetAttackDamage(10.0f);
		const float Before = LostBy(Struck);
		UCataclysmSkillEffects::ApplyHit(Who, Struck, /*DamagePercent=*/100.0f);
		return LostBy(Struck) > Before;
	}

	/** A wall that blocks everything, half a metre deep along X, four metres wide and six tall, about `Centre`. */
	AActor* WallAt(UWorld* World, const FVector& Centre)
	{
		AActor* Wall = World->SpawnActor<AActor>(Centre, FRotator::ZeroRotator);
		UBoxComponent* Body = Wall ? NewObject<UBoxComponent>(Wall) : nullptr;
		if (!Body)
		{
			return nullptr;
		}
		Body->InitBoxExtent(FVector(0.25f * M, 2.0f * M, 3.0f * M));
		Body->SetCollisionProfileName(FName(TEXT("BlockAll")));
		Wall->SetRootComponent(Body);
		Body->RegisterComponent();
		Wall->SetActorLocation(Centre);
		return Wall;
	}

	/** The whole walking speed of `FWalkingPlayer`, in metres per second. */
	constexpr float WalksAt = 6.0f;

	/**
	 * A player character with a player state of its own at the origin, facing +X, walking at `WalksAt`, that wears `Rows`.
	 * Made as `Cataclysm.SkillUseSlow.`'s is: the rows before the pawn exists, the figures again once it has taken its
	 * state, which equips the weapon a player starts with. AT TWO ATTACKS A SECOND, so a Heavy's use of one and a half swings
	 * is 0.75 s.
	 */
	struct FWalkingPlayer
	{
		FWalkingPlayer(UWorld* World, const TArray<FRow>& Rows)
		{
			ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
			System = State ? State->GetCataclysmAbilitySystemComponent() : nullptr;
			if (!System)
			{
				return;
			}
			System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetMovementSpeedAttribute(), WalksAt);
			TMap<FName, FCataclysmStatInputs> Inputs;
			Inputs.FindOrAdd(FName(TEXT("movement_speed"))).Base = WalksAt;
			for (const FRow& Row : Rows)
			{
				Inputs.FindOrAdd(FName(Row.Stat)).Modifiers.Add(LineOf(Row));
			}
			System->SetStatInputs(MoveTemp(Inputs));

			Character = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
			if (!Character)
			{
				return;
			}
			Character->SetPlayerState(State);
			Character->OnRep_PlayerState();
			System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackSpeedAttribute(), 2.0f);
			System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
		}

		bool IsReady() const
		{
			return System && Character && Character->GetCharacterMovement();
		}

		/** The walking speed now, as a share of the whole. */
		float WalkShare() const
		{
			return Character->GetCharacterMovement()->MaxWalkSpeed
				/ (WalksAt * ACataclysmPlayerCharacter::CentimetresPerMetre);
		}

		UCataclysmAbilitySystemComponent* System = nullptr;
		ACataclysmPlayerCharacter* Character = nullptr;
	};

	/** How many patches of ground `Owner` has standing. */
	int32 PatchesOf(UWorld* World, const AActor* Owner)
	{
		int32 Count = 0;
		for (TActorIterator<ACataclysmGroundZone> Zone(World); Zone; ++Zone)
		{
			Count += IsValid(*Zone) && Zone->GetOwner() == Owner ? 1 : 0;
		}
		return Count;
	}

	/** How long the longest effect granting `Tag` on `Actor` still runs, in seconds; nought for none. */
	float SecondsLeftOf(const AActor* Actor, const FGameplayTag& Tag)
	{
		float Longest = 0.0f;
		if (const UCataclysmAbilitySystemComponent* System = SystemOf(Actor))
		{
			for (const float Left : System->GetActiveEffectsTimeRemaining(
					 FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(Tag))))
			{
				Longest = FMath::Max(Longest, Left);
			}
		}
		return Longest;
	}
}

// ==========================================================================
// Sundering Arc: WAR-GAX-H-6
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSunderingArcOntoOneTest,
	"Cataclysm.FourthSkillEnchantment.SunderingArcStrikesTheNearestHeavilyArmouredEnemyAloneFor25PercentMoreForEachOther",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "When a heavily armoured enemy stands in your Sundering Arc, the arc strikes only that enemy, for 25% more damage for each
 * other enemy in it": `strike_onto_one_armoured_percent_per_other`, 25.
 *
 * Four places in the arc, at 1.5 m, 2.6 m to either side, and 2.8 m. LANE 0, CONTROL, no row, a heavily armoured enemy (the
 * Brute's archetype row) farthest away and three light ones (the Hellhound's): all four are struck and bleed, the armoured
 * one for the arc's own 20% more. LANE 1, the row, the same four: the armoured one alone is struck, for 75% more than that,
 * and nobody else loses anything or bleeds. LANE 2, the row and two armoured: the nearer one alone, for the same 75% more,
 * so the other counts as one of the others. LANE 3, the row and nobody armoured: all four as in lane 0. LANE 4, the row and
 * the armoured one with nobody beside it: as in lane 0.
 */
bool FCataclysmSunderingArcOntoOneTest::RunTest(const FString&)
{
	using namespace CataclysmFourthSkillEnchantmentTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	constexpr int32 Places = 4;
	const FVector Offsets[Places] = {FVector(1.5f * M, 0.0f, 0.0f), FVector(2.0f * M, 1.6f * M, 0.0f),
									 FVector(2.0f * M, -1.6f * M, 0.0f), FVector(2.8f * M, 0.0f, 0.0f)};
	enum class EKind : uint8 { Nobody, Light, Armoured };
	struct FLane
	{
		const TCHAR* What;
		bool bRow;
		EKind Kinds[Places];
		/** The place of the one enemy struck, or -1 when every enemy is. */
		int32 Alone;
		/** What that one loses, as a multiple of a light enemy's loss in lane 0. */
		float Times;
	};
	const FLane Lanes[] = {
		{TEXT("CONTROL without the row"), false, {EKind::Light, EKind::Light, EKind::Light, EKind::Armoured}, -1, 0.0f},
		{TEXT("an armoured enemy and three others"), true,
		 {EKind::Light, EKind::Light, EKind::Light, EKind::Armoured}, 3, 1.2f * 1.75f},
		{TEXT("two armoured enemies and two others"), true,
		 {EKind::Light, EKind::Armoured, EKind::Light, EKind::Armoured}, 1, 1.2f * 1.75f},
		{TEXT("nobody armoured"), true, {EKind::Light, EKind::Light, EKind::Light, EKind::Light}, -1, 0.0f},
		{TEXT("an armoured enemy alone"), true, {EKind::Nobody, EKind::Nobody, EKind::Nobody, EKind::Armoured}, 3, 1.2f},
	};
	float Blow = 0.0f;
	for (int32 Lane = 0; Lane < static_cast<int32>(UE_ARRAY_COUNT(Lanes)); ++Lane)
	{
		const FLane& This = Lanes[Lane];
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		if (!TestNotNull(TEXT("set-up: a user"), User))
		{
			return false;
		}
		ACataclysmEnemyCharacter* Stood[Places] = {};
		// THE FARTHEST PLACED FIRST, so the order they were made in is not the order of their distance.
		for (int32 Place = Places - 1; Place >= 0; --Place)
		{
			if (This.Kinds[Place] == EKind::Nobody)
			{
				continue;
			}
			const bool bArmoured = This.Kinds[Place] == EKind::Armoured;
			Stood[Place] = EnemyAt(World, Origin + Offsets[Place]);
			if (!TestNotNull(TEXT("set-up: an enemy"), Stood[Place]))
			{
				return false;
			}
			Stood[Place]->ArchetypeRow = FName(bArmoured ? TEXT("Brute") : TEXT("Hellhound"));
			if (!TestEqual(TEXT("set-up: it is heavily armoured as its archetype is"),
						   UCataclysmEnemyStrength::IsHeavilyArmoured(Stood[Place]), bArmoured))
			{
				return false;
			}
		}
		if (This.bRow)
		{
			Wear(User, {{UCataclysmStrikeSkill::StrikeOntoOneArmouredPercentPerOtherStat, 25.0f, SunderingArcRowTags}});
		}
		UCataclysmStrikeSkill* Arc = Grant<UCataclysmStrikeSkill>(User, ECataclysmAbilitySlot::Heavy, SunderingArcCell,
																  SunderingArcTags, TEXT("Sundering Arc"), 306.0f);
		if (!TestTrue(TEXT("set-up: Sundering Arc is used"), UseAfresh(User, Arc, ECataclysmAbilitySlot::Heavy)))
		{
			return false;
		}
		AddInfo(FString::Printf(TEXT("SUNDERING ARC lane %d, %s: lost %.1f, %.1f, %.1f, %.1f"), Lane, This.What,
								Stood[0] ? LostBy(Stood[0]) : -1.0f, Stood[1] ? LostBy(Stood[1]) : -1.0f,
								Stood[2] ? LostBy(Stood[2]) : -1.0f, Stood[3] ? LostBy(Stood[3]) : -1.0f));
		if (Lane == 0)
		{
			Blow = LostBy(Stood[0]);
			if (!TestTrue(TEXT("control: the arc strikes a light enemy"), Blow > 0.0f))
			{
				return false;
			}
		}
		for (int32 Place = 0; Place < Places; ++Place)
		{
			if (!Stood[Place])
			{
				continue;
			}
			const bool bStruck = This.Alone < 0 || This.Alone == Place;
			const float Wanted = !bStruck ? 0.0f
				: This.Alone == Place	  ? This.Times
				: This.Kinds[Place] == EKind::Armoured ? 1.2f
													   : 1.0f;
			TestEqual(*FString::Printf(TEXT("%s: WHAT THE ENEMY AT PLACE %d LOSES, IN LIGHT ENEMIES' BLOWS"), This.What, Place),
					  LostBy(Stood[Place]) / Blow, Wanted, 0.01f);
			TestEqual(*FString::Printf(TEXT("%s: and whether it bleeds, place %d"), This.What, Place),
					  Carries(Stood[Place], TEXT("Bleed")), bStruck);
		}
	}
	return true;
}

// ==========================================================================
// Gut Wire: WAR-DAG-H-2
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGutWireStandsForEachTest,
	"Cataclysm.FourthSkillEnchantment.GutWireCutsEachEnemyThatCrossesItOnceForFiveSecondsAndIsNotUsedUp",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Your Gut Wire is not used up: it cuts each enemy that crosses it, once each, for 5 seconds": `trap_cuts_each_for_seconds`,
 * 5. The wire is laid a metre ahead of its user, 1.25 m to each side, and armed at once; each enemy steps onto it.
 *
 * LANE 0, the row: A is cut, bleeds, and is not cut again while it stands there; B, coming next, is cut as A was; C comes
 * four seconds later and is cut; five seconds after it was placed the wire has gone, and the Fervour it reserved is free.
 * LANE 1, the row with the enchantment already built for this skill (every enemy within 1 meter of the one that sets it
 * off): A and B, 0.9 m apart, are both cut by the one crossing, and B sets nothing off by itself afterwards; C, coming
 * beside them, is cut alone. LANE 2, CONTROL, no row: A uses the wire up, and B crosses nothing.
 */
bool FCataclysmGutWireStandsForEachTest::RunTest(const FString&)
{
	using namespace CataclysmFourthSkillEnchantmentTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	float Cut = 0.0f;
	for (int32 Lane = 0; Lane < 3; ++Lane)
	{
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		if (!TestNotNull(TEXT("set-up: a user"), User))
		{
			return false;
		}
		const FRow Stands = {UCataclysmSkillTemplate::TrapCutsEachForSecondsStat, 5.0f, GutWireRowTags};
		if (Lane == 0)
		{
			Wear(User, {Stands});
		}
		else if (Lane == 1)
		{
			Wear(User, {Stands, {UCataclysmStrikeSkill::StrikeArcAtLeastDegreesStat, 360.0f, GutWireRowTags}});
		}
		UCataclysmStrikeSkill* Wire = Grant<UCataclysmStrikeSkill>(User, ECataclysmAbilitySlot::Heavy, GutWireCell,
																   GutWireTags, TEXT("Gut Wire"), 284.0f);
		if (!TestTrue(TEXT("set-up: Gut Wire is used"), UseAfresh(User, Wire, ECataclysmAbilitySlot::Heavy)))
		{
			return false;
		}
		const TArray<ACataclysmMinion*> Placed = ACataclysmMinion::SkillTrapsOf(User);
		if (!TestEqual(TEXT("set-up: one wire is placed"), Placed.Num(), 1)
			|| !TestTrue(TEXT("set-up: armed at once"), Placed[0]->bSkillTrapArmed))
		{
			return false;
		}
		ACataclysmMinion* const Trap = Placed[0];
		const auto Stands_ = [Trap]() { return IsValid(Trap) && !Trap->IsActorBeingDestroyed(); };
		const float Reserved = UCataclysmCommand::ReservedFervourOf(User);
		TestTrue(TEXT("set-up: it reserves Fervour while it stands"), Reserved > 0.0f);

		// A STEPS OVER IT. A test world does not run a trap's own quarter-second step, so it is stepped by hand.
		ACataclysmEnemyCharacter* A = EnemyAt(World, Origin + FVector(1.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* B = Lane == 1 ? EnemyAt(World, Origin + FVector(1.0f * M, 0.9f * M, 0.0f)) : nullptr;
		if (!TestTrue(TEXT("set-up: the first enemies"), A && (B || Lane != 1))
			|| !TestTrue(TEXT("an enemy crossing it sets it off"), Trap->StepSkillTrap()))
		{
			return false;
		}
		const float OnA = LostBy(A);
		if (Lane == 0)
		{
			Cut = OnA;
		}
		TestTrue(TEXT("it is cut"), OnA > 0.0f);
		TestEqual(TEXT("for what the wire deals"), OnA / Cut, 1.0f, 0.01f);
		TestTrue(TEXT("and bleeds"), Carries(A, TEXT("Bleed")));

		if (Lane == 2)
		{
			TestFalse(TEXT("control: without the row the first enemy uses it up"), Stands_());
			TestEqual(TEXT("control: and its Fervour is free"), UCataclysmCommand::ReservedFervourOf(User), 0.0f, 0.01f);
			TestEqual(TEXT("control: no wire stands for the next enemy"), ACataclysmMinion::SkillTrapsOf(User).Num(), 0);
			continue;
		}
		if (!TestTrue(TEXT("THE WIRE IS NOT USED UP"), Stands_()))
		{
			return false;
		}
		TestEqual(TEXT("and still reserves what it did"), UCataclysmCommand::ReservedFervourOf(User), Reserved, 0.01f);

		if (Lane == 1)
		{
			TestEqual(TEXT("with the other enchantment the enemy beside it is cut as well"), LostBy(B) / Cut, 1.0f, 0.01f);
			TestFalse(TEXT("AND AN ENEMY CUT BESIDE ANOTHER SETS NOTHING OFF ITSELF"), Trap->StepSkillTrap());
			TestEqual(TEXT("the wire has gone off once"), Trap->SkillTrapTriggersMade, 1);
			ACataclysmEnemyCharacter* C = EnemyAt(World, Origin + FVector(1.0f * M, -0.9f * M, 0.0f));
			if (!TestTrue(TEXT("a third enemy sets it off"), C && Trap->StepSkillTrap()))
			{
				return false;
			}
			TestEqual(TEXT("and is cut"), LostBy(C) / Cut, 1.0f, 0.01f);
			TestEqual(TEXT("THE FIRST, WITHIN A METRE OF IT, IS NOT CUT AGAIN"), LostBy(A), OnA, 0.01f);
			TestEqual(TEXT("nor the second"), LostBy(B) / Cut, 1.0f, 0.01f);
			continue;
		}

		TestFalse(TEXT("AN ENEMY IT HAS CUT DOES NOT SET IT OFF AGAIN"), Trap->StepSkillTrap());
		TestEqual(TEXT("and loses nothing more"), LostBy(A), OnA, 0.01f);
		B = EnemyAt(World, Origin + FVector(1.0f * M, 1.2f * M, 0.0f));
		if (!TestTrue(TEXT("THE NEXT ENEMY SETS IT OFF"), B && Trap->StepSkillTrap()))
		{
			return false;
		}
		TestEqual(TEXT("and is cut as the first was"), LostBy(B) / Cut, 1.0f, 0.01f);
		CataclysmTestWorld::RunClock(World, 4.0f);
		ACataclysmEnemyCharacter* C = EnemyAt(World, Origin + FVector(1.0f * M, -1.2f * M, 0.0f));
		if (!TestTrue(TEXT("four seconds later it still stands"), Stands_())
			|| !TestTrue(TEXT("and a third enemy sets it off"), C && Trap->StepSkillTrap()))
		{
			return false;
		}
		TestEqual(TEXT("and is cut as the first was"), LostBy(C) / Cut, 1.0f, 0.01f);
		CataclysmTestWorld::RunClock(World, 1.2f);
		TestFalse(TEXT("FIVE SECONDS AFTER IT WAS PLACED IT IS GONE"), Stands_());
		TestEqual(TEXT("and its Fervour is free"), UCataclysmCommand::ReservedFervourOf(User), 0.0f, 0.01f);
	}
	return true;
}

// ==========================================================================
// Molten Crush: DEM-HAM-H-5
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMoltenCrushOnTheDownedTest,
	"Cataclysm.FourthSkillEnchantment.MoltenCrushKeepsADownedEnemyDownTwoSecondsLongerForSixtyPercentMoreOnceAKnockdown",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Molten Crush on an enemy that is knocked down does not knock it back: it deals 60% more damage and keeps it down 2 seconds
 * longer, once each time it is knocked down": `strike_more_to_the_downed_percent`, 60, and `strike_keeps_down_longer_seconds`,
 * 2. The enemy stands 2 m ahead of the user; where it is knocked down, something else did that first, for 3 seconds.
 *
 * LANE 0, CONTROL, no row, on the floor: struck, knocked back 3 m, and up again after its 3 seconds. LANE 1, the rows: 60%
 * more, not moved, down for 5 seconds from the start and immune to the next knockdown for 7, two more as well. A second
 * crush on the same knockdown is an ordinary one: no more damage, no longer, and it knocks it back. Knocked down anew once
 * the immunity has ended, it is struck for 60% more again. LANE 2, the rows and an enemy on its feet: struck as in lane 0 and
 * knocked back. LANE 3, the rows and 50 crowd control resistance, which halves the knockdown and what is added. LANE 4, the
 * rows, and the blow is evaded: nothing is added, and the next crush, which lands, still has the 60%.
 */
bool FCataclysmMoltenCrushOnTheDownedTest::RunTest(const FString&)
{
	using namespace CataclysmFourthSkillEnchantmentTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const FGameplayTag Down = UCataclysmSkillEffects::KnockedDownTag();
	const FGameplayTag Immune = UCataclysmSkillEffects::StunImmuneTag();
	float Blow = 0.0f;
	for (int32 Lane = 0; Lane < 5; ++Lane)
	{
		const bool bRows = Lane != 0;
		const bool bDown = Lane != 2;
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		const FVector At = Origin + FVector(2.0f * M, 0.0f, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* Target = EnemyAt(World, At);
		if (!TestTrue(TEXT("set-up: a user and an enemy"), User && Target))
		{
			return false;
		}
		if (bRows)
		{
			Wear(User, {{UCataclysmStrikeSkill::StrikeMoreToTheDownedPercentStat, 60.0f, MoltenCrushRowTags},
						{UCataclysmStrikeSkill::StrikeKeepsDownLongerSecondsStat, 2.0f, MoltenCrushRowTags}});
		}
		if (Lane == 3)
		{
			Set(Target, UCataclysmCombatAttributeSet::GetCrowdControlResistanceAttribute(), 50.0f);
		}
		if (Lane == 4)
		{
			Set(Target, UCataclysmCombatAttributeSet::GetEvasionAttribute(), 50.0f);
		}
		UCataclysmStrikeSkill* Crush = Grant<UCataclysmStrikeSkill>(User, ECataclysmAbilitySlot::Heavy, MoltenCrushCell,
																	MoltenCrushTags, TEXT("Molten Crush"), 300.0f);
		const auto KnockDown = [User, Target]()
		{
			return UCataclysmSkillEffects::ApplyKnockdown(User, Target, /*DurationSeconds=*/3.0f, /*DamageDealt=*/0.0f,
														  /*bKnockdownIsDesigned=*/true);
		};
		if (bDown && !TestTrue(TEXT("set-up: something else knocks it down"), KnockDown()))
		{
			return false;
		}
		const float DownFor = SecondsLeftOf(Target, Down);
		const float ImmuneFor = SecondsLeftOf(Target, Immune);
		{
			const CataclysmTestWorld::FScopedEvasionRoll Evasion(Lane == 4 ? 0.0f : 100.0f);
			if (!TestTrue(TEXT("set-up: Molten Crush is used"), UseAfresh(User, Crush, ECataclysmAbilitySlot::Heavy)))
			{
				return false;
			}
		}
		const float First = LostBy(Target);
		const float Moved = Apart(Target, At);
		const float DownAfter = SecondsLeftOf(Target, Down);
		const float ImmuneAfter = SecondsLeftOf(Target, Immune);
		AddInfo(FString::Printf(TEXT("MOLTEN CRUSH lane %d: lost %.1f, moved %.1f cm; down for %.2f s, then %.2f s; immune for "
									 "%.2f s, then %.2f s"),
								Lane, First, Moved, DownFor, DownAfter, ImmuneFor, ImmuneAfter));
		switch (Lane)
		{
		case 0:
			Blow = First;
			if (!TestTrue(TEXT("control: the blow lands"), Blow > 0.0f))
			{
				return false;
			}
			TestTrue(TEXT("control: it is knocked back"), Moved > 2.5f * M);
			TestEqual(TEXT("control: and is down no longer than it was"), DownAfter, 3.0f, 0.01f);
			TestEqual(TEXT("control: nor immune for longer"), ImmuneAfter, ImmuneFor, 0.01f);
			CataclysmTestWorld::RunClock(World, 3.1f);
			TestFalse(TEXT("control: it is up after its three seconds"), UCataclysmSkillEffects::IsKnockedDown(Target));
			break;
		case 1:
		{
			TestEqual(TEXT("AN ENEMY ON THE FLOOR TAKES 60% MORE"), First / Blow, 1.6f, 0.01f);
			TestTrue(TEXT("AND IS NOT KNOCKED BACK"), Moved < 5.0f);
			TestTrue(TEXT("it is set alight as anybody is"), Burns(Target));
			TestEqual(TEXT("IT STAYS DOWN TWO SECONDS LONGER"), DownAfter, 5.0f, 0.01f);
			TestEqual(TEXT("AND IS IMMUNE TO THE NEXT FOR TWO SECONDS LONGER"), ImmuneAfter, ImmuneFor + 2.0f, 0.01f);

			// THE SECOND CRUSH ON THE SAME KNOCKDOWN, in the same frame, so its fire has not ticked.
			if (!TestTrue(TEXT("set-up: Molten Crush is used again"), UseAfresh(User, Crush, ECataclysmAbilitySlot::Heavy)))
			{
				return false;
			}
			TestEqual(TEXT("A SECOND CRUSH ON THE SAME KNOCKDOWN TAKES NO MORE THAN AN ORDINARY ONE"),
					  (LostBy(Target) - First) / Blow, 1.0f, 0.01f);
			TestTrue(TEXT("and knocks it back"), Apart(Target, At) > 2.5f * M);
			TestEqual(TEXT("and keeps it down no longer"), SecondsLeftOf(Target, Down), 5.0f, 0.01f);

			CataclysmTestWorld::RunClock(World, 4.8f);
			TestTrue(TEXT("it is still down almost five seconds after it fell"),
					 UCataclysmSkillEffects::IsKnockedDown(Target));
			CataclysmTestWorld::RunClock(World, 0.4f);
			TestFalse(TEXT("and up after five"), UCataclysmSkillEffects::IsKnockedDown(Target));
			TestFalse(TEXT("and it cannot be knocked down again yet"), KnockDown());

			// AND A KNOCKDOWN LAID LATER IS ANOTHER ONE.
			CataclysmTestWorld::RunClock(World, 2.0f);
			Target->SetActorLocation(At);
			if (!TestTrue(TEXT("set-up: seven seconds after the first it is knocked down again"), KnockDown()))
			{
				return false;
			}
			const float Before = LostBy(Target);
			if (!TestTrue(TEXT("set-up: and struck again"), UseAfresh(User, Crush, ECataclysmAbilitySlot::Heavy)))
			{
				return false;
			}
			TestEqual(TEXT("THE NEXT KNOCKDOWN TAKES 60% MORE AGAIN"), (LostBy(Target) - Before) / Blow, 1.6f, 0.01f);
			TestEqual(TEXT("and lasts two seconds longer"), SecondsLeftOf(Target, Down), 5.0f, 0.01f);
			break;
		}
		case 2:
			TestEqual(TEXT("AN ENEMY ON ITS FEET IS STRUCK AS WITHOUT THE ROWS"), First / Blow, 1.0f, 0.01f);
			TestTrue(TEXT("and knocked back"), Moved > 2.5f * M);
			TestFalse(TEXT("and not knocked down"), UCataclysmSkillEffects::IsKnockedDown(Target));
			break;
		case 3:
			TestEqual(TEXT("set-up: half of its 3 seconds, by its resistance"), DownFor, 1.5f, 0.01f);
			TestEqual(TEXT("AND HALF OF THE TWO SECONDS IS ADDED"), DownAfter, 2.5f, 0.01f);
			TestEqual(TEXT("with the whole 60% more"), First / Blow, 1.6f, 0.01f);
			break;
		default:
		{
			TestEqual(TEXT("set-up: the blow is evaded"), First, 0.0f, 0.01f);
			TestEqual(TEXT("AN EVADED BLOW ADDS NOTHING"), DownAfter, 3.0f, 0.01f);
			// IT STILL EVADES HALF OF WHAT STRIKES IT, so the next use needs a fixed roll of its own.
			const CataclysmTestWorld::FScopedEvasionRoll Lands(100.0f);
			if (!TestTrue(TEXT("set-up: Molten Crush is used again"), UseAfresh(User, Crush, ECataclysmAbilitySlot::Heavy)))
			{
				return false;
			}
			TestEqual(TEXT("and the next, which lands, still deals the 60% more"), LostBy(Target) / Blow, 1.6f, 0.01f);
			TestEqual(TEXT("and still keeps it down"), SecondsLeftOf(Target, Down), 5.0f, 0.01f);
			break;
		}
		}
	}
	return true;
}

// ==========================================================================
// Emberpierce: DEM-DAG-H-1
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmberpierceWoundBurstsTest,
	"Cataclysm.FourthSkillEnchantment.EmberpiercesWoundBurstsTwoSecondsLaterWhereItsEnemyThenStandsOrDied",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "The wound Emberpierce leaves bursts 2 seconds later for 60%-80% of the stab's damage in a 2.5 meter radius":
 * `strike_wound_bursts_percent`, 60 here, and `strike_wound_burst_metres`, 2.5.
 *
 * The stabbed enemy stands 1.5 m ahead of the user and faces away, so the stab deals its 40% more; NEAR stands 2 m beyond it,
 * out of the stab's reach, FAR 4 m from it, and ASIDE 2 m from a place 20 m off. LANE 0, CONTROL, no rows: nobody but the
 * stabbed enemy loses anything. LANE 1, the rows: nothing 1.8 seconds after the stab; after 2 seconds NEAR has lost 60% of
 * what the stab took and burns, FAR nothing, and the stabbed enemy itself 60% again. LANE 2, the stabbed enemy has gone to
 * the place 20 m off: ASIDE is struck and NEAR is not. LANE 3, the stab killed it: the wound bursts where it died. LANE 4,
 * stabbed twice: two bursts. LANE 5, a free start stabs it, whose skill object is taken away in the same frame: it bursts all
 * the same. LANE 6, the stab is evaded: no wound.
 */
bool FCataclysmEmberpierceWoundBurstsTest::RunTest(const FString&)
{
	using namespace CataclysmFourthSkillEnchantmentTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	enum class EThen : uint8 { NoRows, Stands, GoesAway, Dies, StabbedTwice, StabbedByAFreeStart, Evades };
	struct FLane
	{
		const TCHAR* What;
		EThen Then;
		/** What NEAR and ASIDE lose, in stabs. */
		float Near;
		float Aside;
	};
	const FLane Lanes[] = {
		{TEXT("CONTROL without the rows"), EThen::NoRows, 0.0f, 0.0f},
		{TEXT("the stabbed enemy stands where it was"), EThen::Stands, 0.6f, 0.0f},
		{TEXT("it has gone 20 m away"), EThen::GoesAway, 0.0f, 0.6f},
		{TEXT("the stab killed it"), EThen::Dies, 0.6f, 0.0f},
		{TEXT("it is stabbed twice"), EThen::StabbedTwice, 1.2f, 0.0f},
		{TEXT("a free start stabs it"), EThen::StabbedByAFreeStart, 0.6f, 0.0f},
		{TEXT("it evades the stab"), EThen::Evades, 0.0f, 0.0f},
	};
	FCataclysmWeaponSkill Row;
	if (!TestTrue(TEXT("set-up: Emberpierce is found by its row's key"),
				  UCataclysmTriggeredSkill::FindSkillRowNamed(FName(TEXT("Demonic_Dagger_Heavy")), TEXT("Demonic"), Row)))
	{
		return false;
	}

	float Stab = 0.0f;
	float StabbedInTheControl = 0.0f;
	for (int32 Lane = 0; Lane < static_cast<int32>(UE_ARRAY_COUNT(Lanes)); ++Lane)
	{
		const FLane& This = Lanes[Lane];
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		const FVector At = Origin + FVector(1.5f * M, 0.0f, 0.0f);
		const FVector Away = At + FVector(0.0f, 20.0f * M, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* Stabbed = EnemyAt(World, At);
		ACataclysmEnemyCharacter* Near = EnemyAt(World, At + FVector(2.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* Far = EnemyAt(World, At + FVector(0.0f, 4.0f * M, 0.0f));
		ACataclysmEnemyCharacter* Aside = EnemyAt(World, Away + FVector(2.0f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: a user and four enemies"), User && Stabbed && Near && Far && Aside))
		{
			return false;
		}
		if (This.Then != EThen::NoRows)
		{
			Wear(User, {{UCataclysmStrikeSkill::StrikeWoundBurstsPercentStat, 60.0f, EmberpierceRowTags},
						{UCataclysmStrikeSkill::StrikeWoundBurstMetresStat, 2.5f, EmberpierceRowTags}});
		}
		if (This.Then == EThen::Dies)
		{
			Stabbed->SetHealth(10.0f);
		}
		if (This.Then == EThen::Evades)
		{
			Set(Stabbed, UCataclysmCombatAttributeSet::GetEvasionAttribute(), 50.0f);
		}

		const int32 HeldBefore = SystemOf(User)->GetActivatableAbilities().Num();
		if (This.Then == EThen::StabbedByAFreeStart)
		{
			if (!TestTrue(TEXT("set-up: Emberpierce is started free"), UCataclysmTriggeredSkill::Trigger(User, Row, At))
				|| !TestEqual(TEXT("set-up: and its skill has been taken away again"),
							  SystemOf(User)->GetActivatableAbilities().Num(), HeldBefore))
			{
				return false;
			}
		}
		else
		{
			UCataclysmStrikeSkill* Dagger = Grant<UCataclysmStrikeSkill>(
				User, ECataclysmAbilitySlot::Heavy, EmberpierceCell, EmberpierceTags, TEXT("Emberpierce"), 261.0f);
			const CataclysmTestWorld::FScopedEvasionRoll Evasion(This.Then == EThen::Evades ? 0.0f : 100.0f);
			for (int32 Time = 0; Time < (This.Then == EThen::StabbedTwice ? 2 : 1); ++Time)
			{
				if (!TestTrue(TEXT("set-up: Emberpierce is used"), UseAfresh(User, Dagger, ECataclysmAbilitySlot::Heavy)))
				{
					return false;
				}
			}
		}
		if (Lane == 0)
		{
			Stab = LostBy(Stabbed);
			if (!TestTrue(TEXT("control: the stab lands"), Stab > 0.0f))
			{
				return false;
			}
		}
		if (This.Then == EThen::Dies
			&& !TestTrue(TEXT("set-up: the stab killed it"),
						 !IsValid(Stabbed) || UCataclysmSkillEffects::IsDead(Stabbed)))
		{
			return false;
		}
		if (This.Then == EThen::GoesAway)
		{
			Stabbed->SetActorLocation(Away);
		}

		CataclysmTestWorld::RunClock(World, 1.8f);
		TestEqual(*FString::Printf(TEXT("%s: nothing has burst 1.8 seconds after the stab"), This.What),
				  LostBy(Near) + LostBy(Far) + LostBy(Aside), 0.0f, 0.01f);
		CataclysmTestWorld::RunClock(World, 0.3f);
		AddInfo(FString::Printf(TEXT("EMBERPIERCE lane %d, %s: a stab takes %.1f; near lost %.1f, far %.1f, aside %.1f"), Lane,
								This.What, Stab, LostBy(Near), LostBy(Far), LostBy(Aside)));
		TestEqual(*FString::Printf(TEXT("%s: WHAT THE ENEMY 2 M FROM WHERE IT WAS STABBED LOSES, IN STABS"), This.What),
				  LostBy(Near) / Stab, This.Near, 0.01f);
		TestEqual(*FString::Printf(TEXT("%s: AND THE ONE 2 M FROM THE PLACE 20 M AWAY"), This.What), LostBy(Aside) / Stab,
				  This.Aside, 0.01f);
		TestEqual(*FString::Printf(TEXT("%s: and one 4 m off loses nothing"), This.What), LostBy(Far), 0.0f, 0.01f);
		TestEqual(*FString::Printf(TEXT("%s: whoever the burst struck burns"), This.What), Burns(Near) || Burns(Aside),
				  This.Near + This.Aside > 0.0f);

		// THE STABBED ENEMY ITSELF, beside the control's: its own fire ticks as the burst lands, so to within one tick.
		if (Lane == 0)
		{
			StabbedInTheControl = LostBy(Stabbed);
		}
		else if (This.Then == EThen::Stands)
		{
			TestEqual(TEXT("AND THE STABBED ENEMY IS STRUCK BY ITS OWN WOUND"),
					  (LostBy(Stabbed) - StabbedInTheControl) / Stab, 0.6f, 0.1f);
		}
	}
	return true;
}

// ==========================================================================
// Molten Cleave: DEM-GAX-H-6
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMoltenCleaveFromItsSlagTest,
	"Cataclysm.FourthSkillEnchantment.MoltenCleaveSwingsFromEachPatchOfItsSlagAtWhomeverItDidNotReachForHalfOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Molten Cleave also swings from every patch of its own slag within 8 meters, dealing 50% damage to enemies the cleave
 * itself did not reach": `strike_from_own_ground_metres`, 8, and `strike_from_own_ground_percent`, 50.
 *
 * Two cleaves first, at nobody, leave two patches: one with its middle 2 m ahead of the first place, and one 3 m to the side
 * of that place. The third cleave is made 4 m to the other side, facing as the first. SLAG stands where both patches reach
 * and the cleave does not, BOTH where the cleave and a patch reach, OWN where only the cleave does, NOBODY'S where nothing
 * does. LANE 0, CONTROL, no rows: BOTH and OWN lose one blow each. LANE 1, the rows: SLAG loses half a blow, once, and burns,
 * and the others lose what they lost in lane 0; no patch more is left. LANE 2, the rows and the third cleave made 12 m to
 * the side, farther than 8 m from either patch: only OWN, beside it, is struck. Everything is read in the frame of the third
 * cleave, before any patch has burned anybody.
 */
bool FCataclysmMoltenCleaveFromItsSlagTest::RunTest(const FString&)
{
	using namespace CataclysmFourthSkillEnchantmentTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	struct FLane
	{
		const TCHAR* What;
		bool bRows;
		/** How far to the side the third cleave is made, in metres. */
		float ThirdAt;
		/** What each of the four loses, in blows: SLAG, BOTH, OWN, NOBODY'S. */
		float Lost[4];
	};
	const FLane Lanes[] = {
		{TEXT("CONTROL without the rows"), false, 4.0f, {0.0f, 1.0f, 1.0f, 0.0f}},
		{TEXT("two patches within 8 m"), true, 4.0f, {0.5f, 1.0f, 1.0f, 0.0f}},
		{TEXT("no patch within 8 m"), true, 12.0f, {0.0f, 0.0f, 1.0f, 0.0f}},
	};
	const TCHAR* const Names[4] = {TEXT("only the slag's swings reach"), TEXT("the cleave and the slag's reach"),
								   TEXT("only the cleave reaches"), TEXT("nothing reaches")};
	float Blow = 0.0f;
	int32 PatchesInTheControl = 0;
	for (int32 Lane = 0; Lane < static_cast<int32>(UE_ARRAY_COUNT(Lanes)); ++Lane)
	{
		const FLane& This = Lanes[Lane];
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		if (!TestNotNull(TEXT("set-up: a user"), User))
		{
			return false;
		}
		if (This.bRows)
		{
			Wear(User, {{UCataclysmStrikeSkill::StrikeFromOwnGroundMetresStat, 8.0f, MoltenCleaveRowTags},
						{UCataclysmStrikeSkill::StrikeFromOwnGroundPercentStat, 50.0f, MoltenCleaveRowTags}});
		}
		UCataclysmStrikeSkill* Cleave = Grant<UCataclysmStrikeSkill>(
			User, ECataclysmAbilitySlot::Heavy, MoltenCleaveCell, MoltenCleaveTags, TEXT("Molten Cleave"), 209.0f);
		const auto CleaveFrom = [User, Cleave](const FVector& Where, float Yaw)
		{
			User->SetActorLocationAndRotation(Where, FRotator(0.0f, Yaw, 0.0f));
			return UseAfresh(User, Cleave, ECataclysmAbilitySlot::Heavy);
		};
		if (!TestTrue(TEXT("set-up: the first cleave, along +X"), CleaveFrom(Origin, 0.0f))
			|| !TestTrue(TEXT("set-up: the second, along +Y from 5 m to the side"),
						 CleaveFrom(Origin + FVector(0.0f, -5.0f * M, 0.0f), 90.0f))
			|| !TestEqual(TEXT("set-up: they left two patches"), PatchesOf(World, User), 2))
		{
			return false;
		}

		const FVector Third = Origin + FVector(0.0f, This.ThirdAt * M, 0.0f);
		ACataclysmEnemyCharacter* const Stood[4] = {
			EnemyAt(World, Origin + FVector(3.4f * M, -1.5f * M, 0.0f)), EnemyAt(World, Origin + FVector(3.2f * M, 1.8f * M, 0.0f)),
			EnemyAt(World, Third + FVector(3.0f * M, 0.0f, 0.0f)), EnemyAt(World, Third + FVector(9.0f * M, 0.0f, 0.0f))};
		if (!TestTrue(TEXT("set-up: four enemies"), Stood[0] && Stood[1] && Stood[2] && Stood[3])
			|| !TestTrue(TEXT("set-up: the third cleave, along +X"), CleaveFrom(Third, 0.0f)))
		{
			return false;
		}
		const int32 Patches = PatchesOf(World, User);
		AddInfo(FString::Printf(TEXT("MOLTEN CLEAVE lane %d, %s: lost %.1f, %.1f, %.1f, %.1f; %d patches"), Lane, This.What,
								LostBy(Stood[0]), LostBy(Stood[1]), LostBy(Stood[2]), LostBy(Stood[3]), Patches));
		if (Lane == 0)
		{
			Blow = LostBy(Stood[2]);
			PatchesInTheControl = Patches;
			if (!TestTrue(TEXT("control: the cleave lands"), Blow > 0.0f))
			{
				return false;
			}
		}
		for (int32 Who = 0; Who < 4; ++Who)
		{
			TestEqual(*FString::Printf(TEXT("%s: WHAT THE ENEMY %s LOSES, IN BLOWS"), This.What, Names[Who]),
					  LostBy(Stood[Who]) / Blow, This.Lost[Who], 0.01f);
			TestEqual(*FString::Printf(TEXT("%s: and whether it burns, the enemy %s"), This.What, Names[Who]),
					  Burns(Stood[Who]), This.Lost[Who] > 0.0f);
		}
		if (Lane == 1)
		{
			TestEqual(TEXT("THE SLAG'S SWINGS LEAVE NO PATCH OF THEIR OWN"), Patches, PatchesInTheControl);
		}
	}
	return true;
}

// ==========================================================================
// Searing Hook: DEM-FST-H-1
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSearingHookToTheLastStrikerTest,
	"Cataclysm.FourthSkillEnchantment.SearingHookCarriesItsUserToTheEnemyThatLastHitThemAndStrikesThatOne",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Searing Hook strikes the enemy that last hit you, if you can see it within 10 meters, carrying you to it":
 * `strike_carries_you_to_last_striker_metres`, 10.
 *
 * The user faces +X with AHEAD 1.5 m in front; STRIKER stands behind them. LANE 0, CONTROL, no row: AHEAD is struck, and
 * the user stays. LANE 1, the row and STRIKER 6 m behind: the user stands beside it, faces it, and it is struck; AHEAD is
 * not. LANE 2, STRIKER within the hook's own reach, with another enemy nearer than it on the same side: nobody is carried,
 * the user turns, and STRIKER alone is struck. AND FIVE LANES IN WHICH THE HOOK IS THROWN AHEAD AS WITHOUT THE ROW: STRIKER
 * 12 m away; behind a wall; one that has only burned the user, since a tick is no hit; one after which AHEAD hit; one that
 * has died.
 */
bool FCataclysmSearingHookToTheLastStrikerTest::RunTest(const FString&)
{
	using namespace CataclysmFourthSkillEnchantmentTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	enum class EDoes : uint8 { Hits, OnlyBurns, HitsBeforeTheOther, HitsAndDies };
	struct FLane
	{
		const TCHAR* What;
		bool bRow;
		/** How far behind the user STRIKER stands, in metres. */
		float Behind;
		EDoes Does;
		bool bWall;
		/** Whether STRIKER is the enemy struck, rather than AHEAD; and whether the user was carried. */
		bool bStrikerStruck;
		bool bCarried;
	};
	const FLane Lanes[] = {
		{TEXT("CONTROL without the row"), false, 6.0f, EDoes::Hits, false, false, false},
		{TEXT("the last to hit stands 6 m behind"), true, 6.0f, EDoes::Hits, false, true, true},
		{TEXT("it stands within the hook's reach"), true, 1.8f, EDoes::Hits, false, true, false},
		{TEXT("it stands 12 m away"), true, 12.0f, EDoes::Hits, false, false, false},
		{TEXT("a wall stands between"), true, 6.0f, EDoes::Hits, true, false, false},
		{TEXT("it has only burned the user"), true, 6.0f, EDoes::OnlyBurns, false, false, false},
		{TEXT("the enemy ahead has hit since"), true, 6.0f, EDoes::HitsBeforeTheOther, false, false, false},
		{TEXT("it has died since"), true, 6.0f, EDoes::HitsAndDies, false, false, false},
	};
	for (int32 Lane = 0; Lane < static_cast<int32>(UE_ARRAY_COUNT(Lanes)); ++Lane)
	{
		const FLane& This = Lanes[Lane];
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		const FVector StrikerAt = Origin + FVector(-This.Behind * M, 0.0f, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* Ahead = EnemyAt(World, Origin + FVector(1.5f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* Striker = EnemyAt(World, StrikerAt);
		// NEARER THAN IT, AND IN THE SAME CONE, where the hook reaches it without a move.
		ACataclysmEnemyCharacter* Nearer =
			This.Behind < 2.5f ? EnemyAt(World, Origin + FVector(-1.2f * M, 0.3f * M, 0.0f)) : nullptr;
		if (!TestTrue(TEXT("set-up: a user and its enemies"), User && Ahead && Striker && (Nearer || This.Behind > 2.5f))
			|| (This.bWall
				&& !TestNotNull(TEXT("set-up: a wall"), WallAt(World, Origin + FVector(-3.0f * M, 0.0f, 0.0f)))))
		{
			return false;
		}
		if (This.bRow)
		{
			Wear(User, {{UCataclysmStrikeSkill::StrikeCarriesYouToLastStrikerMetresStat, 10.0f, SearingHookRowTags}});
		}
		UCataclysmStrikeSkill* Hook = Grant<UCataclysmStrikeSkill>(
			User, ECataclysmAbilitySlot::Heavy, SearingHookCell, SearingHookTags, TEXT("Searing Hook"), 287.0f);

		if (This.Does == EDoes::OnlyBurns)
		{
			if (!TestTrue(TEXT("set-up: it sets the user alight"), UCataclysmSkillEffects::ApplyBurn(Striker, User, 50.0f)))
			{
				return false;
			}
			CataclysmTestWorld::RunClock(World, 1.1f);
			if (!TestTrue(TEXT("set-up: and the fire has cost health"), LostBy(User) > 0.0f))
			{
				return false;
			}
		}
		else if (!TestTrue(TEXT("set-up: it lands a hit on the user"), LandAHitOn(Striker, User)))
		{
			return false;
		}
		if (This.Does == EDoes::HitsBeforeTheOther
			&& !TestTrue(TEXT("set-up: and then the enemy ahead does"), LandAHitOn(Ahead, User)))
		{
			return false;
		}
		if (This.Does == EDoes::HitsAndDies)
		{
			UCataclysmSkillEffects::MarkDead(Striker);
		}
		const float StrikerHad = LostBy(Striker);

		if (!TestTrue(TEXT("set-up: Searing Hook is used"), UseAfresh(User, Hook, ECataclysmAbilitySlot::Heavy)))
		{
			return false;
		}
		const float StrikerLost = LostBy(Striker) - StrikerHad;
		const float FromWhereItStood = Apart(User, StrikerAt);
		AddInfo(FString::Printf(TEXT("SEARING HOOK lane %d, %s: the last to hit lost %.1f, the enemy ahead %.1f; the user moved "
									 "%.1f cm and stands %.1f cm from where the other stood, facing %.2f"),
								Lane, This.What, StrikerLost, LostBy(Ahead), Apart(User, Origin), FromWhereItStood,
								User->GetActorForwardVector().X));
		TestEqual(*FString::Printf(TEXT("%s: WHETHER THE HOOK STRIKES THE LAST TO HIT ITS USER"), This.What),
				  StrikerLost > 0.0f, This.bStrikerStruck);
		TestEqual(*FString::Printf(TEXT("%s: and whether it strikes the enemy ahead"), This.What), LostBy(Ahead) > 0.0f,
				  !This.bStrikerStruck);
		if (Nearer)
		{
			TestEqual(*FString::Printf(TEXT("%s: AND NOT A NEARER ONE BESIDE IT"), This.What), LostBy(Nearer), 0.0f, 0.01f);
		}
		if (This.bCarried)
		{
			TestTrue(*FString::Printf(TEXT("%s: THE USER STANDS BESIDE IT"), This.What), FromWhereItStood < 1.5f * M);
		}
		else
		{
			TestEqual(*FString::Printf(TEXT("%s: and the user has not moved"), This.What), Apart(User, Origin), 0.0f, 1.0f);
		}
		TestEqual(*FString::Printf(TEXT("%s: and whether they have turned to it"), This.What),
				  User->GetActorForwardVector().X < -0.5f, This.bStrikerStruck);
	}
	return true;
}

// ==========================================================================
// Soul Lash: DTH-WHP-H-7
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSoulLashTearsNecrosisOutTest,
	"Cataclysm.FourthSkillEnchantment.SoulLashTearsYourNecrosisOutOfTheFirstEnemyAndLaysOneTwiceAsStrongOnTheNearestOther",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Your Soul Lash tears your Necrosis out of the first enemy it strikes and lays one twice as strong as the lash's own on the
 * nearest other enemy within 4 meters": `strike_moves_necrosis_metres`, 4.
 *
 * The lash strikes FIRST, 3 m ahead; NEAR stands 3 m beyond it and OTHER 3.8 m from it, both out of the lash's 5 m. A
 * Necrosis's strength is read off what its two ticks in the 2.1 seconds after the lash take. LANE 0, the row, and FIRST
 * carries none: the lash lays its own on it, which is the measure of the rest, and nothing on anybody else. LANE 1, CONTROL,
 * no row, FIRST carrying one of the user's at five times: it keeps that, the stronger, and NEAR has none. LANE 2, the row
 * and the same: the lash's own on FIRST, twice that on NEAR, none on OTHER. LANE 3, the row, and nobody within 4 m: nothing
 * is torn out. LANE 4, the row, and the Necrosis FIRST carries is another's: it stays, and NEAR has none. LANE 5, the row,
 * and the lash kills FIRST: NEAR has its Necrosis all the same.
 */
bool FCataclysmSoulLashTearsNecrosisOutTest::RunTest(const FString&)
{
	using namespace CataclysmFourthSkillEnchantmentTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	enum class EWhose : uint8 { Nobodys, TheUsers, Anothers };
	struct FLane
	{
		const TCHAR* What;
		bool bRow;
		EWhose Whose;
		/** Whether NEAR and OTHER stand 3 and 3.8 m from FIRST, within the row's 4, or 10 m and more from it. */
		bool bOthersNear;
		bool bKills;
		/** What the Necrosis on each takes, in the lash's own: FIRST, NEAR, OTHER. */
		float Takes[3];
	};
	const FLane Lanes[] = {
		{TEXT("none is carried"), true, EWhose::Nobodys, true, false, {1.0f, 0.0f, 0.0f}},
		{TEXT("CONTROL without the row"), false, EWhose::TheUsers, true, false, {5.0f, 0.0f, 0.0f}},
		{TEXT("the user's, five times as strong"), true, EWhose::TheUsers, true, false, {1.0f, 2.0f, 0.0f}},
		{TEXT("nobody stands within 4 m"), true, EWhose::TheUsers, false, false, {5.0f, 0.0f, 0.0f}},
		{TEXT("another's"), true, EWhose::Anothers, true, false, {5.0f, 0.0f, 0.0f}},
		{TEXT("the lash kills the first"), true, EWhose::TheUsers, true, true, {0.0f, 2.0f, 0.0f}},
	};
	const TCHAR* const Names[3] = {TEXT("the first enemy"), TEXT("the nearest other"), TEXT("the next nearest")};
	float LashsOwn = 0.0f;
	for (int32 Lane = 0; Lane < static_cast<int32>(UE_ARRAY_COUNT(Lanes)); ++Lane)
	{
		const FLane& This = Lanes[Lane];
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		const FVector FirstAt = Origin + FVector(3.0f * M, 0.0f, 0.0f);
		// 6 M MORE ALONG EACH AXIS, WHERE NOBODY IS TO BE WITHIN 4 OF FIRST.
		const FVector Further = This.bOthersNear ? FVector::ZeroVector : FVector(6.0f * M, 6.0f * M, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* Ally = UserAt(World, Origin + FVector(-20.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* const Stood[3] = {
			EnemyAt(World, FirstAt), EnemyAt(World, FirstAt + FVector(3.0f * M, 0.0f, 0.0f) + Further),
			EnemyAt(World, FirstAt + FVector(2.2f * M, 3.1f * M, 0.0f) + Further)};
		if (!TestTrue(TEXT("set-up: a user, an ally and three enemies"), User && Ally && Stood[0] && Stood[1] && Stood[2]))
		{
			return false;
		}
		if (This.bRow)
		{
			Wear(User, {{UCataclysmStrikeSkill::StrikeMovesNecrosisMetresStat, 4.0f, SoulLashRowTags}});
		}
		if (This.Whose != EWhose::Nobodys
			&& !TestTrue(TEXT("set-up: the first enemy carries a Necrosis five times as strong"),
						 Lay(This.Whose == EWhose::TheUsers ? User : Ally, Stood[0], TEXT("Necrosis"), 5.0f)))
		{
			return false;
		}
		if (This.bKills)
		{
			Stood[0]->SetHealth(10.0f);
		}
		UCataclysmStrikeSkill* Lash = Grant<UCataclysmStrikeSkill>(User, ECataclysmAbilitySlot::Heavy, SoulLashCell,
																   SoulLashTags, TEXT("Soul Lash"), 225.0f);
		if (!TestTrue(TEXT("set-up: Soul Lash is used"), UseAfresh(User, Lash, ECataclysmAbilitySlot::Heavy)))
		{
			return false;
		}
		const bool bFirstIsHere = IsValid(Stood[0]) && !UCataclysmSkillEffects::IsDead(Stood[0]);
		if (!TestEqual(TEXT("set-up: whether the lash killed the first enemy"), bFirstIsHere, !This.bKills)
			|| !TestTrue(TEXT("set-up: it struck the first enemy and nobody else"),
						 (!bFirstIsHere || LostBy(Stood[0]) > 0.0f) && LostBy(Stood[1]) + LostBy(Stood[2]) <= 0.0f))
		{
			return false;
		}

		float Before[3] = {};
		for (int32 Who = 0; Who < 3; ++Who)
		{
			Before[Who] = Who > 0 || bFirstIsHere ? LostBy(Stood[Who]) : 0.0f;
		}
		CataclysmTestWorld::RunClock(World, 2.1f);
		float Took[3] = {};
		for (int32 Who = 0; Who < 3; ++Who)
		{
			Took[Who] = Who > 0 || bFirstIsHere ? LostBy(Stood[Who]) - Before[Who] : 0.0f;
		}
		AddInfo(FString::Printf(TEXT("SOUL LASH lane %d, %s: Necrosis took %.2f, %.2f, %.2f"), Lane, This.What, Took[0],
								Took[1], Took[2]));
		if (Lane == 0)
		{
			LashsOwn = Took[0];
			if (!TestTrue(TEXT("set-up: the lash's own Necrosis has ticked"), LashsOwn > 0.0f))
			{
				return false;
			}
		}
		for (int32 Who = 0; Who < 3; ++Who)
		{
			TestEqual(*FString::Printf(TEXT("%s: HOW STRONG THE NECROSIS ON %s IS, IN THE LASH'S OWN"), This.What, Names[Who]),
					  Took[Who] / LashsOwn, This.Takes[Who], 0.02f);
		}
	}
	return true;
}

// ==========================================================================
// Backswing: DEM-GS-H-2
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBackswingWalkTest,
	"Cataclysm.FourthSkillEnchantment.BackswingLetsItsUserWalkAt30PercentWhileItIsHeldAndAFullHoldTakesThreeSeconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "You can walk at 30% speed while holding Backswing, but a full hold takes 3 seconds": `hold_walk_speed_percent`, 30, and
 * `shape_charge_time`, one second more.
 *
 * A PLAYER HOLDS IT, since only a player's walking speed has the slow of a use in it. Each lane is a world of its own, with
 * one enemy 2.5 m in front. WHAT THE MOVEMENT GATE ASKS is tested (`HoldStopsWalking`); that the step is then taken is not,
 * because no automation test has a player controller. The figure read is the percent the swing landed for, since the weapon
 * a player starts with adds its own bonus to what the enemy loses. A TIMER FIRES UP TO 0.1 S LATE in a test world, so what
 * a full hold takes is read 0.2 s before and 0.2 s after.
 */
bool FCataclysmBackswingWalkTest::RunTest(const FString&)
{
	using namespace CataclysmFourthSkillEnchantmentTest;

	struct FLane
	{
		const TCHAR* What;
		bool bRow;
		/** Whether the user also holds "your movement speed cannot be reduced". */
		bool bSpeedKept;
		/** Whether the slow of the use is ended while the swing is held, as a movement skill's press ends it. */
		bool bMovementPress;
		/** When the key comes up, in seconds after the press; below nought for never. */
		float LetGoAfter;
		/** The walking speed as a share of the whole: held, held after the movement skill's press, and after the swing. */
		float Held;
		float HeldAfterThePress;
		float After;
		/** What the swing lands for: 191% at once, rising to 382%. */
		float Percent;
	};
	const FLane Lanes[] = {
		{TEXT("CONTROL without the row"), false, false, true, -1.0f, 0.7f, 1.0f, 1.0f, 382.0f},
		{TEXT("held whole"), true, false, true, -1.0f, 0.3f, 0.3f, 1.0f, 382.0f},
		{TEXT("let go after 2 s"), true, false, false, 2.0f, 0.3f, 0.3f, 1.0f, 318.3f},
		{TEXT("let go at once, its use still running"), true, false, false, 0.0f, 0.3f, 0.3f, 0.7f, 191.0f},
		{TEXT("nothing may lower its speed"), true, true, false, -1.0f, 1.0f, 1.0f, 1.0f, 382.0f},
	};
	for (const FLane& This : Lanes)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("set-up: a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		TArray<FRow> Rows;
		if (This.bRow)
		{
			Rows.Add({UCataclysmStrikeSkill::HoldWalkSpeedPercentStat, 30.0f, BackswingRowTags});
			Rows.Add({TEXT("shape_charge_time"), 1.0f, BackswingRowTags});
		}
		if (This.bSpeedKept)
		{
			Rows.Add({ACataclysmPlayerCharacter::MovementSpeedReductionSuppressedStat, 1.0f, TEXT("")});
		}
		const FWalkingPlayer User(World, Rows);
		ACataclysmEnemyCharacter* Enemy = EnemyAt(World, FVector(2.5f * M, 0.0f, 0.0f));
		UCataclysmStrikeSkill* Swing = User.IsReady()
			? Grant<UCataclysmStrikeSkill>(User.Character, ECataclysmAbilitySlot::Heavy, BackswingCell, BackswingTags,
										   TEXT("Backswing"), 191.0f)
			: nullptr;
		const auto Say = [&This](const TCHAR* What) { return FString::Printf(TEXT("%s: %s"), This.What, What); };
		if (!TestTrue(Say(TEXT("set-up: a player, an enemy and the swing")), Enemy && Swing)
			|| !TestEqual(Say(TEXT("set-up: it walks at its whole speed")), User.WalkShare(), 1.0f, 0.001f)
			|| !TestTrue(Say(TEXT("set-up: the key goes down")), UseAfresh(User.Character, Swing, ECataclysmAbilitySlot::Heavy))
			|| !TestTrue(Say(TEXT("set-up: the swing is held")), Swing->IsHoldingASwing()))
		{
			return false;
		}

		TestEqual(Say(TEXT("whether the hold stops its user walking")),
				  UCataclysmStrikeSkill::HoldStopsWalking(User.Character), !This.bRow);
		TestEqual(Say(TEXT("the share of its speed it has while holding")), User.WalkShare(), This.Held, 0.001f);
		TestEqual(Say(TEXT("what keeps pace with it goes at its whole speed")), User.Character->WalkSpeedToKeepPaceWithCm(),
				  WalksAt * M, 0.1f);
		if (This.bMovementPress)
		{
			User.System->EndTheSkillUseSlow();
			TestEqual(Say(TEXT("and once a movement skill's press has ended the slow of the use")), User.WalkShare(),
					  This.HeldAfterThePress, 0.001f);
		}

		if (This.LetGoAfter >= 0.0f)
		{
			if (This.LetGoAfter > 0.0f)
			{
				CataclysmTestWorld::RunClock(World, This.LetGoAfter);
			}
			TestTrue(Say(TEXT("it is still held when the key comes up")), Swing->IsHoldingASwing());
			Swing->ReleaseTheSwing();
		}
		else
		{
			CataclysmTestWorld::RunClock(World, (This.bRow ? 3.0f : 2.0f) - 0.2f);
			TestTrue(Say(TEXT("0.2 s before a full hold it is still held")), Swing->IsHoldingASwing());
			CataclysmTestWorld::RunClock(World, 0.4f);
		}
		TestFalse(Say(TEXT("it is held no longer")), Swing->IsHoldingASwing());
		TestFalse(Say(TEXT("and stops nobody walking")), UCataclysmStrikeSkill::HoldStopsWalking(User.Character));
		// A HOLD OF 2 S IS MEASURED ON THE CLOCK, whose step is 0.05 s: 3.2 of these percent.
		TestEqual(Say(TEXT("what the swing landed for")), Swing->ReleasedAtPercent, This.Percent, 7.0f);
		TestTrue(Say(TEXT("and it struck the enemy")), LostBy(Enemy) > 0.0f);
		TestEqual(Say(TEXT("the share of its speed it has after the swing")), User.WalkShare(), This.After, 0.001f);
	}
	return true;
}

// ==========================================================================
// Compel: DEM-STF-H-2
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCompelArcsOnTest,
	"Cataclysm.FourthSkillEnchantment.CompelsLanceArcsFromEnemyToEnemyWithin6MetresAndTheCreaturesStrikeThemInTurn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Compel's lance arcs on to 2-3 more enemies within 6 meters, and your minions split their strike between all of them":
 * `projectile_arcs_on_to`, 2 to 3, and `projectile_arcs_on_metres`, 6.
 *
 * Each lane: the lance lands 14 m ahead, on A. B stands 4 m to A's one side, C 5 m further that way and 9 m from A, D 5 m
 * further still. E stands 5.3 m to A's other side: within 6 m of the first enemy and never struck, because the lance goes to
 * the nearest, B, and on from there. The user's imps stand 30 m behind it. WHAT IS READ is each enemy's loss in the lance's
 * own blow and in one imp's blow, both measured in the first two lanes.
 */
bool FCataclysmCompelArcsOnTest::RunTest(const FString&)
{
	using namespace CataclysmFourthSkillEnchantmentTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);
	const CataclysmTestWorld::FScopedEvasionRoll NeverEvaded(100.0f);

	struct FLane
	{
		const TCHAR* What;
		/** What `projectile_arcs_on_to` is given, nought for no row. */
		float ArcsTo;
		bool bOneEnemyAUse;
		int32 Imps;
		/** Whether A dies of the lance's blow. */
		bool bFirstDies;
		/** Whether the lance strikes A to E, and how many imps' blows each takes. */
		bool bStruck[5];
		int32 ImpBlows[5];
	};
	const FLane Lanes[] = {
		{TEXT("two arcs and no creature"), 2.0f, false, 0, false, {true, true, true, false, false}, {0, 0, 0, 0, 0}},
		{TEXT("CONTROL without the row, three imps"), 0.0f, false, 3, false, {true, false, false, false, false},
		 {3, 0, 0, 0, 0}},
		{TEXT("two arcs and three imps"), 2.0f, false, 3, false, {true, true, true, false, false}, {1, 1, 1, 0, 0}},
		{TEXT("three arcs and three imps"), 3.0f, false, 3, false, {true, true, true, true, false}, {1, 1, 1, 0, 0}},
		{TEXT("the first enemy dies of the lance"), 2.0f, false, 3, true, {true, true, true, false, false},
		 {0, 2, 1, 0, 0}},
		{TEXT("each skill hits at most one enemy a use"), 2.0f, true, 3, false, {true, false, false, false, false},
		 {3, 0, 0, 0, 0}},
	};
	const TCHAR* const Names[] = {TEXT("A"), TEXT("B"), TEXT("C"), TEXT("D"), TEXT("E")};
	const float Beside[] = {0.0f, 4.0f, 9.0f, 14.0f, -5.3f};

	float LancesOwn = 0.0f;
	float AnImpsOwn = 0.0f;
	for (int32 Lane = 0; Lane < UE_ARRAY_COUNT(Lanes); ++Lane)
	{
		const FLane& This = Lanes[Lane];
		const auto Say = [&This](const TCHAR* What) { return FString::Printf(TEXT("%s: %s"), This.What, What); };
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		const FVector Aim = Origin + FVector(14.0f * M, 0.0f, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* Enemies[5] = {};
		bool bAllThere = User != nullptr;
		for (int32 Who = 0; Who < 5; ++Who)
		{
			Enemies[Who] = EnemyAt(World, Aim + FVector(0.0f, Beside[Who] * M, 0.0f));
			bAllThere &= Enemies[Who] != nullptr;
		}
		for (int32 Each = 0; bAllThere && Each < This.Imps; ++Each)
		{
			bAllThere &= ImpAt(User, Origin + FVector(-30.0f * M, 3.0f * M * Each, 0.0f)) != nullptr;
		}
		if (!TestTrue(Say(TEXT("set-up: a user, five enemies and its imps")), bAllThere))
		{
			return false;
		}
		if (This.bFirstDies)
		{
			Enemies[0]->SetHealth(1.0f);
		}
		if (This.ArcsTo > 0.0f)
		{
			Wear(User, {{UCataclysmProjectileSkill::ProjectileArcsOnToStat, This.ArcsTo, CompelRowTags},
						{UCataclysmProjectileSkill::ProjectileArcsOnMetresStat, 6.0f, CompelRowTags},
						{UCataclysmAbilitySystemComponent::OneEnemyPerUseStat, This.bOneEnemyAUse ? 1.0f : 0.0f,
						 TEXT("")}});
		}
		UCataclysmProjectileSkill* Compel = Grant<UCataclysmProjectileSkill>(
			User, ECataclysmAbilitySlot::Heavy, CompelCell, CompelTags, TEXT("Compel"), 195.0f);
		if (!TestTrue(Say(TEXT("set-up: Compel is used")),
					  UseAfreshAt(User, Compel, ECataclysmAbilitySlot::Heavy, Aim)))
		{
			return false;
		}
		for (int32 Steps = 0; Compel->IsActive() && Steps < 40; ++Steps)
		{
			CataclysmTestWorld::RunClock(World, 0.05f);
		}

		TestEqual(Say(TEXT("how many creatures were ordered to strike")), Compel->CommandedStrikes, This.Imps);
		// DEAD BY ITS OWN MARK, AND NOT BY `IsValid` ALONE: the game takes a dead enemy away some time after it died.
		TestEqual(Say(TEXT("whether the first enemy is dead")),
				  !IsValid(Enemies[0]) || UCataclysmSkillEffects::IsDead(Enemies[0]), This.bFirstDies);
		float Lost[5] = {};
		for (int32 Who = 0; Who < 5; ++Who)
		{
			Lost[Who] = IsValid(Enemies[Who]) ? LostBy(Enemies[Who]) : 0.0f;
		}
		AddInfo(FString::Printf(TEXT("COMPEL, %s: A lost %.2f, B %.2f, C %.2f, D %.2f, E %.2f"), This.What, Lost[0],
								Lost[1], Lost[2], Lost[3], Lost[4]));
		if (Lane == 0)
		{
			LancesOwn = Lost[0];
		}
		else if (Lane == 1)
		{
			AnImpsOwn = (Lost[0] - LancesOwn) / 3.0f;
		}
		if (!TestTrue(Say(TEXT("set-up: the lance's own blow, and an imp's once measured")),
					  LancesOwn > 0.0f && (Lane == 0 || AnImpsOwn > 0.0f)))
		{
			return false;
		}
		for (int32 Who = This.bFirstDies ? 1 : 0; Who < 5; ++Who)
		{
			const float Expected = (This.bStruck[Who] ? LancesOwn : 0.0f) + AnImpsOwn * This.ImpBlows[Who];
			TestEqual(*FString::Printf(TEXT("%s: WHAT %s LOST, the lance's whole blow if struck and each imp's sent to it"),
									   This.What, Names[Who]),
					  Lost[Who], Expected, 0.1f);
			TestEqual(*FString::Printf(TEXT("%s: whether %s burns"), This.What, Names[Who]), Burns(Enemies[Who]),
					  This.bStruck[Who]);
		}
	}
	return true;
}

// ==========================================================================
// Marrow Lance: DTH-STF-H-1
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMarrowLanceMinionsLancesTest,
	"Cataclysm.FourthSkillEnchantment.EachMinionMarrowLanceDetonatesDrivesALanceAtTheNearestEnemyNoLanceHasStruck",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Every minion your Marrow Lance detonates drives an 8 meter bone lance of its own at the nearest enemy no lance has struck;
 * those lances detonate no more minions": `detonated_minions_lance_metres`, 8.
 *
 * Each lane: the lance is thrown along +X and flies its 14 m. ON THE LINE an enemy stands 12 m along, and the user's imps 5 m
 * and 7 m along, each of whose blast reaches 3 m. ASIDE one enemy stands 5 m to the left of the first imp and another
 * 7.2 m to its left, both on the way of a lance driven at the nearer; one stands 6 m to the right of the second imp; one 12.5 m
 * to the left, past where a driven lance ends. A third imp stands 3 m to the left of the first, on that lance's way. Whichever
 * of the two imps goes off first, the same enemies are struck. WHAT IS READ is each enemy's loss in the thrown lance's own
 * blow, measured on the enemy on its line.
 */
bool FCataclysmMarrowLanceMinionsLancesTest::RunTest(const FString&)
{
	using namespace CataclysmFourthSkillEnchantmentTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);
	const CataclysmTestWorld::FScopedEvasionRoll NeverEvaded(100.0f);

	struct FLane
	{
		const TCHAR* What;
		bool bRow;
		/** Whether the user also holds the skill's other enchantment: 5 shards where a lance ends, at 40% each. */
		bool bSplinters;
		bool bSecondImp;
		/** Whether the enemies aside stand there at all. */
		bool bEnemiesAside;
		/** How many projectiles the use fires in all, and the share of the lance's blow each of the four aside takes. */
		int32 Shots;
		float Takes[4];
	};
	const FLane Lanes[] = {
		{TEXT("CONTROL without the row"), false, false, true, true, 1, {0.0f, 0.0f, 0.0f, 0.0f}},
		{TEXT("two imps detonated"), true, false, true, true, 3, {1.0f, 1.0f, 1.0f, 0.0f}},
		{TEXT("nobody left to strike"), true, false, true, false, 1, {0.0f, 0.0f, 0.0f, 0.0f}},
		{TEXT("one imp, and the lance also splinters"), true, true, false, true, 12, {1.0f, 1.0f, 0.0f, 0.4f}},
	};
	const TCHAR* const Names[] = {TEXT("the nearer on the left"), TEXT("the one behind it"), TEXT("the one on the right"),
								  TEXT("the one past the driven lance's end")};
	const FVector Aside[] = {FVector(5.0f * M, 5.0f * M, 0.0f), FVector(5.0f * M, 7.2f * M, 0.0f),
							 FVector(7.0f * M, -6.0f * M, 0.0f), FVector(5.0f * M, 12.5f * M, 0.0f)};

	for (int32 Lane = 0; Lane < UE_ARRAY_COUNT(Lanes); ++Lane)
	{
		const FLane& This = Lanes[Lane];
		const auto Say = [&This](const TCHAR* What) { return FString::Printf(TEXT("%s: %s"), This.What, What); };
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* OnTheLine = EnemyAt(World, Origin + FVector(12.0f * M, 0.0f, 0.0f));
		ACataclysmMinion* First = User ? ImpAt(User, Origin + FVector(5.0f * M, 0.0f, 0.0f)) : nullptr;
		ACataclysmMinion* Second =
			User && This.bSecondImp ? ImpAt(User, Origin + FVector(7.0f * M, 0.0f, 0.0f)) : nullptr;
		ACataclysmMinion* OnADrivenLancesWay =
			User ? ImpAt(User, Origin + FVector(5.0f * M, 3.0f * M, 0.0f)) : nullptr;
		if (!TestTrue(Say(TEXT("set-up: a user, an enemy and its imps")),
					  User && OnTheLine && First && (Second || !This.bSecondImp) && OnADrivenLancesWay))
		{
			return false;
		}
		ACataclysmEnemyCharacter* Enemies[4] = {};
		for (int32 Who = 0; This.bEnemiesAside && Who < 4; ++Who)
		{
			Enemies[Who] = EnemyAt(World, Origin + Aside[Who]);
			if (!TestNotNull(Say(Names[Who]), Enemies[Who]))
			{
				return false;
			}
		}
		for (ACataclysmMinion* Imp : {First, Second, OnADrivenLancesWay})
		{
			if (Imp)
			{
				Imp->RecordExplosionRadius(3.0f * M);
			}
		}
		if (This.bRow)
		{
			Wear(User, {{UCataclysmProjectileSkill::DetonatedMinionsLanceMetresStat, 8.0f, MarrowLanceRowTags},
						{UCataclysmProjectileSkill::ProjectileSplintersAtEndStat, This.bSplinters ? 5.0f : 0.0f,
						 MarrowLanceRowTags},
						{UCataclysmProjectileSkill::ProjectileSplinterDamageStat, This.bSplinters ? 40.0f : 0.0f,
						 MarrowLanceRowTags}});
		}
		UCataclysmProjectileSkill* Lance = Grant<UCataclysmProjectileSkill>(
			User, ECataclysmAbilitySlot::Heavy, MarrowLanceCell, MarrowLanceTags, TEXT("Marrow Lance"), 143.0f);
		if (!TestTrue(Say(TEXT("set-up: Marrow Lance is used")),
					  UseAfreshAt(User, Lance, ECataclysmAbilitySlot::Heavy, Origin + FVector(20.0f * M, 0.0f, 0.0f))))
		{
			return false;
		}
		for (int32 Steps = 0; !Lance->InFlight && Lance->IsActive() && Steps < 40; ++Steps)
		{
			CataclysmTestWorld::RunClock(World, 0.05f);
		}
		ACataclysmProjectile* Thrown = Lance->InFlight.Get();
		if (!TestNotNull(Say(TEXT("set-up: the lance is in the air")), Thrown))
		{
			return false;
		}
		for (int32 Steps = 0; !Thrown->bFinished && Steps < 600; ++Steps)
		{
			Thrown->Step(1.0f / 60.0f);
		}
		TestFalse(Say(TEXT("set-up: the imp 5 m along its line went off")), IsValid(First));
		TestFalse(Say(TEXT("set-up: and the one 7 m along, when there was one")), IsValid(Second));
		TestEqual(Say(TEXT("whether the use still runs once the thrown lance has finished")), Lance->IsActive(),
				  This.Shots > 1);

		FlyEveryShotOf(World, User);
		const TArray<ACataclysmProjectile*> Shots = ShotsOf(World, User);
		const float LancesOwn = LostBy(OnTheLine);
		AddInfo(FString::Printf(TEXT("MARROW LANCE, %s: %d projectiles; the enemy on the line lost %.2f; aside lost %.2f, "
									 "%.2f, %.2f and %.2f"),
								This.What, Shots.Num(), LancesOwn, Enemies[0] ? LostBy(Enemies[0]) : 0.0f,
								Enemies[1] ? LostBy(Enemies[1]) : 0.0f, Enemies[2] ? LostBy(Enemies[2]) : 0.0f,
								Enemies[3] ? LostBy(Enemies[3]) : 0.0f));
		if (!TestTrue(Say(TEXT("set-up: the thrown lance struck the enemy on its line")), LancesOwn > 0.0f))
		{
			return false;
		}
		TestEqual(Say(TEXT("HOW MANY PROJECTILES THE USE FIRED")), Shots.Num(), This.Shots);
		TestFalse(Say(TEXT("and it ends when the last has finished")), Lance->IsActive());
		TestTrue(Say(TEXT("THE IMP ON A DRIVEN LANCE'S WAY STANDS")), IsValid(OnADrivenLancesWay));
		TestEqual(Say(TEXT("how many imps went off in all")), Lance->MinionsDetonated, This.bSecondImp ? 2 : 1);
		for (int32 Who = 0; This.bEnemiesAside && Who < 4; ++Who)
		{
			TestEqual(*FString::Printf(TEXT("%s: WHAT %s LOST, in the thrown lance's own blow"), This.What, Names[Who]),
					  LostBy(Enemies[Who]) / LancesOwn, This.Takes[Who], 0.005f);
			TestEqual(*FString::Printf(TEXT("%s: whether %s carries Necrosis"), This.What, Names[Who]),
					  Carries(Enemies[Who], TEXT("Necrosis")), This.Takes[Who] > 0.0f);
		}
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
