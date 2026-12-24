// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmMinionBodies.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "Animation/AnimSequence.h"
#include "Character/CataclysmGatekeeperCharacter.h"
#include "Character/CataclysmImpBodies.h"
#include "Character/CataclysmImpCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Character/CataclysmVoidlingCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Interface/CataclysmCombatOverlay.h"
#include "Materials/MaterialInterface.h"
#include "Misc/ScopeExit.h"
#include "Save/CataclysmSaveApply.h"
#include "Save/CataclysmSaveGather.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * The ten bodies of an Imp (`FCataclysmImpBodies`), the enemy's and the player's own. WHAT THEY LOOK LIKE IS NOT CHECKED: that is
 * for eyes. The Imp's figures and rules are in `Cataclysm.Imp.`, the bodies of all minions in `Cataclysm.MinionBodies.`.
 */
namespace CataclysmImpBodiesTest
{
	ACataclysmImpCharacter* SpawnImp(UWorld* World, const FVector& Where)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		return World->SpawnActor<ACataclysmImpCharacter>(ACataclysmImpCharacter::StaticClass(), Where, FRotator::ZeroRotator, Params);
	}

	bool SkippedWithoutFiles(FAutomationTestBase& Test, const ACataclysmImpCharacter* Imp, const TCHAR* NotChecked)
	{
		if (Imp && Imp->GetMesh() && Imp->GetMesh()->GetSkeletalMeshAsset() && Imp->IdleAnimation)
		{
			return false;
		}
		CataclysmTestSkip::ReportSkippedHalf(Test, FString::Printf(TEXT("the Imp's bodies are not present: %s"), NotChecked));
		return true;
	}

	/** The movement in a clip's name: `Stunned` of `Imp_Stunned_HeavyL`. */
	FString MovementOf(const UAnimSequence* Clip)
	{
		FString Name = Clip ? Clip->GetName() : FString();
		Name.RemoveFromStart(TEXT("Imp_"));
		int32 At = INDEX_NONE;
		return Name.FindLastChar(TEXT('_'), At) ? Name.Left(At) : Name;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmImpBodiesInTurnTest,
	"Cataclysm.ImpBodies.EachImpWearsTheNextBodyAndPlaysTheMovementsOfItsArm",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmImpBodiesInTurnTest::RunTest(const FString&)
{
	using namespace CataclysmImpBodiesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	TSet<int32> Worn;
	ACataclysmImpCharacter* Last = nullptr;
	for (int32 Index = 0; Index < FCataclysmImpBodies::Count; ++Index)
	{
		ACataclysmImpCharacter* const Imp = SpawnImp(World, FVector(300.0f * Index, 0.0f, 0.0f));
		if (!TestNotNull(TEXT("an Imp"), Imp))
		{
			return false;
		}
		Worn.Add(Imp->GetBody());
		Last = Imp;
	}
	TestEqual(TEXT("**TEN IMPS IN A ROW ARE TEN DIFFERENT ONES**"), Worn.Num(), FCataclysmImpBodies::Count);
	const int32 Was = Last->GetBody();
	Last->ResolveBody();
	TestEqual(TEXT("one that is dressed again keeps its body"), Last->GetBody(), Was);

	if (SkippedWithoutFiles(*this, Last, TEXT("whether each wears the files of its own body was not checked.")))
	{
		return true;
	}
	for (const FString& File : FCataclysmImpBodies::Files())
	{
		TestNotNull(FString::Printf(TEXT("%s is there"), *File), FSoftObjectPath(File).TryLoad());
	}
	for (int32 Body = 0; Body < FCataclysmImpBodies::Count; ++Body)
	{
		Last->ChooseItsBody(Body);
		Last->ResolveBody();
		TestEqual(TEXT("it wears the body it was given"), Last->GetMesh()->GetSkeletalMeshAsset()->GetPathName(),
				  FCataclysmImpBodies::MeshPath(Body));
		const TCHAR* const Arm = FCataclysmImpBodies::bHeavyOnTheLeft[Body] ? TEXT("_HeavyL") : TEXT("_HeavyR");
		TArray<TObjectPtr<UAnimSequence>> Clips = {Last->IdleAnimation, Last->JogAnimation};
		Clips.Append(Last->RendAnimations);
		Clips.Append(Last->DeathAnimations);
		Clips.Append(Last->HitReactionAnimations);
		TestEqual(TEXT("standing, running, five swipes, three deaths, four flinches"), Clips.Num(), 14);
		for (const UAnimSequence* const Clip : Clips)
		{
			TestTrue(FString::Printf(TEXT("**%s OF BODY %d IS THE ONE FOR ITS ARM**"), Clip ? *Clip->GetName() : TEXT("nothing"), Body + 1),
					 Clip && Clip->GetName().EndsWith(Arm));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmImpBodiesAfterALoadTest,
	"Cataclysm.ImpBodies.ALoadGivesAnImpAndAVoidlingTheBodyTheyWore",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmImpBodiesAfterALoadTest::RunTest(const FString&)
{
	using namespace CataclysmImpBodiesTest;
	// THE VOIDLING WEARS ITS OWN BODIES ONLY WITH THIS SWITCH, until the owner has judged them.
	IConsoleVariable* const OwnBodies = IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.OwnBodies"));
	if (!TestNotNull(TEXT("the switch for the bodies of our own"), OwnBodies))
	{
		return false;
	}
	const int32 WasSet = OwnBodies->GetInt();
	OwnBodies->SetWithCurrentPriority(1);
	ON_SCOPE_EXIT { OwnBodies->SetWithCurrentPriority(WasSet); };
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	const TSubclassOf<ACataclysmEnemyCharacter> Kinds[] = {ACataclysmImpCharacter::StaticClass(), ACataclysmVoidlingCharacter::StaticClass()};
	for (const TSubclassOf<ACataclysmEnemyCharacter>& Kind : Kinds)
	{
		TArray<FCataclysmSavedCreature> Records;
		for (int32 Index = 0; Index < 3; ++Index)
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			ACataclysmEnemyCharacter* const Made =
				World->SpawnActor<ACataclysmEnemyCharacter>(Kind, FVector(300.0f * Index, 0.0f, 0.0f), FRotator::ZeroRotator, Params);
			if (!TestNotNull(TEXT("set-up: one of them"), Made)
				|| !TestTrue(TEXT("set-up: it has chosen a body"), Made->WhichBody != INDEX_NONE))
			{
				return false;
			}
			Made->SetHealth(100.0f);
			Records.Add(FCataclysmSaveGather::CreatureFrom(*Made));
			TestEqual(TEXT("the save says which"), Records.Last().WhichBody, Made->WhichBody);
		}
		TestTrue(TEXT("CONTROL: three made in a row wear three bodies"),
				 Records[0].WhichBody != Records[1].WhichBody && Records[1].WhichBody != Records[2].WhichBody);
		// THE LAST FIRST, so that counting on would give each another one.
		for (int32 Index = 2; Index >= 0; --Index)
		{
			const ACataclysmEnemyCharacter* const Back = FCataclysmSaveApply::CreatureInto(*World, Records[Index]);
			if (!TestNotNull(TEXT("set-up: it is back"), Back))
			{
				return false;
			}
			TestEqual(FString::Printf(TEXT("**%s %d WEARS THE BODY IT WORE**"), *Kind->GetName(), Index + 1), Back->WhichBody,
					  Records[Index].WhichBody);
			const ACataclysmImpCharacter* const Imp = Cast<ACataclysmImpCharacter>(Back);
			if (Imp && Imp->GetMesh() && Imp->GetMesh()->GetSkeletalMeshAsset())
			{
				TestEqual(TEXT("and is seen in it"), Imp->GetMesh()->GetSkeletalMeshAsset()->GetPathName(),
						  FCataclysmImpBodies::MeshPath(Records[Index].WhichBody));
			}
		}
		// A SAVE WRITTEN BEFORE IT SAID WHICH.
		FCataclysmSavedCreature Older = Records[0];
		Older.WhichBody = FCataclysmSavedCreature().WhichBody;
		const ACataclysmEnemyCharacter* const FromOlder = FCataclysmSaveApply::CreatureInto(*World, Older);
		TestTrue(TEXT("**ONE OF AN OLDER SAVE IS GIVEN A BODY AS A NEW ONE IS**"), FromOlder && FromOlder->WhichBody >= 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmImpBodiesClawOutTest,
	"Cataclysm.ImpBodies.TheGatekeepersImpsClawOutOfTheGroundAndDoNothingBeforeTheyStand",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmImpBodiesClawOutTest::RunTest(const FString&)
{
	using namespace CataclysmImpBodiesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACataclysmGatekeeperCharacter* const Boss = World->SpawnActor<ACataclysmGatekeeperCharacter>(
		ACataclysmGatekeeperCharacter::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
	if (!TestNotNull(TEXT("a Gatekeeper"), Boss))
	{
		return false;
	}
	Boss->UseEnemyAbility(ACataclysmGatekeeperCharacter::CallTheDamnedAbility, nullptr, Boss->GetActorLocation());
	if (!TestEqual(TEXT("its Imps"), Boss->CalledImps.Num(), ACataclysmGatekeeperCharacter::CallTheDamnedCount))
	{
		return false;
	}
	const double Floor = Boss->GetActorLocation().Z - Boss->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	// EACH TEN METRES FROM THE NEXT. They come out at places drawn by chance, and this world has no floor: one that stands over another
	// that is still in the ground would settle on its head.
	for (int32 Index = 0; Index < Boss->CalledImps.Num(); ++Index)
	{
		if (ACataclysmImpCharacter* const Imp = Boss->CalledImps[Index].Get())
		{
			Imp->SetActorLocation(FVector(1000.0 * (Index + 1), 0.0, Imp->GetActorLocation().Z), /*bSweep=*/false, nullptr,
								  ETeleportType::TeleportPhysics);
		}
	}
	for (int32 Index = 0; Index < Boss->CalledImps.Num(); ++Index)
	{
		ACataclysmImpCharacter* const Imp = Boss->CalledImps[Index].Get();
		if (!TestNotNull(TEXT("an Imp"), Imp))
		{
			return false;
		}
		const double Stands = Floor + Imp->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		const auto DrawnAt = [Imp] { return Imp->GetMesh()->GetComponentLocation().Z; };
		const bool bDressed = Imp->GetMesh()->GetSkeletalMeshAsset() != nullptr;
		TestTrue(TEXT("**IT CLIMBS**"), Imp->IsClimbing());
		TestTrue(TEXT("**AND DOES NOTHING HOSTILE**"), Imp->TakesNoHostileAction());
		TestTrue(TEXT("from below the floor"), Imp->GetActorLocation().Z < Floor);
		TestEqual(TEXT("**TO STAND ON THE FLOOR UNDER THE GATEKEEPER'S FEET**"), Imp->LocationToSave().Z, Stands, 0.01);
		if (bDressed)
		{
			TestEqual(TEXT("**ITS BODY IS DRAWN ON THE FLOOR FROM THE BEGINNING**"), DrawnAt(), Floor, 0.1);
			TestEqual(TEXT("**AND CLAWS ITS WAY OUT**"), MovementOf(Imp->LastPlayedAnimation), FString(TEXT("Climb")));
			TestFalse(TEXT("a blow does not break the movement off"), Imp->FlinchFrom(Imp->GetActorLocation() + FVector(100.0f, 0.0f, 0.0f)));
		}
		if (Index == 1)
		{
			Imp->StepTheClimb(0.3f);
			Imp->HandleDeath();
			TestEqual(TEXT("**ONE THAT DIES HALF WAY OUT LIES ON THE FLOOR**"), Imp->GetActorLocation().Z, Stands, 0.01);
			TestTrue(TEXT("and so does its body"), !bDressed || FMath::IsNearlyEqual(DrawnAt(), Floor, 0.1));
			continue;
		}
		Imp->StepTheClimb(ACataclysmImpCharacter::ClawsOutSeconds - 0.05f);
		Imp->UpdateLoopingAnimation();
		TestTrue(TEXT("**JUST BEFORE ITS TIME IS OVER IT STILL DOES NOTHING**"), Imp->IsClimbing() && Imp->TakesNoHostileAction());
		TestTrue(TEXT("its body is still drawn on the floor"), !bDressed || FMath::IsNearlyEqual(DrawnAt(), Floor, 0.1));
		Imp->StepTheClimb(0.06f);
		Imp->UpdateLoopingAnimation();
		TestFalse(TEXT("**THEN IT STANDS AND MAY STRIKE**"), Imp->IsClimbing() || Imp->TakesNoHostileAction());
		TestEqual(TEXT("where it was to stand"), Imp->GetActorLocation().Z, Stands, 0.01);
		TestTrue(TEXT("with its body on the floor"), !bDressed || FMath::IsNearlyEqual(DrawnAt(), Floor, 0.1));
	}
	const ACataclysmImpCharacter* const Placed = SpawnImp(World, FVector(3000.0f, 0.0f, 0.0f));
	TestFalse(TEXT("**AN IMP THAT NO SUCH RULE BRINGS STANDS THERE AT ONCE**"), !Placed || Placed->IsClimbing());
	SkippedWithoutFiles(*this, Placed, TEXT("where a climbing Imp's body is drawn was not checked."));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmImpBodiesSwipesTest,
	"Cataclysm.ImpBodies.EachSwipeIsDrawnWithTheMovementWhoseBlowFallsNearest",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmImpBodiesSwipesTest::RunTest(const FString&)
{
	for (int32 Swipe = 0; Swipe < ACataclysmImpCharacter::RendAnimationCount; ++Swipe)
	{
		const float Lands = ACataclysmImpCharacter::RendStrikeSecondsFor(Swipe);
		int32 Nearest = 0;
		for (int32 Movement = 1; Movement < 3; ++Movement)
		{
			if (FMath::Abs(FCataclysmImpBodies::SwipeBlowSeconds[Movement] - Lands)
				< FMath::Abs(FCataclysmImpBodies::SwipeBlowSeconds[Nearest] - Lands))
			{
				Nearest = Movement;
			}
		}
		TestEqual(FString::Printf(TEXT("**SWIPE %d, WHOSE BLOW LANDS AT %.3f S**"), Swipe + 1, Lands),
				  FString(ACataclysmImpCharacter::RendAnimationNames[Swipe]), FString::Printf(TEXT("Swipe_%d"), Nearest + 1));
		TestEqual(FString::Printf(TEXT("the claw of swipe %d is seen to strike as its blow lands"), Swipe + 1),
				  FCataclysmImpBodies::SwipeBlowSeconds[Nearest], Lands, 0.005f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmImpBodiesHeldTest,
	"Cataclysm.ImpBodies.AStunnedImpKneelsAndOneKnockedDownFallsLiesAndGetsUpInTime",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmImpBodiesHeldTest::RunTest(const FString&)
{
	using namespace CataclysmImpBodiesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmImpCharacter* const Imp = SpawnImp(World, FVector::ZeroVector);
	ACataclysmImpCharacter* const Other = SpawnImp(World, FVector(500.0f, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("an Imp"), Imp) || !TestNotNull(TEXT("and who holds it"), Other)
		|| SkippedWithoutFiles(*this, Imp, TEXT("what it shows while it is stunned or knocked down was not checked.")))
	{
		return true;
	}
	const auto Loops = [Imp]() { return MovementOf(Imp->CurrentLoopingAnimation); };
	const auto Played = [Imp]() { return MovementOf(Imp->LastPlayedAnimation); };
	// THE CLOCK AND WHAT THE IMP DOES EACH FRAME.
	const auto Pass = [World, Imp](float Seconds)
	{
		for (float Done = 0.0f; Done < Seconds - KINDA_SMALL_NUMBER; Done += 0.05f)
		{
			CataclysmTestWorld::RunClock(World, 0.05f);
			Imp->UpdateLoopingAnimation();
		}
	};

	Imp->UpdateLoopingAnimation();
	TestEqual(TEXT("set-up: it stands"), Loops(), FString(TEXT("Wait")));
	const FTransform Stood = Imp->GetMesh()->GetRelativeTransform();
	if (!TestTrue(TEXT("set-up: it is stunned"), UCataclysmSkillEffects::ApplyStun(Other, Imp, 1.5f, 0.0f, /*bStunIsDesigned=*/true)))
	{
		return false;
	}
	Imp->UpdateLoopingAnimation();
	TestEqual(TEXT("**IT GOES DOWN ON ONE KNEE**"), Played(), FString(TEXT("Stun")));
	TestEqual(TEXT("**AND KNEELS**"), Loops(), FString(TEXT("Stunned")));
	Pass(1.0f);
	TestEqual(TEXT("as long as it is stunned"), Loops(), FString(TEXT("Stunned")));
	TestTrue(TEXT("**NOTHING ELSE STOPS IT OR LEANS IT**, as a body with no movement for it is"), Imp->GetMesh()->GlobalAnimRateScale == 1.0f
			 && Imp->GetMesh()->GetRelativeTransform().Equals(Stood, 0.001));
	Pass(0.7f);
	TestFalse(TEXT("set-up: the stun is over"), UCataclysmSkillEffects::IsStunned(Imp));
	TestEqual(TEXT("**THEN IT STANDS AGAIN**"), Loops(), FString(TEXT("Wait")));

	// WHAT WAS JUST STUNNED CANNOT BE KNOCKED DOWN until the time after a stun is over.
	Pass(UCataclysmSkillEffects::StunImmunityWindowSeconds);
	if (!TestTrue(TEXT("set-up: it is knocked down"),
				  UCataclysmSkillEffects::ApplyKnockdown(Other, Imp, 2.0f, 0.0f, /*bKnockdownIsDesigned=*/true)))
	{
		return false;
	}
	Imp->UpdateLoopingAnimation();
	TestEqual(TEXT("**IT FALLS**"), Played(), FString(TEXT("Fall")));
	TestEqual(TEXT("**AND LIES**"), Loops(), FString(TEXT("Down")));
	Pass(1.2f);
	TestEqual(TEXT("it still lies, and fell once"), Played() + Loops(), FString(TEXT("FallDown")));
	Pass(0.5f);
	TestTrue(TEXT("set-up: still held"), UCataclysmSkillEffects::IsKnockedDown(Imp));
	TestEqual(TEXT("**IT GETS UP BEFORE THE RULE LETS IT GO**"), Played(), FString(TEXT("GetUp")));
	Pass(0.6f);
	TestFalse(TEXT("set-up: it is free"), UCataclysmSkillEffects::IsKnockedDown(Imp));
	TestEqual(TEXT("**AND STANDS THEN**"), Loops(), FString(TEXT("Wait")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmImpBodiesDeathTest,
	"Cataclysm.ImpBodies.ItsCoalsBeginToDieAsItDiesAndGoOutWithItsLastMovement",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmImpBodiesDeathTest::RunTest(const FString&)
{
	using namespace CataclysmImpBodiesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmImpCharacter* const Imp = SpawnImp(World, FVector::ZeroVector);
	if (SkippedWithoutFiles(*this, Imp, TEXT("whether its coals go out as it dies was not checked.")))
	{
		return true;
	}
	const auto Says = [Imp](FName Number, float Otherwise)
	{
		float Is = Otherwise;
		const UMaterialInterface* const Paint = Imp->GetMesh()->GetMaterial(0);
		return Paint && Paint->GetScalarParameterValue(Number, Is) ? Is : Otherwise;
	};
	CataclysmTestWorld::RunClock(World, 1.0f);
	TestTrue(TEXT("**A LIVING ONE'S COALS HAVE NOT BEGUN TO GO OUT**"),
			 Says(FCataclysmMinionBodies::FallsAtNumber, -1.0f) > static_cast<float>(World->GetTimeSeconds()) + 1000.0f);

	Imp->SetHealth(0.0f);
	Imp->HandleDeath();
	if (!TestNotNull(TEXT("set-up: it died with a movement"), Imp->DiedWith.Get()))
	{
		return false;
	}
	TestEqual(TEXT("**THEY BEGIN TO AS IT DIES**"), Says(FCataclysmMinionBodies::FallsAtNumber, -1.0f),
			  static_cast<float>(World->GetTimeSeconds()), 0.01f);
	TestEqual(TEXT("**AND ARE OUT WITH ITS LAST MOVEMENT**"), Says(FCataclysmMinionBodies::BurnsOutInNumber, -1.0f),
			  Imp->DiedWith->GetPlayLength(), 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmImpBodiesBarTest,
	"Cataclysm.ImpBodies.ItsHealthBarHangsOverTheBodyAndNotOverTheCapsule",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmImpBodiesBarTest::RunTest(const FString&)
{
	using namespace CataclysmImpBodiesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmImpCharacter* const Imp = SpawnImp(World, FVector::ZeroVector);
	if (!TestNotNull(TEXT("an Imp"), Imp))
	{
		return false;
	}
	const float OverTheFloor =
		UCataclysmCombatOverlay::AnchorHeightFor(Imp) + Imp->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const bool bDressed = Imp->GetMesh() && Imp->GetMesh()->GetSkeletalMeshAsset();
	TestEqual(TEXT("**ITS HEIGHT IS KNOWN ONCE IT WEARS A BODY**"), Imp->SeenHeightCm(),
			  bDressed ? FCataclysmImpBodies::TallCm : 0.0f, 0.01f);
	if (SkippedWithoutFiles(*this, Imp, TEXT("where its health bar hangs was not checked.")))
	{
		TestTrue(TEXT("over the placeholder, which is as high as the capsule, the bar hangs over that"),
				 OverTheFloor >= 2.0f * ACataclysmImpCharacter::ImpCapsuleHalfHeight);
		return true;
	}
	TestEqual(TEXT("**THE BAR HANGS AS FAR OVER THE BODY AS EVERY OTHER**"), OverTheFloor,
			  FCataclysmImpBodies::TallCm + UCataclysmCombatOverlay::AnchorMarginCm, 0.1f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmImpBodiesPlayersTest,
	"Cataclysm.ImpBodies.ThePlayersOwnImpsWearTheSameTenAndNoTwoInARowTheSame",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmImpBodiesPlayersTest::RunTest(const FString&)
{
	const TArray<const FCataclysmMinionBody*> Rows = FCataclysmMinionBodies::FindAll(NAME_None, TEXT("Imp"), NAME_None);
	if (!TestEqual(TEXT("**TEN BODIES FOR A SUMMONED IMP**"), Rows.Num(), FCataclysmImpBodies::Count))
	{
		return false;
	}
	for (int32 Body = 0; Body < Rows.Num(); ++Body)
	{
		const FCataclysmMinionBody& Row = *Rows[Body];
		TestEqual(TEXT("in the order of the pack"), FString(Row.Skeletal), FCataclysmImpBodies::MeshPath(Body));
		const TCHAR* const Clips[] = {Row.Clips.Rises, Row.Clips.Waits, Row.Clips.Walks, Row.Clips.Strikes, Row.Clips.FallsApart};
		for (const TCHAR* const Clip : Clips)
		{
			TestTrue(FString::Printf(TEXT("**BODY %d PLAYS THE MOVEMENTS OF ITS ARM: %s**"), Body + 1, Clip ? Clip : TEXT("nothing")),
					 Clip && FString(Clip).EndsWith(FCataclysmImpBodies::bHeavyOnTheLeft[Body] ? TEXT("_HeavyL") : TEXT("_HeavyR")));
		}
	}
	TestEqual(TEXT("CONTROL: another minion has one"), FCataclysmMinionBodies::FindAll(NAME_None, TEXT("Husk"), NAME_None).Num(), 1);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
