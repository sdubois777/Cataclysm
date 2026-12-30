// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmFallingArrow.h"
#include "AbilitySystem/CataclysmParticleEffect.h"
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
#include "Character/CataclysmArcherCharacter.h"
#include "Character/CataclysmBodySlide.h"
#include "Character/CataclysmCreatureAnimInstance.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmGatekeeperCharacter.h"
#include "Character/CataclysmPsykerCharacter.h"
#include "Character/CataclysmSiegeStandardCharacter.h"
#include "Character/CataclysmWarlordCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/MeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dungeon/CataclysmArenaGate.h"
#include "Dungeon/CataclysmArenaStands.h"
#include "Dungeon/CataclysmColosseumShape.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkeletalMeshSocket.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Interface/CataclysmBossBar.h"
#include "Misc/App.h"
#include "Misc/ScopeExit.h"
#include "ProceduralMeshComponent.h"
#include "Tests/CataclysmClipBody.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestWorld.h"
#include "UObject/UnrealType.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/SoftObjectPath.h"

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
	// CHANGED ON PURPOSE IN SLICE L4: six, Make Way and Kingsfall added (ruling M1).
	if (!TestEqual(TEXT("set-up: he has six abilities, the Volley since L2, Make Way and Kingsfall since L4"), Kit.Num(), 6))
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
	// CHANGED ON PURPOSE IN SLICE L4: Kingsfall comes after it, chosen first when its time has come and never otherwise.
	TestEqual(TEXT("it is last of the abilities he chooses in turn, as a basic attack is; only Kingsfall follows it"),
			  Warlord_t::SwordChainAbility, Warlord_t::KingsfallAbility - 1);
	TestEqual(TEXT("and Kingsfall is last of all"), Warlord_t::KingsfallAbility, Kit.Num() - 1);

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

// --------------------------------------------------------------------------
// Slice L1b: Shield Charge, the crash into a gate, and the gate's glow (the proposal's row 2)
// --------------------------------------------------------------------------

namespace CataclysmWarlordTest
{
	/**
	 * Builds the colosseum on a floor spawned away from the origin, in a world that has begun play, or returns null.
	 *
	 * A COPY OF `BuildColosseum` IN `CataclysmDungeonFloorTests.cpp`, whose helpers are local to that file. A change to
	 * either copy belongs in the other: the coordinating session's ruling of 2026-12-12, two copies needing no shared
	 * header.
	 */
	static ACataclysmDungeonFloor* BuildTheColosseum(FAutomationTestBase& Test, UWorld*& OutWorld)
	{
		OutWorld = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ACataclysmDungeonFloor* Floor =
			OutWorld ? OutWorld->SpawnActor<ACataclysmDungeonFloor>(FVector::ZeroVector, FRotator::ZeroRotator) : nullptr;
		if (!Test.TestNotNull(TEXT("a test world was created"), OutWorld)
			|| !Test.TestNotNull(TEXT("the floor actor spawned"), Floor))
		{
			return nullptr;
		}
		Floor->SetActorLocation(FVector(300.0, -700.0, 50.0));
		FCataclysmFloorRequest Request;
		Request.DungeonSeed = 1;
		Request.FloorNumber = 1;
		Request.Layout = ECataclysmFloorLayout::CataclysmColosseum;
		if (!Test.TestTrue(TEXT("set-up: the colosseum builds"), Floor->Build(FCataclysmFloorGenerator::Generate(Request)))
			|| !Test.TestTrue(TEXT("set-up: it is the colosseum"), Floor->IsColosseum()))
		{
			return nullptr;
		}
		return Floor;
	}

	/** The Warlord at the colosseum's centre and one he fights at `PlayerOffset` from him, in a built colosseum. */
	struct FChargeScene
	{
		UWorld* World = nullptr;
		ACataclysmDungeonFloor* Floor = nullptr;
		Warlord_t* Boss = nullptr;
		ACataclysmEnemyCharacter* Player = nullptr;
		ACataclysmEnemyController* Brain = nullptr;
		FVector Centre = FVector::ZeroVector;
		FVector Standing = FVector::ZeroVector;

		bool Make(FAutomationTestBase& Test, const FVector& PlayerOffset)
		{
			Floor = BuildTheColosseum(Test, World);
			if (!Floor)
			{
				return false;
			}
			CataclysmTestWorld::SilenceCriticalStrikes();
			Centre = Floor->ColosseumShape().Centre;
			Standing = Centre + FVector(0.0f, 0.0f, Warlord_t::WarlordCapsuleHalfHeight + 1.0f);
			Boss = SpawnOn<Warlord_t>(World, ECataclysmTeam::Monsters, Standing, 100000.0f);
			Player = SpawnOn(World, ECataclysmTeam::Players, Standing + PlayerOffset, 100000.0f);
			if (!Test.TestNotNull(TEXT("set-up: the Warlord spawned"), Boss)
				|| !Test.TestNotNull(TEXT("set-up: the one he fights spawned"), Player))
			{
				return false;
			}
			Boss->SetAttackDamage(100.0f);
			Boss->SetActorRotation(PlayerOffset.Rotation());
			Brain = Cast<ACataclysmEnemyController>(Boss->GetController());
			return Test.TestNotNull(TEXT("set-up: he has a brain"), Brain);
		}

		float Now() const { return static_cast<float>(World->GetTimeSeconds()); }

		ACataclysmArenaGate* GateOn(ECataclysmArenaGate Which) const
		{
			for (ACataclysmArenaGate* Gate : Floor->Gates())
			{
				if (Gate && Gate->Which() == Which)
				{
					return Gate;
				}
			}
			return nullptr;
		}

		/** The brain begins the charge's wind-up, landing a whole warning from now, as its own does. */
		void WindUp()
		{
			Brain->WindingUpAbility = Warlord_t::ShieldChargeAbility;
			Brain->WindUpLandsAt = Now() + Warlord_t::ShieldChargeWindUpSeconds;
			Boss->BeginEnemyAbilityWindUp(Warlord_t::ShieldChargeAbility, Player);
		}

		/** The brain lands it: he sets off. */
		void SetOff()
		{
			Brain->WindingUpAbility = INDEX_NONE;
			Boss->UseEnemyAbility(Warlord_t::ShieldChargeAbility, Player, Player->GetActorLocation());
		}

		/** Sixty steps a second until the charge has ended, at most five seconds. */
		void RunToTheEnd()
		{
			for (int32 Step = 0; Step < 300 && Boss->LastChargeEnd() == Warlord_t::EChargeEnd::None; ++Step)
			{
				Advance(World, Boss, 1.0f / 60.0f);
			}
		}

		/** Every gate glowing now. */
		int32 GatesGlowing() const
		{
			int32 Glowing = 0;
			for (ACataclysmArenaGate* Gate : Floor->Gates())
			{
				Glowing += Gate && Gate->IsShowingItWillStop() ? 1 : 0;
			}
			return Glowing;
		}
	};

	/** The bearing of 45 degrees, which meets plain wall: no gate is within its width of either axis there. */
	static const FVector DiagonalOffset(1000.0 / UE_SQRT_2, 1000.0 / UE_SQRT_2, 0.0);
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordShieldChargeIsChosen,
	"Cataclysm.Warlord.HisShieldChargeIsReadyEvery8SBeyond4MWarnsFor1Point1SAndIsTriedBeforeDeflect",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordShieldChargeIsChosen::RunTest(const FString&)
{
	using namespace CataclysmWarlordTest;
	FWarlordScene Scene;
	if (!Scene.Make(*this))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Scene.World); };
	const TArray<FCataclysmEnemyAbility> Abilities = Scene.Boss->EnemyAbilities();
	// CHANGED ON PURPOSE IN SLICE L4: six, Make Way and Kingsfall added (ruling M1).
	if (!TestEqual(TEXT("**he has six abilities, the Volley since L2, Make Way and Kingsfall since L4**"), Abilities.Num(), 6))
	{
		return false;
	}
	const FCataclysmEnemyAbility& Charge = Abilities[Warlord_t::ShieldChargeAbility];
	TestEqual(TEXT("**Shield Charge is in his list**"), Charge.Name.ToString(), FString(TEXT("Shield Charge")));
	TestEqual(TEXT("**ready every 8 s**"), Charge.CooldownSeconds, 8.0f, 0.001f);
	TestEqual(TEXT("**chosen beyond 4 m (the owner's \"Charge from 4 m\", 2026-12-12)**"), Charge.MinRangeCm, 400.0f, 0.001f);
	TestEqual(TEXT("**its warning is 1.1 s**"), Charge.WindUpSeconds, 1.1f, 0.001f);
	TestTrue(TEXT("**a movement, which the brain waits to face before**"), Charge.Shape == ECataclysmSkillShape::Movement);
	TestTrue(TEXT("**the brain draws no marker: he draws his line himself**"), Charge.bDrawsNoMarker);
	TestFalse(TEXT("**not his basic attack**"), Charge.bIsBasicAttack);
	TestEqual(TEXT("**it is the ability tried first**"), Scene.Boss->AbilityChosenFirst(),
			  static_cast<int32>(Warlord_t::ShieldChargeAbility));

	ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(Scene.Boss->GetController());
	if (!TestNotNull(TEXT("set-up: he has a brain"), Brain))
	{
		return false;
	}
	TestEqual(TEXT("**at 10 m, with Deflect ready too, his brain chooses the charge**"), Brain->ChooseAbility(1000.0f),
			  static_cast<int32>(Warlord_t::ShieldChargeAbility));
	TestNotEqual(TEXT("CONTROL: at 3.9 m it does not (7.9 m until \"Charge from 4 m\", 2026-12-12)"), Brain->ChooseAbility(390.0f),
				 static_cast<int32>(Warlord_t::ShieldChargeAbility));
	// SINCE L2, WITHIN 3 m WITH THE VOLLEY READY HE CHOOSES THE VOLLEY, which comes before his chain (the coordinating
	// session's ruling of 2026-12-12). The chain is still his basic attack, last in his order.
	TestEqual(TEXT("CONTROL: and within 3 m, with the Volley ready, it chooses the Volley"), Brain->ChooseAbility(200.0f),
			  static_cast<int32>(Warlord_t::VolleyAbility));
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordTheChargeLine,
	"Cataclysm.Warlord.HisChargeLineRunsThroughThePlayerToTheWallAndStopsHisBodyAtIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordTheChargeLine::RunTest(const FString&)
{
	using namespace CataclysmWarlordTest;
	FChargeScene Scene;
	if (!Scene.Make(*this, FVector(1000.0f, 0.0f, 0.0f)))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Scene.World); };
	Warlord_t* Boss = Scene.Boss;
	const FCataclysmColosseumShape Shape = Scene.Floor->ColosseumShape();
	const double Body = Warlord_t::WarlordCapsuleRadius + Warlord_t::ChargeWallClearanceCm;

	Scene.WindUp();
	TestTrue(TEXT("**the line meets the wall**"), Boss->ChargeLineMeetsAWall());
	TestEqual(TEXT("**east of him, through the player, it meets the wall 24 m from the centre**"),
			  Boss->ChargeWallPoint().X - Shape.Centre.X, Shape.HalfLengthCm, 0.5);
	TestEqual(TEXT("**on the long axis**"), Boss->ChargeWallPoint().Y - Shape.Centre.Y, 0.0, 0.5);
	TestEqual(TEXT("**his body stops his radius and 2 cm short of it**"), Boss->ChargeLineEnd().X - Shape.Centre.X,
			  Shape.HalfLengthCm - Body, 0.5);
	TestTrue(TEXT("**and the line ends on the east gate**"),
			 Boss->GateTheLineEndsOn() == Scene.GateOn(ECataclysmArenaGate::East)
				 && Boss->GateTheLineEndsOn() != nullptr);
	const ACataclysmTelegraphMarker* Line = Boss->ChargeLine();
	if (TestNotNull(TEXT("**a line is shown**"), Line))
	{
		TestTrue(TEXT("**it is a lane**"), Line->IsLane());
		TestEqual(TEXT("**9.4 m wide, the walk-out rule's 4.7 m each side at 1.1 s (ruling A, 2026-12-12)**"), Line->RadiusCm,
				  470.0f, 0.5f);
		TestEqual(TEXT("**as long as his run**"), Line->LengthCm,
				  static_cast<float>(FVector::Dist2D(Scene.Standing, Boss->ChargeLineEnd())), 1.0f);
	}

	// AT 45 DEGREES, the line meets the wall at a slant: his body must still stop against it, not short and not in it.
	FChargeScene Slant;
	if (!Slant.Make(*this, DiagonalOffset))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Slant.World); };
	Slant.WindUp();
	const FVector End = Slant.Boss->ChargeLineEnd() - Slant.Centre;
	TestEqual(TEXT("**at a slant the line's end is on the wall's ellipse shrunk by his body**"),
			  FMath::Square(End.X / (Shape.HalfLengthCm - Body)) + FMath::Square(End.Y / (Shape.HalfWidthCm - Body)), 1.0,
			  0.001);
	TestNull(TEXT("**and plain wall has no gate**"), Slant.Boss->GateTheLineEndsOn());
	Slant.SetOff();
	Slant.RunToTheEnd();
	TestTrue(TEXT("**he runs it to its end: nothing stops his body short of the wall**"),
			 Slant.Boss->LastChargeEnd() == Warlord_t::EChargeEnd::Wall);
	TestEqual(TEXT("**and stands at the line's end**"),
			  static_cast<float>(FVector::Dist2D(Slant.Boss->GetActorLocation(), Slant.Boss->ChargeLineEnd())), 0.0f,
			  Warlord_t::ChargeReachedTheWallCm);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordTheGateGlows,
	"Cataclysm.Warlord.AGateThatWillStopHimGlowsWhileTheLineIsShownAndOnlyThen",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordTheGateGlows::RunTest(const FString&)
{
	using namespace CataclysmWarlordTest;
	FChargeScene Scene;
	if (!Scene.Make(*this, FVector(1000.0f, 0.0f, 0.0f)))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Scene.World); };
	ACataclysmArenaGate* East = Scene.GateOn(ECataclysmArenaGate::East);
	if (!TestNotNull(TEXT("set-up: the east gate stands"), East))
	{
		return false;
	}
	TestEqual(TEXT("CONTROL: before the warning no gate glows"), Scene.GatesGlowing(), 0);
	Scene.WindUp();
	TestTrue(TEXT("**while the line is shown, the whole gate it ends on glows**"), East->IsShowingItWillStop());
	TestEqual(TEXT("**and it alone**"), Scene.GatesGlowing(), 1);
	TestTrue(TEXT("**in the glow's colour**"), East->DrawnColour().Equals(ACataclysmArenaGate::GlowColour(), 0.001f));
	Advance(Scene.World, Scene.Boss, 0.5f);
	TestTrue(TEXT("**still glowing half way through the warning**"), East->IsShowingItWillStop());
	Scene.SetOff();
	TestFalse(TEXT("**the glow goes when he sets off**"), East->IsShowingItWillStop());

	// A GATE THAT HAS TAKEN TWO STOPS NO CHARGE, SO IT DOES NOT GLOW.
	FChargeScene Broken;
	if (!Broken.Make(*this, FVector(1000.0f, 0.0f, 0.0f)))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Broken.World); };
	ACataclysmArenaGate* BrokenEast = Broken.GateOn(ECataclysmArenaGate::East);
	if (!TestNotNull(TEXT("set-up: the east gate stands"), BrokenEast))
	{
		return false;
	}
	BrokenEast->TakeACrash();
	BrokenEast->TakeACrash();
	Broken.WindUp();
	TestTrue(TEXT("CONTROL: the line still ends on that gate"), Broken.Boss->GateTheLineEndsOn() == BrokenEast);
	TestFalse(TEXT("**a gate hanging broken does not glow**"), BrokenEast->IsShowingItWillStop());
	TestEqual(TEXT("**nor does any other**"), Broken.GatesGlowing(), 0);

	// PLAIN WALL LIGHTS NOTHING.
	FChargeScene Plain;
	if (!Plain.Make(*this, DiagonalOffset))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Plain.World); };
	Plain.WindUp();
	TestTrue(TEXT("CONTROL: that line is shown"), IsValid(Plain.Boss->ChargeLine()));
	TestEqual(TEXT("**a line ending on plain wall lights no gate**"), Plain.GatesGlowing(), 0);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordTheRun,
	"Cataclysm.Warlord.HeRunsTheLineAt20MetresASecondAndStrikesWhatHeMeetsAt450Percent",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordTheRun::RunTest(const FString&)
{
	using namespace CataclysmWarlordTest;
	FChargeScene Scene;
	if (!Scene.Make(*this, FVector(1000.0f, 0.0f, 0.0f)))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Scene.World); };
	Warlord_t* Boss = Scene.Boss;
	Scene.Player->GetAbilitySystemComponent()->SetNumericAttributeBase(
		UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
	// A SECOND ONE, AS THE PLAYER, OUT OF THE LINE: what a plain 450% blow takes from it is what the charge should take.
	ACataclysmEnemyCharacter* Control =
		SpawnOn(Scene.World, ECataclysmTeam::Players, Scene.Standing + FVector(-1500.0f, 1000.0f, 0.0f), 100000.0f);
	if (!TestNotNull(TEXT("set-up: the control spawned"), Control))
	{
		return false;
	}
	Control->GetAbilitySystemComponent()->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(),
																   0.0f);
	const float Before = HealthOf(Scene.Player);

	Scene.WindUp();
	Scene.SetOff();
	TestTrue(TEXT("**he is charging**"), Boss->IsCharging());
	TestTrue(TEXT("**and it holds his brain**"), Boss->IsChannellingItsOwnAttack());
	for (int32 Step = 0; Step < 30; ++Step)
	{
		Advance(Scene.World, Boss, 1.0f / 60.0f);
	}
	TestEqual(TEXT("**half a second in, he has run 10 m: 20 m a second**"), Boss->ChargeTravelledCm, 1000.0f, 2.0f);
	Scene.RunToTheEnd();
	TestEqual(TEXT("**he struck one thing, once**"), Boss->ChargeHitCount, 1);
	const float Expected = WhatABlowTakes(Boss, Control, 450.0f);
	TestTrue(TEXT("CONTROL: a 450 blow does something"), Expected > 0.0f);
	TestEqual(TEXT("**what he met took 450% of his hit**"), Before - HealthOf(Scene.Player), Expected, 0.5f);
	TestFalse(TEXT("**and he ran past it to the end of his line**"), Boss->IsCharging());
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordTheCrash,
	"Cataclysm.Warlord.AtAGateHeCrashesTheGateTakesOneAndHeLosesOneGuardAndIsHeld2Point533S",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordTheCrash::RunTest(const FString&)
{
	using namespace CataclysmWarlordTest;
	FChargeScene Scene;
	if (!Scene.Make(*this, FVector(1000.0f, 0.0f, 0.0f)))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Scene.World); };
	Warlord_t* Boss = Scene.Boss;
	ACataclysmArenaGate* East = Scene.GateOn(ECataclysmArenaGate::East);
	if (!TestNotNull(TEXT("set-up: the east gate stands"), East))
	{
		return false;
	}
	TestEqual(TEXT("CONTROL: he starts with three Guard"), Boss->GuardHeld(), 3);
	Scene.WindUp();
	Scene.SetOff();
	Scene.RunToTheEnd();
	const float EndedAt = Scene.Now();
	TestTrue(TEXT("**he crashed**"), Boss->LastChargeEnd() == Warlord_t::EChargeEnd::Crashed);
	TestEqual(TEXT("**the gate took one crash**"), East->CrashesTaken(), 1);
	TestEqual(TEXT("**he lost one Guard**"), Boss->GuardHeld(), 2);
	TestTrue(TEXT("**he is held**"), Boss->IsHeldAfterCharge() && Boss->IsChannellingItsOwnAttack());
	TestEqual(TEXT("**for 2.533 s, the crash's clip**"), Boss->HeldAfterChargeUntil() - EndedAt, 2.533f, 0.001f);
	Advance(Scene.World, Boss, 2.5f);
	TestTrue(TEXT("**still held at 2.5 s**"), Boss->IsHeldAfterCharge());
	Advance(Scene.World, Boss, 0.05f);
	TestFalse(TEXT("**free after 2.533 s**"), Boss->IsHeldAfterCharge());
	TestFalse(TEXT("**and his brain is his again**"), Boss->IsChannellingItsOwnAttack());

	// WITH NO GUARD LEFT, THE GATE STILL TAKES THE CRASH.
	Boss->SetActorLocation(Scene.Standing);
	Boss->SetGuard(0);
	Scene.WindUp();
	Scene.SetOff();
	Scene.RunToTheEnd();
	TestTrue(TEXT("**with no Guard he still crashes**"), Boss->LastChargeEnd() == Warlord_t::EChargeEnd::Crashed);
	TestEqual(TEXT("**the gate takes its second**"), East->CrashesTaken(), 2);
	TestEqual(TEXT("**and his Guard stays at none**"), Boss->GuardHeld(), 0);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordTheWall,
	"Cataclysm.Warlord.AtPlainWallOrABrokenGateHeLosesNothingAndIsHeldOnly0Point8S",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordTheWall::RunTest(const FString&)
{
	using namespace CataclysmWarlordTest;
	FChargeScene Scene;
	if (!Scene.Make(*this, DiagonalOffset))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Scene.World); };
	Warlord_t* Boss = Scene.Boss;
	Scene.WindUp();
	Scene.SetOff();
	Scene.RunToTheEnd();
	const float EndedAt = Scene.Now();
	TestTrue(TEXT("**at plain wall he does not crash**"), Boss->LastChargeEnd() == Warlord_t::EChargeEnd::Wall);
	TestEqual(TEXT("**he loses no Guard**"), Boss->GuardHeld(), 3);
	int32 Crashes = 0;
	for (ACataclysmArenaGate* Gate : Scene.Floor->Gates())
	{
		Crashes += Gate ? Gate->CrashesTaken() : 0;
	}
	TestEqual(TEXT("**no gate takes a crash**"), Crashes, 0);
	TestEqual(TEXT("**he is held 0.8 s, the turn's clip**"), Boss->HeldAfterChargeUntil() - EndedAt, 0.8f, 0.001f);
	Advance(Scene.World, Boss, 0.85f);
	TestFalse(TEXT("**free after it**"), Boss->IsHeldAfterCharge());
	FVector ToPlayer = Scene.Player->GetActorLocation() - Boss->GetActorLocation();
	ToPlayer.Z = 0.0f;
	TestTrue(TEXT("**and facing the player again**"),
			 FVector::DotProduct(Boss->GetActorForwardVector(), ToPlayer.GetSafeNormal()) > 0.99f);

	// A GATE THAT HAS TAKEN TWO IS PLAIN WALL TO HIM.
	FChargeScene Broken;
	if (!Broken.Make(*this, FVector(1000.0f, 0.0f, 0.0f)))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Broken.World); };
	ACataclysmArenaGate* East = Broken.GateOn(ECataclysmArenaGate::East);
	if (!TestNotNull(TEXT("set-up: the east gate stands"), East))
	{
		return false;
	}
	East->TakeACrash();
	East->TakeACrash();
	Broken.WindUp();
	Broken.SetOff();
	Broken.RunToTheEnd();
	TestTrue(TEXT("**at a broken gate he does not crash**"), Broken.Boss->LastChargeEnd() == Warlord_t::EChargeEnd::Wall);
	TestEqual(TEXT("**the gate takes no third**"), East->CrashesTaken(), 2);
	TestEqual(TEXT("**and he loses no Guard**"), Broken.Boss->GuardHeld(), 3);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordADroppedCharge,
	"Cataclysm.Warlord.ADroppedChargeLeavesNoGlowAndNoLine",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordADroppedCharge::RunTest(const FString&)
{
	using namespace CataclysmWarlordTest;
	FChargeScene Scene;
	if (!Scene.Make(*this, FVector(1000.0f, 0.0f, 0.0f)))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Scene.World); };
	Warlord_t* Boss = Scene.Boss;
	ACataclysmArenaGate* East = Scene.GateOn(ECataclysmArenaGate::East);
	if (!TestNotNull(TEXT("set-up: the east gate stands"), East))
	{
		return false;
	}
	Scene.WindUp();
	Advance(Scene.World, Boss, 0.05f);
	TestTrue(TEXT("CONTROL: while the brain winds it up, the line stands"), IsValid(Boss->ChargeLine()));
	TestTrue(TEXT("CONTROL: and the gate glows"), East->IsShowingItWillStop());
	TestFalse(TEXT("CONTROL: and he has not set off"), Boss->IsCharging());
	Scene.Brain->WindingUpAbility = INDEX_NONE;
	Advance(Scene.World, Boss, 0.05f);
	TestFalse(TEXT("**once the brain has dropped it, no line is left**"), IsValid(Boss->ChargeLine()));
	TestFalse(TEXT("**and no gate glows**"), East->IsShowingItWillStop());
	TestFalse(TEXT("**and he does not run**"), Boss->IsCharging());
	TestFalse(TEXT("**and nothing holds the brain**"), Boss->IsChannellingItsOwnAttack());
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordTheGlowEnds,
	"Cataclysm.Warlord.AGlowingGateGoesBackToItsCrashesWhenTheGlowEnds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordTheGlowEnds::RunTest(const FString&)
{
	using namespace CataclysmWarlordTest;
	UWorld* World = nullptr;
	ACataclysmDungeonFloor* Floor = BuildTheColosseum(*this, World);
	ON_SCOPE_EXIT { TearDown(World); };
	if (!Floor)
	{
		return false;
	}
	ACataclysmArenaGate* Whole = nullptr;
	ACataclysmArenaGate* Bent = nullptr;
	for (ACataclysmArenaGate* Gate : Floor->Gates())
	{
		if (Gate && Gate->Which() == ECataclysmArenaGate::East)
		{
			Whole = Gate;
		}
		if (Gate && Gate->Which() == ECataclysmArenaGate::North)
		{
			Bent = Gate;
		}
	}
	if (!TestNotNull(TEXT("set-up: the east gate stands"), Whole) || !TestNotNull(TEXT("set-up: the north too"), Bent))
	{
		return false;
	}

	TestTrue(TEXT("CONTROL: a whole gate is drawn in the walls' material"), Whole->IsDrawnInTheWallsMaterial());
	Whole->ShowItWillStop(true);
	TestFalse(TEXT("CONTROL: glowing, it is not"), Whole->IsDrawnInTheWallsMaterial());
	Whole->ShowItWillStop(false);
	TestFalse(TEXT("**the glow ends**"), Whole->IsShowingItWillStop());
	TestTrue(TEXT("**and a whole gate is drawn in the walls' material again**"), Whole->IsDrawnInTheWallsMaterial());

	Bent->TakeACrash();
	const FLinearColor AfterOne = Bent->DrawnColour();
	TestTrue(TEXT("CONTROL: after one crash it is darkened"),
			 AfterOne.Equals(FLinearColor(ACataclysmArenaGate::BrightnessAfterOneCrash,
										  ACataclysmArenaGate::BrightnessAfterOneCrash,
										  ACataclysmArenaGate::BrightnessAfterOneCrash, 1.0f),
							 0.001f));
	Bent->ShowItWillStop(true);
	TestTrue(TEXT("CONTROL: it can still stop him, so it glows"), Bent->IsShowingItWillStop());
	Bent->ShowItWillStop(false);
	TestTrue(TEXT("**after the glow it is darkened as one crash left it**"), Bent->DrawnColour().Equals(AfterOne, 0.001f));
	TestEqual(TEXT("**and still leans as one crash left it**"), Bent->CrashesTaken(), 1);
	return true;
}

