// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Character/CataclysmClassStats.h"
#include "Character/CataclysmCorruptedStalkerCharacter.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmPassiveTree.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmPlayerClassStats.h"
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmItem.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestSwings.h"
#include "Tests/CataclysmTestWorld.h"
#include "AbilitySystemComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameplayTagsManager.h"
#include "HAL/IConsoleManager.h"
#include "Misc/ScopeExit.h"

/**
 * The six Corrupted Stalker entries issue #2580 authored, one for each of Death, Pestilence, Famine, Celestial, Chaos
 * and Void, and the 36 Weapon Skills rows they wear. Ruled by the owner on 2026-11-17.
 *
 * THREE THINGS ARE SHOWN. Each entry is what `docs/DECISIONS.md` says it is: its weapon, its class's own line or the
 * shared `Default` one, no passives, the eighteen pieces. Each wears its six skills through
 * `UCataclysmWeaponSkills::SkillsFor`, one in each slot of the brain's order, and a Stalker of each type chooses and
 * casts each of them. And the key behaviours the rows rely on, each on the generated row itself: the Death heavy's
 * Necrosis lands on the player, the Chaos support lays one of its two curses a pulse, and the Void and Celestial auras
 * move a target as their sentences say under the five-second halving rule.
 *
 * WRITTEN WITHOUT A BUILD, COMPILED IN PHASE 2. Every figure is reasoned from the code and the rows, and the run that
 * proves them is registered in `docs/DECISIONS.md` before it happens. Every test here reads the generated
 * `DT_WeaponSkills` asset, so the window must rebuild it first.
 */
namespace CataclysmStalkerEntryTest
{
	constexpr float M = 100.0f;
	using Slot = ECataclysmAbilitySlot;

	/**
	 * One authored entry as `docs/DECISIONS.md` records it, and its six skill names in the brain's order. ITS CLASS LINE
	 * is its class's own where the class has one, the Shadow's for Death and the Singularity's for Void since 2026-12-21,
	 * and the shared `Default` where it has none.
	 */
	struct FExpectedEntry
	{
		const TCHAR* DamageType;
		const TCHAR* Name;
		const TCHAR* WeaponType;
		const TCHAR* WeaponBase;
		const TCHAR* ClassName;
		const TCHAR* Skills[6]; // aura, support, movement, ultimate, heavy, special
	};

	const TArray<FExpectedEntry>& TheSixKitEntries()
	{
		static const TArray<FExpectedEntry> Six = {
			{TEXT("Death"), TEXT("Morwen the Gravewalker"), TEXT("Dagger"), TEXT("Weapon_Dagger"), TEXT("Shadow"),
			 {TEXT("Pall of Ending"), TEXT("Grave Shroud"), TEXT("Veilstep"), TEXT("Reaping Hour"), TEXT("Gravepoint"),
			  TEXT("Wraith Knife")}},
			{TEXT("Pestilence"), TEXT("Oswin the Carrier"), TEXT("Fist"), TEXT("Weapon_Fist"), TEXT("Default"),
			 {TEXT("Miasma"), TEXT("Fevered Blood"), TEXT("Retch Rush"), TEXT("Pandemic"), TEXT("Septic Hook"),
			  TEXT("Bile Flask")}},
			{TEXT("Famine"), TEXT("Hesk the Starveling"), TEXT("Sword"), TEXT("Weapon_Sword"), TEXT("Default"),
			 {TEXT("Gnawing Want"), TEXT("Blood Hunger"), TEXT("Lean Lunge"), TEXT("The Lean Years"), TEXT("Hollow Cut"),
			  TEXT("Tithe of Want")}},
			{TEXT("Celestial"), TEXT("Aurel the Unbowed"), TEXT("Warhammer"), TEXT("Weapon_Warhammer"), TEXT("Default"),
			 {TEXT("Exposing Light"), TEXT("Aegis of Dawn"), TEXT("Descent"), TEXT("Heaven's Verdict"), TEXT("Sentence"),
			  TEXT("Hammer of Dawn")}},
			{TEXT("Chaos"), TEXT("Tamsin the Unreasoning"), TEXT("Whip"), TEXT("Weapon_Whip"), TEXT("Default"),
			 {TEXT("Unreason"), TEXT("Coin of Misrule"), TEXT("Lurch"), TEXT("Pandemonium"), TEXT("Wild Lash"),
			  TEXT("Hex of Discord")}},
			{TEXT("Void"), TEXT("Ysolde the Starless"), TEXT("Greatsword"), TEXT("Weapon_Greatsword"), TEXT("Singularity"),
			 {TEXT("Undertow"), TEXT("Swallowed Light"), TEXT("Fall Inward"), TEXT("Collapse"), TEXT("Erasure"),
			  TEXT("Dark Star")}},
		};
		return Six;
	}

	/** The entry for a damage type, or an empty one. */
	FCataclysmStalkerEntry EntryOf(const TCHAR* DamageType)
	{
		for (const FCataclysmStalkerEntry& Entry : ACataclysmCorruptedStalkerCharacter::Entries())
		{
			if (Entry.DamageType == FName(DamageType))
			{
				return Entry;
			}
		}
		return FCataclysmStalkerEntry();
	}

	/** One generated row's skill, by its weapon type, damage type and designed slot, or an empty one. */
	FCataclysmWeaponSkill RowSkill(const TCHAR* WeaponType, const TCHAR* DamageType, Slot In)
	{
		for (const FCataclysmWeaponSkill& Skill :
			 UCataclysmWeaponSkills::SkillsFor(UCataclysmWeaponSkills::LoadGeneratedTable(), WeaponType, DamageType))
		{
			if (UCataclysmWeaponSkills::DesignedSlotOf(Skill) == In)
			{
				return Skill;
			}
		}
		return FCataclysmWeaponSkill();
	}

	int32 ChoiceIndexOf(Slot In)
	{
		return ACataclysmCorruptedStalkerCharacter::ChoiceOrder().IndexOfByKey(In);
	}

