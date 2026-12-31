// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmEmptyHand.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Animation/AnimInstance.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmItem.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestWorld.h"
#include "Tests/CataclysmWarLooksStage.h"

/**
 * THE HAND IS EMPTY WHILE ITS WEAPON FLIES, 2026-12-30 (`FCataclysmEmptyHand`). The owner, from play: a thrown weapon stayed in the hand while its copy
 * flew. HERE: which skills throw the weapon in the hand; that the hand is empty in flight; that it is full again in each case the owner ruled (the next
 * attack begins, the last one is caught, death, the weapon is changed, the next floor); that only the hand that threw is empty; and that it is never
 * empty for longer than what it threw is there. The War Greatsword on its chain is in `Cataclysm.WarGreatswordLooks.`.
 */
namespace CataclysmEmptyHandTest
{
	using CataclysmWarLooksStage::FStage;
	using CataclysmWarLooksStage::M;

	const TCHAR* const SpinningAxe = TEXT("War_Greataxe_Special");
	const TCHAR* const Skirmish = TEXT("War_Sword_Special");

	/** Something in this hand: the weapons' own models are a bought pack's. */
	UStaticMeshComponent* Holds(const FStage& Scene, const TCHAR* Hand)
	{
		TInlineComponentArray<UStaticMeshComponent*> Held(Scene.Player);
		for (UStaticMeshComponent* const One : Held)
		{
			if (One->GetFName() == FName(Hand))
			{
				One->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
				One->SetVisibility(true, true);
				return One;
			}
		}
		return nullptr;
	}

	/** Uses the skill and waits until what it throws is in the air. Nothing moves a shot here but `FStage::Fly`. */
	ACataclysmProjectile* Throws(const FStage& Scene, UCataclysmSkillTemplate* Skill)
	{
		if (!Scene.Uses(Skill, FVector(10.0f * M, 0.0f, 0.0f)))
		{
			return nullptr;
		}
		for (int32 Step = 0; Step < 60 && !Scene.ShotInTheAir(); ++Step)
		{
			Scene.Wait(0.05f);
		}
		return Scene.ShotInTheAir();
	}

	/**
	 * After a ruled case has filled the hand WITHIN THE THROW: the movement that let the weapon go still runs, and until 2026-12-30 its next frame
	 * emptied the hand once more. Says so when no movement plays here.
	 */
	void StaysFullWhileTheThrowStillRuns(FAutomationTestBase& Test, const FStage& Scene, const UStaticMeshComponent& Hand, const TCHAR* Case, bool bMovementRan)
	{
		Scene.Wait(0.1f);
		Test.TestTrue(*FString::Printf(TEXT("%s: **AND THE MOVEMENT THAT LET IT GO DOES NOT EMPTY IT AGAIN**"), Case),
					  Hand.GetVisibleFlag() && !FCataclysmEmptyHand::IsEmpty(Hand));
		if (!bMovementRan)
		{
			CataclysmTestSkip::ReportSkippedHalf(
				Test, FString::Printf(TEXT("%s: no throwing movement plays here, so that it does not empty the hand again was not checked"), Case));
		}
	}

	/** Whether a movement of the user's still plays: the clip that lets the weapon go. */
	bool AMovementPlays(const FStage& Scene)
	{
		const UAnimInstance* const Anim = Scene.Player->GetMesh() ? Scene.Player->GetMesh()->GetAnimInstance() : nullptr;
		return Anim && Anim->IsAnyMontagePlaying();
	}

