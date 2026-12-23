// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmSkillMovements.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmBasicAttack.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimSequence.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerController.h"
#include "Player/CataclysmPlayerState.h"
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
	return true;
}

#endif // WITH_AUTOMATION_TESTS