	/** A Corrupted Stalker of the monsters' team at `Where`, wearing `Entry` at tier 4 on seed 2, or null. */
	ACataclysmCorruptedStalkerCharacter* AStalkerWearing(UWorld* World, const FCataclysmStalkerEntry& Entry,
														 const FVector& Where)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmCorruptedStalkerCharacter* Stalker = World->SpawnActor<ACataclysmCorruptedStalkerCharacter>(
			ACataclysmCorruptedStalkerCharacter::StaticClass(), Where, FRotator::ZeroRotator, Params);
		if (!Stalker)
		{
			return nullptr;
		}
		Stalker->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
		FRandomStream Stream(2);
		return Stalker->WearTheBuild(Entry, /*DifficultyTier=*/4, Stream) ? Stalker : nullptr;
	}

	float Read(const AActor* Actor, const FGameplayAttribute& Attribute)
	{
		const UAbilitySystemComponent* Abilities = UCataclysmTargeting::AbilitySystemOf(Actor);
		return Abilities && Abilities->HasAttributeSetForAttribute(Attribute) ? Abilities->GetNumericAttribute(Attribute)
																			   : 0.0f;
	}

	void Write(AActor* Actor, const FGameplayAttribute& Attribute, float Value)
	{
		if (UAbilitySystemComponent* Abilities = UCataclysmTargeting::AbilitySystemOf(Actor))
		{
			Abilities->SetNumericAttributeBase(Attribute, Value);
		}
	}

	/** Its mana and health as shares of their maxima, and its Fervour out of 100: the brain's three conditions. */
	void StalkerAt(ACataclysmCorruptedStalkerCharacter* Stalker, float ManaShare, float HealthShare, float Fervour)
	{
		using Vital = UCataclysmVitalAttributeSet;
		using Resource = UCataclysmClassResourceAttributeSet;
		Write(Stalker, Vital::GetManaAttribute(), Read(Stalker, Vital::GetMaxManaAttribute()) * ManaShare);
		Write(Stalker, Vital::GetHealthAttribute(), Read(Stalker, Vital::GetMaxHealthAttribute()) * HealthShare);
		Write(Stalker, Resource::GetMaxClassResourceAttribute(), 100.0f);
		Write(Stalker, Resource::GetClassResourceAttribute(), Fervour);
	}

	/** A player character on its own player state and controller, possessed as the running game wires one. */
	ACataclysmPlayerCharacter* APlayerAt(UWorld* World, const FVector& Where)
	{
		ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
		APlayerController* Controller = World->SpawnActor<APlayerController>();
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmPlayerCharacter* Character = World->SpawnActor<ACataclysmPlayerCharacter>(
			ACataclysmPlayerCharacter::StaticClass(), Where, FRotator::ZeroRotator, Params);
		if (!State || !Controller || !Character)
		{
			return nullptr;
		}
		Controller->SetPlayerState(State);
		Controller->Possess(Character);
		// HEALTH NO KIT'S BLOW CAN EMPTY, so a blow's riders are read off a living player.
		Write(Character, UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 10000000.0f);
		Write(Character, UCataclysmVitalAttributeSet::GetHealthAttribute(), 10000000.0f);
		return Character;
	}

	/**
	 * An actor a sphere overlap can find, holding the sets a skill reads and pays from: the shape of `FKitFighter` in
	 * `CataclysmStalkerKitMechanismTests.cpp`, under its own name so the two files can share a unity build. It
	 * belongs to no team, which reads as hostile to everyone.
	 */
	struct FEntryFighter
	{
		FEntryFighter(UWorld* World, const FVector& Where)
		{
			Actor = World->SpawnActor<AActor>(Where, FRotator::ZeroRotator);
			check(Actor);
			USphereComponent* Sphere = NewObject<USphereComponent>(Actor);
			Sphere->InitSphereRadius(34.0f);
			Sphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
			Sphere->SetCollisionObjectType(ECC_Pawn);
			Sphere->SetCollisionResponseToAllChannels(ECR_Overlap);
			Actor->SetRootComponent(Sphere);
			Sphere->RegisterComponent();
			Actor->SetActorLocation(Where);

			AbilitySystem = NewObject<UCataclysmAbilitySystemComponent>(Actor);
			AbilitySystem->RegisterComponent();
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmVitalAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmCombatAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmClassResourceAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmResistanceAttributeSet>(Actor));
			AbilitySystem->InitAbilityActorInfo(Actor, Actor);
			Set(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 100000.0f);
			Set(UCataclysmVitalAttributeSet::GetHealthAttribute(), 100000.0f);
			Set(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 10000.0f);
			Set(UCataclysmVitalAttributeSet::GetManaAttribute(), 10000.0f);
			Set(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
		}

		~FEntryFighter()
		{
			if (Actor)
			{
				Actor->Destroy();
			}
		}

		void Set(const FGameplayAttribute& Attribute, float Value) const
		{
			AbilitySystem->SetNumericAttributeBase(Attribute, Value);
		}

		float Get(const FGameplayAttribute& Attribute) const { return AbilitySystem->GetNumericAttribute(Attribute); }
		bool Carries(const FGameplayTag& Tag) const { return Tag.IsValid() && AbilitySystem->HasMatchingGameplayTag(Tag); }

		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* AbilitySystem = nullptr;
	};

	/**
	 * The generated row granted to `Caster` in its designed slot at level 100, stamped as a weapon's grant stamps it,
	 * and activated. Null when the row or the grant is missing, or the activation is refused.
	 */
	UCataclysmAuraSkill* ActivatedAuraFromTheRow(const FEntryFighter& Caster, const FCataclysmWeaponSkill& Row)
	{
		if (Row.Shape != ECataclysmSkillShape::Aura)
		{
			return nullptr;
		}
		const Slot In = UCataclysmWeaponSkills::DesignedSlotOf(Row);
		const FGameplayAbilitySpecHandle Handle =
			Caster.AbilitySystem->GiveAbilityInSlot(UCataclysmAuraSkill::StaticClass(), In, /*Level=*/100, Caster.Actor);
		FGameplayAbilitySpec* Spec = Handle.IsValid() ? Caster.AbilitySystem->FindAbilitySpecFromHandle(Handle) : nullptr;
		UCataclysmAuraSkill* Aura = Spec ? Cast<UCataclysmAuraSkill>(Spec->GetPrimaryInstance()) : nullptr;
		if (!Aura)
		{
			return nullptr;
		}
		UCataclysmWeaponSkills::StampOnto(*Aura, Row);
		return Caster.AbilitySystem->TryActivateAbility(Handle, /*bAllowRemoteActivation=*/false) ? Aura : nullptr;
	}

	/** Pins one console variable at the console's own priority for the life of this object. */
	struct FEntryPin
	{
		FEntryPin(const TCHAR* Name, int32 Value)
			: Variable(IConsoleManager::Get().FindConsoleVariable(Name))
		{
			if (Variable)
			{
				Previous = Variable->GetInt();
				Variable->Set(Value, ECVF_SetByConsole);
			}
		}
		~FEntryPin()
		{
			if (Variable)
			{
				Variable->Set(Previous, ECVF_SetByConsole);
			}
		}
		IConsoleVariable* Variable = nullptr;
		int32 Previous = -1;
	};
}

// ==========================================================================
// The six entries
// ==========================================================================

