// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimSequence.h"
#include "Character/CataclysmCreatureAnimInstance.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmKneel.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestWorld.h"

/** Every stunned enemy drops to one knee (`FCataclysmKneel`). On the player's own body, whose clip is in git, so that no pack is needed. */
namespace CataclysmKneelTest
{
	const TCHAR* Body = TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple");
	const TCHAR* Stands = TEXT("/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle.MM_Idle");

	ACataclysmEnemyCharacter* Spawn(UWorld* World, const FVector& Where, const ECataclysmTeam Team)
	{
		ACataclysmEnemyCharacter* Enemy = World->SpawnActor<ACataclysmEnemyCharacter>(Where, FRotator::ZeroRotator);
		if (Enemy)
		{
			Enemy->SetGenericTeamId(UCataclysmTeams::IdFor(Team));
			Enemy->SetHealth(1000.0f);
		}
		return Enemy;
	}

	/** The animation updated and the pose evaluated at once, as `CataclysmCreatureAnimTests.cpp` does. */
	void Advance(USkeletalMeshComponent* Mesh, const float Seconds)
	{
		constexpr float Step = 0.05f;
		for (float Done = 0.0f; Done < Seconds - KINDA_SMALL_NUMBER; Done += Step)
		{
			Mesh->TickAnimation(Step, /*bNeedsValidRootMotion=*/false);
			Mesh->RefreshBoneTransforms(nullptr);
		}
	}

