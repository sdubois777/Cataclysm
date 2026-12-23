// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmCombatEvents.h"
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmRisingCurse.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/BoxComponent.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Interface/CataclysmSkillBar.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * The ninth batch of skill enchantments that change how a skill is delivered, accepted by the coordinating session on
 * 2026-12-13 with its rulings:
 *
 * - WAR-AXE-S-4, "Your Thrown Axe skips along the ground down your aim instead of ricocheting: it lands 3 times, 4
 *   metres apart, and each landing strikes every enemy within 2 metres with its 40% bleed chance".
 *   `projectile_skips`, `projectile_skip_metres` and `projectile_skip_radius_metres`: `Cataclysm.SkippingAxe.`.
 * - DEM-AXE-U-5, "Butcher's Bill has no rack: it throws an axe every interval for as long as you hold the key, costing
 *   3 mana for each axe thrown". `rack_held_mana_per_throw`: `Cataclysm.HeldButchersBill.`.
 * - DTH-WND-P-7, "Your Soul Snare holds up to 6 of the wisps it frees instead of letting them loose; using Soul Snare
 *   again releases every held wisp at once where you aim". `snare_banked_wisps_most`: `Cataclysm.BankedWisps.`.
 *
 * EVERY TEST HAS ITS OWN WORLD. Each skill is its Weapon Skills cell, verbatim, with its tag cell, and each line is
 * scoped as the workbook's row is, so the line reaches the skill as the worn row will. A use is aimed by a free start's
 * aim (`bFreeRepeat` and `FreeRepeatAim`) except where a test reads a cost or the cooldown, where it is made as a key
 * press makes it. NO BLOW CRITS. A projectile is stepped a sixtieth of a second at a time. No creature a test makes
 * has an AI controller, so nothing walks or attacks on its own.
 */
namespace CataclysmSkipHeldBankTest
{
	constexpr float Metre = 100.0f;
	constexpr float Health = 100000.0f;

	/** Thrown Axe, the War Axe's special, verbatim from the Weapon Skills sheet. */
	constexpr const TCHAR* ThrownAxeCell = TEXT("Range=10; Radius=1; Speed=2000; Bounces=2; Ailment=Bleed; "
												"AilmentChance=40");
	constexpr const TCHAR* ThrownAxeTags = TEXT("Item.Weapon.Axe, Element.War, Type.Projectile, Keyword.DoT.Bleed, "
												"Type.Ranged, Slot.Special");
	constexpr const TCHAR* ThrownAxeRowTags = TEXT("Item.Weapon.Axe, Element.War, Slot.Special");

	/** Butcher's Bill, the Demonic Axe's ultimate, verbatim. */
	constexpr const TCHAR* ButchersBillCell = TEXT("Range=10; Radius=1; Speed=2000; Burn=1; Count=30; Duration=10; "
												   "Interval=0.333; TargetMode=All; ScalesWithAttackSpeed=1");
	constexpr const TCHAR* ButchersBillTags = TEXT("Item.Weapon.Axe, Element.Demonic, Type.Projectile, Type.Ranged, "
												   "Keyword.DoT.Burn, Stat.Offense.Speed, Slot.Ultimate");
	constexpr const TCHAR* ButchersBillRowTags = TEXT("Item.Weapon.Axe, Element.Demonic, Slot.Ultimate");

	/** The mana Butcher's Bill's row states, which a held rack does not take up front. */
	constexpr float ButchersBillStatedMana = 79.0f;

	/** Soul Snare, the Death Wand's support, verbatim. */
	constexpr const TCHAR* SoulSnareCell = TEXT("Range=14; Radius=4; MaxTargets=6; EffectDuration=10; Effect=Shred; "
												"EffectMagnitude=15; OnDeath=Rise; RisesAs=Wisp");
	constexpr const TCHAR* SoulSnareTags = TEXT("Item.Weapon.Wand, Element.Death, Type.Spell, Type.Debuff, "
												"Stat.Defense.Resist, Type.Minion, Keyword.Summon, Trigger.OnDeath, "
												"Type.Ranged, Slot.Support");
	constexpr const TCHAR* SoulSnareRowTags = TEXT("Item.Weapon.Wand, Element.Death, Slot.Support");

	/** The rows' figures, as the workbook states them. */
	constexpr float Skips = 3.0f;
	constexpr float SkipMetres = 4.0f;
	constexpr float SkipRadiusMetres = 2.0f;
	constexpr float ManaPerThrow = 3.0f;
	constexpr float BankedMost = 6.0f;

	/** One stat line of a row: which stat, how much, and the tag cell that scopes it. Flat. */
	struct FLine
	{
		const TCHAR* Stat;
		float Value;
		const TCHAR* Tags;
	};

	/** Replace `System`'s stat lines with these, as a row's, each scoped by its tag cell. No base on any stat. */
	void Carry(UCataclysmAbilitySystemComponent* System, const TArray<FLine>& Lines)
	{
		TMap<FName, FCataclysmStatInputs> Inputs;
		for (const FLine& Line : Lines)
		{
			FCataclysmStatModifier Row;
			Row.Bucket = ECataclysmStatBucket::Flat;
			Row.Source = ECataclysmModifierSource::Enchantment;
			Row.Value = Line.Value;
			Row.RequiredTags = UCataclysmSkillShapes::TagsFromCell(Line.Tags);
			FCataclysmStatInputs& Stat = Inputs.FindOrAdd(FName(Line.Stat));
			Stat.Base = 0.0f;
			Stat.Modifiers.Add(Row);
		}
		System->SetStatInputs(MoveTemp(Inputs));
	}

	/** Thrown Axe's three skip lines at the row's figures, with `Extra` more lines after them. */
	TArray<FLine> SkipLines(const TArray<FLine>& Extra = {})
	{
		TArray<FLine> Lines = {{UCataclysmProjectileSkill::ProjectileSkipsStat, Skips, ThrownAxeRowTags},
							   {UCataclysmProjectileSkill::ProjectileSkipMetresStat, SkipMetres, ThrownAxeRowTags},
							   {UCataclysmProjectileSkill::ProjectileSkipRadiusMetresStat, SkipRadiusMetres,
								ThrownAxeRowTags}};
		Lines.Append(Extra);
		return Lines;
	}