/**
 * EACH OF THE SIX IS AUTHORED AS `docs/DECISIONS.md` RECORDS IT: its name, its weapon type, its class line, no passive
 * points, and eighteen pieces in eighteen slots, each base and affix a row, its weapon the entry's own. ITS CLASS LINE,
 * by the owner's answer of 2026-10-25, "a class or passives only where designed": Morwen the Shadow's and Ysolde the
 * Singularity's since 2026-12-21, and the other four the shared `Default`, because their classes have none. THE LINE IS
 * LOOKED UP IN THE TABLE TOO, because a class with no line of its own is given `Default`'s figures in silence.
 * THE CONTROLS: War's slot stays empty under the standing no-War order, and Kaedric the Hollowed is still a Ravager with
 * the Greataxe and his thirteen points.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmStalkerEntriesAuthoredTest,
	"Cataclysm.StalkerEntries.EachOfTheSixKitEntriesIsAuthoredWithItsWeaponItsClassLineAndNoPassives",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmStalkerEntriesAuthoredTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmStalkerEntryTest;

	const UDataTable* Bases = UCataclysmItemModifiers::LoadBaseTable();
	const UDataTable* Affixes = UCataclysmDropRoll::LoadAffixTable();
	const UDataTable* Classes = UCataclysmPlayerClassStats::LoadTable();
	if (!TestNotNull(TEXT("set-up: the base table"), Bases) || !TestNotNull(TEXT("set-up: the affix table"), Affixes)
		|| !TestNotNull(TEXT("set-up: the class table"), Classes))
	{
		return false;
	}

	TestEqual(TEXT("seven entries are authored"), ACataclysmCorruptedStalkerCharacter::AuthoredEntries().Num(), 7);
	TestFalse(TEXT("CONTROL: War's slot is named and empty"), EntryOf(TEXT("War")).IsAuthored());
	const FCataclysmStalkerEntry Kaedric = EntryOf(TEXT("Demonic"));
	TestEqual(TEXT("CONTROL: the Demonic entry is still Kaedric the Hollowed"), Kaedric.Name,
			  FString(TEXT("Kaedric the Hollowed")));
	TestEqual(TEXT("CONTROL: a Ravager"), Kaedric.ClassName, FString(TEXT("Ravager")));
	TestEqual(TEXT("CONTROL: with the Greataxe"), Kaedric.WeaponType, FString(TEXT("Greataxe")));
	TestEqual(TEXT("CONTROL: and his thirteen points in two nodes"), Kaedric.Allocation.Nodes.Num(), 2);

	for (const FExpectedEntry& Expected : TheSixKitEntries())
	{
		const FCataclysmStalkerEntry Entry = EntryOf(Expected.DamageType);
		const FString Type = Expected.DamageType;
		if (!TestTrue(FString::Printf(TEXT("%s's entry is authored"), *Type), Entry.IsAuthored()))
		{
			continue;
		}
		TestEqual(FString::Printf(TEXT("%s's is called %s"), *Type, Expected.Name), Entry.Name,
				  FString(Expected.Name));
		TestEqual(FString::Printf(TEXT("%s's is on the %s class line"), *Type, Expected.ClassName), Entry.ClassName,
				  FString(Expected.ClassName));
		TestTrue(FString::Printf(TEXT("%s: and the class table has that line's own health"), *Type),
				 UCataclysmClassStats::Overrides(Classes, Entry.ClassName, TEXT("max_health")));
		TestEqual(FString::Printf(TEXT("%s's carries a %s"), *Type, Expected.WeaponType), Entry.WeaponType,
				  FString(Expected.WeaponType));
		TestEqual(FString::Printf(TEXT("%s's spends no passive points"), *Type), Entry.Allocation.Nodes.Num(), 0);
		TestEqual(FString::Printf(TEXT("%s's wears eighteen pieces"), *Type), Entry.Pieces.Num(), 18);

		TSet<ECataclysmGearSlot> Slots;
		for (const FCataclysmStalkerPiece& Piece : Entry.Pieces)
		{
			Slots.Add(Piece.Slot);
			TestTrue(FString::Printf(TEXT("%s: %s is a base"), *Type, *Piece.Base.ToString()),
					 Bases->GetRowMap().Contains(Piece.Base));
			for (const FName& Affix : Piece.Affixes)
			{
				TestTrue(FString::Printf(TEXT("%s: %s is an affix"), *Type, *Affix.ToString()),
						 Affixes->GetRowMap().Contains(Affix));
			}
			if (Piece.Slot == ECataclysmGearSlot::Weapon1)
			{
				TestEqual(FString::Printf(TEXT("%s's weapon is its %s"), *Type, Expected.WeaponBase), Piece.Base,
						  FName(Expected.WeaponBase));
			}
		}
		TestEqual(FString::Printf(TEXT("%s's pieces are each in their own slot"), *Type), Slots.Num(), 18);

		// MELEE, BECAUSE A STALKER WALKS TO ITS BASIC ATTACK'S RADIUS BEFORE IT SWINGS (`AttackReachCm`).
		const FCataclysmWeaponSkill Basic = UCataclysmWeaponSkills::BasicAttackFor(Bases, Entry.WeaponType);
		TestTrue(FString::Printf(TEXT("%s's weapon has a basic attack"), *Type), Basic.Slot != Slot::None);
		TestEqual(FString::Printf(TEXT("%s's basic attack is a strike"), *Type), static_cast<int32>(Basic.Shape),
				  static_cast<int32>(ECataclysmSkillShape::Strike));
	}
	return true;
}

/**
 * EACH WEARS ITS SIX SKILLS THROUGH THE TWO CALLS `WearTheBuild` MAKES, `SkillsFor` and `WithAStalkersOwn`: the
 * weapon's five rows and the type's Aura, or a row of a Stalker's own in place of one, as the Void's Undertow is
 * since 2026-12-22, one in each slot of the brain's order, each named as the row is and each with a shape, so no slot
 * is the placeholder the brain skips. THE CONTROL: the same call for a weapon the type's kit does not cover, Death's
 * Axe, answers nothing, so the six come from the authored rows and not from the call.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmStalkerEntriesSkillsTest,
	"Cataclysm.StalkerEntries.EachOfTheSixKitEntriesWearsItsSixSkillsThroughSkillsFor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmStalkerEntriesSkillsTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmStalkerEntryTest;

	const UDataTable* Table = UCataclysmWeaponSkills::LoadGeneratedTable();
	if (!TestNotNull(TEXT("set-up: the weapon skill table"), Table))
	{
		return false;
	}
	TestEqual(TEXT("CONTROL: Death's Axe, which no kit covers, holds no skill"),
			  UCataclysmWeaponSkills::SkillsFor(Table, TEXT("Axe"), TEXT("Death")).Num(), 0);

	const TArray<Slot> Order = ACataclysmCorruptedStalkerCharacter::ChoiceOrder();
	for (const FExpectedEntry& Expected : TheSixKitEntries())
	{
		const FCataclysmStalkerEntry Entry = EntryOf(Expected.DamageType);
		const TArray<FCataclysmWeaponSkill> Skills = UCataclysmWeaponSkills::WithAStalkersOwn(
			Table, Entry.DamageType.ToString(),
			UCataclysmWeaponSkills::SkillsFor(Table, Entry.WeaponType, Entry.DamageType.ToString()));
		const FString Type = Expected.DamageType;
		if (!TestEqual(FString::Printf(TEXT("%s's %s with its Aura is six skills"), *Type, Expected.WeaponType),
					   Skills.Num(), 6))
		{
			continue;
		}
		for (int32 At = 0; At < Order.Num(); ++At)
		{
			const FCataclysmWeaponSkill* Found = Skills.FindByPredicate([&Order, At](const FCataclysmWeaponSkill& Each)
				{ return UCataclysmWeaponSkills::DesignedSlotOf(Each) == Order[At]; });
			const FString InSlot = UEnum::GetValueAsString(Order[At]);
			if (!TestNotNull(FString::Printf(TEXT("%s holds a skill in %s"), *Type, *InSlot), Found))
			{
				continue;
			}
			TestEqual(FString::Printf(TEXT("%s's %s is %s"), *Type, *InSlot, Expected.Skills[At]), Found->Name,
					  FString(Expected.Skills[At]));
			TestTrue(FString::Printf(TEXT("%s's %s has a shape, so its brain may choose it"), *Type, *InSlot),
					 Found->Shape != ECataclysmSkillShape::None);
		}
	}
	return true;
}

// ==========================================================================
// A Stalker of each type chooses and casts each slot
// ==========================================================================

/**
 * ITS BRAIN CHOOSES EACH OF THE SIX, under the conditions `TheCorruptedStalkersBrainChoosesTheFirstSkillItMayUseInTheRuled
 * Order` uses for Kaedric: below 30% mana, full health and no Fervour, the heavy skill at 2 m (every heavy reaches 2.5 m
 * or more), the special at 8 m (every heavy reaches 5 m at most and every special 12 m), the movement skill at 20 m;
 * with Fervour, the ultimate at 2 m (every ultimate reaches 4 m or more); below half its health, the support skill;
 * with room for its aura, the aura. THE CONTROL: at 14 m, where nothing it holds reaches, it chooses nothing and chases.
 *
 * ITS AURA IS KEPT OUT BY ROOM SINCE 2026-11-27, ruled with the auras' mana reservation ("Its aura reserves like the
 * player's"): all but 10 of its maximum mana is held for it first, less than the quarter its aura reserves, and let go
 * before the aura's turn. Until then a fifth of its mana kept the aura out, by a 30% rule removed with the drain.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmStalkerEntriesChooseTest,
	"Cataclysm.StalkerEntries.AStalkerOfEachTypeChoosesEachOfItsSixSlots",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmStalkerEntriesChooseTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmStalkerEntryTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	float Along = 0.0f;
	for (const FExpectedEntry& Expected : TheSixKitEntries())
	{
		const FString Type = Expected.DamageType;
		ACataclysmCorruptedStalkerCharacter* Stalker =
			AStalkerWearing(World, EntryOf(Expected.DamageType), FVector(Along, 0.0f, 0.0f));
		Along += 100.0f * M;
		ACataclysmEnemyController* Brain = Stalker ? Cast<ACataclysmEnemyController>(Stalker->GetController()) : nullptr;
		if (!TestNotNull(FString::Printf(TEXT("set-up: a %s Stalker wears its build"), *Type), Stalker)
			|| !TestNotNull(FString::Printf(TEXT("set-up: the %s Stalker has a brain"), *Type), Brain))
		{
			continue;
		}

		UCataclysmAbilitySystemComponent* Holder =
			Cast<UCataclysmAbilitySystemComponent>(Stalker->GetAbilitySystemComponent());
		if (!TestNotNull(FString::Printf(TEXT("set-up: the %s Stalker's ability system"), *Type), Holder))
		{
			continue;
		}
		Holder->HoldAuraReservation(Stalker, FGameplayAbilitySpecHandle(),
									Read(Stalker, UCataclysmVitalAttributeSet::GetMaxManaAttribute()) - 10.0f,
									/*bFromHealth=*/false);

		StalkerAt(Stalker, 0.2f, 1.0f, 0.0f);
		TestEqual(FString::Printf(TEXT("%s: at 2 m, the heavy skill"), *Type), Brain->ChooseAbility(2.0f * M),
				  ChoiceIndexOf(Slot::Heavy));
		TestEqual(FString::Printf(TEXT("%s: at 8 m, the special"), *Type), Brain->ChooseAbility(8.0f * M),
				  ChoiceIndexOf(Slot::Special));
		TestEqual(FString::Printf(TEXT("%s: at 20 m, the movement skill"), *Type), Brain->ChooseAbility(20.0f * M),
				  ChoiceIndexOf(Slot::Movement));
		TestEqual(FString::Printf(TEXT("%s: CONTROL: at 14 m nothing reaches, so it chases"), *Type),
				  Brain->ChooseAbility(14.0f * M), INDEX_NONE);

		StalkerAt(Stalker, 0.2f, 1.0f, 100.0f);
		TestEqual(FString::Printf(TEXT("%s: with its Fervour, at 2 m, the ultimate"), *Type),
				  Brain->ChooseAbility(2.0f * M), ChoiceIndexOf(Slot::Ultimate));
		StalkerAt(Stalker, 0.2f, 0.45f, 100.0f);
		TestEqual(FString::Printf(TEXT("%s: below half its health, the support skill"), *Type),
				  Brain->ChooseAbility(2.0f * M), ChoiceIndexOf(Slot::Support));
		Holder->ReleaseAuraReservation(Stalker);
		StalkerAt(Stalker, 0.2f, 0.45f, 100.0f);
		TestEqual(FString::Printf(TEXT("%s: with room for its aura, at a fifth of its mana, the aura"), *Type),
				  Brain->ChooseAbility(2.0f * M), ChoiceIndexOf(Slot::Aura));
	}
	return true;
}