	/** Lets what flies come to its end, and the skill be ready again. */
	void Lands(const FStage& Scene)
	{
		Scene.Fly(4.0f);
		Scene.Wait(4.0f);
	}
} // namespace CataclysmEmptyHandTest

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmptyHandRowsTest, "Cataclysm.EmptyHand.TheSkillsThatThrowTheWeaponInTheHandAreTheseSix",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** A NEW SKILL WHOSE SHOT IS DRAWN AS THE HAND'S WEAPON FAILS HERE until somebody has said whether it is that weapon or another one. */
bool FCataclysmEmptyHandRowsTest::RunTest(const FString&)
{
	const UDataTable* const Table = UCataclysmWeaponSkills::LoadGeneratedTable();
	TArray<FString> Own;
	TArray<FString> Another;
	for (const TCHAR* const Type : {TEXT("Demonic"), TEXT("Death"), TEXT("War"), TEXT("Void")})
	{
		for (const FCataclysmWeaponSkill& Skill : UCataclysmWeaponSkills::SkillsOfDamageType(Table, Type))
		{
			if (Skill.Shape != ECataclysmSkillShape::Projectile || UCataclysmProjectileSkill::ThrownWeaponBaseFor(Skill.Tags).IsNone())
			{
				continue;
			}
			(FCataclysmEmptyHand::ThrowsItsOwn(Skill.RowName) ? Own : Another).Add(Skill.RowName.ToString());
		}
	}
	Own.Sort();
	Another.Sort();
	TestEqual(TEXT("**THEY THROW THE WEAPON IN THE HAND**: Carom, Harrower, Emberhurl, Thrown Axe, Spinning Axe, Sundering Throw"), FString::Join(Own, TEXT(", ")),
			  FString(TEXT("Demonic_Axe_Heavy, Demonic_Axe_Special, Demonic_Greataxe_Special, War_Axe_Special, War_Greataxe_Special, War_Greatsword_Special")));
	TestEqual(TEXT("**THEY THROW ANOTHER**: a knife of no steel, an axe off the rack, a throwing sword"), FString::Join(Another, TEXT(", ")),
			  FString(TEXT("Death_Dagger_Special, Demonic_Axe_Ultimate, War_Sword_Special")));
	TestEqual(TEXT("and no row is named that is not there"), Another.Num(), FCataclysmEmptyHand::ThrowAnother().Num());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmptyHandPieceTest, "Cataclysm.EmptyHand.SeveralMayFlyAndTheHandIsFullWhenTheLastIsCaught",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmptyHandPieceTest::RunTest(const FString&)
{
	using namespace CataclysmEmptyHandTest;
	const FStage Scene(TEXT("Axe"));
	UStaticMeshComponent* const Hand = Holds(Scene, TEXT("RightHandWeapon"));
	UStaticMeshComponent* const Other = Holds(Scene, TEXT("LeftHandWeapon"));
	AActor* const First = Scene.World->SpawnActor<AActor>();
	AActor* const Second = Scene.World->SpawnActor<AActor>();
	if (!TestTrue(TEXT("set-up: two hands that hold something, and two things to fly"), Hand && Other && First && Second))
	{
		return false;
	}
	TestTrue(TEXT("CONTROL: the hand is full"), Hand->GetVisibleFlag() && !FCataclysmEmptyHand::IsEmpty(*Hand));
	FCataclysmEmptyHand::While(*Hand, *First);
	TestTrue(TEXT("**EMPTY WHILE ITS WEAPON FLIES**"), !Hand->GetVisibleFlag() && FCataclysmEmptyHand::IsEmpty(*Hand));
	TestTrue(TEXT("**ONLY THE HAND THAT THREW**"), Other->GetVisibleFlag() && !FCataclysmEmptyHand::IsEmpty(*Other));
	FCataclysmEmptyHand::While(*Hand, *Second);
	TestEqual(TEXT("two fly"), FCataclysmEmptyHand::InTheAirFrom(*Hand), 2);
	FCataclysmEmptyHand::NoLonger(*First);
	TestFalse(TEXT("**SEVERAL MAY FLY AT ONCE**: one is caught and the hand stays empty"), Hand->GetVisibleFlag());
	FCataclysmEmptyHand::NoLonger(*Second);
	TestTrue(TEXT("**FULL WHEN THE LAST ONE IS CAUGHT**"), Hand->GetVisibleFlag() && !FCataclysmEmptyHand::IsEmpty(*Hand));

	// THE CLIP THAT LETS GO, AND WHAT FLIES AFTER IT IS OVER.
	FCataclysmEmptyHand::LetGoByTheMovement(*Hand, true);
	TestFalse(TEXT("the clip lets go"), Hand->GetVisibleFlag());
	FCataclysmEmptyHand::While(*Hand, *First);
	FCataclysmEmptyHand::LetGoByTheMovement(*Hand, false);
	TestFalse(TEXT("**THE END OF THE CLIP NO LONGER FILLS A HAND WHOSE WEAPON FLIES**"), Hand->GetVisibleFlag());
	FCataclysmEmptyHand::NoLonger(*First);
	TestTrue(TEXT("and with nothing in the air the clip's end fills it"), Hand->GetVisibleFlag());
	FCataclysmEmptyHand::LetGoByTheMovement(*Hand, true);
	FCataclysmEmptyHand::LetGoByTheMovement(*Hand, false);
	TestTrue(TEXT("CONTROL: a clip alone empties it and fills it, as before"), Hand->GetVisibleFlag());

	// FILLED, WHATEVER FLIES.
	FCataclysmEmptyHand::While(*Hand, *First);
	FCataclysmEmptyHand::While(*Other, *Second);
	FCataclysmEmptyHand::Fill(*Scene.Player);
	TestTrue(TEXT("**BOTH HANDS ARE FULL WHEN THE BODY IS FILLED**"), Hand->GetVisibleFlag() && Other->GetVisibleFlag());
	TestTrue(TEXT("**AND WHAT FLIES GOES ON FLYING**"), IsValid(First) && IsValid(Second));
	FCataclysmEmptyHand::NoLonger(*First);
	TestTrue(TEXT("what is caught later changes nothing"), Hand->GetVisibleFlag());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmptyHandThrowTest, "Cataclysm.EmptyHand.TheHandIsEmptyWhileItsWeaponFliesAndFullAgainInEachRuledCase",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Spinning Axe, thrown as the game throws it: 12 m out and back. */
bool FCataclysmEmptyHandThrowTest::RunTest(const FString&)
{
	using namespace CataclysmEmptyHandTest;
	const FStage Scene(TEXT("Greataxe"));
	UStaticMeshComponent* const Hand = Holds(Scene, TEXT("RightHandWeapon"));
	UStaticMeshComponent* const Other = Holds(Scene, TEXT("LeftHandWeapon"));
	UCataclysmSkillTemplate* const Throw = Scene.Learn(SpinningAxe);
	// THE WEAPON'S OWN BASIC ATTACK. It has no row: `Learn` found none under "War_Greataxe_Basic", and this set-up failed in the first run of 2026-12-30.
	UCataclysmSkillTemplate* const Blow = Scene.LearnTheBasicAttack();
	if (!TestTrue(TEXT("set-up: a Greataxe in the hand, Spinning Axe and the basic attack"), Scene.System && Hand && Other && Throw && Blow))
	{
		return false;
	}

	// 1. IN FLIGHT, AND CAUGHT.
	ACataclysmProjectile* Shot = Throws(Scene, Throw);
	if (!TestNotNull(TEXT("set-up: the axe is in the air"), Shot))
	{
		return false;
	}
	TestFalse(TEXT("**THE HAND IS EMPTY WHILE ITS WEAPON FLIES**"), Hand->GetVisibleFlag());
	TestTrue(TEXT("**AND THE OTHER HAND IS NOT**"), Other->GetVisibleFlag());
	Scene.Fly(0.3f);
	TestTrue(TEXT("still on its way out, and the hand still empty"), Scene.ShotInTheAir() == Shot && !Hand->GetVisibleFlag());
	Lands(Scene);
	TestNull(TEXT("set-up: it has come back"), Scene.ShotInTheAir());
	TestTrue(TEXT("**FULL WHEN IT IS CAUGHT**"), Hand->GetVisibleFlag());

	// 2. THE NEXT ATTACK BEGINS WHILE IT FLIES.
	Shot = Throws(Scene, Throw);
	if (!TestNotNull(TEXT("set-up: thrown again"), Shot))
	{
		return false;
	}
	TestFalse(TEXT("empty again"), Hand->GetVisibleFlag());
	// THE SWING IS OVER, and the axe hangs where it is.
	Scene.Wait(1.5f);
	TestFalse(TEXT("**THE END OF THE THROWING MOVEMENT DOES NOT FILL IT**"), Hand->GetVisibleFlag());
	if (TestTrue(TEXT("set-up: the next attack begins"), Scene.Uses(Blow, FVector(2.0f * M, 0.0f, 0.0f))))
	{
		TestTrue(TEXT("**THE WEAPON IS SEEN IN THE HAND AS THE NEXT ATTACK BEGINS**"), Hand->GetVisibleFlag());
		TestTrue(TEXT("**AND WHAT FLIES GOES ON FLYING**"), IsValid(Shot) && !Shot->bFinished);
	}
	Lands(Scene);
	TestTrue(TEXT("and it is full after that one is caught"), Hand->GetVisibleFlag());

	// 3. NEVER EMPTY FOR LONGER THAN WHAT IT THREW IS THERE.
	Shot = Throws(Scene, Throw);
	if (!TestNotNull(TEXT("set-up: thrown a third time"), Shot))
	{
		return false;
	}
	TestFalse(TEXT("empty a third time"), Hand->GetVisibleFlag());
	Shot->Destroy();
	TestTrue(TEXT("**FULL THE MOMENT WHAT IT THREW IS GONE**"), Hand->GetVisibleFlag());
	Lands(Scene);

	// 4. ON THE NEXT FLOOR.
	Shot = Throws(Scene, Throw);
	if (!TestNotNull(TEXT("set-up: thrown a fourth time"), Shot))
	{
		return false;
	}
	TestFalse(TEXT("empty a fourth time"), Hand->GetVisibleFlag());
	bool bMovementRan = AMovementPlays(Scene);
	Scene.Player->NotePutOnAFloor();
	TestTrue(TEXT("**FULL ON THE NEXT FLOOR**"), Hand->GetVisibleFlag());
	StaysFullWhileTheThrowStillRuns(*this, Scene, *Hand, TEXT("on the next floor"), bMovementRan);
	Lands(Scene);

	// 5. AT DEATH.
	Shot = Throws(Scene, Throw);
	if (!TestNotNull(TEXT("set-up: thrown a fifth time"), Shot))
	{
		return false;
	}
	TestFalse(TEXT("empty a fifth time"), Hand->GetVisibleFlag());
	bMovementRan = AMovementPlays(Scene);
	Scene.Player->HandleDeath();
	TestTrue(TEXT("**FULL AT DEATH**"), Hand->GetVisibleFlag());
	StaysFullWhileTheThrowStillRuns(*this, Scene, *Hand, TEXT("at death"), bMovementRan);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEmptyHandChangeTest, "Cataclysm.EmptyHand.TheHandIsFullWhenTheWeaponIsChangedAndStaysFullForAThrowingSword",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEmptyHandChangeTest::RunTest(const FString&)
{
	using namespace CataclysmEmptyHandTest;
	{
		const FStage Scene(TEXT("Greataxe"));
		UStaticMeshComponent* const Hand = Holds(Scene, TEXT("RightHandWeapon"));
		UCataclysmSkillTemplate* const Throw = Scene.Learn(SpinningAxe);
		ACataclysmProjectile* const Shot = Hand && Throw ? Throws(Scene, Throw) : nullptr;
		if (!TestTrue(TEXT("set-up: Spinning Axe is in the air and the hand is empty"), Shot && !Hand->GetVisibleFlag()))
		{
			return false;
		}
		FCataclysmItem Next;
		Next.Base = FName(TEXT("Weapon_Greatsword"));
		Next.DamageTypes = {FName(TEXT("War"))};
		FCataclysmItem Off, AlsoOff;
		const bool bMovementRan = AMovementPlays(Scene);
		Scene.Player->GetEquipment()->EquipInto(Next, ECataclysmGearSlot::Weapon1, Off, AlsoOff);
		TestTrue(TEXT("**FULL WHEN THE WEAPON IS CHANGED**"), Hand->GetVisibleFlag() && !FCataclysmEmptyHand::IsEmpty(*Hand));
		StaysFullWhileTheThrowStillRuns(*this, Scene, *Hand, TEXT("when the weapon is changed"), bMovementRan);
	}
	// SKIRMISH HURLS A THROWING SWORD, drawn with the free hand: the main sword stays where it is.
	const FStage Scene(TEXT("Sword"));
	UStaticMeshComponent* const Hand = Holds(Scene, TEXT("RightHandWeapon"));
	UCataclysmSkillTemplate* const Throw = Scene.Learn(Skirmish);
	ACataclysmProjectile* const Shot = Hand && Throw ? Throws(Scene, Throw) : nullptr;
	if (!TestNotNull(TEXT("set-up: Skirmish's sword is in the air"), Shot))
	{
		return false;
	}
	TestTrue(TEXT("**A SKILL THAT THROWS ANOTHER WEAPON LEAVES THE HAND FULL**"), Hand->GetVisibleFlag() && !FCataclysmEmptyHand::IsEmpty(*Hand));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