// --------------------------------------------------------------------------
// Slice L2: the stands, and the Volley they fire (the proposal's row 5)
// --------------------------------------------------------------------------

namespace CataclysmWarlordTest
{
	/** The four quarters' offsets from the centre, 8 m by 6 m into each: well inside it, and on no path. */
	static const FVector IntoEastSouth(800.0, 600.0, 0.0);
	static const FVector IntoWestNorth(-800.0, -600.0, 0.0);
	static const FVector IntoEastNorth(800.0, -600.0, 0.0);
	static const FVector IntoWestSouth(-800.0, 600.0, 0.0);

	/** The colosseum with the Warlord at its centre and the player 8 m by 6 m into the east-south quarter. */
	struct FVolleyScene : FChargeScene
	{
		bool MakeVolley(FAutomationTestBase& Test) { return Make(Test, IntoEastSouth); }

		/** The brain begins the Volley's wind-up at `At`, landing its written 3.0 s from now. */
		void WindUp(AActor* At)
		{
			Brain->WindingUpAbility = Warlord_t::VolleyAbility;
			Brain->WindUpLandsAt = Now() + 3.0f;
			Boss->BeginEnemyAbilityWindUp(Warlord_t::VolleyAbility, At);
		}

		/** The brain lands it now. */
		void Land(AActor* At)
		{
			Brain->WindingUpAbility = INDEX_NONE;
			Boss->UseEnemyAbility(Warlord_t::VolleyAbility, At, At->GetActorLocation());
		}

		/** One the Warlord fights, at `Offset` from his standing place, with no evasion. */
		ACataclysmEnemyCharacter* Another(const FVector& Offset) const
		{
			ACataclysmEnemyCharacter* One = SpawnOn(World, ECataclysmTeam::Players, Standing + Offset, 100000.0f);
			if (One)
			{
				One->GetAbilitySystemComponent()->SetNumericAttributeBase(
					UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
			}
			return One;
		}

		/** How many of the four sections are standing. */
		int32 SectionsStanding() const
		{
			int32 Standing_ = 0;
			for (ACataclysmArenaStands* Section : Floor->Stands())
			{
				Standing_ += Section && Section->IsStanding() ? 1 : 0;
			}
			return Standing_;
		}
	};

	/** A point `Offset` from the scene's centre on the floor, where a reach area is asked whether it covers it. */
	static FVector OnTheSand(const FChargeScene& Scene, const FVector& Offset)
	{
		return Scene.Centre + Offset;
	}
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordTheVolleyIsChosen,
	"Cataclysm.Warlord.HisVolleyIsReadyEvery20SAtAnyRangeWarnsFor3SAndComesBeforeHisChain",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordTheVolleyIsChosen::RunTest(const FString&)
{
	using namespace CataclysmWarlordTest;
	FWarlordScene Scene;
	if (!Scene.Make(*this))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Scene.World); };
	const TArray<FCataclysmEnemyAbility> Abilities = Scene.Boss->EnemyAbilities();
	// CHANGED ON PURPOSE IN SLICE L4: six, Make Way and Kingsfall added (ruling M1).
	if (!TestEqual(TEXT("set-up: he has six abilities"), Abilities.Num(), 6))
	{
		return false;
	}
	const FCataclysmEnemyAbility& Volley = Abilities[Warlord_t::VolleyAbility];
	TestEqual(TEXT("**the Volley is in his list**"), Volley.Name.ToString(), FString(TEXT("Volley")));
	TestEqual(TEXT("**ready every 20 s**"), Volley.CooldownSeconds, 20.0f, 0.001f);
	TestEqual(TEXT("**at any range: from nought**"), Volley.MinRangeCm, 0.0f, 0.001f);
	TestTrue(TEXT("**to beyond the arena's 48 m length**"), Volley.MaxRangeCm >= 4800.0f);
	TestEqual(TEXT("**warned 3.0 s**"), Volley.WindUpSeconds, 3.0f, 0.001f);
	TestEqual(TEXT("**in his first life, so in all three**"), Volley.Phase, 1);
	TestTrue(TEXT("**the brain draws no marker: he marks the two quarters himself**"), Volley.bDrawsNoMarker);
	TestFalse(TEXT("**not his basic attack**"), Volley.bIsBasicAttack);
	TestTrue(TEXT("**and calls nothing, so Horde contributions to him are still health**"),
			 Volley.Shape != ECataclysmSkillShape::Summon);
	// CHANGED ON PURPOSE IN SLICE L4: Make Way between the Volley and the sword chain, Kingsfall last (ruling M1).
	TestEqual(TEXT("**his order: Deflect, Shield Charge, the Volley, Make Way, the sword chain, Kingsfall**"),
			  FString::Printf(TEXT("%d %d %d %d %d %d"), Warlord_t::DeflectAbility, Warlord_t::ShieldChargeAbility,
							  Warlord_t::VolleyAbility, Warlord_t::MakeWayAbility, Warlord_t::SwordChainAbility,
							  Warlord_t::KingsfallAbility),
			  FString(TEXT("0 1 2 3 4 5")));
	TestEqual(TEXT("**his arrows are tagged as Mind Rain's, an area struck from above at range**"),
			  FString(Warlord_t::VolleyTags), FString(ACataclysmPsykerCharacter::MindRainTags));

	ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(Scene.Boss->GetController());
	if (!TestNotNull(TEXT("set-up: he has a brain"), Brain))
	{
		return false;
	}
	TestEqual(TEXT("**at 3.5 m, where neither the charge nor Deflect nor the chain reaches, he chooses the Volley**"),
			  Brain->ChooseAbility(350.0f), static_cast<int32>(Warlord_t::VolleyAbility));
	TestEqual(TEXT("**at 5 m the charge reaches now, and is tried first (\"Charge from 4 m\", 2026-12-12)**"),
			  Brain->ChooseAbility(500.0f), static_cast<int32>(Warlord_t::ShieldChargeAbility));
	TestEqual(TEXT("**within 3 m, with it ready, he chooses it before his chain**"), Brain->ChooseAbility(200.0f),
			  static_cast<int32>(Warlord_t::VolleyAbility));
	TestEqual(TEXT("CONTROL: at 10 m Shield Charge is still tried first"), Brain->ChooseAbility(1000.0f),
			  static_cast<int32>(Warlord_t::ShieldChargeAbility));
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordTheVolleysRays,
	"Cataclysm.Warlord.HisVolleysMarkerReachesTheWallInItsTwoQuartersAndNoughtOnEachPath",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordTheVolleysRays::RunTest(const FString&)
{
	using namespace CataclysmWarlordTest;
	using Q = ECataclysmArenaQuarter;
	TestTrue(TEXT("**east-north is opposite west-south**"), Warlord_t::OppositeQuarter(Q::EastNorth) == Q::WestSouth);
	TestTrue(TEXT("**west-south is opposite east-north**"), Warlord_t::OppositeQuarter(Q::WestSouth) == Q::EastNorth);
	TestTrue(TEXT("**east-south is opposite west-north**"), Warlord_t::OppositeQuarter(Q::EastSouth) == Q::WestNorth);
	TestTrue(TEXT("**west-north is opposite east-south**"), Warlord_t::OppositeQuarter(Q::WestNorth) == Q::EastSouth);

	FCataclysmColosseumShape Shape;
	Shape.Centre = FVector(300.0, -700.0, 50.0);
	const TArray<float> Reach = Warlord_t::VolleyReachByRay(Shape, Q::EastSouth, Q::WestNorth);
	if (!TestEqual(TEXT("**one ray every half degree: 720**"), Reach.Num(), 720))
	{
		return false;
	}
	auto Along = [&Shape](float Degrees)
	{
		const double Radians = FMath::DegreesToRadians(static_cast<double>(Degrees));
		return static_cast<float>(Shape.InnerAlong(FVector(FMath::Cos(Radians), FMath::Sin(Radians), 0.0)));
	};
	for (const int32 OnALine : {0, 180, 360, 540})
	{
		TestEqual(FString::Printf(TEXT("**the ray at %d degrees, on a path's middle line, is nought**"), OnALine / 2),
				  Reach[OnALine], 0.0f);
	}
	TestEqual(TEXT("**at 45 degrees, in east-south, it reaches the wall: 20.4 m**"), Reach[90], Along(45.0f), 0.5f);
	TestEqual(TEXT("**at 225 degrees, in west-north, it reaches the wall**"), Reach[450], Along(225.0f), 0.5f);
	TestEqual(TEXT("**half a degree off the east line, inside east-south, it reaches the east wall: 24 m**"), Reach[1],
			  Along(0.5f), 0.5f);
	TestEqual(TEXT("**at 135 degrees, in west-south, it is nought**"), Reach[270], 0.0f);
	TestEqual(TEXT("**at 315 degrees, in east-north, it is nought**"), Reach[630], 0.0f);
	TestEqual(TEXT("**half a degree the other side of the east line, in east-north, it is nought**"), Reach[719], 0.0f);
	TestEqual(TEXT("**at 89.5 degrees, still east-south, it reaches the wall**"), Reach[179], Along(89.5f), 0.5f);
	TestEqual(TEXT("**at 90.5 degrees, in west-south, it is nought**"), Reach[181], 0.0f);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordTheVolleysQuarters,
	"Cataclysm.Warlord.HisVolleyMarksThePlayersQuarterAndTheOneOppositeAndNotTheOtherTwo",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordTheVolleysQuarters::RunTest(const FString&)
{
	using namespace CataclysmWarlordTest;
	FVolleyScene Scene;
	if (!Scene.MakeVolley(*this))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Scene.World); };
	Warlord_t* Boss = Scene.Boss;
	Scene.WindUp(Scene.Player);
	TestTrue(TEXT("**his warning shows**"), Boss->IsVolleyWarning());
	TestTrue(TEXT("**the first quarter is the player's, east-south**"),
			 Boss->VolleyFirstQuarter() == ECataclysmArenaQuarter::EastSouth);
	TestTrue(TEXT("**the second is the one opposite, west-north**"),
			 Boss->VolleySecondQuarter() == ECataclysmArenaQuarter::WestNorth);
	ACataclysmTelegraphMarker* Area = Boss->VolleyMarker();
	if (!TestNotNull(TEXT("**he drew a marker**"), Area))
	{
		return false;
	}
	TestTrue(TEXT("**an area of rays from the centre**"), Area->IsReachArea());
	TestEqual(TEXT("**centred on the colosseum's centre**"),
			  FVector::Dist2D(Area->GetActorLocation(), Scene.Centre), 0.0, 1.0);
	TestTrue(TEXT("**it covers the player's quarter**"), Area->ReachAreaCovers(OnTheSand(Scene, IntoEastSouth)));
	TestTrue(TEXT("**and the quarter opposite**"), Area->ReachAreaCovers(OnTheSand(Scene, IntoWestNorth)));
	TestTrue(TEXT("**out to near its wall**"), Area->ReachAreaCovers(OnTheSand(Scene, FVector(2300.0, 100.0, 0.0))));
	TestFalse(TEXT("**not east-north**"), Area->ReachAreaCovers(OnTheSand(Scene, IntoEastNorth)));
	TestFalse(TEXT("**not west-south**"), Area->ReachAreaCovers(OnTheSand(Scene, IntoWestSouth)));
	TestFalse(TEXT("**and not past the east path's line into east-north**"),
			  Area->ReachAreaCovers(OnTheSand(Scene, FVector(2300.0, -100.0, 0.0))));