/**
 * ITS BRAIN STARTS AN AREA SKILL ONLY WHERE THE SWING REACHES, at the area of effect its class line and its gear give
 * it. Morwen's Shadow line has an area of 90, so Reaping Hour's stated 8 m is 7.2: her brain chooses it at 6.8 m and takes
 * Wraith Knife at 7.7 m; cast by hand it hurts a player 6.8 m away and not one 7.7 m away, so the brain's limit is the
 * swing's. Ysolde's Singularity line has 110, so Collapse's 10 m is 11 and Erasure's 3.5 m is 3.85. Tamsin's line has 100
 * and the Whip's implicit increases it, so Pandemonium is started from farther than the 12 m its row states.
 *
 * WHY IT MATTERS. A Stalker arrives with the Fervour of one Ultimate a floor. Until 2026-12-21 its brain read the radius
 * the row states, which was never too far while no entry's area was below 100; with the Shadow's line Morwen would have
 * spent hers from up to 8 m, on nobody.
 *
 * THE CONTROLS: Morwen's Gravepoint has no area tag, so it stays at its stated reach; and Hesk, on the shared line's 100,
 * keeps The Lean Years at its stated radius. WITH AN AREA TAG FROM A WORN ENCHANTMENT Gravepoint follows her area too,
 * because the cast reads the tags the enchantments leave. AND WITH A TAG THAT STAT ROWS ASK FOR, Hesk's cooldown, use time and
 * aura follow those rows.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmStalkerEntriesReachTest,
	"Cataclysm.StalkerEntries.AStalkersBrainStartsAnAreaSkillOnlyWhereItsSwingReaches",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmStalkerEntriesReachTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmStalkerEntryTest;
	using Vital = UCataclysmVitalAttributeSet;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);

	// WITH ITS MANA AND ITS FERVOUR FULL, so a skill's range is what decides.
	const auto Reaches = [](ACataclysmCorruptedStalkerCharacter* Stalker, Slot In)
	{
		const TArray<FCataclysmEnemyAbility> Choices = Stalker->EnemyAbilities();
		const int32 At = ChoiceIndexOf(In);
		return Choices.IsValidIndex(At) ? Choices[At].MaxRangeCm : -1.0f;
	};
	ACataclysmCorruptedStalkerCharacter* Morwen = AStalkerWearing(World, EntryOf(TEXT("Death")), FVector::ZeroVector);
	ACataclysmCorruptedStalkerCharacter* Ysolde =
		AStalkerWearing(World, EntryOf(TEXT("Void")), FVector(100.0f * M, 0.0f, 0.0f));
	ACataclysmCorruptedStalkerCharacter* Hesk =
		AStalkerWearing(World, EntryOf(TEXT("Famine")), FVector(200.0f * M, 0.0f, 0.0f));
	ACataclysmCorruptedStalkerCharacter* Tamsin =
		AStalkerWearing(World, EntryOf(TEXT("Chaos")), FVector(300.0f * M, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("set-up: Morwen"), Morwen) || !TestNotNull(TEXT("set-up: Ysolde"), Ysolde)
		|| !TestNotNull(TEXT("set-up: Hesk"), Hesk) || !TestNotNull(TEXT("set-up: Tamsin"), Tamsin))
	{
		return false;
	}
	for (ACataclysmCorruptedStalkerCharacter* Each : {Morwen, Ysolde, Hesk, Tamsin})
	{
		StalkerAt(Each, 1.0f, 1.0f, 100.0f);
	}
	TestEqual(TEXT("Reaping Hour, 8 m by its row, is started within 7.2 m at Morwen's area of 90"),
			  Reaches(Morwen, Slot::Ultimate), 7.2f * M, 0.5f);
	TestEqual(TEXT("Collapse, 10 m by its row, within 11 m at Ysolde's area of 110"),
			  Reaches(Ysolde, Slot::Ultimate), 11.0f * M, 0.5f);
	TestEqual(TEXT("and Erasure, 3.5 m by its row, within 3.85 m"), Reaches(Ysolde, Slot::Heavy), 3.85f * M, 0.5f);
	const float PandemoniumsRowCm = RowSkill(TEXT("Whip"), TEXT("Chaos"), Slot::Ultimate).Params.RadiusCm;
	const float TamsinsArea = Read(Tamsin, UCataclysmCombatAttributeSet::GetAreaOfEffectAttribute());
	TestTrue(FString::Printf(TEXT("set-up: the Whip increases Tamsin's area above 100: it is %.1f"), TamsinsArea),
			 TamsinsArea > 100.5f);
	TestEqual(TEXT("and Pandemonium is started from its row's reach times that"), Reaches(Tamsin, Slot::Ultimate),
			  PandemoniumsRowCm * TamsinsArea / 100.0f, 0.5f);
	TestEqual(TEXT("CONTROL: Morwen's Gravepoint is no area, so its stated reach stays"), Reaches(Morwen, Slot::Heavy),
			  RowSkill(TEXT("Dagger"), TEXT("Death"), Slot::Heavy).Params.RadiusCm, 0.5f);
	TestEqual(TEXT("CONTROL: Hesk's area is 100, so The Lean Years keeps its stated radius"),
			  Reaches(Hesk, Slot::Ultimate), RowSkill(TEXT("Sword"), TEXT("Famine"), Slot::Ultimate).Params.RadiusCm,
			  0.5f);

	ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(Morwen->GetController());
	UCataclysmAbilitySystemComponent* Holder =
		Cast<UCataclysmAbilitySystemComponent>(Morwen->GetAbilitySystemComponent());
	if (!TestNotNull(TEXT("set-up: her brain"), Brain) || !TestNotNull(TEXT("set-up: her ability system"), Holder))
	{
		return false;
	}

	// THE SAME GRAVEPOINT WITH AN AREA TAG A WORN ENCHANTMENT ADDS, as Quench's row adds it, and then without it again.
	FCataclysmSkillTagChange MakesItAnArea;
	MakesItAnArea.RequiredTags.AddTag(
		UGameplayTagsManager::Get().RequestGameplayTag(FName(TEXT("Slot.Heavy")), /*ErrorIfNotFound=*/false));
	MakesItAnArea.Adds.AddTag(
		UGameplayTagsManager::Get().RequestGameplayTag(FName(TEXT("Type.AOE.PointBlank")), /*ErrorIfNotFound=*/false));
	Holder->SetSkillTagChanges(TArray<FCataclysmSkillTagChange>({MakesItAnArea}));
	TestEqual(TEXT("with an area tag from an enchantment, Gravepoint's 2.5 m is started within 2.25 m"),
			  Reaches(Morwen, Slot::Heavy), 2.25f * M, 0.5f);
	Holder->SetSkillTagChanges(TArray<FCataclysmSkillTagChange>());

	// AND WHAT ELSE IS ASKED WITH THE TAGS: how long it waits for a skill again and what its aura holds back. One worn
	// enchantment gives each of Hesk's skills a tag none of their rows has, and two stat rows ask for that tag: 100% increased
	// attack speed, which halves a Special's cooldown and a Heavy's use time, and 50% less mana held back. THE ROOM LEFT FOR
	// ITS AURA IS SEVEN TENTHS OF WHAT IT HOLDS BACK WITHOUT THE TAG, asked of the rule every aura has and not written as a
	// figure: the whole does not fit and the half does, whether that rule states points or a share of the maximum.
	UCataclysmAbilitySystemComponent* Hesks = Cast<UCataclysmAbilitySystemComponent>(Hesk->GetAbilitySystemComponent());
	const FCataclysmWeaponSkill* HesksAura = Hesk->SkillIn(Slot::Aura);
	if (!TestNotNull(TEXT("set-up: Hesk's ability system"), Hesks) || !TestNotNull(TEXT("set-up: Hesk's aura"), HesksAura))
	{
		return false;
	}
	const FGameplayTag Given =
		UGameplayTagsManager::Get().RequestGameplayTag(FName(TEXT("Keyword.Stagger")), /*ErrorIfNotFound=*/false);
	const auto RowAskingForIt = [Given](ECataclysmStatBucket Bucket, float Value)
	{
		FCataclysmStatModifier Row;
		Row.Bucket = Bucket;
		Row.Source = ECataclysmModifierSource::Enchantment;
		Row.Value = Value;
		Row.RequiredTags.AddTag(Given);
		return Row;
	};
	TMap<FName, FCataclysmStatInputs> Stats;
	Stats.Add(FName(TEXT("cooldown_reduction")));
	FCataclysmStatInputs& AttackSpeed = Stats.Add(FName(TEXT("attack_speed")));
	AttackSpeed.Base = 1.0f;
	AttackSpeed.Modifiers.Add(RowAskingForIt(ECataclysmStatBucket::Increased, 100.0f));
	Stats.Add(FName(UCataclysmCommand::ManaReservePercentLessStat))
		.Modifiers.Add(RowAskingForIt(ECataclysmStatBucket::Flat, 50.0f));
	Hesks->SetStatInputs(MoveTemp(Stats));
	const float HoldsBack = UCataclysmCommand::ManaReserveFor(
		Hesks, UCataclysmSkillSlots::NumbersFor(UCataclysmSkillSlots::LoadGeneratedTable(), Slot::Aura).ManaReserved,
		HesksAura->Tags);
	const float HesksMaximum = Read(Hesk, Vital::GetMaxManaAttribute());
	const float Room = 0.7f * HoldsBack;
	TestTrue(FString::Printf(TEXT("set-up: Gnawing Want holds back a part of Hesk's mana: %.1f of %.1f"), HoldsBack,
							 HesksMaximum),
			 HoldsBack > 10.0f && HoldsBack < HesksMaximum);
	Hesks->HoldAuraReservation(Hesk, FGameplayAbilitySpecHandle(), HesksMaximum - Room, /*bFromHealth=*/false);
	FCataclysmSkillTagChange GivesTheTag;
	GivesTheTag.RequiredTags.AddTag(
		UGameplayTagsManager::Get().RequestGameplayTag(FName(TEXT("Element.Famine")), /*ErrorIfNotFound=*/false));
	GivesTheTag.Adds.AddTag(Given);
	const TArray<FCataclysmEnemyAbility> Without = Hesk->EnemyAbilities();
	Hesks->SetSkillTagChanges(TArray<FCataclysmSkillTagChange>({GivesTheTag}));
	const TArray<FCataclysmEnemyAbility> With = Hesk->EnemyAbilities();
	const int32 TitheOfWant = ChoiceIndexOf(Slot::Special);
	const int32 HollowCut = ChoiceIndexOf(Slot::Heavy);
	const int32 GnawingWant = ChoiceIndexOf(Slot::Aura);
	if (!TestEqual(TEXT("set-up: six choices without the tag"), Without.Num(), 6)
		|| !TestEqual(TEXT("set-up: and with it"), With.Num(), 6))
	{
		return false;
	}
	TestEqual(TEXT("CONTROL: without the tag Tithe of Want's cooldown is its row's 6 s"),
			  Without[TitheOfWant].CooldownSeconds, 6.0f, 0.01f);
	TestEqual(TEXT("with it 3 s"), With[TitheOfWant].CooldownSeconds, 3.0f, 0.01f);
	TestEqual(TEXT("CONTROL: without it Hollow Cut waits its use time, 1.4 swings of 1 s"),
			  Without[HollowCut].CooldownSeconds, 1.4f, 0.01f);
	TestEqual(TEXT("with it 0.7 s"), With[HollowCut].CooldownSeconds, 0.7f, 0.01f);
	TestEqual(FString::Printf(TEXT("CONTROL: without it Gnawing Want holds back %.1f and does not fit in the %.1f mana left"),
							  HoldsBack, Room),
			  Without[GnawingWant].MaxRangeCm, 0.0f);
	TestTrue(TEXT("with it it holds back half of that and fits"), With[GnawingWant].MaxRangeCm > 0.0f);

	// WHAT MORWEN'S BRAIN CHOOSES EITHER SIDE OF 7.2 m, with her aura kept out as the test above keeps it.
	Holder->HoldAuraReservation(Morwen, FGameplayAbilitySpecHandle(),
								Read(Morwen, Vital::GetMaxManaAttribute()) - 10.0f, /*bFromHealth=*/false);
	StalkerAt(Morwen, 0.2f, 1.0f, 100.0f);
	TestEqual(TEXT("at 6.8 m her brain chooses the ultimate"), Brain->ChooseAbility(6.8f * M),
			  ChoiceIndexOf(Slot::Ultimate));
	TestEqual(TEXT("at 7.7 m it takes the special instead"), Brain->ChooseAbility(7.7f * M),
			  ChoiceIndexOf(Slot::Special));

	// AND WHAT THE SWING REACHES, cast by hand at a player either side of it. THE FIRST FOUR LOSE THEIR AI FIRST, so none
	// of them thinks while the clock is moved for a swing.
	for (ACataclysmCorruptedStalkerCharacter* Each : {Morwen, Ysolde, Hesk, Tamsin})
	{
		TestTrue(TEXT("set-up: its AI is taken away"), CataclysmTestSwings::TakeTheAIFrom(Each));
	}
	const auto HurtsAt = [this, World](float Metres, float Y) -> bool
	{
		ACataclysmCorruptedStalkerCharacter* Stalker =
			AStalkerWearing(World, EntryOf(TEXT("Death")), FVector(0.0f, Y, 0.0f));
		ACataclysmPlayerCharacter* Player = APlayerAt(World, FVector(Metres * M, Y, 0.0f));
		if (!TestNotNull(TEXT("set-up: another Morwen"), Stalker) || !TestNotNull(TEXT("set-up: a player"), Player)
			|| !TestTrue(TEXT("set-up: her AI is taken away, so only the test strikes"),
						 CataclysmTestSwings::TakeTheAIFrom(Stalker)))
		{
			return false;
		}
		StalkerAt(Stalker, 1.0f, 1.0f, 100.0f);
		const float Before = Read(Player, Vital::GetHealthAttribute());
		const float Mana = Read(Stalker, Vital::GetManaAttribute());
		Stalker->UseEnemyAbility(ChoiceIndexOf(Slot::Ultimate), Player, Player->GetActorLocation());
		TestTrue(TEXT("set-up: she paid for the cast, so it started"), Read(Stalker, Vital::GetManaAttribute()) < Mana);
		TestTrue(TEXT("set-up: and its swing is over"), CataclysmTestSwings::FinishTheSwingsOf(World, Stalker));
		return Read(Player, Vital::GetHealthAttribute()) < Before;
	};
	TestTrue(TEXT("cast at a player 6.8 m away, Reaping Hour hurts them"), HurtsAt(6.8f, 100.0f * M));
	TestFalse(TEXT("and at 7.7 m, inside the 8 m its row states, it does not"), HurtsAt(7.7f, 200.0f * M));
	return true;
}

