// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAllResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmBoneGiants.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmCombatEvents.h"
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmDetonation.h"
#include "AbilitySystem/CataclysmFear.h"
#include "AbilitySystem/CataclysmFervour.h"
#include "AbilitySystem/CataclysmFollowThrough.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmHordeAscendant.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmNecromancerArmy.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmRegeneration.h"
#include "AbilitySystem/CataclysmRemains.h"
#include "AbilitySystem/CataclysmResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmSilence.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTaunt.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmTriggeredSkill.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "AbilitySystemComponent.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPassiveTree.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmSkillLevels.h"
#include "Components/CapsuleComponent.h"
#include "Components/SphereComponent.h"
#include "Data/CataclysmDataRows.h"
#include "Engine/DataTable.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * The Necromancer's passive tree, edited on 2026-12-21: the changes the owner approved that day with "Yes, all five".
 * `docs/DECISIONS.md` carries the changes and the judgements made while building them.
 *
 * EVERY ROW BY HAND, so each mechanism is measured on its own and none of these waits on the passive effect table. The last
 * test reads the real rows from the table the game loads, and `tools/tests/test_necromancer_tree_edit_scripts.py` reads
 * them in the file it is made from. Every case carries a control: the same scene without the row, or the neighbour the
 * sentence leaves out.
 */
namespace CataclysmNecromancerTreeEditTest
{
	using CataclysmTestWorld::MakeWorldThatHasBegunPlay;

	/** Centimetres in a metre. */
	constexpr float M = 100.0f;

	/** One row of a stat line, a passive keystone's. */
	FCataclysmStatModifier Row(ECataclysmStatBucket Bucket, float Value)
	{
		FCataclysmStatModifier Made;
		Made.Bucket = Bucket;
		Made.Source = ECataclysmModifierSource::PassiveKeystone;
		Made.Value = Value;
		return Made;
	}

	FCataclysmStatModifier Flat(float Value)
	{
		return Row(ECataclysmStatBucket::Flat, Value);
	}

	FCataclysmStatModifier Increased(float Value)
	{
		return Row(ECataclysmStatBucket::Increased, Value);
	}

	/** A row that reaches only what carries `Tag`. */
	FCataclysmStatModifier Requiring(FCataclysmStatModifier Made, const FGameplayTag& Tag)
	{
		Made.RequiredTags.AddTag(Tag);
		return Made;
	}

	/** A row that holds while at least this many of the character's minions are within 6 metres of it. */
	FCataclysmStatModifier WithMinionsNear(FCataclysmStatModifier Made, float AtLeast)
	{
		Made.Condition = ECataclysmStatCondition::MinionsInReachAtLeast;
		Made.ConditionValue = AtLeast;
		Made.ReachMetres = 6.0f;
		return Made;
	}

	using FRows = TArray<TPair<const TCHAR*, FCataclysmStatModifier>>;

	/** Whoever holds the rows and commands the minions: its body and its ability system. */
	struct FHolder
	{
		void Set(const FGameplayAttribute& Attribute, float Value) const
		{
			System->SetNumericAttributeBase(Attribute, Value);
		}

		float Get(const FGameplayAttribute& Attribute) const
		{
			return System->GetNumericAttribute(Attribute);
		}

		float Fervour() const
		{
			return Get(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute());
		}

		/** One line per stat, each holding the rows given, replacing every line held before. */
		void Hold(const FRows& Rows) const
		{
			TMap<FName, FCataclysmStatInputs> Inputs;
			for (const TPair<const TCHAR*, FCataclysmStatModifier>& Each : Rows)
			{
				Inputs.FindOrAdd(FName(Each.Key)).Modifiers.Add(Each.Value);
			}
			System->SetStatInputs(MoveTemp(Inputs));
		}

		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
	};

	/**
	 * A Necromancer on the players' side: an actor a sphere search finds, holding what a skill reads and pays from, with
	 * 100,000 health, a pool of Fervour, no armour, and a weapon worth 100. The shape of the Death detonation tests'
	 * fighter, under its own name so the files can share a unity build. Its side is a creature 500 m away that owns it.
	 */
	struct FNecromancer : FHolder
	{
		FNecromancer(UWorld* World, const FVector& Where, float Pool = 150.0f)
		{
			Side = World->SpawnActor<ACataclysmEnemyCharacter>(Where - FVector(0.0f, 500.0f * M, 0.0f),
															   FRotator::ZeroRotator);
			check(Side);
			Side->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Players));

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
			Actor->SetOwner(Side);

			System = NewObject<UCataclysmAbilitySystemComponent>(Actor);
			System->RegisterComponent();
			System->AddAttributeSetSubobject(NewObject<UCataclysmVitalAttributeSet>(Actor));
			System->AddAttributeSetSubobject(NewObject<UCataclysmCombatAttributeSet>(Actor));
			System->AddAttributeSetSubobject(NewObject<UCataclysmClassResourceAttributeSet>(Actor));
			System->AddAttributeSetSubobject(NewObject<UCataclysmResistanceAttributeSet>(Actor));
			System->InitAbilityActorInfo(Actor, Actor);

			Set(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 100000.0f);
			Set(UCataclysmVitalAttributeSet::GetHealthAttribute(), 100000.0f);
			Set(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
			Set(UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
			Set(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), Pool);
			Set(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), Pool);
			Set(UCataclysmCombatAttributeSet::GetArmorAttribute(), 0.0f);
			Set(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
			Set(UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 0.0f);
			Set(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
			Set(UCataclysmCombatAttributeSet::GetCritChanceAttribute(), 0.0f);
		}

		~FNecromancer()
		{
			for (AActor* Each : UCataclysmCommand::ThingsCommandedBy(Actor))
			{
				Each->Destroy();
			}
			if (IsValid(Actor))
			{
				Actor->Destroy();
			}
			if (IsValid(Side))
			{
				Side->Destroy();
			}
		}

		ACataclysmEnemyCharacter* Side = nullptr;
	};

	/**
	 * A possessed level 100 player at the origin, for what only a player's character hears, such as a death. A pool of
	 * 150 Fervour, empty, and a weapon worth 1,000, which kills any creature here in one hit.
	 */
	struct FPlayer : FHolder
	{
		explicit FPlayer(UWorld* World)
		{
			ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
			APlayerController* Controller = World->SpawnActor<APlayerController>();
			ACataclysmPlayerCharacter* Character =
				World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
			if (!State || !Controller || !Character)
			{
				return;
			}
			Controller->SetPlayerState(State);
			Controller->Possess(Character);
			State->SetCreationChoice(FName(TEXT("Greataxe")), FName(TEXT("Death")));
			State->SetLevelAndExperience(100, 0);
			Actor = Character;
			System = State->GetCataclysmAbilitySystemComponent();
			if (System)
			{
				Set(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 150.0f);
				Set(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 0.0f);
				Set(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 1000.0f);
				Set(UCataclysmCombatAttributeSet::GetCritChanceAttribute(), 0.0f);
			}
		}

		bool IsUsable() const { return Actor && System; }
	};

	/** A real creature on the monsters' side with no defences, for a blow to be measured on. */
	struct FFoe
	{
		FFoe(UWorld* World, const FVector& Where, float Health = 100000.0f)
		{
			Actor = World->SpawnActor<ACataclysmEnemyCharacter>(Where, FRotator::ZeroRotator);
			check(Actor);
			Actor->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
			Actor->SetHealth(Health);
			Actor->SetArmour(0.0f);
			System = Cast<UCataclysmAbilitySystemComponent>(Actor->GetAbilitySystemComponent());
			check(System);
			System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
			System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 0.0f);
			System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetCritChanceAttribute(), 0.0f);
			System->SetNumericAttributeBase(UCataclysmAllResistanceAttributeSet::GetAllResistanceAttribute(), 0.0f);
			Started = Health;
		}

		~FFoe()
		{
			if (IsValid(Actor))
			{
				Actor->Destroy();
			}
		}

		float Health() const
		{
			return System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute());
		}

		/** What it has lost since it was made. */
		float Lost() const
		{
			return Started - Health();
		}

		ACataclysmEnemyCharacter* Actor = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
		float Started = 0.0f;
	};

	/**
	 * A Necromancer with a body, as a player has, for a skill that puts its user beside an enemy: a creature on the players'
	 * side with no defences and a weapon worth 100. `FNecromancer` has no capsule, so it would be put on the enemy's own
	 * place, and a push from there has no direction.
	 */
	struct FNecromancerWithABody : FHolder
	{
		FNecromancerWithABody(UWorld* World, const FVector& Where) : Body(World, Where)
		{
			Body.Actor->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Players));
			Actor = Body.Actor;
			System = Body.System;
			Set(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
		}

		FFoe Body;
	};

	/** Grant a template into a slot at level 100, its shape cell parsed as the game parses a row's. */
	template <typename T>
	T* Grant(const FHolder& Holder, ECataclysmAbilitySlot Slot, const TCHAR* Shape, const TCHAR* Name)
	{
		const FGameplayAbilitySpecHandle Handle =
			Holder.System->GiveAbilityInSlot(T::StaticClass(), Slot, /*Level=*/100, Holder.Actor);
		FGameplayAbilitySpec* Spec = Handle.IsValid() ? Holder.System->FindAbilitySpecFromHandle(Handle) : nullptr;
		T* Instance = Spec ? Cast<T>(Spec->GetPrimaryInstance()) : nullptr;
		if (Instance)
		{
			Instance->SkillName = Name;
			Instance->Params = UCataclysmSkillShapes::ParseParams(Shape);
		}
		return Instance;
	}

	/**
	 * A minion of `Holder`'s, told `BlastMetres` as a summon skill tells it, holding `Reserve` of its Fervour and under
	 * command since `Since` seconds, so the oldest is named rather than left to a tie.
	 */
	ACataclysmMinion* Raise(const FHolder& Holder, const TCHAR* Kind, const FVector& Where, float BlastMetres,
							float Reserve = 0.0f, float Since = 0.0f, UCataclysmSummonSkill* RaisedBy = nullptr)
	{
		ACataclysmMinion* Minion =
			ACataclysmMinion::Spawn(Holder.Actor, Where, /*Lifetime=*/60.0f, /*bBurns=*/false, FString(Kind));
		if (!Minion)
		{
			return nullptr;
		}
		// IT ACTS FROM THE FIRST MOMENT: how it rises or unfolds is no matter of these tests.
		Minion->StandsReady();
		Minion->RecordExplosionRadius(BlastMetres * M);
		Minion->SummonedBy = RaisedBy;
		Minion->CommandedSinceSeconds = Since;
		if (Reserve > 0.0f)
		{
			UCataclysmCommand::HoldReserve(Holder.Actor, Minion, Reserve);
		}
		return Minion;
	}

	/** What an actor's health is, or its maximum. */
	float HealthOf(const AActor* Actor, bool bMaximum = false)
	{
		const UAbilitySystemComponent* Held = UCataclysmTargeting::AbilitySystemOf(Actor);
		return Held ? Held->GetNumericAttribute(bMaximum ? UCataclysmVitalAttributeSet::GetMaxHealthAttribute()
														 : UCataclysmVitalAttributeSet::GetHealthAttribute())
					: -1.0f;
	}

	/** Write an actor's health as this share of its maximum. */
	void SetHealthShareOf(const AActor* Actor, float Share)
	{
		if (UAbilitySystemComponent* Held = UCataclysmTargeting::AbilitySystemOf(Actor))
		{
			Held->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(),
										  HealthOf(Actor, /*bMaximum=*/true) * Share);
		}
	}

	/** Give an actor this maximum health, and all of it. */
	void SetMaximumHealthOf(const AActor* Actor, float Maximum)
	{
		if (UAbilitySystemComponent* Held = UCataclysmTargeting::AbilitySystemOf(Actor))
		{
			Held->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), Maximum);
			Held->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), Maximum);
		}
	}

	/** One hit of `Foe`'s on `Struck`, of this much before its defences. A tick of damage over time when asked for one. */
	void HitBy(const FFoe& Foe, AActor* Struck, float Damage, bool bTick = false)
	{
		FCataclysmHitDelivery Sent;
		Sent.bIsDamageOverTime = bTick;
		UCataclysmSkillEffects::ApplyDirectDamage(Foe.Actor, Struck, Damage, Sent);
	}

	/** Several bodies with a name each, for a test to ask which of them a hit hurt. */
	struct FBodies
	{
		void Add(const TCHAR* Name, AActor* Body, const FVector& Where)
		{
			Names.Add(Name);
			Bodies.Add(Body);
			Places.Add(Where);
		}

		/** Put each back where it was made and full of health, so what a step moved or healed does not count. */
		void Restore() const
		{
			for (int32 Index = 0; Index < Bodies.Num(); ++Index)
			{
				Bodies[Index]->SetActorLocation(Places[Index]);
				SetHealthShareOf(Bodies[Index], 1.0f);
			}
		}

		/** The names of those that are not full of health, "nobody" for none. */
		FString Hurt() const
		{
			TArray<FString> Lost;
			for (int32 Index = 0; Index < Bodies.Num(); ++Index)
			{
				if (HealthOf(Bodies[Index]) < HealthOf(Bodies[Index], /*bMaximum=*/true) - 0.5f)
				{
					Lost.Add(Names[Index]);
				}
			}
			return Lost.IsEmpty() ? FString(TEXT("nobody")) : FString::Join(Lost, TEXT(" and "));
		}

		TArray<FString> Names;
		TArray<AActor*> Bodies;
		TArray<FVector> Places;
	};

	/**
	 * Take away what decides for each of these creatures, so that it does only what the test has it do. A creature that is to
	 * be taken goes in here BEFORE the take: it loses its owner with its controller, and a thrall's owner is its commander.
	 */
	void StopTheirOwnDecisions(std::initializer_list<ACharacter*> Creatures)
	{
		for (ACharacter* Each : Creatures)
		{
			if (AController* Brain = Each ? Each->GetController() : nullptr)
			{
				Brain->UnPossess();
			}
		}
	}

	bool Stands(const ACataclysmMinion* Minion)
	{
		return IsValid(Minion) && !Minion->IsActorBeingDestroyed() && !UCataclysmSkillEffects::IsDead(Minion);
	}

	/** What `Holder` takes from `Twin` with one area hit of `Skill` at `Percent` of its weapon: a detonation's figure. */
	float TakenByTheSkill(const FHolder& Holder, const FFoe& Twin, UCataclysmSkillTemplate* Skill, float Percent)
	{
		const float Before = Twin.Health();
		FCataclysmHitDelivery AsTheSkill;
		AsTheSkill.bIsArea = true;
		AsTheSkill.Skill = Skill;
		UCataclysmSkillEffects::ApplyHit(Holder.Actor, Twin.Actor, Percent, Skill->SkillTagsForStats(), AsTheSkill);
		return Before - Twin.Health();
	}

	/** Three blows of `Minion`'s, "three times its own hit", before any row. */
	float ThreeOfItsOwnBlows(const ACataclysmMinion* Minion)
	{
		return Minion ? Minion->OwnDamagePerHit * 3.0f : 0.0f;
	}

	/** Barrow Guard's own cells, one guard a use. */
	const TCHAR* const OneGuard = TEXT("Radius=5; Minions=BarrowGuard:1; FervourReserve=10; Permanent=1");

	/** Remains of `Fallen` left for `Holder` this many metres from the origin, as if it had been of this rung. */
	ACataclysmRemainsMarker* LeaveRemains(const FHolder& Holder, const FFoe& Fallen, int32 Rung, float XMetres)
	{
		ACataclysmRemainsMarker* Left = UCataclysmRemains::LeaveFor(
			Holder.Actor, Fallen.Actor, FVector(XMetres * M, 0, 0), /*bEvenWithoutTheFlag=*/true);
		if (Left)
		{
			Left->RarityStep = Rung;
		}
		return Left;
	}

	bool RoseOnRemains(const ACataclysmMinion* Minion)
	{
		return Minion && Minion->TypeTags.HasTagExact(UCataclysmRemains::RaisedOnRemainsTag());
	}

	/** Tell the giants' tally `Holder` killed `Victim`, as a death notice does. */
	void TellTheTally(const FHolder& Holder, const FFoe& Victim)
	{
		FCataclysmDeathNotice Notice;
		Notice.Victim = Victim.Actor;
		Notice.Killer = Holder.Actor;
		Notice.Location = Victim.Actor->GetActorLocation();
		UCataclysmBoneGiants::NoteDeath(Holder.Actor, Notice);
	}
}

// ==========================================================================
// 1. Grave Pact
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTreeEditGravePactTest,
	"Cataclysm.NecromancerTreeEdit.TheNearestMinionWithALifespanDiesInPlaceOfAPermanentOne",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * GRAVE PACT (Necromancer_keystone_lg_kC): "When damage would kill one of your permanent minions, the minion nearest to it
 * that has a lifespan, within 8 metres, dies instead, and the permanent one is restored to 30% of its maximum health." A
 * guard 20 metres from its commander, with around it an imp at 3 metres, one at 6 and one at 10, which stands nearest to
 * the commander, and at 1 and 2 metres a second guard and a turret. Three blows that would kill it: the imp at 3 metres
 * dies, then the one at 6, then the guard, for the imp at 10 is too far and neither the other guard nor the turret dies
 * for it. A thrall is saved as a guard is. CONTROLS: an imp is not saved, and without the node the guard dies at once.
 */
bool FCataclysmTreeEditGravePactTest::RunTest(const FString&)
{
	using namespace CataclysmNecromancerTreeEditTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FNecromancer Holder(World, FVector::ZeroVector);
	const FFoe Striker(World, FVector(60 * M, 0, 0));
	const auto Raised = [&Holder](const TCHAR* Kind, float XMetres, float YMetres, bool bPermanent = false)
	{
		ACataclysmMinion* Made = Raise(Holder, Kind, FVector(XMetres * M, YMetres * M, 0), 0.0f);
		if (bPermanent)
		{
			UCataclysmNecromancerArmy::MakePermanent(Made);
		}
		return Made;
	};
	const auto WouldKill = [&Striker](AActor* Struck)
	{
		FCataclysmHitDelivery Sure;
		Sure.bCannotBeEvaded = true;
		UCataclysmSkillEffects::ApplyDirectDamage(Striker.Actor, Struck, 10000000.0f, Sure);
	};
	const FRows GravePact{{UCataclysmNecromancerArmy::AnotherDiesForAPermanentOneStat, Flat(30.0f)}};

	ACataclysmMinion* Guard = Raised(TEXT("BarrowGuard"), 20.0f, 0.0f, /*bPermanent=*/true);
	ACataclysmMinion* OtherGuard = Raised(TEXT("BarrowGuard"), 20.0f, 1.0f, /*bPermanent=*/true);
	ACataclysmMinion* Turret = Raised(TEXT("BoltTurret"), 20.0f, -2.0f);
	ACataclysmMinion* AtThree = Raised(TEXT("Imp"), 23.0f, 0.0f);
	ACataclysmMinion* AtSix = Raised(TEXT("Imp"), 26.0f, 0.0f);
	ACataclysmMinion* AtTen = Raised(TEXT("Imp"), 10.0f, 0.0f);
	if (!TestTrue(TEXT("set-up: two guards, a turret and three imps"),
				  Guard && OtherGuard && Turret && AtThree && AtSix && AtTen
					  && UCataclysmNecromancerArmy::IsPermanentMinion(Guard) && Turret->IsDeployable()))
	{
		return false;
	}
	int32 DeathsTold = 0;
	const FDelegateHandle Heard = Holder.System->OnActionEvent.AddLambda(
		[&DeathsTold](FName Told) { DeathsTold += Told == FName(TEXT("minion_death")) ? 1 : 0; });
	const auto ShareLeft = [](const AActor* Who) { return HealthOf(Who) / HealthOf(Who, /*bMaximum=*/true); };

	Holder.Hold(GravePact);
	WouldKill(Guard);
	TestTrue(TEXT("**THE GUARD STANDS**"), Stands(Guard));
	TestFalse(TEXT("**and the imp 3 metres from it is dead**"), Stands(AtThree));
	if (!Stands(Guard))
	{
		return false;
	}
	TestEqual(TEXT("**the guard has 30% of its maximum health**"), ShareLeft(Guard), 0.3f, 0.001f);
	TestEqual(TEXT("its commander is told of one minion's death"), DeathsTold, 1);
	TestTrue(TEXT("CONTROL: the imp at 6 metres, the other guard and the turret stand"),
			 Stands(AtSix) && Stands(OtherGuard) && Stands(Turret));

	WouldKill(Guard);
	TestTrue(TEXT("**struck again, the next nearest dies**"), Stands(Guard) && !Stands(AtSix));
	WouldKill(Guard);
	TestFalse(TEXT("**and with none within 8 metres the guard dies**"), Stands(Guard));
	TestTrue(TEXT("CONTROL: the imp 10 metres from it, the other guard and the turret stand"),
			 Stands(AtTen) && Stands(OtherGuard) && Stands(Turret));
	TestEqual(TEXT("three deaths told"), DeathsTold, 3);
	Holder.System->OnActionEvent.Remove(Heard);

	// A THRALL IS A PERMANENT MINION, and an imp is not one.
	const FFoe Taken(World, FVector(0, 30 * M, 0), /*Health=*/1000.0f);
	ACataclysmMinion* First = Raised(TEXT("Imp"), 2.0f, 30.0f);
	ACataclysmMinion* Second = Raised(TEXT("Imp"), 4.0f, 30.0f);
	if (TestTrue(TEXT("set-up: a thrall and two imps"),
				 UCataclysmCommand::Subjugate(Holder.Actor, Taken.Actor) && First && Second))
	{
		WouldKill(Taken.Actor);
		TestTrue(TEXT("**the imp nearest to a thrall dies in its place**"),
				 !UCataclysmSkillEffects::IsDead(Taken.Actor) && !Stands(First) && Stands(Second));
		TestEqual(TEXT("and the thrall has 30% of its maximum health"), ShareLeft(Taken.Actor), 0.3f, 0.001f);
		ACataclysmMinion* Third = Raised(TEXT("Imp"), 6.0f, 30.0f);
		WouldKill(Second);
		TestTrue(TEXT("CONTROL: nothing dies in an imp's place"), !Stands(Second) && Stands(Third));
	}

	Holder.Hold({});
	ACataclysmMinion* Beside = Raised(TEXT("Imp"), 20.0f, 3.0f);
	WouldKill(OtherGuard);
	TestTrue(TEXT("CONTROL: without the node a guard dies and the imp beside it stands"),
			 !Stands(OtherGuard) && Stands(Beside));
	return true;
}