	FVector Bone(const USkeletalMeshComponent* Mesh, const TCHAR* Name)
	{
		const int32 Index = Mesh->GetBoneIndex(FName(Name));
		return Mesh->GetComponentSpaceTransforms().IsValidIndex(Index)
			? Mesh->GetComponentSpaceTransforms()[Index].GetLocation() : FVector::ZeroVector;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmKneelWhenTest,
	"Cataclysm.Kneel.AStunnedEnemyKneelsAndOneThatIsKnockedDownOrDeadDoesNot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmKneelWhenTest::RunTest(const FString&)
{
	using namespace CataclysmKneelTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmEnemyCharacter* By = Spawn(World, FVector::ZeroVector, ECataclysmTeam::Players);
	ACataclysmEnemyCharacter* Stunned = Spawn(World, FVector(300.0f, 0.0f, 0.0f), ECataclysmTeam::Monsters);
	ACataclysmEnemyCharacter* Dies = Spawn(World, FVector(600.0f, 0.0f, 0.0f), ECataclysmTeam::Monsters);
	if (!By || !Stunned || !Dies)
	{
		AddError(TEXT("set-up: three enemies"));
		return false;
	}

	TestFalse(TEXT("CONTROL: an enemy that is not stunned does not kneel"), FCataclysmKneel::Kneels(Stunned));
	TestTrue(TEXT("set-up: the stun lands"), UCataclysmSkillEffects::ApplyStun(By, Stunned, 1.5f, 1.0f, /*bStunIsDesigned=*/true));
	TestTrue(TEXT("a stunned enemy kneels"), FCataclysmKneel::Kneels(Stunned));
	// THE GAME REFUSES A KNOCKDOWN WITHIN FIVE SECONDS OF A STUN (`StunImmuneTag`), so the second state is put on by its tag.
	UAbilitySystemComponent* const Holds = UCataclysmTargeting::AbilitySystemOf(Stunned);
	if (!TestNotNull(TEXT("set-up: the stunned one's abilities"), Holds))
	{
		return false;
	}
	Holds->AddLooseGameplayTag(UCataclysmSkillEffects::KnockedDownTag());
	TestTrue(TEXT("set-up: it is stunned still, and knocked down"),
			 UCataclysmSkillEffects::IsStunned(Stunned) && UCataclysmSkillEffects::IsKnockedDown(Stunned));
	TestFalse(TEXT("knocked down as well, it lies and does not kneel"), FCataclysmKneel::Kneels(Stunned));

	TestTrue(TEXT("set-up: the other stun lands"), UCataclysmSkillEffects::ApplyStun(By, Dies, 1.5f, 1.0f, /*bStunIsDesigned=*/true));
	TestTrue(TEXT("set-up: it kneels"), FCataclysmKneel::Kneels(Dies));
	Dies->HandleDeath();
	TestFalse(TEXT("one that dies on its knee kneels no longer"), FCataclysmKneel::Kneels(Dies));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmKneelPoseTest,
	"Cataclysm.Kneel.TheBodyGoesDownOnItsKneeStaysStillThereAndGetsUpAgain",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmKneelPoseTest::RunTest(const FString&)
{
	using namespace CataclysmKneelTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmEnemyCharacter* By = Spawn(World, FVector::ZeroVector, ECataclysmTeam::Players);
	ACataclysmEnemyCharacter* Enemy = Spawn(World, FVector(300.0f, 0.0f, 0.0f), ECataclysmTeam::Monsters);
	USkeletalMesh* Wears = LoadObject<USkeletalMesh>(nullptr, Body);
	UAnimSequence* Idle = LoadObject<UAnimSequence>(nullptr, Stands);
	USkeletalMeshComponent* Mesh = Enemy ? Enemy->GetMesh() : nullptr;
	if (!By || !Mesh || !Wears || !Idle)
	{
		AddError(TEXT("set-up: two enemies, the player's body and its standing clip"));
		return false;
	}
	Mesh->SetSkeletalMesh(Wears);
	UCataclysmCreatureAnimInstance* Instance = UCataclysmCreatureAnimInstance::UseOn(Mesh);
	UAnimSequence* Clip = FCataclysmKneel::ClipFor(Wears);
	if (!TestNotNull(TEXT("set-up: the instance"), Instance) || !TestNotNull(TEXT("the player's body has its clip"), Clip))
	{
		return false;
	}
	UCataclysmCreatureAnimInstance::PlayLoop(Mesh, Idle, /*bLooping=*/true);
	Advance(Mesh, 0.5f);
	const double HeadStands = Bone(Mesh, TEXT("head")).Z;
	const double KneeStands = Bone(Mesh, TEXT("calf_r")).Z;

	TestTrue(TEXT("set-up: the stun lands"), UCataclysmSkillEffects::ApplyStun(By, Enemy, 1.5f, 1.0f, /*bStunIsDesigned=*/true));
	TestTrue(TEXT("the stun itself lays the clip over the loop"), Instance->GetHeldClip() == Clip);
	Advance(Mesh, FCataclysmKneel::DownSeconds + 0.1f);
	const FVector Knee = Bone(Mesh, TEXT("calf_r"));
	const FVector Hand = Bone(Mesh, TEXT("hand_r"));
	const double HeadKneels = Bone(Mesh, TEXT("head")).Z;
	AddInfo(FString::Printf(TEXT("KNEE: head %.1f cm standing, %.1f kneeling; right knee %.1f and %.1f; right hand %.1f high"),
							HeadStands, HeadKneels, KneeStands, Knee.Z, Hand.Z));
	TestTrue(TEXT("CONTROL: standing, the knee is far off the floor"), KneeStands > 35.0);
	TestTrue(TEXT("the right knee is on the floor"), Knee.Z > 0.0 && Knee.Z < 12.0);
	TestTrue(TEXT("the right hand too"), Hand.Z > 0.0 && Hand.Z < 20.0);
	TestTrue(TEXT("and the head is much lower"), HeadKneels < 0.62 * HeadStands);

	double Slides = 0.0;
	for (int32 Step = 0; Step < 12; ++Step)
	{
		Advance(Mesh, 0.2f);
		Slides = FMath::Max3(Slides, FVector::Dist(Knee, Bone(Mesh, TEXT("calf_r"))), FVector::Dist(Hand, Bone(Mesh, TEXT("hand_r"))));
	}
	TestTrue(FString::Printf(TEXT("neither hand nor knee slides in a whole loop: %.2f cm"), Slides), Slides < 1.0);

	Enemy->HandleDeath();
	TestNull(TEXT("dead, nothing is held over its fall"), Instance->GetHeldClip());
	Advance(Mesh, FCataclysmKneel::UpSeconds + 0.1f);
	TestEqual(TEXT("and none of the knee is seen"), Instance->GetHeldShare(), 0.0f);
	TestTrue(TEXT("the pose under it is back"), FMath::IsNearlyEqual(Bone(Mesh, TEXT("head")).Z, HeadStands, 4.0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmKneelSagTest,
	"Cataclysm.Kneel.ABodyWithoutAClipStopsLeansAndComesBack",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** The player's body under another name, for which there is no clip. The stun itself does it, and its end undoes it. */
bool FCataclysmKneelSagTest::RunTest(const FString&)
{
	using namespace CataclysmKneelTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmEnemyCharacter* By = Spawn(World, FVector::ZeroVector, ECataclysmTeam::Players);
	ACataclysmEnemyCharacter* Enemy = Spawn(World, FVector(300.0f, 0.0f, 0.0f), ECataclysmTeam::Monsters);
	const USkeletalMesh* Like = LoadObject<USkeletalMesh>(nullptr, Body);
	USkeletalMesh* Wears = Like ? DuplicateObject<USkeletalMesh>(Like, GetTransientPackage(), TEXT("ABodyThatCannotKneel")) : nullptr;
	USkeletalMeshComponent* Mesh = Enemy ? Enemy->GetMesh() : nullptr;
	if (!By || !Mesh || !Wears || !TestNull(TEXT("set-up: there is no clip for it"), FCataclysmKneel::ClipFor(Wears)))
	{
		AddError(TEXT("set-up: two enemies and a body without a clip"));
		return false;
	}
	Mesh->SetSkeletalMesh(Wears);
	const FTransform Stood = Mesh->GetRelativeTransform();
	const auto HeadAheadCm = [&]() { return (Mesh->GetComponentTransform().TransformPosition(FVector(0.0, 0.0, 170.0)) - Enemy->GetActorLocation()) | Enemy->GetActorForwardVector(); };
	const double AheadBefore = HeadAheadCm();

	TestTrue(TEXT("set-up: the stun lands"), UCataclysmSkillEffects::ApplyStun(By, Enemy, 1.5f, 1.0f, /*bStunIsDesigned=*/true));
	CataclysmTestWorld::RunClock(World, FCataclysmKneel::StopsSeconds + 0.1f);
	TestEqual(TEXT("**WHAT IT PLAYS STANDS STILL**"), Mesh->GlobalAnimRateScale, 0.0f);
	const FVector Up = Mesh->GetComponentTransform().GetRotation().GetUpVector();
	TestEqual(TEXT("**IT LEANS**"), static_cast<float>(FMath::RadiansToDegrees(FMath::Acos(Up.Z))), FCataclysmKneel::LeansDegrees, 0.5f);
	TestTrue(TEXT("forward"), HeadAheadCm() > AheadBefore + 25.0);

	// SOMEBODY ELSE MOVES THE BODY MEANWHILE, and that stays.
	Mesh->AddRelativeLocation(FVector(0.0, 7.0, 0.0));
	UAbilitySystemComponent* const Its = UCataclysmTargeting::AbilitySystemOf(Enemy);
	FGameplayTagContainer Stun;
	Stun.AddTag(UCataclysmSkillEffects::StunnedTag());
	Its->RemoveActiveEffectsWithGrantedTags(Stun);
	TestFalse(TEXT("set-up: the stun is over"), UCataclysmSkillEffects::IsStunned(Enemy));
	CataclysmTestWorld::RunClock(World, FCataclysmKneel::UpSeconds + 0.1f);
	TestEqual(TEXT("it plays on"), Mesh->GlobalAnimRateScale, 1.0f);
	TestTrue(TEXT("**AND STANDS AS BEFORE**"), Mesh->GetRelativeTransform().GetRotation().Equals(Stood.GetRotation(), 0.001));
	TestTrue(TEXT("with what the other has moved"),
			 FVector::Dist(Mesh->GetRelativeLocation(), Stood.GetLocation()) > 6.0 && FVector::Dist(Mesh->GetRelativeLocation(), Stood.GetLocation()) < 8.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmKneelBodiesTest,
	"Cataclysm.Kneel.EveryBodyThatHasAPackHereHasItsClip",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmKneelBodiesTest::RunTest(const FString&)
{
	const TArray<FString> Paths = FCataclysmKneel::PathsFor(TEXT("Rampage"));
	TestTrue(TEXT("a pack's clip lies where git does not look"), Paths[0] == TEXT("/Game/EnemyMovementsFromPacks/Kneel_Rampage.Kneel_Rampage"));
	const USkeletalMesh* Brute = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/ParagonRampage/Characters/Heroes/Rampage/Meshes/Rampage.Rampage"),
														   nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Brute)
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the packs are not here, so whether the Brute has its clip was NOT checked."));
		return true;
	}
	TestNotNull(TEXT("the Brute has its clip"), FCataclysmKneel::ClipFor(Brute));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