/**
 * AND CASTS EACH OF THE SIX AT THE PLAYER, 2 m in front of it, through `UseEnemyAbility`, the call its brain makes: each
 * cast pays its mana, which every template takes in `CommitAndBegin` before it does anything else, so a paid cast is a
 * skill that started. THE AURA IS FREE SINCE 2026-11-27 AND HOLDS MANA BACK INSTEAD: switching it on from a full pool
 * cuts the mana to what its reservation leaves, which is what its mana falling shows. Its mana is refilled, its health held below half and its Fervour at 100 before each, so every
 * slot's condition holds. The aura and the support are then running. THE CONTROL: a Stalker that wears no build casts
 * nothing and pays nothing.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmStalkerEntriesCastTest,
	"Cataclysm.StalkerEntries.AStalkerOfEachTypeCastsEachOfItsSixSlots",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmStalkerEntriesCastTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmStalkerEntryTest;
	using Vital = UCataclysmVitalAttributeSet;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);

	// THE CONTROL FIRST.
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmCorruptedStalkerCharacter* Bare = World->SpawnActor<ACataclysmCorruptedStalkerCharacter>(
			ACataclysmCorruptedStalkerCharacter::StaticClass(), FVector(0.0f, -100.0f * M, 0.0f), FRotator::ZeroRotator,
			Params);
		ACataclysmPlayerCharacter* Player = APlayerAt(World, FVector(2.0f * M, -100.0f * M, 0.0f));
		if (!TestNotNull(TEXT("set-up: a bare Stalker"), Bare) || !TestNotNull(TEXT("set-up: a player"), Player))
		{
			return false;
		}
		Write(Bare, Vital::GetMaxManaAttribute(), 500.0f);
		Write(Bare, Vital::GetManaAttribute(), 500.0f);
		Bare->UseEnemyAbility(ChoiceIndexOf(Slot::Heavy), Player, Player->GetActorLocation());
		TestEqual(TEXT("CONTROL: a Stalker wearing no build casts nothing and pays nothing"),
				  Read(Bare, Vital::GetManaAttribute()), 500.0f, 0.01f);
	}

	float Along = 0.0f;
	for (const FExpectedEntry& Expected : TheSixKitEntries())
	{
		const FString Type = Expected.DamageType;
		ACataclysmCorruptedStalkerCharacter* Stalker =
			AStalkerWearing(World, EntryOf(Expected.DamageType), FVector(Along, 0.0f, 0.0f));
		ACataclysmPlayerCharacter* Player = APlayerAt(World, FVector(Along + 2.0f * M, 0.0f, 0.0f));
		Along += 100.0f * M;
		if (!TestNotNull(FString::Printf(TEXT("set-up: a %s Stalker wears its build"), *Type), Stalker)
			|| !TestNotNull(FString::Printf(TEXT("set-up: a player before the %s Stalker"), *Type), Player))
		{
			continue;
		}
		for (const Slot Each : ACataclysmCorruptedStalkerCharacter::ChoiceOrder())
		{
			StalkerAt(Stalker, 1.0f, 0.45f, 100.0f);
			const float Before = Read(Stalker, Vital::GetManaAttribute());
			Stalker->UseEnemyAbility(ChoiceIndexOf(Each), Player, Player->GetActorLocation());
			const float After = Read(Stalker, Vital::GetManaAttribute());
			TestTrue(FString::Printf(TEXT("%s's %s (%s) was cast and took mana (the aura's held back): mana %.1f to %.1f"),
									 *Type,
									 *UEnum::GetValueAsString(Each),
									 Stalker->SkillIn(Each) ? *Stalker->SkillIn(Each)->Name : TEXT("none"), Before,
									 After),
					 After < Before);
		}
		TestTrue(FString::Printf(TEXT("%s: its aura is running"), *Type), Stalker->IsRunningASkillIn(Slot::Aura));
		// OF ITS OWN MAXIMUM, ruled 2026-12-21 (issue #3021): the player's quarter, at skill level 1, which is the level of
		// a skill nobody levels.
		const UCataclysmAbilitySystemComponent* Holder =
			Cast<UCataclysmAbilitySystemComponent>(Stalker->GetAbilitySystemComponent());
		TestEqual(FString::Printf(TEXT("%s: and reserves a quarter of its own maximum mana"), *Type),
				  Holder ? Holder->ManaReserved() : 0.0f, 0.25f * Read(Stalker, Vital::GetMaxManaAttribute()), 0.01f);
		TestTrue(FString::Printf(TEXT("%s: and its support"), *Type), Stalker->IsRunningASkillIn(Slot::Support));
	}
	return true;
}

// ==========================================================================
// What the rows rely on, each on its generated row
// ==========================================================================

/**
 * THE DEATH STALKER'S GRAVEPOINT LAYS NECROSIS ON THE PLAYER. Morwen casts her heavy skill at a player 2 m in front of
 * her, inside its 2.5 m and 60 degrees: the player carries `Keyword.DoT.Necrosis` (`Ailment=Necrosis`, #2730's [N1]).
 * THE CONTROL is Kaedric's heavy skill, Molten Cleave, at another player: it lands and lays no Necrosis.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmStalkerEntriesNecrosisTest,
	"Cataclysm.StalkerEntries.TheDeathStalkersHeavySkillLaysNecrosisOnThePlayer",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmStalkerEntriesNecrosisTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmStalkerEntryTest;
	using Vital = UCataclysmVitalAttributeSet;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);
	const FGameplayTag Necrosis =
		UGameplayTagsManager::Get().RequestGameplayTag(FName(TEXT("Keyword.DoT.Necrosis")), /*ErrorIfNotFound=*/false);
	if (!TestTrue(TEXT("set-up: the Necrosis tag"), Necrosis.IsValid()))
	{
		return false;
	}

	const auto CastHeavy = [this, World](const TCHAR* Type, float Y, bool& bHurt) -> bool
	{
		ACataclysmCorruptedStalkerCharacter* Stalker = AStalkerWearing(World, EntryOf(Type), FVector(0.0f, Y, 0.0f));
		ACataclysmPlayerCharacter* Player = APlayerAt(World, FVector(2.0f * M, Y, 0.0f));
		UAbilitySystemComponent* Abilities = Player ? Player->GetAbilitySystemComponent() : nullptr;
		if (!TestNotNull(TEXT("set-up: the Stalker"), Stalker) || !TestNotNull(TEXT("set-up: the player"), Abilities)
			|| !TestTrue(TEXT("set-up: its AI is taken away, so only the test strikes"), CataclysmTestSwings::TakeTheAIFrom(Stalker)))
		{
			return false;
		}
		const float Before = Read(Player, Vital::GetHealthAttribute());
		Stalker->UseEnemyAbility(ChoiceIndexOf(Slot::Heavy), Player, Player->GetActorLocation());
		// SINCE ISSUE #2811 A COPY'S BLOW WAITS FOR ITS SWING TO CONNECT, as the player's does, so the swing is finished here,
		// as the player's tests finish theirs: the clock is moved until it connects (`CataclysmTestSwings`).
		TestTrue(TEXT("set-up: its swing connected"), CataclysmTestSwings::FinishTheSwingsOf(World, Stalker));
		bHurt = Read(Player, Vital::GetHealthAttribute()) < Before;
		const FGameplayTag Tag =
			UGameplayTagsManager::Get().RequestGameplayTag(FName(TEXT("Keyword.DoT.Necrosis")), false);
		return Abilities->HasMatchingGameplayTag(Tag);
	};

	bool bControlHurt = false;
	const bool bControlNecrosis = CastHeavy(TEXT("Demonic"), 40.0f * M, bControlHurt);
	TestTrue(TEXT("CONTROL: Kaedric's heavy skill lands on the player"), bControlHurt);
	TestFalse(TEXT("CONTROL: and lays no Necrosis"), bControlNecrosis);

	bool bHurt = false;
	const bool bNecrosis = CastHeavy(TEXT("Death"), 0.0f, bHurt);
	TestTrue(TEXT("Morwen's Gravepoint lands on the player"), bHurt);
	TestTrue(TEXT("and lays Necrosis"), bNecrosis);
	return true;
}