	// CONTROL: FROM WEST-SOUTH, THE OTHER PAIR.
	Scene.Brain->WindingUpAbility = INDEX_NONE;
	Advance(Scene.World, Boss, 0.05f);
	Scene.Player->SetActorLocation(Scene.Standing + IntoWestSouth);
	Scene.WindUp(Scene.Player);
	TestTrue(TEXT("CONTROL: from west-south, west-south is first"),
			 Boss->VolleyFirstQuarter() == ECataclysmArenaQuarter::WestSouth);
	TestTrue(TEXT("CONTROL: and east-north second"), Boss->VolleySecondQuarter() == ECataclysmArenaQuarter::EastNorth);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordTheVolleyStrikes,
	"Cataclysm.Warlord.HisVolleyFires3SAfterHePointsAndStrikesEachInAMarkedQuarterFor1200Percent",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordTheVolleyStrikes::RunTest(const FString&)
{
	using namespace CataclysmWarlordTest;
	FVolleyScene Scene;
	if (!Scene.MakeVolley(*this))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Scene.World); };
	Warlord_t* Boss = Scene.Boss;
	Scene.Player->GetAbilitySystemComponent()->SetNumericAttributeBase(
		UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
	ACataclysmEnemyCharacter* Opposite = Scene.Another(IntoWestNorth);
	ACataclysmEnemyCharacter* Spared = Scene.Another(IntoEastNorth);
	if (!TestNotNull(TEXT("set-up: one stands opposite"), Opposite)
		|| !TestNotNull(TEXT("set-up: one stands in a spared quarter"), Spared))
	{
		return false;
	}
	const float PlayerBefore = HealthOf(Scene.Player);
	const float OppositeBefore = HealthOf(Opposite);
	const float SparedBefore = HealthOf(Spared);

	// THE BRAIN LANDS IT AT ITS OWN TIME, through his tick, as in play.
	Scene.WindUp(Scene.Player);
	Advance(Scene.World, Boss, 2.9f);
	TestEqual(TEXT("**at 2.9 s it has not fired**"), Boss->VolleysFired(), 0);
	TestEqual(TEXT("**and nobody is struck**"), HealthOf(Scene.Player), PlayerBefore);
	Advance(Scene.World, Boss, 0.15f);
	if (!TestEqual(TEXT("**by 3.05 s it has fired**"), Boss->VolleysFired(), 1))
	{
		return false;
	}
	TestFalse(TEXT("**its warning is over**"), Boss->IsVolleyWarning());
	TestEqual(TEXT("**it caught the two in its quarters**"), Boss->LastVolleyCaught(), 2);
	TestEqual(TEXT("**the one in a spared quarter is not struck**"), HealthOf(Spared), SparedBefore);
	const float Expected = WhatABlowTakes(Boss, Spared, 1200.0f);
	TestTrue(TEXT("CONTROL: a 1200 blow does something"), Expected > 0.0f);
	TestEqual(TEXT("**the player took 1200% of his hit**"), PlayerBefore - HealthOf(Scene.Player), Expected, 0.5f);
	TestEqual(TEXT("**the one opposite took the same**"), OppositeBefore - HealthOf(Opposite), Expected, 0.5f);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordTheVolleyIsCrossed,
	"Cataclysm.Warlord.APlayerWhoCrossesAPathDuringTheVolleysWarningTakesNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordTheVolleyIsCrossed::RunTest(const FString&)
{
	using namespace CataclysmWarlordTest;
	FVolleyScene Scene;
	if (!Scene.MakeVolley(*this))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Scene.World); };
	Warlord_t* Boss = Scene.Boss;
	const float Before = HealthOf(Scene.Player);
	Scene.WindUp(Scene.Player);
	// ACROSS THE EAST PATH, FROM EAST-SOUTH INTO EAST-NORTH, while he points.
	Scene.Player->SetActorLocation(Scene.Standing + IntoEastNorth);
	Scene.Land(Scene.Player);
	TestEqual(TEXT("CONTROL: it fired"), Boss->VolleysFired(), 1);
	TestTrue(TEXT("**on the quarters marked as he pointed, not where the player went**"),
			 Boss->VolleyFirstQuarter() == ECataclysmArenaQuarter::EastSouth);
	TestEqual(TEXT("**it caught nobody**"), Boss->LastVolleyCaught(), 0);
	TestEqual(TEXT("**the player took nothing**"), HealthOf(Scene.Player), Before);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordTheSectionsStand,
	"Cataclysm.Warlord.TheTwoSectionsOverTheMarkedQuartersStandForTheWarningAndSitWhenItFires",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordTheSectionsStand::RunTest(const FString&)
{
	using namespace CataclysmWarlordTest;
	FVolleyScene Scene;
	if (!Scene.MakeVolley(*this))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Scene.World); };
	ACataclysmArenaStands* OverPlayer = Scene.Floor->StandsOver(ECataclysmArenaQuarter::EastSouth);
	ACataclysmArenaStands* OverOpposite = Scene.Floor->StandsOver(ECataclysmArenaQuarter::WestNorth);
	ACataclysmArenaStands* OverSpared = Scene.Floor->StandsOver(ECataclysmArenaQuarter::EastNorth);
	ACataclysmArenaStands* OverOther = Scene.Floor->StandsOver(ECataclysmArenaQuarter::WestSouth);
	if (!TestNotNull(TEXT("set-up: the section over east-south"), OverPlayer)
		|| !TestNotNull(TEXT("set-up: over west-north"), OverOpposite)
		|| !TestNotNull(TEXT("set-up: over east-north"), OverSpared)
		|| !TestNotNull(TEXT("set-up: over west-south"), OverOther))
	{
		return false;
	}
	TestEqual(TEXT("CONTROL: before he points, none stands"), Scene.SectionsStanding(), 0);
	Scene.WindUp(Scene.Player);
	TestTrue(TEXT("**the section over the player's quarter stands**"), OverPlayer->IsStanding());
	TestTrue(TEXT("**and the section opposite**"), OverOpposite->IsStanding());
	TestEqual(TEXT("**and no other**"), Scene.SectionsStanding(), 2);

	// THEY RISE OVER 0.4 s: their bodies' feet go up by the 60 cm they were sunk.
	const TArray<USkeletalMeshComponent*> Bodies = OverPlayer->Bodies();
	if (!TestEqual(TEXT("set-up: three bodies in it"), Bodies.Num(), 3))
	{
		return false;
	}
	const double SeatedZ = Bodies[0]->GetComponentLocation().Z;
	OverPlayer->Tick(0.2f);
	TestEqual(TEXT("**half risen at 0.2 s**"), OverPlayer->RaisedFraction(), 0.5f, 0.001f);
	OverPlayer->Tick(0.2f);
	TestEqual(TEXT("**risen at 0.4 s**"), OverPlayer->RaisedFraction(), 1.0f, 0.001f);
	TestEqual(TEXT("**its bodies stood up 60 cm**"), Bodies[0]->GetComponentLocation().Z - SeatedZ, 60.0, 0.5);

	Scene.Land(Scene.Player);
	TestEqual(TEXT("**when it fires, every section sits**"), Scene.SectionsStanding(), 0);
	TestEqual(TEXT("**the two stood once each**"), OverPlayer->TimesStood() + OverOpposite->TimesStood(), 2);
	TestEqual(TEXT("**the other two never stood**"), OverSpared->TimesStood() + OverOther->TimesStood(), 0);
	OverPlayer->Tick(0.4f);
	TestEqual(TEXT("**and its bodies sink again**"), OverPlayer->RaisedFraction(), 0.0f, 0.001f);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordTheVolleyIsSeenToLand,
	"Cataclysm.Warlord.WhenTheVolleyFiresItsQuartersLoseTheirFillTheirEdgeIsLitFor0Point15SAndTheGroundIsThrownUp",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordTheVolleyIsSeenToLand::RunTest(const FString&)
{
	using namespace CataclysmWarlordTest;
	FVolleyScene Scene;
	if (!Scene.MakeVolley(*this))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Scene.World); };
	Warlord_t* Boss = Scene.Boss;
	Scene.WindUp(Scene.Player);
	ACataclysmTelegraphMarker* Warning = Boss->VolleyMarker();
	if (!TestNotNull(TEXT("set-up: the warning shows"), Warning))
	{
		return false;
	}
	TestTrue(TEXT("CONTROL: the warning has not landed"), Warning->LandedColourHex.IsEmpty());
	TestTrue(TEXT("CONTROL: and its fill is drawn"), Warning->IsFillShown());
	TestEqual(TEXT("CONTROL: and no ground is thrown up yet"), Boss->LastStruckPlaces(), 0);
	Scene.Land(Scene.Player);
	ACataclysmTelegraphMarker* Landed = Boss->VolleyMarker();
	if (!TestNotNull(TEXT("**the marked quarters still show as it lands**"), Landed))
	{
		return false;
	}
	TestTrue(TEXT("**the same two quarters**"), Landed->ReachAreaCovers(OnTheSand(Scene, IntoEastSouth))
		&& Landed->ReachAreaCovers(OnTheSand(Scene, IntoWestNorth))
		&& !Landed->ReachAreaCovers(OnTheSand(Scene, IntoEastNorth)));
	// NOTHING IS LAID OVER THE GROUND. Until 2026-12-30 the two quarters were painted whole, pale yellow, for 0.4 s; the owner,
	// of that fight: "the telegraph textures were tearing and weird looking".
	TestFalse(TEXT("**their fill is gone at once**"), Landed->IsFillShown());
	TestEqual(TEXT("**the bright line of their edge is lit pale yellow, apart from the warning's red**"), Landed->LandedColourHex,
			  FString(TEXT("FFE680")));
	TestEqual(TEXT("**for 0.15 s**"), Landed->GetLifeSpan(), 0.15f, 0.01f);

	// AND THE GROUND IS THROWN UP OVER BOTH QUARTERS: three bearings in each, two places on each.
	TestEqual(TEXT("**stone chips and dust in twelve places**"), Boss->LastStruckPlaces(), 12);
	const TArray<FVector> Places = Warlord_t::StruckPlaces(
		Scene.Centre, Warlord_t::VolleyReachByRay(Scene.Floor->ColosseumShape(), ECataclysmArenaQuarter::EastSouth,
												  ECataclysmArenaQuarter::WestNorth), 0.0f);
	int32 InEastSouth = 0;
	int32 InWestNorth = 0;
	for (const FVector& Place : Places)
	{
		const ECataclysmArenaQuarter In = Scene.Floor->ColosseumShape().QuarterOf(Place);
		InEastSouth += In == ECataclysmArenaQuarter::EastSouth;
		InWestNorth += In == ECataclysmArenaQuarter::WestNorth;
		TestTrue(TEXT("**each on ground the Volley struck**"), Landed->ReachAreaCovers(Place));
	}
	TestEqual(TEXT("**six of them in the one quarter**"), InEastSouth, 6);
	TestEqual(TEXT("**and six in the other**"), InWestNorth, 6);
	TestTrue(TEXT("no area, no places"), Warlord_t::StruckPlaces(Scene.Centre, TArray<float>(), 0.0f).IsEmpty());
	// KINGSFALL'S SAND LEAVES THE STONE OUT: every place lies beyond its 4.7 m.
	const TArray<FVector> SandPlaces = Warlord_t::StruckPlaces(
		Scene.Centre, Warlord_t::KingsfallReachByRay(Scene.Floor->ColosseumShape()), Warlord_t::KingsfallStoneRadiusCm);
	TestEqual(TEXT("**all the sand: twenty-four places**"), SandPlaces.Num(), 24);
	for (const FVector& Place : SandPlaces)
	{
		TestTrue(TEXT("**none on the stone**"), FVector::Dist2D(Place, Scene.Centre) > Warlord_t::KingsfallStoneRadiusCm);
	}
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordTheVolleyIsDropped,
	"Cataclysm.Warlord.ADroppedVolleyLeavesNoMarkerAndNoSectionStanding",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordTheVolleyIsDropped::RunTest(const FString&)
{
	using namespace CataclysmWarlordTest;
	FVolleyScene Scene;
	if (!Scene.MakeVolley(*this))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Scene.World); };
	Warlord_t* Boss = Scene.Boss;
	Scene.WindUp(Scene.Player);
	TestEqual(TEXT("CONTROL: two sections stand"), Scene.SectionsStanding(), 2);
	TestNotNull(TEXT("CONTROL: the warning shows"), Boss->VolleyMarker());
	// THE BRAIN GIVES THE WIND-UP UP, as a stun or a fear makes it.
	Scene.Brain->WindingUpAbility = INDEX_NONE;
	Advance(Scene.World, Boss, 0.05f);
	TestFalse(TEXT("**the warning is over**"), Boss->IsVolleyWarning());
	TestNull(TEXT("**its marker is gone**"), Boss->VolleyMarker());
	TestEqual(TEXT("**no section stands**"), Scene.SectionsStanding(), 0);
	TestEqual(TEXT("**and nothing fired**"), Boss->VolleysFired(), 0);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordTheStandsAreRaised,
	"Cataclysm.Warlord.TheColosseumHasFourSectionsOfStandsWhoseEndsMeetTheWallNoFurtherWestThan12MAndNoOtherFloorHasAny",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordTheStandsAreRaised::RunTest(const FString&)
{
	using namespace CataclysmWarlordTest;
	UWorld* World = nullptr;
	ACataclysmDungeonFloor* Floor = BuildTheColosseum(*this, World);
	ON_SCOPE_EXIT { TearDown(World); };
	if (!Floor)
	{
		return false;
	}
	const FCataclysmColosseumShape Shape = Floor->ColosseumShape();
	const TArray<ACataclysmArenaStands*> Sections = Floor->Stands();
	if (!TestEqual(TEXT("**four sections**"), Sections.Num(), 4))
	{
		return false;
	}
	for (const ECataclysmArenaQuarter Quarter : {ECataclysmArenaQuarter::EastNorth, ECataclysmArenaQuarter::EastSouth,
												 ECataclysmArenaQuarter::WestNorth, ECataclysmArenaQuarter::WestSouth})
	{
		TestNotNull(FString::Printf(TEXT("**one over %s**"), FCataclysmColosseumShape::QuarterName(Quarter)),
					Floor->StandsOver(Quarter));
	}
	ACataclysmArenaStands* WestSouth = Floor->StandsOver(ECataclysmArenaQuarter::WestSouth);
	ACataclysmArenaStands* WestNorth = Floor->StandsOver(ECataclysmArenaQuarter::WestNorth);
	ACataclysmArenaStands* EastSouth = Floor->StandsOver(ECataclysmArenaQuarter::EastSouth);
	if (!WestSouth || !WestNorth || !EastSouth)
	{
		return false;
	}
	TestEqual(TEXT("**the west-south section stops at 120 degrees, 12 m west of the centre on the wall**"),
			  WestSouth->ToDegrees(), 120.0f, 0.01f);
	TestEqual(TEXT("**the west-north section starts at 240 degrees**"), WestNorth->FromDegrees(), 240.0f, 0.01f);
	TestEqual(TEXT("CONTROL: an eastern section runs its whole quarter, 0 to 90"),
			  EastSouth->ToDegrees() - EastSouth->FromDegrees(), 90.0f, 0.01f);

	int32 Bodies = 0;
	double Westmost = TNumericLimits<double>::Max();
	for (ACataclysmArenaStands* Section : Sections)
	{
		for (USkeletalMeshComponent* Body : Section->Bodies())
		{
			++Bodies;
			const FVector At = Body->GetComponentLocation() - Shape.Centre;
			const double Outside = FMath::Square(At.X / (Shape.HalfLengthCm + 200.0))
				+ FMath::Square(At.Y / (Shape.HalfWidthCm + 200.0));
			TestTrue(FString::Printf(TEXT("**a body in %s stands outside the wall's outer face**"),
									 FCataclysmColosseumShape::QuarterName(Section->Over())),
					 Outside > 1.0);
			TestTrue(TEXT("**its feet are near the wall's top, sunk while seated**"),
					 FMath::IsNearlyEqual(At.Z, 400.0 - 60.0, 1.0));
			Westmost = FMath::Min(Westmost, At.X);
		}
		const FProcMeshSection* Bank =
			Cast<UProceduralMeshComponent>(Section->GetRootComponent())
				? Cast<UProceduralMeshComponent>(Section->GetRootComponent())->GetProcMeshSection(0)
				: nullptr;
		if (TestNotNull(TEXT("set-up: its bank was built"), Bank))
		{
			for (const FProcMeshVertex& Vertex : Bank->ProcVertexBuffer)
			{
				Westmost = FMath::Min(Westmost, Vertex.Position.X + Section->GetActorLocation().X - Shape.Centre.X);
			}
		}
	}
	TestEqual(TEXT("**twelve bodies: three a section**"), Bodies, 12);
	// "NONE ON THE WALL WEST OF 12 m WEST OF THE CENTRE": where each western section meets the wall's inner face.
	const double EndX = Shape.HalfLengthCm * FMath::Cos(FMath::DegreesToRadians(static_cast<double>(WestSouth->ToDegrees())));
	TestEqual(TEXT("**the western sections meet the wall 12 m west of the centre**"), EndX, -1200.0, 0.5);
	// ITS BACK LEANS OUT WITH THE WALL'S CURVE, so its far corner is further west than where it meets the wall: reported,
	// and recorded in the decisions entry as a judgement of slice L2.
	AddInfo(FString::Printf(TEXT("STANDS: the westmost point of any section is %.0f cm west of the centre"), -Westmost));
	TestTrue(TEXT("**and no part of a section reaches the west great gate's end of the oval**"),
			 Westmost > -Shape.HalfLengthCm);

	// CONTROL: ANOTHER LAYOUT ON THE SAME FLOOR HAS NONE, and the colosseum's are gone.
	TArray<TWeakObjectPtr<ACataclysmArenaStands>> Before;
	for (ACataclysmArenaStands* Section : Sections)
	{
		Before.Add(Section);
	}
	FCataclysmFloorRequest Request;
	Request.DungeonSeed = 1;
	Request.FloorNumber = 1;
	Request.Layout = ECataclysmFloorLayout::CataclysmBossRoom;
	if (TestTrue(TEXT("set-up: the round boss room builds on the same floor"),
				 Floor->Build(FCataclysmFloorGenerator::Generate(Request))))
	{
		TestEqual(TEXT("**the round room has no stands**"), Floor->Stands().Num(), 0);
		int32 StillStanding = 0;
		for (const TWeakObjectPtr<ACataclysmArenaStands>& Section : Before)
		{
			StillStanding += IsValid(Section.Get()) ? 1 : 0;
		}
		TestEqual(TEXT("**and the colosseum's four were destroyed**"), StillStanding, 0);
	}
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordTheStandsAreScenery,
	"Cataclysm.Warlord.TheStandsAreNoTargetBlockNothingAndDrawTheWarArchersBody",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordTheStandsAreScenery::RunTest(const FString&)
{
	using namespace CataclysmWarlordTest;
	FVolleyScene Scene;
	if (!Scene.MakeVolley(*this))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Scene.World); };
	ACataclysmArenaStands* Section = Scene.Floor->StandsOver(ECataclysmArenaQuarter::EastSouth);
	if (!TestNotNull(TEXT("set-up: a section"), Section))
	{
		return false;
	}
	const UPrimitiveComponent* Bank = Cast<UPrimitiveComponent>(Section->GetRootComponent());
	if (!TestNotNull(TEXT("set-up: its bank"), Bank))
	{
		return false;
	}
	TestTrue(TEXT("**its bank collides with nothing**"), Bank->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
	TestFalse(TEXT("**and plays no part in navigation**"), Bank->CanEverAffectNavigation());
	for (USkeletalMeshComponent* Body : Section->Bodies())
	{
		TestTrue(TEXT("**each body collides with nothing**"), Body->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
	}
	// NOT A TARGET: a search for the player's enemies round a body finds the Warlord's army in the stands nowhere.
	const FVector BodyAt = Section->Bodies()[0]->GetComponentLocation();
	const TArray<AActor*> Found = UCataclysmTargeting::FindEnemiesInSphere(Scene.World, Scene.Player, BodyAt, 500.0f);
	TestFalse(TEXT("**the player's search finds no section**"), Found.ContainsByPredicate([](const AActor* One)
	{
		return One && One->IsA<ACataclysmArenaStands>();
	}));
	const TArray<AActor*> Everyone =
		UCataclysmTargeting::FindEnemiesInSphere(Scene.World, Scene.Player, Scene.Centre, 3000.0f);
	TestTrue(TEXT("CONTROL: the same search round the centre finds the Warlord"), Everyone.Contains(Scene.Boss));

	TestEqual(TEXT("**seated on the War Archer's idle**"), FString(ACataclysmArenaStands::SeatedClipName),
			  FString(TEXT("idle")));
	TestEqual(TEXT("**standing with its bow drawn**"), FString(ACataclysmArenaStands::StandingClipName),
			  FString(TEXT("RMB_Drawback")));
	USkeletalMeshComponent* First = Section->Bodies()[0];
	if (!First->GetSkeletalMeshAsset())
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the ParagonSparrow pack is absent, so the stands' bodies and "
														 "the Warlord's pointing clip are not checked"));
		return true;
	}
	TestEqual(TEXT("**each body wears the War Archer's Sparrow skin**"), First->GetSkeletalMeshAsset()->GetPathName(),
			  FString(ACataclysmArcherCharacter::BodyMeshPathInUse));
	Scene.WindUp(Scene.Player);
	TestNotNull(TEXT("**standing, it plays a clip**"), First->GetSingleNodeInstance());
	TestTrue(TEXT("**the Warlord points his sword on his pointing clip**"),
			 Scene.Boss->LastPlayedAnimation && Scene.Boss->LastPlayedAnimation->GetName() == Warlord_t::VolleyClipName);
	return true;
}

// --------------------------------------------------------------------------
// Slice L3: Reforged, his second and third lives (the proposal's row 8), and the Siege Standards (row 6)
// --------------------------------------------------------------------------

namespace CataclysmWarlordTest
{
	/** A blow no defence changes, the size of `Damage`. */
	static void KillIt(AActor* Attacker, AActor* Victim)
	{
		FCataclysmHitDelivery Delivery;
		Delivery.bCannotCriticallyStrike = true;
		Delivery.bCannotBeEvaded = true;
		Delivery.bCannotBeMitigated = true;
		UCataclysmSkillEffects::ApplyDirectDamage(Attacker, Victim, 1.0e9f, Delivery);
	}

	/** The colosseum, the Warlord at its centre, the player 8 m by 6 m into the east-south quarter, and his brain on it. */
	struct FReforgedScene : FVolleyScene
	{
		float Max = 0.0f;

		bool MakeReforged(FAutomationTestBase& Test)
		{
			if (!MakeVolley(Test))
			{
				return false;
			}
			Brain->CurrentTarget = Player;
			Player->GetAbilitySystemComponent()->SetNumericAttributeBase(
				UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
			Max = MaxHealthOf(Boss);
			return Test.TestTrue(TEXT("set-up: he has a maximum health"), Max > 0.0f);
		}

		/** Into his second life, or his third. */
		void Into(int32 Life) { WoundTo(Boss, Max * (Life >= 3 ? 0.32f : 0.65f)); }

		/** A tenth of a second at a time, for `Seconds`. */
		void Run(float Seconds)
		{
			const int32 Steps = FMath::RoundToInt(Seconds / 0.1f);
			for (int32 Step = 0; Step < Steps; ++Step)
			{
				Advance(World, Boss, 0.1f);
			}
		}

		/** The quarter each standard stands in, by `QuarterOf`. */
		TArray<ECataclysmArenaQuarter> QuartersOfTheStandards() const
		{
			TArray<ECataclysmArenaQuarter> Quarters;
			for (const TWeakObjectPtr<ACataclysmEnemyCharacter>& Standard : Boss->Standards())
			{
				if (Standard.IsValid())
				{
					Quarters.Add(Floor->ColosseumShape().QuarterOf(Standard->GetActorLocation()));
				}
			}
			return Quarters;
		}
	};
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordReforgedLeapsAndTurnsToStone,
	"Cataclysm.Warlord.ReforgedLeapsToTheCentreIn1Point267SThenIsGreyStoneFor4Point4STaking90PercentLessForAllOfIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordReforgedLeapsAndTurnsToStone::RunTest(const FString&)
{
	using namespace CataclysmWarlordTest;
	FReforgedScene Scene;
	if (!Scene.MakeReforged(*this))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Scene.World); };
	Warlord_t* Boss = Scene.Boss;
	// HE STANDS 6 m WEST OF THE CENTRE when his first life ends.
	Boss->SetActorLocation(Scene.Standing + FVector(-600.0f, 0.0f, 0.0f));
	const float Guarded = Warlord_t::GuardDamageTakenShare(Boss->GuardHeld());
	TestEqual(TEXT("CONTROL: in his first life he takes his Guard's share"), Boss->DamageTakenShareFromItsOwnMechanics(),
			  Guarded, 0.0001f);
	TestEqual(TEXT("CONTROL: no Reforged yet"), Boss->ReforgedBegun(), 0);

	Scene.Into(2);
	TestEqual(TEXT("set-up: at 65% he is in his second life"), Boss->CurrentPhase(), 2);
	TestEqual(TEXT("**his change of life lasts the leap and the stone, 5.667 s**"), Boss->PhaseChangeLengthSeconds(),
			  5.667f, 0.001f);
	TestTrue(TEXT("**he leaps**"), Boss->IsLeaping());
	TestEqual(TEXT("**to the colosseum's centre**"), FVector::Dist2D(Boss->ReforgeCentre(), Scene.Centre), 0.0, 1.0);
	TestEqual(TEXT("**taking 90% less while he leaps**"), Boss->DamageTakenShareFromItsOwnMechanics(), 0.1f * Guarded,
			  0.0001f);