// ==========================================================================
// 2. Grave Robber
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTreeEditGraveRobberTest,
	"Cataclysm.NecromancerTreeEdit.AMinionRaisedOnARarerEnemysRemainsTakesItsSizeHealthDamageAndPrice",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * GRAVE ROBBER (Necromancer_keystone_os_kB): "Minions raised on an Elite's, Legendary's or Herald's remains have that
 * rarity's size and extra health and damage, and reserve 1.5, 2 or 3 times the Fervour. A Boss counts as a Herald. The
 * nearest remains you have room for are used; their tag shows the rarity." One guard raised as usual, then one on the
 * remains of each rung, compared with it: 85, 242 and 533% more health, 40, 96 and 174% more damage, the rung's size, a
 * reach longer by what its body grew, the price, and the words on the tag. A Common's remains and a minion's, which have
 * no rung, change nothing. A skill that raises at 60% raises at 60% of an Elite's figures, and a row that comes later
 * reaches that guard at the same share. CONTROL: without the node a guard rises on a Herald's remains as on any others.
 */
bool FCataclysmTreeEditGraveRobberTest::RunTest(const FString&)
{
	using namespace CataclysmNecromancerTreeEditTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FNecromancer Holder(World, FVector::ZeroVector, /*Pool=*/1000.0f);
	const FFoe Fallen(World, FVector(60 * M, 0, 0));
	UCataclysmSummonSkill* Guards =
		Grant<UCataclysmSummonSkill>(Holder, ECataclysmAbilitySlot::Ultimate, OneGuard, TEXT("Barrow Guard"));
	const ACataclysmMinion* Usual = Guards ? Guards->SummonOne() : nullptr;
	if (!TestTrue(TEXT("set-up: a guard raised as usual, reserving Fervour"), Usual && Usual->ReservedFervour > 0.0f))
	{
		return false;
	}
	const float UsualHealth = HealthOf(Usual, /*bMaximum=*/true);
	const float UsualBody = Usual->GetCapsuleComponent()->GetScaledCapsuleRadius();
	const auto SizeOf = [Usual](const ACataclysmMinion* Guard)
	{
		return static_cast<float>(Guard->GetActorScale3D().X / Usual->GetActorScale3D().X);
	};
	const auto RaisedOn = [&Holder, &Fallen, Guards](int32 Rung, FString& OutTag)
	{
		OutTag = UCataclysmRemains::TagOf(Holder.Actor, LeaveRemains(Holder, Fallen, Rung, 2.0f));
		return Guards->SummonOne();
	};
	const TPair<const TCHAR*, FCataclysmStatModifier> Reaches{UCataclysmRemains::RaiseReachMetresStat, Flat(5.0f)};
	const TPair<const TCHAR*, FCataclysmStatModifier> Robber{UCataclysmRemains::TakesRarityStat, Flat(1.0f)};

	struct FRung
	{
		int32 Rung;
		const TCHAR* Tag;
		float Health;
		float Damage;
		float Size;
		float Price;
	};
	const FRung Rungs[] = {
		{-1, TEXT("Remains"), 1.0f, 1.0f, 1.0f, 1.0f},
		{0, TEXT("Remains"), 1.0f, 1.0f, 1.0f, 1.0f},
		{1, TEXT("Elite remains"), 1.85f, 1.40f, 1.2f, 1.5f},
		{2, TEXT("Legendary remains"), 3.42f, 1.96f, 1.44f, 2.0f},
		{3, TEXT("Herald remains"), 6.33f, 2.74f, 1.728f, 3.0f},
		{4, TEXT("Herald remains"), 6.33f, 2.74f, 1.728f, 3.0f},
		{5, TEXT("Herald remains"), 6.33f, 2.74f, 1.728f, 3.0f},
	};
	Holder.Hold({Reaches, Robber});
	for (const FRung& Each : Rungs)
	{
		FString Tag;
		ACataclysmMinion* Guard = RaisedOn(Each.Rung, Tag);
		const FString On = FString::Printf(TEXT("on the remains of rung %d, "), Each.Rung);
		if (!TestTrue(*(On + TEXT("set-up: a guard rises")), RoseOnRemains(Guard)))
		{
			continue;
		}
		TestEqual(*(On + TEXT("its health against a usual guard's")), HealthOf(Guard, /*bMaximum=*/true) / UsualHealth,
				  Each.Health, 0.01f);
		TestEqual(*(On + TEXT("which it has in full")), HealthOf(Guard), HealthOf(Guard, /*bMaximum=*/true), 0.01f);
		TestEqual(*(On + TEXT("its own hit")), Guard->OwnDamagePerHit / Usual->OwnDamagePerHit, Each.Damage, 0.01f);
		TestEqual(*(On + TEXT("its size")), SizeOf(Guard), Each.Size, 0.001f);
		TestEqual(*(On + TEXT("its reach, longer by what its body grew")), Guard->ReachCm - Usual->ReachCm,
				  UsualBody * (Each.Size - 1.0f), 0.1f);
		TestEqual(*(On + TEXT("the Fervour it reserves")), Guard->ReservedFervour / Usual->ReservedFervour, Each.Price,
				  0.001f);
		TestEqual(*(On + TEXT("the words on the tag")), Tag, FString(Each.Tag));
		Guard->Destroy();
	}

	// AT 60% BY ITS SKILL, as Exhume's two Reapers are, and on an Elite's remains: the two shares multiply.
	FString Unused;
	const TPair<const TCHAR*, FCataclysmStatModifier> AtSixty{UCataclysmSummonSkill::SummonHealthAndDamageStat,
															  Row(ECataclysmStatBucket::More, -40.0f)};
	Holder.Hold({Reaches, Robber, AtSixty});
	ACataclysmMinion* Weaker = RaisedOn(1, Unused);
	if (TestTrue(TEXT("set-up: a guard at 60% rises on an Elite's remains"), RoseOnRemains(Weaker)))
	{
		TestEqual(TEXT("**60% of an Elite's health**"), HealthOf(Weaker, /*bMaximum=*/true) / UsualHealth, 0.6f * 1.85f,
				  0.01f);
		TestEqual(TEXT("**and of its damage**"), Weaker->OwnDamagePerHit / Usual->OwnDamagePerHit, 0.6f * 1.4f, 0.01f);
		Holder.Hold({Reaches, Robber, AtSixty, {TEXT("minion_health"), Increased(50.0f)}});
		UCataclysmNecromancerArmy::HealthStep(Weaker);
		TestEqual(TEXT("**and 50% increased minion health taken later reaches it at that share**"),
				  HealthOf(Weaker, /*bMaximum=*/true) / UsualHealth, 0.6f * 1.85f * 1.5f, 0.02f);
	}

	Holder.Hold({Reaches});
	FString PlainTag;
	const ACataclysmMinion* Plain = RaisedOn(3, PlainTag);
	TestTrue(TEXT("CONTROL: without the node a guard on a Herald's remains is a usual one"),
			 RoseOnRemains(Plain) && FMath::IsNearlyEqual(HealthOf(Plain, /*bMaximum=*/true), UsualHealth, 0.5f)
				 && FMath::IsNearlyEqual(Plain->OwnDamagePerHit, Usual->OwnDamagePerHit, 0.01f)
				 && FMath::IsNearlyEqual(SizeOf(Plain), 1.0f, 0.001f)
				 && FMath::IsNearlyEqual(Plain->ReservedFervour, Usual->ReservedFervour, 0.001f));
	TestEqual(TEXT("CONTROL: and the tag says no rarity"), PlainTag, FString(TEXT("Remains")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTreeEditGraveRobberRoomTest,
	"Cataclysm.NecromancerTreeEdit.TheNearestRemainsYouHaveRoomForAreRaisedOnAndWithNoneAMinionRisesAsUsual",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "The nearest remains you have room for are used", with a pool of 25 and a guard's 10. A Herald's remains 1 metre off,
 * where a guard would reserve 30, and an Elite's 2 metres off, where it reserves 15. The first guard rises on the Elite's;
 * the second, with 10 left, rises as usual at the origin and the Herald's stay; a third has no room. CONTROL: without the
 * node, with the two guards gone, one rises on the Herald's for 10, because they are the nearest.
 */
bool FCataclysmTreeEditGraveRobberRoomTest::RunTest(const FString&)
{
	using namespace CataclysmNecromancerTreeEditTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FNecromancer Holder(World, FVector::ZeroVector, /*Pool=*/25.0f);
	const FFoe Fallen(World, FVector(60 * M, 0, 0));
	UCataclysmSummonSkill* Guards =
		Grant<UCataclysmSummonSkill>(Holder, ECataclysmAbilitySlot::Ultimate, OneGuard, TEXT("Barrow Guard"));
	const ACataclysmRemainsMarker* Heralds = LeaveRemains(Holder, Fallen, 3, 1.0f);
	const ACataclysmRemainsMarker* Elites = LeaveRemains(Holder, Fallen, 1, 2.0f);
	if (!TestTrue(TEXT("set-up: the skill and two remains"), Guards && Heralds && Elites))
	{
		return false;
	}
	Holder.Hold({{UCataclysmRemains::RaiseReachMetresStat, Flat(5.0f)}, {UCataclysmRemains::TakesRarityStat, Flat(1.0f)}});

	ACataclysmMinion* First = Guards->SummonOne();
	TestTrue(TEXT("**the first guard rises on the Elite's remains and not on the Herald's, which are nearer**"),
			 RoseOnRemains(First) && !IsValid(Elites) && IsValid(Heralds));
	TestEqual(TEXT("and reserves one and a half times its 10"), First ? First->ReservedFervour : -1.0f, 15.0f, 0.01f);

	ACataclysmMinion* Second = Guards->SummonOne();
	TestTrue(TEXT("**with 10 left the second rises as usual and the Herald's remains stay**"),
			 Second && !RoseOnRemains(Second) && IsValid(Heralds));
	TestEqual(TEXT("for its 10"), Second ? Second->ReservedFervour : -1.0f, 10.0f, 0.01f);
	TestTrue(TEXT("where a guard rises, not where the remains lie"),
			 Second && FVector::Dist2D(Second->GetActorLocation(), FVector::ZeroVector) < 0.5f * M);
	TestNull(TEXT("and a third has no room"), Guards->SummonOne());
	if (!First || !Second)
	{
		return false;
	}

	First->Destroy();
	Second->Destroy();
	Holder.Hold({{UCataclysmRemains::RaiseReachMetresStat, Flat(5.0f)}});
	const ACataclysmMinion* Plain = Guards->SummonOne();
	TestTrue(TEXT("CONTROL: without the node one rises on the Herald's, the nearest"),
			 RoseOnRemains(Plain) && !IsValid(Heralds));
	TestEqual(TEXT("CONTROL: for its 10"), Plain ? Plain->ReservedFervour : -1.0f, 10.0f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTreeEditGraveRobberRepriceTest,
	"Cataclysm.NecromancerTreeEdit.AGuardRaisedOnAHeraldsRemainsKeepsAHeraldsPriceWhenItsSkillLevels",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A skill's level lowers what its standing minions reserve. A guard raised on a Herald's remains reserves 30 at level 1 and
 * 30 x 0.72028 at level 10, not a usual guard's 10 x 0.72028, which the guard beside it, the CONTROL, goes down to. The
 * minion form of `Cataclysm.LevelCosts.AHeraldThrallIsRepricedAtAHeraldsFigureWhenItsSkillLevels`.
 */
bool FCataclysmTreeEditGraveRobberRepriceTest::RunTest(const FString&)
{
	using namespace CataclysmNecromancerTreeEditTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FPlayer Player(World);
	const FFoe Fallen(World, FVector(60 * M, 0, 0));
	const ACataclysmPlayerCharacter* Character = Cast<ACataclysmPlayerCharacter>(Player.Actor);
	ACataclysmPlayerState* State = Character ? Character->GetPlayerState<ACataclysmPlayerState>() : nullptr;
	UCataclysmSummonSkill* Guards = Player.IsUsable()
		? Grant<UCataclysmSummonSkill>(Player, ECataclysmAbilitySlot::Ultimate, OneGuard, TEXT("Barrow Guard"))
		: nullptr;
	if (!TestTrue(TEXT("set-up: a possessed player with the summon skill"), State && Guards))
	{
		return false;
	}
	const FName Skill(TEXT("Death_Greatsword_Ultimate"));
	Guards->SkillRow = Skill;
	const ACataclysmMinion* Usual = Guards->SummonOne();
	Player.Hold({{UCataclysmRemains::RaiseReachMetresStat, Flat(5.0f)}, {UCataclysmRemains::TakesRarityStat, Flat(1.0f)}});
	LeaveRemains(Player, Fallen, 3, 2.0f);
	const ACataclysmMinion* Heralds = Guards->SummonOne();
	if (!TestTrue(TEXT("set-up: a usual guard and one on a Herald's remains"), Usual && RoseOnRemains(Heralds))
		|| !TestEqual(TEXT("set-up: at level 1 they reserve 10"), Usual->ReservedFervour, 10.0f, 0.01f)
		|| !TestEqual(TEXT("set-up: and 30"), Heralds->ReservedFervour, 30.0f, 0.01f))
	{
		return false;
	}

	State->SetSkillExperience(Skill, UCataclysmSkillLevels::ExperienceToReach(10));
	TestEqual(TEXT("set-up: the skill is at level 10"), State->SkillLevelOf(Skill), 10);
	TestEqual(TEXT("CONTROL: the usual guard reserves 10 x 0.72028"), Usual->ReservedFervour, 7.2028f, 0.01f);
	TestEqual(TEXT("**and the one on a Herald's remains three times that**"), Heralds->ReservedFervour, 21.6084f, 0.01f);
	return true;
}

// ==========================================================================
// 3. Bone Armour
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTreeEditBoneArmourTest,
	"Cataclysm.NecromancerTreeEdit.YourNearestMinionThatCanTakesAHeavyHitForYou",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * BONE ARMOUR (Necromancer_keystone_gr_kA): "A hit of more than 10% of your maximum health, counted before your defences,
 * is taken for you by your nearest minion within 6 metres that can. Each minion can do this once every 20 seconds, all of
 * them together once every 4 seconds." A character of 100,000 health with a bolt turret, a machine, at 1 metre, guards at 2
 * and 4 metres and one at 7. It asks after each hit who lost health: a hit of 10,000 and a tick are the character's; a
 * larger hit is the near guard's; another at once and after 3 seconds is the character's, because all of them rest; after 4
 * seconds it is the second guard's; after 4 more the character's, because both have had their turn and the third is too far;
 * and 20 seconds after its first the near guard's again. Interpose is asked first: a hit it takes leaves the turn unused.
 * CONTROL: with no row every hit is the character's.
 */
bool FCataclysmTreeEditBoneArmourTest::RunTest(const FString&)
{
	using namespace CataclysmNecromancerTreeEditTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	IConsoleVariable* InterposeRoll = IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.InterposeRoll"));
	if (!TestNotNull(TEXT("set-up: Interpose's roll can be pinned"), InterposeRoll))
	{
		return false;
	}
	ON_SCOPE_EXIT { InterposeRoll->Set(-1.0f, ECVF_SetByConsole); };
	const FNecromancer Holder(World, FVector::ZeroVector);
	const FFoe Foe(World, FVector(60 * M, 0, 0));

	FBodies Everyone;
	Everyone.Add(TEXT("the character"), Holder.Actor, FVector::ZeroVector);
	const auto AddMinion = [this, &Holder, &Everyone](const TCHAR* Name, const TCHAR* Kind, const FVector& Where)
	{
		ACataclysmMinion* Minion = Raise(Holder, Kind, Where, 5.0f);
		if (TestNotNull(*FString::Printf(TEXT("set-up: %s"), Name), Minion))
		{
			SetMaximumHealthOf(Minion, 1000000.0f);
			Everyone.Add(Name, Minion, Where);
		}
	};
	AddMinion(TEXT("the turret"), TEXT("BoltTurret"), FVector(0, 1 * M, 0));
	AddMinion(TEXT("the near guard"), TEXT("BarrowGuard"), FVector(2 * M, 0, 0));
	AddMinion(TEXT("the second guard"), TEXT("BarrowGuard"), FVector(-4 * M, 0, 0));
	AddMinion(TEXT("the far guard"), TEXT("BarrowGuard"), FVector(0, -7 * M, 0));
	if (Everyone.Bodies.Num() != 5)
	{
		return false;
	}
	const auto HurtBy = [&Holder, &Foe, &Everyone](float Damage, bool bTick = false)
	{
		Everyone.Restore();
		HitBy(Foe, Holder.Actor, Damage, bTick);
		return Everyone.Hurt();
	};
	const FString You(TEXT("the character"));
	const FString NearGuard(TEXT("the near guard"));
	const FString SecondGuard(TEXT("the second guard"));

	TestEqual(TEXT("CONTROL: with no row a hit of 12,000 is the character's"), HurtBy(12000.0f), You);
	const TPair<const TCHAR*, FCataclysmStatModifier> Armour{UCataclysmNecromancerArmy::TakesHitsAbovePercentStat,
															 Flat(10.0f)};
	Holder.Hold({Armour});
	TestEqual(TEXT("a hit of 10,000, which is not more than 10%, is the character's"), HurtBy(10000.0f), You);
	TestEqual(TEXT("and so is a tick of 12,000"), HurtBy(12000.0f, /*bTick=*/true), You);
	TestEqual(TEXT("**a hit of 10,010 is the near guard's, and not the turret's, which is nearer**"), HurtBy(10010.0f),
			  NearGuard);
	TestEqual(TEXT("the next at once is the character's"), HurtBy(12000.0f), You);
	CataclysmTestWorld::RunClock(World, 3.0f);
	TestEqual(TEXT("and so it is after 3 seconds"), HurtBy(12000.0f), You);
	CataclysmTestWorld::RunClock(World, 1.5f);
	TestEqual(TEXT("**after 4 seconds it is the second guard's, because the near one has had its turn**"),
			  HurtBy(12000.0f), SecondGuard);
	CataclysmTestWorld::RunClock(World, 4.5f);
	TestEqual(TEXT("**after 4 more it is the character's: the third guard stands 7 metres off**"), HurtBy(12000.0f), You);
	CataclysmTestWorld::RunClock(World, 11.5f);
	TestEqual(TEXT("20 seconds after its first turn the near guard takes one again"), HurtBy(12000.0f), NearGuard);

	CataclysmTestWorld::RunClock(World, 21.0f);
	Holder.Hold({Armour, {UCataclysmAbilitySystemComponent::InterposeChanceStat, Flat(3.0f)}});
	InterposeRoll->Set(0.0f, ECVF_SetByConsole);
	TestEqual(TEXT("with Interpose's roll won the near guard takes the hit"), HurtBy(12000.0f), NearGuard);
	InterposeRoll->Set(100.0f, ECVF_SetByConsole);
	TestEqual(TEXT("**and with it lost it takes the next one at once: Interpose used no turn**"), HurtBy(12000.0f),
			  NearGuard);
	TestEqual(TEXT("which this one did"), HurtBy(12000.0f), You);
	return true;
}

// ==========================================================================
// 4. Strength in Numbers
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTreeEditStrengthInNumbersTest,
	"Cataclysm.NecromancerTreeEdit.YourMinionsNearAnEnemyYouHitStrikeItTooOnceASecondEach",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * STRENGTH IN NUMBERS (Necromancer_capstone_25, option 3): "When you hit an enemy, each of your minions within 10 metres of
 * it strikes it too, at most once a second each, for 25% of the damage of that minion's own hits. These strikes count as the
 * minions' own hits and kills and never set off more of them." A player hits a creature 20 metres off that has a guard at 5
 * metres, a Skeletal Mage at 9 and a thrall at 2, and also a guard at 12, a stunned imp and a turret beside it. Every blow
 * the creature takes is heard with who dealt it and what was sent, but not the ticks of the burn that a thrall's blow
 * leaves. The first three strike once a second for a quarter of their own blow. Of two creatures hit together a minion
 * strikes the one nearest to it, and only that one, and the guard at 12 metres from the first is 7.6 from the second and
 * strikes that; for one that the player's own hit kills nobody uses its turn. None of them decides anything by itself: what
 * drives them is taken away. Under Conduit a guard's own blow sets the strikes off and a strike does not, and neither does
 * the half of one that Unchained Fury chains to another enemy. CONTROL: with no row only the player's hit lands.
 */
bool FCataclysmTreeEditStrengthInNumbersTest::RunTest(const FString&)
{
	using namespace CataclysmNecromancerTreeEditTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FPlayer Player(World);
	UCataclysmCombatEvents* Events = UCataclysmCombatEvents::In(World);
	if (!TestTrue(TEXT("set-up: a player, and the floor's combat events"), Player.IsUsable() && Events))
	{
		return false;
	}
	const FFoe Struck(World, FVector(20 * M, 0, 0), /*Health=*/10000000.0f);
	const FFoe Second(World, FVector(15 * M, -3 * M, 0), /*Health=*/10000000.0f);
	const FFoe Taken(World, FVector(22 * M, 0, 0));
	Taken.System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 400.0f);
	StopTheirOwnDecisions({Taken.Actor});
	ACataclysmMinion* Guard = Raise(Player, TEXT("BarrowGuard"), FVector(15 * M, 0, 0), 5.0f);
	ACataclysmMinion* Mage = Raise(Player, TEXT("SkeletalMage"), FVector(20 * M, 9 * M, 0), 5.0f);
	ACataclysmMinion* FarGuard = Raise(Player, TEXT("BarrowGuard"), FVector(8 * M, 0, 0), 5.0f);
	ACataclysmMinion* Stunned = Raise(Player, TEXT("Imp"), FVector(21 * M, 2 * M, 0), 5.0f);
	ACataclysmMinion* Turret = Raise(Player, TEXT("BoltTurret"), FVector(21 * M, -2 * M, 0), 5.0f);
	if (!TestTrue(TEXT("set-up: two guards, a mage, an imp and a turret"), Guard && Mage && FarGuard && Stunned && Turret)
		|| !TestTrue(TEXT("set-up: a thrall"), UCataclysmCommand::Subjugate(Player.Actor, Taken.Actor))
		|| !TestTrue(TEXT("set-up: the imp is stunned"),
					 UCataclysmSkillEffects::ApplyStun(Struck.Actor, Stunned, /*DurationSeconds=*/600.0f,
													   /*DamageDealt=*/0.0f, /*bStunIsDesigned=*/true)))
	{
		return false;
	}
	StopTheirOwnDecisions({Struck.Actor, Second.Actor, Guard, Mage, FarGuard, Stunned, Turret});
	TestTrue(TEXT("set-up: the thrall is under command"),
			 UCataclysmCommand::ThingsCommandedBy(Player.Actor).Contains(Taken.Actor));

	// WHO STRUCK WHOM, AND FOR WHAT, in the order the blows landed. A TICK IS NO BLOW: a thrall sets alight what it strikes
	// (Subjugate's row), and the fire's ticks, one a second, are announced in the thrall's name.
	const TMap<const AActor*, FString> Names{{Player.Actor, TEXT("player")}, {Guard, TEXT("guard")},
											 {Mage, TEXT("mage")}, {FarGuard, TEXT("far guard")}, {Stunned, TEXT("imp")},
											 {Turret, TEXT("turret")}, {Taken.Actor, TEXT("thrall")}};
	TArray<FString> Heard;
	TMap<FString, float> Sent;
	int32 Ticks = 0;
	const FDelegateHandle Listening = Events->OnHit.AddLambda([&](const FCataclysmHitNotice& Notice)
	{
		if (Notice.bDamageOverTime)
		{
			++Ticks;
			return;
		}
		if (Notice.Target == Struck.Actor || Notice.Target == Second.Actor)
		{
			const FString Name = Names.FindRef(Notice.DealtBy);
			Heard.Add(Notice.Target == Second.Actor ? Name + TEXT(" on the second") : Name);
			Sent.Add(Name, Notice.Sent);
		}
	});
	const auto AreHeard = [&Heard]()
	{
		Heard.Sort();
		const FString All = FString::Join(Heard, TEXT(", "));
		Heard.Reset();
		return All;
	};
	const auto YouHit = [&Player](const FFoe& Foe)
	{
		UCataclysmSkillEffects::ApplyHit(Player.Actor, Foe.Actor, 100.0f, FGameplayTagContainer(),
										 FCataclysmHitDelivery());
	};
	const FString AllThree(TEXT("guard, mage, player, thrall"));

	// WHAT EACH OF THE THREE DEALS WITH ITS OWN BLOW.
	Guard->AttackTarget(Struck.Actor);
	Mage->AttackTarget(Struck.Actor);
	Taken.Actor->AttackTarget(Struck.Actor);
	const TMap<FString, float> OwnBlows = Sent;
	TestEqual(TEXT("set-up: each of the three deals a blow of its own"), AreHeard(), FString(TEXT("guard, mage, thrall")));

	YouHit(Struck);
	CataclysmTestWorld::RunClock(World, 0.1f);
	TestEqual(TEXT("CONTROL: with no row your hit is yours alone"), AreHeard(), FString(TEXT("player")));

	const TPair<const TCHAR*, FCataclysmStatModifier> Numbers{UCataclysmNecromancerArmy::StrikesWhatYouHitPercentStat,
															  Flat(25.0f)};
	Player.Hold({Numbers});
	YouHit(Struck);
	CataclysmTestWorld::RunClock(World, 0.1f);
	TestEqual(TEXT("**YOUR HIT IS FOLLOWED BY THE GUARD, THE MAGE AND THE THRALL**, and by neither the guard at 12 metres "
				   "nor the stunned imp nor the turret"), AreHeard(), AllThree);
	for (const TCHAR* Name : {TEXT("guard"), TEXT("mage"), TEXT("thrall")})
	{
		TestEqual(*FString::Printf(TEXT("**the %s's strike is a quarter of its own blow**"), Name), Sent.FindRef(Name),
				  OwnBlows.FindRef(Name) * 0.25f, OwnBlows.FindRef(Name) * 0.001f);
	}
	YouHit(Struck);
	CataclysmTestWorld::RunClock(World, 0.5f);
	TestEqual(TEXT("**your next hit within a second is yours alone**"), AreHeard(), FString(TEXT("player")));
	CataclysmTestWorld::RunClock(World, 0.5f);
	YouHit(Struck);
	CataclysmTestWorld::RunClock(World, 0.1f);
	TestEqual(TEXT("and after a second they strike again"), AreHeard(), AllThree);

	CataclysmTestWorld::RunClock(World, 1.0f);
	YouHit(Struck);
	YouHit(Second);
	CataclysmTestWorld::RunClock(World, 0.1f);
	TestEqual(TEXT("**of two enemies hit together each strikes the one nearest to it, and one only**"), AreHeard(),
			  FString(TEXT("far guard on the second, guard on the second, mage, player, player on the second, thrall")));

	CataclysmTestWorld::RunClock(World, 1.0f);
	{
		const FFoe Weak(World, FVector(17 * M, 0, 0), /*Health=*/10.0f);
		YouHit(Weak);
		TestTrue(TEXT("set-up: your own hit kills this one"), UCataclysmSkillEffects::IsDead(Weak.Actor));
		CataclysmTestWorld::RunClock(World, 0.1f);
	}
	TestEqual(TEXT("nobody strikes an enemy your hit killed"), AreHeard(), FString());
	YouHit(Struck);
	CataclysmTestWorld::RunClock(World, 0.1f);
	TestEqual(TEXT("**and nobody has used its turn on it**"), AreHeard(), AllThree);

	// UNDER CONDUIT A MINION'S HIT IS YOURS. The mage's second runs out a moment after the strikes have landed.
	Player.Hold({Numbers, {TEXT("minion_hits_count_as_yours"), Flat(1.0f)}});
	const auto WithTheMageRestedSoonAfter = [World, Mage](const TFunction<void()>& Hit)
	{
		CataclysmTestWorld::RunClock(World, 1.0f);
		UCataclysmArmyMark::On(Mage)->StruckWithYouAtSeconds = World->GetTimeSeconds() - 0.92;
		Hit();
		CataclysmTestWorld::RunClock(World, 0.4f);
	};
	WithTheMageRestedSoonAfter([&]() { YouHit(Struck); });
	TestEqual(TEXT("**a strike sets off no more of them, though it is your hit**"), AreHeard(),
			  FString(TEXT("guard, player, thrall")));
	WithTheMageRestedSoonAfter([&]() { YouHit(Struck); CataclysmTestWorld::RunClock(World, 0.1f); FarGuard->DeliverBlowTo(Struck.Actor, 1.0f); });
	TestEqual(TEXT("CONTROL: a minion's own hit does"), AreHeard(),
			  FString(TEXT("far guard, guard, mage, player, thrall")));

	// AND THE HALF OF A STRIKE THAT A RUNNING BUFF CHAINS TO THE SECOND ENEMY, 5.8 metres from the first. The guard 12 metres
	// from the first is within 10 of the second, rested, and strikes it if that half sets anything off.
	UCataclysmSelfBuffSkill* Chain = Grant<UCataclysmSelfBuffSkill>(Player, ECataclysmAbilitySlot::Support,
																	TEXT("Duration=60; Radius=10"), TEXT("A chain"));
	Player.Hold({Numbers, {TEXT("minion_hits_count_as_yours"), Flat(1.0f)},
				 {UCataclysmSelfBuffSkill::BuffMeleeHitsChainMetresStat, Flat(7.0f)}});
	if (!TestNotNull(TEXT("set-up: a buff that chains melee hits"), Chain))
	{
		return false;
	}
	Chain->ManaCostOverride = 0.0f;
	Chain->FervourCostOverride = 0.0f;
	TestTrue(TEXT("set-up: and it runs"),
			 Player.System->TryActivateAbility(Chain->GetCurrentAbilitySpecHandle(), /*bAllowRemoteActivation=*/false)
				 && Chain->IsActive());
	CataclysmTestWorld::RunClock(World, 1.0f);
	YouHit(Struck);
	CataclysmTestWorld::RunClock(World, 0.4f);
	TestEqual(TEXT("**THE HALF OF A STRIKE CHAINED TO ANOTHER ENEMY SETS OFF NO MORE OF THEM**"), AreHeard(),
			  FString(TEXT("guard, guard on the second, mage, player, thrall, thrall on the second")));
	CataclysmTestWorld::RunClock(World, 1.0f);
	Guard->DeliverBlowTo(Struck.Actor, 1.0f);
	CataclysmTestWorld::RunClock(World, 0.1f);
	TestTrue(TEXT("CONTROL: the half of a minion's own blow does"), AreHeard().Contains(TEXT("far guard on the second")));
	AddInfo(FString::Printf(TEXT("STRENGTH IN NUMBERS: %d ticks of damage over time were heard and not counted."), Ticks));
	Events->OnHit.Remove(Listening);
	return true;
}

// ==========================================================================
// 5. Gathering Dark
// ==========================================================================

namespace CataclysmNecromancerTreeEditTest
{
	/** Gathering Dark's own row: 15 metres, for Heavy skills. */
	TPair<const TCHAR*, FCataclysmStatModifier> StartsFromAMinion()
	{
		return {UCataclysmNecromancerArmy::SkillStartsFromMinionMetresStat,
				Requiring(Flat(15.0f), CataclysmAbilitySlots::Tag(ECataclysmAbilitySlot::Heavy))};
	}

	/** A skill of these cells that carries its slot's tag, as a row's skill does, and costs nothing. */
	template <typename T>
	T* GrantFree(const FHolder& Holder, const TCHAR* Cells, ECataclysmAbilitySlot Slot = ECataclysmAbilitySlot::Heavy,
				 const TCHAR* Name = TEXT("A reaching swing"))
	{
		T* Skill = Grant<T>(Holder, Slot, Cells, Name);
		if (Skill)
		{
			Skill->SkillTags.AddTag(CataclysmAbilitySlots::Tag(Slot));
			Skill->ManaCostOverride = 0.0f;
			Skill->FervourCostOverride = 0.0f;
			Skill->CooldownOverride = 0.0f;
		}
		return Skill;
	}

	/** Have `Skill` aimed at this point from now on. */
	void AimAt(UCataclysmSkillTemplate* Skill, const FVector& Point)
	{
		Skill->ClickedTarget = Skill->GetAvatarActorFromActorInfo()->GetWorld()->SpawnActor<ATargetPoint>(
			Point, FRotator::ZeroRotator);
	}

	/** Press `Skill` aimed at this point. */
	bool UseAt(const FHolder& Holder, UCataclysmSkillTemplate* Skill, const FVector& Point)
	{
		if (!Skill)
		{
			return false;
		}
		AimAt(Skill, Point);
		return Holder.System->TryActivateAbility(Skill->GetCurrentAbilitySpecHandle(), /*bAllowRemoteActivation=*/false);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTreeEditGatheringDarkStartTest,
	"Cataclysm.NecromancerTreeEdit.AHeavySkillStartsFromTheMinionNearestToWhereYouAim",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * GATHERING DARK (Necromancer_capstone_50, option 3): "Your Heavy skills start from you or from a minion of yours within 15
 * metres, whichever is nearest to where you aim, and do not detonate that minion." A swing with a reach of 4 metres, and a
 * creature 3 metres beyond each of what it could start from: the Necromancer, a guard 10 metres ahead, a guard 16 metres
 * ahead, a turret 12 metres to one side and a thrall 12 metres to the other. The creature struck says where it started.
 * CONTROLS: without the row, and for a skill in another slot, it starts from the Necromancer.
 */
bool FCataclysmTreeEditGatheringDarkStartTest::RunTest(const FString&)
{
	using namespace CataclysmNecromancerTreeEditTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FNecromancer Holder(World, FVector::ZeroVector);
	const FFoe BeforeYou(World, FVector(3 * M, 0, 0));
	const FFoe BeforeTheGuard(World, FVector(13 * M, 0, 0));
	const FFoe BeforeTheFarGuard(World, FVector(19 * M, 0, 0));
	const FFoe BeforeTheTurret(World, FVector(0, 15 * M, 0));
	const FFoe BeforeTheThrall(World, FVector(0, -15 * M, 0));
	const FFoe Taken(World, FVector(0, -12 * M, 0), /*Health=*/1000.0f);
	const ACataclysmMinion* Guard = Raise(Holder, TEXT("BarrowGuard"), FVector(10 * M, 0, 0), 0.0f);
	const ACataclysmMinion* FarGuard = Raise(Holder, TEXT("BarrowGuard"), FVector(16 * M, 0, 0), 0.0f);
	ACataclysmMinion* Turret = Raise(Holder, TEXT("BoltTurret"), FVector(0, 12 * M, 0), 0.0f);
	UCataclysmStrikeSkill* Heavy = GrantFree<UCataclysmStrikeSkill>(Holder, TEXT("Radius=4; Angle=90"));
	UCataclysmStrikeSkill* Special =
		GrantFree<UCataclysmStrikeSkill>(Holder, TEXT("Radius=4; Angle=90"), ECataclysmAbilitySlot::Special);
	if (!TestTrue(TEXT("set-up: two guards, a turret, a thrall and two swings"),
				  Guard && FarGuard && Turret && Turret->IsDeployable()
					  && UCataclysmCommand::Subjugate(Holder.Actor, Taken.Actor) && Heavy && Special))
	{
		return false;
	}
	FBodies Struck;
	Struck.Add(TEXT("yours"), BeforeYou.Actor, FVector(3 * M, 0, 0));
	Struck.Add(TEXT("the guard's"), BeforeTheGuard.Actor, FVector(13 * M, 0, 0));
	Struck.Add(TEXT("the far guard's"), BeforeTheFarGuard.Actor, FVector(19 * M, 0, 0));
	Struck.Add(TEXT("the turret's"), BeforeTheTurret.Actor, FVector(0, 15 * M, 0));
	Struck.Add(TEXT("the thrall's"), BeforeTheThrall.Actor, FVector(0, -15 * M, 0));
	const auto AimedAt = [&Holder, &Struck](UCataclysmStrikeSkill* Swing, float XMetres, float YMetres = 0.0f)
	{
		Struck.Restore();
		return UseAt(Holder, Swing, FVector(XMetres * M, YMetres * M, 0)) ? Struck.Hurt() : FString(TEXT("not used"));
	};

	TestEqual(TEXT("CONTROL: without the row it starts from you"), AimedAt(Heavy, 13.0f), FString(TEXT("yours")));
	Holder.Hold({StartsFromAMinion()});
	TestEqual(TEXT("**AIMED NEAREST TO THE GUARD IT STARTS FROM THE GUARD**"), AimedAt(Heavy, 13.0f),
			  FString(TEXT("the guard's")));
	TestEqual(TEXT("**aimed nearest to you it starts from you**"), AimedAt(Heavy, 4.0f), FString(TEXT("yours")));
	TestEqual(TEXT("**a guard 16 metres from you is too far, and the nearer one is used**"), AimedAt(Heavy, 19.0f),
			  FString(TEXT("the guard's")));
	TestEqual(TEXT("**it starts from a thrall as from any minion**"), AimedAt(Heavy, 0.0f, -15.0f),
			  FString(TEXT("the thrall's")));
	TestEqual(TEXT("**and from no turret**"), AimedAt(Heavy, 0.0f, 15.0f), FString(TEXT("nobody")));
	TestEqual(TEXT("CONTROL: a skill that is not Heavy starts from you"), AimedAt(Special, 13.0f), FString(TEXT("yours")));

	// A COPY STARTS WHERE ITS CASTER STANDS; a second use that a row grants is the player's own, and chooses as theirs does.
	FCataclysmWeaponSkill Copied;
	Copied.Name = TEXT("A reaching swing");
	Copied.Slot = ECataclysmAbilitySlot::Heavy;
	Copied.Shape = ECataclysmSkillShape::Strike;
	Copied.Params = UCataclysmSkillShapes::ParseParams(TEXT("Radius=4; Angle=90"));
	Copied.Tags = Heavy->SkillTags;
	Copied.DamagePercent = 100.0f;
	const auto CastAgain = [&](const FVector& Aim, const FVector* CastFrom, AActor* CastBy)
	{
		Struck.Restore();
		return UCataclysmTriggeredSkill::Trigger(Holder.Actor, Copied, Aim, /*DamageShare=*/1.0f, /*bPaysCost=*/false,
												 CastFrom, CastBy)
			? Struck.Hurt() : FString(TEXT("not cast"));
	};
	const FVector AtTheTurret = Turret->GetActorLocation();
	TestEqual(TEXT("**the turret's own copy of it starts from the turret**"),
			  CastAgain(FVector(0, 15 * M, 0), &AtTheTurret, Turret), FString(TEXT("the turret's")));
	TestEqual(TEXT("**and your second use of it from the guard**"), CastAgain(FVector(13 * M, 0, 0), nullptr, nullptr),
			  FString(TEXT("the guard's")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTreeEditGatheringDarkMeasuredTest,
	"Cataclysm.NecromancerTreeEdit.AHeavySkillThatStartsFromAMinionPullsPushesAndStrikesFromBehindFromThere",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * What a Heavy skill measures from its user is measured from the minion it starts from. An enemy 11 metres ahead of the
 * Necromancer, between them and a guard at 14, and a swing that reaches it from either. With the row the blow comes from
 * the guard: it strikes "from behind" an enemy whose back is to the guard, for the skill's own "more damage from behind"
 * and for a row that asks the same of a hit's critical chance, and not one whose back is to the Necromancer; a pull and a
 * push go the guard's way; and a trap is laid, and burning ground left, at the guard's feet. A use that is cancelled inside
 * its own blow still leaves its ground there and still spares the guard. CONTROL for each: without the row, the other way
 * round.
 */
bool FCataclysmTreeEditGatheringDarkMeasuredTest::RunTest(const FString&)
{
	using namespace CataclysmNecromancerTreeEditTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedCritRoll HalfWay(50.0f);
	const FNecromancer Holder(World, FVector::ZeroVector);
	const ACataclysmMinion* Guard = Raise(Holder, TEXT("BarrowGuard"), FVector(14 * M, 0, 0), 2.0f);
	const FVector Between(11 * M, 0, 0);
	UCataclysmStrikeSkill* Backstab =
		GrantFree<UCataclysmStrikeSkill>(Holder, TEXT("Radius=12; Angle=90; MoreDamageFromBehind=50"));
	UCataclysmStrikeSkill* Plain = GrantFree<UCataclysmStrikeSkill>(Holder, TEXT("Radius=12; Angle=90"));
	if (!TestTrue(TEXT("set-up: a guard and two swings"), Guard && Backstab && Plain))
	{
		return false;
	}
	FCataclysmStatModifier SureFromBehind = Flat(100.0f);
	SureFromBehind.Condition = ECataclysmStatCondition::TargetStruckFromBehind;
	const TPair<const TCHAR*, FCataclysmStatModifier> Critical{TEXT("crit_chance"), SureFromBehind};

	/** What one use takes from an enemy that turns its back to the Necromancer, or to the guard. */
	const auto Takes = [&](UCataclysmStrikeSkill* Swing, bool bBackToYou)
	{
		const FFoe Enemy(World, Between);
		Enemy.Actor->SetActorRotation(FRotator(0.0f, bBackToYou ? 0.0f : 180.0f, 0.0f));
		return UseAt(Holder, Swing, Between) ? Enemy.Lost() : -1.0f;
	};
	const auto MeasureBehind = [&](UCataclysmStrikeSkill* Swing, const FRows& Without, const FRows& With, const TCHAR* What)
	{
		Holder.Hold(Without);
		const float YouAtItsBack = Takes(Swing, /*bBackToYou=*/true);
		const float YouBeforeIt = Takes(Swing, /*bBackToYou=*/false);
		TestTrue(*FString::Printf(TEXT("CONTROL, %s: struck by you, more from behind"), What),
				 YouBeforeIt > 0.0f && YouAtItsBack > YouBeforeIt * 1.2f);
		Holder.Hold(With);
		TestEqual(*FString::Printf(TEXT("**%s: not from behind when its back is to you**"), What),
				  Takes(Swing, /*bBackToYou=*/true), YouBeforeIt, 0.01f);
		TestEqual(*FString::Printf(TEXT("**%s: from behind when its back is to the guard**"), What),
				  Takes(Swing, /*bBackToYou=*/false), YouAtItsBack, 0.01f);
	};
	MeasureBehind(Backstab, {}, {StartsFromAMinion()}, TEXT("the skill's own"));
	MeasureBehind(Plain, {Critical}, {Critical, StartsFromAMinion()}, TEXT("a row's"));

	/** Where one use leaves an enemy that stood at 11 metres. */
	const auto Leaves = [&](const TCHAR* Cells)
	{
		const FFoe Enemy(World, Between);
		UCataclysmStrikeSkill* Swing = GrantFree<UCataclysmStrikeSkill>(Holder, Cells);
		return UseAt(Holder, Swing, Between) ? static_cast<float>(Enemy.Actor->GetActorLocation().X) / M : -1.0f;
	};
	const TCHAR* const Pulls = TEXT("Radius=12; Angle=90; ForcedMovement=Pull; ForcedMovementDistance=2");
	const TCHAR* const Pushes = TEXT("Radius=12; Angle=90; Knockback=2");
	Holder.Hold({});
	TestTrue(TEXT("CONTROL: a pull brings it nearer to you"), Leaves(Pulls) < 10.0f);
	TestTrue(TEXT("CONTROL: a push takes it away from you"), Leaves(Pushes) > 12.0f);
	Holder.Hold({StartsFromAMinion()});
	TestTrue(TEXT("**A PULL BRINGS IT NEARER TO THE GUARD**"), Leaves(Pulls) > 12.0f);
	TestTrue(TEXT("**A PUSH TAKES IT AWAY FROM THE GUARD**"), Leaves(Pushes) < 10.0f);

	/** Where one use lays its trap. */
	const auto LaysAt = [&]()
	{
		const TArray<ACataclysmMinion*> Before = ACataclysmMinion::DevicesOf(Holder.Actor);
		UCataclysmStrikeSkill* Wire = GrantFree<UCataclysmStrikeSkill>(
			Holder, TEXT("PlacesTrap=1; ArmingSeconds=5; TriggerRadius=1.5; Radius=1; Angle=360; MaxTargets=1"));
		UseAt(Holder, Wire, Between);
		for (const ACataclysmMinion* Each : ACataclysmMinion::DevicesOf(Holder.Actor))
		{
			if (!Before.Contains(Each))
			{
				return static_cast<float>(Each->GetActorLocation().X) / M;
			}
		}
		return -1.0f;
	};
	TestEqual(TEXT("**A TRAP IS LAID AT THE GUARD'S FEET**"), LaysAt(), 14.0f, 0.5f);

	/** Where one use that detonates minions leaves its burning ground, cancelled as its blow lands when asked for. */
	UCataclysmCombatEvents* Events = UCataclysmCombatEvents::In(World);
	const auto LeavesGroundAt = [&](bool bCancelled)
	{
		TSet<const AActor*> Before;
		for (TActorIterator<ACataclysmGroundZone> It(World); It; ++It)
		{
			Before.Add(*It);
		}
		const FFoe Enemy(World, Between);
		UCataclysmStrikeSkill* Swing = GrantFree<UCataclysmStrikeSkill>(
			Holder, TEXT("Radius=12; Angle=90; GroundRadius=2; GroundDuration=5; GroundPercent=20; Detonates=1"));
		int32 Cancelled = 0;
		const FDelegateHandle Listening = Events->OnHit.AddLambda([&](const FCataclysmHitNotice&)
		{
			if (bCancelled)
			{
				Cancelled += Swing->IsActive() ? 1 : 0;
				Holder.System->CancelAllAbilities();
			}
		});
		UseAt(Holder, Swing, Between);
		Events->OnHit.Remove(Listening);
		TestEqual(TEXT("set-up: cancelled inside its blow only when asked for"), Cancelled, bCancelled ? 1 : 0);
		for (TActorIterator<ACataclysmGroundZone> It(World); It; ++It)
		{
			if (!Before.Contains(*It))
			{
				return static_cast<float>(It->GetActorLocation().X) / M;
			}
		}
		return -1.0f;
	};
	TestEqual(TEXT("**BURNING GROUND IS LEFT AT THE GUARD'S FEET**"), LeavesGroundAt(/*bCancelled=*/false), 14.0f, 0.5f);
	TestEqual(TEXT("**and there too when the use is cancelled inside its blow**"), LeavesGroundAt(/*bCancelled=*/true),
			  14.0f, 0.5f);
	TestTrue(TEXT("**and the guard stands after both**"), Stands(Guard));

	Holder.Hold({});
	TestEqual(TEXT("CONTROL: without the row the trap is laid at yours"), LaysAt(), 0.0f, 0.5f);
	TestEqual(TEXT("CONTROL: and the ground left at yours"), LeavesGroundAt(/*bCancelled=*/false), 0.0f, 0.5f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTreeEditGatheringDarkSparesTest,
	"Cataclysm.NecromancerTreeEdit.TheMinionASkillStartsFromIsNotDetonatedByIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "And do not detonate that minion." A guard 10 metres ahead that both skills start from, an imp on the way of a lance and
 * an imp beside it: the lance sets off the first, the swing the second, and the guard stands after each. So does the minion
 * that deals a blow for its commander under Mercy Stroke's skill enchantment. CONTROL: a skill that starts from the
 * Necromancer and reaches the guard detonates it.
 */
bool FCataclysmTreeEditGatheringDarkSparesTest::RunTest(const FString&)
{
	using namespace CataclysmNecromancerTreeEditTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FNecromancer Holder(World, FVector::ZeroVector);
	const FFoe Enemy(World, FVector(20 * M, 0, 0));
	const ACataclysmMinion* Guard = Raise(Holder, TEXT("BarrowGuard"), FVector(10 * M, 0, 0), 2.0f);
	const ACataclysmMinion* OnTheWay = Raise(Holder, TEXT("Imp"), FVector(14 * M, 0, 0), 2.0f);
	const ACataclysmMinion* Beside = Raise(Holder, TEXT("Imp"), FVector(10 * M, 3 * M, 0), 2.0f);
	UCataclysmProjectileSkill* Lance = GrantFree<UCataclysmProjectileSkill>(
		Holder, TEXT("Range=14; Radius=1.2; Pierce=99; Speed=2400; Detonates=1"));
	UCataclysmStrikeSkill* Swing =
		GrantFree<UCataclysmStrikeSkill>(Holder, TEXT("Radius=4; Angle=360; Detonates=1"));
	if (!TestTrue(TEXT("set-up: a guard, two imps, a lance and a swing"), Guard && OnTheWay && Beside && Lance && Swing))
	{
		return false;
	}
	Holder.Hold({StartsFromAMinion()});

	// Aimed 1 metre beyond the guard, on the line to the enemy, so the guard is the nearest to the aim.
	TestTrue(TEXT("set-up: the lance is used"), UseAt(Holder, Lance, FVector(11 * M, 0, 0)));
	for (int32 Steps = 0; Steps < 240 && IsValid(Lance->InFlight) && Lance->InFlight->Step(1.0f / 60.0f); ++Steps)
	{
	}
	TestTrue(TEXT("**the lance strikes an enemy 20 metres away, 10 from the guard**"), Enemy.Lost() > 0.0f);
	TestTrue(TEXT("**THE GUARD IT STARTED FROM STANDS**"), Stands(Guard));
	TestTrue(TEXT("and the imp on its way went off, the one beside it did not"), !Stands(OnTheWay) && Stands(Beside));

	TestTrue(TEXT("set-up: the swing is used"), UseAt(Holder, Swing, FVector(11 * M, 0, 0)));
	TestTrue(TEXT("**THE GUARD THE SWING STARTED FROM STANDS**"), Stands(Guard));
	TestFalse(TEXT("and the imp beside it went off"), Stands(Beside));

	// A BLOW A MINION DEALS STARTS FROM THAT MINION. An enemy 2 metres from the guard, and an imp within its reach.
	const FFoe AtTheGuard(World, FVector(12 * M, 0, 0));
	const ACataclysmMinion* Another = Raise(Holder, TEXT("Imp"), FVector(12 * M, -2 * M, 0), 2.0f);
	Holder.Hold({{UCataclysmStrikeSkill::StrikeDealtByMinionMetresStat, Flat(11.0f)}});
	TestTrue(TEXT("set-up: the swing is used again"), Another && UseAt(Holder, Swing, FVector(1 * M, 0, 0)));
	TestTrue(TEXT("set-up: the guard, the nearest minion, dealt it"), Swing->LastDealtBy.Get() == Guard);
	TestTrue(TEXT("**THE GUARD THAT DEALT THE BLOW STANDS**"), Stands(Guard));
	TestFalse(TEXT("and an imp in reach of it went off"), Stands(Another));

	Holder.Hold({});
	UCataclysmStrikeSkill* Wide =
		GrantFree<UCataclysmStrikeSkill>(Holder, TEXT("Radius=11; Angle=90; Detonates=1"));
	TestTrue(TEXT("set-up: a wide swing of the Necromancer's own"), UseAt(Holder, Wide, FVector(11 * M, 0, 0)));
	TestFalse(TEXT("CONTROL: a skill that starts from you and reaches the guard detonates it"), Stands(Guard));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTreeEditGatheringDarkHoldsTest,
	"Cataclysm.NecromancerTreeEdit.WhereAHeavySkillStartsIsChosenAtThePressAndHoldsUntilItsBlowLands",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The minion is chosen when the skill is used. A skill whose blow lands a second later lands where that minion has gone, and
 * where it stood at the press when it has left the world by then. A swing that is held back chooses when it is let go, for
 * the player aims until then. Follow Through's repeat starts where the use it repeats did. A second blow of the same use
 * holds the same start.
 */
bool FCataclysmTreeEditGatheringDarkHoldsTest::RunTest(const FString&)
{
	using namespace CataclysmNecromancerTreeEditTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FNecromancer Holder(World, FVector::ZeroVector);
	const FVector Ahead(13 * M, 0, 0);
	const FFoe BeforeYou(World, FVector(3 * M, 0, 0));
	const FFoe BeforeTheGuard(World, Ahead);
	const FFoe WhereItWent(World, FVector(11 * M, 5 * M, 0));
	ACataclysmMinion* Guard = Raise(Holder, TEXT("BarrowGuard"), FVector(10 * M, 0, 0), 0.0f);
	UCataclysmStrikeSkill* Held = GrantFree<UCataclysmStrikeSkill>(
		Holder, TEXT("Radius=4; Angle=90; ChargeTime=2; MinDamagePercent=100; MaxDamagePercent=200"));
	UCataclysmStrikeSkill* Swing = GrantFree<UCataclysmStrikeSkill>(Holder, TEXT("Radius=4; Angle=90"));
	UCataclysmStrikeSkill* Again =
		GrantFree<UCataclysmStrikeSkill>(Holder, TEXT("Radius=4; Angle=90; MaxTargets=1"), ECataclysmAbilitySlot::Heavy,
										 TEXT("A swing that is repeated"));
	if (!TestTrue(TEXT("set-up: a guard and three swings"), Guard && Held && Swing && Again))
	{
		return false;
	}
	StopTheirOwnDecisions({BeforeYou.Actor, BeforeTheGuard.Actor, WhereItWent.Actor, Guard});
	FBodies Struck;
	Struck.Add(TEXT("yours"), BeforeYou.Actor, FVector(3 * M, 0, 0));
	Struck.Add(TEXT("the guard's"), BeforeTheGuard.Actor, Ahead);
	Struck.Add(TEXT("where it went"), WhereItWent.Actor, FVector(11 * M, 5 * M, 0));

	Holder.Hold({StartsFromAMinion()});
	TestTrue(TEXT("set-up: a swing is held back, aimed at your feet"), UseAt(Holder, Held, FVector(1 * M, 0, 0)));
	AimAt(Held, Ahead);
	Held->ReleaseTheSwing();
	TestEqual(TEXT("**A HELD SWING STARTS WHERE YOU AIM WHEN YOU LET GO**"), Struck.Hurt(), FString(TEXT("the guard's")));

	Holder.Hold({StartsFromAMinion(), {UCataclysmSkillTemplate::BlowDelaySecondsStat, Flat(1.0f)}});
	Struck.Restore();
	TestTrue(TEXT("set-up: a swing that lands a second later"), UseAt(Holder, Swing, Ahead));
	Guard->SetActorLocation(FVector(10 * M, 8 * M, 0));
	CataclysmTestWorld::RunClock(World, 1.2f);
	TestEqual(TEXT("**IT LANDS WHERE THE GUARD HAS GONE**"), Struck.Hurt(), FString(TEXT("where it went")));

	Guard->SetActorLocation(FVector(10 * M, 0, 0));
	Struck.Restore();
	TestTrue(TEXT("set-up: another"), UseAt(Holder, Swing, Ahead));
	const FCataclysmUseFigures First = Swing->FiguresOfThisUse();
	Guard->Destroy();
	CataclysmTestWorld::RunClock(World, 1.2f);
	TestEqual(TEXT("**AND WHERE IT STOOD AT THE PRESS WHEN IT IS GONE BY THEN**"), Struck.Hurt(),
			  FString(TEXT("the guard's")));

	// A LATER BLOW OF THE SAME USE, on an instance of its own, is told what the first held.
	Again->TakeTheFiguresOf(First);
	TestTrue(TEXT("**a later blow of that use starts where it did**"),
			 Again->StartsFrom.IsSet() && FVector::Dist2D(Again->StartsFrom.Place(), FVector(10 * M, 0, 0)) < 1.0f);
	Again->StartsFrom = FCataclysmUseStart();

	// FOLLOW THROUGH. The creature before the guard dies, and the nearest to the guard is at its side.
	const ACataclysmMinion* Next = Raise(Holder, TEXT("BarrowGuard"), FVector(10 * M, 0, 0), 0.0f);
	const FFoe Weak(World, FVector(13 * M, 1 * M, 0), /*Health=*/1.0f);
	const FFoe AtItsSide(World, FVector(10 * M, -3 * M, 0));
	Struck.Restore();
	BeforeTheGuard.Actor->SetActorLocation(FVector(40 * M, 40 * M, 0));
	Holder.Hold({StartsFromAMinion(), {UCataclysmFollowThrough::EverySecondsStat, Flat(3.0f)}});
	TestTrue(TEXT("set-up: a swing from the next guard kills"),
			 Next && UseAt(Holder, Again, FVector(13 * M, 1 * M, 0)) && UCataclysmSkillEffects::IsDead(Weak.Actor));
	TestTrue(TEXT("set-up: and earns a repeat"),
			 UCataclysmFollowThrough::NoteMeleeKill(Holder.Actor, FName(*Again->SkillName)));
	TestTrue(TEXT("**THE REPEAT FINDS THE ENEMY NEAREST TO THE GUARD**"),
			 UCataclysmFollowThrough::MakePendingRepeat(Holder.Actor));
	TestTrue(TEXT("**and strikes it from there**"), AtItsSide.Lost() > 0.0f);
	TestEqual(TEXT("CONTROL: the creature before you is untouched"), BeforeYou.Lost(), 0.0f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTreeEditGatheringDarkCarriedTest,
	"Cataclysm.NecromancerTreeEdit.AStrikeThatCarriesYouToAnEnemyStartsFromWhoeverStandsNearestToThatEnemy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Searing Hook's skill enchantment, "strikes the enemy that last hit you, if you can see it within 10 meters, carrying you
 * to it", together with Gathering Dark. The Necromancer aims just past a guard 10 metres ahead, and the last to hit them
 * stands 6 metres to one side. The push says where the blow comes from: from the Necromancer, who stands beside that enemy
 * by then, and not from the guard nearest the aim. With an imp nearer to that enemy than the Necromancer is, from the imp.
 * Follow Through's repeat of a use that started from the guard goes to that enemy as well, and its blow comes from the
 * Necromancer. CONTROL: while nobody has hit the Necromancer the blow comes from the guard.
 */
bool FCataclysmTreeEditGatheringDarkCarriedTest::RunTest(const FString&)
{
	using namespace CataclysmNecromancerTreeEditTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FNecromancerWithABody Holder(World, FVector::ZeroVector);
	const ACataclysmMinion* Guard = Raise(Holder, TEXT("BarrowGuard"), FVector(10 * M, 0, 0), 0.0f);
	UCataclysmStrikeSkill* Hook =
		GrantFree<UCataclysmStrikeSkill>(Holder, TEXT("Radius=2.5; Angle=60; MaxTargets=1; Knockback=2"),
										 ECataclysmAbilitySlot::Heavy, TEXT("A hook"));
	if (!TestTrue(TEXT("set-up: a guard and a hook"), Guard && Hook))
	{
		return false;
	}
	const TPair<const TCHAR*, FCataclysmStatModifier> Carries{
		UCataclysmStrikeSkill::StrikeCarriesYouToLastStrikerMetresStat, Flat(10.0f)};
	const FVector PastTheGuard(11.5f * M, 0, 0);
	const FVector AtTheSide(0, 6 * M, 0);
	const auto MetresX = [](const FFoe& Foe) { return static_cast<float>(Foe.Actor->GetActorLocation().X) / M; };
	const auto MetresY = [](const FFoe& Foe) { return static_cast<float>(Foe.Actor->GetActorLocation().Y) / M; };
	Holder.Hold({StartsFromAMinion(), Carries});
	{
		const FFoe BeforeTheGuard(World, PastTheGuard);
		TestTrue(TEXT("CONTROL: while nobody has hit you the blow comes from the guard and pushes its way"),
				 UseAt(Holder, Hook, PastTheGuard) && BeforeTheGuard.Lost() > 0.0f && MetresX(BeforeTheGuard) > 13.0f);
	}
	{
		const FFoe BeforeTheGuard(World, PastTheGuard);
		const FFoe Striker(World, AtTheSide);
		HitBy(Striker, Holder.Actor, 10.0f);
		const bool bUsed = UseAt(Holder, Hook, PastTheGuard);
		const double ApartCm = FVector::Dist2D(Holder.Actor->GetActorLocation(), AtTheSide);
		TestTrue(*FString::Printf(TEXT("set-up: the hook is used, and carries you beside the enemy that hit you and not onto "
									   "its place: %.0f cm from it"), ApartCm),
				 bUsed && ApartCm > 0.3f * M && ApartCm < 1.5f * M);
		TestTrue(TEXT("set-up: that enemy alone is struck"), Striker.Lost() > 0.0f && BeforeTheGuard.Lost() <= 0.0f);
		TestTrue(*FString::Printf(TEXT("**THE BLOW COMES FROM YOU, NOT FROM THE GUARD**: it stands at %.1f, %.1f"),
								  MetresX(Striker), MetresY(Striker)),
				 FMath::Abs(MetresX(Striker)) < 0.3f && MetresY(Striker) > 7.5f);
	}
	Holder.Actor->SetActorLocation(FVector::ZeroVector);
	{
		// WITHIN THE HOOK'S REACH, so nobody is carried.
		const FFoe Striker(World, FVector(0, 2.2f * M, 0));
		ACataclysmMinion* Imp = Raise(Holder, TEXT("Imp"), FVector(1.2f * M, 2.2f * M, 0), 0.0f);
		HitBy(Striker, Holder.Actor, 10.0f);
		TestTrue(TEXT("set-up: an imp, and the hook is used"), Imp && UseAt(Holder, Hook, PastTheGuard));
		TestTrue(*FString::Printf(TEXT("**FROM A MINION THAT STANDS NEARER TO IT THAN YOU**: it stands at %.1f, %.1f"),
								  MetresX(Striker), MetresY(Striker)),
				 Striker.Lost() > 0.0f && MetresX(Striker) < -1.5f);
		if (Imp)
		{
			Imp->Destroy();
		}
	}
	Holder.Actor->SetActorLocation(FVector::ZeroVector);
	Holder.Hold({StartsFromAMinion(), Carries, {UCataclysmFollowThrough::EverySecondsStat, Flat(3.0f)}});
	{
		const FFoe Weak(World, PastTheGuard, /*Health=*/1.0f);
		const FFoe NextToIt(World, FVector(12 * M, 1 * M, 0));
		const FFoe Striker(World, AtTheSide);
		TestTrue(TEXT("set-up: a use that starts from the guard kills"),
				 UseAt(Holder, Hook, PastTheGuard) && UCataclysmSkillEffects::IsDead(Weak.Actor));
		HitBy(Striker, Holder.Actor, 10.0f);
		TestTrue(TEXT("set-up: and is repeated"),
				 UCataclysmFollowThrough::NoteMeleeKill(Holder.Actor, FName(*Hook->SkillName))
					 && UCataclysmFollowThrough::MakePendingRepeat(Holder.Actor));
		TestTrue(*FString::Printf(TEXT("**THE REPEAT GOES TO IT TOO, AND COMES FROM YOU**: it stands at %.1f, %.1f"),
								  MetresX(Striker), MetresY(Striker)),
				 NextToIt.Lost() <= 0.0f && FMath::Abs(MetresX(Striker)) < 0.3f && MetresY(Striker) > 7.5f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTreeEditGatheringDarkKeyTest,
	"Cataclysm.NecromancerTreeEdit.AHeavyKeyThatPlacesAGadgetOrATrapPlacesItAtTheMinionTheSkillWouldStartFrom",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Items turn the Heavy key into one that places a gadget or a trap, which then casts the Heavy skill from its own place. Its
 * place is the minion the skill would have started from, a guard 10 metres ahead, for an aim nearest to the guard, and the
 * player's feet for one nearest to the player. CONTROL: without the row the player's feet for both.
 */
bool FCataclysmTreeEditGatheringDarkKeyTest::RunTest(const FString&)
{
	using namespace CataclysmNecromancerTreeEditTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FPlayer Player(World);
	ACataclysmMinion* Guard = Raise(Player, TEXT("BarrowGuard"), FVector(10 * M, 0, 0), 0.0f);
	if (!TestTrue(TEXT("set-up: a player and a guard"), Player.IsUsable() && Guard))
	{
		return false;
	}
	StopTheirOwnDecisions({Guard});
	Player.Set(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 10000.0f);
	Player.Set(UCataclysmVitalAttributeSet::GetManaAttribute(), 10000.0f);
	const FGameplayTag HeavyKey = CataclysmAbilitySlots::Tag(ECataclysmAbilitySlot::Heavy);
	const auto PlacedAt = [&](float AimMetres)
	{
		// The time a use of the skill takes, for its key places one trap in that time.
		CataclysmTestWorld::RunClock(World, 3.0f);
		const TArray<ACataclysmMinion*> Before = ACataclysmMinion::DevicesOf(Player.Actor);
		const FVector Aim(AimMetres * M, 0, 0);
		// AS THE CONTROLLER PRESSES IT: the gadget's press first, then the key.
		if (!Player.System->PressOfASkillGadgetSlot(HeavyKey, &Aim))
		{
			Player.System->AbilityInputTagPressed(HeavyKey, &Aim);
		}
		Player.System->AbilityInputTagReleased(HeavyKey);
		for (const ACataclysmMinion* Each : ACataclysmMinion::DevicesOf(Player.Actor))
		{
			if (!Before.Contains(Each))
			{
				return static_cast<float>(FVector::Dist2D(Each->GetActorLocation(), Player.Actor->GetActorLocation())) / M;
			}
		}
		return -1.0f;
	};
	for (const TCHAR* Turned : {UCataclysmAbilitySystemComponent::SkillSlotIsAGadgetStat,
								UCataclysmAbilitySystemComponent::SkillSlotIsATrapStat})
	{
		const TPair<const TCHAR*, FCataclysmStatModifier> Converts{Turned, Requiring(Flat(1.0f), HeavyKey)};
		Player.Hold({Converts});
		TestEqual(*FString::Printf(TEXT("CONTROL, %s: without the row at your feet"), Turned), PlacedAt(12.0f), 0.0f, 0.5f);
		Player.Hold({Converts, StartsFromAMinion()});
		TestEqual(*FString::Printf(TEXT("**%s: AT THE GUARD**"), Turned), PlacedAt(12.0f), 10.0f, 0.5f);
		TestEqual(*FString::Printf(TEXT("**%s: and at your feet for an aim nearest to you**"), Turned), PlacedAt(2.0f),
				  0.0f, 0.5f);
	}
	return true;
}

// ==========================================================================
// 6. Bound Bones
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTreeEditBoundBonesTest,
	"Cataclysm.NecromancerTreeEdit.AHitOnOneOfYourMinionsIsDividedAmongAllOfThemByTheirMaximumHealth",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * BOUND BONES (Necromancer_capstone_100, option 3): "Each hit one of your minions takes, up to that minion's maximum health,
 * is divided among all your minions in proportion to their maximum health. Damage over time is not divided." An army of
 * 20,000 maximum health: a husk of 1,000, a guard of 3,000, a guard of 6,000 40 metres off and a thrall of 10,000; and a
 * bolt turret of 1,000, a machine. A hit of 500 on the husk is 2.5% of the army's, so each loses 2.5% of its own, in one
 * blow each; one of 50,000 counts as the husk's 1,000, 5%; one on each of the four in one moment is 10% and two blows
 * each. What a kind's own defences take off is measured first. CONTROL: with no row the husk alone loses it.
 */
bool FCataclysmTreeEditBoundBonesTest::RunTest(const FString&)
{
	using namespace CataclysmNecromancerTreeEditTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FNecromancer Holder(World, FVector::ZeroVector);
	const FFoe Foe(World, FVector(0, 80 * M, 0));
	const FFoe Taken(World, FVector(-3 * M, 0, 0));
	UCataclysmCommand::Subjugate(Holder.Actor, Taken.Actor);
	ACataclysmMinion* Husk = Raise(Holder, TEXT("Husk"), FVector(2 * M, 0, 0), 5.0f);
	ACataclysmMinion* Guard = Raise(Holder, TEXT("BarrowGuard"), FVector(0, 3 * M, 0), 5.0f);
	ACataclysmMinion* FarGuard = Raise(Holder, TEXT("BarrowGuard"), FVector(40 * M, 0, 0), 5.0f);
	ACataclysmMinion* Turret = Raise(Holder, TEXT("BoltTurret"), FVector(0, -2 * M, 0), 5.0f);
	if (!TestTrue(TEXT("set-up: a husk, two guards, a turret and a thrall"), Husk && Guard && FarGuard && Turret)
		|| !TestTrue(TEXT("set-up: the creature follows"), UCataclysmCommand::CommanderOf(Taken.Actor) == Holder.Actor))
	{
		return false;
	}
	struct FOne
	{
		const TCHAR* Name;
		AActor* Body;
		float Maximum;
		/** What is left of a hit once its own defences have met it, as a share. */
		float Met = 1.0f;
	};
	FOne Army[] = {{TEXT("the husk"), Husk, 1000.0f},
				   {TEXT("the guard"), Guard, 3000.0f},
				   {TEXT("the far guard"), FarGuard, 6000.0f},
				   {TEXT("the thrall"), Taken.Actor, 10000.0f}};
	SetMaximumHealthOf(Turret, 1000.0f);
	for (FOne& Each : Army)
	{
		SetMaximumHealthOf(Each.Body, Each.Maximum);
		HitBy(Foe, Each.Body, 100.0f);
		Each.Met = (Each.Maximum - HealthOf(Each.Body)) / 100.0f;
		TestTrue(*FString::Printf(TEXT("CONTROL: with no row a hit on %s is its own"), Each.Name), Each.Met > 0.0f);
	}
	const auto BlowsOn = [](const AActor* Body)
	{
		const UCataclysmAbilitySystemComponent* System =
			Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Body));
		return System ? static_cast<int32>(System->GetResolvedHitStamp()) : 0;
	};
	// EVERY ONE FULL, THE HITS, THEN ONE FRAME, and what each of the four lost, as a share of its maximum, in how many blows.
	const auto EachLoses = [this, World, &Army, &BlowsOn](const TCHAR* What, const TFunction<void()>& Hits, float Share,
														  int32 Blows)
	{
		TArray<int32> Before;
		for (const FOne& Each : Army)
		{
			SetHealthShareOf(Each.Body, 1.0f);
			Before.Add(BlowsOn(Each.Body));
		}
		Hits();
		CataclysmTestWorld::RunClock(World, 0.05f);
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(Army); ++Index)
		{
			const FOne& Each = Army[Index];
			TestEqual(*FString::Printf(TEXT("%s: %s loses %.1f%% of its health"), What, Each.Name, Share * 100.0f),
					  (Each.Maximum - HealthOf(Each.Body)) / Each.Maximum, Share * Each.Met, 0.0005f);
			if (Blows > 0)
			{
				TestEqual(*FString::Printf(TEXT("%s: %s is struck that often"), What, Each.Name),
						  BlowsOn(Each.Body) - Before[Index], Blows);
			}
		}
	};

	Holder.Hold({{UCataclysmNecromancerArmy::HitsDividedStat, Flat(1.0f)}});
	EachLoses(TEXT("**500 on the husk**"), [&]() { HitBy(Foe, Husk, 500.0f); }, 0.025f, 1);
	EachLoses(TEXT("50,000 on the husk, which counts as its 1,000"), [&]() { HitBy(Foe, Husk, 50000.0f); }, 0.05f, 1);
	EachLoses(TEXT("500 on the thrall"), [&]() { HitBy(Foe, Taken.Actor, 500.0f); }, 0.025f, 1);
	EachLoses(TEXT("**500 on each in one moment**"), [&]()
	{
		for (const FOne& Each : Army)
		{
			HitBy(Foe, Each.Body, 500.0f);
		}
	}, 0.1f, 2);
	EachLoses(TEXT("500 from a creature that is gone before the parts are sent"), [&]()
	{
		const FFoe Brief(World, FVector(0, 70 * M, 0));
		HitBy(Brief, Husk, 500.0f);
	}, 0.025f, 1);
	EachLoses(TEXT("500 on the turret, a machine, is its own"), [&]() { HitBy(Foe, Turret, 500.0f); }, 0.0f, 0);
	TestTrue(TEXT("which the turret lost"), HealthOf(Turret) < 1000.0f - 0.5f);

	// A HIT A MINION TAKES FOR YOU IS ONE OF ITS HITS: the husk, the nearest at 2 metres, takes this one.
	Holder.Hold({{UCataclysmNecromancerArmy::HitsDividedStat, Flat(1.0f)},
				 {UCataclysmNecromancerArmy::TakesHitsAbovePercentStat, Flat(10.0f)}});
	const float YoursBefore = HealthOf(Holder.Actor);
	EachLoses(TEXT("a hit of 20,000 the husk takes for you, which counts as its 1,000"),
			  [&]() { HitBy(Foe, Holder.Actor, 20000.0f); }, 0.05f, 1);
	TestEqual(TEXT("and you lose nothing"), HealthOf(Holder.Actor), YoursBefore, 0.01f);

	// A TICK IS NOT DIVIDED.
	for (const FOne& Each : Army)
	{
		SetHealthShareOf(Each.Body, 1.0f);
	}
	HitBy(Foe, Husk, 500.0f, /*bTick=*/true);
	CataclysmTestWorld::RunClock(World, 0.05f);
	TestTrue(TEXT("a tick of 500 on the husk is the husk's"), HealthOf(Husk) < 1000.0f - 0.5f);
	TestEqual(TEXT("and none of it the guard's"), HealthOf(Guard), 3000.0f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTreeEditBoundBonesTimingTest,
	"Cataclysm.NecromancerTreeEdit.AnAreaAttackOnFortyFiveHusksStrikesEachTwiceAndNotFortyFiveTimes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The largest army 136 Fervour holds without a reduction, 45 husks, all struck by one area attack under Bound Bones. Each is
 * struck by its own part and once more by its parts of the other 44 hits together. The time it took is printed.
 */
bool FCataclysmTreeEditBoundBonesTimingTest::RunTest(const FString&)
{
	using namespace CataclysmNecromancerTreeEditTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FNecromancer Holder(World, FVector::ZeroVector);
	const FFoe Foe(World, FVector(0, 80 * M, 0));
	TArray<UCataclysmAbilitySystemComponent*> Struck;
	TArray<ACataclysmMinion*> Husks;
	for (int32 Index = 0; Index < 45; ++Index)
	{
		ACataclysmMinion* Husk =
			Raise(Holder, TEXT("Husk"), FVector((Index % 9 - 4) * 1.5f * M, (Index / 9 - 2) * 1.5f * M, 0), 5.0f);
		if (Husk)
		{
			SetMaximumHealthOf(Husk, 1000000.0f);
			Husks.Add(Husk);
			Struck.Add(Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Husk)));
		}
	}
	if (!TestEqual(TEXT("set-up: 45 husks"), Husks.Num(), 45))
	{
		return false;
	}
	Holder.Hold({{UCataclysmNecromancerArmy::HitsDividedStat, Flat(1.0f)}});
	TArray<uint32> Before;
	for (const UCataclysmAbilitySystemComponent* Each : Struck)
	{
		Before.Add(Each->GetResolvedHitStamp());
	}
	const double Started = FPlatformTime::Seconds();
	for (ACataclysmMinion* Husk : Husks)
	{
		HitBy(Foe, Husk, 1000.0f);
	}
	UCataclysmNecromancerArmy::SendDividedHits(Holder.Actor);
	const double Milliseconds = (FPlatformTime::Seconds() - Started) * 1000.0;
	int32 Twice = 0;
	for (int32 Index = 0; Index < Struck.Num(); ++Index)
	{
		Twice += Struck[Index]->GetResolvedHitStamp() - Before[Index] == 2 ? 1 : 0;
	}
	AddInfo(FString::Printf(TEXT("BOUND BONES: an area attack on 45 husks took %.2f ms"), Milliseconds));
	TestEqual(TEXT("each of the 45 is struck twice"), Twice, 45);
	CataclysmTestWorld::RunClock(World, 0.05f);
	TestEqual(TEXT("and the frame's timers send nothing more"),
			  static_cast<int32>(Struck[0]->GetResolvedHitStamp() - Before[0]), 2);
	return true;
}

// ==========================================================================
// 7. Made Room
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTreeEditAbominationReleasesTest,
	"Cataclysm.NecromancerTreeEdit.TheMinionsTheAbominationReleasesDetonateAndAnEnemyIsStruckByOneOfThem",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Three Barrow Guards hold 50 each of a pool of 150, so the Abomination's 100 releases the two oldest. Under Made Room
 * both detonate as they go: the first as the skill that raised it, the second, raised by no summon skill, for three
 * times its own hit. An enemy within reach of both is struck by the first alone; an enemy only the second reaches loses
 * its figure. The third guard stands, and the Abomination holds its 100. CONTROL: without the node the same two are
 * released and nobody loses anything.
 */
bool FCataclysmTreeEditAbominationReleasesTest::RunTest(const FString&)
{
	using namespace CataclysmNecromancerTreeEditTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	struct FRose
	{
		bool bSetUp = false;
		bool bRose = false;
		int32 GuardsStanding = -1;
		bool bNewestStands = false;
		float Reserved = -1.0f;
		float BetweenLost = -1.0f;
		float FarLost = -1.0f;
		float TwinLost = -1.0f;
		float OwnBurst = -1.0f;
	};
	const auto Rise = [World](bool bMadeRoom, float AcrossMetres) -> FRose
	{
		FRose Out;
		const FVector At(0.0f, AcrossMetres * M, 0.0f);
		FNecromancer Holder(World, At);
		Holder.Hold(bMadeRoom ? FRows{{UCataclysmDetonation::DetonatesWhenReleasedStat, Flat(1.0f)}} : FRows{});
		UCataclysmSummonSkill* Raiser = Grant<UCataclysmSummonSkill>(
			Holder, ECataclysmAbilitySlot::Ultimate, TEXT("Minions=BarrowGuard:1; Radius=5"), TEXT("The raising skill"));

		// THE OLDEST AT 10 M AND THE SECOND AT 14 M, EACH REACHING 5 M: the enemy between them at 12 m is in both, the
		// enemy at 17.5 m only in the second's. The newest is 40 m off, clear of every blast.
		ACataclysmMinion* Oldest = Raise(Holder, TEXT("BarrowGuard"), At + FVector(10 * M, 0, 0), 5.0f, 50.0f, 1.0f, Raiser);
		ACataclysmMinion* Second = Raise(Holder, TEXT("BarrowGuard"), At + FVector(14 * M, 0, 0), 5.0f, 50.0f, 2.0f);
		ACataclysmMinion* Newest = Raise(Holder, TEXT("BarrowGuard"), At + FVector(40 * M, 0, 0), 5.0f, 50.0f, 3.0f);
		FFoe Between(World, At + FVector(12 * M, 0, 0));
		FFoe Far(World, At + FVector(17.5f * M, 0, 0));
		FFoe Twin(World, At + FVector(0, 40 * M, 0));
		FFoe Fallen(World, At + FVector(0, -40 * M, 0));
		if (!Raiser || !Oldest || !Second || !Newest)
		{
			return Out;
		}
		Out.OwnBurst = ThreeOfItsOwnBlows(Second);
		Out.TwinLost = TakenByTheSkill(Holder, Twin, Raiser, ACataclysmMinion::DetonatedPercentOfWeaponDamage);
		// ONE KILL FIRST: the Abomination's health is a share of the health of what died on the floor.
		TellTheTally(Holder, Fallen);
		Out.bSetUp = !UCataclysmCommand::HasRoomToReserve(Holder.Actor, UCataclysmBoneGiants::AbominationReserve);

		Out.bRose = UCataclysmBoneGiants::RaiseAbomination(Holder.Actor, At + FVector(0, 20 * M, 0)) != nullptr;
		Out.GuardsStanding = (Stands(Oldest) ? 1 : 0) + (Stands(Second) ? 1 : 0) + (Stands(Newest) ? 1 : 0);
		Out.bNewestStands = Stands(Newest);
		Out.Reserved = UCataclysmCommand::ReservedFervourOf(Holder.Actor);
		Out.BetweenLost = Between.Lost();
		Out.FarLost = Far.Lost();
		return Out;
	};

	const FRose With = Rise(true, 0.0f);
	const FRose Without = Rise(false, 300.0f);
	AddInfo(FString::Printf(TEXT("RELEASED FOR THE ABOMINATION: between %.1f (the skill's %.1f), far %.1f (its own %.1f)"),
							With.BetweenLost, With.TwinLost, With.FarLost, With.OwnBurst));
	if (!TestTrue(TEXT("set-up: each pool has no room until some go"), With.bSetUp && Without.bSetUp)
		|| !TestTrue(TEXT("set-up: the skill's hit and the guard's own burst are worth something"),
					 With.TwinLost > 0.0f && With.OwnBurst > 0.0f))
	{
		return false;
	}
	TestTrue(TEXT("the Abomination rises"), With.bRose);
	TestEqual(TEXT("two guards were released"), With.GuardsStanding, 1);
	TestTrue(TEXT("and the newest is the one left"), With.bNewestStands);
	TestEqual(TEXT("the pool holds the guard's 50 and the Abomination's 100"), With.Reserved, 150.0f, 0.01f);
	TestEqual(TEXT("AN ENEMY IN REACH OF BOTH IS STRUCK BY ONE, as the skill that raised the oldest"), With.BetweenLost,
			  With.TwinLost, With.TwinLost * 0.01f);
	TestEqual(TEXT("AND ONE ONLY THE SECOND REACHES LOSES THREE TIMES THAT GUARD'S OWN HIT"), With.FarLost, With.OwnBurst,
			  With.OwnBurst * 0.01f);
	TestTrue(TEXT("CONTROL: without Made Room the Abomination rises too"), Without.bRose);
	TestEqual(TEXT("CONTROL: after the same two releases"), Without.GuardsStanding, 1);
	TestEqual(TEXT("CONTROL: and the enemy between them loses nothing"), Without.BetweenLost, 0.0f, 0.001f);
	TestEqual(TEXT("CONTROL: nor the far one"), Without.FarLost, 0.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTreeEditTakeReleasesTest,
	"Cataclysm.NecromancerTreeEdit.TheMinionsATakeReleasesStrikeAnEnemyOnceTogetherUnlessTheTakingSkillCanShotgun",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Two husks hold 75 each of 150 and stand 2 m apart; a thrall that reserves 90 releases both. An enemy beside them loses
 * one burst (the husks are alike and no skill raised them, so each is three times a husk's own hit). A TAKING SKILL THAT
 * CAN SHOTGUN strikes it with both.
 */
bool FCataclysmTreeEditTakeReleasesTest::RunTest(const FString&)
{
	using namespace CataclysmNecromancerTreeEditTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	struct FTook
	{
		bool bSetUp = false;
		int32 Released = -1;
		float Lost = -1.0f;
		float OwnBurst = -1.0f;
	};
	const auto Take = [World](bool bShotguns, float AcrossMetres) -> FTook
	{
		FTook Out;
		const FVector At(0.0f, AcrossMetres * M, 0.0f);
		FNecromancer Holder(World, At);
		FRows Rows{{UCataclysmDetonation::DetonatesWhenReleasedStat, Flat(1.0f)}};
		if (bShotguns)
		{
			Rows.Add({UCataclysmSkillTemplate::CanShotgunStat, Flat(1.0f)});
		}
		Holder.Hold(Rows);
		UCataclysmSummonSkill* Taking = Grant<UCataclysmSummonSkill>(
			Holder, ECataclysmAbilitySlot::Special, TEXT("Possess=1; Range=15"), TEXT("The taking skill"));
		ACataclysmMinion* First = Raise(Holder, TEXT("Husk"), At + FVector(10 * M, -1 * M, 0), 4.0f, 75.0f, 1.0f);
		ACataclysmMinion* Second = Raise(Holder, TEXT("Husk"), At + FVector(10 * M, 1 * M, 0), 4.0f, 75.0f, 2.0f);
		FFoe Beside(World, At + FVector(12 * M, 0, 0));
		if (!Taking || !First || !Second)
		{
			return Out;
		}
		Out.OwnBurst = ThreeOfItsOwnBlows(First);
		Out.bSetUp = Taking->CanShotgun() == bShotguns
			&& UCataclysmCommand::RoomCanBeMadeForAThrall(Holder.Actor, 90.0f);
		Out.Released = UCataclysmCommand::ReleaseOldestForAThrall(Holder.Actor, 90.0f, /*BeingTaken=*/nullptr, Taking);
		Out.Lost = Beside.Lost();
		return Out;
	};

	const FTook Once = Take(false, 0.0f);
	const FTook Twice = Take(true, 300.0f);
	if (!TestTrue(TEXT("set-up: both scenes"), Once.bSetUp && Twice.bSetUp && Once.OwnBurst > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("both husks were released"), Once.Released, 2);
	TestEqual(TEXT("and the enemy beside both loses one burst"), Once.Lost, Once.OwnBurst, Once.OwnBurst * 0.01f);
	TestEqual(TEXT("CONTROL: with a taking skill that can shotgun both are released"), Twice.Released, 2);
	TestEqual(TEXT("CONTROL: and the enemy loses both bursts"), Twice.Lost, Twice.OwnBurst * 2.0f, Twice.OwnBurst * 0.02f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTreeEditReleaseRoomTest,
	"Cataclysm.NecromancerTreeEdit.AHuskRaisedByAReleasesBlastCannotTakeTheRoomTheReleaseMade",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Living Bombs at a certain chance raises a husk where a release goes off, "if your Fervour has room for it". One guard
 * holding 80 is released for a thrall. When the thrall and a husk do not both fit, no husk rises and the thrall still
 * fits; the Fervour in hand is not cut while the release goes off. CONTROL: with a thrall small enough for both, the husk
 * rises and the thrall still fits.
 */
bool FCataclysmTreeEditReleaseRoomTest::RunTest(const FString&)
{
	using namespace CataclysmNecromancerTreeEditTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	struct FMade
	{
		bool bSetUp = false;
		int32 Released = -1;
		int32 Husks = -1;
		bool bFits = false;
		float Fervour = -1.0f;
		float KeptAfter = -1.0f;
	};
	const auto Release = [World](float ForAThrallOf, float AcrossMetres) -> FMade
	{
		FMade Out;
		const FVector At(0.0f, AcrossMetres * M, 0.0f);
		FNecromancer Holder(World, At, /*Pool=*/100.0f);
		Holder.Hold({{UCataclysmDetonation::DetonatesWhenReleasedStat, Flat(1.0f)},
					 {UCataclysmDetonation::RaisesHuskChanceStat, Flat(100.0f)},
					 {UCataclysmDetonation::HuskSecondsStat, Flat(8.0f)}});
		ACataclysmMinion* Guard = Raise(Holder, TEXT("BarrowGuard"), At + FVector(10 * M, 0, 0), 5.0f, 80.0f, 1.0f);
		if (!Guard)
		{
			return Out;
		}
		Out.bSetUp = Holder.Fervour() > 0.0f && !UCataclysmCommand::HasRoomForAnotherThrall(Holder.Actor, ForAThrallOf);
		Out.Released = UCataclysmCommand::ReleaseOldestForAThrall(Holder.Actor, ForAThrallOf);
		Out.Husks = UCataclysmCommand::MinionsOfTypeCommandedBy(Holder.Actor, TEXT("Husk")).Num();
		Out.bFits = UCataclysmCommand::HasRoomForAnotherThrall(Holder.Actor, ForAThrallOf);
		Out.Fervour = Holder.Fervour();
		Out.KeptAfter = Holder.System->FervourKeptForAComingFollower;
		return Out;
	};

	const FMade Full = Release(99.0f, 0.0f);
	const FMade Room = Release(40.0f, 300.0f);
	if (!TestTrue(TEXT("set-up: neither thrall fits before the release"), Full.bSetUp && Room.bSetUp))
	{
		return false;
	}
	TestEqual(TEXT("the guard is released"), Full.Released, 1);
	TestEqual(TEXT("A HUSK THAT WOULD TAKE THE THRALL'S ROOM DOES NOT RISE"), Full.Husks, 0);
	TestTrue(TEXT("so the thrall fits"), Full.bFits);
	TestEqual(TEXT("and the 20 Fervour in hand is still there"), Full.Fervour, 20.0f, 0.01f);
	TestEqual(TEXT("and nothing is kept once the release is over"), Full.KeptAfter, 0.0f);
	TestEqual(TEXT("CONTROL: with room for both, the husk rises"), Room.Husks, 1);
	TestTrue(TEXT("CONTROL: and the thrall fits beside it"), Room.bFits);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTreeEditHeldForTheTakeTest,
	"Cataclysm.NecromancerTreeEdit.ACreatureBeingTakenIsNotKilledByTheMinionsReleasedForIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A guard holding all 150 is released for a creature standing beside it with 10 health left, far less than the blast
 * deals. It lives, is no longer held once the release is over, and is taken. CONTROL: a neighbour with as little health,
 * which nobody is taking, dies to the same blast.
 */
bool FCataclysmTreeEditHeldForTheTakeTest::RunTest(const FString&)
{
	using namespace CataclysmNecromancerTreeEditTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FNecromancer Holder(World, FVector::ZeroVector);
	Holder.Hold({{UCataclysmDetonation::DetonatesWhenReleasedStat, Flat(1.0f)}});
	ACataclysmMinion* Guard = Raise(Holder, TEXT("BarrowGuard"), FVector(10 * M, 0, 0), 5.0f, 150.0f, 1.0f);
	FFoe Wanted(World, FVector(12 * M, 0, 0));
	FFoe Neighbour(World, FVector(10 * M, 2 * M, 0));
	for (const FFoe* Weak : {&Wanted, &Neighbour})
	{
		Weak->System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 10.0f);
	}
	if (!TestNotNull(TEXT("set-up: a guard"), Guard)
		|| !TestTrue(TEXT("set-up: its burst would kill either"), ThreeOfItsOwnBlows(Guard) > 10.0f))
	{
		return false;
	}

	const int32 Released = UCataclysmCommand::ReleaseOldestForAThrall(Holder.Actor, 30.0f, Wanted.Actor);
	TestEqual(TEXT("the guard is released"), Released, 1);
	TestFalse(TEXT("THE CREATURE BEING TAKEN LIVES"), UCataclysmSkillEffects::IsDead(Wanted.Actor));
	TestFalse(TEXT("and is held no longer"), Wanted.Actor->bHeldAliveForATake);
	TestTrue(TEXT("CONTROL: its neighbour died to the same blast"), UCataclysmSkillEffects::IsDead(Neighbour.Actor));
	TestTrue(TEXT("and it can be taken"), UCataclysmCommand::Subjugate(Holder.Actor, Wanted.Actor));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTreeEditOneAbominationTest,
	"Cataclysm.NecromancerTreeEdit.TheKillsOfTheReleasedMinionsRaiseNoSecondAbomination",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A floor that started with two creatures; the first's death is half of them, so the Abomination rises and releases a
 * guard holding 100. The guard's blast kills the second creature, whose death is told to the same tally while the first
 * Abomination is still rising: one Abomination stands, holding 100, and it counts both deaths. CONTROL: before the first
 * death none stands.
 */
bool FCataclysmTreeEditOneAbominationTest::RunTest(const FString&)
{
	using namespace CataclysmNecromancerTreeEditTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	UCataclysmCombatEvents* Events = UCataclysmCombatEvents::In(World);
	if (!TestNotNull(TEXT("set-up: the world's combat events"), Events))
	{
		return false;
	}

	FNecromancer Holder(World, FVector::ZeroVector);
	Holder.Hold({{UCataclysmDetonation::DetonatesWhenReleasedStat, Flat(1.0f)},
				 {UCataclysmBoneGiants::AbominationRisesStat, Flat(1.0f)}});
	ACataclysmMinion* Guard = Raise(Holder, TEXT("BarrowGuard"), FVector(10 * M, 0, 0), 5.0f, 100.0f, 1.0f);
	FFoe First(World, FVector(0, 30 * M, 0));
	FFoe Second(World, FVector(12 * M, 0, 0));
	Second.System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 10.0f);
	UCataclysmBoneGiants::NoteStartedWith(First.Actor);
	UCataclysmBoneGiants::NoteStartedWith(Second.Actor);
	if (!TestNotNull(TEXT("set-up: a guard"), Guard)
		|| !TestEqual(TEXT("set-up: one of the two must die"), UCataclysmBoneGiants::KillsNeededFor(Holder.Actor), 1)
		|| !TestNull(TEXT("CONTROL: no Abomination yet"), UCataclysmBoneGiants::AbominationOf(Holder.Actor)))
	{
		return false;
	}

	// AS THE PLAYER'S CHARACTER TELLS IT: every death the world announces is told to the tally.
	const FDelegateHandle Heard = Events->OnDeath.AddLambda([&Holder](const FCataclysmDeathNotice& Notice)
	{
		UCataclysmBoneGiants::NoteDeath(Holder.Actor, Notice);
	});
	TellTheTally(Holder, First);
	Events->OnDeath.Remove(Heard);

	const ACataclysmMinion* Abomination = UCataclysmBoneGiants::AbominationOf(Holder.Actor);
	TestNotNull(TEXT("the Abomination stands"), Abomination);
	TestTrue(TEXT("set-up: the guard's blast killed the second creature"), UCataclysmSkillEffects::IsDead(Second.Actor));
	TestEqual(TEXT("and both deaths are counted"), UCataclysmBoneGiants::KilledOfStartBy(Holder.Actor), 2);
	TestEqual(TEXT("ONE ABOMINATION STANDS and nothing else"),
			  UCataclysmCommand::ThingsCommandedBy(Holder.Actor).Num(), 1);
	TestEqual(TEXT("holding 100 Fervour"), UCataclysmCommand::ReservedFervourOf(Holder.Actor),
			  UCataclysmBoneGiants::AbominationReserve, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTreeEditGoesOffOnceTest,
	"Cataclysm.NecromancerTreeEdit.AMinionWhoseBlastRaisesTheAbominationGoesOffOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A guard holding 100 of 150 is detonated, and its blast kills the creature whose death raises the Abomination, which
 * needs the guard's room: the guard is released from inside its own blast. It goes off once: a strong enemy beside it
 * loses one burst. CONTROL: with no Abomination to raise, the same enemy loses the same.
 */
bool FCataclysmTreeEditGoesOffOnceTest::RunTest(const FString&)
{
	using namespace CataclysmNecromancerTreeEditTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	UCataclysmCombatEvents* Events = UCataclysmCombatEvents::In(World);
	if (!TestNotNull(TEXT("set-up: the world's combat events"), Events))
	{
		return false;
	}

	struct FWentOff
	{
		bool bSetUp = false;
		bool bKilled = false;
		bool bRose = false;
		float Lost = -1.0f;
		float OwnBurst = -1.0f;
	};
	const auto GoOff = [World, Events](bool bRises, float AcrossMetres) -> FWentOff
	{
		FWentOff Out;
		const FVector At(0.0f, AcrossMetres * M, 0.0f);
		FNecromancer Holder(World, At);
		FRows Rows{{UCataclysmDetonation::DetonatesWhenReleasedStat, Flat(1.0f)}};
		if (bRises)
		{
			Rows.Add({UCataclysmBoneGiants::AbominationRisesStat, Flat(1.0f)});
		}
		Holder.Hold(Rows);
		ACataclysmMinion* Guard = Raise(Holder, TEXT("BarrowGuard"), At + FVector(10 * M, 0, 0), 5.0f, 100.0f, 1.0f);
		FFoe Weak(World, At + FVector(12 * M, 0, 0));
		FFoe Strong(World, At + FVector(10 * M, 2 * M, 0));
		Weak.System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 10.0f);
		if (!Guard)
		{
			return Out;
		}
		UCataclysmBoneGiants::NoteStartedWith(Weak.Actor);
		Out.bSetUp = !UCataclysmBoneGiants::AbominationOf(Holder.Actor);
		Out.OwnBurst = ThreeOfItsOwnBlows(Guard);

		const FDelegateHandle Heard = Events->OnDeath.AddLambda([&Holder](const FCataclysmDeathNotice& Notice)
		{
			UCataclysmBoneGiants::NoteDeath(Holder.Actor, Notice);
		});
		UCataclysmDetonation::Detonate(Guard, /*SetOffBy=*/nullptr);
		Events->OnDeath.Remove(Heard);

		Out.bKilled = UCataclysmSkillEffects::IsDead(Weak.Actor);
		Out.bRose = UCataclysmBoneGiants::AbominationOf(Holder.Actor) != nullptr;
		Out.Lost = Strong.Lost();
		return Out;
	};

	// THE CONTROL FIRST: the floor's starting count grows by one creature in each scene, and one kill of one or of two
	// is what the Abomination needs in either.
	const FWentOff Alone = GoOff(false, 0.0f);
	const FWentOff Rises = GoOff(true, 300.0f);
	if (!TestTrue(TEXT("set-up: both scenes"), Alone.bSetUp && Rises.bSetUp && Rises.OwnBurst > 0.0f)
		|| !TestTrue(TEXT("set-up: the blast killed the weak creature in both"), Alone.bKilled && Rises.bKilled))
	{
		return false;
	}
	TestTrue(TEXT("its kill raised the Abomination"), Rises.bRose);
	TestEqual(TEXT("AND THE GUARD WENT OFF ONCE"), Rises.Lost, Rises.OwnBurst, Rises.OwnBurst * 0.01f);
	TestFalse(TEXT("CONTROL: none rises without the vow"), Alone.bRose);
	TestEqual(TEXT("CONTROL: and the enemy loses the same burst"), Alone.Lost, Alone.OwnBurst, Alone.OwnBurst * 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTreeEditUnraisedDetonationTest,
	"Cataclysm.NecromancerTreeEdit.EveryNodeOnADetonationCountsForAMinionNoSummonSkillRaised",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A husk no summon skill raised is detonated with 50% increased detonation damage, 100% increased detonation area,
 * Lingering Rot's 10% for 4 seconds and Mass Grave's 40% within 3 m. Its 4 m burst is three times its own hit, raised by
 * half, and strikes an enemy 6 m away; the second husk, 2.8 m off, goes for 40% of that and strikes an enemy only it
 * reaches; and the first leaves ground dealing a tenth of what it dealt. CONTROLS: with none of the rows the enemy 6 m
 * away is not struck, the near one loses three of the husk's hits, the second husk stands and no ground is left; and
 * Ripened's explosion, which is no detonation, takes none of them.
 */
bool FCataclysmTreeEditUnraisedDetonationTest::RunTest(const FString&)
{
	using namespace CataclysmNecromancerTreeEditTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	struct FWentOff
	{
		bool bSetUp = false;
		bool bSecondStands = false;
		float NearLost = -1.0f;
		float SixMetresLost = -1.0f;
		float SecondsOwnLost = -1.0f;
		float OwnBurst = -1.0f;
		TArray<float> Rot;
	};
	const auto GoOff = [World](bool bHeld, bool bRipens, float AcrossMetres) -> FWentOff
	{
		FWentOff Out;
		const FVector At(0.0f, AcrossMetres * M, 0.0f);
		FNecromancer Holder(World, At);
		FRows Rows;
		if (bHeld)
		{
			Rows = {{UCataclysmDetonation::DetonationDamageStat, Increased(50.0f)},
					{UCataclysmDetonation::DetonationAreaStat, Increased(100.0f)},
					{UCataclysmDetonation::RotSecondsStat, Flat(4.0f)},
					{UCataclysmDetonation::RotPercentStat, Flat(10.0f)},
					{UCataclysmDetonation::SpreadPercentStat, Flat(40.0f)},
					{UCataclysmDetonation::SpreadRadiusMetresStat, Flat(3.0f)}};
		}
		if (bRipens)
		{
			Rows.Add({UCataclysmDetonation::ExplodesAtLifespanEndChanceStat, Flat(100.0f)});
		}
		Holder.Hold(Rows);
		// THE SECOND 2.8 M FROM THE FIRST, inside Mass Grave's 3 m. Doubled, each burst reaches 8 m. The enemy 6 m on the
		// other side of the first is 8.8 m from the second, so only the first's reaches it; the enemy 10 m from the first
		// is 7.2 m from the second, so only the second's does.
		ACataclysmMinion* First = Raise(Holder, TEXT("Husk"), At + FVector(20 * M, 0, 0), 4.0f);
		ACataclysmMinion* Second = Raise(Holder, TEXT("Husk"), At + FVector(20 * M, 2.8f * M, 0), 4.0f);
		FFoe SixMetres(World, At + FVector(20 * M, -6 * M, 0));
		FFoe SecondsOwn(World, At + FVector(20 * M, 10.0f * M, 0));
		if (!First || !Second)
		{
			return Out;
		}
		Out.bSetUp = !First->SummonedBy.IsValid();
		Out.OwnBurst = ThreeOfItsOwnBlows(First);
		if (bRipens)
		{
			UCataclysmDetonation::RipenAtLifespanEnd(First);
		}
		else
		{
			UCataclysmDetonation::Detonate(First, /*SetOffBy=*/nullptr);
		}
		Out.bSecondStands = Stands(Second);
		Out.SixMetresLost = SixMetres.Lost();
		Out.SecondsOwnLost = SecondsOwn.Lost();
		for (TActorIterator<ACataclysmGroundZone> Zone(World); Zone; ++Zone)
		{
			if (IsValid(*Zone) && Zone->GetOwner() == Holder.Actor)
			{
				Out.Rot.Add(Zone->DamagePerTick);
			}
		}
		return Out;
	};

	// WHAT ONE BURST DEALS WITH NO ROW, on an enemy 2 m from a husk alone.
	float PlainLost = -1.0f;
	{
		FNecromancer Holder(World, FVector(0, 1200 * M, 0));
		ACataclysmMinion* Alone = Raise(Holder, TEXT("Husk"), FVector(20 * M, 1200 * M, 0), 4.0f);
		FFoe Near(World, FVector(22 * M, 1200 * M, 0));
		if (!TestNotNull(TEXT("set-up: a husk alone"), Alone))
		{
			return false;
		}
		const float OwnBurst = ThreeOfItsOwnBlows(Alone);
		UCataclysmDetonation::Detonate(Alone, /*SetOffBy=*/nullptr);
		PlainLost = Near.Lost();
		TestEqual(TEXT("CONTROL: with no row it deals three times its own hit"), PlainLost, OwnBurst, OwnBurst * 0.01f);
	}

	const FWentOff Held = GoOff(true, false, 0.0f);
	const FWentOff None = GoOff(false, false, 400.0f);
	const FWentOff Ripened = GoOff(true, true, 800.0f);
	if (!TestTrue(TEXT("set-up: each scene"), Held.bSetUp && None.bSetUp && Ripened.bSetUp && PlainLost > 0.0f))
	{
		return false;
	}
	AddInfo(FString::Printf(TEXT("A HUSK NO SKILL RAISED: plain %.1f, 6 m away %.1f, the second's own %.1f, %d patches"),
							PlainLost, Held.SixMetresLost, Held.SecondsOwnLost, Held.Rot.Num()));
	TestEqual(TEXT("THE ROWS ON A DETONATION REACH IT: an enemy 6 m away loses half as much again"), Held.SixMetresLost,
			  PlainLost * 1.5f, PlainLost * 0.02f);
	TestFalse(TEXT("MASS GRAVE SETS OFF THE SECOND HUSK"), Held.bSecondStands);
	TestEqual(TEXT("AT 40% AND NOT 100%: the enemy only it reaches"), Held.SecondsOwnLost, PlainLost * 1.5f * 0.4f,
			  PlainLost * 0.02f);
	TestTrue(TEXT("LINGERING ROT DEALS A TENTH OF A DETONATION'S FIGURE EACH SECOND"),
			 Held.Rot.ContainsByPredicate([&](float Tick)
			 {
				 return FMath::IsNearlyEqual(Tick, PlainLost * 0.15f, PlainLost * 0.005f)
					 || FMath::IsNearlyEqual(Tick, PlainLost * 0.06f, PlainLost * 0.005f);
			 }));
	TestEqual(TEXT("CONTROL: with no row an enemy 6 m away is not struck"), None.SixMetresLost, 0.0f, 0.001f);
	TestTrue(TEXT("CONTROL: the second husk stands"), None.bSecondStands);
	TestEqual(TEXT("CONTROL: and no ground is left"), None.Rot.Num(), 0);
	TestEqual(TEXT("CONTROL: RIPENED'S EXPLOSION TAKES NONE OF THEM: 6 m away nothing is lost"), Ripened.SixMetresLost,
			  0.0f, 0.001f);
	TestTrue(TEXT("CONTROL: nor sets off the second"), Ripened.bSecondStands);
	TestEqual(TEXT("CONTROL: nor leaves ground"), Ripened.Rot.Num(), 0);
	return true;
}

// ==========================================================================
// 9. Fervour, the starting node
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTreeEditFarKillFervourTest,
	"Cataclysm.NecromancerTreeEdit.AMinionsKillPaysFervourHoweverFarAwayAndOneBesideYouPaysOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "1 each time an enemy dies within 10 metres of you or to one of your minions", at 50% increased Fervour from deaths, so
 * 1.5 each. 30 metres away: an imp's blow, a husk detonated by the skill that raised it, a husk no skill raised, and an
 * imp's blow under Conduit, which makes the kill the player's. 5 metres away an imp's kill is both halves of the sentence
 * and pays once. CONTROLS: the player's own kill 30 metres away pays nothing; and with the nearby half alone, which is
 * what the Masochist and the Ravager have, an imp's kill 30 metres away pays nothing and one 5 metres away pays.
 */
bool FCataclysmTreeEditFarKillFervourTest::RunTest(const FString&)
{
	using namespace CataclysmNecromancerTreeEditTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FPlayer Player(World);
	if (!TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable()))
	{
		return false;
	}
	UCataclysmSummonSkill* Raiser = Grant<UCataclysmSummonSkill>(
		Player, ECataclysmAbilitySlot::Ultimate, TEXT("Minions=Husk:1; Radius=4"), TEXT("The raising skill"));
	const FVector FarAway(30 * M, 0, 0);
	const FVector Beside(5 * M, 0, 0);
	ACataclysmMinion* FarImp = Raise(Player, TEXT("Imp"), FarAway + FVector(0, 1 * M, 0), 0.0f);
	ACataclysmMinion* NearImp = Raise(Player, TEXT("Imp"), Beside + FVector(0, 1 * M, 0), 0.0f);
	if (!TestTrue(TEXT("set-up: a summon skill and two imps"), Raiser && FarImp && NearImp))
	{
		return false;
	}

	/** What the player gains from a creature with 100 health killed at `Where` by `Kill`; -1 when it did not die. */
	const auto Gained = [&](const FVector& Where, TFunctionRef<void(const FFoe&)> Kill) -> float
	{
		const FFoe Foe(World, Where, 100.0f);
		Player.Set(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 0.0f);
		Kill(Foe);
		return UCataclysmSkillEffects::IsDead(Foe.Actor) ? Player.Fervour() : -1.0f;
	};
	const auto ByTheFarImp = [&](const FFoe& Foe) { FarImp->AttackTarget(Foe.Actor); };
	const auto ByTheNearImp = [&](const FFoe& Foe) { NearImp->AttackTarget(Foe.Actor); };
	const auto ByThePlayer = [&](const FFoe& Foe)
	{
		UCataclysmSkillEffects::ApplyHit(Player.Actor, Foe.Actor, /*DamagePercent=*/100.0f, FGameplayTagContainer());
	};
	const auto ByADetonation = [&](UCataclysmSummonSkill* RaisedBy)
	{
		return [&Player, FarAway, RaisedBy](const FFoe& Foe)
		{
			ACataclysmMinion* Husk = Raise(Player, TEXT("Husk"), FarAway + FVector(0, -2 * M, 0), 4.0f, /*Reserve=*/0.0f,
										   /*Since=*/0.0f, RaisedBy);
			UCataclysmDetonation::Detonate(Husk, RaisedBy);
		};
	};

	const FRows Nearby{{UCataclysmFervour::OnEnemyDeathNearbyStat, Flat(1.0f)},
					   {UCataclysmFervour::OnEnemyDeathNearbyStat, Increased(50.0f)}};
	FRows Both = Nearby;
	Both.Add({UCataclysmFervour::OnFarEnemyDeathToAFollowerStat, Flat(1.0f)});
	FRows WithConduit = Both;
	WithConduit.Add({TEXT("minion_hits_count_as_yours"), Flat(1.0f)});

	Player.Hold(Both);
	TestEqual(TEXT("AN IMP'S KILL 30 METRES AWAY PAYS 1, at 50% increased"), Gained(FarAway, ByTheFarImp), 1.5f, 0.001f);
	TestEqual(TEXT("and so does a detonation's, though the hit is the player's skill's"),
			  Gained(FarAway, ByADetonation(Raiser)), 1.5f, 0.001f);
	TestEqual(TEXT("and the detonation of a husk no summon skill raised"), Gained(FarAway, ByADetonation(nullptr)), 1.5f,
			  0.001f);
	TestEqual(TEXT("AN IMP'S KILL 5 METRES AWAY PAYS ONCE"), Gained(Beside, ByTheNearImp), 1.5f, 0.001f);
	TestEqual(TEXT("CONTROL: the player's own kill 30 metres away pays nothing"), Gained(FarAway, ByThePlayer), 0.0f,
			  0.001f);
	TestEqual(TEXT("CONTROL: and one 5 metres away pays"), Gained(Beside, ByThePlayer), 1.5f, 0.001f);

	Player.Hold(WithConduit);
	TestTrue(TEXT("set-up: Conduit makes the imp's blows the player's"), ACataclysmMinion::HitsCountAsTheSummoners(FarImp));
	TestEqual(TEXT("and under Conduit the imp's kill 30 metres away pays the same"), Gained(FarAway, ByTheFarImp), 1.5f,
			  0.001f);

	Player.Hold(Nearby);
	TestEqual(TEXT("CONTROL: with the nearby half alone an imp's kill 30 metres away pays nothing"),
			  Gained(FarAway, ByTheFarImp), 0.0f, 0.001f);
	TestEqual(TEXT("CONTROL: and one 5 metres away pays"), Gained(Beside, ByTheNearImp), 1.5f, 0.001f);
	return true;
}

// ==========================================================================
// 10. Shielding Ranks, Death Ward and Steadfast Among Them
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTreeEditGraveLimbDefencesTest,
	"Cataclysm.NecromancerTreeEdit.TheGraveLimbsReductionAndResistanceAreWholePercentsForACharacterWithNone",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Three nodes whose rows were `increased`, a share of what the character already had, and are flat since 2026-12-21, on a
 * character with no Damage Reduction and no Crowd Control Resistance of its own, a hit of 1,000 at a time.
 *   SHIELDING RANKS (gr_a0): "+1% Damage Reduction per point while five or more of your minions are within 6 metres of
 *     you." At 10 points a hit takes 900 with five near and 1,000 with four.
 *   DEATH WARD (gr_b1): "+2% Damage Reduction per point for 3 seconds after one of your minions dies within 6 metres of
 *     you." At 10 points a hit takes 800 at once after such a death and 1,000 four seconds after it.
 *   STEADFAST AMONG THEM (gr_c0): "+2 Crowd Control Resistance per point, doubled while five or more of your minions are
 *     within 6 metres of you." At 10 points a second of crowd control lasts 0.8 seconds, and 0.6 with five near.
 * CONTROL: the same rows as `increased` take nothing off.
 */
bool FCataclysmTreeEditGraveLimbDefencesTest::RunTest(const FString&)
{
	using namespace CataclysmNecromancerTreeEditTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FNecromancer Holder(World, FVector::ZeroVector);
	const FFoe Striker(World, FVector(40 * M, 0, 0));
	TArray<ACataclysmMinion*> Imps;
	for (const FVector& At : {FVector(3 * M, 0, 0), FVector(-3 * M, 0, 0), FVector(0, 3 * M, 0), FVector(0, -3 * M, 0),
							  FVector(20 * M, 0, 0)})
	{
		Imps.Add(Raise(Holder, TEXT("Imp"), At, 0.0f));
	}
	if (!TestFalse(TEXT("set-up: five imps, four of them near"), Imps.Contains(nullptr)))
	{
		return false;
	}
	const auto AHitTakes = [&Holder, &Striker]
	{
		const float Before = HealthOf(Holder.Actor);
		UCataclysmSkillEffects::ApplyDirectDamage(Striker.Actor, Holder.Actor, 1000.0f);
		return Before - HealthOf(Holder.Actor);
	};
	const auto ASecondOfControlLasts = [&Holder]
	{
		return UCataclysmSkillEffects::AfterCrowdControlResistance(Holder.Actor, 1.0f);
	};
	const auto TheFifthStands = [&Imps](float Metres) { Imps[4]->SetActorLocation(FVector(Metres * M, 0, 0)); };
	const auto AfterADeathNearby = [](FCataclysmStatModifier Made)
	{
		Made.Condition = ECataclysmStatCondition::MinionDeathInReachWithinSeconds;
		Made.ConditionValue = 3.0f;
		Made.ReachMetres = 6.0f;
		return Made;
	};
	const TCHAR* const Reduction = TEXT("damage_reduction");
	const TCHAR* const Resistance = UCataclysmSkillEffects::CrowdControlResistanceStat;
	TestEqual(TEXT("CONTROL: with no node a hit takes all of it"), AHitTakes(), 1000.0f, 0.5f);

	Holder.Hold({{Reduction, WithMinionsNear(Flat(10.0f), 5.0f)}});
	TestEqual(TEXT("CONTROL: Shielding Ranks with four near takes nothing off"), AHitTakes(), 1000.0f, 0.5f);
	TheFifthStands(5.0f);
	TestEqual(TEXT("**SHIELDING RANKS with five near takes 10% off a hit**"), AHitTakes(), 900.0f, 0.5f);
	Holder.Hold({{Reduction, WithMinionsNear(Increased(10.0f), 5.0f)}});
	TestEqual(TEXT("CONTROL: as an increase it took nothing off"), AHitTakes(), 1000.0f, 0.5f);

	const FRows Steadfast{{Resistance, Flat(20.0f)}, {Resistance, WithMinionsNear(Flat(20.0f), 5.0f)}};
	Holder.Hold(Steadfast);
	TestEqual(TEXT("**STEADFAST AMONG THEM with five near takes 40% off crowd control**"), ASecondOfControlLasts(), 0.6f,
			  0.001f);
	TheFifthStands(20.0f);
	TestEqual(TEXT("**and with four near 20%**"), ASecondOfControlLasts(), 0.8f, 0.001f);
	Holder.Hold({{Resistance, Increased(20.0f)}});
	TestEqual(TEXT("CONTROL: as an increase it took nothing off"), ASecondOfControlLasts(), 1.0f, 0.001f);

	Holder.Hold({{Reduction, AfterADeathNearby(Flat(20.0f))}});
	TestEqual(TEXT("CONTROL: Death Ward before a death takes nothing off"), AHitTakes(), 1000.0f, 0.5f);
	SetHealthShareOf(Imps[0], 0.0f);
	TestEqual(TEXT("**DEATH WARD takes 20% off a hit after a minion died 3 metres away**"), AHitTakes(), 800.0f, 0.5f);
	Holder.Hold({{Reduction, AfterADeathNearby(Increased(20.0f))}});
	TestEqual(TEXT("CONTROL: as an increase it took nothing off"), AHitTakes(), 1000.0f, 0.5f);
	Holder.Hold({{Reduction, AfterADeathNearby(Flat(20.0f))}});
	CataclysmTestWorld::RunClock(World, 4.0f);
	TestEqual(TEXT("CONTROL: four seconds after the death a hit takes all of it"), AHitTakes(), 1000.0f, 0.5f);
	return true;
}

// ==========================================================================
// 11. Bone Knit
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTreeEditBoneKnitTest,
	"Cataclysm.NecromancerTreeEdit.BoneKnitRestoresAShareOfMaximumHealthForThreeSecondsAfterAMinionsDeath",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * BONE KNIT (Necromancer_basic_gr_b2): "You regenerate 0.25% of your maximum health each second per point while one of your
 * minions has died in the last 3 seconds." Its row by hand at 4 points: 0.04 health a second for every 4 of maximum
 * health, 1,000 of 100,000. It was `increased` until 2026-12-21, a share of the 1 health a second a Necromancer has.
 * CONTROLS: nothing before a death, nothing 4 seconds after one, and nothing from the old row on a character that
 * regenerates nothing.
 */
bool FCataclysmTreeEditBoneKnitTest::RunTest(const FString&)
{
	using namespace CataclysmNecromancerTreeEditTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FNecromancer Holder(World, FVector::ZeroVector);
	ACataclysmMinion* Imp = Raise(Holder, TEXT("Imp"), FVector(15 * M, 0, 0), 0.0f);
	if (!TestNotNull(TEXT("set-up: an imp"), Imp))
	{
		return false;
	}
	const auto AfterADeath = [](FCataclysmStatModifier Made)
	{
		Made.Condition = ECataclysmStatCondition::WithinSecondsOfMinionDeath;
		Made.ConditionValue = 3.0f;
		return Made;
	};
	const auto ASecondRestores = [&Holder]
	{
		SetHealthShareOf(Holder.Actor, 0.5f);
		const float Before = HealthOf(Holder.Actor);
		UCataclysmRegeneration::ApplyStep(Holder.Actor, /*SecondsInStep=*/1.0f, /*SecondsSinceLastDamage=*/100.0f);
		return HealthOf(Holder.Actor) - Before;
	};
	FCataclysmStatModifier ForEveryFour = AfterADeath(Flat(0.04f));
	ForEveryFour.Scale = ECataclysmStatScale::PerPointOfMaximumHealth;
	ForEveryFour.ScaleStep = 4.0f;
	const FRows BoneKnit{{UCataclysmRegeneration::HealthRegenStat, ForEveryFour}};
	const FRows AsAnIncrease{{UCataclysmRegeneration::HealthRegenStat, AfterADeath(Increased(12.0f))}};

	Holder.Hold(BoneKnit);
	TestEqual(TEXT("CONTROL: before a death a second restores nothing"), ASecondRestores(), 0.0f, 0.01f);
	SetHealthShareOf(Imp, 0.0f);
	TestEqual(TEXT("**after a minion's death a second restores 1% of 100,000 at 4 points**"), ASecondRestores(), 1000.0f,
			  1.0f);
	Holder.Hold(AsAnIncrease);
	TestEqual(TEXT("CONTROL: as an increase it restored nothing"), ASecondRestores(), 0.0f, 0.01f);
	Holder.Hold(BoneKnit);
	CataclysmTestWorld::RunClock(World, 4.0f);
	TestEqual(TEXT("CONTROL: and 4 seconds after the death nothing"), ASecondRestores(), 0.0f, 0.01f);
	return true;
}

// ==========================================================================
// 12. Many Made One
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTreeEditManyMadeOneTest,
	"Cataclysm.NecromancerTreeEdit.ManyMadeOneRaisesTheHealthOfPermanentMinionsAndOfTheAbomination",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * MANY MADE ONE (Necromancer_basic_lg_d0): "Your permanent minions and your Abomination have +2% increased health per
 * point." At 8 points, 16%, beside a row of 20% that reaches every minion: a permanent guard and the Abomination have 1.36
 * times the health of a holder's without rows, one sum of increases, and a guard with a lifespan 1.2 times. The
 * Abomination's is asked as it rises and again at the kill it grows by. CONTROL: Standing Army's row, for permanent
 * minions alone, raises the guard's health and not the Abomination's.
 */
bool FCataclysmTreeEditManyMadeOneTest::RunTest(const FString&)
{
	using namespace CataclysmNecromancerTreeEditTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FGameplayTag Permanent = UCataclysmNecromancerArmy::PermanentTag();
	const FGameplayTag TheAbomination = UCataclysmBoneGiants::AbominationTag();
	if (!TestTrue(TEXT("set-up: Minion.Permanent and Minion.Abomination are in the tag vocabulary"),
				  Permanent.IsValid() && TheAbomination.IsValid()))
	{
		return false;
	}
	TestFalse(TEXT("CONTROL: the type both giants share does not carry the Abomination's tag"),
			  ACataclysmMinion::TagsOfType(UCataclysmBoneGiants::GiantTypeName).HasTagExact(TheAbomination));

	/** Maximum health: a permanent guard's, one with a lifespan, the Abomination's as it rose, and what one kill added. */
	struct FHealths
	{
		float PermanentGuard = 0.0f;
		float Guard = 0.0f;
		float Rose = 0.0f;
		float Grew = 0.0f;
	};
	const auto Measure = [World](const FRows& Rows, float AcrossMetres)
	{
		FHealths Out;
		const FVector At(0.0f, AcrossMetres * M, 0.0f);
		const FNecromancer Holder(World, At, /*Pool=*/400.0f);
		Holder.Hold(Rows);
		UCataclysmSummonSkill* Lasting =
			Grant<UCataclysmSummonSkill>(Holder, ECataclysmAbilitySlot::Ultimate,
										 TEXT("Count=1; Minions=BarrowGuard:1; FervourReserve=10; Permanent=1"),
										 TEXT("Barrow Guard"));
		UCataclysmSummonSkill* Passing =
			Grant<UCataclysmSummonSkill>(Holder, ECataclysmAbilitySlot::Special,
										 TEXT("Count=1; Duration=60; Minions=BarrowGuard:1; FervourReserve=10"),
										 TEXT("A guard for a minute"));
		if (!Lasting || !Passing)
		{
			return Out;
		}
		Out.PermanentGuard = HealthOf(Lasting->SummonOne(), /*bMaximum=*/true);
		Out.Guard = HealthOf(Passing->SummonOne(), /*bMaximum=*/true);

		const FFoe First(World, At + FVector(30 * M, 0, 0), /*Health=*/100000.0f);
		const FFoe Second(World, At + FVector(34 * M, 0, 0), /*Health=*/50000.0f);
		TellTheTally(Holder, First);
		const ACataclysmMinion* Abomination =
			UCataclysmBoneGiants::RaiseAbomination(Holder.Actor, At + FVector(20 * M, 0, 0));
		Out.Rose = HealthOf(Abomination, /*bMaximum=*/true);
		TellTheTally(Holder, Second);
		Out.Grew = HealthOf(Abomination, /*bMaximum=*/true) - Out.Rose;
		return Out;
	};
	const auto Health = [](const FCataclysmStatModifier& Line)
	{
		return TPair<const TCHAR*, FCataclysmStatModifier>(TEXT("minion_health"), Line);
	};
	const FHealths Plain = Measure({}, 0.0f);
	const FHealths Made = Measure({Health(Increased(20.0f)), Health(Requiring(Increased(16.0f), Permanent)),
								   Health(Requiring(Increased(16.0f), TheAbomination))},
								  200.0f);
	const FHealths Standing =
		Measure({Health(Increased(20.0f)), Health(Requiring(Increased(16.0f), Permanent))}, 400.0f);

	AddInfo(FString::Printf(TEXT("MANY MADE ONE, permanent guard / guard / Abomination / its growth: %.0f %.0f %.0f %.0f "
								 "without rows, %.0f %.0f %.0f %.0f with them, %.0f %.0f %.0f %.0f without its own row"),
							Plain.PermanentGuard, Plain.Guard, Plain.Rose, Plain.Grew, Made.PermanentGuard, Made.Guard,
							Made.Rose, Made.Grew, Standing.PermanentGuard, Standing.Guard, Standing.Rose, Standing.Grew));
	if (!TestTrue(TEXT("set-up: all four have health"),
				  Plain.PermanentGuard > 0.0f && Plain.Guard > 0.0f && Plain.Rose > 0.0f && Plain.Grew > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("**a permanent guard has 36% more**"), Made.PermanentGuard / Plain.PermanentGuard, 1.36f, 0.001f);
	TestEqual(TEXT("**THE ABOMINATION RISES WITH 36% MORE**"), Made.Rose / Plain.Rose, 1.36f, 0.001f);
	TestEqual(TEXT("**and a kill adds 36% more to it**"), Made.Grew / Plain.Grew, 1.36f, 0.001f);
	TestEqual(TEXT("CONTROL: a guard with a lifespan has 20% more"), Made.Guard / Plain.Guard, 1.2f, 0.001f);
	TestEqual(TEXT("CONTROL: the row for permanent minions raises a permanent guard's health"),
			  Standing.PermanentGuard / Plain.PermanentGuard, 1.36f, 0.001f);
	TestEqual(TEXT("CONTROL: and not the Abomination's as it rises"), Standing.Rose / Plain.Rose, 1.2f, 0.001f);
	TestEqual(TEXT("CONTROL: nor what a kill adds to it"), Standing.Grew / Plain.Grew, 1.2f, 0.001f);
	return true;
}

// ==========================================================================
// 13. Reforged
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTreeEditReforgedTest,
	"Cataclysm.NecromancerTreeEdit.ASkillThatRaisesPermanentMinionsIsFreeWhenTooMuchFervourIsReservedToPayForIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * REFORGED (Necromancer_basic_lg_stem1): "A skill that raises permanent minions costs no Fervour when too much of your
 * Fervour is reserved to pay for it. With no room for another, it restores 10% per point of the maximum health of your most
 * wounded permanent minion." The owner's page has the case: 136 Fervour and twelve Barrow Guards of 10 each leave 16, and
 * a use costs 20. At 6 points the next use is free and raises a thirteenth, and the one after it heals 60%; both pay
 * their mana. CONTROLS: the use refused without the node; with it, a skill that raises husks and one that takes a creature
 * still at their price; and the guards' skill at its price again once ten guards leave 36.
 */
bool FCataclysmTreeEditReforgedTest::RunTest(const FString&)
{
	using namespace CataclysmNecromancerTreeEditTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FNecromancer Raiser(World, FVector::ZeroVector, /*Pool=*/136.0f);

	/** A skill that costs 20 Fervour and some mana, and has no cooldown. */
	const auto Priced = [&Raiser](ECataclysmAbilitySlot Slot, const TCHAR* Shape, const TCHAR* Name)
	{
		UCataclysmSummonSkill* Skill = Grant<UCataclysmSummonSkill>(Raiser, Slot, Shape, Name);
		if (Skill)
		{
			Skill->FervourCostOverride = 20.0f;
			Skill->ManaCostOverride = 50.0f;
			Skill->CooldownOverride = 0.0f;
		}
		return Skill;
	};
	UCataclysmSummonSkill* Guards =
		Priced(ECataclysmAbilitySlot::Ultimate, TEXT("Count=2; Minions=BarrowGuard:2; FervourReserve=10; Permanent=1"),
			   TEXT("Barrow Guard"));
	const UCataclysmSummonSkill* Husks =
		Priced(ECataclysmAbilitySlot::Special, TEXT("Count=4; Duration=8; Minions=Husk:4; FervourReserve=3"),
			   TEXT("Shallow Graves"));
	const UCataclysmSummonSkill* Taking =
		Priced(ECataclysmAbilitySlot::Heavy, TEXT("Range=15; Possess=1; Permanent=1; FervourReserve=20"),
			   TEXT("A take"));
	if (!TestTrue(TEXT("set-up: three skills"), Guards && Husks && Taking))
	{
		return false;
	}
	TArray<ACataclysmMinion*> Raised;
	for (int32 Index = 0; Index < 12; ++Index)
	{
		Raised.Add(Guards->SummonOne());
	}
	const auto Standing = [&Raiser] { return UCataclysmCommand::ThingsCommandedBy(Raiser.Actor).Num(); };
	const auto Press = [&Raiser, Guards]
	{
		return Raiser.System->TryActivateAbility(Guards->GetCurrentAbilitySpecHandle(), /*bAllowRemoteActivation=*/false);
	};
	const auto Mana = [&Raiser] { return Raiser.Get(UCataclysmVitalAttributeSet::GetManaAttribute()); };
	if (!TestTrue(TEXT("set-up: twelve permanent guards"),
				  Standing() == 12 && Raised[0] && UCataclysmNecromancerArmy::IsPermanentMinion(Raised[0]))
		|| !TestEqual(TEXT("set-up: which leave 16 Fervour"), Raiser.Fervour(), 16.0f, 0.001f))
	{
		return false;
	}

	TestEqual(TEXT("CONTROL: without the node a use costs 20"), Guards->FervourCostFor(Raiser.System), 20.0f, 0.001f);
	TestFalse(TEXT("CONTROL: and is refused"), Press());

	Raiser.Hold({{UCataclysmNecromancerArmy::ReforgedHealPercentStat, Flat(60.0f)}});
	TestEqual(TEXT("**WITH THE NODE IT COSTS NO FERVOUR**"), Guards->FervourCostFor(Raiser.System), 0.0f, 0.001f);
	TestEqual(TEXT("CONTROL: a skill that raises husks still costs 20"), Husks->FervourCostFor(Raiser.System), 20.0f,
			  0.001f);
	TestEqual(TEXT("CONTROL: and so does one that takes a creature"), Taking->FervourCostFor(Raiser.System), 20.0f, 0.001f);

	const float ManaCost = Guards->ManaCostFor(Raiser.System);
	const float ManaBefore = Mana();
	TestTrue(TEXT("**AND THE USE IS MADE**"), Press());
	TestEqual(TEXT("**which raises a thirteenth guard**"), Standing(), 13);
	TestEqual(TEXT("and pays its mana"), ManaBefore - Mana(), ManaCost, 0.01f);
	TestTrue(TEXT("set-up: which is more than nothing"), ManaCost > 0.0f);
	TestEqual(TEXT("6 Fervour is left beside thirteen guards"), Raiser.Fervour(), 6.0f, 0.001f);

	SetHealthShareOf(Raised[3], 0.25f);
	SetHealthShareOf(Raised[7], 0.9f);
	TestTrue(TEXT("**with no room for another the use is made**"), Press());
	TestEqual(TEXT("and raises none"), Standing(), 13);
	TestEqual(TEXT("**and restores 60% of the most wounded guard's maximum health**"),
			  HealthOf(Raised[3]) / HealthOf(Raised[3], /*bMaximum=*/true), 0.85f, 0.001f);
	TestEqual(TEXT("CONTROL: and nothing of another's"), HealthOf(Raised[7]) / HealthOf(Raised[7], /*bMaximum=*/true), 0.9f,
			  0.001f);
	TestEqual(TEXT("still for no Fervour"), Raiser.Fervour(), 6.0f, 0.001f);

	for (int32 Index = 0; Index < 3; ++Index)
	{
		Raised[Index]->Destroy();
	}
	TestEqual(TEXT("CONTROL: with ten guards the pool can hold the cost, so a use costs 20 again"),
			  Guards->FervourCostFor(Raiser.System), 20.0f, 0.001f);
	return true;
}

// ==========================================================================
// 14. Ringed in Bone
// ==========================================================================

namespace CataclysmNecromancerTreeEditTest
{
	/** One kind of crowd control, and `By` laying it on `To`: whether it took hold. */
	struct FHoldOfAKind
	{
		const TCHAR* Kind;
		TFunction<bool(AActor* By, AActor* To)> TakesHold;
	};

	TArray<FHoldOfAKind> EveryKindOfHold()
	{
		using Effects = UCataclysmSkillEffects;
		return {
			{TEXT("a stun"), [](AActor* By, AActor* To)
			 { return Effects::ApplyStun(By, To, 2.0f, /*DamageDealt=*/0.0f, /*bStunIsDesigned=*/true); }},
			{TEXT("a knockdown"), [](AActor* By, AActor* To)
			 { return Effects::ApplyKnockdown(By, To, 2.0f, /*DamageDealt=*/0.0f, /*bKnockdownIsDesigned=*/true); }},
			{TEXT("a stagger"), [](AActor* By, AActor* To) { return Effects::ApplyStagger(By, To); }},
			{TEXT("a knockback"), [](AActor* By, AActor* To) { return Effects::ApplyKnockback(By, To, 200.0f); }},
			{TEXT("a pull"), [](AActor* By, AActor* To) { return Effects::ApplyPull(By, To, 100.0f); }},
			{TEXT("a pin"), [](AActor* By, AActor* To) { return Effects::ApplyPin(By, To, 2.0f); }},
			{TEXT("a fear"), [](AActor* By, AActor* To)
			 { return UCataclysmFear::ApplyFear(By, To, 2.0f, By->GetActorLocation()); }},
			{TEXT("a taunt"), [](AActor* By, AActor* To) { return UCataclysmTaunt::ApplyTaunt(By, To, 2.0f); }},
			{TEXT("a silence"), [](AActor* By, AActor* To)
			 { return UCataclysmSilence::ApplySilence(By, To, UCataclysmSilence::SilenceSeconds); }},
			{TEXT("Madness"), [](AActor* By, AActor* To)
			 { return Effects::ApplyNamedEffect(By, To, UCataclysmTeams::MadnessTag(), 3.0f, 0.0f, NAME_None); }}};
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTreeEditRingedInBoneTest,
	"Cataclysm.NecromancerTreeEdit.RingedInBoneStopsEveryCrowdControlWithFiveMinionsNear",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * RINGED IN BONE (Necromancer_keystone_gr_kC): "While five or more of your minions are within 6 metres of you, nothing
 * lowers your Movement Speed except using a skill, and no crowd control can be applied to you." Its row by hand,
 * `immune_to_crowd_control` 1 while five are near, beside the 70 less crowd control resistance of the drawback "CC effects
 * applied to you last 40%-70% longer", which took the 100 resistance this node gave until 2026-12-21 below immunity. Ten
 * kinds, a silence and Madness among them, which asked no immunity until then; the one refused is told. CONTROLS: with
 * the fifth minion 8 metres away, and with five and the drawback but no node, each of the ten takes hold.
 */
bool FCataclysmTreeEditRingedInBoneTest::RunTest(const FString&)
{
	using namespace CataclysmNecromancerTreeEditTest;
	using Effects = UCataclysmSkillEffects;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FPlayer Player(World);
	if (!TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable())
		|| !TestTrue(TEXT("set-up: the tags of a silence and of Madness"),
					 UCataclysmSilence::SilencedTag().IsValid() && UCataclysmTeams::MadnessTag().IsValid()))
	{
		return false;
	}
	const FFoe Foe(World, FVector(4 * M, 0, 0));
	const FVector FifthNear(0, 3 * M, 0);
	const FVector FifthFar(0, 8 * M, 0);
	for (const FVector& At : {FVector(0, -2 * M, 0), FVector(0, -4 * M, 0), FVector(-2 * M, 0, 0), FVector(-4 * M, 0, 0)})
	{
		Raise(Player, TEXT("Imp"), At, 0.0f);
	}
	ACataclysmMinion* Fifth = Raise(Player, TEXT("Imp"), FifthNear, 0.0f);
	if (!TestTrue(TEXT("set-up: five imps"), Fifth && UCataclysmCommand::ThingsCommandedBy(Player.Actor).Num() == 5))
	{
		return false;
	}

	int32 Refusals = 0;
	const FDelegateHandle Heard = Player.System->OnActionEvent.AddLambda(
		[&Refusals](FName Raised) { Refusals += Raised == FName(TEXT("crowd_control_refused")) ? 1 : 0; });
	const auto Expect = [this, &Player, &Foe, &Refusals](const TCHAR* Case, bool bTakesHold)
	{
		const TArray<FGameplayTag> Left = {Effects::StunnedTag(), Effects::KnockedDownTag(), Effects::StaggeredTag(),
										   Effects::PinnedTag(), UCataclysmFear::FearedTag(), Effects::StunImmuneTag(),
										   UCataclysmSilence::SilencedTag(), UCataclysmTeams::MadnessTag()};
		for (const FHoldOfAKind& Each : EveryKindOfHold())
		{
			// EVERY EARLIER HOLD OFF, the 5 second window of a stun with them, and back to the origin.
			for (const FGameplayTag& Tag : Left)
			{
				Effects::RemoveEffectsGranting(Player.Actor, Tag);
			}
			Player.Actor->SetActorLocation(FVector::ZeroVector);
			const int32 Before = Refusals;
			TestEqual(*FString::Printf(TEXT("%s: whether %s takes hold"), Case, Each.Kind),
					  Each.TakesHold(Foe.Actor, Player.Actor), bTakesHold);
			const bool bToldOfEachRefusal =
				FCString::Strcmp(Each.Kind, TEXT("a silence")) == 0 || FCString::Strcmp(Each.Kind, TEXT("Madness")) == 0;
			if (bToldOfEachRefusal)
			{
				TestEqual(*FString::Printf(TEXT("%s: how often the player is told that %s was refused"), Case, Each.Kind),
						  Refusals - Before, bTakesHold ? 0 : 1);
			}
		}
		UCataclysmTaunt::EndTauntsBy(Foe.Actor);
	};

	const FRows Drawback{{UCataclysmSkillEffects::CrowdControlResistanceStat, Flat(-70.0f)}};
	FRows WithTheNode = Drawback;
	WithTheNode.Add({TEXT("immune_to_crowd_control"), WithMinionsNear(Flat(1.0f), 5.0f)});

	Player.Hold(Drawback);
	TestTrue(TEXT("set-up: the drawback makes a second of crowd control longer than a second"),
			 Effects::AfterCrowdControlResistance(Player.Actor, 1.0f) > 1.0f);
	Expect(TEXT("CONTROL, five near and no node"), true);

	Player.Hold(WithTheNode);
	Expect(TEXT("**FIVE NEAR**"), false);

	Fifth->SetActorLocation(FifthFar);
	Expect(TEXT("CONTROL, four near and the fifth 8 metres away"), true);
	Player.System->OnActionEvent.Remove(Heard);
	return true;
}

// ==========================================================================
// 19, 23 and Festering. What a skill's landing detonates
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTreeEditCopyDetonatesNothingTest,
	"Cataclysm.NecromancerTreeEdit.ACopyOneOfYourMinionsCastsDetonatesNoneOfYourMinions",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * THE HORDE ASCENDANT (Necromancer_capstone_200, option 3): "A copy detonates none of your minions." An all-round strike
 * whose row detonates its caster's minions, as Gravebell's does. Two imps 5 and 7 metres off cast it too, each inside the
 * other's 3 metres: both stand, and the creature between them is struck. CONTROL: the Necromancer's own use of the skill,
 * with both in its reach, detonates both.
 */
bool FCataclysmTreeEditCopyDetonatesNothingTest::RunTest(const FString&)
{
	using namespace CataclysmNecromancerTreeEditTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FNecromancer Holder(World, FVector::ZeroVector);
	const FFoe Foe(World, FVector(6 * M, 1 * M, 0));
	Holder.Hold({{UCataclysmHordeAscendant::ReachMetresStat, Flat(10.0f)},
				 {UCataclysmHordeAscendant::DamagePercentStat, Flat(10.0f)}});
	const ACataclysmMinion* First = Raise(Holder, TEXT("Imp"), FVector(5 * M, 0, 0), 5.0f);
	const ACataclysmMinion* Next = Raise(Holder, TEXT("Imp"), FVector(7 * M, 0, 0), 5.0f);
	UCataclysmStrikeSkill* Own = Grant<UCataclysmStrikeSkill>(
		Holder, ECataclysmAbilitySlot::Heavy, TEXT("Radius=9; Angle=360; Detonates=1"), TEXT("A tolling swing"));
	if (!TestTrue(TEXT("set-up: two imps and the Necromancer's own use"), First && Next && Own))
	{
		return false;
	}
	FCataclysmWeaponSkill Copied;
	Copied.Name = TEXT("A tolling swing");
	Copied.Slot = ECataclysmAbilitySlot::Heavy;
	Copied.Shape = ECataclysmSkillShape::Strike;
	Copied.Params = UCataclysmSkillShapes::ParseParams(TEXT("Radius=3; Angle=360; Detonates=1"));
	Copied.DamagePercent = 100.0f;

	TestEqual(TEXT("set-up: both imps cast it"),
			  UCataclysmHordeAscendant::EveryFollowerNearCasts(Holder.Actor, Copied), 2);
	TestTrue(TEXT("and the creature between them is struck"), Foe.Lost() > 0.0f);
	TestTrue(TEXT("**BOTH IMPS STAND**"), Stands(First) && Stands(Next));

	Own->SwingOnce();
	TestEqual(TEXT("CONTROL: the Necromancer's own use detonates both"), Own->MinionsDetonated, 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTreeEditRemainsWeaponSkillTest,
	"Cataclysm.NecromancerTreeEdit.AWeaponSkillThatLandsOnRemainsDetonatesThemAndTheBasicAttackDoesNot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * MANTLE OF BONE (Necromancer_basic_os_a0) and FESTERING (Necromancer_basic_os_c0): "Your weapon skills that land on
 * remains detonate them, dealing 0.25% per point of the dead creature's maximum health to enemies within 3 metres. Your
 * basic attack does not." Festering's two rows at its 8 points, 2% of a creature of 100,000 health. The same swing lands on
 * the remains from the basic attack's slot, and they stay; then from the Heavy slot, and they go off: a creature 2.9 metres
 * from them, outside the swing, loses what a hit of 2,000 takes from it. CONTROL: with no row they stay.
 */
bool FCataclysmTreeEditRemainsWeaponSkillTest::RunTest(const FString&)
{
	using namespace CataclysmNecromancerTreeEditTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FNecromancer Holder(World, FVector::ZeroVector);
	const FFoe Fallen(World, FVector(60 * M, 0, 0));
	const FFoe Near(World, FVector(0.5f * M, -2.5f * M, 0));
	const TWeakObjectPtr<ACataclysmRemainsMarker> Left = LeaveRemains(Holder, Fallen, /*Rung=*/0, /*XMetres=*/2.0f);
	const auto Swing = [&Holder](ECataclysmAbilitySlot From)
	{
		UCataclysmStrikeSkill* Strike =
			Grant<UCataclysmStrikeSkill>(Holder, From, TEXT("Radius=4; Angle=90"), TEXT("A plain swing"));
		if (Strike)
		{
			Strike->SwingOnce();
		}
		return Strike != nullptr;
	};
	if (!TestTrue(TEXT("set-up: remains 2 metres ahead"), Left.IsValid()))
	{
		return false;
	}

	TestTrue(TEXT("CONTROL: with no row a weapon skill leaves them"), Swing(ECataclysmAbilitySlot::Special) && Left.IsValid());
	Holder.Hold({{UCataclysmRemains::DetonateStat, Flat(1.0f)}, {UCataclysmRemains::DetonationPercentStat, Flat(2.0f)}});
	TestTrue(TEXT("**THE BASIC ATTACK LEAVES THEM**"), Swing(ECataclysmAbilitySlot::BasicAttack) && Left.IsValid());
	TestEqual(TEXT("and the creature near them has lost nothing"), Near.Lost(), 0.0f, 0.01f);
	TestTrue(TEXT("**a Heavy skill detonates them**"), Swing(ECataclysmAbilitySlot::Heavy) && !Left.IsValid());
	const float ToTheBlast = Near.Lost();
	HitBy(Fallen, Near.Actor, 2000.0f);
	TestEqual(TEXT("**for 2% of the dead creature's 100,000**"), ToTheBlast, Near.Lost() - ToTheBlast,
			  ToTheBlast * 0.001f + 0.01f);
	return true;
}

// ==========================================================================
// The real rows
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTreeEditRealRowsTest,
	"Cataclysm.NecromancerTreeEdit.TheTableTheGameLoadsHoldsTheEditsRows",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * THE REAL ROWS, in the table the game loads. Each node and capstone option the edit rewrote holds the rows below and no
 * other: how many it holds, and of each the stat (or, for Marrow Feast, the action), the kind, the value, the tag it
 * requires, the condition with its figure and reach, and the scale with its step.
 */
bool FCataclysmTreeEditRealRowsTest::RunTest(const FString&)
{
	const UDataTable* Effects = UCataclysmPassiveTree::LoadEffectTable();
	if (!TestNotNull(TEXT("set-up: the passive effects table"), Effects))
	{
		return false;
	}
	struct FWanted
	{
		const TCHAR* Node;
		int32 Option;
		const TCHAR* StatOrAction;
		const TCHAR* Kind;
		float Value;
		const TCHAR* Tags = TEXT("");
		const TCHAR* Condition = TEXT("");
		float ConditionValue = 0.0f;
		float Reach = -1.0f;
		const TCHAR* Scale = TEXT("");
		float Step = 0.0f;
	};
	const TCHAR* None = TEXT("");
	const TCHAR* Flat = TEXT("flat");
	const TCHAR* Five = TEXT("minions_in_reach_at_least");
	const TCHAR* Near = TEXT("minion_death_in_reach_within_seconds");
	const FWanted Wanted[] = {
		{TEXT("Necromancer_basic_spine_000"), 0, TEXT("fervour_on_enemy_death_nearby"), Flat, 1.0f},
		{TEXT("Necromancer_basic_spine_000"), 0, TEXT("fervour_on_far_enemy_death_to_a_minion"), Flat, 1.0f},
		{TEXT("Necromancer_keystone_lg_kC"), 0, TEXT("another_minion_dies_for_a_permanent_one_restoring_percent"), Flat, 30.0f},
		{TEXT("Necromancer_basic_lg_d0"), 0, TEXT("abomination_kill_percent_less"), Flat, 2.0f},
		{TEXT("Necromancer_basic_lg_d0"), 0, TEXT("minion_health"), TEXT("increased"), 2.0f, TEXT("Minion.Permanent")},
		{TEXT("Necromancer_basic_lg_d0"), 0, TEXT("minion_health"), TEXT("increased"), 2.0f, TEXT("Minion.Abomination")},
		{TEXT("Necromancer_keystone_os_kB"), 0, TEXT("minion_on_remains_takes_rarity"), Flat, 1.0f},
		{TEXT("Necromancer_basic_os_c0"), 0, TEXT("remains_detonation_increased_per_ailment"), Flat, 2.0f},
		{TEXT("Necromancer_basic_os_c0"), 0, TEXT("weapon_skills_detonate_remains"), Flat, 1.0f},
		{TEXT("Necromancer_basic_os_c0"), 0, TEXT("remains_detonation_percent_of_maximum_health"), Flat, 0.25f},
		{TEXT("Necromancer_keystone_gr_kA"), 0, TEXT("minion_takes_hits_above_health_percent"), Flat, 10.0f},
		{TEXT("Necromancer_keystone_gr_kB"), 0, TEXT("health"), None, 1.0f},
		{TEXT("Necromancer_keystone_gr_kC"), 0, TEXT("immune_to_crowd_control"), Flat, 1.0f, None, Five, 5.0f, 6.0f},
		{TEXT("Necromancer_keystone_gr_kC"), 0, TEXT("immune_to_slow"), Flat, 1.0f, None, Five, 5.0f, 6.0f},
		{TEXT("Necromancer_basic_gr_a0"), 0, TEXT("damage_reduction"), Flat, 1.0f, None, Five, 5.0f, 6.0f},
		{TEXT("Necromancer_basic_gr_b1"), 0, TEXT("damage_reduction"), Flat, 2.0f, None, Near, 3.0f, 6.0f},
		{TEXT("Necromancer_basic_gr_c0"), 0, TEXT("crowd_control_resistance"), Flat, 2.0f},
		{TEXT("Necromancer_basic_gr_c0"), 0, TEXT("crowd_control_resistance"), Flat, 2.0f, None, Five, 5.0f, 6.0f},
		{TEXT("Necromancer_basic_gr_b2"), 0, TEXT("health_regen"), Flat, 0.01f, None, TEXT("seconds_after_minion_death"), 3.0f,
		 -1.0f, TEXT("max_health"), 4.0f},
		{TEXT("Necromancer_capstone_25"), 3, TEXT("minions_strike_what_you_hit_percent"), Flat, 25.0f},
		{TEXT("Necromancer_capstone_50"), 3, TEXT("area_of_effect"), TEXT("increased"), 2.0f, None, None, 0.0f, -1.0f,
		 TEXT("minions_held"), 1.0f},
		{TEXT("Necromancer_capstone_50"), 3, TEXT("skill_starts_from_a_minion_within_metres"), Flat, 15.0f, TEXT("Slot.Heavy")},
		{TEXT("Necromancer_capstone_100"), 3, TEXT("minion_hits_divided_among_minions"), Flat, 1.0f},
	};

	const auto AsLine = [](const FString& StatOrAction, const FString& Kind, float Value, const FString& RowTags,
						   const FString& Condition, float ConditionValue, float Reach, const FString& Scale, float Step)
	{
		return FString::Printf(TEXT("%s | %s | %g | %s | %s %g within %g | %s %g"), *StatOrAction, *Kind, Value, *RowTags,
							   *Condition, ConditionValue, Reach, *Scale, Step);
	};
	TMap<FString, TArray<FString>> Expected;
	for (const FWanted& Each : Wanted)
	{
		Expected.FindOrAdd(FString::Printf(TEXT("%s option %d"), Each.Node, Each.Option))
			.Add(AsLine(Each.StatOrAction, Each.Kind, Each.Value, Each.Tags, Each.Condition, Each.ConditionValue, Each.Reach,
						Each.Scale, Each.Step));
	}
	for (TPair<FString, TArray<FString>>& Each : Expected)
	{
		FString Node;
		FString Option;
		Each.Key.Split(TEXT(" option "), &Node, &Option);
		TArray<FString> Held;
		for (const FCataclysmPassiveEffectRow* Effect : UCataclysmPassiveTree::EffectsFor(Effects, FName(*Node)))
		{
			if (Effect->Option == FCString::Atoi(*Option))
			{
				Held.Add(AsLine(Effect->Stat.IsEmpty() ? Effect->Action : Effect->Stat, Effect->ValueKind,
								Effect->ValuePerPoint, Effect->RequiredTags, Effect->Condition, Effect->ConditionValue,
								Effect->ReachMetres, Effect->Scale, Effect->ScaleStep));
			}
		}
		Held.Sort();
		Each.Value.Sort();
		TestEqual(*Each.Key, FString::Join(Held, TEXT("\n")), FString::Join(Each.Value, TEXT("\n")));
	}
	TestEqual(TEXT("15 nodes and options"), Expected.Num(), 15);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