/**
 * THE CHAOS SUPPORT, COIN OF MISRULE, LAYS ONE OF ITS TWO CURSES A PULSE, the generated row granted to a caster and
 * pulsed by hand (`Effect=Shred, Weaken; EffectPick=Random; EffectMagnitude=30`). Pinned to the first place it lays
 * Shred alone, cutting the target's Chaos resistance from 40 to 10; pinned to the second, Weaken alone, its attack
 * damage from 100 to 70. Unpinned, each of four targets carries exactly one. THE CONTROL is the pin's own: in each
 * pinned pulse the other curse is absent.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmStalkerEntriesChaosPickTest,
	"Cataclysm.StalkerEntries.TheChaosSupportLaysOneOfItsTwoCursesAPulse",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmStalkerEntriesChaosPickTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmStalkerEntryTest;
	using Combat = UCataclysmCombatAttributeSet;
	using Resist = UCataclysmResistanceAttributeSet;

	UWorld* World = UWorld::CreateWorld(EWorldType::Game, /*bInformEngineOfWorld=*/false);
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);

	const FCataclysmWeaponSkill Coin = RowSkill(TEXT("Whip"), TEXT("Chaos"), Slot::Support);
	const FGameplayTag Shred = UCataclysmSkillShapes::StatusTagFor(TEXT("Shred"));
	const FGameplayTag Weaken = UCataclysmSkillShapes::StatusTagFor(TEXT("Weaken"));
	if (!TestEqual(TEXT("set-up: the Chaos support row is Coin of Misrule"), Coin.Name, FString(TEXT("Coin of Misrule")))
		|| !TestTrue(TEXT("set-up: the Shred and Weaken tags"), Shred.IsValid() && Weaken.IsValid()))
	{
		return false;
	}

	// ONE CASTER AND ONE TARGET A PULSE, 3 m apart and 30 m from the next pair, beyond the row's 4 m.
	const auto Pulsed = [this, World, &Coin](int32 Pin, float Y, FEntryFighter*& OutTarget) -> FEntryFighter*
	{
		const FEntryPin Pinned(TEXT("Cataclysm.SkillEffectPick"), Pin);
		FEntryFighter* Caster = new FEntryFighter(World, FVector(0.0f, Y, 0.0f));
		OutTarget = new FEntryFighter(World, FVector(3.0f * M, Y, 0.0f));
		OutTarget->Set(Resist::GetChaosResistanceAttribute(), 40.0f);
		UCataclysmAuraSkill* Aura = ActivatedAuraFromTheRow(*Caster, Coin);
		if (!TestNotNull(TEXT("set-up: the row activates"), Aura) || !TestEqual(TEXT("set-up: its pulse finds the target"),
																			   Aura ? Aura->Pulse() : 0, 1))
		{
			return Caster;
		}
		return Caster;
	};

	{
		FEntryFighter* Target = nullptr;
		TUniquePtr<FEntryFighter> Caster(Pulsed(0, 0.0f, Target));
		TUniquePtr<FEntryFighter> Owned(Target);
		TestTrue(TEXT("pinned to the first place, it lays Shred"), Target->Carries(Shred));
		TestFalse(TEXT("and not Weaken"), Target->Carries(Weaken));
		TestEqual(TEXT("cutting Chaos resistance from 40 to 10"), Target->Get(Resist::GetChaosResistanceAttribute()),
				  10.0f, 0.01f);
	}
	{
		FEntryFighter* Target = nullptr;
		TUniquePtr<FEntryFighter> Caster(Pulsed(1, 30.0f * M, Target));
		TUniquePtr<FEntryFighter> Owned(Target);
		TestTrue(TEXT("pinned to the second place, it lays Weaken"), Target->Carries(Weaken));
		TestFalse(TEXT("and not Shred"), Target->Carries(Shred));
		TestEqual(TEXT("cutting attack damage from 100 to 70"), Target->Get(Combat::GetAttackDamageAttribute()), 70.0f,
				  0.01f);
	}
	for (int32 Each = 0; Each < 4; ++Each)
	{
		FEntryFighter* Target = nullptr;
		TUniquePtr<FEntryFighter> Caster(Pulsed(-1, (60.0f + 30.0f * Each) * M, Target));
		TUniquePtr<FEntryFighter> Owned(Target);
		TestTrue(FString::Printf(TEXT("unpinned, target %d carries exactly one of the two"), Each),
				 Target->Carries(Shred) != Target->Carries(Weaken));
	}
	return true;
}

