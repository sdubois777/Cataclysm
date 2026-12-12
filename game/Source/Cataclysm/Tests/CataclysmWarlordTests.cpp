// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimSequence.h"
#include "AnimationRuntime.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmGatekeeperCharacter.h"
#include "Character/CataclysmPsykerCharacter.h"
#include "Character/CataclysmWarlordCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkeletalMeshSocket.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Interface/CataclysmBossBar.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * Tests for the Warlord, the War Cataclysm's boss, slice L1a of his first life (`docs/Proposal_War_Cataclysm_Boss.md`,
 * rows 1, 3 and 4): his body and helm, the sword chain, Guard and Deflect. The parts that read the ParagonGreystone pack
 * report a skipped half where the pack is absent, which is every worktree.
 */
namespace CataclysmWarlordTest
{
	using Warlord_t = ACataclysmWarlordCharacter;

	static void TearDown(UWorld* World)
	{
		if (World)
		{
			World->DestroyWorld(/*bInformEngineOfWorld=*/false);
		}
	}

	/** A creature on `Side`, spawned far off and moved, so two capsules never start inside each other. */
	template <typename T = ACataclysmEnemyCharacter>
	static T* SpawnOn(UWorld* World, ECataclysmTeam Side, const FVector& Where, float Health)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		T* Actor = World->SpawnActor<T>(T::StaticClass(), FVector(30000.0f, 30000.0f, 0.0f), FRotator::ZeroRotator,
										Params);
		if (!Actor)
		{
			return nullptr;
		}
		Actor->SetGenericTeamId(UCataclysmTeams::IdFor(Side));
		Actor->SetHealth(Health);
		Actor->SetActorLocation(Where);
		return Actor;
	}

	static float HealthOf(const AActor* Actor)
	{
		const UAbilitySystemComponent* AbilitySystem = UCataclysmTargeting::AbilitySystemOf(Actor);
		return AbilitySystem ? AbilitySystem->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute())
							 : -1.0f;
	}

	static float MaxHealthOf(const AActor* Actor)
	{
		const UAbilitySystemComponent* AbilitySystem = UCataclysmTargeting::AbilitySystemOf(Actor);
		return AbilitySystem ? AbilitySystem->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute())
							 : -1.0f;
	}

	static void WoundTo(ACataclysmEnemyCharacter* Creature, float Health)
	{
		if (UAbilitySystemComponent* AbilitySystem = UCataclysmTargeting::AbilitySystemOf(Creature))
		{
			AbilitySystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), Health);
		}
		Creature->HealthChanged();
	}

	/** What one plain blow of `Damage` takes from `Target`: no critical strike, no evasion. */
	static float WhatABlowTakes(AActor* Attacker, AActor* Target, float Damage)
	{
		FCataclysmHitDelivery Delivery;
		Delivery.bCannotCriticallyStrike = true;
		Delivery.bCannotBeEvaded = true;
		const float Before = HealthOf(Target);
		UCataclysmSkillEffects::ApplyDirectDamage(Attacker, Target, Damage, Delivery);
		return Before - HealthOf(Target);
	}

	/**
	 * A shooter whose shots can hurt him, and a Warlord who cannot evade them. A projectile's hit is a share of its
	 * firer's attack damage, and a creature spawned with no row has none, so without this every shot does nothing and
	 * "it did him no damage" cannot fail. Evasion at nought because a plain projectile can be evaded.
	 */
	static void ArmTheShooter(ACataclysmEnemyCharacter* Shooter, Warlord_t* Boss)
	{
		Shooter->GetAbilitySystemComponent()->SetNumericAttributeBase(
			UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
		Boss->GetAbilitySystemComponent()->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(),
																	0.0f);
	}

	/** The world's clock moved on by `Seconds`, and the Warlord ticked once at the new time. */
	static void Advance(UWorld* World, Warlord_t* Boss, float Seconds)
	{
		World->TimeSeconds += Seconds;
		Boss->Tick(Seconds);
	}

	/** Ticks until the swing under way has struck, a thinking interval at a time, at most `Steps` times. */
	static void UntilTheSwingStrikes(UWorld* World, Warlord_t* Boss, int32 Steps = 40)
	{
		const int32 Before = Boss->SwingsStruck();
		for (int32 Step = 0; Step < Steps && Boss->SwingsStruck() == Before; ++Step)
		{
			Advance(World, Boss, 0.05f);
		}
	}

	/** Steps a shot until it stops, at sixty steps a second, at most five seconds. */
	static void FlyUntilItStops(ACataclysmProjectile* Shot)
	{
		for (int32 Step = 0; Step < 300 && IsValid(Shot) && Shot->Step(1.0f / 60.0f); ++Step)
		{
		}
	}

	/** A plain player shot from `From` to `To`, at 20 m/s, 40 cm across, that does not pierce. */
	static ACataclysmProjectile* PlayerShot(AActor* Shooter, const FVector& From, const FVector& To)
	{
		return ACataclysmProjectile::Fire(Shooter, From, To, ACataclysmProjectile::DefaultBodyRadiusCm, 2000.0f,
										  /*InPierce=*/0, /*bInReturns=*/false, 100.0f,
										  UCataclysmSkillShapes::TagsFromCell(TEXT("Type.Projectile, Type.Ranged")),
										  /*bInBurns=*/false);
	}

	/** A world with the Warlord at the origin, facing +X, and a player-side creature 2 m in front of him. */
	struct FWarlordScene
	{
		UWorld* World = nullptr;
		Warlord_t* Boss = nullptr;
		ACataclysmEnemyCharacter* InFront = nullptr;

		bool Make(FAutomationTestBase& Test)
		{
			World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
			if (!World)
			{
				Test.AddError(TEXT("could not make a world"));
				return false;
			}
			CataclysmTestWorld::SilenceCriticalStrikes();
			Boss = SpawnOn<Warlord_t>(World, ECataclysmTeam::Monsters, FVector::ZeroVector, 100000.0f);
			InFront = SpawnOn(World, ECataclysmTeam::Players, FVector(200.0f, 0.0f, 0.0f), 100000.0f);
			if (!Boss || !InFront)
			{
				Test.AddError(TEXT("could not spawn the Warlord and the one he fights"));
				return false;
			}
			Boss->SetAttackDamage(100.0f);
			Boss->SetActorRotation(FRotator::ZeroRotator);
			return true;
		}
	};
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordIsWarsArenaBoss,
	"Cataclysm.Warlord.WarsArenaBossIsTheWarlordWearingGreystoneInTheWhiteTigerSkin",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordIsWarsArenaBoss::RunTest(const FString&)
{
	using namespace CataclysmWarlordTest;
	TestEqual(TEXT("**War's arena places the Warlord**"),
			  ACataclysmDungeonGameMode::CataclysmBossClassFor(ECataclysmType::War).Get(), Warlord_t::StaticClass());
	TestFalse(TEXT("CONTROL: Death's places the Gatekeeper of the graveyard, not him"),
			  ACataclysmDungeonGameMode::CataclysmBossClassFor(ECataclysmType::Death).Get() == Warlord_t::StaticClass());
	TestEqual(TEXT("CONTROL: and a boss floor nobody sent keeps the plain Gatekeeper"),
			  ACataclysmDungeonGameMode::CataclysmBossClassFor(ECataclysmType::None).Get(),
			  ACataclysmGatekeeperCharacter::StaticClass());

	FWarlordScene Scene;
	if (!Scene.Make(*this))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Scene.World); };
	Warlord_t* Boss = Scene.Boss;
	TestEqual(TEXT("**he is called the Warlord**"), Boss->NameInsteadOfItsRow(), FString(TEXT("The Warlord")));
	TestEqual(TEXT("**on the Gatekeeper's stat row**"), Boss->ArchetypeRow, FName(TEXT("Gatekeeper")));

	const USkeletalMesh* Body = Boss->GetMesh() ? Boss->GetMesh()->GetSkeletalMeshAsset() : nullptr;
	if (!Body)
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the ParagonGreystone pack is absent, so the body he wears is not "
														  "checked"));
		return true;
	}
	TestEqual(TEXT("**he wears Greystone in the White Tiger skin**"), Body->GetPathName(),
			  FString(Warlord_t::WarlordMeshPath));
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordHisBodyIsMeasured,
	"Cataclysm.Warlord.HisCapsuleIsHisMeasuredHeightAndHisPhasesComeAt66And33",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordHisBodyIsMeasured::RunTest(const FString&)
{
	using namespace CataclysmWarlordTest;
	FWarlordScene Scene;
	if (!Scene.Make(*this))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Scene.World); };
	Warlord_t* Boss = Scene.Boss;
	TestEqual(TEXT("**his capsule is half his measured 205.5 cm**"), Boss->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight(),
			  102.8f, 0.01f);
	TestEqual(TEXT("**and 60 cm across the radius**"), Boss->GetCapsuleComponent()->GetUnscaledCapsuleRadius(), 60.0f, 0.01f);
	TestTrue(TEXT("**his phases come at 66% and 33%**"), Boss->PhaseHealthFractions == TArray<float>({0.66f, 0.33f}));
	TestEqual(TEXT("**his reach is the chain's 3 m**"), Boss->AttackReachCm(), 300.0f);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordHisHelm,
	"Cataclysm.Warlord.HisHelmSitsOnHisHeadWithin10CmOfHisEyes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordHisHelm::RunTest(const FString&)
{
	using namespace CataclysmWarlordTest;
	FWarlordScene Scene;
	if (!Scene.Make(*this))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Scene.World); };
	Warlord_t* Boss = Scene.Boss;
	UStaticMeshComponent* Helm = Boss->Helm();
	if (!TestNotNull(TEXT("set-up: he has a helm"), Helm))
	{
		return false;
	}
	TestEqual(TEXT("**the helm hangs on his body**"), Helm->GetAttachParent(), static_cast<USceneComponent*>(Boss->GetMesh()));
	TestEqual(TEXT("**on the bone `head`**"), Helm->GetAttachSocketName(), FName(TEXT("head")));
	TestTrue(TEXT("**with no offset**"), Helm->GetRelativeLocation().IsNearlyZero(0.001));
	TestEqual(TEXT("**and touches nothing**"), static_cast<int32>(Helm->GetCollisionEnabled()),
			  static_cast<int32>(ECollisionEnabled::NoCollision));

	const USkeletalMesh* Body = Boss->GetMesh()->GetSkeletalMeshAsset();
	if (!Body || !Helm->GetStaticMesh())
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the ParagonGreystone pack is absent, so where the helm sits is not "
														  "measured"));
		return true;
	}
	// IN THE REFERENCE POSE, IN THE BODY'S OWN SPACE: the helm's box centre, carried by its relative turn and the head
	// bone, against the eyes' socket, carried by its own bone.
	const FReferenceSkeleton& Skeleton = Body->GetRefSkeleton();
	TArray<FTransform> ComponentSpace;
	FAnimationRuntime::FillUpComponentSpaceTransforms(Skeleton, Skeleton.GetRefBonePose(), ComponentSpace);
	const int32 Head = Skeleton.FindBoneIndex(Warlord_t::HelmBone);
	const USkeletalMeshSocket* Eyes = Body->FindSocket(Warlord_t::EyesSocket);
	if (!TestTrue(TEXT("set-up: the body has the bone `head`"), ComponentSpace.IsValidIndex(Head))
		|| !TestNotNull(TEXT("set-up: and the socket `Eyes_Position`"), Eyes))
	{
		return false;
	}
	const int32 EyesBone = Skeleton.FindBoneIndex(Eyes->BoneName);
	if (!TestTrue(TEXT("set-up: the eyes' bone is in the body"), ComponentSpace.IsValidIndex(EyesBone)))
	{
		return false;
	}
	const FVector HelmCentre = (Helm->GetRelativeTransform() * ComponentSpace[Head])
		.TransformPosition(Helm->GetStaticMesh()->GetBounds().Origin);
	const FVector EyesAt = (Eyes->GetSocketLocalTransform() * ComponentSpace[EyesBone]).GetLocation();
	const float Apart = static_cast<float>(FVector::Dist(HelmCentre, EyesAt));
	AddInfo(FString::Printf(TEXT("HELM: box centre (%.1f, %.1f, %.1f), eyes (%.1f, %.1f, %.1f), %.1f cm apart"),
							HelmCentre.X, HelmCentre.Y, HelmCentre.Z, EyesAt.X, EyesAt.Y, EyesAt.Z, Apart));
	TestTrue(FString::Printf(TEXT("**the helm's centre is within 10 cm of his eyes: %.1f cm**"), Apart), Apart <= 10.0f);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordHisAbilities,
	"Cataclysm.Warlord.HisSwordChainIsHisBasicAttackIn3MAndDeflectWaitsBeyond8MEvery12S",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordHisAbilities::RunTest(const FString&)
{
	using namespace CataclysmWarlordTest;
	const TArray<FCataclysmEnemyAbility> Kit = GetDefault<Warlord_t>()->EnemyAbilities();
	if (!TestEqual(TEXT("set-up: he has two abilities in L1a"), Kit.Num(), 2))
	{
		return false;
	}
	const FCataclysmEnemyAbility& Chain = Kit[Warlord_t::SwordChainAbility];
	TestEqual(TEXT("the chain is the Sword Chain"), Chain.Name, FName(TEXT("Sword Chain")));
	TestTrue(TEXT("**the chain is his basic attack**"), Chain.bIsBasicAttack);
	TestEqual(TEXT("**within 3 m**"), Chain.MaxRangeCm, 300.0f);
	TestEqual(TEXT("**drawn as its first swing's 120 degree cone**"), Chain.ConeAngleDegrees, 120.0f);
	TestEqual(TEXT("3 m out"), Chain.MarkerRadiusCm, 300.0f);
	TestEqual(TEXT("**warned the cone rule's 1.257 s**"), Chain.WindUpSeconds, 0.4f + 3.0f / 3.5f, 0.0001f);
	TestEqual(TEXT("it is last in his order, as a basic attack is"), Warlord_t::SwordChainAbility, Kit.Num() - 1);

	const FCataclysmEnemyAbility& Deflect = Kit[Warlord_t::DeflectAbility];
	TestEqual(TEXT("the first is Deflect"), Deflect.Name, FName(TEXT("Deflect")));
	TestEqual(TEXT("**Deflect waits for the player beyond 8 m**"), Deflect.MinRangeCm, 800.0f);
	TestEqual(TEXT("**every 12 s**"), Deflect.CooldownSeconds, 12.0f);
	TestEqual(TEXT("**with no wind-up: it is a stance**"), Deflect.WindUpSeconds, 0.0f);
	TestTrue(TEXT("**and draws nothing on the ground**"), Deflect.bDrawsNoMarker);
	TestFalse(TEXT("and is not his basic attack"), Deflect.bIsBasicAttack);
	TestFalse(TEXT("**he calls nothing**"), Kit.ContainsByPredicate([](const FCataclysmEnemyAbility& One)
	{
		return One.Shape == ECataclysmSkillShape::Summon;
	}));
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordEachSwingsFigures,
	"Cataclysm.Warlord.EachSwingWarnsTheWholeConeRuleAtItsOwnAngleAndStartsItsClipAtItsStrike",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordEachSwingsFigures::RunTest(const FString&)
{
	using namespace CataclysmWarlordTest;
	TestEqual(TEXT("**three swings**"), Warlord_t::SwordChainSwings, 3);
	TestEqual(TEXT("**the first at 120 degrees**"), Warlord_t::SwingAngleDegrees(0), 120.0f);
	TestEqual(TEXT("**the second at 120 degrees**"), Warlord_t::SwingAngleDegrees(1), 120.0f);
	TestEqual(TEXT("**the third at 180 degrees**"), Warlord_t::SwingAngleDegrees(2), 180.0f);
	TestEqual(TEXT("**each 150% of a hit**"), Warlord_t::SwordChainDamagePercent, 150.0f);
	TestEqual(TEXT("**each warned 1.257 s, Mind Lash's at the same 3 m**"), Warlord_t::SwingWindUpSeconds,
			  ACataclysmPsykerCharacter::MindLashWindUpSeconds, 0.0001f);
	const TCHAR* Clips[] = {TEXT("Attack_A_Med"), TEXT("Attack_B_Med"), TEXT("Attack_C_Med")};
	const float Strikes[] = {0.275f, 0.242f, 0.284f};
	for (int32 Swing = 0; Swing < Warlord_t::SwordChainSwings; ++Swing)
	{
		TestEqual(FString::Printf(TEXT("**swing %d plays %s**"), Swing + 1, Clips[Swing]),
				  FString(Warlord_t::SwingClipName(Swing)), FString(Clips[Swing]));
		TestEqual(FString::Printf(TEXT("**and starts it %.3f s before it lands**"), Strikes[Swing]),
				  Warlord_t::SwingClipDelaySeconds(Swing), Warlord_t::SwingWindUpSeconds - Strikes[Swing], 0.0001f);
	}
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordTheChainStrikesInOrder,
	"Cataclysm.Warlord.HisThreeSwingsStrikeInOrderEachInItsOwnCone",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordTheChainStrikesInOrder::RunTest(const FString&)
{
	using namespace CataclysmWarlordTest;
	FWarlordScene Scene;
	if (!Scene.Make(*this))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Scene.World); };
	Warlord_t* Boss = Scene.Boss;
	// 80 DEGREES OFF HIS LINE, 2.5 m OUT: outside a 120 degree cone, inside a 180 degree one. And one behind him.
	const FVector Off = FVector(FMath::Cos(FMath::DegreesToRadians(80.0f)), FMath::Sin(FMath::DegreesToRadians(80.0f)), 0.0f);
	ACataclysmEnemyCharacter* Aside = SpawnOn(Scene.World, ECataclysmTeam::Players, Off * 250.0f, 100000.0f);
	ACataclysmEnemyCharacter* Behind = SpawnOn(Scene.World, ECataclysmTeam::Players, FVector(-200.0f, 0.0f, 0.0f), 100000.0f);
	if (!Aside || !Behind)
	{
		AddError(TEXT("could not spawn the two beside and behind him"));
		return false;
	}

	float InFront = HealthOf(Scene.InFront);
	Boss->UseEnemyAbility(Warlord_t::SwordChainAbility, Scene.InFront, Scene.InFront->GetActorLocation());
	TestEqual(TEXT("**the first swing struck**"), Boss->SwingsStruck(), 1);
	TestEqual(TEXT("**in a 120 degree cone**"), Boss->LastSwingAngle(), 120.0f);
	TestTrue(TEXT("**the one in front was struck**"), HealthOf(Scene.InFront) < InFront);
	TestEqual(TEXT("**the one 80 degrees aside was not**"), HealthOf(Aside), 100000.0f);
	TestEqual(TEXT("**nor the one behind**"), HealthOf(Behind), 100000.0f);

	InFront = HealthOf(Scene.InFront);
	UntilTheSwingStrikes(Scene.World, Boss);
	TestEqual(TEXT("**the second swing struck**"), Boss->SwingsStruck(), 2);
	TestEqual(TEXT("**in a 120 degree cone**"), Boss->LastSwingAngle(), 120.0f);
	TestTrue(TEXT("**the one in front again**"), HealthOf(Scene.InFront) < InFront);
	TestEqual(TEXT("**and still not the one aside**"), HealthOf(Aside), 100000.0f);

	InFront = HealthOf(Scene.InFront);
	UntilTheSwingStrikes(Scene.World, Boss);
	TestEqual(TEXT("**the third swing struck**"), Boss->SwingsStruck(), 3);
	TestEqual(TEXT("**in a 180 degree cone**"), Boss->LastSwingAngle(), 180.0f);
	TestTrue(TEXT("**the one in front a third time**"), HealthOf(Scene.InFront) < InFront);
	TestTrue(TEXT("**and now the one 80 degrees aside**"), HealthOf(Aside) < 100000.0f);
	TestEqual(TEXT("**but never the one behind**"), HealthOf(Behind), 100000.0f);
	TestFalse(TEXT("**and the chain is over**"), Boss->IsChaining());

	// AND NO FOURTH.
	const float AfterThree = HealthOf(Scene.InFront);
	for (int32 Step = 0; Step < 40; ++Step)
	{
		Advance(Scene.World, Boss, 0.05f);
	}
	TestEqual(TEXT("**two seconds later nothing more has struck**"), HealthOf(Scene.InFront), AfterThree);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordTheNextConeAsTheLastLands,
	"Cataclysm.Warlord.TheNextConeIsDrawnAsTheLastSwingLandsAndWarnsItsWholeLength",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordTheNextConeAsTheLastLands::RunTest(const FString&)
{
	using namespace CataclysmWarlordTest;
	FWarlordScene Scene;
	if (!Scene.Make(*this))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Scene.World); };
	Warlord_t* Boss = Scene.Boss;
	Boss->UseEnemyAbility(Warlord_t::SwordChainAbility, Scene.InFront, Scene.InFront->GetActorLocation());
	TestEqual(TEXT("**the second swing is under way as the first lands**"), Boss->SwingUnderWay(), 1);
	TestTrue(TEXT("**and its cone is drawn at once**"), IsValid(Boss->SwingCone()));

	// THE WHOLE WARNING: a frame short of it, the second has not struck; a frame past, it has.
	const float Began = static_cast<float>(Scene.World->GetTimeSeconds());
	Advance(Scene.World, Boss, Warlord_t::SwingWindUpSeconds - 0.02f);
	TestEqual(TEXT("**0.02 s before its warning ends, the second has not struck**"), Boss->SwingsStruck(), 1);
	TestTrue(TEXT("and its cone still shows"), IsValid(Boss->SwingCone()));
	Advance(Scene.World, Boss, 0.04f);
	TestEqual(TEXT("**0.02 s after, it has**"), Boss->SwingsStruck(), 2);
	TestEqual(TEXT("**and the third is under way**"), Boss->SwingUnderWay(), 2);
	TestTrue(TEXT("**its cone drawn as the second landed**"), IsValid(Boss->SwingCone()));
	AddInfo(FString::Printf(TEXT("CONES: the second struck %.3f s after the first"),
							static_cast<float>(Scene.World->GetTimeSeconds()) - Began));

	UntilTheSwingStrikes(Scene.World, Boss);
	TestFalse(TEXT("**after the third no cone stands**"), IsValid(Boss->SwingCone()));
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordTheChainHoldsTheBrain,
	"Cataclysm.Warlord.TheChainHoldsHisBrainFromTheFirstLandingUntilTheThird",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordTheChainHoldsTheBrain::RunTest(const FString&)
{
	using namespace CataclysmWarlordTest;
	FWarlordScene Scene;
	if (!Scene.Make(*this))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Scene.World); };
	Warlord_t* Boss = Scene.Boss;
	ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(Boss->GetController());
	if (!TestNotNull(TEXT("set-up: he has a brain"), Brain))
	{
		return false;
	}
	TestFalse(TEXT("CONTROL: before the chain his brain is free"), Boss->IsChannellingItsOwnAttack());
	Brain->WindingUpAbility = Warlord_t::SwordChainAbility;
	Boss->BeginEnemyAbilityWindUp(Warlord_t::SwordChainAbility, Scene.InFront);
	TestFalse(TEXT("**the first swing's wind-up does not hold it: the brain is winding that one up**"),
			  Boss->IsChannellingItsOwnAttack());
	Brain->WindingUpAbility = INDEX_NONE;
	Boss->UseEnemyAbility(Warlord_t::SwordChainAbility, Scene.InFront, Scene.InFront->GetActorLocation());
	TestTrue(TEXT("**from the first landing it is held**"), Boss->IsChannellingItsOwnAttack());
	Brain->Think();
	TestEqual(TEXT("**and its brain starts nothing, with the player in reach**"), Brain->WindingUpAbility,
			  static_cast<int32>(INDEX_NONE));
	UntilTheSwingStrikes(Scene.World, Boss);
	TestTrue(TEXT("**still held after the second**"), Boss->IsChannellingItsOwnAttack());
	UntilTheSwingStrikes(Scene.World, Boss);
	TestFalse(TEXT("**and free after the third**"), Boss->IsChannellingItsOwnAttack());
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordADroppedFirstSwing,
	"Cataclysm.Warlord.AFirstSwingHisBrainDropsLeavesNoChain",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordADroppedFirstSwing::RunTest(const FString&)
{
	using namespace CataclysmWarlordTest;
	FWarlordScene Scene;
	if (!Scene.Make(*this))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Scene.World); };
	Warlord_t* Boss = Scene.Boss;
	ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(Boss->GetController());
	if (!TestNotNull(TEXT("set-up: he has a brain"), Brain))
	{
		return false;
	}
	// LANDING A WHOLE WARNING FROM NOW, as the brain's own wind-up does: left at nought, the character's per-frame
	// landing check lands it on the first tick and the swing is no longer the brain's to drop.
	Brain->WindingUpAbility = Warlord_t::SwordChainAbility;
	Brain->WindUpLandsAt = static_cast<float>(Scene.World->GetTimeSeconds()) + Warlord_t::SwingWindUpSeconds;
	Boss->BeginEnemyAbilityWindUp(Warlord_t::SwordChainAbility, Scene.InFront);
	Advance(Scene.World, Boss, 0.05f);
	TestTrue(TEXT("CONTROL: while the brain winds it up, the first swing stands"), Boss->IsChaining());
	TestEqual(TEXT("CONTROL: and has not landed"), Boss->SwingsStruck(), 0);
	Brain->WindingUpAbility = INDEX_NONE;
	Advance(Scene.World, Boss, 0.05f);
	TestFalse(TEXT("**once the brain has dropped it, no chain is left**"), Boss->IsChaining());
	TestFalse(TEXT("**and nothing holds the brain**"), Boss->IsChannellingItsOwnAttack());
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordTheInterval,
	"Cataclysm.Warlord.HisNextAttackWaits1Point5SFromTheChainsLastSwing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordTheInterval::RunTest(const FString&)
{
	using namespace CataclysmWarlordTest;
	FWarlordScene Scene;
	if (!Scene.Make(*this))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Scene.World); };
	Warlord_t* Boss = Scene.Boss;
	TestEqual(TEXT("**before any attack, 1.5 s**"), Boss->DesignedSecondsBetweenAttacks(), 1.5f, 0.0001f);
	Boss->LastAttackUsed = Warlord_t::SwordChainAbility;
	TestEqual(TEXT("**after a chain, 1.5 s after its third swing: the brain counts from the first**"),
			  Boss->DesignedSecondsBetweenAttacks(), 1.5f + 2.0f * Warlord_t::SwingWindUpSeconds, 0.0001f);
	Boss->LastAttackUsed = Warlord_t::DeflectAbility;
	TestEqual(TEXT("**after a Deflect, 1.5 s**"), Boss->DesignedSecondsBetweenAttacks(), 1.5f, 0.0001f);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordEachClipStartsAtItsStrike,
	"Cataclysm.Warlord.EachSwingsClipStartsItsStrikeTimeBeforeTheSwingLands",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordEachClipStartsAtItsStrike::RunTest(const FString&)
{
	using namespace CataclysmWarlordTest;
	FWarlordScene Scene;
	if (!Scene.Make(*this))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Scene.World); };
	Warlord_t* Boss = Scene.Boss;
	if (!Boss->GetMesh()->GetSkeletalMeshAsset())
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the ParagonGreystone pack is absent, so no swing's clip plays"));
		return true;
	}
	// THE SECOND AND THIRD SWINGS, WHICH HE TIMES HIMSELF: each clip starts at its delay, at rate 1.
	Boss->UseEnemyAbility(Warlord_t::SwordChainAbility, Scene.InFront, Scene.InFront->GetActorLocation());
	FString Seen;
	for (int32 Swing = 1; Swing < Warlord_t::SwordChainSwings; ++Swing)
	{
		const float Began = static_cast<float>(Scene.World->GetTimeSeconds());
		const int32 ClipsBefore = Boss->StartedClips.Num();
		for (int32 Step = 0; Step < 200 && Boss->StartedClips.Num() == ClipsBefore; ++Step)
		{
			Advance(Scene.World, Boss, 0.01f);
		}
		if (!TestTrue(FString::Printf(TEXT("set-up: swing %d's clip started"), Swing + 1),
					  Boss->StartedClips.Num() > ClipsBefore))
		{
			return false;
		}
		const auto& Started = Boss->StartedClips.Last();
		const float After = Started.AtSeconds - Began;
		const UAnimSequence* Clip = Started.Animation.Get();
		Seen += FString::Printf(TEXT("%s swing %d: %s at %.3f s"), Seen.IsEmpty() ? TEXT("") : TEXT(";"), Swing + 1,
								Clip ? *Clip->GetName() : TEXT("none"), After);
		TestEqual(FString::Printf(TEXT("**swing %d plays its own clip**"), Swing + 1),
				  Clip ? Clip->GetName() : FString(), FString(Warlord_t::SwingClipName(Swing)));
		TestEqual(FString::Printf(TEXT("**at rate 1**")), Started.Rate, 1.0f, 0.0001f);
		TestEqual(FString::Printf(TEXT("**starting its strike time before the swing lands**")), After,
				  Warlord_t::SwingClipDelaySeconds(Swing), 0.011f);
		UntilTheSwingStrikes(Scene.World, Boss);
	}
	AddInfo(FString::Printf(TEXT("CLIPS:%s"), *Seen));
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordGuardShares,
	"Cataclysm.Warlord.GuardLetsThrough40And60And80AndAllOfABlow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordGuardShares::RunTest(const FString&)
{
	using namespace CataclysmWarlordTest;
	FWarlordScene Scene;
	if (!Scene.Make(*this))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Scene.World); };
	Warlord_t* Boss = Scene.Boss;
	TestEqual(TEXT("**he starts with 3 Guard**"), Boss->GuardHeld(), 3);
	const float Shares[] = {1.0f, 0.8f, 0.6f, 0.4f};
	for (int32 Stacks = 0; Stacks <= Warlord_t::MostGuard; ++Stacks)
	{
		Boss->SetGuard(Stacks);
		TestEqual(FString::Printf(TEXT("**%d Guard let through %.0f%% of a blow**"), Stacks, Shares[Stacks] * 100.0f),
				  Boss->DamageTakenShareFromItsOwnMechanics(), Shares[Stacks], 0.0001f);
	}
	// AND A REAL BLOW, AT 3 AND AT 0, TAKES THAT SHARE.
	Boss->SetGuard(0);
	const float Bare = WhatABlowTakes(Scene.InFront, Boss, 1000.0f);
	Boss->SetGuard(3);
	const float Guarded = WhatABlowTakes(Scene.InFront, Boss, 1000.0f);
	if (!TestTrue(TEXT("set-up: a bare blow took something"), Bare > 0.0f))
	{
		return false;
	}
	TestEqual(FString::Printf(TEXT("**a blow at 3 Guard takes 40%% of one at none: %.1f of %.1f**"), Guarded, Bare),
			  Guarded / Bare, 0.4f, 0.001f);
	Boss->SetGuard(7);
	TestEqual(TEXT("and no more than 3 are held"), Boss->GuardHeld(), 3);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordDeflectOverGuard,
	"Cataclysm.Warlord.HisDeflectStanceTakesNinetyPercentMoreOffWhatGuardLetsThrough",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordDeflectOverGuard::RunTest(const FString&)
{
	using namespace CataclysmWarlordTest;
	FWarlordScene Scene;
	if (!Scene.Make(*this))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Scene.World); };
	Warlord_t* Boss = Scene.Boss;
	Boss->UseEnemyAbility(Warlord_t::DeflectAbility, Scene.InFront, Scene.InFront->GetActorLocation());
	TestTrue(TEXT("set-up: he is in the stance"), Boss->IsDeflecting());
	Boss->SetGuard(3);
	TestEqual(TEXT("**at 3 Guard in the stance, 4% of a blow**"), Boss->DamageTakenShareFromItsOwnMechanics(), 0.04f,
			  0.0001f);
	Boss->SetGuard(0);
	TestEqual(TEXT("**at none, 10%**"), Boss->DamageTakenShareFromItsOwnMechanics(), 0.1f, 0.0001f);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordGuardRefills,
	"Cataclysm.Warlord.HisGuardIsWholeAgainAtEachPhaseHeReaches",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordGuardRefills::RunTest(const FString&)
{
	using namespace CataclysmWarlordTest;
	FWarlordScene Scene;
	if (!Scene.Make(*this))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Scene.World); };
	Warlord_t* Boss = Scene.Boss;
	const float Max = MaxHealthOf(Boss);
	Boss->SetGuard(0);
	WoundTo(Boss, Max * 0.67f);
	TestEqual(TEXT("CONTROL: at 67% he is still in his first phase"), Boss->CurrentPhase(), 1);
	TestEqual(TEXT("CONTROL: and his Guard stays gone"), Boss->GuardHeld(), 0);
	WoundTo(Boss, Max * 0.65f);
	TestEqual(TEXT("set-up: at 65% he is in his second"), Boss->CurrentPhase(), 2);
	TestEqual(TEXT("**and has 3 Guard again**"), Boss->GuardHeld(), 3);
	Boss->SetGuard(1);
	WoundTo(Boss, Max * 0.50f);
	TestEqual(TEXT("**within that phase he gets none back**"), Boss->GuardHeld(), 1);
	WoundTo(Boss, Max * 0.32f);
	TestEqual(TEXT("set-up: at 32% he is in his third"), Boss->CurrentPhase(), 3);
	TestEqual(TEXT("**and has 3 Guard again**"), Boss->GuardHeld(), 3);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordTheStance,
	"Cataclysm.Warlord.HisDeflectStanceLasts1Point1SAndHoldsHisBrainWhileItLasts",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordTheStance::RunTest(const FString&)
{
	using namespace CataclysmWarlordTest;
	FWarlordScene Scene;
	if (!Scene.Make(*this))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Scene.World); };
	Warlord_t* Boss = Scene.Boss;
	Boss->UseEnemyAbility(Warlord_t::DeflectAbility, Scene.InFront, Scene.InFront->GetActorLocation());
	TestTrue(TEXT("**Deflect puts him in the stance**"), Boss->IsDeflecting());
	TestTrue(TEXT("**which holds his brain**"), Boss->IsChannellingItsOwnAttack());
	Advance(Scene.World, Boss, 1.05f);
	TestTrue(TEXT("**1.05 s in, he is still in it**"), Boss->IsDeflecting());
	Advance(Scene.World, Boss, 0.1f);
	TestFalse(TEXT("**1.15 s in, he is out of it**"), Boss->IsDeflecting());
	TestFalse(TEXT("**and his brain is free**"), Boss->IsChannellingItsOwnAttack());
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordSendsAShotBack,
	"Cataclysm.Warlord.AShotThatReachesHimInTheStanceGoesBackAlongItsLineAndDoesHimNoDamage",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordSendsAShotBack::RunTest(const FString&)
{
	using namespace CataclysmWarlordTest;
	FWarlordScene Scene;
	if (!Scene.Make(*this))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Scene.World); };
	Warlord_t* Boss = Scene.Boss;
	// THE SHOOTER 10 M OFF ALONG +X, OUT OF HIS SWORD'S REACH; THE ONE IN FRONT MOVED OUT OF THE LINE.
	Scene.InFront->SetActorLocation(FVector(0.0f, 2000.0f, 0.0f));
	ACataclysmEnemyCharacter* Shooter = SpawnOn(Scene.World, ECataclysmTeam::Players, FVector(1000.0f, 0.0f, 0.0f), 100000.0f);
	if (!Shooter)
	{
		AddError(TEXT("could not spawn the shooter"));
		return false;
	}
	ArmTheShooter(Shooter, Boss);
	Boss->UseEnemyAbility(Warlord_t::DeflectAbility, Shooter, Shooter->GetActorLocation());
	const float His = HealthOf(Boss);
	ACataclysmProjectile* Shot = PlayerShot(Shooter, Shooter->GetActorLocation(), FVector(-1000.0f, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("set-up: the shooter fired"), Shot))
	{
		return false;
	}
	FlyUntilItStops(Shot);
	TestEqual(TEXT("**the shot did him no damage**"), HealthOf(Boss), His);
	TestEqual(TEXT("**it was sent back by him**"), Shot->SentBackBy.Get(), static_cast<AActor*>(Boss));
	TestEqual(TEXT("**and says so**"), FString(Shot->WhyItStopped()), FString(TEXT("the one it reached sent it back")));
	if (!TestEqual(TEXT("**he sent one back**"), Boss->ShotsSentBackThisStance(), 1)
		|| !TestEqual(TEXT("set-up: and holds it"), Boss->ShotsSentBack().Num(), 1))
	{
		return false;
	}
	ACataclysmProjectile* Back = Boss->ShotsSentBack()[0].Get();
	if (!TestNotNull(TEXT("set-up: the shot he sent back stands"), Back))
	{
		return false;
	}
	TestEqual(TEXT("**the shot back is his**"), Back->GetOwner(), static_cast<AActor*>(Boss));
	TestTrue(TEXT("**and goes back along the line it came**"),
			 FVector::DotProduct(Back->TravelDirection(), FVector(1.0f, 0.0f, 0.0f)) > 0.999f);
	TestEqual(TEXT("**at its speed**"), Back->SpeedCmPerSecond, 2000.0f, 0.01f);
	TestEqual(TEXT("**and at 100% of his hit**"), Back->DamagePercentOfAHit(), 100.0f);
	const float ShootersBefore = HealthOf(Shooter);
	FlyUntilItStops(Back);
	TestTrue(TEXT("**and it strikes the shooter who stood where it was fired from**"), HealthOf(Shooter) < ShootersBefore);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordTheSixthShotStrikes,
	"Cataclysm.Warlord.TheSixthShotInOneStanceStrikesHimAtNinetyPercentLess",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordTheSixthShotStrikes::RunTest(const FString&)
{
	using namespace CataclysmWarlordTest;
	FWarlordScene Scene;
	if (!Scene.Make(*this))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Scene.World); };
	Warlord_t* Boss = Scene.Boss;
	Scene.InFront->SetActorLocation(FVector(0.0f, 2000.0f, 0.0f));
	// THE SHOOTER OFF THE LINE THE SHOTS COME BACK ALONG IS NOT NEEDED: each shot is fired from 10 m along +X, from
	// where nobody stands, so the shots he sends back strike nobody and do not change what is measured here.
	ACataclysmEnemyCharacter* Shooter = SpawnOn(Scene.World, ECataclysmTeam::Players, FVector(0.0f, -2000.0f, 0.0f), 100000.0f);
	if (!Shooter)
	{
		AddError(TEXT("could not spawn the shooter"));
		return false;
	}
	ArmTheShooter(Shooter, Boss);
	Boss->SetGuard(0);
	Boss->UseEnemyAbility(Warlord_t::DeflectAbility, Shooter, Shooter->GetActorLocation());
	const float His = HealthOf(Boss);
	const FVector From(1000.0f, 0.0f, 0.0f);
	for (int32 Shot = 0; Shot < Warlord_t::MostShotsSentBackPerStance; ++Shot)
	{
		FlyUntilItStops(PlayerShot(Shooter, From, FVector(-1000.0f, 0.0f, 0.0f)));
	}
	TestEqual(TEXT("**five shots were sent back**"), Boss->ShotsSentBackThisStance(), 5);
	TestEqual(TEXT("**and did him nothing**"), HealthOf(Boss), His);
	TestTrue(TEXT("set-up: he is still in the stance"), Boss->IsDeflecting());

	ACataclysmProjectile* Sixth = PlayerShot(Shooter, From, FVector(-1000.0f, 0.0f, 0.0f));
	FlyUntilItStops(Sixth);
	// A STOPPED SHOT LINGERS AND KEEPS WHAT IT STRUCK (`ACataclysmProjectile::Finish` sets a life span), so this says
	// the sixth reached his capsule rather than stopping short of it.
	TestTrue(TEXT("**the sixth reached him**"),
			 IsValid(Sixth) && Sixth->StruckEnemies().Contains(static_cast<AActor*>(Boss)));
	TestEqual(TEXT("**the sixth was not sent back**"), Boss->ShotsSentBackThisStance(), 5);
	TestFalse(TEXT("**nor says it was**"), IsValid(Sixth) && Sixth->SentBackBy.IsValid());
	const float Took = His - HealthOf(Boss);
	TestTrue(TEXT("**it struck him**"), Took > 0.0f);

	// AND STRUCK HIM AT 90% LESS: the same shot outside the stance takes ten times as much.
	Advance(Scene.World, Boss, Warlord_t::DeflectStanceSeconds + 0.05f);
	if (!TestFalse(TEXT("set-up: the stance is over"), Boss->IsDeflecting()))
	{
		return false;
	}
	const float Before = HealthOf(Boss);
	ACataclysmProjectile* Outside = PlayerShot(Shooter, From, FVector(-1000.0f, 0.0f, 0.0f));
	FlyUntilItStops(Outside);
	TestTrue(TEXT("CONTROL: the shot outside the stance reached him"),
			 IsValid(Outside) && Outside->StruckEnemies().Contains(static_cast<AActor*>(Boss)));
	const float TookOutside = Before - HealthOf(Boss);
	TestFalse(TEXT("**CONTROL: a shot outside the stance is not sent back**"), IsValid(Outside) && Outside->SentBackBy.IsValid());
	TestEqual(FString::Printf(TEXT("**the sixth took a tenth of what a shot outside the stance takes: %.2f of %.2f**"), Took,
							  TookOutside),
			  TookOutside > 0.0f ? Took / TookOutside : -1.0f, 0.1f, 0.002f);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordTheBossBarCountsGuard,
	"Cataclysm.Warlord.TheBossBarCountsHisGuard",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordTheBossBarCountsGuard::RunTest(const FString&)
{
	TestEqual(TEXT("**3 Guard read \"Guard 3\"**"), UCataclysmBossBar::StandingCountText(0, 0, 0, 0, 0, 0, 3),
			  FString(TEXT("Guard 3")));
	TestEqual(TEXT("**1 reads \"Guard 1\"**"), UCataclysmBossBar::StandingCountText(0, 0, 0, 0, 0, 0, 1),
			  FString(TEXT("Guard 1")));
	TestEqual(TEXT("**none reads nothing, so the name stands alone**"),
			  UCataclysmBossBar::StandingCountText(0, 0, 0, 0, 0, 0, 0), FString());
	TestEqual(TEXT("CONTROL: the Death arena's line is as it was"), UCataclysmBossBar::StandingCountText(0, 0, 0, 2, 5, 2),
			  FString(TEXT("2 Souls, 2 active headstones, 5 Risen")));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