	Advance(Scene.World, Boss, 0.6335f);
	TestEqual(TEXT("**half way through the leap he is half way along the line**"),
			  FVector::Dist2D(Boss->GetActorLocation(), Scene.Centre), 300.0, 5.0);
	TestFalse(TEXT("CONTROL: and not stone yet"), Boss->IsStone());
	Advance(Scene.World, Boss, 0.64f);
	TestFalse(TEXT("**after 1.267 s the leap is over**"), Boss->IsLeaping());
	TestEqual(TEXT("**he stands on the centre**"), FVector::Dist2D(Boss->GetActorLocation(), Scene.Centre), 0.0, 1.0);
	TestTrue(TEXT("**and is stone**"), Boss->IsStone());
	TestTrue(TEXT("**every material he wears is the stone**"), Boss->StoneMaterialSlots() > 0);
	// THE STONE IS WHOLE WHILE HE CROUCHES AND BREAKS IN ITS LAST SECOND (the coordinating session, 2026-12-30): its
	// cracks widen and an ember smoulders in them, by the one number the game tells it.
	UMaterialInstanceDynamic* const Worn = Boss->StoneWorn();
	if (TestNotNull(TEXT("**he wears one stone, which can be told how far it is broken**"), Worn))
	{
		TestEqual(TEXT("**whole as he turns to it**"), Worn->K2_GetScalarParameterValue(Warlord_t::StoneBreaksParameter),
				  0.0f);
	}
	TestEqual(TEXT("**taking 90% less while he is stone**"), Boss->DamageTakenShareFromItsOwnMechanics(),
			  0.1f * Guarded, 0.0001f);

	Scene.Run(2.0f);
	if (Worn)
	{
		TestEqual(TEXT("**whole still while he crouches, 2 s into the stone**"),
				  Worn->K2_GetScalarParameterValue(Warlord_t::StoneBreaksParameter), 0.0f);
	}
	Scene.Run(2.3f);
	TestTrue(TEXT("CONTROL: 5.57 s in, he is still stone"), Boss->IsStone());
	TestTrue(TEXT("CONTROL: and still changing life"), Boss->IsChangingPhase());
	if (Worn)
	{
		const float Broken = Worn->K2_GetScalarParameterValue(Warlord_t::StoneBreaksParameter);
		TestTrue(*FString::Printf(TEXT("**4.3 s into the stone it is told it is about nine tenths broken (%.3f)**"), Broken),
				 Broken > 0.75f && Broken < 1.0f);
	}
	Scene.Run(0.2f);
	TestFalse(TEXT("**after 4.4 s of stone he breaks out**"), Boss->IsStone());
	TestEqual(TEXT("**in his own materials again**"), Boss->StoneMaterialSlots(), 0);
	TestNull(TEXT("**and wears no stone**"), Boss->StoneWorn());
	TestFalse(TEXT("**his change of life is over**"), Boss->IsChangingPhase());
	TestEqual(TEXT("**and he takes his Guard's share again**"), Boss->DamageTakenShareFromItsOwnMechanics(),
			  Warlord_t::GuardDamageTakenShare(Boss->GuardHeld()), 0.0001f);
	TestEqual(TEXT("**one Reforged**"), Boss->ReforgedBegun(), 1);
	if (Boss->GetMesh() && Boss->GetMesh()->GetSkeletalMeshAsset() && Boss->LeapClip() && Boss->StoneClip())
	{
		TestEqual(TEXT("**his leap is Greystone's Ability_E**"), Boss->LeapClip()->GetName(), FString(Warlord_t::LeapClipName));
		TestEqual(TEXT("**his stone is Greystone's ultimate**"), Boss->StoneClip()->GetName(),
				  FString(Warlord_t::StoneClipName));
	}
	else
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the ParagonGreystone pack is absent, so his leap and stone clips "
														  "are not checked"));
	}
	return true;
}

// --------------------------------------------------------------------------