/**
 * THE VOID STALKER'S OWN AURA, UNDERTOW, DRAGS A TARGET 2 m EVERY 6 SECONDS, AS ITS SENTENCE SAYS. The generated row,
 * granted and pulsed by hand: a target 7 m out is dragged to 5 m, and a pulse 6 s later, the row's own interval,
 * drags it the whole 2 m again, to 3 m, because 6 s is outside the 5 s window in which a second displacement moves
 * half as far. THE CONTROL is a second pair pulsed 1 s apart, as the draft's one-second interval would: the second
 * pull is halved, 5 m to 4 m. And the row's interval is held above that window, which is the whole of the retune.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmStalkerEntriesUndertowTest,
	"Cataclysm.StalkerEntries.TheVoidAuraDragsATargetTwoMetresEverySixSeconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmStalkerEntriesUndertowTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmStalkerEntryTest;

	UWorld* World = UWorld::CreateWorld(EWorldType::Game, /*bInformEngineOfWorld=*/false);
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);
	constexpr float Tolerance = 5.0f;

	FCataclysmWeaponSkill Undertow;
	UCataclysmWeaponSkills::SkillOfRow(UCataclysmWeaponSkills::LoadGeneratedTable(), TEXT("Void_Stalker_Aura"),
									   Undertow);
	if (!TestEqual(TEXT("set-up: the Void Stalker's own aura row is Undertow"), Undertow.Name,
				   FString(TEXT("Undertow"))))
	{
		return false;
	}
	TestEqual(TEXT("its interval is 6 s"), Undertow.Params.Interval, 6.0f, 0.001f);
	TestTrue(TEXT("which is longer than the 5 s displacement window"),
			 Undertow.Params.Interval > UCataclysmSkillEffects::StunImmunityWindowSeconds);

	const auto Pulled = [this, World, &Undertow](float Y, double SecondsBetween, float& First, float& Second)
	{
		FEntryFighter Caster(World, FVector(0.0f, Y, 0.0f));
		FEntryFighter Target(World, FVector(7.0f * M, Y, 0.0f));
		UCataclysmAuraSkill* Aura = ActivatedAuraFromTheRow(Caster, Undertow);
		if (!TestNotNull(TEXT("set-up: the row activates"), Aura))
		{
			return;
		}
		Aura->Pulse();
		First = static_cast<float>(Target.Actor->GetActorLocation().X);
		World->TimeSeconds += SecondsBetween;
		Aura->Pulse();
		Second = static_cast<float>(Target.Actor->GetActorLocation().X);
	};

	float ControlFirst = 0.0f;
	float ControlSecond = 0.0f;
	Pulled(-40.0f * M, 1.0, ControlFirst, ControlSecond);
	TestEqual(TEXT("CONTROL: the first pull is 2 m, 7 m to 5 m"), ControlFirst, 5.0f * M, Tolerance);
	TestEqual(TEXT("CONTROL: a pull 1 s later is halved, 5 m to 4 m"), ControlSecond, 4.0f * M, Tolerance);

	float First = 0.0f;
	float Second = 0.0f;
	Pulled(0.0f, Undertow.Params.Interval, First, Second);
	TestEqual(TEXT("one pulse drags the target 2 m, 7 m to 5 m"), First, 5.0f * M, Tolerance);
	TestEqual(TEXT("and the next, 6 s later, the whole 2 m again, to 3 m"), Second, 3.0f * M, Tolerance);
	return true;
}

/**
 * THE CELESTIAL SUPPORT, AEGIS OF DAWN, PUSHES 3 m, THEN HALF AS FAR WITHIN 5 SECONDS, AS ITS SENTENCE SAYS. The
 * generated row, granted and pulsed by hand: a target 1 m away is pushed to 4 m. Put back at 1 m, as if it walked in
 * again, a pulse 1 s later pushes it half as far, 1.5 m, to 2.5 m. Put back once more, a pulse 6 s after that, beyond
 * the window, pushes the whole 3 m again, to 4 m. THE CONTROL is the first push itself: the full stated distance.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmStalkerEntriesAegisTest,
	"Cataclysm.StalkerEntries.TheCelestialSupportPushesThreeMetresThenHalfAsFarWithinFiveSeconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmStalkerEntriesAegisTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmStalkerEntryTest;

	UWorld* World = UWorld::CreateWorld(EWorldType::Game, /*bInformEngineOfWorld=*/false);
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);
	constexpr float Tolerance = 5.0f;

	const FCataclysmWeaponSkill Aegis = RowSkill(TEXT("Warhammer"), TEXT("Celestial"), Slot::Support);
	if (!TestEqual(TEXT("set-up: the Celestial support row is Aegis of Dawn"), Aegis.Name, FString(TEXT("Aegis of Dawn"))))
	{
		return false;
	}

	FEntryFighter Caster(World, FVector::ZeroVector);
	FEntryFighter Target(World, FVector(1.0f * M, 0.0f, 0.0f));
	UCataclysmAuraSkill* Aura = ActivatedAuraFromTheRow(Caster, Aegis);
	if (!TestNotNull(TEXT("set-up: the row activates"), Aura))
	{
		return false;
	}
	Aura->Pulse();
	TestEqual(TEXT("the first pulse pushes the target 3 m, 1 m to 4 m"),
			  static_cast<float>(Target.Actor->GetActorLocation().X), 4.0f * M, Tolerance);

	Target.Actor->SetActorLocation(FVector(1.0f * M, 0.0f, 0.0f));
	World->TimeSeconds += 1.0;
	Aura->Pulse();
	TestEqual(TEXT("a pulse 1 s later pushes it half as far, 1 m to 2.5 m"),
			  static_cast<float>(Target.Actor->GetActorLocation().X), 2.5f * M, Tolerance);

	Target.Actor->SetActorLocation(FVector(1.0f * M, 0.0f, 0.0f));
	World->TimeSeconds += 6.0;
	Aura->Pulse();
	TestEqual(TEXT("and one 6 s after that, beyond the window, the whole 3 m again, to 4 m"),
			  static_cast<float>(Target.Actor->GetActorLocation().X), 4.0f * M, Tolerance);
	return true;
}

// ==========================================================================
// How fast a Stalker walks. The owner's ruling of 2026-12-21.
// ==========================================================================