	/**
	 * A creature at `Where` on `Team`, with health to spare, no armour, no evasion, no block, 100 attack damage and
	 * 150 Fervour, as the eighth batch's tests make theirs. ITS AI CONTROLLER IS TAKEN AWAY.
	 */
	struct FCreature
	{
		FCreature(UWorld* World, const FVector& Where, ECataclysmTeam Team)
		{
			Actor = World->SpawnActor<ACataclysmEnemyCharacter>(Where, FRotator::ZeroRotator);
			check(Actor);
			Actor->SetGenericTeamId(UCataclysmTeams::IdFor(Team));
			Actor->SetHealth(Health);
			Actor->SetArmour(0.0f);
			Actor->DetachFromControllerPendingDestroy();
			System = Cast<UCataclysmAbilitySystemComponent>(Actor->GetAbilitySystemComponent());
			check(System);
			if (!System->GetSet<UCataclysmClassResourceAttributeSet>())
			{
				System->AddAttributeSetSubobject(NewObject<UCataclysmClassResourceAttributeSet>(Actor));
			}
			Set(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 150.0f);
			Set(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 150.0f);
			Set(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
			Set(UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 0.0f);
			Set(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
		}

		~FCreature()
		{
			if (IsValid(Actor))
			{
				Actor->Destroy();
			}
		}

		void Set(const FGameplayAttribute& Attribute, float Value) const
		{
			System->SetNumericAttributeBase(Attribute, Value);
		}

		/** Its death, as the Death skills' tests kill a creature: its health set to nought. */
		void Kill() const
		{
			Set(UCataclysmVitalAttributeSet::GetHealthAttribute(), 0.0f);
		}

		FVector Where() const
		{
			return Actor->GetActorLocation();
		}

		ACataclysmEnemyCharacter* Actor = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
	};

	/**
	 * A player character with its player state, 100 Fervour, 10000 mana that does not regenerate, and 100 attack
	 * damage, and no stat line. As the eighth batch's tests make theirs, with the regeneration put to nought so a test
	 * can read each axe's 3 mana exactly.
	 */
	struct FPlayer
	{
		FPlayer(UWorld* World, const FVector& Home)
		{
			ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
			Character = World->SpawnActor<ACataclysmPlayerCharacter>(Home, FRotator::ZeroRotator);
			if (!State || !Character)
			{
				return;
			}
			Character->SetPlayerState(State);
			Character->OnRep_PlayerState();
			System = State->GetCataclysmAbilitySystemComponent();
			if (!System)
			{
				return;
			}
			System->SetStatInputs({});
			System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 100.0f);
			System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 100.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 10000.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 10000.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaRegenAttribute(), 0.0f);
			System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
		}

		bool IsUsable() const { return Character && System; }

		float Mana() const
		{
			return System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetManaAttribute());
		}

		FVector Where() const
		{
			return Character->GetActorLocation();
		}

		ACataclysmPlayerCharacter* Character = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
	};

	/** A template of class `T` granted to `System` on `Slot` at level 100, reading `Cell` with `Tags`, or null. */
	template <typename T>
	T* Grant(UCataclysmAbilitySystemComponent* System, AActor* Owner, ECataclysmAbilitySlot Slot, const TCHAR* Cell,
			 const TCHAR* Tags, const TCHAR* Name)
	{
		const FGameplayAbilitySpecHandle Handle = System->GiveAbilityInSlot(T::StaticClass(), Slot, /*Level=*/100, Owner);
		FGameplayAbilitySpec* Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
		T* Granted = Spec ? Cast<T>(Spec->GetPrimaryInstance()) : nullptr;
		if (Granted)
		{
			Granted->SkillName = Name;
			Granted->Params = UCataclysmSkillShapes::ParseParams(Cell);
			Granted->SkillTags = UCataclysmSkillShapes::TagsFromCell(Tags);
		}
		return Granted;
	}

	/** Use `Skill` aimed at `Aim`, as a free start's aim points a use; whether the use was made. Commits nothing. */
	bool UseAimedAt(UCataclysmAbilitySystemComponent* System, UCataclysmSkillTemplate* Skill, const FVector& Aim)
	{
		if (!System || !Skill)
		{
			return false;
		}
		Skill->bFreeRepeat = true;
		Skill->FreeRepeatAim = Aim;
		return System->TryActivateAbility(Skill->GetCurrentAbilitySpecHandle(), /*bAllowRemoteActivation=*/false);
	}

	/** Use `Skill` as a key press does, paying and committing; whether the use was made. */
	bool Press(UCataclysmAbilitySystemComponent* System, UCataclysmSkillTemplate* Skill)
	{
		if (!System || !Skill)
		{
			return false;
		}
		Skill->bFreeRepeat = false;
		return System->TryActivateAbility(Skill->GetCurrentAbilitySpecHandle(), /*bAllowRemoteActivation=*/false);
	}

	/** Let go of `Skill`'s key, as the ability system tells a running skill its key came up. */
	void LetGo(UCataclysmSkillTemplate* Skill)
	{
		Skill->InputReleased(Skill->GetCurrentAbilitySpecHandle(), Skill->GetCurrentActorInfo(),
							 Skill->GetCurrentActivationInfo());
	}

	/**
	 * Tick the whole world for `Seconds` at 60 a second, so its clock and its timers run. `GFrameCounter` first, for the
	 * reason `CataclysmThrowAndReturnTests.cpp`'s `Wait` gives: the timer manager ticks at most once a frame number.
	 */
	void Wait(UWorld* World, float Seconds)
	{
		const int32 Frames = FMath::CeilToInt(Seconds * 60.0f);
		for (int32 Frame = 0; Frame < Frames; ++Frame)
		{
			++GFrameCounter;
			World->Tick(LEVELTICK_All, 1.0f / 60.0f);
		}
	}

	/** Every projectile `Firer` has fired that stands in `World`. */
	TArray<ACataclysmProjectile*> ShotsOf(UWorld* World, const AActor* Firer)
	{
		TArray<ACataclysmProjectile*> Found;
		for (TActorIterator<ACataclysmProjectile> It(World); It; ++It)
		{
			if (It->GetOwner() == Firer && !It->IsActorBeingDestroyed())
			{
				Found.Add(*It);
			}
		}
		return Found;
	}

	/** Step `Shot` at 60 a second until it has finished, for at most 15 seconds. */
	void FlyOut(ACataclysmProjectile* Shot)
	{
		const int32 Steps = 15 * 60;
		for (int32 Step = 0; Step < Steps && IsValid(Shot) && !Shot->bFinished; ++Step)
		{
			Shot->Step(1.0f / 60.0f);
		}
	}

	/** Whether `Who`'s slot `Slot` is on cooldown: the slot's cooldown tag, as the skill tests read it. */
	bool IsOnCooldown(const UCataclysmAbilitySystemComponent* Who, ECataclysmAbilitySlot Slot)
	{
		const FGameplayTag Tag = UCataclysmSkillSlots::CooldownTag(Slot);
		return Who && Tag.IsValid() && Who->HasMatchingGameplayTag(Tag);
	}

	/** A wall: a box blocking as WorldStatic, as the Psyker tests' room walls are. */
	AActor* SpawnWall(UWorld* World, const FVector& Centre, const FVector& Extent)
	{
		AActor* Wall = World->SpawnActor<AActor>(Centre, FRotator::ZeroRotator);
		if (!Wall)
		{
			return nullptr;
		}
		UBoxComponent* Body = NewObject<UBoxComponent>(Wall);
		Body->InitBoxExtent(Extent);
		Body->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Body->SetCollisionObjectType(ECC_WorldStatic);
		Body->SetCollisionResponseToAllChannels(ECR_Block);
		Wall->SetRootComponent(Body);
		Body->RegisterComponent();
		Wall->SetActorLocationAndRotation(Centre, FRotator::ZeroRotator);
		return Wall;
	}

	/** Counts the hits `Attacker` lands on each target, damage over time left out, while it stands. */
	struct FHitCount
	{
		explicit FHitCount(UWorld* World, const AActor* InAttacker)
			: Attacker(InAttacker)
		{
			Events = UCataclysmCombatEvents::In(World);
			if (Events)
			{
				Handle = Events->OnHit.AddLambda([this](const FCataclysmHitNotice& Notice)
				{
					if (!Notice.bDamageOverTime && (Notice.Attacker == Attacker || Notice.DealtBy == Attacker))
					{
						++Counts.FindOrAdd(Notice.Target);
					}
				});
			}
		}

		~FHitCount()
		{
			if (Events)
			{
				Events->OnHit.Remove(Handle);
			}
		}

		int32 On(const AActor* Target) const
		{
			const int32* Found = Counts.Find(Target);
			return Found ? *Found : 0;
		}

		const AActor* Attacker = nullptr;
		UCataclysmCombatEvents* Events = nullptr;
		FDelegateHandle Handle;
		TMap<const AActor*, int32> Counts;
	};

	/** Throw Thrown Axe from `Thrower` aimed at `Aim` with `Lines`; the shots in the air, or none. */
	TArray<ACataclysmProjectile*> ThrowTheAxe(FAutomationTestBase& Test, UWorld* World, const FCreature& Thrower,
											  const TArray<FLine>& Lines, const FVector& Aim)
	{
		Carry(Thrower.System, Lines);
		UCataclysmProjectileSkill* Axe = Grant<UCataclysmProjectileSkill>(
			Thrower.System, Thrower.Actor, ECataclysmAbilitySlot::Special, ThrownAxeCell, ThrownAxeTags,
			TEXT("Thrown Axe"));
		if (!Test.TestNotNull(TEXT("set-up: Thrown Axe is granted"), Axe)
			|| !Test.TestTrue(TEXT("set-up: Thrown Axe was used"), UseAimedAt(Thrower.System, Axe, Aim)))
		{
			return {};
		}
		return ShotsOf(World, Thrower.Actor);
	}

	/** The rise figures of one wisp, as Soul Snare's mark reads them from Grave Mouth's row. */
	FCataclysmRiseFigures AWisp()
	{
		FCataclysmRiseFigures Wisp;
		Wisp.Kind = TEXT("Wisp");
		Wisp.FromRow = TEXT("Death_Staff_Special");
		Wisp.LifetimeSeconds = 4.0f;
		Wisp.StatedReserve = 2.0f;
		return Wisp;
	}

	/** Grant Soul Snare to `Player`, with the banking line when `bBanks`; the skill, or null. */
	UCataclysmDebuffSkill* GrantTheSnare(FAutomationTestBase& Test, const FPlayer& Player, bool bBanks)
	{
		if (bBanks)
		{
			Carry(Player.System, {{UCataclysmSkillTemplate::SnareBankedWispsMostStat, BankedMost, SoulSnareRowTags}});
		}
		UCataclysmDebuffSkill* Snare = Grant<UCataclysmDebuffSkill>(
			Player.System, Player.Character, ECataclysmAbilitySlot::Support, SoulSnareCell, SoulSnareTags,
			TEXT("Soul Snare"));
		Test.TestNotNull(TEXT("set-up: Soul Snare is granted"), Snare);
		return Snare;
	}
}