/**
 * A SECOND REFORGED THAT BEGINS WHILE HE IS STILL STONE CROUCHES IN WHOLE STONE. Until 2026-12-30 he kept the first one's,
 * cracked and glowing: his health need only fall under 33% before he breaks out of it.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordSecondReforgedStoneIsWhole,
	"Cataclysm.Warlord.ReforgedAgainWhileHisStoneIsBreakingHeCrouchesInWholeStone",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordSecondReforgedStoneIsWhole::RunTest(const FString&)
{
	using namespace CataclysmWarlordTest;
	FReforgedScene Scene;
	if (!Scene.MakeReforged(*this))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Scene.World); };
	Warlord_t* Boss = Scene.Boss;
	const auto Broken = [Boss]()
	{
		UMaterialInstanceDynamic* const Worn = Boss->StoneWorn();
		return Worn ? Worn->K2_GetScalarParameterValue(Warlord_t::StoneBreaksParameter) : -1.0f;
	};
	Scene.Into(2);
	Scene.Run(5.4f);
	TestTrue(TEXT("set-up: 4.1 s into the first stone he is stone"), Boss->IsStone());
	TestTrue(*FString::Printf(TEXT("CONTROL: and it is breaking (%.3f)"), Broken()), Broken() > 0.5f);

	Scene.Into(3);
	TestTrue(TEXT("set-up: at 32% he leaps again"), Boss->IsLeaping());
	Scene.Run(1.5f);
	TestEqual(TEXT("set-up: it is his second Reforged"), Boss->ReforgedBegun(), 2);
	TestTrue(TEXT("set-up: and he is stone again"), Boss->IsStone());
	TestEqual(TEXT("**the stone he crouches in is whole**"), Broken(), 0.0f);
	Scene.Run(3.9f);
	TestTrue(*FString::Printf(TEXT("**and it breaks in its own last second (%.3f)**"), Broken()), Broken() > 0.5f);
	Scene.Run(0.5f);
	TestNull(TEXT("**and he is out of it when he breaks out**"), Boss->StoneWorn());
	TestEqual(TEXT("**in his own materials**"), Boss->StoneMaterialSlots(), 0);
	return true;
}

// --------------------------------------------------------------------------

/**
 * REFORGED'S LEAP PUTS HIM ON ITS LINE IN EVERY FRAME, and until 2026-12-30 it did not end a slide: one that was under
 * way as he leapt, or that a drag began while he was in the air (the owner's Snatch struck him 101 times in that fight),
 * drew his body beside the line while the rules had him on it. Found by the second reader of the War boss's fault.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordReforgedsLeapEndsASlide,
	"Cataclysm.Warlord.OnReforgedsLeapHisDrawnBodyIsOnTheLineWithHimWhateverDragsHimMeanwhile",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordReforgedsLeapEndsASlide::RunTest(const FString&)
{
	using namespace CataclysmWarlordTest;
	FReforgedScene Scene;
	if (!Scene.MakeReforged(*this))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Scene.World); };
	Warlord_t* Boss = Scene.Boss;
	if (!TestNotNull(TEXT("set-up: he has a mesh component"), Boss->GetMesh()))
	{
		return false;
	}
	const FVector Hangs = Boss->GetMesh()->GetRelativeLocation();
	Boss->SetActorLocation(Scene.Standing + FVector(-600.0f, 0.0f, 0.0f));

	// DRAGGED 3 M JUST BEFORE HIS FIRST LIFE ENDS: his body is seen where he stood and follows.
	const FVector Stood = Boss->GetActorLocation();
	Boss->SetActorLocation(Stood + FVector(0.0f, 300.0f, 0.0f));
	FCataclysmBodySlide::From(Boss, Stood);
	TestEqual(TEXT("CONTROL: a slide of 3 m is under way"),
			  Boss->GetActorTransform().TransformVector(FCataclysmBodySlide::OffsetNow(Boss)).Size(), 300.0, 1.0);
	Scene.Into(2);
	TestTrue(TEXT("set-up: he leaps"), Boss->IsLeaping());
	Advance(Scene.World, Boss, 0.05f);
	TestTrue(TEXT("**the first frame of the leap ends the slide**"), FCataclysmBodySlide::OffsetNow(Boss).IsZero());
	TestTrue(TEXT("**and his body hangs on his capsule where it always does**"),
			 FVector::Dist(Boss->GetMesh()->GetRelativeLocation(), Hangs) < 0.01);

	// AND DRAGGED AGAIN IN THE AIR: the leap puts him back on its line, and his body with him.
	const FVector InTheAir = Boss->GetActorLocation();
	Boss->SetActorLocation(InTheAir + FVector(0.0f, 300.0f, 0.0f));
	FCataclysmBodySlide::From(Boss, InTheAir);
	TestFalse(TEXT("CONTROL: a second slide is under way"), FCataclysmBodySlide::OffsetNow(Boss).IsZero());
	Advance(Scene.World, Boss, 0.05f);
	TestTrue(TEXT("**the next frame of the leap ends that one too**"), FCataclysmBodySlide::OffsetNow(Boss).IsZero());
	TestTrue(TEXT("**his body on his capsule**"), FVector::Dist(Boss->GetMesh()->GetRelativeLocation(), Hangs) < 0.01);
	// A TENTH OF A SECOND OF 1.267 ALONG THE LINE from where he stood as his life ended to the centre.
	const FVector OnTheLine = FMath::Lerp(Stood + FVector(0.0f, 300.0f, 0.0f), Scene.Centre, 0.1 / 1.267);
	TestEqual(TEXT("**and he on the line to the centre again, not 3 m beside it**"),
			  FVector::Dist2D(Boss->GetActorLocation(), OnTheLine), 0.0, 5.0);
	return true;
}

// --------------------------------------------------------------------------

/**
 * THE OWNER, 2026-12-27, of War's last boss in tier 4: "he glitched out and went invisible". The stone's clip is Greystone's
 * leap into the sky: its root is 39 m up from 1.6 s to 3.3 s. Played whole, his body left the screen 1.5 s into every stone,
 * and a body out of sight for a second was not brought up to date again. The stone now holds the crouch the clip begins
 * with and plays its last second, and nothing between.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordTheStoneNeverPlaysTheLeapIntoTheSky,
	"Cataclysm.Warlord.AsStoneHeHoldsHisCrouchThenRisesOnTheClipsLastSecondAndItsLeapIntoTheSkyIsNeverPlayed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordTheStoneNeverPlaysTheLeapIntoTheSky::RunTest(const FString&)
{
	using namespace CataclysmWarlordTest;
	TestEqual(TEXT("**the crouch is held from 1.3 s of the stone**"), Warlord_t::StoneClipHoldAtSeconds, 1.3f);
	TestEqual(TEXT("**he rises for the stone's last second**"), Warlord_t::StoneRiseSeconds, 1.0f);
	TestEqual(TEXT("**on the last second of a clip 4.367 s long**"), Warlord_t::StoneClipRisesFromSeconds(4.367f), 3.367f, 0.0001f);
	TestEqual(TEXT("a clip shorter than that is played from its beginning"), Warlord_t::StoneClipRisesFromSeconds(0.5f), 0.0f);

	FReforgedScene Scene;
	if (!Scene.MakeReforged(*this))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Scene.World); };
	Warlord_t* Boss = Scene.Boss;
	USkeletalMeshComponent* const Body = Boss->GetMesh();
	const UAnimSequence* const Clip = Boss->StoneClip();
	const bool bPack = Body && Body->GetSkeletalMeshAsset() && Clip;
	const auto Position = [Body]() { return UCataclysmCreatureAnimInstance::OneShotPosition(Body); };

	Scene.Into(2);
	Scene.Run(1.3f);
	TestTrue(TEXT("set-up: the leap is over and he is stone"), Boss->IsStone());
	TestFalse(TEXT("CONTROL: the pose is not held as the stone begins"), Boss->IsStoneHeld());
	Scene.Run(1.2f);
	TestFalse(TEXT("CONTROL: nor 1.23 s into it"), Boss->IsStoneHeld());
	Scene.Run(0.1f);
	TestTrue(TEXT("**1.33 s into the stone his pose is held**"), Boss->IsStoneHeld());
	TestFalse(TEXT("CONTROL: he does not rise yet"), Boss->IsRisingFromTheStone());
	if (bPack)
	{
		TestEqual(TEXT("**at 1.3 s of the clip, the crouch**"), Position(), 1.3f, 0.001f);
	}
	Scene.Run(2.0f);
	TestTrue(TEXT("**3.33 s into the stone it is held still**"), Boss->IsStoneHeld());
	TestEqual(TEXT("CONTROL: no stone has fallen off him"), Boss->TimesStoneFellOff(), 0);
	if (bPack)
	{
		TestEqual(TEXT("**and the clip has not gone on**"), Position(), 1.3f, 0.001f);
	}
	Scene.Run(0.1f);
	TestTrue(TEXT("**for the last second he rises**"), Boss->IsRisingFromTheStone());
	TestFalse(TEXT("**the pose is let go**"), Boss->IsStoneHeld());
	TestEqual(TEXT("**the stone cracks and chips of it fall off him**"), Boss->TimesStoneFellOff(), 1);
	TestTrue(TEXT("**he is stone still, and wears it**"), Boss->IsStone() && Boss->StoneMaterialSlots() > 0);
	if (bPack)
	{
		TestEqual(TEXT("**on the clip's last second, past its leap**"), Position(), Clip->GetPlayLength() - 1.0f, 0.001f);
	}
	Scene.Run(0.9f);
	TestTrue(TEXT("CONTROL: 4.33 s into the stone he is stone"), Boss->IsStone());
	Scene.Run(0.1f);
	TestFalse(TEXT("**after 4.4 s he breaks out, as before**"), Boss->IsStone());
	TestEqual(TEXT("**and the rest of the stone falls off him**"), Boss->TimesStoneFellOff(), 2);
	TestFalse(TEXT("nothing is held or rising afterwards"), Boss->IsStoneHeld() || Boss->IsRisingFromTheStone());

	if (!bPack)
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the ParagonGreystone pack is absent, so neither where the stone's clip "
														  "stands nor what the clip does to his body is checked"));
		return true;
	}
	// WHAT IS PLAYED KEEPS HIS BODY WITH HIM, AND WHAT IS CUT OUT DOES NOT. The clip itself, read at sixty steps a second.
	const float Length = Clip->GetPlayLength();
	const float RisesFrom = Warlord_t::StoneClipRisesFromSeconds(Length);
	float FurthestPlayedCm = 0.0f;
	float FurthestCutCm = 0.0f;
	for (float Seconds = 0.0f; Seconds <= Length; Seconds += 1.0f / 60.0f)
	{
		const float AwayCm = CataclysmClipBody::At(*Clip, Seconds).MiddleAwayCm;
		const bool bPlayed = Seconds <= Warlord_t::StoneClipHoldAtSeconds || Seconds >= RisesFrom;
		(bPlayed ? FurthestPlayedCm : FurthestCutCm) = FMath::Max(bPlayed ? FurthestPlayedCm : FurthestCutCm, AwayCm);
	}
	TestTrue(FString::Printf(TEXT("**in what is played the middle of his bones stays within 2 m of where he was made: %.0f cm**"),
							 FurthestPlayedCm), FurthestPlayedCm < ACataclysmEnemyCharacter::BossBodyBonesAwayCm);
	TestTrue(FString::Printf(TEXT("CONTROL: what is cut out takes it more than 30 m away: %.0f cm"), FurthestCutCm),
			 FurthestCutCm > 3000.0f);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordReforgedPlantsThreeStandards,
	"Cataclysm.Warlord.ReforgedPlantsThreeSiegeStandards10MOutOneInEachQuarterButThePlayersEachHolding10PercentOfHisHealth",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordReforgedPlantsThreeStandards::RunTest(const FString&)
{
	using namespace CataclysmWarlordTest;
	FReforgedScene Scene;
	if (!Scene.MakeReforged(*this))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Scene.World); };
	Warlord_t* Boss = Scene.Boss;
	TestEqual(TEXT("CONTROL: three to plant with no Horde"), Boss->StandardsToPlant(), 3);
	Scene.Into(2);
	TestEqual(TEXT("**none rise while he leaps**"), Boss->StandardsStanding(), 0);
	Scene.Run(1.3f);
	if (!TestEqual(TEXT("**three rise as he turns to stone**"), Boss->StandardsStanding(), 3))
	{
		return false;
	}
	TArray<ECataclysmArenaQuarter> Quarters = Scene.QuartersOfTheStandards();
	TestFalse(TEXT("**none in the player's quarter, east-south**"), Quarters.Contains(ECataclysmArenaQuarter::EastSouth));
	TestTrue(TEXT("**one in each of the other three**"), Quarters.Contains(ECataclysmArenaQuarter::WestSouth)
		&& Quarters.Contains(ECataclysmArenaQuarter::WestNorth) && Quarters.Contains(ECataclysmArenaQuarter::EastNorth));
	TestEqual(TEXT("**on those quarters' middle lines: 135, 225 and 315 degrees**"),
			  FString::Printf(TEXT("%.1f %.1f %.1f"),
							  Warlord_t::StandardAngleDegrees(ECataclysmArenaQuarter::EastSouth, 0, 3),
							  Warlord_t::StandardAngleDegrees(ECataclysmArenaQuarter::EastSouth, 1, 3),
							  Warlord_t::StandardAngleDegrees(ECataclysmArenaQuarter::EastSouth, 2, 3)),
			  FString(TEXT("135.0 225.0 315.0")));
	for (const TWeakObjectPtr<ACataclysmEnemyCharacter>& Standard : Boss->Standards())
	{
		const ACataclysmSiegeStandardCharacter* Banner = Cast<ACataclysmSiegeStandardCharacter>(Standard.Get());
		if (!TestNotNull(TEXT("**each is a Siege Standard**"), Banner))
		{
			continue;
		}
		TestEqual(TEXT("**10 m from the centre**"), FVector::Dist2D(Banner->GetActorLocation(), Scene.Centre), 1000.0, 5.0);
		TestEqual(TEXT("**holding 10% of his maximum health**"), HealthOf(Banner), 0.1f * Scene.Max, 0.01f * Scene.Max);
		TestEqual(TEXT("**4 m tall**"), Banner->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() * 2.0f, 400.0f, 0.1f);
		TestTrue(TEXT("**on his side**"), Banner->GetGenericTeamId() == Boss->GetGenericTeamId());
		TestTrue(TEXT("**it pays nothing and is not saved**"), Banner->bDiesUnpaid && Banner->bRaisedByARule);
	}
	const ACataclysmSiegeStandardCharacter* First = Cast<ACataclysmSiegeStandardCharacter>(Boss->Standards()[0].Get());
	if (First && First->WearsTheBanner())
	{
		// "NO WIDER THAN 160 cm", twice what it is struck at: the bar of 2026-12-12 was drawn 64 m long (fix/warlord-play-1).
		// ITS MESHES ONLY: every character of an editor also has the engine's arrow, hidden in the game, whose box is 240 x 160 cm.
		FBox Meshes(ForceInit);
		First->ForEachComponent<UMeshComponent>(/*bIncludeFromChildActors=*/false, [&Meshes](const UMeshComponent* Mesh)
			{ Meshes += Mesh->Bounds.GetBox(); });
		const FVector Drawn = Meshes.GetSize();
		TestTrue(FString::Printf(TEXT("**it wears CastleTown's flag pole no wider than 160 cm (drawn %.0f x %.0f x %.0f)**"),
								 Drawn.X, Drawn.Y, Drawn.Z),
				 Drawn.X <= 160.0 && Drawn.Y <= 160.0);
		TestEqual(TEXT("**and 4 m tall as drawn**"), Drawn.Z, 400.0, 20.0);
	}
	else
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the CastleTown pack is absent, so the flag pole a standard "
														  "wears is not checked"));
	}
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordStandardRefusesAMeshOnItsSide,
	"Cataclysm.Warlord.ASiegeStandardWearsOnlyAMeshThatStandsSoItIsNeverDrawnWiderThan160Cm",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordStandardRefusesAMeshOnItsSide::RunTest(const FString&)
{
	using Standard_t = ACataclysmSiegeStandardCharacter;
	// THE OWNER'S PLAY OF 2026-12-12: `SM_BannerPole_01` is 80 x 5 x 5 cm, a bar on its side, drawn 6,400 cm long.
	const FBox Bar(FVector(-40.0, -2.5, -2.5), FVector(40.0, 2.5, 2.5));
	TestFalse(TEXT("**a bar 80 x 5 x 5 cm does not stand**"), Standard_t::IsUpright(Bar));
	TestEqual(TEXT("CONTROL: it would be drawn 6,400 cm wide"), Standard_t::DrawnWidthCm(Bar), 6400.0f, 1.0f);
	// THE RULED ONE: `SM_FlagPole`, 68 x 68 x 428 cm, its stored size.
	const FBox Pole(FVector(-34.0, -34.0, 0.0), FVector(34.0, 34.0, 428.0));
	TestTrue(TEXT("**a pole 68 x 68 x 428 cm stands**"), Standard_t::IsUpright(Pole));
	TestTrue(TEXT("**and is drawn no wider than 160 cm**"), Standard_t::DrawnWidthCm(Pole) <= 160.0f);
	const FBox Flat(FVector::ZeroVector, FVector(100.0, 100.0, 0.0));
	TestFalse(TEXT("**one with no height does not stand**"), Standard_t::IsUpright(Flat));

	// THE MESH THE CODE NAMES, where the pack is.
	const UStaticMesh* Named = Cast<UStaticMesh>(FSoftObjectPath(Standard_t::BannerMeshPath).TryLoad());
	if (!Named)
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the CastleTown pack is absent, so the mesh a Siege Standard "
														  "names is not measured"));
		return true;
	}
	const FBox Made = Named->GetBoundingBox();
	TestTrue(FString::Printf(TEXT("**the mesh it names stands (%.0f x %.0f x %.0f cm)**"), Made.GetSize().X,
							 Made.GetSize().Y, Made.GetSize().Z),
			 Standard_t::IsUpright(Made));
	TestTrue(FString::Printf(TEXT("**and is drawn no wider than 160 cm (%.0f)**"), Standard_t::DrawnWidthCm(Made)),
			 Standard_t::DrawnWidthCm(Made) <= 160.0f);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordStoneIsMarkedForSkeletalMeshes,
	"Cataclysm.Warlord.HisStoneIsAProjectMaterialMarkedForSkeletalMeshesSoAPackagedGameDrawsIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordStoneIsMarkedForSkeletalMeshes::RunTest(const FString&)
{
	// THE OWNER'S PLAY OF 2026-12-12: the engine's BasicShapeMaterial, unmarked, was drawn as the default material.
	const ACataclysmWarlordCharacter* Default = GetDefault<ACataclysmWarlordCharacter>();
	UMaterialInterface* Stone = Default ? Default->StoneMaterial() : nullptr;
	if (!TestNotNull(TEXT("**he has a stone material**"), Stone))
	{
		return false;
	}
	TestEqual(TEXT("**it is the one the code names**"), Stone->GetPathName(),
			  FString(ACataclysmWarlordCharacter::StoneMaterialPath));
	TestTrue(TEXT("**a project material, which can be saved with the mark, not the engine's**"),
			 Stone->GetPathName().StartsWith(TEXT("/Game/")));
	const UMaterial* Base = Stone->GetMaterial();
	TestTrue(TEXT("**marked for skeletal meshes**"), Base && Base->GetUsageByFlag(MATUSAGE_SkeletalMesh));
	// DARK GRANITE THAT BREAKS, and not the flat grey of 2026-12-12 (the coordinating session, 2026-12-30).
	float Whole = -1.0f;
	TestTrue(TEXT("**it has the number the game tells it, and is whole as made**"),
			 Stone->GetScalarParameterValue(FName(ACataclysmWarlordCharacter::StoneBreaksParameter), Whole) && Whole == 0.0f);
	TestEqual(TEXT("**the stone is whole as he turns to it**"), ACataclysmWarlordCharacter::StoneBreaksShare(0.0f), 0.0f);
	TestEqual(TEXT("**and whole until its last second begins, 3.4 s in**"), ACataclysmWarlordCharacter::StoneBreaksShare(3.4f), 0.0f,
			  0.0001f);
	TestEqual(TEXT("**half broken half way through that second**"), ACataclysmWarlordCharacter::StoneBreaksShare(3.9f), 0.5f,
			  0.0001f);
	TestEqual(TEXT("**all of it as he breaks out**"), ACataclysmWarlordCharacter::StoneBreaksShare(4.4f), 1.0f, 0.0001f);
	TestEqual(TEXT("**and no further**"), ACataclysmWarlordCharacter::StoneBreaksShare(9.0f), 1.0f);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordSwingsAtWhatIsInReach,
	"Cataclysm.Warlord.WithThePlayerOutOfReachHeSwingsHisSwordChainAtTheNearestEnemyInReachAndNothingElse",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordSwingsAtWhatIsInReach::RunTest(const FString&)
{
	using namespace CataclysmWarlordTest;
	// THE OWNER, 2026-12-12: "There's nothing wrong with a good sword swing against nearby enemies" (fix/warlord-play-1).
	FVolleyScene Scene;
	if (!Scene.MakeVolley(*this))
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
	Brain->CurrentTarget = Scene.Player;
	TestTrue(TEXT("CONTROL: only the Warlord swings at what is in reach"), Boss->SwingsAtWhatIsInReach()
		&& !GetDefault<ACataclysmEnemyCharacter>()->SwingsAtWhatIsInReach());

	// THE BASIC ATTACK ONLY, asked while his Volley is ready: at 2 m the Volley comes before the chain in his order, so
	// choosing for a swing at what is in reach must refuse it. Asked here, before the Volley is spent, because once it
	// cools nothing but the chain can be chosen in his first life, with or without the refusal (the guard proof of
	// 2026-12-12 that found this test blind to it).
	TestEqual(TEXT("CONTROL: at 2 m, with his Volley ready, he chooses the Volley"), Brain->ChooseAbility(200.0f),
			  static_cast<int32>(Warlord_t::VolleyAbility));
	Brain->bChoosingTheBasicAttackOnly = true;
	const int32 OnlyTheChain = Brain->ChooseAbility(200.0f);
	Brain->bChoosingTheBasicAttackOnly = false;
	TestEqual(TEXT("**choosing for a swing offers his sword chain and nothing else, the Volley ready**"), OnlyTheChain,
			  static_cast<int32>(Warlord_t::SwordChainAbility));

	// THE PLAYER 3.5 m OFF: beyond his 3 m chain and inside the charge's 4 m, so only the Volley reaches. He spends it.
	Scene.Player->SetActorLocation(Scene.Standing + FVector(350.0f, 0.0f, 0.0f));
	Brain->Think();
	if (!TestEqual(TEXT("set-up: at 3.5 m he winds up the Volley"), Brain->WindingUpAbility,
				   static_cast<int32>(Warlord_t::VolleyAbility)))
	{
		return false;
	}
	Brain->WindUpLandsAt = Scene.Now();
	Brain->LandWindUpIfDue();
	Scene.World->TimeSeconds += 5.0f;
	Brain->Think();
	TestEqual(TEXT("CONTROL: the Volley cooling and nobody in reach, he starts nothing"), Brain->WindingUpAbility,
			  static_cast<int32>(INDEX_NONE));

	// THE PLAYER'S OWN, 2 m BEHIND HIM, and one 5 m off: the near one is swung at, with the sword chain only.
	ACataclysmEnemyCharacter* Near = Scene.Another(FVector(-200.0f, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Far = Scene.Another(FVector(0.0f, -500.0f, 0.0f));
	if (!TestNotNull(TEXT("set-up: one near"), Near) || !TestNotNull(TEXT("set-up: one far"), Far))
	{
		return false;
	}
	TestTrue(TEXT("**the nearest in his chain's reach is the one 2 m behind him**"),
			 ACataclysmEnemyController::NearestOtherWithinBasicReach(Boss, Scene.Player) == Near);
	TestTrue(TEXT("**the player is never the one asked for**"),
			 ACataclysmEnemyController::NearestOtherWithinBasicReach(Boss, Near) != Scene.Player);
	// ASKED WITH THE PLAYER AS ITS TARGET, as `Think` asks it in his arena, where an arena boss's target is always the
	// player. In this test world nobody is player-controlled, so `Think` would take the nearest, the one 2 m off, as its
	// target and swing at it by the ordinary road.
	TestTrue(TEXT("**he starts something**"),
			 Brain->SwingAtWhatIsInReach(Boss, Scene.Player) != ECataclysmBrainAction::Idle);
	TestEqual(TEXT("**he winds up his sword chain**"), Brain->WindingUpAbility,
			  static_cast<int32>(Warlord_t::SwordChainAbility));
	TestTrue(TEXT("**on the one in reach, not the player**"), Brain->WindUpStruckInstead.Get() == Near);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordHordeAddsStandards,
	"Cataclysm.Warlord.HordeAddsOneStandardForEveryFourSpreadOverTheSameThreeQuartersAndAStandardLeftStandingStays",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordHordeAddsStandards::RunTest(const FString&)
{
	using namespace CataclysmWarlordTest;
	FReforgedScene Scene;
	if (!Scene.MakeReforged(*this))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Scene.World); };
	Warlord_t* Boss = Scene.Boss;
	// EIGHT HORDE: two more, as the fight gives them (`ContributedCreaturesPerCall`).
	Boss->ContributedCreaturesPerCall = 2;
	TestEqual(TEXT("**five to plant**"), Boss->StandardsToPlant(), 5);
	Scene.Into(2);
	Scene.Run(1.3f);
	TestEqual(TEXT("**five rise**"), Boss->StandardsStanding(), 5);
	const TArray<ECataclysmArenaQuarter> Quarters = Scene.QuartersOfTheStandards();
	TestFalse(TEXT("**still none in the player's quarter**"), Quarters.Contains(ECataclysmArenaQuarter::EastSouth));
	TestEqual(TEXT("**spread 54 degrees apart over the other three: 117, 171, 225, 279 and 333**"),
			  FString::Printf(TEXT("%.0f %.0f %.0f %.0f %.0f"),
							  Warlord_t::StandardAngleDegrees(ECataclysmArenaQuarter::EastSouth, 0, 5),
							  Warlord_t::StandardAngleDegrees(ECataclysmArenaQuarter::EastSouth, 1, 5),
							  Warlord_t::StandardAngleDegrees(ECataclysmArenaQuarter::EastSouth, 2, 5),
							  Warlord_t::StandardAngleDegrees(ECataclysmArenaQuarter::EastSouth, 3, 5),
							  Warlord_t::StandardAngleDegrees(ECataclysmArenaQuarter::EastSouth, 4, 5)),
			  FString(TEXT("117 171 225 279 333")));

	Scene.Run(4.5f);
	TestFalse(TEXT("set-up: his second life has begun"), Boss->IsChangingPhase());
	KillIt(Scene.Player, Boss->Standards()[0].Get());
	TestEqual(TEXT("set-up: one is broken"), Boss->StandardsStanding(), 4);
	Scene.Into(3);
	Scene.Run(1.3f);
	TestEqual(TEXT("**at his third life five more rise beside the four left standing**"), Boss->StandardsStanding(), 9);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordStandardsAddSalvos,
	"Cataclysm.Warlord.EachStandardStandingAddsASalvo2SAfterTheLastOnThePlayersQuarterAndTheOppositeLinedFromTheStandards",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordStandardsAddSalvos::RunTest(const FString&)
{
	using namespace CataclysmWarlordTest;
	FReforgedScene Scene;
	if (!Scene.MakeReforged(*this))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Scene.World); };
	Warlord_t* Boss = Scene.Boss;
	Scene.Into(2);
	Scene.Run(6.0f);
	if (!TestEqual(TEXT("set-up: three standards stand"), Boss->StandardsStanding(), 3))
	{
		return false;
	}
	ACataclysmEnemyCharacter* InEastNorth = Scene.Another(FVector(500.0f, -300.0f, 0.0f));
	ACataclysmEnemyCharacter* InWestSouth = Scene.Another(FVector(-500.0f, 300.0f, 0.0f));
	if (!TestNotNull(TEXT("set-up: two more he fights"), InEastNorth) || !InWestSouth)
	{
		return false;
	}

	Scene.WindUp(Scene.Player);
	Advance(Scene.World, Boss, 3.05f);
	TestEqual(TEXT("set-up: the Volley fired"), Boss->VolleysFired(), 1);
	TestTrue(TEXT("**a salvo is marked as the Volley fires**"), Boss->IsSalvoMarked());
	// THE OWNER, 2026-12-12: "Salvos aim at me (Recommended)" (fix/warlord-play-1). Until then each salvo fell on the
	// pair of quarters the last one spared, and this checked east-north and west-south here.
	TestTrue(TEXT("**on the player's quarter, east-south, and the one opposite, west-north**"),
			 Boss->SalvoFirstQuarter() == ECataclysmArenaQuarter::EastSouth
				 && Boss->SalvoSecondQuarter() == ECataclysmArenaQuarter::WestNorth);
	TestEqual(TEXT("**their two sections stand**"), Scene.SectionsStanding(), 2);
	TestEqual(TEXT("**a line from each standard to each of the two**"), Boss->SalvoLinesShown(), 6);

	const float EastNorthBefore = HealthOf(InEastNorth);
	const float PlayerBefore = HealthOf(Scene.Player);
	Advance(Scene.World, Boss, 1.9f);
	TestEqual(TEXT("CONTROL: 1.9 s on it has not fired"), Boss->SalvosFired(), 0);
	Advance(Scene.World, Boss, 0.15f);
	TestEqual(TEXT("**2.0 s after the Volley the first salvo fires**"), Boss->SalvosFired(), 1);
	TestEqual(TEXT("**it catches the player alone, the other two standing in the quarters it spared**"),
			  Boss->LastSalvoCaught(), 1);
	TestTrue(TEXT("**and it hurts the player**"), HealthOf(Scene.Player) < PlayerBefore);
	TestEqual(TEXT("CONTROL: the one in east-north is untouched"), HealthOf(InEastNorth), EastNorthBefore, 0.01f);
	TestTrue(TEXT("**the second is marked on the player's quarter again**"),
			 Boss->IsSalvoMarked() && Boss->SalvoFirstQuarter() == ECataclysmArenaQuarter::EastSouth);

	// THE PLAYER WALKS OUT while it is marked: a marked salvo stays where it was marked, and the next follows him.
	Scene.Player->SetActorLocation(Scene.Standing + FVector(700.0f, -500.0f, 0.0f));
	const float PlayerOut = HealthOf(Scene.Player);
	Advance(Scene.World, Boss, 2.05f);
	TestEqual(TEXT("**the second fires 2.0 s after the first**"), Boss->SalvosFired(), 2);
	TestEqual(TEXT("**on the quarters it was marked on, which the player has left**"), HealthOf(Scene.Player), PlayerOut,
			  0.01f);
	TestTrue(TEXT("**the third is marked on the player's new quarter, east-north**"),
			 Boss->IsSalvoMarked() && Boss->SalvoFirstQuarter() == ECataclysmArenaQuarter::EastNorth);
	Advance(Scene.World, Boss, 2.05f);
	TestTrue(TEXT("**and it catches the player there**"), HealthOf(Scene.Player) < PlayerOut);
	TestTrue(TEXT("**and the one beside the player**"), HealthOf(InEastNorth) < EastNorthBefore);
	TestEqual(TEXT("**the third**"), Boss->SalvosFired(), 3);
	TestFalse(TEXT("**and with three standards there is no fourth**"), Boss->IsSalvoMarked());
	TestEqual(TEXT("**no line is left**"), Boss->SalvoLinesShown(), 0);
	TestEqual(TEXT("**and no section stands**"), Scene.SectionsStanding(), 0);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordABrokenStandardTakesItsSalvo,
	"Cataclysm.Warlord.AStandardBrokenBeforeItsSalvoTakesThatSalvoAndItsLinesWithIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordABrokenStandardTakesItsSalvo::RunTest(const FString&)
{
	using namespace CataclysmWarlordTest;
	FReforgedScene Scene;
	if (!Scene.MakeReforged(*this))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Scene.World); };
	Warlord_t* Boss = Scene.Boss;
	Scene.Into(2);
	Scene.Run(6.0f);
	if (!TestEqual(TEXT("set-up: three standards stand"), Boss->StandardsStanding(), 3))
	{
		return false;
	}
	Scene.WindUp(Scene.Player);
	Advance(Scene.World, Boss, 3.05f);
	TestEqual(TEXT("set-up: six lines"), Boss->SalvoLinesShown(), 6);
	KillIt(Scene.Player, Boss->Standards()[0].Get());
	KillIt(Scene.Player, Boss->Standards()[1].Get());
	Advance(Scene.World, Boss, 0.05f);
	TestEqual(TEXT("**the two broken standards' lines are gone**"), Boss->SalvoLinesShown(), 2);
	Advance(Scene.World, Boss, 2.0f);
	TestEqual(TEXT("CONTROL: the one left fires its salvo"), Boss->SalvosFired(), 1);
	TestFalse(TEXT("**and the two broken took theirs: no second**"), Boss->IsSalvoMarked());

	// THE LAST BROKEN WHILE ITS SALVO IS MARKED: none fires.
	Scene.WindUp(Scene.Player);
	Advance(Scene.World, Boss, 3.05f);
	TestTrue(TEXT("set-up: the next Volley's salvo is marked"), Boss->IsSalvoMarked());
	KillIt(Scene.Player, Boss->Standards()[0].Get());
	Advance(Scene.World, Boss, 2.05f);
	TestEqual(TEXT("**the salvo of a standard broken in its 2.0 s does not fire**"), Boss->SalvosFired(), 1);
	TestFalse(TEXT("**nothing is marked**"), Boss->IsSalvoMarked());
	TestEqual(TEXT("**no line is left**"), Boss->SalvoLinesShown(), 0);
	TestEqual(TEXT("**and no section stands**"), Scene.SectionsStanding(), 0);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordHeBreaksOut,
	"Cataclysm.Warlord.HeBreaksOutWithACircle8MInRadiusAt450PercentMarkedForTheStonesLast1Point7S",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordHeBreaksOut::RunTest(const FString&)
{
	using namespace CataclysmWarlordTest;
	FReforgedScene Scene;
	if (!Scene.MakeReforged(*this))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Scene.World); };
	Warlord_t* Boss = Scene.Boss;
	Scene.Into(2);
	Advance(Scene.World, Boss, 1.27f);
	TestTrue(TEXT("set-up: he is stone"), Boss->IsStone());
	ACataclysmEnemyCharacter* Near = Scene.Another(FVector(700.0f, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Far = Scene.Another(FVector(0.0f, 900.0f, 0.0f));
	if (!TestNotNull(TEXT("set-up: one 7 m out and one 9 m out"), Near) || !Far)
	{
		return false;
	}
	Advance(Scene.World, Boss, 2.6f);
	TestNull(TEXT("CONTROL: 2.6 s into the stone the circle is not marked"), Boss->ReforgeCircleMarker());
	Advance(Scene.World, Boss, 0.15f);
	TestNotNull(TEXT("**2.7 s in, 1.7 s before he breaks out, it is**"), Boss->ReforgeCircleMarker());
	const float NearBefore = HealthOf(Near);
	const float FarBefore = HealthOf(Far);
	Advance(Scene.World, Boss, 1.0f);
	TestEqual(TEXT("CONTROL: nothing struck before he breaks out"), HealthOf(Near), NearBefore, 0.01f);
	Advance(Scene.World, Boss, 0.7f);
	TestFalse(TEXT("set-up: he has broken out"), Boss->IsStone());
	TestEqual(TEXT("**the circle caught one**"), Boss->LastCircleCaught(), 1);
	TestTrue(TEXT("**the one 7 m out**"), HealthOf(Near) < NearBefore);
	TestEqual(TEXT("**not the one 9 m out**"), HealthOf(Far), FarBefore, 0.01f);
	TestNull(TEXT("**and its marker is gone**"), Boss->ReforgeCircleMarker());
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordReforgedEndsWhatIsUnderWay,
	"Cataclysm.Warlord.ReforgedEndsAStanceAChargeAChainAndAVolleyWithItsPendingSalvos",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordReforgedEndsWhatIsUnderWay::RunTest(const FString&)
{
	using namespace CataclysmWarlordTest;
	FReforgedScene Scene;
	if (!Scene.MakeReforged(*this))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Scene.World); };
	Warlord_t* Boss = Scene.Boss;

	// HIS SECOND LIFE BEGINS IN A DEFLECT STANCE.
	Boss->UseEnemyAbility(Warlord_t::DeflectAbility, Scene.Player, Scene.Player->GetActorLocation());
	TestTrue(TEXT("set-up: he is in his stance"), Boss->IsDeflecting());
	Scene.Into(2);
	TestFalse(TEXT("**Reforged ends his stance**"), Boss->IsDeflecting());
	Scene.Run(6.0f);
	if (!TestEqual(TEXT("set-up: three standards stand"), Boss->StandardsStanding(), 3))
	{
		return false;
	}

	// HIS THIRD BEGINS WITH A VOLLEY'S SALVO MARKED, A CHARGE RUNNING AND A CHAIN SWUNG.
	Scene.WindUp(Scene.Player);
	Advance(Scene.World, Boss, 3.05f);
	TestTrue(TEXT("set-up: a salvo is marked"), Boss->IsSalvoMarked());
	Scene.FChargeScene::WindUp();
	Scene.SetOff();
	TestTrue(TEXT("set-up: he is charging"), Boss->IsCharging());
	Boss->UseEnemyAbility(Warlord_t::SwordChainAbility, Scene.Player, Scene.Player->GetActorLocation());
	TestTrue(TEXT("set-up: and swinging his chain"), Boss->IsChaining());
	Scene.Brain->WindingUpAbility = Warlord_t::VolleyAbility;
	Scene.Into(3);
	TestFalse(TEXT("**Reforged ends his charge**"), Boss->IsCharging());
	TestNull(TEXT("**and its line**"), Boss->ChargeLine());
	TestFalse(TEXT("**his chain**"), Boss->IsChaining());
	TestFalse(TEXT("**the salvo marked**"), Boss->IsSalvoMarked());
	TestEqual(TEXT("**its lines**"), Boss->SalvoLinesShown(), 0);
	TestEqual(TEXT("**and its sections**"), Scene.SectionsStanding(), 0);
	TestEqual(TEXT("**and a wind-up his brain had begun**"), Scene.Brain->WindingUpAbility, static_cast<int32>(INDEX_NONE));
	TestTrue(TEXT("**he leaps**"), Boss->IsLeaping());
	return true;
}

// --------------------------------------------------------------------------
// Slice L4: Make Way (row 7), Kingsfall (row 9), and the ability levels 1, 3 and 4
// --------------------------------------------------------------------------

namespace CataclysmWarlordTest
{
	/** The Reforged scene with the player straight east of him, `EastCm` from where he stands. */
	struct FMakeWayScene : FReforgedScene
	{
		bool MakeMakeWay(FAutomationTestBase& Test, float EastCm = 1000.0f)
		{
			if (!MakeReforged(Test))
			{
				return false;
			}
			Player->SetActorLocation(Standing + FVector(EastCm, 0.0f, 0.0f));
			return true;
		}

		/** The brain begins Make Way's wind-up, landing its written 0.6 s from now. */
		void WindUpMakeWay()
		{
			Brain->WindingUpAbility = Warlord_t::MakeWayAbility;
			Brain->WindUpLandsAt = Now() + Warlord_t::MakeWayWindUpSeconds;
			Boss->BeginEnemyAbilityWindUp(Warlord_t::MakeWayAbility, Player);
		}

		/** The brain lands it: he spins. */
		void Spin()
		{
			Brain->WindingUpAbility = INDEX_NONE;
			Boss->UseEnemyAbility(Warlord_t::MakeWayAbility, Player, Player->GetActorLocation());
		}

		/** His third life, broken out of Reforged's stone: Kingsfall's clock is running. */
		void IntoHisThirdLife()
		{
			Into(2);
			Run(6.0f);
			Into(3);
			Run(6.0f);
		}

		/** The brain begins Kingsfall's wind-up: the leap and the 3.6 s on the stone. */
		void WindUpKingsfall()
		{
			Brain->WindingUpAbility = Warlord_t::KingsfallAbility;
			Brain->WindUpLandsAt = Now() + Warlord_t::ReforgeLeapSeconds + Warlord_t::KingsfallWarningSeconds;
			Boss->BeginEnemyAbilityWindUp(Warlord_t::KingsfallAbility, Player);
		}