/**
 * EACH OF THE SEVEN WALKS AT ITS OWN BUILD'S MOVEMENT SPEED: its class's figure with what its gear adds, 4.6 metres a second
 * for the Ravager's, 4.4 for the Shadow's, 3.8 for the Singularity's and 4.0 for the shared line, and not the engine's 6.
 * THE CONTROL: a Stalker that wears no build yet still walks at 6.
 *
 * THEN MORWEN'S WALK UNDER WHAT CHANGES IT. A Cripple slows it as it slows any creature, and it has its own speed back when
 * the Cripple goes. A change of its stat line during the fight is followed on the next frame. A row that lowers the stat
 * counts, and while nothing may lower it that row is dropped and the earned one kept, as the player's is.
 *
 * NOTHING HERE CALLS `RefreshWalkSpeed`: the creature's own frame does, as in play. That its body moves at the figure is the
 * movement component's work and is not measured here. The double's walk is asked in `Cataclysm.ConsumptionDouble.`, and the
 * run it plays while it walks in `CataclysmDungeonNavigationTests.cpp`.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmStalkerWalksAtItsBuildsSpeedTest,
	"Cataclysm.StalkerWalk.EachStalkerWalksAtItsOwnBuildsMovementSpeedAndIsSlowedAsAnyCreatureIs",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmStalkerWalksAtItsBuildsSpeedTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmStalkerEntryTest;
	using Bucket = ECataclysmStatBucket;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a test world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FName MovementSpeed(TEXT("movement_speed"));
	constexpr float Close = 0.1f;
	const auto WalksAtAfterAFrame = [](ACataclysmCorruptedStalkerCharacter* Stalker)
	{
		Stalker->Tick(1.0f / 30.0f);
		return Stalker->GetCharacterMovement()->MaxWalkSpeed;
	};
	const auto HolderOf = [](const ACataclysmCorruptedStalkerCharacter* Stalker)
	{
		return Stalker ? Cast<UCataclysmAbilitySystemComponent>(Stalker->GetAbilitySystemComponent()) : nullptr;
	};

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACataclysmCorruptedStalkerCharacter* Bare = World->SpawnActor<ACataclysmCorruptedStalkerCharacter>(
		ACataclysmCorruptedStalkerCharacter::StaticClass(), FVector(0.0f, -20.0f * M, 0.0f), FRotator::ZeroRotator, Params);
	if (!TestNotNull(TEXT("set-up: a Stalker with no build"), Bare))
	{
		return false;
	}
	TestEqual(TEXT("CONTROL: before it wears a build it walks at the engine's 6 metres a second"),
			  WalksAtAfterAFrame(Bare), 600.0f, Close);

	struct FClassWalk
	{
		const TCHAR* DamageType;
		float MetresPerSecond;
	};
	const TArray<FClassWalk> Seven = {
		{TEXT("Demonic"), 4.6f}, {TEXT("Death"), 4.4f}, {TEXT("Pestilence"), 4.0f}, {TEXT("Famine"), 4.0f},
		{TEXT("Celestial"), 4.0f}, {TEXT("Chaos"), 4.0f}, {TEXT("Void"), 3.8f}};
	TestEqual(TEXT("set-up: a class figure for every authored entry"), Seven.Num(),
			  ACataclysmCorruptedStalkerCharacter::AuthoredEntries().Num());
	for (int32 Index = 0; Index < Seven.Num(); ++Index)
	{
		const FString Type = Seven[Index].DamageType;
		const float ClassFigure = Seven[Index].MetresPerSecond;
		ACataclysmCorruptedStalkerCharacter* Stalker =
			AStalkerWearing(World, EntryOf(Seven[Index].DamageType), FVector(20.0f * M * Index, 0.0f, 0.0f));
		const UCataclysmAbilitySystemComponent* Holder = HolderOf(Stalker);
		const FCataclysmStatInputs* Line = Holder ? Holder->GetStatInputs(MovementSpeed) : nullptr;
		if (!TestNotNull(FString::Printf(TEXT("set-up: %s's Stalker has a movement speed line"), *Type), Line))
		{
			continue;
		}
		TestEqual(FString::Printf(TEXT("%s's class gives it %.1f metres a second"), *Type, ClassFigure), Line->Base,
				  ClassFigure, 0.001f);
		const float WholeStat = Holder->StatForSkill(MovementSpeed, FGameplayTagContainer(), 0.0f);
		const float Walks = WalksAtAfterAFrame(Stalker);
		AddInfo(FString::Printf(TEXT("STALKER WALK: %s, class %.1f m/s, with its gear at tier 4 %.3f m/s, walks at %.1f cm/s"),
								*Type, ClassFigure, WholeStat, Walks));
		TestEqual(FString::Printf(TEXT("**%s's walks at its whole movement speed**"), *Type), Walks, WholeStat * M, Close);
		TestTrue(FString::Printf(TEXT("%s's: which is its class's figure and what its boots add, under the engine's 6"), *Type),
				 Walks > ClassFigure * M && Walks < 600.0f);
	}

	ACataclysmCorruptedStalkerCharacter* Morwen =
		AStalkerWearing(World, EntryOf(TEXT("Death")), FVector(0.0f, 20.0f * M, 0.0f));
	UCataclysmAbilitySystemComponent* Holder = HolderOf(Morwen);
	if (!TestNotNull(TEXT("set-up: Morwen, to be slowed"), Holder))
	{
		return false;
	}
	const float Unslowed = WalksAtAfterAFrame(Morwen);

	// A SLOW EVERY CREATURE HAS.
	const FGameplayTag Cripple = UCataclysmSkillShapes::StatusTagFor(TEXT("Cripple"));
	const FCataclysmStatusEffectNumbers Numbers = UCataclysmSkillEffects::NumbersForEffectTag(Cripple);
	const float Left = 1.0f - Numbers.Strength / 100.0f;
	FEntryFighter Crippler(World, FVector(3.0f * M, 20.0f * M, 0.0f));
	TestTrue(FString::Printf(TEXT("set-up: Cripple takes a share of the walk: %.0f%%"), Numbers.Strength),
			 Left > 0.0f && Left < 1.0f);
	TestTrue(TEXT("set-up: Morwen is crippled"),
			 UCataclysmSkillEffects::ApplyNamedEffect(Crippler.Actor, Morwen, Cripple, Numbers.DurationSeconds));
	TestEqual(TEXT("**a Cripple slows its walk as it slows any creature's**"), WalksAtAfterAFrame(Morwen), Unslowed * Left,
			  Close);
	UCataclysmSkillEffects::RemoveEffectsGranting(Morwen, Cripple);
	TestEqual(TEXT("and it has its own speed back when the Cripple goes"), WalksAtAfterAFrame(Morwen), Unslowed, Close);

	// ANOTHER LINE ON THE SAME CREATURE, and with it whether anything may lower the speed. FROM AN ENCHANTMENT, because the
	// pipeline ignores a "more" row from a source that may grant none, and a gear affix, which a row is unless it says
	// otherwise, may not.
	const auto Row = [](Bucket In, float Value)
	{
		FCataclysmStatModifier Out;
		Out.Bucket = In;
		Out.Source = ECataclysmModifierSource::Enchantment;
		Out.Value = Value;
		return Out;
	};
	const auto GiveTheLine = [Holder, MovementSpeed](const TArray<FCataclysmStatModifier>& Rows, float NothingMayLowerIt)
	{
		FCataclysmStatInputs Speed;
		Speed.Base = 4.4f;
		Speed.Modifiers = Rows;
		FCataclysmStatInputs Suppressed;
		Suppressed.Base = NothingMayLowerIt;
		TMap<FName, FCataclysmStatInputs> Lines;
		Lines.Add(MovementSpeed, Speed);
		Lines.Add(FName(TEXT("movement_speed_reduction_suppressed")), Suppressed);
		Holder->SetStatInputs(MoveTemp(Lines));
	};
	GiveTheLine({Row(Bucket::Increased, 50.0f)}, 0.0f);
	TestEqual(TEXT("**its stat changes during the fight and its next frame walks at the new one: 4.4 x 1.5**"),
			  WalksAtAfterAFrame(Morwen), 660.0f, Close);
	const TArray<FCataclysmStatModifier> EarnedAndSlowed = {Row(Bucket::Increased, 20.0f), Row(Bucket::More, -40.0f)};
	GiveTheLine(EarnedAndSlowed, 0.0f);
	TestEqual(TEXT("CONTROL: a row that lowers the stat counts: 4.4 x 1.2 x 0.6"), WalksAtAfterAFrame(Morwen), 316.8f, Close);
	GiveTheLine(EarnedAndSlowed, 1.0f);
	TestEqual(TEXT("**while nothing may lower it that row is dropped and the 20% it earned kept: 4.4 x 1.2**"),
			  WalksAtAfterAFrame(Morwen), 528.0f, Close);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