// ---------------------------------------------------------------------------
// Thrown Axe skips along the ground (WAR-AXE-S-4)
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkippingAxeLandsThreeTimesTest,
	"Cataclysm.SkippingAxe.ItLandsThreeTimesFourMetresApartDownTheAimAndNeitherRicochetsNorReturns",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the lines, Thrown Axe aimed east puts one axe in the air, and it lands three times: 4, 8 and 12 m from its
 * thrower along the aim, within a centimetre, each on the line of the aim. It stops at the end of its range, not having
 * come back. THE CONTROL: the same throw without the lines lands nowhere, which says the landings are the lines'.
 */
bool FCataclysmSkippingAxeLandsThreeTimesTest::RunTest(const FString&)
{
	using namespace CataclysmSkipHeldBankTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FCreature Thrower(World, FVector::ZeroVector, ECataclysmTeam::Players);
	const TArray<ACataclysmProjectile*> Shots =
		ThrowTheAxe(*this, World, Thrower, SkipLines(), FVector(10.0f * Metre, 0.0f, 0.0f));
	if (!TestEqual(TEXT("ONE AXE IS IN THE AIR"), Shots.Num(), 1))
	{
		return false;
	}
	ACataclysmProjectile* Axe = Shots[0];
	FlyOut(Axe);
	TestTrue(TEXT("and it has finished"), Axe->bFinished);

	const TArray<FVector>& Landings = Axe->SkipLandings();
	if (!TestEqual(TEXT("IT LANDED THREE TIMES"), Landings.Num(), 3))
	{
		return false;
	}
	for (int32 Index = 0; Index < Landings.Num(); ++Index)
	{
		const float Expected = SkipMetres * Metre * static_cast<float>(Index + 1);
		const float Along = static_cast<float>(Landings[Index].X - Thrower.Where().X);
		TestEqual(FString::Printf(TEXT("LANDING %d IS %.0f CM DOWN THE AIM (%.1f)"), Index + 1, Expected, Along), Along,
				  Expected, 1.0f);
		TestEqual(FString::Printf(TEXT("and on the line of the aim (%.1f cm off it)"), Landings[Index].Y),
				  static_cast<float>(Landings[Index].Y), 0.0f, 1.0f);
	}
	TestEqual(TEXT("IT STOPPED AT THE END OF ITS RANGE, NOT COMING BACK"), FString(Axe->WhyItStopped()),
			  FString(TEXT("it reached the end of its range")));

	// CONTROL: the same throw without the lines.
	FCreature Plain(World, FVector(0.0f, 30.0f * Metre, 0.0f), ECataclysmTeam::Players);
	const TArray<ACataclysmProjectile*> PlainShots =
		ThrowTheAxe(*this, World, Plain, {}, Plain.Where() + FVector(10.0f * Metre, 0.0f, 0.0f));
	if (TestEqual(TEXT("control: one plain axe is in the air"), PlainShots.Num(), 1))
	{
		FlyOut(PlainShots[0]);
		TestEqual(TEXT("control: and without the lines it lands nowhere"), PlainShots[0]->SkipLandings().Num(), 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkippingAxeStrikesOnceTest,
	"Cataclysm.SkippingAxe.EachLandingStrikesEveryEnemyWithinTwoMetresAndNoEnemyIsStruckTwice",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Enemies placed round the landings at 4 and 8 m: one 1.5 m to the side of the first landing, one on the second, one
 * midway between the two, whose body is within 2 m of both, one 3.2 m to the side of the first landing and one 3 m to
 * the side of the gap between them. The first two are struck once each and the one midway ONCE, not twice; the two
 * beyond 2 m of every landing are not struck, which says the axe strikes where it lands and nowhere on its way.
 */
bool FCataclysmSkippingAxeStrikesOnceTest::RunTest(const FString&)
{
	using namespace CataclysmSkipHeldBankTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FCreature Thrower(World, FVector::ZeroVector, ECataclysmTeam::Players);
	FCreature BesideTheFirst(World, FVector(4.0f * Metre, 1.5f * Metre, 0.0f), ECataclysmTeam::Monsters);
	FCreature OnTheSecond(World, FVector(8.0f * Metre, 0.0f, 0.0f), ECataclysmTeam::Monsters);
	FCreature Midway(World, FVector(6.0f * Metre, 0.0f, 0.0f), ECataclysmTeam::Monsters);
	FCreature WideOfTheFirst(World, FVector(4.0f * Metre, 3.2f * Metre, 0.0f), ECataclysmTeam::Monsters);
	FCreature WideOfTheGap(World, FVector(6.0f * Metre, 3.0f * Metre, 0.0f), ECataclysmTeam::Monsters);
	const FHitCount Hits(World, Thrower.Actor);

	const TArray<ACataclysmProjectile*> Shots =
		ThrowTheAxe(*this, World, Thrower, SkipLines(), FVector(10.0f * Metre, 0.0f, 0.0f));
	if (!TestEqual(TEXT("set-up: one axe is in the air"), Shots.Num(), 1))
	{
		return false;
	}
	FlyOut(Shots[0]);
	TestEqual(TEXT("set-up: it landed three times"), Shots[0]->SkipLandings().Num(), 3);

	TestEqual(TEXT("THE ENEMY 1.5 M BESIDE THE FIRST LANDING IS STRUCK ONCE"), Hits.On(BesideTheFirst.Actor), 1);
	TestEqual(TEXT("THE ENEMY ON THE SECOND LANDING IS STRUCK ONCE"), Hits.On(OnTheSecond.Actor), 1);
	TestEqual(TEXT("THE ENEMY MIDWAY, WITHIN 2 M OF TWO LANDINGS, IS STRUCK ONCE AND NOT TWICE"),
			  Hits.On(Midway.Actor), 1);
	TestEqual(TEXT("the enemy 3.2 m beside the first landing is not struck"), Hits.On(WideOfTheFirst.Actor), 0);
	TestEqual(TEXT("and the one 3 m beside the gap, which the axe flew over, is not struck"),
			  Hits.On(WideOfTheGap.Actor), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkippingAxeWallTest,
	"Cataclysm.SkippingAxe.AWallAcrossTheNextHopEndsItAndTheEnemyBeyondIsNotStruck",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A wall across the aim at 10 m, between the second landing at 8 m and the third at 12 m, with an enemy at 12 m beyond
 * it. The axe lands twice and stops, saying something solid blocked it, and the enemy beyond is not struck. THE
 * CONTROL: the same throw with no wall lands three times and strikes that enemy, so the wall is what ended it.
 */
bool FCataclysmSkippingAxeWallTest::RunTest(const FString&)
{
	using namespace CataclysmSkipHeldBankTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FCreature Thrower(World, FVector::ZeroVector, ECataclysmTeam::Players);
	FCreature Beyond(World, FVector(12.0f * Metre, 0.0f, 0.0f), ECataclysmTeam::Monsters);
	const FHitCount Hits(World, Thrower.Actor);
	AActor* Wall = SpawnWall(World, FVector(10.0f * Metre, 0.0f, 0.0f), FVector(20.0f, 5.0f * Metre, 4.0f * Metre));
	if (!TestNotNull(TEXT("set-up: the wall stands"), Wall))
	{
		return false;
	}

	const TArray<ACataclysmProjectile*> Shots =
		ThrowTheAxe(*this, World, Thrower, SkipLines(), FVector(10.0f * Metre, 0.0f, 0.0f));
	if (!TestEqual(TEXT("set-up: one axe is in the air"), Shots.Num(), 1))
	{
		return false;
	}
	FlyOut(Shots[0]);
	TestEqual(TEXT("THE AXE LANDED TWICE"), Shots[0]->SkipLandings().Num(), 2);
	TestEqual(TEXT("AND STOPPED AT THE WALL"), FString(Shots[0]->WhyItStopped()),
			  FString(TEXT("something solid blocked it")));
	TestEqual(TEXT("THE ENEMY BEYOND THE WALL IS NOT STRUCK"), Hits.On(Beyond.Actor), 0);

	// CONTROL: the same throw 30 m to the side, clear of the wall's 5 m, at an enemy 12 m down its aim.
	const FVector Aside(0.0f, 30.0f * Metre, 0.0f);
	FCreature Again(World, Aside, ECataclysmTeam::Players);
	FCreature BeyondAgain(World, Aside + FVector(12.0f * Metre, 0.0f, 0.0f), ECataclysmTeam::Monsters);
	const FHitCount HitsAgain(World, Again.Actor);
	const TArray<ACataclysmProjectile*> Unwalled =
		ThrowTheAxe(*this, World, Again, SkipLines(), Aside + FVector(10.0f * Metre, 0.0f, 0.0f));
	if (TestEqual(TEXT("control: one axe is in the air"), Unwalled.Num(), 1))
	{
		FlyOut(Unwalled[0]);
		TestEqual(TEXT("control: with no wall it lands three times"), Unwalled[0]->SkipLandings().Num(), 3);
		TestEqual(TEXT("control: and strikes the enemy at 12 m"), HitsAgain.On(BeyondAgain.Actor), 1);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkippingAxeFanTest,
	"Cataclysm.SkippingAxe.ExtraAxesSkipAlongTheirOwnFanHeadings",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the lines and two added projectiles, Thrown Axe puts three axes in the air. Each lands three times, 4 m apart,
 * on a straight line from its thrower: its own heading. The headings differ, at least 5 degrees between any two, and
 * the middle one is the aim's.
 */
bool FCataclysmSkippingAxeFanTest::RunTest(const FString&)
{
	using namespace CataclysmSkipHeldBankTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FCreature Thrower(World, FVector::ZeroVector, ECataclysmTeam::Players);
	const TArray<ACataclysmProjectile*> Shots = ThrowTheAxe(
		*this, World, Thrower, SkipLines({{UCataclysmProjectileSkill::ProjectileCountStat, 2.0f, ThrownAxeRowTags}}),
		FVector(10.0f * Metre, 0.0f, 0.0f));
	if (!TestEqual(TEXT("THREE AXES ARE IN THE AIR"), Shots.Num(), 3))
	{
		return false;
	}

	TArray<float> Headings;
	for (ACataclysmProjectile* Shot : Shots)
	{
		FlyOut(Shot);
		const TArray<FVector>& Landings = Shot->SkipLandings();
		if (!TestEqual(TEXT("EACH LANDS THREE TIMES"), Landings.Num(), 3))
		{
			return false;
		}
		const FVector From = Thrower.Where();
		const FVector Heading = (Landings[0] - From).GetSafeNormal2D();
		for (int32 Index = 0; Index < Landings.Num(); ++Index)
		{
			const FVector Expected = From + Heading * SkipMetres * Metre * static_cast<float>(Index + 1);
			TestTrue(FString::Printf(TEXT("ITS LANDING %d IS ON ITS OWN HEADING, %.0f CM OUT (%.1f cm away)"), Index + 1,
									 SkipMetres * Metre * static_cast<float>(Index + 1),
									 FVector::Dist2D(Landings[Index], Expected)),
					 FVector::Dist2D(Landings[Index], Expected) < 1.0f);
		}
		Headings.Add(static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(Heading.Y, Heading.X))));
	}
	Headings.Sort();
	TestTrue(FString::Printf(TEXT("THE HEADINGS DIFFER (%.1f, %.1f, %.1f degrees)"), Headings[0], Headings[1],
							 Headings[2]),
			 Headings[1] - Headings[0] > 5.0f && Headings[2] - Headings[1] > 5.0f);
	TestEqual(TEXT("and the middle one is the aim's"), Headings[1], 0.0f, 0.5f);
	return true;
}

// ---------------------------------------------------------------------------
// Butcher's Bill is held (DEM-AXE-U-5)
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHeldButchersBillThrowsOnTest,
	"Cataclysm.HeldButchersBill.HeldItThrowsPastTheRackAtThreeManaAnAxeAndTheCooldownWaitsForTheEnd",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the line, Butcher's Bill asks 3 mana and not its 79, and a press takes 3. Held for as long as 32 axes take to
 * throw, more than the rack's 30, it is still throwing, it has taken 3 mana for every axe thrown, and it is not on
 * cooldown. Let go, it stops, throws nothing more, and its cooldown starts.
 */
bool FCataclysmHeldButchersBillThrowsOnTest::RunTest(const FString&)
{
	using namespace CataclysmSkipHeldBankTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FPlayer Player(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: the player is usable"), Player.IsUsable()))
	{
		return false;
	}
	FCreature Target(World, FVector(4.0f * Metre, 0.0f, 0.0f), ECataclysmTeam::Monsters);
	Carry(Player.System, {{UCataclysmProjectileSkill::RackHeldManaPerThrowStat, ManaPerThrow, ButchersBillRowTags}});
	UCataclysmProjectileSkill* Bill = Grant<UCataclysmProjectileSkill>(
		Player.System, Player.Character, ECataclysmAbilitySlot::Ultimate, ButchersBillCell, ButchersBillTags,
		TEXT("Butcher's Bill"));
	if (!TestNotNull(TEXT("set-up: Butcher's Bill is granted"), Bill))
	{
		return false;
	}
	Bill->ManaCostOverride = ButchersBillStatedMana;
	Bill->CooldownOverride = 12.0f;
	TestEqual(TEXT("IT ASKS 3 MANA, NOT ITS 79"), Bill->ManaCostFor(Player.System), ManaPerThrow, 0.001f);

	const float Before = Player.Mana();
	if (!TestTrue(TEXT("set-up: Butcher's Bill was pressed"), Press(Player.System, Bill)))
	{
		return false;
	}
	TestEqual(TEXT("A PRESS TAKES 3 MANA"), Before - Player.Mana(), ManaPerThrow, 0.01f);

	const float HoldSeconds = 32.0f * Bill->SecondsBetweenThrows() + 0.5f;
	Wait(World, HoldSeconds);
	TestTrue(TEXT("HELD PAST THE RACK, IT IS STILL THROWING"), Bill->IsActive());
	TestTrue(FString::Printf(TEXT("HAVING THROWN MORE THAN THE RACK'S 30 (%d)"), Bill->ThrowsMade),
			 Bill->ThrowsMade > 30);
	TestEqual(FString::Printf(TEXT("AND TAKEN 3 MANA FOR EVERY AXE (%d thrown)"), Bill->ThrowsMade),
			  Before - Player.Mana(), ManaPerThrow * static_cast<float>(Bill->ThrowsMade), 0.05f);
	TestFalse(TEXT("WHILE IT IS HELD IT IS NOT ON COOLDOWN"), IsOnCooldown(Player.System, ECataclysmAbilitySlot::Ultimate));

	LetGo(Bill);
	const int32 Thrown = Bill->ThrowsMade;
	TestFalse(TEXT("LET GO, IT STOPS"), Bill->IsActive());
	TestTrue(TEXT("AND ITS COOLDOWN STARTS"), IsOnCooldown(Player.System, ECataclysmAbilitySlot::Ultimate));
	Wait(World, 1.0f);
	TestEqual(TEXT("and it throws nothing more"), Bill->ThrowsMade, Thrown);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHeldButchersBillReapAgainTest,
	"Cataclysm.HeldButchersBill.ReapAgainKeepsItOffCooldownWhenItIsLetGo",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With Reap Again ("When you use an Ultimate, spend 50 Fervour, if able, to reset the cooldown") and the held line, Butcher's
 * Bill let go is ready again: its cooldown starts at its end, after the spend that clears it. The second use finds less than
 * 50 Fervour, spends none, and its cooldown starts: the control.
 */
bool FCataclysmHeldButchersBillReapAgainTest::RunTest(const FString&)
{
	using namespace CataclysmSkipHeldBankTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);
	FPlayer Player(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: the player is usable"), Player.IsUsable()))
	{
		return false;
	}
	Carry(Player.System, {{UCataclysmProjectileSkill::RackHeldManaPerThrowStat, ManaPerThrow, ButchersBillRowTags},
						  {UCataclysmSkillTemplate::UltimateCooldownResetFervourCostStat, 50.0f, TEXT("Slot.Ultimate")}});
	UCataclysmProjectileSkill* Bill = Grant<UCataclysmProjectileSkill>(
		Player.System, Player.Character, ECataclysmAbilitySlot::Ultimate, ButchersBillCell, ButchersBillTags,
		TEXT("Butcher's Bill"));
	if (!TestNotNull(TEXT("set-up: Butcher's Bill is granted"), Bill))
	{
		return false;
	}
	Bill->CooldownOverride = 12.0f;
	Bill->FervourCostOverride = 0.0f;
	const auto PressAndLetGoHolding = [&](float Fervour)
	{
		Player.System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), Fervour);
		const bool bPressed = Press(Player.System, Bill);
		Wait(World, 0.5f);
		LetGo(Bill);
		return bPressed && !Bill->IsActive();
	};
	TestTrue(TEXT("set-up: pressed and let go with 60 Fervour"), PressAndLetGoHolding(60.0f));
	TestEqual(TEXT("set-up: Reap Again spent 50"), Bill->ReapAgainSpentThisUse, 50.0f, 0.01f);
	TestFalse(TEXT("LET GO, IT IS NOT ON COOLDOWN"), IsOnCooldown(Player.System, ECataclysmAbilitySlot::Ultimate));

	TestTrue(TEXT("SO IT CAN BE USED AGAIN, with 10 Fervour this time"), PressAndLetGoHolding(10.0f));
	TestEqual(TEXT("control: Reap Again spent nothing"), Bill->ReapAgainSpentThisUse, 0.0f, 0.01f);
	TestTrue(TEXT("control: and its cooldown starts"), IsOnCooldown(Player.System, ECataclysmAbilitySlot::Ultimate));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHeldButchersBillTapTest,
	"Cataclysm.HeldButchersBill.ATapThrowsOneAxe",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the line, Butcher's Bill pressed and let go at once throws one axe, takes 3 mana, ends, and is on cooldown. Two
 * seconds on it has still thrown one.
 */
bool FCataclysmHeldButchersBillTapTest::RunTest(const FString&)
{
	using namespace CataclysmSkipHeldBankTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FPlayer Player(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: the player is usable"), Player.IsUsable()))
	{
		return false;
	}
	FCreature Target(World, FVector(4.0f * Metre, 0.0f, 0.0f), ECataclysmTeam::Monsters);
	Carry(Player.System, {{UCataclysmProjectileSkill::RackHeldManaPerThrowStat, ManaPerThrow, ButchersBillRowTags}});
	UCataclysmProjectileSkill* Bill = Grant<UCataclysmProjectileSkill>(
		Player.System, Player.Character, ECataclysmAbilitySlot::Ultimate, ButchersBillCell, ButchersBillTags,
		TEXT("Butcher's Bill"));
	if (!TestNotNull(TEXT("set-up: Butcher's Bill is granted"), Bill))
	{
		return false;
	}
	Bill->ManaCostOverride = ButchersBillStatedMana;
	Bill->CooldownOverride = 12.0f;

	const float Before = Player.Mana();
	if (!TestTrue(TEXT("set-up: Butcher's Bill was pressed"), Press(Player.System, Bill)))
	{
		return false;
	}
	LetGo(Bill);
	Wait(World, 2.0f);
	TestEqual(TEXT("A TAP THROWS ONE AXE"), Bill->ThrowsMade, 1);
	TestEqual(TEXT("AND TAKES 3 MANA"), Before - Player.Mana(), ManaPerThrow, 0.01f);
	TestFalse(TEXT("it has ended"), Bill->IsActive());
	TestTrue(TEXT("and is on cooldown"), IsOnCooldown(Player.System, ECataclysmAbilitySlot::Ultimate));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHeldButchersBillOutOfManaTest,
	"Cataclysm.HeldButchersBill.AnAxeThePlayerCannotPayForEndsIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the line and 10 mana, Butcher's Bill held throws three axes, paying 3 for each, and ends at the fourth, which the
 * 1 mana left cannot pay for: it has ended, is on cooldown, and has taken nothing for the axe it did not throw.
 */
bool FCataclysmHeldButchersBillOutOfManaTest::RunTest(const FString&)
{
	using namespace CataclysmSkipHeldBankTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FPlayer Player(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: the player is usable"), Player.IsUsable()))
	{
		return false;
	}
	Player.System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 10.0f);
	FCreature Target(World, FVector(4.0f * Metre, 0.0f, 0.0f), ECataclysmTeam::Monsters);
	Carry(Player.System, {{UCataclysmProjectileSkill::RackHeldManaPerThrowStat, ManaPerThrow, ButchersBillRowTags}});
	UCataclysmProjectileSkill* Bill = Grant<UCataclysmProjectileSkill>(
		Player.System, Player.Character, ECataclysmAbilitySlot::Ultimate, ButchersBillCell, ButchersBillTags,
		TEXT("Butcher's Bill"));
	if (!TestNotNull(TEXT("set-up: Butcher's Bill is granted"), Bill))
	{
		return false;
	}
	Bill->ManaCostOverride = ButchersBillStatedMana;
	Bill->CooldownOverride = 12.0f;
	if (!TestTrue(TEXT("set-up: Butcher's Bill was pressed"), Press(Player.System, Bill)))
	{
		return false;
	}
	Wait(World, 10.0f * Bill->SecondsBetweenThrows() + 0.5f);
	TestEqual(TEXT("IT THREW THE THREE AXES 10 MANA PAYS FOR"), Bill->ThrowsMade, 3);
	TestEqual(TEXT("leaving 1 mana"), Player.Mana(), 1.0f, 0.01f);
	TestFalse(TEXT("AND THE AXE IT COULD NOT PAY FOR ENDED IT"), Bill->IsActive());
	TestTrue(TEXT("and its cooldown started"), IsOnCooldown(Player.System, ECataclysmAbilitySlot::Ultimate));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHeldButchersBillFromHealthTest,
	"Cataclysm.HeldButchersBill.PaidFromHealthEveryAxeIsAHealthCost",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * HELD BY A CHARACTER WHOSE SKILLS COST HEALTH INSTEAD OF MANA (Water to Blood's row), every axe takes its 3 from health, the
 * press's and each later one's, and each is a health cost of its own. The Masochist tree edit, 2026-12-21.
 */
bool FCataclysmHeldButchersBillFromHealthTest::RunTest(const FString&)
{
	using namespace CataclysmSkipHeldBankTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FPlayer Player(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: the player is usable"), Player.IsUsable()))
	{
		return false;
	}
	FCreature Target(World, FVector(4.0f * Metre, 0.0f, 0.0f), ECataclysmTeam::Monsters);
	Carry(Player.System, {{UCataclysmProjectileSkill::RackHeldManaPerThrowStat, ManaPerThrow, ButchersBillRowTags},
						  {UCataclysmSkillTemplate::ManaPoolBecomesHealthStat, 1.0f, TEXT("")}});
	Player.System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 10000.0f);
	Player.System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 10000.0f);
	Player.System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthRegenAttribute(), 0.0f);
	UCataclysmProjectileSkill* Bill = Grant<UCataclysmProjectileSkill>(
		Player.System, Player.Character, ECataclysmAbilitySlot::Ultimate, ButchersBillCell, ButchersBillTags,
		TEXT("Butcher's Bill"));
	if (!TestNotNull(TEXT("set-up: Butcher's Bill is granted"), Bill))
	{
		return false;
	}
	Bill->ManaCostOverride = ButchersBillStatedMana;
	Bill->CooldownOverride = 12.0f;

	int32 HealthCosts = 0;
	const FDelegateHandle Listening = Player.System->OnActionEvent.AddLambda([&HealthCosts](FName Raised)
	{
		HealthCosts += Raised == FName(TEXT("health_cost")) ? 1 : 0;
	});
	const float ManaBefore = Player.Mana();
	const bool bPressed = TestTrue(TEXT("set-up: Butcher's Bill was pressed"), Press(Player.System, Bill));
	if (bPressed)
	{
		Wait(World, 5.0f * Bill->SecondsBetweenThrows() + 0.5f);
		LetGo(Bill);
		const float HealthTaken =
			10000.0f - Player.System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute());
		TestTrue(FString::Printf(TEXT("set-up: held, it threw more than the press's one axe (%d)"), Bill->ThrowsMade),
				 Bill->ThrowsMade > 3);
		TestEqual(FString::Printf(TEXT("IT TOOK 3 HEALTH FOR EVERY AXE (%d thrown)"), Bill->ThrowsMade), HealthTaken,
				  ManaPerThrow * static_cast<float>(Bill->ThrowsMade), 0.05f);
		TestEqual(TEXT("AND NO MANA"), Player.Mana(), ManaBefore, 0.01f);
		TestEqual(TEXT("AND EVERY AXE WAS HEARD AS A HEALTH COST"), HealthCosts, Bill->ThrowsMade);
	}
	Player.System->OnActionEvent.Remove(Listening);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHeldButchersBillControlTest,
	"Cataclysm.HeldButchersBill.WithoutTheLineTheRackTakesSeventyNineAtOnceAndStopsAtThirty",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * THE CONTROL FOR THE OTHER TWO: without the line, Butcher's Bill asks its 79, takes it on the press, goes on cooldown
 * at once, and held as long as the held test holds it, it has emptied its rack of 30 and ended.
 */
bool FCataclysmHeldButchersBillControlTest::RunTest(const FString&)
{
	using namespace CataclysmSkipHeldBankTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FPlayer Player(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: the player is usable"), Player.IsUsable()))
	{
		return false;
	}
	FCreature Target(World, FVector(4.0f * Metre, 0.0f, 0.0f), ECataclysmTeam::Monsters);
	UCataclysmProjectileSkill* Bill = Grant<UCataclysmProjectileSkill>(
		Player.System, Player.Character, ECataclysmAbilitySlot::Ultimate, ButchersBillCell, ButchersBillTags,
		TEXT("Butcher's Bill"));
	if (!TestNotNull(TEXT("set-up: Butcher's Bill is granted"), Bill))
	{
		return false;
	}
	Bill->ManaCostOverride = ButchersBillStatedMana;
	Bill->CooldownOverride = 12.0f;
	// THE ROW'S 79 AT THE HOLDER'S LEVEL, read rather than assumed: the held tests' 3 is in place of this figure.
	const float Asked = Bill->ManaCostFor(Player.System);
	TestTrue(FString::Printf(TEXT("WITHOUT THE LINE IT ASKS ITS ROW'S MANA, NOT 3 (%.1f)"), Asked),
			 Asked > ManaPerThrow + 1.0f);

	const float Before = Player.Mana();
	if (!TestTrue(TEXT("set-up: Butcher's Bill was pressed"), Press(Player.System, Bill)))
	{
		return false;
	}
	TestEqual(TEXT("AND TAKES IT ON THE PRESS"), Before - Player.Mana(), Asked, 0.01f);
	TestTrue(TEXT("AND GOES ON COOLDOWN AT ONCE"), IsOnCooldown(Player.System, ECataclysmAbilitySlot::Ultimate));

	Wait(World, 32.0f * Bill->SecondsBetweenThrows() + 0.5f);
	TestEqual(TEXT("HELD AS LONG, IT HAS THROWN ITS 30"), Bill->ThrowsMade, 30);
	TestFalse(TEXT("AND ENDED"), Bill->IsActive());
	TestEqual(TEXT("having taken nothing more"), Before - Player.Mana(), Asked, 0.01f);
	return true;
}

// ---------------------------------------------------------------------------
// Soul Snare banks its wisps (DTH-WND-P-7)
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBankedWispsHeldTest,
	"Cataclysm.BankedWisps.ASnaredDeathIsHeldRatherThanLooseAndTheBankHoldsSix",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the line, Soul Snare laid on six creatures and all six killed: no wisp stands, and six are held. A seventh
 * offered to the full bank is refused and six are still held. THE CONTROL: the same snare without the line, its
 * creature killed, raises a wisp at once and holds none.
 */
bool FCataclysmBankedWispsHeldTest::RunTest(const FString&)
{
	using namespace CataclysmSkipHeldBankTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FPlayer Player(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: the player is usable"), Player.IsUsable()))
	{
		return false;
	}
	UCataclysmDebuffSkill* Snare = GrantTheSnare(*this, Player, /*bBanks=*/true);
	if (!Snare)
	{
		return false;
	}
	TArray<TUniquePtr<FCreature>> Snared;
	const FVector Point(8.0f * Metre, 0.0f, 0.0f);
	for (int32 Index = 0; Index < 6; ++Index)
	{
		const float Yaw = 60.0f * static_cast<float>(Index);
		Snared.Add(MakeUnique<FCreature>(World, Point + FRotator(0.0f, Yaw, 0.0f).Vector() * 1.5f * Metre,
										 ECataclysmTeam::Monsters));
	}
	if (!TestTrue(TEXT("set-up: Soul Snare was used"), UseAimedAt(Player.System, Snare, Point)))
	{
		return false;
	}
	Wait(World, 1.0f);
	for (const TUniquePtr<FCreature>& Creature : Snared)
	{
		TestNotNull(TEXT("set-up: each creature is snared"),
					Creature->Actor->FindComponentByClass<UCataclysmRisingCurse>());
		Creature->Kill();
	}
	TestEqual(TEXT("SIX SNARED DEATHS RAISE NO WISP"),
			  UCataclysmCommand::MinionsOfTypeCommandedBy(Player.Character, TEXT("Wisp")).Num(), 0);
	TestEqual(TEXT("AND SIX ARE HELD"), UCataclysmWispBank::HeldBy(Player.Character), 6);

	UCataclysmWispBank* Bank = UCataclysmWispBank::Find(Player.Character);
	if (TestNotNull(TEXT("the player holds a bank"), Bank))
	{
		TestFalse(TEXT("A SEVENTH IS REFUSED"), Bank->Hold(AWisp(), static_cast<int32>(BankedMost)));
		TestEqual(TEXT("and six are still held"), Bank->Held(), 6);
	}

	// CONTROL: a second player, the same snare without the line.
	FPlayer Plain(World, FVector(0.0f, 40.0f * Metre, 0.0f));
	if (!TestTrue(TEXT("control: the second player is usable"), Plain.IsUsable()))
	{
		return false;
	}
	UCataclysmDebuffSkill* PlainSnare = GrantTheSnare(*this, Plain, /*bBanks=*/false);
	FCreature PlainSnared(World, Plain.Where() + Point, ECataclysmTeam::Monsters);
	if (!PlainSnare
		|| !TestTrue(TEXT("control: the plain snare was used"),
					 UseAimedAt(Plain.System, PlainSnare, Plain.Where() + Point)))
	{
		return false;
	}
	Wait(World, 1.0f);
	PlainSnared.Kill();
	TestEqual(TEXT("control: without the line the snared death raises a wisp at once"),
			  UCataclysmCommand::MinionsOfTypeCommandedBy(Plain.Character, TEXT("Wisp")).Num(), 1);
	TestEqual(TEXT("control: and holds none"), UCataclysmWispBank::HeldBy(Plain.Character), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBankedWispsReleasedTest,
	"Cataclysm.BankedWisps.TheNextUseReleasesEveryHeldWispRoundTheAimAndSnaresAsWell",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the line and three wisps held, Soul Snare used again at a point 11 m off releases all three: none is held, three
 * wisps stand, each 1.5 m from the aimed point, each lasting its 4 seconds from now. The same use snares the creature
 * near that point, as any use does. A fourth use with one wisp held puts it on the aimed point itself.
 */
bool FCataclysmBankedWispsReleasedTest::RunTest(const FString&)
{
	using namespace CataclysmSkipHeldBankTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FPlayer Player(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: the player is usable"), Player.IsUsable()))
	{
		return false;
	}
	UCataclysmDebuffSkill* Snare = GrantTheSnare(*this, Player, /*bBanks=*/true);
	UCataclysmWispBank* Bank = UCataclysmWispBank::On(Player.Character);
	if (!Snare || !TestNotNull(TEXT("set-up: the player has a bank"), Bank))
	{
		return false;
	}
	for (int32 Index = 0; Index < 3; ++Index)
	{
		Bank->Hold(AWisp(), static_cast<int32>(BankedMost));
	}
	TestEqual(TEXT("set-up: three are held"), Bank->Held(), 3);

	const FVector Aim(10.0f * Metre, 5.0f * Metre, 0.0f);
	FCreature NearTheAim(World, Aim + FVector(0.0f, 2.5f * Metre, 0.0f), ECataclysmTeam::Monsters);
	if (!TestTrue(TEXT("set-up: Soul Snare was used again"), UseAimedAt(Player.System, Snare, Aim)))
	{
		return false;
	}
	// FRAME BY FRAME until the bank empties, so the wisps are read where they rose, before anything moves them.
	for (int32 Frame = 0; Frame < 120 && Bank->Held() > 0; ++Frame)
	{
		Wait(World, 1.0f / 60.0f);
	}
	TestEqual(TEXT("NONE IS HELD"), Bank->Held(), 0);
	const TArray<ACataclysmMinion*> Wisps = UCataclysmCommand::MinionsOfTypeCommandedBy(Player.Character, TEXT("Wisp"));
	if (!TestEqual(TEXT("THREE WISPS STAND"), Wisps.Num(), 3))
	{
		return false;
	}
	for (const ACataclysmMinion* Wisp : Wisps)
	{
		const float FromTheAim = FVector::Dist2D(Wisp->GetActorLocation(), Aim);
		TestEqual(FString::Printf(TEXT("EACH 1.5 M FROM THE AIMED POINT (%.1f cm)"), FromTheAim), FromTheAim,
				  UCataclysmWispBank::SpreadCm, 20.0f);
		TestEqual(TEXT("and lasting its 4 seconds from the release"), Wisp->GetLifeSpan(), 4.0f, 0.1f);
	}
	TestNotNull(TEXT("THE SAME USE SNARES THE CREATURE NEAR THE AIM"),
				NearTheAim.Actor->FindComponentByClass<UCataclysmRisingCurse>());

	// ONE HELD RISES ON THE POINT ITSELF.
	for (ACataclysmMinion* Wisp : Wisps)
	{
		Wisp->Destroy();
	}
	Wait(World, 1.0f);
	Bank->Hold(AWisp(), static_cast<int32>(BankedMost));
	const FVector OtherAim(-10.0f * Metre, 0.0f, 0.0f);
	if (!TestTrue(TEXT("set-up: Soul Snare was used a third time"), UseAimedAt(Player.System, Snare, OtherAim)))
	{
		return false;
	}
	for (int32 Frame = 0; Frame < 120 && Bank->Held() > 0; ++Frame)
	{
		Wait(World, 1.0f / 60.0f);
	}
	const TArray<ACataclysmMinion*> One = UCataclysmCommand::MinionsOfTypeCommandedBy(Player.Character, TEXT("Wisp"));
	if (TestEqual(TEXT("one wisp stands"), One.Num(), 1))
	{
		TestTrue(FString::Printf(TEXT("A SINGLE WISP RISES ON THE AIMED POINT (%.1f cm off)"),
								 FVector::Dist2D(One[0]->GetActorLocation(), OtherAim)),
				 FVector::Dist2D(One[0]->GetActorLocation(), OtherAim) < 20.0f);
	}
	return true;
}

namespace CataclysmSkipHeldBankTest
{
	/** A player character possessed by a controller, as the dungeon modifier tests make theirs for a floor change. */
	struct FPossessedPlayer
	{
		explicit FPossessedPlayer(UWorld* World)
		{
			PlayerState = World->SpawnActor<ACataclysmPlayerState>();
			Controller = World->SpawnActor<APlayerController>();
			Character = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
			if (!PlayerState || !Controller || !Character)
			{
				return;
			}
			Controller->SetPlayerState(PlayerState);
			Controller->Possess(Character);
		}

		bool IsUsable() const { return Character && Controller; }

		ACataclysmPlayerState* PlayerState = nullptr;
		APlayerController* Controller = nullptr;
		ACataclysmPlayerCharacter* Character = nullptr;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBankedWispsFloorTest,
	"Cataclysm.BankedWisps.TakingTheStairsEmptiesTheBank",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Two wisps held by the player on floor 1. Taking the stairs to floor 2 (`GoToFloor`, which applies the floor's rules
 * to the player) leaves none held. Through `GoToFloor` and not `BuildFloor`, for the reason the Death's Embrace test
 * gives: `BuildFloor` never applies the floor's rules, so it is a path play never takes to a new floor.
 */
bool FCataclysmBankedWispsFloorTest::RunTest(const FString&)
{
	using namespace CataclysmSkipHeldBankTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmDungeonGameMode* Mode = World->SpawnActor<ACataclysmDungeonGameMode>();
	const FPossessedPlayer Player(World);
	if (!TestNotNull(TEXT("set-up: the dungeon game mode spawned"), Mode)
		|| !TestTrue(TEXT("set-up: the player is possessed"), Player.IsUsable()))
	{
		return false;
	}
	Mode->FloorNumber = 1;
	if (!TestNotNull(TEXT("set-up: the floor was built"), Mode->BuildFloor()))
	{
		return false;
	}
	UCataclysmWispBank* Bank = UCataclysmWispBank::On(Player.Character);
	if (!TestNotNull(TEXT("set-up: the player has a bank"), Bank))
	{
		return false;
	}
	Bank->Hold(AWisp(), static_cast<int32>(BankedMost));
	Bank->Hold(AWisp(), static_cast<int32>(BankedMost));
	TestEqual(TEXT("set-up: two are held on floor 1"), UCataclysmWispBank::HeldBy(Player.Character), 2);

	if (!TestTrue(TEXT("set-up: the second floor was reached"), Mode->GoToFloor(2)))
	{
		return false;
	}
	TestEqual(TEXT("TAKING THE STAIRS EMPTIES THE BANK"), UCataclysmWispBank::HeldBy(Player.Character), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBankedWispsBarTest,
	"Cataclysm.BankedWisps.TheSkillBarShowsTheCountBesideSoulSnare",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The count the ruling requires beside Soul Snare's icon. With the line and two wisps held, the skill bar's Support box
 * says 2 held of 6, and its text is "2/6". Every other box says nought of nought, and the text for nought of nought is
 * empty, so no other skill shows a count.
 */
bool FCataclysmBankedWispsBarTest::RunTest(const FString&)
{
	using namespace CataclysmSkipHeldBankTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FPlayer Player(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: the player is usable"), Player.IsUsable()))
	{
		return false;
	}
	UCataclysmDebuffSkill* Snare = GrantTheSnare(*this, Player, /*bBanks=*/true);
	UCataclysmProjectileSkill* Axe = Grant<UCataclysmProjectileSkill>(
		Player.System, Player.Character, ECataclysmAbilitySlot::Special, ThrownAxeCell, ThrownAxeTags,
		TEXT("Thrown Axe"));
	UCataclysmWispBank* Bank = UCataclysmWispBank::On(Player.Character);
	if (!Snare || !TestNotNull(TEXT("set-up: a second skill is granted"), Axe)
		|| !TestNotNull(TEXT("set-up: the player has a bank"), Bank))
	{
		return false;
	}
	Bank->Hold(AWisp(), static_cast<int32>(BankedMost));
	Bank->Hold(AWisp(), static_cast<int32>(BankedMost));

	// SOUL SNARE ALONE IN THE SUPPORT SLOT. The bar shows the first skill it finds in a slot
	// (`CataclysmSkillBarAbilityIn`), and in play a slot holds one skill. The first run of this test, on 2026-12-13, read
	// nought of nought from the Support box, so any other skill a new player character holds there is counted, reported
	// and taken away before the bar is read.
	const FGameplayTag SupportTag = CataclysmAbilitySlots::Tag(ECataclysmAbilitySlot::Support);
	TArray<FGameplayAbilitySpecHandle> OthersInSupport;
	for (const FGameplayAbilitySpec& Spec : Player.System->GetActivatableAbilities())
	{
		if (Spec.GetDynamicSpecSourceTags().HasTagExact(SupportTag) && Spec.GetPrimaryInstance() != Snare)
		{
			OthersInSupport.Add(Spec.Handle);
		}
	}
	AddInfo(FString::Printf(TEXT("the Support slot held %d other skill(s) beside Soul Snare; they are cleared"),
							OthersInSupport.Num()));
	for (const FGameplayAbilitySpecHandle& Other : OthersInSupport)
	{
		Player.System->ClearAbility(Other);
	}
	TestEqual(TEXT("set-up: the line reaches Soul Snare, which banks up to 6"), Snare->SnareBanksUpTo(), 6);

	bool bSawSupport = false;
	bool bSawSpecial = false;
	for (const FCataclysmSkillBarSlot& Box : UCataclysmSkillBar::Read(Player.Character))
	{
		if (Box.Slot == ECataclysmAbilitySlot::Support)
		{
			bSawSupport = true;
			TestEqual(TEXT("set-up: the Support box is Soul Snare's"), Box.Name, FString(TEXT("Soul Snare")));
			TestEqual(TEXT("SOUL SNARE'S BOX SAYS TWO HELD"), Box.Banked, 2);
			TestEqual(TEXT("OF SIX"), Box.BankedMost, 6);
			TestEqual(TEXT("AND ITS TEXT IS 2/6"), UCataclysmSkillBar::BankedTextFor(Box.Banked, Box.BankedMost),
					  FString(TEXT("2/6")));
		}
		else
		{
			bSawSpecial = bSawSpecial || Box.Slot == ECataclysmAbilitySlot::Special;
			TestEqual(FString::Printf(TEXT("every other box holds no count (slot %d)"), static_cast<int32>(Box.Slot)),
					  Box.BankedMost, 0);
		}
	}
	TestTrue(TEXT("set-up: the bar has a Support box"), bSawSupport);
	TestTrue(TEXT("set-up: and a Special box, the control"), bSawSpecial);
	TestEqual(TEXT("the text for nought of nought is empty"), UCataclysmSkillBar::BankedTextFor(0, 0), FString());
	return true;
}

#endif // WITH_AUTOMATION_TESTS