		/** The brain lands it: the army fires. */
		void FireKingsfall()
		{
			Brain->WindingUpAbility = INDEX_NONE;
			Boss->UseEnemyAbility(Warlord_t::KingsfallAbility, Player, Player->GetActorLocation());
		}

		/** The phase each ability in his list would be chosen in now. */
		TArray<int32> PhasesNow() const
		{
			TArray<int32> Phases;
			for (const FCataclysmEnemyAbility& Each : Boss->EnemyAbilities())
			{
				Phases.Add(Each.Phase);
			}
			return Phases;
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordMakeWayIsChosen,
	"Cataclysm.Warlord.MakeWayIsReadyEvery15SWithin8MInHisSecondAndThirdLivesAndKingsfallIsNeverChosenUntilDue",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordMakeWayIsChosen::RunTest(const FString&)
{
	using namespace CataclysmWarlordTest;
	const TArray<FCataclysmEnemyAbility> Kit = GetDefault<Warlord_t>()->EnemyAbilities();
	if (!TestEqual(TEXT("set-up: he has six abilities"), Kit.Num(), 6))
	{
		return false;
	}
	const FCataclysmEnemyAbility& MakeWay = Kit[Warlord_t::MakeWayAbility];
	TestEqual(TEXT("**Make Way is in his list**"), MakeWay.Name, FName(TEXT("Make Way")));
	TestEqual(TEXT("**from his second life**"), MakeWay.Phase, 2);
	TestEqual(TEXT("**every 15 s**"), MakeWay.CooldownSeconds, 15.0f, 0.001f);
	TestEqual(TEXT("**within 8 m**"), MakeWay.MaxRangeCm, 800.0f, 0.001f);
	TestEqual(TEXT("**its ring shown 0.6 s before he spins**"), MakeWay.WindUpSeconds, 0.6f, 0.001f);
	TestTrue(TEXT("**the brain draws no marker: he shows his own ring**"), MakeWay.bDrawsNoMarker);
	TestFalse(TEXT("**not his basic attack**"), MakeWay.bIsBasicAttack);
	TestTrue(TEXT("**before his chain, so it is chosen within 3 m too**"),
			 Warlord_t::MakeWayAbility < Warlord_t::SwordChainAbility);

	const FCataclysmEnemyAbility& Kingsfall = Kit[Warlord_t::KingsfallAbility];
	TestEqual(TEXT("**Kingsfall is in his list**"), Kingsfall.Name, FName(TEXT("Kingsfall")));
	TestEqual(TEXT("**and held back with no fight under way: never chosen until it is due**"), Kingsfall.Phase,
			  Warlord_t::PhaseNeverReached);
	TestEqual(TEXT("**its wind-up is the leap and the 3.6 s on the stone**"), Kingsfall.WindUpSeconds, 1.267f + 3.6f,
			  0.001f);
	TestTrue(TEXT("**the brain draws no marker: he marks the sand himself**"), Kingsfall.bDrawsNoMarker);
	TestEqual(TEXT("CONTROL: the chain is not held back"), Kit[Warlord_t::SwordChainAbility].Phase, 1);
	TestEqual(TEXT("CONTROL: and Shield Charge is tried first"), GetDefault<Warlord_t>()->AbilityChosenFirst(),
			  static_cast<int32>(Warlord_t::ShieldChargeAbility));
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordMakeWaySpins,
	"Cataclysm.Warlord.MakeWayShowsA4MRingThenSpins3SWalkingAtThePlayerAt4Point5MPerSStriking60PercentWithin4MSixTimes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordMakeWaySpins::RunTest(const FString&)
{
	using namespace CataclysmWarlordTest;
	FMakeWayScene Scene;
	if (!Scene.MakeMakeWay(*this))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Scene.World); };
	Warlord_t* Boss = Scene.Boss;
	// AFTER HALF A SECOND HE HAS WALKED 2.25 m EAST: one 3.9 m north of there and one 4.1 m south.
	ACataclysmEnemyCharacter* Inside = Scene.Another(FVector(225.0f, 390.0f, 0.0f));
	ACataclysmEnemyCharacter* Outside = Scene.Another(FVector(225.0f, -410.0f, 0.0f));
	if (!TestNotNull(TEXT("set-up: one inside the ring's first tick and one outside"), Inside) || !Outside)
	{
		return false;
	}

	Scene.WindUpMakeWay();
	TestTrue(TEXT("**his ring shows as the wind-up begins**"), Boss->IsMakeWayShown());
	ACataclysmTelegraphMarker* Ring = Boss->MakeWayRing();
	if (!TestNotNull(TEXT("**a ring on the sand**"), Ring))
	{
		return false;
	}
	TestTrue(TEXT("**an aura's ring, which follows him**"), Ring->bIsAuraRing);
	TestEqual(TEXT("**4 m across the radius**"), Ring->RadiusCm, 400.0f, 0.01f);
	TestFalse(TEXT("**he does not spin in the wind-up**"), Boss->IsSpinning());
	const FVector Before = Boss->GetActorLocation();
	Scene.Run(0.6f);
	TestEqual(TEXT("**and stands still for it**"), FVector::Dist2D(Boss->GetActorLocation(), Before), 0.0, 0.5);
	TestEqual(TEXT("CONTROL: nothing is struck in the wind-up"), Boss->MakeWayTicksStruck(), 0);

	Scene.Spin();
	TestTrue(TEXT("**he spins**"), Boss->IsSpinning());
	TestEqual(TEXT("**for 3 s**"), Boss->SpinEndsAtSeconds() - Scene.Now(), 3.0f, 0.001f);
	const float InsideBefore = HealthOf(Inside);
	const float OutsideBefore = HealthOf(Outside);
	Scene.Run(0.4f);
	TestEqual(TEXT("CONTROL: 0.4 s in nothing is struck"), Boss->MakeWayTicksStruck(), 0);
	Scene.Run(0.1f);
	TestEqual(TEXT("**half a second in, the first tick**"), Boss->MakeWayTicksStruck(), 1);
	TestEqual(TEXT("**having walked 2.25 m at the player**"), FVector::Dist2D(Boss->GetActorLocation(), Before), 225.0,
			  5.0);
	TestEqual(TEXT("**it caught one**"), Boss->LastMakeWayTickCaught(), 1);
	TestTrue(TEXT("**the one 3.9 m from him**"), HealthOf(Inside) < InsideBefore);
	TestEqual(TEXT("**not the one 4.1 m from him**"), HealthOf(Outside), OutsideBefore, 0.01f);
	if (ACataclysmTelegraphMarker* Following = Boss->MakeWayRing())
	{
		TestEqual(TEXT("**his ring is under him still**"), FVector::Dist2D(Following->GetActorLocation(),
																			 Boss->GetActorLocation()), 0.0, 1.0);
	}
	else
	{
		AddError(TEXT("**his ring is gone while he spins**"));
	}

	Scene.Run(0.5f);
	TestEqual(TEXT("**a second in he has walked 4.5 m**"), FVector::Dist2D(Boss->GetActorLocation(), Before), 450.0, 5.0);
	TestEqual(TEXT("**two ticks**"), Boss->MakeWayTicksStruck(), 2);
	const float PlayerBefore = HealthOf(Scene.Player);
	Scene.Run(2.0f);
	TestEqual(TEXT("**six ticks in 3 s, the last at its end**"), Boss->MakeWayTicksStruck(), 6);
	TestFalse(TEXT("**then he stops spinning**"), Boss->IsSpinning());
	TestNull(TEXT("**and his ring is gone**"), Boss->MakeWayRing());
	TestTrue(TEXT("**he caught the player up and struck them**"), HealthOf(Scene.Player) < PlayerBefore);
	TestTrue(TEXT("**and stopped within about 1 m of them**"),
			 FVector::Dist2D(Boss->GetActorLocation(), Scene.Player->GetActorLocation()) <= 110.0);
	if (Boss->GetMesh() && Boss->GetMesh()->GetSkeletalMeshAsset() && Boss->MakeWayClip())
	{
		TestEqual(TEXT("**his spin is Greystone's Ability_Q**"), Boss->MakeWayClip()->GetName(),
				  FString(Warlord_t::MakeWayClipName));
		TestNotNull(TEXT("**and its effect is loaded**"), FCataclysmParticleEffect::Load(Warlord_t::MakeWaySpinEffectPath));
		if (FApp::CanEverRender())
		{
			TestNotNull(TEXT("**and on him**"), Boss->MakeWayEffect());
		}
		else
		{
			// THE ENGINE MAKES NO SUCH COMPONENT IN A RUN THAT DRAWS NOTHING (`CreateParticleSystem`, 5.9).
			CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("this run draws nothing, so whether Make Way's effect is on him "
															  "was NOT checked, only that it loads"));
		}
	}
	else
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the ParagonGreystone pack is absent, so Make Way's clip and "
														  "effect are not checked"));
	}
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordMakeWayAtLevelFour,
	"Cataclysm.Warlord.AtAbilityLevelFourMakeWaySpins5SAndStrikesTenTimes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordMakeWayAtLevelFour::RunTest(const FString&)
{
	using namespace CataclysmWarlordTest;
	FMakeWayScene Scene;
	if (!Scene.MakeMakeWay(*this))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Scene.World); };
	Warlord_t* Boss = Scene.Boss;
	Boss->ContributedAbilityLevel = 3;
	Scene.Spin();
	TestEqual(TEXT("CONTROL: at level 3 he spins 3 s"), Boss->SpinEndsAtSeconds() - Scene.Now(), 3.0f, 0.001f);
	Scene.Run(3.0f);
	TestFalse(TEXT("set-up: that spin is over"), Boss->IsSpinning());

	Boss->ContributedAbilityLevel = 4;
	Scene.Spin();
	TestEqual(TEXT("**at level 4 he spins 5 s**"), Boss->SpinEndsAtSeconds() - Scene.Now(), 5.0f, 0.001f);
	Scene.Run(4.9f);
	TestTrue(TEXT("**still spinning 4.9 s in**"), Boss->IsSpinning());
	Scene.Run(0.1f);
	TestFalse(TEXT("**and done at 5 s**"), Boss->IsSpinning());
	TestEqual(TEXT("**ten ticks, every half second**"), Boss->MakeWayTicksStruck(), 10);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordMakeWayEnds,
	"Cataclysm.Warlord.ReforgedADroppedWindUpAndHisDeathEachEndMakeWayAndTakeItsRing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordMakeWayEnds::RunTest(const FString&)
{
	using namespace CataclysmWarlordTest;
	FMakeWayScene Scene;
	if (!Scene.MakeMakeWay(*this))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Scene.World); };
	Warlord_t* Boss = Scene.Boss;

	Scene.WindUpMakeWay();
	TestNotNull(TEXT("set-up: its ring shows"), Boss->MakeWayRing());
	Scene.Brain->WindingUpAbility = INDEX_NONE;
	Advance(Scene.World, Boss, 0.1f);
	TestFalse(TEXT("**a wind-up the brain dropped is no Make Way**"), Boss->IsMakeWayShown());
	TestNull(TEXT("**and leaves no ring**"), Boss->MakeWayRing());

	Scene.Spin();
	TestTrue(TEXT("set-up: he spins"), Boss->IsSpinning());
	Scene.Into(2);
	TestFalse(TEXT("**Reforged ends his spin**"), Boss->IsSpinning());
	TestNull(TEXT("**and takes its ring**"), Boss->MakeWayRing());

	Scene.Run(6.0f);
	Scene.Into(3);
	Scene.Run(6.0f);
	TestFalse(TEXT("set-up: he has broken out into his third life"), Boss->IsChangingPhase());
	Scene.Spin();
	TestTrue(TEXT("set-up: he spins again"), Boss->IsSpinning());
	KillIt(Scene.Player, Boss);
	TestTrue(TEXT("set-up: he is dead"), UCataclysmSkillEffects::IsDead(Boss));
	TestFalse(TEXT("**his death ends his spin**"), Boss->IsSpinning());
	TestNull(TEXT("**and takes its ring**"), Boss->MakeWayRing());
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordKingsfallsClock,
	"Cataclysm.Warlord.KingsfallIsDue25SAfterHisSecondReforgedAndFromThenHeStartsNothingElseButWaitsForHisChain",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordKingsfallsClock::RunTest(const FString&)
{
	using namespace CataclysmWarlordTest;
	FMakeWayScene Scene;
	if (!Scene.MakeMakeWay(*this, 200.0f))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Scene.World); };
	Warlord_t* Boss = Scene.Boss;

	Scene.Into(2);
	Scene.Run(6.0f);
	TestTrue(TEXT("**no Kingsfall is set in his second life**"), Boss->NextKingsfallAtSeconds() < 0.0f);
	Scene.Into(3);
	Scene.Run(6.0f);
	if (!TestFalse(TEXT("set-up: he has broken out into his third life"), Boss->IsChangingPhase()))
	{
		return false;
	}
	const float Wait = Boss->NextKingsfallAtSeconds() - Scene.Now();
	TestTrue(FString::Printf(TEXT("**the first is due 25 s after he broke out, which was under 0.4 s ago: %.2f s**"), Wait),
			 Wait > 24.6f && Wait <= 25.0f);
	TArray<int32> Phases = Scene.PhasesNow();
	TestEqual(TEXT("**before it is due Kingsfall is held back**"), Phases[Warlord_t::KingsfallAbility],
			  Warlord_t::PhaseNeverReached);
	TestEqual(TEXT("CONTROL: and his chain is not"), Phases[Warlord_t::SwordChainAbility], 1);
	TestEqual(TEXT("CONTROL: Shield Charge is tried first"), Boss->AbilityChosenFirst(),
			  static_cast<int32>(Warlord_t::ShieldChargeAbility));

	Advance(Scene.World, Boss, Wait + 0.05f);
	TestTrue(TEXT("set-up: its time has come"), Boss->IsKingsfallTimeCome(Scene.Now()));
	Phases = Scene.PhasesNow();
	TestEqual(TEXT("**once due, Kingsfall can be chosen**"), Phases[Warlord_t::KingsfallAbility], 1);
	for (const int32 Other : {static_cast<int32>(Warlord_t::DeflectAbility), static_cast<int32>(Warlord_t::ShieldChargeAbility),
							  static_cast<int32>(Warlord_t::VolleyAbility), static_cast<int32>(Warlord_t::MakeWayAbility),
							  static_cast<int32>(Warlord_t::SwordChainAbility)})
	{
		TestEqual(FString::Printf(TEXT("**and nothing else: ability %d is held back**"), Other), Phases[Other],
				  Warlord_t::PhaseNeverReached);
	}
	TestEqual(TEXT("**and it is tried first**"), Boss->AbilityChosenFirst(), static_cast<int32>(Warlord_t::KingsfallAbility));

	// HIS CHAIN UNDER WAY: Kingsfall waits for it, and nothing new is started meanwhile.
	Boss->UseEnemyAbility(Warlord_t::SwordChainAbility, Scene.Player, Scene.Player->GetActorLocation());
	TestTrue(TEXT("set-up: he swings his chain"), Boss->IsChaining());
	Phases = Scene.PhasesNow();
	TestFalse(TEXT("**a due Kingsfall waits for his chain**"), Boss->IsKingsfallDue(Scene.Now()));
	TestEqual(TEXT("**so it is held back while the chain runs**"), Phases[Warlord_t::KingsfallAbility],
			  Warlord_t::PhaseNeverReached);
	TestEqual(TEXT("**and his chain is not started again**"), Phases[Warlord_t::SwordChainAbility],
			  Warlord_t::PhaseNeverReached);
	for (int32 Step = 0; Step < 100 && Boss->IsChaining(); ++Step)
	{
		Advance(Scene.World, Boss, 0.1f);
	}
	TestFalse(TEXT("set-up: the chain has ended"), Boss->IsChaining());
	TestTrue(TEXT("**then Kingsfall can begin**"), Boss->IsKingsfallDue(Scene.Now()));
	TestEqual(TEXT("**and is chosen**"), Scene.PhasesNow()[Warlord_t::KingsfallAbility], 1);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordKingsfallFires,
	"Cataclysm.Warlord.KingsfallLeapsToTheStoneStandsAllFourSectionsFiresOffTheStoneAt1200PercentThenHeStrikesTheStone",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordKingsfallFires::RunTest(const FString&)
{
	using namespace CataclysmWarlordTest;
	FMakeWayScene Scene;
	if (!Scene.MakeMakeWay(*this, 1000.0f))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Scene.World); };
	Warlord_t* Boss = Scene.Boss;
	Scene.IntoHisThirdLife();
	Advance(Scene.World, Boss, Boss->NextKingsfallAtSeconds() - Scene.Now() + 0.05f);
	if (!TestTrue(TEXT("set-up: a Kingsfall is due"), Boss->IsKingsfallDue(Scene.Now())))
	{
		return false;
	}
	// EXACTLY 4.7 m FROM THE CENTRE IS ON THE STONE, AND SAFE FROM THE ARMY (ruling K5); 4.8 m is not.
	ACataclysmEnemyCharacter* OnTheEdge = Scene.Another(FVector(Warlord_t::KingsfallStoneRadiusCm, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* JustOff = Scene.Another(FVector(0.0f, 480.0f, 0.0f));
	ACataclysmEnemyCharacter* OnTheStone = Scene.Another(FVector(0.0f, -300.0f, 0.0f));
	if (!TestNotNull(TEXT("set-up: one exactly on the stone's edge, one just off it, one on it"), OnTheEdge) || !JustOff
		|| !OnTheStone)
	{
		return false;
	}
	TestEqual(TEXT("set-up: the one on the edge is exactly 4.7 m from the centre"),
			  FVector::Dist2D(OnTheEdge->GetActorLocation(), Scene.Centre), 470.0, 0.01);
	Boss->SetActorLocation(Scene.Standing + FVector(-600.0f, 0.0f, 0.0f));

	Scene.WindUpKingsfall();
	TestEqual(TEXT("**he leaps**"), static_cast<int32>(Boss->KingsfallStageNow()),
			  static_cast<int32>(Warlord_t::EKingsfallStage::Leap));
	TestEqual(TEXT("CONTROL: no section stands in the leap"), Scene.SectionsStanding(), 0);
	Scene.Run(1.3f);
	TestEqual(TEXT("**after Reforged's 1.267 s leap he is on the stone**"), static_cast<int32>(Boss->KingsfallStageNow()),
			  static_cast<int32>(Warlord_t::EKingsfallStage::Warning));
	TestEqual(TEXT("**at its centre**"), FVector::Dist2D(Boss->GetActorLocation(), Scene.Centre), 0.0, 1.0);
	TestEqual(TEXT("**all four sections stand**"), Scene.SectionsStanding(), 4);
	ACataclysmTelegraphMarker* Sand = Boss->KingsfallSandMarker();
	if (!TestNotNull(TEXT("**the sand is marked**"), Sand))
	{
		return false;
	}
	TestTrue(TEXT("**as a reach area to the wall**"), Sand->IsReachArea());
	TestEqual(TEXT("**round the 4.7 m stone, left clear**"), Sand->ReachInnerRadiusCm, 470.0f, 0.01f);
	TestTrue(TEXT("**4.8 m out is marked**"), Sand->ReachAreaCovers(OnTheSand(Scene, FVector(480.0f, 0.0f, 0.0f))));
	TestTrue(TEXT("**and 20 m out, near the wall**"), Sand->ReachAreaCovers(OnTheSand(Scene, FVector(2000.0f, 0.0f, 0.0f))));
	TestFalse(TEXT("**exactly 4.7 m out is not: the edge is on the stone**"),
			  Sand->ReachAreaCovers(OnTheSand(Scene, FVector(470.0f, 0.0f, 0.0f))));
	TestFalse(TEXT("**nor the stone's centre**"), Sand->ReachAreaCovers(OnTheSand(Scene, FVector::ZeroVector)));

	const float EdgeBefore = HealthOf(OnTheEdge);
	const float OffBefore = HealthOf(JustOff);
	const float StoneBefore = HealthOf(OnTheStone);
	const float PlayerBefore = HealthOf(Scene.Player);
	Scene.Run(3.5f);
	TestEqual(TEXT("CONTROL: nobody is struck in the 3.6 s"), HealthOf(JustOff), OffBefore, 0.01f);
	TestEqual(TEXT("CONTROL: the sections still stand"), Scene.SectionsStanding(), 4);
	Scene.FireKingsfall();
	TestEqual(TEXT("**the army fires**"), Boss->KingsfallsFired(), 1);
	TestEqual(TEXT("**and catches two: the one just off the stone and the player**"), Boss->LastKingsfallArmyCaught(), 2);
	TestTrue(TEXT("**4.8 m out is struck**"), HealthOf(JustOff) < OffBefore);
	TestTrue(TEXT("**the player, 10 m out, is struck**"), HealthOf(Scene.Player) < PlayerBefore);
	TestEqual(TEXT("**exactly 4.7 m out is safe**"), HealthOf(OnTheEdge), EdgeBefore, 0.01f);
	TestEqual(TEXT("**and the stone is safe**"), HealthOf(OnTheStone), StoneBefore, 0.01f);
	TestEqual(TEXT("**the sand's edge shows it landed, in the Volley's colour**"), Sand->LandedColourHex,
			  FString(Warlord_t::VolleyLandedColourHex));
	TestFalse(TEXT("**and nothing is laid over the sand**"), Sand->IsFillShown());
	TestEqual(TEXT("**the ground is thrown up all over it**"), Boss->LastStruckPlaces(), 24);
	TestEqual(TEXT("**the sections sit**"), Scene.SectionsStanding(), 0);
	ACataclysmTelegraphMarker* Stone = Boss->KingsfallStoneMarker();
	if (!TestNotNull(TEXT("**the stone is marked for his blow**"), Stone))
	{
		return false;
	}
	TestEqual(TEXT("**4.7 m across the radius**"), Stone->RadiusCm, 470.0f, 0.01f);
	TestTrue(TEXT("**he is held for his blow and starts nothing else**"), Boss->IsChannellingItsOwnAttack());

	const float OffAfterTheArmy = HealthOf(JustOff);
	Scene.Run(2.2f);
	TestEqual(TEXT("CONTROL: 2.2 s on he has not struck"), HealthOf(OnTheStone), StoneBefore, 0.01f);
	Scene.Run(0.2f);
	TestEqual(TEXT("**2.3 s after the army he strikes the stone, catching two**"), Boss->LastKingsfallBlowCaught(), 2);
	TestTrue(TEXT("**the one on it**"), HealthOf(OnTheStone) < StoneBefore);
	TestTrue(TEXT("**and the one exactly on its edge**"), HealthOf(OnTheEdge) < EdgeBefore);
	TestEqual(TEXT("**not the one off it**"), HealthOf(JustOff), OffAfterTheArmy, 0.01f);
	TestNull(TEXT("**the stone's marker goes**"), Boss->KingsfallStoneMarker());
	TestFalse(TEXT("**he is free again**"), Boss->IsChannellingItsOwnAttack());
	const float Next = Boss->NextKingsfallAtSeconds() - Scene.Now();
	TestTrue(FString::Printf(TEXT("**the next is due 25 s after this one ended: %.2f s**"), Next),
			 Next > 24.8f && Next <= 25.0f);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordKingsfallEnds,
	"Cataclysm.Warlord.ADroppedKingsfallAndHisDeathEachSitTheSectionsAndTakeTheMarkers",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordKingsfallEnds::RunTest(const FString&)
{
	using namespace CataclysmWarlordTest;
	FMakeWayScene Scene;
	if (!Scene.MakeMakeWay(*this, 1000.0f))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Scene.World); };
	Warlord_t* Boss = Scene.Boss;
	Scene.IntoHisThirdLife();
	Advance(Scene.World, Boss, Boss->NextKingsfallAtSeconds() - Scene.Now() + 0.05f);
	Scene.WindUpKingsfall();
	Scene.Run(1.3f);
	if (!TestEqual(TEXT("set-up: the sections stand"), Scene.SectionsStanding(), 4))
	{
		return false;
	}
	Scene.Brain->WindingUpAbility = INDEX_NONE;
	Advance(Scene.World, Boss, 0.1f);
	TestEqual(TEXT("**a Kingsfall the brain dropped is over**"), static_cast<int32>(Boss->KingsfallStageNow()),
			  static_cast<int32>(Warlord_t::EKingsfallStage::None));
	TestEqual(TEXT("**its sections sit**"), Scene.SectionsStanding(), 0);
	TestNull(TEXT("**and its marker goes**"), Boss->KingsfallSandMarker());
	TestTrue(TEXT("**and it is due again a whole interval later**"),
			 Boss->NextKingsfallAtSeconds() - Scene.Now() > 24.8f);

	Advance(Scene.World, Boss, Boss->NextKingsfallAtSeconds() - Scene.Now() + 0.05f);
	Scene.WindUpKingsfall();
	Scene.Run(1.3f);
	TestEqual(TEXT("set-up: the sections stand again"), Scene.SectionsStanding(), 4);
	KillIt(Scene.Player, Boss);
	TestTrue(TEXT("set-up: he is dead"), UCataclysmSkillEffects::IsDead(Boss));
	TestEqual(TEXT("**his death ends his Kingsfall**"), static_cast<int32>(Boss->KingsfallStageNow()),
			  static_cast<int32>(Warlord_t::EKingsfallStage::None));
	TestEqual(TEXT("**its sections sit**"), Scene.SectionsStanding(), 0);
	TestNull(TEXT("**and its marker goes**"), Boss->KingsfallSandMarker());
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordSalvosAtLevelOne,
	"Cataclysm.Warlord.AtAbilityLevelOneTheSalvosCome1Point5SApart",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordSalvosAtLevelOne::RunTest(const FString&)
{
	using namespace CataclysmWarlordTest;
	FReforgedScene Scene;
	if (!Scene.MakeReforged(*this))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Scene.World); };
	Warlord_t* Boss = Scene.Boss;
	Boss->ContributedAbilityLevel = 1;
	Scene.Into(2);
	Scene.Run(6.0f);
	if (!TestEqual(TEXT("set-up: three standards stand"), Boss->StandardsStanding(), 3))
	{
		return false;
	}
	Scene.WindUp(Scene.Player);
	Advance(Scene.World, Boss, 3.05f);
	TestTrue(TEXT("set-up: the Volley fired and a salvo is marked"), Boss->IsSalvoMarked());
	Advance(Scene.World, Boss, 1.4f);
	TestEqual(TEXT("CONTROL: 1.4 s on it has not fired"), Boss->SalvosFired(), 0);
	Advance(Scene.World, Boss, 0.15f);
	TestEqual(TEXT("**at level 1 the first salvo fires 1.5 s after the Volley**"), Boss->SalvosFired(), 1);
	Advance(Scene.World, Boss, 1.55f);
	TestEqual(TEXT("**and the second 1.5 s after it**"), Boss->SalvosFired(), 2);
	TestEqual(TEXT("**the spacing at level 1 is 1.5 s**"), Boss->SalvoSpacingNow(), 1.5f, 0.0001f);
	Boss->ContributedAbilityLevel = 0;
	TestEqual(TEXT("CONTROL: and at level 0, 2.0 s"), Boss->SalvoSpacingNow(), 2.0f, 0.0001f);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordFourGuardAtLevelThree,
	"Cataclysm.Warlord.AtAbilityLevelThreeHeHoldsFourGuardFromTheStartAndAfterReforgedLetting20PercentThrough",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordFourGuardAtLevelThree::RunTest(const FString&)
{
	using namespace CataclysmWarlordTest;
	FReforgedScene Scene;
	if (!Scene.MakeReforged(*this))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Scene.World); };
	Warlord_t* Boss = Scene.Boss;
	Advance(Scene.World, Boss, 0.1f);
	TestEqual(TEXT("CONTROL: at level 0 he holds three"), Boss->GuardHeld(), 3);
	Boss->ContributedAbilityLevel = 2;
	Advance(Scene.World, Boss, 0.1f);
	TestEqual(TEXT("CONTROL: and at level 2"), Boss->GuardHeld(), 3);

	// HIS CONTRIBUTIONS ARE GIVEN AFTER HE IS MADE, so the fourth comes when his level is read.
	Boss->ContributedAbilityLevel = 3;
	Advance(Scene.World, Boss, 0.1f);
	TestEqual(TEXT("**at level 3 he holds four**"), Boss->GuardHeld(), 4);
	TestEqual(TEXT("**letting 20% of a blow through**"), Boss->DamageTakenShareFromItsOwnMechanics(), 0.2f, 0.0001f);
	Boss->SetGuard(7);
	TestEqual(TEXT("**and no more than four**"), Boss->GuardHeld(), 4);
	Advance(Scene.World, Boss, 0.1f);
	TestEqual(TEXT("**the level read again gives no fifth**"), Boss->GuardHeld(), 4);

	Boss->SetGuard(1);
	Scene.Into(2);
	TestEqual(TEXT("**Reforged refills him to four**"), Boss->GuardHeld(), 4);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordAReachAreaWithAnUnmarkedMiddle,
	"Cataclysm.Warlord.AReachAreaGivenAnInnerRadiusLeavesItsMiddleUnmarkedAndOneWithoutMarksFromTheMiddle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordAReachAreaWithAnUnmarkedMiddle::RunTest(const FString&)
{
	using namespace CataclysmWarlordTest;
	FWarlordScene Scene;
	if (!Scene.Make(*this))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Scene.World); };
	TArray<float> Reach;
	Reach.Init(1000.0f, 8);
	ACataclysmTelegraphMarker* Ringed = ACataclysmTelegraphMarker::ShowReach(Scene.Boss, FVector::ZeroVector, Reach, 2.0f,
																			  470.0f);
	ACataclysmTelegraphMarker* Whole = ACataclysmTelegraphMarker::ShowReach(Scene.Boss, FVector::ZeroVector, Reach, 2.0f);
	if (!TestNotNull(TEXT("set-up: one with an inner radius"), Ringed) || !TestNotNull(TEXT("set-up: one without"), Whole))
	{
		return false;
	}
	TestEqual(TEXT("**its middle is 4.7 m**"), Ringed->ReachInnerRadiusCm, 470.0f, 0.001f);
	TestTrue(TEXT("**4.8 m out is marked**"), Ringed->ReachAreaCovers(FVector(480.0f, 0.0f, 0.0f)));
	TestFalse(TEXT("**exactly 4.7 m out is not**"), Ringed->ReachAreaCovers(FVector(470.0f, 0.0f, 0.0f)));
	TestFalse(TEXT("**nor the middle**"), Ringed->ReachAreaCovers(FVector(10.0f, 0.0f, 0.0f)));
	TestFalse(TEXT("**nor beyond the reach**"), Ringed->ReachAreaCovers(FVector(1010.0f, 0.0f, 0.0f)));
	TestEqual(TEXT("CONTROL: one given none has none"), Whole->ReachInnerRadiusCm, 0.0f, 0.001f);
	TestTrue(TEXT("CONTROL: and marks its middle"), Whole->ReachAreaCovers(FVector(10.0f, 0.0f, 0.0f)));
	TestTrue(TEXT("CONTROL: and 4.7 m out"), Whole->ReachAreaCovers(FVector(470.0f, 0.0f, 0.0f)));
	return true;
}

