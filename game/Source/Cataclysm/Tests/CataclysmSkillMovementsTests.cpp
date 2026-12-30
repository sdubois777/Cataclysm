// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmSkillMovements.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "AbilitySystem/CataclysmSwingTiming.h"
#include "AbilitySystem/CataclysmBasicAttack.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerController.h"
#include "Player/CataclysmPlayerState.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmWeaponSlotsComponent.h"
#include "Tests/CataclysmTestLooks.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillMovementsRowsTest,
	"Cataclysm.SkillMovements.EveryRowNamesADesignedSkillAndAPieceOfItsClip",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** The clips made from a hero pack are not in git, so a checkout without them reads the rows only. */
bool FCataclysmSkillMovementsRowsTest::RunTest(const FString&)
{
	int32 Missing = 0;
	for (const FCataclysmSkillMovement& Row : FCataclysmSkillMovements::Table())
	{
		const FString What = FString::Printf(TEXT("%s, %s"), Row.SkillRow, Row.Path);
		TestTrue(*(What + TEXT(": it is a designed skill or a basic attack")), CataclysmTestLooks::IsADesignedName(Row.SkillRow));
		TestTrue(*(What + TEXT(": it states which way the weapon goes")), Row.Goes != ECataclysmBladeGoes::Unstated);
		TestTrue(*(What + TEXT(": it plays a piece")), Row.From >= 0.0f && (Row.Until <= 0.0f || Row.Until > Row.From));
		if (const UAnimSequence* Clip = FCataclysmSkillMovements::ClipAt(Row.Path))
		{
			TestTrue(*(What + TEXT(": the piece lies within the clip")),
					 FMath::Max(Row.From, Row.Until) <= Clip->GetPlayLength());
		}
		else
		{
			++Missing;
		}
	}
	if (Missing > 0)
	{
		CataclysmTestSkip::ReportSkippedHalf(
			*this, FString::Printf(TEXT("%d clips made from hero packs are not here: run tools/generate_player_movements.py"), Missing));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillMovementsGoesTest,
	"Cataclysm.SkillMovements.TheWeaponGoesTheWayTheTableStates",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Read off the clip: where the right hand is a twentieth of a second before the strike and after it. OF A MOVEMENT MADE WITH BOTH ARMS, the hand that
 * goes farther: Unchained Fury's fists swing in turn.
 */
bool FCataclysmSkillMovementsGoesTest::RunTest(const FString&)
{
	const auto LeftOfTheMiddle = [](const UAnimSequence& Clip, const TCHAR* HandBone, float Seconds)
	{
		const FReferenceSkeleton& Bones = Clip.GetSkeleton()->GetReferenceSkeleton();
		FTransform Hand = FTransform::Identity;
		for (int32 Bone = Bones.FindBoneIndex(FName(HandBone)); Bone != INDEX_NONE; Bone = Bones.GetParentIndex(Bone))
		{
			FTransform Own;
			Clip.GetBoneTransform(Own, FSkeletonPoseBoneIndex(Bone), FAnimExtractContext(static_cast<double>(Seconds)),
								  /*bUseRawData=*/true);
			Hand = Hand * Own;
		}
		// THE MANNEQUIN LOOKS ALONG +Y of its own space, so +X is its left.
		return Hand.GetLocation().X;
	};
	int32 Read = 0;
	for (const FCataclysmSkillMovement& Row : FCataclysmSkillMovements::Table())
	{
		const UAnimSequence* Clip = FCataclysmSkillMovements::ClipAt(Row.Path);
		const float Strike = Clip ? UCataclysmSwingTiming::MarkedStrikeSeconds(Clip) : -1.0f;
		if (Row.Goes == ECataclysmBladeGoes::NotAcross || Strike < 0.0f)
		{
			continue;
		}
		++Read;
		double Before = 0.0;
		double After = 0.0;
		for (const TCHAR* const HandBone : {TEXT("hand_r"), TEXT("hand_l")})
		{
			if (HandBone[5] == TEXT('l') && Row.Hand != ECataclysmMovementHand::Both)
			{
				continue;
			}
			const double From = LeftOfTheMiddle(*Clip, HandBone, FMath::Max(Strike - 0.05f, 0.0f));
			const double To = LeftOfTheMiddle(*Clip, HandBone, FMath::Min(Strike + 0.05f, Clip->GetPlayLength()));
			if (FMath::Abs(To - From) > FMath::Abs(After - Before))
			{
				Before = From;
				After = To;
			}
		}
		const FString What = FString::Printf(TEXT("%s, %s: the hand goes from %.0f to %.0f cm left of the middle"), Row.SkillRow,
											 Row.Path, Before, After);
		AddInfo(What);
		TestTrue(*What, (Row.Goes == ECataclysmBladeGoes::FromTheRight ? After - Before : Before - After) > 30.0);
	}
	if (Read == 0)
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("no clip of a cut is here"));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillMovementsTurnTest,
	"Cataclysm.SkillMovements.SeveralOfOnePartArePlayedInTurn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSkillMovementsTurnTest::RunTest(const FString&)
{
	const FName Flicker(TEXT("Demonic_Dagger_Ultimate"));
	const auto Again = [Flicker](int32 Turn) { return FCataclysmSkillMovements::Find(Flicker, ECataclysmMovementPart::Again, Turn); };
	TestTrue(TEXT("Everywhere at Once strikes three ways, one after the other, and begins again"),
			 Again(0) && Again(1) && Again(2) && Again(0) != Again(1) && Again(1) != Again(2) && Again(2) != Again(0)
				 && Again(3) == Again(0));
	TestNull(TEXT("ASHWALK MOVES NOTHING AS IT BEGINS: it leaves at once"),
			 FCataclysmSkillMovements::Find(FName(TEXT("Demonic_Dagger_Movement")), ECataclysmMovementPart::Start, 0));
	TestNotNull(TEXT("and moves where it arrives"),
				FCataclysmSkillMovements::Find(FName(TEXT("Demonic_Dagger_Movement")), ECataclysmMovementPart::End, 0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillMovementsPlayTest,
	"Cataclysm.SkillMovements.APlayerPlaysThePieceAndASkillWithoutOneHoldsNoOldWait",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSkillMovementsPlayTest::RunTest(const FString&)
{
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	ACataclysmPlayerCharacter* Player = World->SpawnActor<ACataclysmPlayerCharacter>();
	if (!TestNotNull(TEXT("set-up: a player"), Player))
	{
		return false;
	}
	Player->PlayAttackAnimation();
	TestFalse(TEXT("a skill with no movement for its start begins none"),
			  Player->PlaySkillMovement(FName(TEXT("Demonic_Dagger_Movement")), ECataclysmMovementPart::Start, 0.7f));
	TestEqual(TEXT("AND ITS BLOW DOES NOT WAIT FOR THE SWING BEFORE IT"), Player->SecondsUntilTheSwingConnects(), 0.0f);

	const FName Echo(TEXT("Demonic_Dagger_Special"));
	const UAnimInstance* Body = Player->GetMesh() ? Player->GetMesh()->GetAnimInstance() : nullptr;
	if (!FCataclysmSkillMovements::HasOwn(Echo) || !Body)
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("Echo's clips or the Mannequin are not here"));
		return true;
	}
	TestTrue(TEXT("Echo begins its own"), Player->PlaySkillMovement(Echo, ECataclysmMovementPart::Start));
	const FAnimMontageInstance* Playing = Body->GetActiveMontageInstance();
	if (TestTrue(TEXT("the body plays it"), Playing && Playing->Montage))
	{
		TestEqual(TEXT("ITS PIECE ENDS BEFORE THE CLIP'S PUSH FORWARD, 0.45 seconds in"),
				  Playing->Montage->GetPlayLength() - Playing->Montage->BlendOutTriggerTime, 0.45f, 0.001f);
	}
	TestTrue(TEXT("and its return"), Player->PlaySkillMovement(Echo, ECataclysmMovementPart::End));
	const FAnimMontageInstance* Back = Body->GetActiveMontageInstance();
	TestTrue(TEXT("WHICH BEGINS IN THE CLIP, a tenth of a second in"), Back && FMath::IsNearlyEqual(Back->GetPosition(), 0.1f, 0.001f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillMovementsMarkTest,
	"Cataclysm.SkillMovements.LeavingTheMarkOfAReturnMovesTheBody",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Echo's first press pays nothing and ends at once, so it never reaches the place where every other use begins to move. */
bool FCataclysmSkillMovementsMarkTest::RunTest(const FString&)
{
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
	ACataclysmPlayerController* Controller = World->SpawnActor<ACataclysmPlayerController>();
	ACataclysmPlayerCharacter* Player = World->SpawnActor<ACataclysmPlayerCharacter>();
	if (!TestTrue(TEXT("set-up: a player"), State && Controller && Player))
	{
		return false;
	}
	Controller->SetPlayerState(State);
	Controller->Possess(Player);
	const FName Echo(TEXT("Demonic_Dagger_Special"));
	const UAnimInstance* Body = Player->GetMesh() ? Player->GetMesh()->GetAnimInstance() : nullptr;
	if (!FCataclysmSkillMovements::HasOwn(Echo) || !Body)
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("Echo's clips or the Mannequin are not here"));
		return true;
	}
	UCataclysmAbilitySystemComponent* System = State->GetCataclysmAbilitySystemComponent();
	const FGameplayAbilitySpecHandle Handle =
		System->GiveAbilityInSlot(UCataclysmMovementSkill::StaticClass(), ECataclysmAbilitySlot::Special, 1, Player);
	const FGameplayAbilitySpec* Spec = System->FindAbilitySpecFromHandle(Handle);
	UCataclysmMovementSkill* Skill = Spec ? Cast<UCataclysmMovementSkill>(Spec->GetPrimaryInstance()) : nullptr;
	if (!TestNotNull(TEXT("set-up: Echo"), Skill))
	{
		return false;
	}
	Skill->SkillRow = Echo;
	Skill->Params = UCataclysmSkillShapes::ParseParams(TEXT("Mode=Recall; Range=14; Radius=3; EffectDuration=8"));
	TestNull(TEXT("set-up: the body plays nothing before the press"), Body->GetActiveMontageInstance());
	TestTrue(TEXT("set-up: the press is taken"), System->TryActivateAbility(Handle, false));
	TestTrue(TEXT("set-up: it leaves the mark"), Skill->HasMark());
	TestNotNull(TEXT("THE BODY MOVES AS THE MARK IS LEFT"), Body->GetActiveMontageInstance());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillMovementsBasicTest,
	"Cataclysm.SkillMovements.ADaggersBasicAttackCutsAndNotTwiceTheSameWay",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** A punch with a dagger in the hand was all a basic attack had until 2026-12-22. */
bool FCataclysmSkillMovementsBasicTest::RunTest(const FString&)
{
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
	ACataclysmPlayerController* Controller = World->SpawnActor<ACataclysmPlayerController>();
	ACataclysmPlayerCharacter* Player = World->SpawnActor<ACataclysmPlayerCharacter>();
	UCataclysmWeaponSlotsComponent* Slots = Player ? Player->FindComponentByClass<UCataclysmWeaponSlotsComponent>() : nullptr;
	if (!TestTrue(TEXT("set-up: a player who can hold a weapon"), State && Controller && Slots))
	{
		return false;
	}
	Controller->SetPlayerState(State);
	Controller->Possess(Player);
	Slots->SetDamageType(TEXT("Demonic"));
	Slots->EquipWeaponType(TEXT("Dagger"));
	UCataclysmAbilitySystemComponent* System = State->GetCataclysmAbilitySystemComponent();
	const UCataclysmSkillTemplate* Basic = nullptr;
	for (const FGameplayAbilitySpec& Spec : System->GetActivatableAbilities())
	{
		const UCataclysmSkillTemplate* Skill = Cast<UCataclysmSkillTemplate>(Spec.GetPrimaryInstance());
		Basic = Skill && Skill->GetDesignedSlot() == ECataclysmAbilitySlot::BasicAttack ? Skill : Basic;
	}
	if (!TestNotNull(TEXT("set-up: the dagger gives a basic attack"), Basic))
	{
		return false;
	}
	const FName Name(TEXT("Demonic_Dagger_Basic"));
	TestEqual(TEXT("IT LOOKS AS THE DEMONIC DAGGER'S"), Basic->LooksAs(), Name);
	TestTrue(TEXT("and has no row, under which it would gain experience"), Basic->SkillRow.IsNone());

	const UAnimInstance* Body = Player->GetMesh() ? Player->GetMesh()->GetAnimInstance() : nullptr;
	if (!FCataclysmSkillMovements::HasOwn(Name) || !Body)
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the cuts or the Mannequin are not here"));
		return true;
	}
	const auto ClipPlayed = [Body]() -> const UAnimSequenceBase*
	{
		const UAnimMontage* Montage = Body->GetCurrentActiveMontage();
		return Montage && !Montage->SlotAnimTracks.IsEmpty() && !Montage->SlotAnimTracks[0].AnimTrack.AnimSegments.IsEmpty()
			? Montage->SlotAnimTracks[0].AnimTrack.AnimSegments[0].GetAnimReference().Get()
			: nullptr;
	};
	TestTrue(TEXT("set-up: it swings"), UCataclysmBasicAttack::Swing(System, nullptr));
	const UAnimSequenceBase* First = ClipPlayed();
	if (TestNotNull(TEXT("the body moves"), First))
	{
		TestTrue(TEXT("AND CUTS, AS THE TABLE SAYS"), First->GetName().StartsWith(TEXT("PM_Countess_Primary_Attack")));
	}
	Player->PlaySkillMovement(Name, ECataclysmMovementPart::Start, 0.6f);
	TestTrue(TEXT("AND THE NEXT ONE IS ANOTHER"), ClipPlayed() && ClipPlayed() != First);

	// THE ARC OF LIGHT GOES WITH THE BLADE, over three swings that are not all alike.
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	TSet<float> Rolls;
	for (int32 Swing = 0; Swing < 3; ++Swing)
	{
		CataclysmTestWorld::RunClock(World, 2.0f);
		Answer.Asked.Reset();
		if (!TestTrue(TEXT("set-up: it swings again"), UCataclysmBasicAttack::Swing(System, nullptr)))
		{
			return false;
		}
		const UAnimSequenceBase* Clip = ClipPlayed();
		CataclysmTestWorld::RunClock(World, 2.0f);
		const FCataclysmSkillVisuals::FAsked* Arc = Answer.Asked.FindByPredicate(
			[](const FCataclysmSkillVisuals::FAsked& One) { return One.Moment == ECataclysmVisualMoment::Way; });
		if (!TestTrue(TEXT("a swing plays a clip and draws an arc"), Clip && Arc))
		{
			return false;
		}
		const bool bFromTheRight = Clip->GetName() == TEXT("PM_Countess_Primary_Attack_Fast_V1");
		TestEqual(*FString::Printf(TEXT("%s: THE ARC RUNS WITH THE BLADE"), *Clip->GetName()), Arc->Roll,
				  bFromTheRight ? 0.0f : 180.0f);
		Rolls.Add(Arc->Roll);
	}
	TestEqual(TEXT("and both ways were seen"), Rolls.Num(), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillMovementsHandTest,
	"Cataclysm.SkillMovements.TheHandThatHoldsTheWeaponStrikes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** The ruling of 2026-12-23, for each pair of hands. */
bool FCataclysmSkillMovementsHandTest::RunTest(const FString&)
{
	const FCataclysmSkillMovement Cut{TEXT("Demonic_Dagger_Heavy"), ECataclysmMovementPart::Start, TEXT("")};
	FCataclysmSkillMovement Gesture = Cut;
	Gesture.Hand = ECataclysmMovementHand::Holds;
	FCataclysmSkillMovement Kneel = Cut;
	Kneel.Hand = ECataclysmMovementHand::Both;
	const FString Dagger(TEXT("Dagger"));
	const FString Sword(TEXT("Sword"));
	const FString None;
	const auto Left = &ACataclysmPlayerCharacter::MovesTheLeft;
	TestFalse(TEXT("one dagger, in the right hand"), Left(Cut, Dagger, None, true));
	TestTrue(TEXT("A DAGGER'S SKILL WITH THE DAGGER IN THE LEFT HAND"), Left(Cut, Sword, Dagger, false));
	TestTrue(TEXT("and its gesture"), Left(Gesture, Sword, Dagger, false));
	TestFalse(TEXT("with the dagger in the right one, whatever the left holds"), Left(Cut, Dagger, Sword, true));
	TestFalse(TEXT("TWO DAGGERS TAKE TURNS: the right one"), Left(Cut, Dagger, Dagger, false));
	TestTrue(TEXT("and the left one"), Left(Cut, Dagger, Dagger, true));
	TestFalse(TEXT("a gesture takes no turn"), Left(Gesture, Dagger, Dagger, true));
	TestFalse(TEXT("a movement of the whole body stays as it is"), Left(Kneel, Sword, Dagger, true));
	TestFalse(TEXT("A GREATSWORD IS NOT A SWORD"),
			  FCataclysmSkillMovements::BelongsTo(FName(TEXT("War_Greatsword_Heavy")), Sword));
	const FName TwoHanded(TEXT("War_2H_Crossbow_Heavy"));
	TestTrue(TEXT("a type of two words is found"), FCataclysmSkillMovements::BelongsTo(TwoHanded, TEXT("2H Crossbow")));
	TestFalse(TEXT("and is not the small one's"), FCataclysmSkillMovements::BelongsTo(TwoHanded, TEXT("Crossbow")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillMovementsMirrorTest,
	"Cataclysm.SkillMovements.ACutWithTheLeftHandIsTheRightHandsTheOtherWayRound",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** The player's own graph plays one cut into each hand's slot, and the hands' places are compared at the strike. */
bool FCataclysmSkillMovementsMirrorTest::RunTest(const FString&)
{
	const FCataclysmSkillMovement* Row =
		FCataclysmSkillMovements::Find(FName(TEXT("Demonic_Dagger_Basic")), ECataclysmMovementPart::Start, 0);
	UAnimSequence* Clip = Row ? FCataclysmSkillMovements::ClipAt(Row->Path) : nullptr;
	if (!Clip)
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the cut is not here"));
		return true;
	}
	const float Strike = UCataclysmSwingTiming::MarkedStrikeSeconds(Clip);
	const auto HandsAt = [&](FName Slot, FVector& OutRight, FVector& OutLeft)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmPlayerCharacter* Player = World->SpawnActor<ACataclysmPlayerCharacter>();
		USkeletalMeshComponent* Mesh = Player ? Player->GetMesh() : nullptr;
		UAnimInstance* Body = Mesh ? Mesh->GetAnimInstance() : nullptr;
		if (!Body)
		{
			return false;
		}
		Mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		if (!Slot.IsNone())
		{
			Body->PlaySlotAnimationAsDynamicMontage(Clip, Slot, /*BlendInTime=*/0.0f, /*BlendOutTime=*/0.0f);
		}
		// EVERY STEP BY HAND, so that both hands are read at the same moment of the clip.
		for (int32 Step = 0; Step < 10; ++Step)
		{
			Mesh->TickAnimation(Strike / 10.0f, /*bNeedsValidRootMotion=*/false);
			Mesh->RefreshBoneTransforms();
		}
		OutRight = Mesh->GetSocketTransform(TEXT("hand_r"), RTS_Component).GetLocation();
		OutLeft = Mesh->GetSocketTransform(TEXT("hand_l"), RTS_Component).GetLocation();
		return true;
	};
	FVector Right, OtherOfRight, OtherOfLeft, Left, StandingRight, StandingLeft;
	if (!TestTrue(TEXT("set-up: the player's body"), HandsAt(ACataclysmPlayerCharacter::AttackSlotName, Right, OtherOfRight)
			&& HandsAt(ACataclysmPlayerCharacter::LeftHandSlotName, OtherOfLeft, Left) && HandsAt(NAME_None, StandingRight, StandingLeft)))
	{
		return false;
	}
	AddInfo(FString::Printf(TEXT("right %s, left %s, standing right %s"), *Right.ToString(), *Left.ToString(), *StandingRight.ToString()));
	TestTrue(TEXT("set-up: the cut moves the right hand"), FVector::Dist(Right, StandingRight) > 20.0);
	// THE MANNEQUIN LOOKS ALONG +Y of its own space, so left and right are X.
	const FVector Turned(-Right.X, Right.Y, Right.Z);
	TestTrue(*FString::Printf(TEXT("THE LEFT HAND IS WHERE THE RIGHT ONE WAS, THE OTHER WAY ROUND: %.1f cm off"),
							  FVector::Dist(Turned, Left)), FVector::Dist(Turned, Left) < 3.0);
	const FVector OtherTurned(-OtherOfRight.X, OtherOfRight.Y, OtherOfRight.Z);
	TestTrue(*FString::Printf(TEXT("and so is the hand that does not strike: %.1f cm off"), FVector::Dist(OtherTurned, OtherOfLeft)),
			 FVector::Dist(OtherTurned, OtherOfLeft) < 3.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillMovementsWaistTest,
	"Cataclysm.SkillMovements.ARunningBodyIsNeverTwistedAtTheWaist",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** The owner, 2026-12-25: "your character twists 360 degrees at the waist". Every row is played in the player's own graph while the player runs. */
bool FCataclysmSkillMovementsWaistTest::RunTest(const FString&)
{
	constexpr float MostDegrees = 100.0f;
	constexpr float StepSeconds = 1.0f / 30.0f;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	ACataclysmPlayerCharacter* Player = World->SpawnActor<ACataclysmPlayerCharacter>();
	USkeletalMeshComponent* Mesh = Player ? Player->GetMesh() : nullptr;
	UAnimInstance* Body = Mesh ? Mesh->GetAnimInstance() : nullptr;
	UCharacterMovementComponent* Moves = Player ? Player->GetCharacterMovement() : nullptr;
	const FStructProperty* Pushes = FindFProperty<FStructProperty>(UCharacterMovementComponent::StaticClass(), TEXT("Acceleration"));
	const FBoolProperty* Runs = Body ? FindFProperty<FBoolProperty>(Body->GetClass(), TEXT("ShouldMove")) : nullptr;
	if (!TestTrue(TEXT("set-up: the player's body and its graph"), Moves && Pushes && Runs))
	{
		return false;
	}
	Mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	const auto Step = [&]()
	{
		Moves->Velocity = Player->GetActorForwardVector() * 600.0;
		*Pushes->ContainerPtrToValuePtr<FVector>(Moves) = Player->GetActorForwardVector() * 1500.0;
		Mesh->TickAnimation(StepSeconds, /*bNeedsValidRootMotion=*/false);
		Mesh->RefreshBoneTransforms();
	};
	const auto Faces = [Mesh](const TCHAR* Left, const TCHAR* Right)
	{
		const FVector Across = Mesh->GetSocketTransform(Left, RTS_Component).GetLocation() - Mesh->GetSocketTransform(Right, RTS_Component).GetLocation();
		return FMath::RadiansToDegrees(FMath::Atan2(-Across.Y, Across.X));
	};
	int32 Missing = 0;
	TSet<FString> Seen;
	for (const FCataclysmSkillMovement& Row : FCataclysmSkillMovements::Table())
	{
		bool bBefore = false;
		Seen.Add(FString::Printf(TEXT("%s %.3f %.3f"), Row.Path, Row.From, Row.Until), &bBefore);
		UAnimSequence* Clip = bBefore ? nullptr : FCataclysmSkillMovements::ClipAt(Row.Path);
		Missing += !bBefore && !Clip ? 1 : 0;
		if (!Clip)
		{
			continue;
		}
		Body->StopAllMontages(0.0f);
		for (int32 Warm = 0; Warm < 12; ++Warm)
		{
			Step();
		}
		TestTrue(TEXT("set-up: the graph says that the player runs"), Runs->GetPropertyValue_InContainer(Body));
		const float Until = Row.Until > 0.0f ? Row.Until : Clip->GetPlayLength();
		Body->PlaySlotAnimationAsDynamicMontage(Clip, ACataclysmPlayerCharacter::AttackSlotName, 0.1f, 0.2f, 1.0f, 1, -1.0f, Row.From);
		double Most = 0.0;
		float MostAt = 0.0f;
		for (float At = Row.From; At < Until; At += StepSeconds)
		{
			Step();
			const double Twist = FMath::Abs(FRotator::NormalizeAxis(Faces(TEXT("clavicle_l"), TEXT("clavicle_r")) - Faces(TEXT("thigh_l"), TEXT("thigh_r"))));
			if (Twist > Most)
			{
				Most = Twist;
				MostAt = At + StepSeconds;
			}
		}
		const FString Name = FPaths::GetBaseFilename(Row.Path);
		AddInfo(FString::Printf(TEXT("WAIST| %s | %s | %.0f | %.2f"), Row.SkillRow, *Name, Most, MostAt));
		TestTrue(*FString::Printf(TEXT("%s, %s: %.0f degrees between hips and chest at %.2f s, at most %.0f"), Row.SkillRow, *Name, Most, MostAt, MostDegrees),
				 Most <= MostDegrees);
	}
	if (Missing > 0)
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, FString::Printf(TEXT("%d clips made from hero packs are not here"), Missing));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillMovementsTwoTest,
	"Cataclysm.SkillMovements.TwoDaggersCutInTurnAndTheArcGoesWithThem",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** With real items worn, because their bases are not named as their types are. */
bool FCataclysmSkillMovementsTwoTest::RunTest(const FString&)
{
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
	ACataclysmPlayerController* Controller = World->SpawnActor<ACataclysmPlayerController>();
	ACataclysmPlayerCharacter* Player = World->SpawnActor<ACataclysmPlayerCharacter>();
	UCataclysmEquipmentComponent* Worn = Player ? Player->GetEquipment() : nullptr;
	if (!TestTrue(TEXT("set-up: a player who can wear weapons"), State && Controller && Worn))
	{
		return false;
	}
	Controller->SetPlayerState(State);
	Controller->Possess(Player);
	const auto Hold = [Worn](const TCHAR* First, const TCHAR* Second)
	{
		FCataclysmItem Off;
		FCataclysmItem AlsoOff;
		Worn->Unequip(ECataclysmGearSlot::Weapon1, Off);
		Worn->Unequip(ECataclysmGearSlot::Weapon2, Off);
		for (const TCHAR* Base : {First, Second})
		{
			FCataclysmItem Item;
			Item.Base = FName(Base);
			Item.DamageTypes = {FName(TEXT("Demonic"))};
			ECataclysmGearSlot Into;
			Worn->Equip(Item, Off, AlsoOff, Into);
		}
		return Worn->EquippedAt(ECataclysmGearSlot::Weapon1) && Worn->EquippedAt(ECataclysmGearSlot::Weapon2);
	};
	const FName Cut(TEXT("Demonic_Dagger_Basic"));
	if (!FCataclysmSkillMovements::HasOwn(Cut) || !Player->GetMesh() || !Player->GetMesh()->GetAnimInstance())
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the cuts or the Mannequin are not here"));
		return true;
	}
	const auto Strikes = [&](FName Skill)
	{
		Player->PlaySkillMovement(Skill, ECataclysmMovementPart::Start, 0.6f);
		return Player->StruckWithTheLeft(Skill);
	};
	if (!TestTrue(TEXT("set-up: a sword and a dagger are worn"), Hold(TEXT("Weapon_Sword"), TEXT("Weapon_Dagger"))))
	{
		return false;
	}
	TestTrue(TEXT("THE DAGGER IN THE SECOND SLOT IS THE LEFT HAND'S"), Strikes(Cut));
	TestTrue(TEXT("each time"), Strikes(Cut));

	if (!TestTrue(TEXT("set-up: two daggers are worn"), Hold(TEXT("Weapon_Dagger"), TEXT("Weapon_Dagger"))))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 2.5f);
	TestFalse(TEXT("TWO DAGGERS: the right one first"), Strikes(Cut));
	TestTrue(TEXT("then the left one"), Strikes(Cut));
	TestFalse(TEXT("then the right one again"), Strikes(Cut));
	CataclysmTestWorld::RunClock(World, 2.5f);
	TestFalse(TEXT("AFTER TWO SECONDS WITHOUT A STRIKE the right one begins again, though it was the left one's turn"), Strikes(Cut));

	// IN PLAY, through the basic attack: the arc of light is the other way round on every second swing.
	UCataclysmAbilitySystemComponent* System = State->GetCataclysmAbilitySystemComponent();
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	CataclysmTestWorld::RunClock(World, 2.5f);
	for (int32 Swing = 0; Swing < 4; ++Swing)
	{
		Answer.Asked.Reset();
		if (!TestTrue(TEXT("set-up: it swings"), UCataclysmBasicAttack::Swing(System, nullptr)))
		{
			return false;
		}
		CataclysmTestWorld::RunClock(World, 1.0f);
		const FCataclysmSkillVisuals::FAsked* Arc = Answer.Asked.FindByPredicate(
			[](const FCataclysmSkillVisuals::FAsked& One) { return One.Moment == ECataclysmVisualMoment::Way; });
		if (TestNotNull(TEXT("a swing draws an arc"), Arc))
		{
			TestEqual(*FString::Printf(TEXT("swing %d: THE ARC IS MIRRORED WITH THE LEFT HAND"), Swing), Arc->bMirrored, Swing % 2 == 1);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillMovementsHeldTest,
	"Cataclysm.SkillMovements.AStanceIsHeldRoundAndRoundAndComesBackAfterASwingUntilItIsLetGoOf",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSkillMovementsHeldTest::RunTest(const FString&)
{
	const FName Stance(TEXT("War_Sword_Support"));
	const FName Newer(TEXT("War_Shield_Support"));
	const TCHAR* const Clip = TEXT("/Game/Characters/Mannequins/Anims/Skills/PM_Own_Dagger_Turn.PM_Own_Dagger_Turn");
	const TCHAR* const Other = TEXT("/Game/Characters/Mannequins/Anims/Skills/PM_Own_Dagger_Stab.PM_Own_Dagger_Stab");
	FCataclysmSkillMovements::FScopedTestRows Rows({
		{TEXT("War_Sword_Support"), ECataclysmMovementPart::Held, Clip, ECataclysmBladeGoes::NotAcross, 0.0f, 0.0f, ECataclysmMovementHand::Both},
		{TEXT("War_Sword_Heavy"), ECataclysmMovementPart::Start, Other, ECataclysmBladeGoes::NotAcross},
		{TEXT("War_Shield_Support"), ECataclysmMovementPart::Held, Other, ECataclysmBladeGoes::NotAcross, 0.0f, 0.0f, ECataclysmMovementHand::Both}});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	ACataclysmPlayerCharacter* Player = World->SpawnActor<ACataclysmPlayerCharacter>();
	USkeletalMeshComponent* Mesh = Player ? Player->GetMesh() : nullptr;
	UAnimInstance* Body = Mesh ? Mesh->GetAnimInstance() : nullptr;
	const UAnimSequence* const Held = FCataclysmSkillMovements::ClipAt(Clip);
	const UAnimSequence* const Swing = FCataclysmSkillMovements::ClipAt(Other);
	if (!TestTrue(TEXT("set-up: a player's body and the two clips, which are in git"), Body && Held && Swing))
	{
		return false;
	}
	const auto Playing = [Body]() -> const UAnimSequenceBase*
	{
		const UAnimMontage* const Montage = Body->GetCurrentActiveMontage();
		return Montage && !Montage->SlotAnimTracks.IsEmpty() && !Montage->SlotAnimTracks[0].AnimTrack.AnimSegments.IsEmpty()
			? Montage->SlotAnimTracks[0].AnimTrack.AnimSegments[0].GetAnimReference().Get()
			: nullptr;
	};
	const auto Pass = [&](float Seconds)
	{
		for (float Gone = 0.0f; Gone < Seconds; Gone += 0.05f)
		{
			Mesh->TickAnimation(0.05f, /*bNeedsValidRootMotion=*/false);
			CataclysmTestWorld::RunClock(World, 0.05f);
		}
	};
	TestFalse(TEXT("a skill with no such movement holds none"), Player->HoldSkillMovement(FName(TEXT("War_Sword_Heavy"))));
	TestTrue(TEXT("the stance is held"), Player->HoldSkillMovement(Stance));
	TestTrue(TEXT("the body goes into it at once"), Playing() == Held);
	const UAnimMontage* const First = Body->GetCurrentActiveMontage();
	Pass(Held->GetPlayLength() * 2.5f);
	TestTrue(TEXT("**AND IS STILL IN IT AFTER TWO AND A HALF OF ITS CLIP**"), First && Body->GetCurrentActiveMontage() == First);

	TestTrue(TEXT("set-up: a swing"), Player->PlaySkillMovement(FName(TEXT("War_Sword_Heavy")), ECataclysmMovementPart::Start));
	Pass(0.1f);
	TestTrue(TEXT("a swing comes before it"), Playing() == Swing);
	Pass(Swing->GetPlayLength() + 0.2f);
	TestTrue(TEXT("**AND IT COMES BACK AFTER THE SWING**"), Playing() == Held);

	TestTrue(TEXT("set-up: a newer one is held as well"), Player->HoldSkillMovement(Newer));
	TestTrue(TEXT("the newer one is seen"), Playing() == Swing);
	TestTrue(TEXT("it was the one seen as it is let go of"), Player->LetGoOfSkillMovement(Newer));
	Pass(0.3f);
	TestTrue(TEXT("and the older one comes back"), Playing() == Held);

	TestTrue(TEXT("set-up: a second skill holds the same one"), Player->HoldSkillMovement(Stance));
	TestFalse(TEXT("**ONE OF TWO LETS GO, AND THE BODY STAYS IN IT**"), Player->LetGoOfSkillMovement(Stance));
	Pass(0.3f);
	TestTrue(TEXT("for the other"), Playing() == Held);
	TestTrue(TEXT("let go of, it was the one seen"), Player->LetGoOfSkillMovement(Stance));
	Pass(0.5f);
	TestNull(TEXT("**AND THE BODY IS FREE**"), Playing());
	TestFalse(TEXT("let go of twice, it was not"), Player->LetGoOfSkillMovement(Stance));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillMovementsLetsGoTest,
	"Cataclysm.SkillMovements.AThrowLeavesTheHandEmptyUntilItIsOverAndACutOutOfAStanceIsItsOwn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSkillMovementsLetsGoTest::RunTest(const FString&)
{
	using EPart = ECataclysmMovementPart;
	const FName Throw(TEXT("War_Sword_Heavy"));
	const FName Cut(TEXT("War_Sword_Basic"));
	const FName Stance(TEXT("War_Sword_Support"));
	const TCHAR* const Turn = TEXT("/Game/Characters/Mannequins/Anims/Skills/PM_Own_Dagger_Turn.PM_Own_Dagger_Turn");
	const TCHAR* const Stab = TEXT("/Game/Characters/Mannequins/Anims/Skills/PM_Own_Dagger_Stab.PM_Own_Dagger_Stab");
	FCataclysmSkillMovements::FScopedTestRows Rows({
		{TEXT("War_Sword_Heavy"), EPart::Start, Stab, ECataclysmBladeGoes::NotAcross, 0.0f, 0.0f, ECataclysmMovementHand::Both, /*bLetsGo=*/true},
		{TEXT("War_Sword_Basic"), EPart::Start, Stab, ECataclysmBladeGoes::NotAcross, 0.0f, 0.0f, ECataclysmMovementHand::Both},
		{TEXT("War_Sword_Basic"), EPart::FromAStance, Turn, ECataclysmBladeGoes::NotAcross, 0.0f, 0.0f, ECataclysmMovementHand::Both},
		{TEXT("War_Sword_Support"), EPart::Held, Turn, ECataclysmBladeGoes::NotAcross, 0.0f, 0.0f, ECataclysmMovementHand::Both}});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	ACataclysmPlayerCharacter* Player = World->SpawnActor<ACataclysmPlayerCharacter>();
	USkeletalMeshComponent* Mesh = Player ? Player->GetMesh() : nullptr;
	const UStaticMeshComponent* Hand = nullptr;
	if (Player)
	{
		TInlineComponentArray<UStaticMeshComponent*> All(Player);
		UStaticMeshComponent** Found = All.FindByPredicate([](const UStaticMeshComponent* One) { return One->GetFName() == TEXT("RightHandWeapon"); });
		Hand = Found ? *Found : nullptr;
	}
	if (!TestTrue(TEXT("set-up: a player's body and its hand"), Mesh && Mesh->GetAnimInstance() && Hand && FCataclysmSkillMovements::ClipAt(Stab)))
	{
		return false;
	}
	const auto Pass = [&](float Seconds)
	{
		for (float Gone = 0.0f; Gone < Seconds; Gone += 0.05f)
		{
			Mesh->TickAnimation(0.05f, /*bNeedsValidRootMotion=*/false);
			CataclysmTestWorld::RunClock(World, 0.05f);
		}
	};
	// THE STAB STRIKES AT 0.34 OF 0.95 SECONDS.
	TestTrue(TEXT("set-up: it throws"), Player->PlaySkillMovement(Throw, EPart::Start));
	Pass(0.2f);
	TestTrue(TEXT("CONTROL: the weapon is in the hand before the blow"), Hand->GetVisibleFlag());
	Pass(0.25f);
	TestFalse(TEXT("**THE HAND IS EMPTY AFTER IT**"), Hand->GetVisibleFlag());
	Pass(1.0f);
	TestTrue(TEXT("**AND HOLDS IT AGAIN ONCE THE MOVEMENT IS OVER**"), Hand->GetVisibleFlag());

	TestTrue(TEXT("set-up: it throws again"), Player->PlaySkillMovement(Throw, EPart::Start));
	Pass(0.45f);
	TestFalse(TEXT("CONTROL: empty"), Hand->GetVisibleFlag());
	TestTrue(TEXT("set-up: and cuts at once"), Player->PlaySkillMovement(Cut, EPart::Start));
	TestTrue(TEXT("**THE NEXT MOVEMENT HAS THE WEAPON**"), Hand->GetVisibleFlag());
	Pass(0.45f);
	TestTrue(TEXT("and keeps it"), Hand->GetVisibleFlag());
	const auto PartNow = [Player]() { return Player->LastMovementBegun() ? static_cast<int32>(Player->LastMovementBegun()->Part) : -1; };
	TestEqual(TEXT("CONTROL: a cut with free feet"), PartNow(), static_cast<int32>(EPart::Start));

	TestTrue(TEXT("set-up: a stance"), Player->HoldSkillMovement(Stance));
	TestTrue(TEXT("set-up: a cut in it"), Player->PlaySkillMovement(Cut, EPart::Start));
	TestEqual(TEXT("**OUT OF THE STANCE IT IS THE OTHER ONE**"), PartNow(), static_cast<int32>(EPart::FromAStance));
	TestTrue(TEXT("and its blow waits for it as any swing's"), Player->SecondsUntilTheSwingConnects() > 0.0f);
	Player->LetGoOfSkillMovement(Stance);
	TestTrue(TEXT("set-up: a cut after it"), Player->PlaySkillMovement(Cut, EPart::Start));
	TestEqual(TEXT("free again"), PartNow(), static_cast<int32>(EPart::Start));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillMovementsHeldSkillTest,
	"Cataclysm.SkillMovements.ABuffHoldsItsUserInItsStanceUntilItEnds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Combat Stance, for two seconds. */
bool FCataclysmSkillMovementsHeldSkillTest::RunTest(const FString&)
{
	const FName Stance(TEXT("War_Sword_Support"));
	FCataclysmSkillMovements::FScopedTestRows Rows({{TEXT("War_Sword_Support"), ECataclysmMovementPart::Held,
		TEXT("/Game/Characters/Mannequins/Anims/Skills/PM_Own_Dagger_Turn.PM_Own_Dagger_Turn"), ECataclysmBladeGoes::NotAcross}});
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
	ACataclysmPlayerController* Controller = World->SpawnActor<ACataclysmPlayerController>();
	ACataclysmPlayerCharacter* Player = World->SpawnActor<ACataclysmPlayerCharacter>();
	if (!TestTrue(TEXT("set-up: a player"), State && Controller && Player))
	{
		return false;
	}
	Controller->SetPlayerState(State);
	Controller->Possess(Player);
	UCataclysmAbilitySystemComponent* System = State->GetCataclysmAbilitySystemComponent();
	const FGameplayAbilitySpecHandle Handle =
		System->GiveAbilityInSlot(UCataclysmSelfBuffSkill::StaticClass(), ECataclysmAbilitySlot::Support, 1, Player);
	const FGameplayAbilitySpec* Spec = System->FindAbilitySpecFromHandle(Handle);
	UCataclysmSelfBuffSkill* Skill = Spec ? Cast<UCataclysmSelfBuffSkill>(Spec->GetPrimaryInstance()) : nullptr;
	if (!TestNotNull(TEXT("set-up: the buff"), Skill))
	{
		return false;
	}
	Skill->SkillRow = Stance;
	Skill->Params = UCataclysmSkillShapes::ParseParams(TEXT("Duration=2; Grants=block_chance:flat:20"));
	TestTrue(TEXT("set-up: it is used"), System->TryActivateAbility(Handle, false));
	TestEqual(TEXT("**THE BODY IS HELD IN ITS STANCE**"), Player->HeldInTheMovementOf(), Stance);
	CataclysmTestWorld::RunClock(World, 1.5f);
	TestTrue(TEXT("while the buff runs"), Skill->IsActive() && Player->HeldInTheMovementOf() == Stance);
	CataclysmTestWorld::RunClock(World, 1.5f);
	TestFalse(TEXT("set-up: it has run out"), Skill->IsActive());
	TestTrue(TEXT("**AND IS LET GO OF WITH IT**"), Player->HeldInTheMovementOf().IsNone());
	return true;
}

#endif // WITH_AUTOMATION_TESTS