// --------------------------------------------------------------------------
// Slice L5: ability level 2, the Shield Charge's second line
// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordTheSecondLine,
	"Cataclysm.Warlord.AtAbilityLevelTwoAWallEndMarksASecondLineHeldItsWhole1Point1SAimedWhenMarkedThenRunAt450Percent",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordTheSecondLine::RunTest(const FString&)
{
	using namespace CataclysmWarlordTest;
	FChargeScene Scene;
	if (!Scene.Make(*this, DiagonalOffset))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Scene.World); };
	Warlord_t* Boss = Scene.Boss;
	Boss->ContributedAbilityLevel = 2;
	Scene.WindUp();
	Scene.SetOff();
	Scene.RunToTheEnd();
	const float EndedAt = Scene.Now();
	if (!TestTrue(TEXT("set-up: the first line ended at plain wall"), Boss->LastChargeEnd() == Warlord_t::EChargeEnd::Wall))
	{
		return false;
	}
	TestTrue(TEXT("**a second line is marked as the first ends**"), Boss->IsSecondLineMarked());
	TestNotNull(TEXT("**and shown**"), Boss->ChargeLine());
	TestEqual(TEXT("**he sets off on it the first line's 1.1 s later**"), Boss->SecondLineSetsOffAtSeconds() - EndedAt, 1.1f,
			  0.001f);
	FVector ToPlayer = Scene.Player->GetActorLocation() - Boss->GetActorLocation();
	FVector AlongLine = Boss->ChargeLineEnd() - Boss->GetActorLocation();
	ToPlayer.Z = 0.0f;
	AlongLine.Z = 0.0f;
	TestTrue(TEXT("**through where the player stands as it is marked**"),
			 FVector::DotProduct(ToPlayer.GetSafeNormal(), AlongLine.GetSafeNormal()) > 0.999f);

	// THE AIM IS FIXED WHEN MARKED (ruling F5): the player steps 6 m off it, past its 4.7 m half-width (4 m until the line
	// was widened, 2026-12-12), and one stands on it 3 m out.
	const FVector LineEndAtMark = Boss->ChargeLineEnd();
	const FVector Sideways = FVector::CrossProduct(AlongLine.GetSafeNormal(), FVector::UpVector);
	Scene.Player->SetActorLocation(Scene.Player->GetActorLocation() + Sideways * 600.0f);
	ACataclysmEnemyCharacter* OnTheLine = SpawnOn(Scene.World, ECataclysmTeam::Players,
												  Boss->GetActorLocation() + AlongLine.GetSafeNormal() * 300.0f, 100000.0f);
	if (!TestNotNull(TEXT("set-up: one on the second line"), OnTheLine))
	{
		return false;
	}
	OnTheLine->GetAbilitySystemComponent()->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(),
																	 0.0f);
	const float OnBefore = HealthOf(OnTheLine);
	const float PlayerBefore = HealthOf(Scene.Player);

	// HELD THROUGH ITS WHOLE 1.1 s, with the brain winding up nothing: the dropped-wind-up rule leaves it alone.
	for (int32 Step = 0; Step < 21; ++Step)
	{
		Advance(Scene.World, Boss, 0.05f);
		if (!Boss->IsSecondLineMarked() || !Boss->ChargeLine())
		{
			AddError(FString::Printf(TEXT("**the second line went %.2f s into its 1.1 s**"), 0.05f * (Step + 1)));
			return false;
		}
	}
	TestEqual(TEXT("set-up: the brain winds up nothing"), Scene.Brain->WindingUpAbility, static_cast<int32>(INDEX_NONE));
	TestFalse(TEXT("CONTROL: 1.05 s in he has not set off"), Boss->IsCharging());
	TestTrue(TEXT("**and he starts nothing else meanwhile**"), Boss->IsChannellingItsOwnAttack());
	TestEqual(TEXT("**the line still ends where it was aimed**"), FVector::Dist2D(Boss->ChargeLineEnd(), LineEndAtMark), 0.0,
			  0.5);
	Advance(Scene.World, Boss, 0.1f);
	TestTrue(TEXT("**1.1 s after it was marked he runs it**"), Boss->IsCharging());
	TestTrue(TEXT("**as his second line**"), Boss->IsOnSecondLine());
	TestFalse(TEXT("**its mark is gone as he sets off**"), Boss->IsSecondLineMarked());
	Scene.RunToTheEnd();
	TestTrue(TEXT("**the one on it is struck**"), HealthOf(OnTheLine) < OnBefore);
	TestEqual(TEXT("**the player who stepped off is not**"), HealthOf(Scene.Player), PlayerBefore, 0.01f);
	TestTrue(TEXT("set-up: the second line ended at plain wall"), Boss->LastChargeEnd() == Warlord_t::EChargeEnd::Wall);
	TestFalse(TEXT("**and gives no third**"), Boss->IsSecondLineMarked());
	TestNull(TEXT("**no line is shown**"), Boss->ChargeLine());
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordNoSecondLine,
	"Cataclysm.Warlord.BelowAbilityLevelTwoOrAfterACrashThereIsNoSecondLine",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordNoSecondLine::RunTest(const FString&)
{
	using namespace CataclysmWarlordTest;
	FChargeScene Scene;
	if (!Scene.Make(*this, DiagonalOffset))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Scene.World); };
	Scene.Boss->ContributedAbilityLevel = 1;
	Scene.WindUp();
	Scene.SetOff();
	Scene.RunToTheEnd();
	TestTrue(TEXT("set-up: at level 1 the line ended at plain wall"),
			 Scene.Boss->LastChargeEnd() == Warlord_t::EChargeEnd::Wall);
	TestFalse(TEXT("**at level 1 there is no second line**"), Scene.Boss->IsSecondLineMarked());
	TestNull(TEXT("**and no line is shown**"), Scene.Boss->ChargeLine());

	FChargeScene Gate;
	if (!Gate.Make(*this, FVector(1000.0f, 0.0f, 0.0f)))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Gate.World); };
	Gate.Boss->ContributedAbilityLevel = 2;
	Gate.WindUp();
	Gate.SetOff();
	Gate.RunToTheEnd();
	TestTrue(TEXT("set-up: at level 2 he crashed into the east gate"),
			 Gate.Boss->LastChargeEnd() == Warlord_t::EChargeEnd::Crashed);
	TestFalse(TEXT("**a crash gives no second line**"), Gate.Boss->IsSecondLineMarked());
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordTheSecondLineMeetsAGate,
	"Cataclysm.Warlord.ASecondLineEndingOnAGateMakesItGlowAndCrashesIntoItByTheFirstLinesRules",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordTheSecondLineMeetsAGate::RunTest(const FString&)
{
	using namespace CataclysmWarlordTest;
	FChargeScene Scene;
	if (!Scene.Make(*this, DiagonalOffset))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Scene.World); };
	Warlord_t* Boss = Scene.Boss;
	ACataclysmArenaGate* West = Scene.GateOn(ECataclysmArenaGate::West);
	if (!TestNotNull(TEXT("set-up: the west gate stands"), West))
	{
		return false;
	}
	Boss->ContributedAbilityLevel = 2;
	Scene.WindUp();
	Scene.SetOff();
	// WHILE HE RUNS THE FIRST, THE PLAYER MOVES HALF WAY FROM ITS END TO THE WEST GATE: the second is aimed through there.
	const FVector WestGate = Scene.Floor->ColosseumShape().GateCentre(ECataclysmArenaGate::West);
	const FVector FirstEnd = Boss->ChargeLineEnd();
	const FVector Half = (FirstEnd + WestGate) * 0.5;
	Scene.Player->SetActorLocation(FVector(Half.X, Half.Y, Scene.Standing.Z));
	Scene.RunToTheEnd();
	if (!TestTrue(TEXT("set-up: the first ended at plain wall"), Boss->LastChargeEnd() == Warlord_t::EChargeEnd::Wall)
		|| !TestTrue(TEXT("set-up: a second line is marked"), Boss->IsSecondLineMarked()))
	{
		return false;
	}
	TestTrue(TEXT("**the second line ends on the west gate**"), Boss->GateTheLineEndsOn() == West);
	TestTrue(TEXT("**which glows through its warning**"), West->IsShowingItWillStop());
	Advance(Scene.World, Boss, 1.15f);
	TestTrue(TEXT("set-up: he runs the second line"), Boss->IsOnSecondLine());
	Scene.RunToTheEnd();
	TestTrue(TEXT("**he crashes into the gate**"), Boss->LastChargeEnd() == Warlord_t::EChargeEnd::Crashed);
	TestEqual(TEXT("**the gate takes a crash**"), West->CrashesTaken(), 1);
	TestEqual(TEXT("**and he loses one Guard**"), Boss->GuardHeld(), 2);
	TestFalse(TEXT("**the glow is gone**"), West->IsShowingItWillStop());
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordTheSecondLineEnds,
	"Cataclysm.Warlord.ReforgedAndHisDeathEachEndAMarkedSecondLineAndTakeItsMarker",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarlordTheSecondLineEnds::RunTest(const FString&)
{
	using namespace CataclysmWarlordTest;
	FReforgedScene Scene;
	if (!Scene.MakeReforged(*this))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Scene.World); };
	Warlord_t* Boss = Scene.Boss;
	Boss->ContributedAbilityLevel = 2;
	Scene.FChargeScene::WindUp();
	Scene.SetOff();
	Scene.RunToTheEnd();
	if (!TestTrue(TEXT("set-up: a second line is marked"), Boss->IsSecondLineMarked()))
	{
		return false;
	}
	Scene.Into(2);
	TestFalse(TEXT("**Reforged ends a marked second line**"), Boss->IsSecondLineMarked());
	TestNull(TEXT("**and takes its marker**"), Boss->ChargeLine());
	TestEqual(TEXT("**no gate glows**"), Scene.GatesGlowing(), 0);

	Scene.Run(6.0f);
	Scene.Into(3);
	Scene.Run(6.0f);
	TestFalse(TEXT("set-up: he has broken out into his third life"), Boss->IsChangingPhase());
	Scene.FChargeScene::WindUp();
	Scene.SetOff();
	Scene.RunToTheEnd();
	if (!TestTrue(TEXT("set-up: a second line is marked again"), Boss->IsSecondLineMarked()))
	{
		return false;
	}
	KillIt(Scene.Player, Boss);
	TestTrue(TEXT("set-up: he is dead"), UCataclysmSkillEffects::IsDead(Boss));
	TestFalse(TEXT("**his death ends a marked second line**"), Boss->IsSecondLineMarked());
	TestNull(TEXT("**and takes its marker**"), Boss->ChargeLine());
	return true;
}

// --------------------------------------------------------------------------
// Falling projectiles, part 2 of 3: the Volley's, the salvos' and Kingsfall's arrows are seen falling
// --------------------------------------------------------------------------

namespace CataclysmWarlordFallingTest
{
	using namespace CataclysmWarlordTest;

	/** Copies of `Arrows`, so a test can still read them after the Warlord lets them go or takes them away. */
	TArray<TWeakObjectPtr<ACataclysmProjectile>> Copy(const TArray<TWeakObjectPtr<ACataclysmProjectile>>& Arrows)
	{
		return Arrows;
	}

	/** Flies each of `Arrows` until it lands; where each landed. */
	TArray<FVector> LandEach(const TArray<TWeakObjectPtr<ACataclysmProjectile>>& Arrows)
	{
		TArray<FVector> Landed;
		for (const TWeakObjectPtr<ACataclysmProjectile>& Held : Arrows)
		{
			if (ACataclysmProjectile* Arrow = Held.Get())
			{
				FlyUntilItStops(Arrow);
				Landed.Add(Arrow->GetActorLocation());
			}
		}
		return Landed;
	}

	/** Flies every falling shot `Owner` has in the world until it lands, as a running game would. */
	void LandEverythingFalling(UWorld* World, const AActor* Owner)
	{
		for (TActorIterator<ACataclysmProjectile> It(World); It; ++It)
		{
			if (IsValid(*It) && It->GetOwner() == Owner && It->IsOnlySeen())
			{
				FlyUntilItStops(*It);
			}
		}
	}

	int32 CountIn(const FCataclysmColosseumShape& Shape, const TArray<FVector>& Points, ECataclysmArenaQuarter Quarter)
	{
		int32 Count = 0;
		for (const FVector& Point : Points)
		{
			Count += Shape.QuarterOf(Point) == Quarter ? 1 : 0;
		}
		return Count;
	}

	/** How many of `Points` are more than 10% of the way from the wall to the centre, short of it: none should be. */
	int32 CountByTheWall(const FCataclysmColosseumShape& Shape, const TArray<FVector>& Points)
	{
		int32 Count = 0;
		for (const FVector& Point : Points)
		{
			const FVector Out = Point - Shape.Centre;
			Count += FVector::Dist2D(Point, Shape.Centre) > 0.9 * Shape.InnerAlong(Out) + 1.0 ? 1 : 0;
		}
		return Count;
	}

	/** How many of `Arrows` asked for a glow, are not only seen, or do not point along their fall: none should. */
	int32 CountNotTheModelAlone(const TArray<TWeakObjectPtr<ACataclysmProjectile>>& Arrows)
	{
		int32 Count = 0;
		for (const TWeakObjectPtr<ACataclysmProjectile>& Held : Arrows)
		{
			const ACataclysmProjectile* Arrow = Held.Get();
			Count += !Arrow || Arrow->AskedForAGlow() || !Arrow->IsOnlySeen() || !Arrow->PointsAlongItsFlight() ? 1 : 0;
		}
		return Count;
	}

	/** How many of `Arrows` are still there and not being destroyed. */
	int32 CountStillThere(const TArray<TWeakObjectPtr<ACataclysmProjectile>>& Arrows)
	{
		int32 Count = 0;
		for (const TWeakObjectPtr<ACataclysmProjectile>& Held : Arrows)
		{
			Count += Held.IsValid() && !Held->IsActorBeingDestroyed() ? 1 : 0;
		}
		return Count;
	}

	/** How many of `Arrows` fall for `Seconds`, within a millisecond. */
	int32 CountFallingFor(const TArray<TWeakObjectPtr<ACataclysmProjectile>>& Arrows, float Seconds)
	{
		int32 Count = 0;
		for (const TWeakObjectPtr<ACataclysmProjectile>& Held : Arrows)
		{
			Count += Held.IsValid() && FMath::IsNearlyEqual(Held->FlightSeconds, Seconds, 1.0e-3f) ? 1 : 0;
		}
		return Count;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordTheVolleysArrowsFall,
	"Cataclysm.Warlord.HisVolleysArrowsFallSixteenOntoEachMarkedQuarterFromThreeQuartersOfASecondBeforeItFires",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Sixteen arrows, the model alone, fall onto each of the Volley's two quarters from 0.75 s before it fires, inside the
 * wall, and it fires at its own time. THE MOMENTS ARE READ FROM THE BRAIN'S OWN LANDING TIME, `WindUpLandsAt`.
 */
bool FCataclysmWarlordTheVolleysArrowsFall::RunTest(const FString&)
{
	using namespace CataclysmWarlordFallingTest;
	FVolleyScene Scene;
	if (!Scene.MakeVolley(*this))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Scene.World); };
	Warlord_t* Boss = Scene.Boss;
	const FCataclysmColosseumShape Shape = Scene.Floor->ColosseumShape();
	Scene.WindUp(Scene.Player);
	const float LandsAt = Scene.Brain->WindUpLandsAt;
	const float FallsAt = LandsAt - ACataclysmProjectile::SecondsToFall;

	Advance(Scene.World, Boss, FallsAt - 0.05f - Scene.Now());
	TestEqual(TEXT("**0.05 s before they are due, no arrow falls**"), Boss->VolleyArrowsFalling().Num(), 0);
	Advance(Scene.World, Boss, 0.1f);
	const TArray<TWeakObjectPtr<ACataclysmProjectile>> Arrows = Copy(Boss->VolleyArrowsFalling());
	if (!TestEqual(TEXT("**0.05 s after, sixteen fall onto each of its two quarters**"), Arrows.Num(),
				   2 * FCataclysmFallingArrow::WarlordVolleyArrowsPerQuarter))
	{
		return false;
	}
	TestEqual(TEXT("**the model alone, only seen, pointing along their fall**"), CountNotTheModelAlone(Arrows), 0);
	TestEqual(TEXT("**each falls for what was left of the warning when they were dropped**"),
			  CountFallingFor(Arrows, LandsAt - (FallsAt + 0.05f)), Arrows.Num());
	TestEqual(TEXT("CONTROL: the Volley has not fired"), Boss->VolleysFired(), 0);
	const TArray<FVector> Landed = LandEach(Arrows);
	TestEqual(TEXT("**sixteen land in the first marked quarter**"), CountIn(Shape, Landed, Boss->VolleyFirstQuarter()),
			  FCataclysmFallingArrow::WarlordVolleyArrowsPerQuarter);
	TestEqual(TEXT("**sixteen in the second**"), CountIn(Shape, Landed, Boss->VolleySecondQuarter()),
			  FCataclysmFallingArrow::WarlordVolleyArrowsPerQuarter);
	TestEqual(TEXT("**none in the wall**"), CountByTheWall(Shape, Landed), 0);
	// OFF THE LINES BETWEEN THE QUARTERS, a drawn arrow's width, in every quarter: without that margin the spread puts a
	// Volley's arrow 7 cm from a line (worked out from the seeded spread, not measured), on the path between two quarters.
	int32 OnALine = 0;
	for (const ECataclysmArenaQuarter Quarter : {ECataclysmArenaQuarter::EastNorth, ECataclysmArenaQuarter::EastSouth,
												 ECataclysmArenaQuarter::WestNorth, ECataclysmArenaQuarter::WestSouth})
	{
		for (const FVector& Point : Warlord_t::ArrowPointsIn(Shape, Quarter,
															  FCataclysmFallingArrow::WarlordVolleyArrowsPerQuarter, 0.0f))
		{
			OnALine += FMath::Abs(Point.X - Shape.Centre.X) < FCataclysmFallingArrow::VolleyArrowDrawnRadiusCm
						   || FMath::Abs(Point.Y - Shape.Centre.Y) < FCataclysmFallingArrow::VolleyArrowDrawnRadiusCm
						   ? 1 : 0;
		}
	}
	TestEqual(TEXT("**no arrow, in any quarter, lands within a drawn arrow's width of a line between quarters**"),
			  OnALine, 0);

	Advance(Scene.World, Boss, LandsAt + 0.05f - Scene.Now());
	TestEqual(TEXT("**the Volley fires at its own time**"), Boss->VolleysFired(), 1);
	TestEqual(TEXT("**and its arrows are let go**"), Boss->VolleyArrowsFalling().Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordADroppedVolleyTakesItsArrows,
	"Cataclysm.Warlord.AVolleyDroppedWhileItsArrowsFallTakesThemAway",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** A Volley the brain drops while its arrows fall takes them away: no arrow lands on a Volley that does not fire. */
bool FCataclysmWarlordADroppedVolleyTakesItsArrows::RunTest(const FString&)
{
	using namespace CataclysmWarlordFallingTest;
	FVolleyScene Scene;
	if (!Scene.MakeVolley(*this))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Scene.World); };
	Warlord_t* Boss = Scene.Boss;
	Scene.WindUp(Scene.Player);
	Advance(Scene.World, Boss, Scene.Brain->WindUpLandsAt - ACataclysmProjectile::SecondsToFall + 0.05f - Scene.Now());
	const TArray<TWeakObjectPtr<ACataclysmProjectile>> Arrows = Copy(Boss->VolleyArrowsFalling());
	if (!TestEqual(TEXT("set-up: its arrows fall"), CountStillThere(Arrows),
				   2 * FCataclysmFallingArrow::WarlordVolleyArrowsPerQuarter))
	{
		return false;
	}
	Scene.Brain->WindingUpAbility = INDEX_NONE;
	Advance(Scene.World, Boss, 0.05f);
	TestFalse(TEXT("CONTROL: the Volley is given up"), Boss->IsVolleyWarning());
	TestEqual(TEXT("**its falling arrows are taken away**"), CountStillThere(Arrows), 0);
	TestEqual(TEXT("**and he holds none**"), Boss->VolleyArrowsFalling().Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordTheSalvosArrowsFall,
	"Cataclysm.Warlord.ASalvosArrowsFallTwelveOntoEachOfItsQuartersAndGoIfItsLastStandardBreaksAsTheyFall",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Twelve arrows fall onto each of a salvo's two quarters from 0.75 s before it fires, read from its own due time; and
 * a salvo that will not fire, its standards broken as they fall, takes them away.
 */
bool FCataclysmWarlordTheSalvosArrowsFall::RunTest(const FString&)
{
	using namespace CataclysmWarlordFallingTest;
	FReforgedScene Scene;
	if (!Scene.MakeReforged(*this))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Scene.World); };
	Warlord_t* Boss = Scene.Boss;
	Scene.Into(2);
	Scene.Run(6.0f);
	if (!TestEqual(TEXT("set-up: three standards stand"), Boss->StandardsStanding(), 3))
	{
		return false;
	}
	Scene.WindUp(Scene.Player);
	Advance(Scene.World, Boss, 3.05f);
	if (!TestTrue(TEXT("set-up: the Volley fired and a salvo is marked"), Boss->VolleysFired() == 1 && Boss->IsSalvoMarked()))
	{
		return false;
	}
	// THE VOLLEY'S OWN ARROWS LANDED, as they do in play: this world steps no projectile on its own.
	LandEverythingFalling(Scene.World, Boss);
	const float DueAt = Boss->SalvoDueAtSeconds();
	const float FallsAt = DueAt - ACataclysmProjectile::SecondsToFall;

	Advance(Scene.World, Boss, FallsAt - 0.05f - Scene.Now());
	TestEqual(TEXT("**0.05 s before they are due, no salvo arrow falls**"), Boss->SalvoArrowsFalling().Num(), 0);
	Advance(Scene.World, Boss, 0.1f);
	const TArray<TWeakObjectPtr<ACataclysmProjectile>> Arrows = Copy(Boss->SalvoArrowsFalling());
	if (!TestEqual(TEXT("**0.05 s after, twelve fall onto each of its two quarters**"), Arrows.Num(),
				   2 * FCataclysmFallingArrow::SalvoArrowsPerQuarter))
	{
		return false;
	}
	TestEqual(TEXT("**the model alone, only seen, pointing along their fall**"), CountNotTheModelAlone(Arrows), 0);
	TestEqual(TEXT("**each falls for what was left before the salvo when they were dropped**"),
			  CountFallingFor(Arrows, DueAt - (FallsAt + 0.05f)), Arrows.Num());
	for (const TWeakObjectPtr<ACataclysmEnemyCharacter>& Standard : Boss->Standards())
	{
		KillIt(Scene.Player, Standard.Get());
	}
	TestEqual(TEXT("CONTROL: no standard stands"), Boss->StandardsStanding(), 0);
	Advance(Scene.World, Boss, 0.05f);
	TestEqual(TEXT("**its arrows are taken away, as this salvo will not fire**"), CountStillThere(Arrows), 0);
	Advance(Scene.World, Boss, DueAt + 0.05f - Scene.Now());
	TestEqual(TEXT("CONTROL: and it did not fire"), Boss->SalvosFired(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordTheSalvosArrowsLand,
	"Cataclysm.Warlord.ASalvosArrowsLandInItsTwoQuartersAndAreLetGoAsItFires",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** A salvo's twelve and twelve land in its two marked quarters, inside the wall, and are let go as it fires. */
bool FCataclysmWarlordTheSalvosArrowsLand::RunTest(const FString&)
{
	using namespace CataclysmWarlordFallingTest;
	FReforgedScene Scene;
	if (!Scene.MakeReforged(*this))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Scene.World); };
	Warlord_t* Boss = Scene.Boss;
	const FCataclysmColosseumShape Shape = Scene.Floor->ColosseumShape();
	Scene.Into(2);
	Scene.Run(6.0f);
	Scene.WindUp(Scene.Player);
	Advance(Scene.World, Boss, 3.05f);
	if (!TestTrue(TEXT("set-up: a salvo is marked"), Boss->IsSalvoMarked()))
	{
		return false;
	}
	LandEverythingFalling(Scene.World, Boss);
	const float DueAt = Boss->SalvoDueAtSeconds();
	Advance(Scene.World, Boss, DueAt - ACataclysmProjectile::SecondsToFall + 0.05f - Scene.Now());
	const TArray<TWeakObjectPtr<ACataclysmProjectile>> Arrows = Copy(Boss->SalvoArrowsFalling());
	const TArray<FVector> Landed = LandEach(Arrows);
	TestEqual(TEXT("**twelve land in its first quarter**"), CountIn(Shape, Landed, Boss->SalvoFirstQuarter()),
			  FCataclysmFallingArrow::SalvoArrowsPerQuarter);
	TestEqual(TEXT("**twelve in its second**"), CountIn(Shape, Landed, Boss->SalvoSecondQuarter()),
			  FCataclysmFallingArrow::SalvoArrowsPerQuarter);
	TestEqual(TEXT("**none in the wall**"), CountByTheWall(Shape, Landed), 0);
	TestEqual(TEXT("CONTROL: it has not fired"), Boss->SalvosFired(), 0);
	Advance(Scene.World, Boss, DueAt + 0.05f - Scene.Now());
	TestEqual(TEXT("**the salvo fires at its own time**"), Boss->SalvosFired(), 1);
	TestEqual(TEXT("**and its arrows are let go, not taken away**"), CountStillThere(Arrows), Arrows.Num());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordKingsfallsArrowsFall,
	"Cataclysm.Warlord.KingsfallsThirtyTwoArrowsFallOnTheSandOffTheStoneFromThreeQuartersOfASecondBeforeItFires",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Thirty-two arrows, eight over each quarter, fall onto the sand off the centre stone from 0.75 s before Kingsfall fires,
 * read from the brain's own landing time; and they are let go as it fires.
 */
bool FCataclysmWarlordKingsfallsArrowsFall::RunTest(const FString&)
{
	using namespace CataclysmWarlordFallingTest;
	FMakeWayScene Scene;
	if (!Scene.MakeMakeWay(*this, 1000.0f))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Scene.World); };
	Warlord_t* Boss = Scene.Boss;
	const FCataclysmColosseumShape Shape = Scene.Floor->ColosseumShape();
	Scene.IntoHisThirdLife();
	Advance(Scene.World, Boss, Boss->NextKingsfallAtSeconds() - Scene.Now() + 0.05f);
	if (!TestTrue(TEXT("set-up: a Kingsfall is due"), Boss->IsKingsfallDue(Scene.Now())))
	{
		return false;
	}
	LandEverythingFalling(Scene.World, Boss);
	Scene.WindUpKingsfall();
	const float LandsAt = Scene.Brain->WindUpLandsAt;
	const float FallsAt = LandsAt - ACataclysmProjectile::SecondsToFall;
	Scene.Run(1.3f);
	if (!TestEqual(TEXT("set-up: he is on the stone"), static_cast<int32>(Boss->KingsfallStageNow()),
				   static_cast<int32>(Warlord_t::EKingsfallStage::Warning)))
	{
		return false;
	}

	Advance(Scene.World, Boss, FallsAt - 0.05f - Scene.Now());
	TestEqual(TEXT("**0.05 s before they are due, no arrow falls**"), Boss->KingsfallArrowsFalling().Num(), 0);
	Advance(Scene.World, Boss, 0.1f);
	const TArray<TWeakObjectPtr<ACataclysmProjectile>> Arrows = Copy(Boss->KingsfallArrowsFalling());
	if (!TestEqual(TEXT("**0.05 s after, thirty-two fall**"), Arrows.Num(), FCataclysmFallingArrow::KingsfallArrows))
	{
		return false;
	}
	TestEqual(TEXT("**the model alone, only seen, pointing along their fall**"), CountNotTheModelAlone(Arrows), 0);
	TestEqual(TEXT("**each falls for what was left of the warning when they were dropped**"),
			  CountFallingFor(Arrows, LandsAt - (FallsAt + 0.05f)), Arrows.Num());
	Advance(Scene.World, Boss, LandsAt - 0.05f - Scene.Now());
	TestEqual(TEXT("CONTROL: 0.05 s before its time it has not fired"), Boss->KingsfallsFired(), 0);
	const TArray<FVector> Landed = LandEach(Arrows);
	for (const ECataclysmArenaQuarter Quarter : {ECataclysmArenaQuarter::EastNorth, ECataclysmArenaQuarter::EastSouth,
												 ECataclysmArenaQuarter::WestNorth, ECataclysmArenaQuarter::WestSouth})
	{
		TestEqual(*FString::Printf(TEXT("**eight land in the %s quarter**"), FCataclysmColosseumShape::QuarterName(Quarter)),
				  CountIn(Shape, Landed, Quarter), FCataclysmFallingArrow::KingsfallArrows / 4);
	}
	int32 OnTheStone = 0;
	for (const FVector& Point : Landed)
	{
		OnTheStone += FVector::Dist2D(Point, Shape.Centre) <= Warlord_t::KingsfallStoneRadiusCm ? 1 : 0;
	}
	TestEqual(TEXT("**none on the centre stone, which the army does not fire on**"), OnTheStone, 0);
	TestEqual(TEXT("**none in the wall**"), CountByTheWall(Shape, Landed), 0);
	Scene.FireKingsfall();
	TestEqual(TEXT("CONTROL: it fires"), Boss->KingsfallsFired(), 1);
	TestEqual(TEXT("**and its arrows are let go, not taken away**"), CountStillThere(Arrows), Arrows.Num());
	TestEqual(TEXT("**he holds none**"), Boss->KingsfallArrowsFalling().Num(), 0);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordWalksOutOfHisLastSwing,
	"Cataclysm.Warlord.HeWalksOutOfHisLastSwingsClipInsteadOfSlidingInIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** About 1.6 seconds of the third swing's clip are left after its blow, when nothing holds him in place any more. */
bool FCataclysmWarlordWalksOutOfHisLastSwing::RunTest(const FString&)
{
	using namespace CataclysmWarlordTest;
	FWarlordScene Scene;
	if (!Scene.Make(*this))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Scene.World); };
	Warlord_t* Boss = Scene.Boss;
	// WHETHER A CLIP WITH FIVE SECONDS LEFT ENDS WHEN HE MOVES AT `WalkCm`, his brain winding nothing up.
	const auto EndsWhen = [&](float WalkCm)
	{
		Boss->OneShotEndsAtSeconds = static_cast<float>(Scene.World->GetTimeSeconds()) + 5.0f;
		Boss->GetCharacterMovement()->Velocity = FVector(WalkCm, 0.0f, 0.0f);
		Boss->UpdateLoopingAnimation();
		Boss->GetCharacterMovement()->Velocity = FVector::ZeroVector;
		return Boss->OneShotEndsAtSeconds <= 0.0f;
	};
	Boss->UseEnemyAbility(Warlord_t::SwordChainAbility, Scene.InFront, Scene.InFront->GetActorLocation());
	UntilTheSwingStrikes(Scene.World, Boss);
	// THE SECOND SWING'S OWN IS TAKEN AWAY, so what the loop waits for is the third's.
	Boss->bWindUpsClipPlays = false;
	for (int32 Step = 0; Step < 40 && !Boss->bWindUpsClipPlays; ++Step)
	{
		Advance(Scene.World, Boss, 0.05f);
	}
	TestEqual(TEXT("set-up: his third swing is under way"), Boss->SwingUnderWay(), 2);
	TestTrue(TEXT("set-up: and its clip has begun"), Boss->bWindUpsClipPlays);
	TestFalse(TEXT("CONTROL: pushed before it strikes, the clip goes on"), EndsWhen(200.0f));
	UntilTheSwingStrikes(Scene.World, Boss);
	TestFalse(TEXT("set-up: it has struck, and the chain is over"), Boss->IsChaining());
	TestFalse(TEXT("CONTROL: standing still, he plays the clip to its end"), EndsWhen(0.0f));
	TestTrue(TEXT("WALKING AFTER THE BLOW, WHAT IS LEFT OF THE CLIP ENDS"), EndsWhen(200.0f));
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarlordStoppedClipIsOver,
	"Cataclysm.Warlord.AClipHeStopsIsOverAtOnceWhateverTheTime",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** The clip's end was written as the time now, rounded to a float, which can be later than now. */
bool FCataclysmWarlordStoppedClipIsOver::RunTest(const FString&)
{
	using namespace CataclysmWarlordTest;
	FWarlordScene Scene;
	if (!Scene.Make(*this))
	{
		return false;
	}
	ON_SCOPE_EXIT { TearDown(Scene.World); };
	Warlord_t* Boss = Scene.Boss;
	const double RoundsUp = 1000.00004;
	TestTrue(TEXT("CONTROL: this time is rounded to a later one"), static_cast<double>(static_cast<float>(RoundsUp)) > RoundsUp);
	Scene.World->TimeSeconds = RoundsUp;
	// AN EMPTY CLIP MADE HERE, put where the pack's stands: the record is protected, so by its name.
	UAnimSequence* Pointing = NewObject<UAnimSequence>(Boss);
	const FObjectProperty* Slot = FindFProperty<FObjectProperty>(Warlord_t::StaticClass(), TEXT("VolleyAnimation"));
	if (!TestNotNull(TEXT("set-up: his pointing clip's place"), Slot))
	{
		return false;
	}
	Slot->SetObjectPropertyValue_InContainer(Boss, Pointing);
	Boss->BeginEnemyAbilityWindUp(Warlord_t::VolleyAbility, Scene.InFront);
	Boss->LastPlayedAnimation = Pointing;
	Boss->OneShotEndsAtSeconds = 1010.0f;
	TestTrue(TEXT("CONTROL: he points until they fire"), Boss->IsPlayingAOneShot());
	Boss->UseEnemyAbility(Warlord_t::VolleyAbility, Scene.InFront, Scene.InFront->GetActorLocation());
	TestFalse(TEXT("ONCE THEY FIRE, HIS POINTING IS OVER IN THE SAME MOMENT"), Boss->IsPlayingAOneShot());
	return true;
}

#endif // WITH_AUTOMATION_TESTS
