// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmEmptyHand.h"
#include "Animation/AnimInstance.h"
#include "Camera/CameraComponent.h"
#include "Character/CataclysmBodyParts.h"
#include "Character/CataclysmCharacterLook.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmPlayerFigure.h"
#include "Character/CataclysmPlayerHandsAnimInstance.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Items/CataclysmWeaponMeshes.h"
#include "Dom/JsonObject.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "Misc/ScopeExit.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "PhysicsEngine/SkeletalBodySetup.h"
#include "Player/CataclysmGameInstance.h"
#include "Player/CataclysmPlayerState.h"
#include "Save/CataclysmSaveApply.h"
#include "Save/CataclysmSaveGather.h"
#include "Save/CataclysmSaveRecords.h"
#include "Save/CataclysmSaveStorage.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Tests/CataclysmSaveFixtures.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * The look a character wears in a level and keeps in its save. The owner, 2026-12-30: "Let's just do the sliders".
 *
 * WHAT THESE GUARD. That the look goes from the player state into the record and back onto a standing character; that a record
 * written before the look existed, and one that holds values nobody knows, still load; and the decision's second judgement,
 * "Height is for the eye only": the capsule, the body's parts as a round area and a ray find them, the speed, the camera and where a
 * blow begins are the same at 160 cm and at 195 cm, and the weapon in the hand keeps its size. And that a body of the player's own
 * is struck where the grey figure was and is no bigger for the rules (ruled 2026-12-31).
 *
 * WHAT THEY DO NOT COVER. Whether a foot is seen to slide: that is for a film. The pace during a swing on the move is 1 on purpose.
 */

namespace CataclysmWornLookTest
{
	using CataclysmTestWorld::MakeWorldThatHasBegunPlay;

	inline ACataclysmPlayerCharacter* SpawnPossessedPlayer(UWorld* World, const FVector& At = FVector::ZeroVector)
	{
		ACataclysmPlayerState* PlayerState = World->SpawnActor<ACataclysmPlayerState>();
		APlayerController* Controller = World->SpawnActor<APlayerController>();
		ACataclysmPlayerCharacter* Character = World->SpawnActor<ACataclysmPlayerCharacter>(At, FRotator::ZeroRotator);
		if (!PlayerState || !Controller || !Character)
		{
			return nullptr;
		}
		Controller->SetPlayerState(PlayerState);
		Controller->Possess(Character);
		return Character;
	}

	inline FCataclysmCharacterLook Man(int32 HeightCm)
	{
		FCataclysmCharacterLook Look;
		Look.HeightCm = HeightCm;
		return Look;
	}

	inline FCataclysmCharacterLook Woman(int32 HeightCm)
	{
		FCataclysmCharacterLook Look = FCataclysmCharacterLook::DefaultFor(true);
		Look.HeightCm = HeightCm;
		return Look;
	}

	/** The static meshes that hang on the player's body: its two hands. */
	inline TArray<UStaticMeshComponent*> HandsOf(const ACataclysmPlayerCharacter& Player)
	{
		TArray<UStaticMeshComponent*> Hands;
		for (UActorComponent* Each : Player.GetComponents())
		{
			UStaticMeshComponent* Hand = Cast<UStaticMeshComponent>(Each);
			// What hangs on a bone of the body. The two swing bands hang on the body itself and are not hands.
			if (Hand && Hand->GetAttachParent() == Player.GetMesh() && !Hand->GetAttachSocketName().IsNone())
			{
				Hands.Add(Hand);
			}
		}
		return Hands;
	}

	/**
	 * WHERE THE RULES FIND THE BODY'S PARTS: a round area of 6 cm at every point of a grid about the character, and a ray down
	 * through each column of it. One letter a question, so two answers are compared as text and a difference names its place.
	 */
	inline FString WhereTheRulesFindTheBody(const ACataclysmPlayerCharacter& Player, int32& OutTouched)
	{
		FString Found;
		OutTouched = 0;
		const USkeletalMeshComponent* Body = Player.GetMesh();
		FCataclysmBodyShapes Shapes;
		const FVector Middle = Player.GetActorLocation();
		for (int32 X = -120; X <= 120; X += 12)
		{
			for (int32 Y = -120; Y <= 120; Y += 12)
			{
				for (int32 Z = -96; Z <= 108; Z += 12)
				{
					const bool bTouched = Shapes.TouchedBySphere(*Body, Middle + FVector(X, Y, Z), 6.0f, nullptr);
					OutTouched += bTouched ? 1 : 0;
					Found += bTouched ? TEXT("x") : TEXT(".");
				}
				float DistanceCm = 0.0f;
				FVector Point = FVector::ZeroVector;
				int32 Part = INDEX_NONE;
				const bool bMet = Shapes.MetByRay(*Body, Middle + FVector(X, Y, 300.0), Middle + FVector(X, Y, -300.0), DistanceCm, Point, Part);
				Found += bMet ? FString::Printf(TEXT("|%d:%d "), Part, FMath::RoundToInt32(DistanceCm * 10.0f)) : TEXT("|- ");
			}
		}
		return Found;
	}

	/**
	 * HOW MUCH ROOM THE RULES FIND THE BODY IN: at how many points of a grid of 4 cm about the character a round area of 6 cm
	 * touches a part, and at how many of them each part is touched, by its bone's name.
	 *
	 * THE GRID OF 12 CM ABOVE CANNOT COMPARE TWO BODIES. Its count of one unchanged body lies between 132 and 162 as that body is
	 * moved by centimetres (measured on the physics asset's shapes, 2026-12-31): a body whose joints lie elsewhere fails it without
	 * being bigger. This one is 27 times as fine, so that it measures the room and not where the body stands on the grid.
	 */
	inline int32 RoomTheRulesFindTheBodyIn(const ACataclysmPlayerCharacter& Player, TMap<FName, int32>& OutByPart)
	{
		OutByPart.Reset();
		const USkeletalMeshComponent* Body = Player.GetMesh();
		const UPhysicsAsset* const Asset = Body->GetPhysicsAsset();
		FCataclysmBodyShapes Shapes;
		const FVector Middle = Player.GetActorLocation();
		int32 Touched = 0;
		TArray<int32> Parts;
		for (int32 X = -120; X <= 120; X += 4)
		{
			for (int32 Y = -120; Y <= 120; Y += 4)
			{
				for (int32 Z = -96; Z <= 108; Z += 4)
				{
					Parts.Reset();
					if (!Shapes.TouchedBySphere(*Body, Middle + FVector(X, Y, Z), 6.0f, &Parts))
					{
						continue;
					}
					++Touched;
					for (const int32 Part : Parts)
					{
						const bool bKnown = Asset && Asset->SkeletalBodySetups.IsValidIndex(Part) && Asset->SkeletalBodySetups[Part];
						++OutByPart.FindOrAdd(bKnown ? Asset->SkeletalBodySetups[Part]->BoneName : NAME_None);
					}
				}
			}
		}
		return Touched;
	}

	/** Where the rules have a bone, in cm from the character's middle: the drawn body's size taken out again about its feet. */
	inline FVector WhereTheRulesHave(const ACataclysmPlayerCharacter& Player, const FName Bone)
	{
		const USkeletalMeshComponent* Body = Player.GetMesh();
		const FVector Feet = Body->GetComponentLocation();
		return Feet + (Body->GetBoneLocation(Bone) - Feet) / FMath::Max(0.01f, Player.FigureScale()) - Player.GetActorLocation();
	}

	/** One body's room as a line for the log: the whole, each part's share of it, and where five of its joints lie. */
	inline FString RoomSaid(const ACataclysmPlayerCharacter& Player, const TCHAR* const Which, const int32 Room, TMap<FName, int32> ByPart)
	{
		FString Said = FString::Printf(TEXT("WORN LOOK HIT ZONE: %s: %d points;"), Which, Room);
		ByPart.KeySort(FNameLexicalLess());
		for (const TPair<FName, int32>& Each : ByPart)
		{
			Said += FString::Printf(TEXT(" %s %d"), *Each.Key.ToString(), Each.Value);
		}
		Said += TEXT("; joints, cm from the middle:");
		for (const TCHAR* const Bone : {TEXT("head"), TEXT("upperarm_l"), TEXT("lowerarm_l"), TEXT("hand_l"), TEXT("foot_l")})
		{
			if (Player.GetMesh()->GetBoneIndex(Bone) != INDEX_NONE)
			{
				const FVector At = WhereTheRulesHave(Player, Bone);
				Said += FString::Printf(TEXT(" %s (%.1f, %.1f, %.1f)"), Bone, At.X, At.Y, At.Z);
			}
		}
		return Said;
	}
}

#define CATACLYSM_WORN_LOOK_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

// --------------------------------------------------------------------------
// Saved
// --------------------------------------------------------------------------

CATACLYSM_WORN_LOOK_TEST(FCataclysmWornLookNobodyDressedTest, "Cataclysm.WornLook.ACharacterNobodyDressedIsTheFigureAsItWasMade")
{
	// EVERY OTHER AUTOMATION TEST STANDS A CHARACTER UP WITHOUT A CREATOR OR A SAVE: it must be exactly the character it was.
	UWorld* World = CataclysmWornLookTest::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmPlayerCharacter* Player = CataclysmWornLookTest::SpawnPossessedPlayer(World);
	ACataclysmPlayerState* State = Player ? Player->GetPlayerState<ACataclysmPlayerState>() : nullptr;
	if (!TestNotNull(TEXT("set-up: a possessed player with a state"), State))
	{
		return false;
	}
	TestFalse(TEXT("nobody set its look"), State->HasLook());
	TestTrue(TEXT("its body is as large as it was made"), Player->GetMesh()->GetRelativeScale3D().Equals(FVector::OneVector, 0.0));
	TestEqual(TEXT("the rules and the eye see one size"), Player->FigureScale(), 1.0f);
	TestFalse(TEXT("it has no size of its own"), Player->HasAFigureOfItsOwnSize());
	Player->GetCharacterMovement()->Velocity = FVector(300.0, 0.0, 0.0);
	Player->StepAtTheFiguresSize();
	TestEqual(TEXT("walking, its body plays at its own pace"), Player->GetMesh()->GlobalAnimRateScale, 1.0f);

	// AND THE SAVE WRITES NO LOOK FOR IT: the record keeps its own default.
	UCataclysmCharacterSave* Record = NewObject<UCataclysmCharacterSave>();
	Record->Look = CataclysmWornLookTest::Woman(165);
	TestTrue(TEXT("the record is gathered"), FCataclysmSaveGather::CharacterFrom(*Player, *Record));
	TestTrue(TEXT("a look nobody set is not written over what the record held"), Record->Look == CataclysmWornLookTest::Woman(165));
	return true;
}

CATACLYSM_WORN_LOOK_TEST(FCataclysmWornLookRoundTripTest, "Cataclysm.WornLook.TheLookIsSavedAndALoadedCharacterWearsIt")
{
	UWorld* World = CataclysmWornLookTest::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmPlayerCharacter* Saved = CataclysmWornLookTest::SpawnPossessedPlayer(World);
	ACataclysmPlayerCharacter* Loaded = CataclysmWornLookTest::SpawnPossessedPlayer(World, FVector(2000.0, 0.0, 0.0));
	ACataclysmPlayerState* SavedState = Saved ? Saved->GetPlayerState<ACataclysmPlayerState>() : nullptr;
	ACataclysmPlayerState* LoadedState = Loaded ? Loaded->GetPlayerState<ACataclysmPlayerState>() : nullptr;
	if (!TestNotNull(TEXT("set-up: the character to save has a player state"), SavedState)
		|| !TestNotNull(TEXT("set-up: so does the character to load into"), LoadedState))
	{
		return false;
	}

	FCataclysmCharacterLook Look = CataclysmWornLookTest::Woman(165);
	Look.Weight = 0.5f;
	Look.Muscle = -0.75f;
	Look.Face = TEXT("WomanC");
	Look.Hair = TEXT("M_TwistedBraids");
	Look.HairColour = TEXT("Red");
	Look.SkinTone = TEXT("Tone7");
	Look.EyeColour = TEXT("Amber");
	SavedState->SetLook(Look);
	TestTrue(TEXT("the standing character wears it at once"),
			 FMath::IsNearlyEqual(Saved->FigureScale(), 165.0f / 180.5f, 1.0e-5f)
				 && Saved->GetMesh()->GetRelativeScale3D().Equals(FVector(165.0 / 180.5), 1.0e-5));

	UCataclysmCharacterSave* Record = NewObject<UCataclysmCharacterSave>();
	int32 SkillsRefused = 0;
	FString Why;
	if (!TestTrue(TEXT("set-up: the character is gathered"), FCataclysmSaveGather::CharacterFrom(*Saved, *Record))
		|| !TestTrue(TEXT("**THE RECORD HOLDS THE LOOK**"), Record->Look == Look)
		|| !TestFalse(TEXT("CONTROL: the second character has no look before the load"), LoadedState->HasLook())
		|| !TestTrue(TEXT("the record loads"), FCataclysmSaveApply::CharacterInto(*Record, *Loaded, SkillsRefused, Why)))
	{
		AddInfo(FString::Printf(TEXT("WORN LOOK ROUND TRIP: stopped before the end; the load said '%s'"), *Why));
		return false;
	}
	TestTrue(TEXT("**THE LOADED CHARACTER'S STATE HOLDS THE LOOK**"), LoadedState->HasLook() && LoadedState->GetLook() == Look);
	TestTrue(TEXT("**AND ITS BODY WEARS IT**"), Loaded->GetMesh()->GetRelativeScale3D().Equals(FVector(165.0 / 180.5), 1.0e-5));
	TestEqual(TEXT("the rules are told how much smaller it is drawn"), Loaded->FigureScale(), 165.0f / 180.5f, 1.0e-5f);

	// AND THROUGH THE FILE: what is written is what is read.
	FString Json;
	FString Message;
	Record->SchemaVersion = UCataclysmCharacterSave::SchemaVersionNow; // The version this build writes, whoever gathered it.
	if (!TestTrue(TEXT("the record is written"), FCataclysmSaveStorage::ToJson(Record, Json, Message)))
	{
		AddError(Message);
		return false;
	}
	ECataclysmSaveLoadResult Result = ECataclysmSaveLoadResult::NotValidJson;
	const UCataclysmCharacterSave* Read = Cast<UCataclysmCharacterSave>(
		FCataclysmSaveStorage::FromJson(Json, UCataclysmCharacterSave::StaticClass(), GetTransientPackage(), Result, Message));
	if (TestNotNull(TEXT("the written record reads"), Read))
	{
		TestTrue(TEXT("with the same look"), Read->Look == Look);
	}
	return true;
}

CATACLYSM_WORN_LOOK_TEST(FCataclysmWornLookOldFileTest, "Cataclysm.WornLook.AFileWrittenBeforeTheLookLoadsAsTheMiddleMan")
{
	FString Reason;
	const TSharedPtr<FJsonObject> Parsed = CataclysmSaveFixtures::ReadParsed(TEXT("Character_v19.json"), Reason);
	if (!Parsed.IsValid())
	{
		AddError(Reason);
		return false;
	}

	// THE COMMITTED FILE FIRST, one field at a time: none of them is the record's default.
	ECataclysmSaveLoadResult Result = ECataclysmSaveLoadResult::NotValidJson;
	FString Message;
	FString Text;
	if (!CataclysmSaveFixtures::Read(TEXT("Character_v19.json"), Text, Reason))
	{
		AddError(Reason);
		return false;
	}
	const UCataclysmCharacterSave* Now = Cast<UCataclysmCharacterSave>(
		FCataclysmSaveStorage::FromJson(Text, UCataclysmCharacterSave::StaticClass(), GetTransientPackage(), Result, Message));
	if (!TestNotNull(TEXT("the committed file reads"), Now))
	{
		return false;
	}
	TestTrue(TEXT("a woman"), Now->Look.IsWoman());
	TestEqual(TEXT("168 cm"), Now->Look.HeightCm, 168);
	TestEqual(TEXT("weight"), Now->Look.Weight, 0.5f);
	TestEqual(TEXT("muscle"), Now->Look.Muscle, -0.25f);
	TestEqual(TEXT("face"), Now->Look.Face, FName(TEXT("WomanB")));
	TestEqual(TEXT("hair"), Now->Look.Hair, FName(TEXT("M_BobStraight")));
	TestEqual(TEXT("hair colour"), Now->Look.HairColour, FName(TEXT("Auburn")));
	TestTrue(TEXT("no beard"), Now->Look.Beard.IsNone());
	TestEqual(TEXT("skin tone"), Now->Look.SkinTone, FName(TEXT("Tone5")));
	TestEqual(TEXT("eye colour"), Now->Look.EyeColour, FName(TEXT("Green")));
	TestTrue(TEXT("and it is a look that is allowed as it is"), Now->Look == Now->Look.Allowed());

	// THE SAME FILE AS A BUILD BEFORE 2026-12-30 WROTE IT: without the look.
	if (!TestTrue(TEXT("CONTROL: the committed file carries a look to take out"), Parsed->HasField(TEXT("Look"))))
	{
		return false;
	}
	Parsed->RemoveField(TEXT("Look"));
	FString Older;
	const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Older);
	FJsonSerializer::Serialize(Parsed.ToSharedRef(), Writer);
	TestFalse(TEXT("the older shape really is missing the field"), Older.Contains(TEXT("HeightCm")));

	const UCataclysmCharacterSave* Read = Cast<UCataclysmCharacterSave>(
		FCataclysmSaveStorage::FromJson(Older, UCataclysmCharacterSave::StaticClass(), GetTransientPackage(), Result, Message));
	if (!TestNotNull(TEXT("**A FILE WITHOUT THE LOOK STILL LOADS**"), Read))
	{
		AddError(FString::Printf(TEXT("it was refused: %s -- %s"), FCataclysmSaveStorage::Describe(Result), *Message));
		return false;
	}
	TestTrue(TEXT("**AND ITS CHARACTER IS THE MIDDLE MAN**"), Read->Look == FCataclysmCharacterLook());
	// AND NOTHING ELSE WAS LOST WITH IT.
	TestEqual(TEXT("the name still reads"), Read->CharacterName, Now->CharacterName);
	TestEqual(TEXT("and the weapon chosen at creation"), Read->StartingWeaponType, Now->StartingWeaponType);
	return true;
}

CATACLYSM_WORN_LOOK_TEST(FCataclysmWornLookUnknownValuesTest, "Cataclysm.WornLook.AFileWithALookNobodyKnowsLoadsAndIsBroughtIntoItsLimits")
{
	FString Text;
	FString Reason;
	if (!CataclysmSaveFixtures::Read(TEXT("Character_v19.json"), Text, Reason))
	{
		AddError(Reason);
		return false;
	}
	// A FILE SOMEBODY EDITED, or one a later build wrote with names this one does not have.
	const TPair<const TCHAR*, const TCHAR*> Changes[] = {
		{TEXT("\"Sex\": \"Woman\""), TEXT("\"Sex\": \"Elf\"")},
		{TEXT("\"HeightCm\": 168"), TEXT("\"HeightCm\": 900")},
		{TEXT("\"Weight\": 0.5"), TEXT("\"Weight\": -40")},
		{TEXT("\"Hair\": \"M_BobStraight\""), TEXT("\"Hair\": \"Hat\"")},
		{TEXT("\"SkinTone\": \"Tone5\""), TEXT("\"SkinTone\": \"Tone50\"")},
	};
	for (const TPair<const TCHAR*, const TCHAR*>& Each : Changes)
	{
		if (!TestTrue(FString::Printf(TEXT("CONTROL: the committed file holds %s"), Each.Key), Text.Contains(Each.Key)))
		{
			return false;
		}
		Text = Text.Replace(Each.Key, Each.Value);
	}

	ECataclysmSaveLoadResult Result = ECataclysmSaveLoadResult::NotValidJson;
	FString Message;
	UCataclysmCharacterSave* Read = Cast<UCataclysmCharacterSave>(
		FCataclysmSaveStorage::FromJson(Text, UCataclysmCharacterSave::StaticClass(), GetTransientPackage(), Result, Message));
	if (!TestNotNull(TEXT("**A WORD NOBODY KNOWS DOES NOT REFUSE THE CHARACTER**"), Read))
	{
		AddError(FString::Printf(TEXT("it was refused: %s -- %s"), FCataclysmSaveStorage::Describe(Result), *Message));
		return false;
	}
	TestEqual(TEXT("CONTROL: the record holds what the file said"), Read->Look.HeightCm, 900);

	// ON A PLAYER STATE IT IS A LOOK EVERYBODY CAN DRAW.
	UWorld* World = CataclysmWornLookTest::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
	if (!TestNotNull(TEXT("set-up: a player state"), State))
	{
		return false;
	}
	State->SetLook(Read->Look);
	const FCataclysmCharacterLook& Held = State->GetLook();
	TestTrue(TEXT("a sex nobody knows is a man"), !Held.IsWoman() && Held.Sex == CataclysmCharacterLook::Man);
	TestEqual(TEXT("no man is taller than 195 cm"), Held.HeightCm, 195);
	TestEqual(TEXT("nor thinner than the thin end"), Held.Weight, -1.0f);
	TestEqual(TEXT("a hairstyle nobody knows is the usual one"), Held.Hair, CataclysmCharacterLook::DefaultHair(false));
	TestEqual(TEXT("a skin tone nobody knows is the third"), Held.SkinTone, FName(TEXT("Tone3")));
	TestEqual(TEXT("a woman's face on a man is the usual man's"), Held.Face, CataclysmCharacterLook::DefaultFace(false));
	TestEqual(TEXT("what was known is kept: the muscle"), Held.Muscle, -0.25f);
	TestEqual(TEXT("and the eyes"), Held.EyeColour, FName(TEXT("Green")));
	return true;
}

CATACLYSM_WORN_LOOK_TEST(FCataclysmWornLookNewCharacterTest, "Cataclysm.WornLook.TheCreationHandedOverCarriesTheLook")
{
	// WHAT THE NEW-CHARACTER SCREEN HANDS TO THE LEVEL: a creation nobody gave a look is the middle man's.
	const FCataclysmPendingCreation Creation;
	TestTrue(TEXT("a creation nobody gave a look holds the middle man"), Creation.Look == FCataclysmCharacterLook());
	return true;
}

// --------------------------------------------------------------------------
// Height is for the eye only
// --------------------------------------------------------------------------

CATACLYSM_WORN_LOOK_TEST(FCataclysmWornLookHitZoneTest, "Cataclysm.WornLook.TheHitZoneIsTheSameAt160And195Cm")
{
	UWorld* World = CataclysmWornLookTest::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmPlayerCharacter* Player = CataclysmWornLookTest::SpawnPossessedPlayer(World);
	ACataclysmPlayerState* State = Player ? Player->GetPlayerState<ACataclysmPlayerState>() : nullptr;
	if (!TestNotNull(TEXT("set-up: a possessed player with a state"), State))
	{
		return false;
	}
	USkeletalMeshComponent* Body = Player->GetMesh();
	const UCapsuleComponent* Capsule = Player->GetCapsuleComponent();
	const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
	const float Radius = Capsule->GetScaledCapsuleRadius();
	const USkeletalMesh* const GreyFigure = Body->GetSkeletalMeshAsset();
	Body->RefreshBoneTransforms();

	// THE BODY AS IT WAS MADE: the grey figure nobody dressed.
	int32 TouchedAsMade = 0;
	const FString AsMade = CataclysmWornLookTest::WhereTheRulesFindTheBody(*Player, TouchedAsMade);
	TMap<FName, int32> ByPart;
	const int32 RoomAsSpawned = CataclysmWornLookTest::RoomTheRulesFindTheBodyIn(*Player, ByPart);
	AddInfo(CataclysmWornLookTest::RoomSaid(*Player, TEXT("the grey figure as it was spawned"), RoomAsSpawned, ByPart));
	// AND AS IT STANDS RIGHT AFTER ITS ANIMATION BEGAN ANEW, which is how a body stands that was just put on: a look with a body
	// of its own changes the model, and the engine then begins the animation again (`USkeletalMeshComponent::SetSkeletalMesh`).
	Body->InitAnim(/*bForceReinit=*/true);
	Body->RefreshBoneTransforms();
	const int32 RoomAsMade = CataclysmWornLookTest::RoomTheRulesFindTheBodyIn(*Player, ByPart);
	int32 TouchedBegunAnew = 0;
	const FString BegunAnew = CataclysmWornLookTest::WhereTheRulesFindTheBody(*Player, TouchedBegunAnew);
	AddInfo(CataclysmWornLookTest::RoomSaid(*Player, TEXT("the grey figure after its animation began anew"), RoomAsMade, ByPart));
	// A PART OF THE DRAWN BODY FAR FROM ITS FEET, to show below that what is SEEN does change: the head.
	const FName Head(TEXT("head"));
	const bool bHasAHead = Body->GetBoneIndex(Head) != INDEX_NONE;

	bool bOwnBodies = false;
	double HeadsApart = 0.0;
	for (const bool bWoman : {true, false})
	{
		const TCHAR* const Who = bWoman ? TEXT("WOMAN") : TEXT("MAN");
		FString At[2];
		FVector HeadAt[2];
		int32 Which = 0;
		for (const int32 HeightCm : {160, 195})
		{
			State->SetLook(bWoman ? CataclysmWornLookTest::Woman(HeightCm) : CataclysmWornLookTest::Man(HeightCm));
			Body->RefreshBoneTransforms();
			TestEqual(TEXT("the capsule is as high"), Capsule->GetScaledCapsuleHalfHeight(), HalfHeight);
			TestEqual(TEXT("and as wide"), Capsule->GetScaledCapsuleRadius(), Radius);
			int32 Touched = 0;
			At[Which] = CataclysmWornLookTest::WhereTheRulesFindTheBody(*Player, Touched);
			HeadAt[Which] = bHasAHead ? Body->GetBoneLocation(Head) : FVector::ZeroVector;
			++Which;
		}
		// THE HEIGHT CHANGES NOTHING: the same body at its two ends is found in the very same places, letter for letter.
		TestTrue(FString::Printf(TEXT("**A ROUND AREA AND A RAY FIND THE %s'S PARTS AT 195 CM WHERE THEY FIND THEM AT 160 CM**"), Who), At[0] == At[1]);
		HeadsApart = FMath::Max(HeadsApart, FVector::Dist(HeadAt[0], HeadAt[1]));
		if (bHasAHead)
		{
			TestTrue(FString::Printf(TEXT("CONTROL: the drawn head of the %s lies elsewhere at the two heights"), Who), FVector::Dist(HeadAt[0], HeadAt[1]) > 5.0);
			// STRUCK WHERE THE HEAD IS: a body of the player's own has no head in its model, and its head's part is there all the same.
			TArray<int32> Parts;
			FCataclysmBodyShapes Shapes;
			const UPhysicsAsset* const Asset = Body->GetPhysicsAsset();
			Shapes.TouchedBySphere(*Body, Player->GetActorLocation() + CataclysmWornLookTest::WhereTheRulesHave(*Player, Head), 1.0f, &Parts);
			const bool bTheHeadsPart = Parts.ContainsByPredicate([Asset, Head](const int32 Part)
			{ return Asset && Asset->SkeletalBodySetups.IsValidIndex(Part) && Asset->SkeletalBodySetups[Part] && Asset->SkeletalBodySetups[Part]->BoneName == Head; });
			TestTrue(FString::Printf(TEXT("**THE %s IS STRUCK AT ITS HEAD: THE HEAD'S OWN PART LIES AT THE HEAD'S JOINT**"), Who), bTheHeadsPart || TouchedAsMade == 0);
		}

		// AS THE LOOK STANDS, and then IN THE GREY FIGURE'S OWN POSE: without the body's post-process Blueprint, which lays the
		// stance of the look over the pose (the arms, the shoulders, the feet). The stance is for the eye and is filmed; the
		// room is compared in the same pose.
		const bool bOwn = Body->GetSkeletalMeshAsset() != GreyFigure;
		bOwnBodies |= bOwn;
		const int32 RoomAsItStands = CataclysmWornLookTest::RoomTheRulesFindTheBodyIn(*Player, ByPart);
		AddInfo(CataclysmWornLookTest::RoomSaid(*Player, bWoman ? TEXT("the woman as the look stands") : TEXT("the man as the look stands"), RoomAsItStands, ByPart));
		Body->SetDisablePostProcessBlueprint(true);
		Body->RefreshBoneTransforms();
		const int32 Room = CataclysmWornLookTest::RoomTheRulesFindTheBodyIn(*Player, ByPart);
		AddInfo(CataclysmWornLookTest::RoomSaid(*Player, bWoman ? TEXT("the woman without the stance") : TEXT("the man without the stance"), Room, ByPart));
		Body->SetDisablePostProcessBlueprint(false);
		if (bOwn)
		{
			// NO BIGGER BODY, AND NOT MUCH OF IT LOST. The two sexes' seven bones of another length move the room by about 1 to
			// 2 percent (measured without the engine, 2026-12-31); the limits are the coordinator's of that day.
			TestTrue(FString::Printf(TEXT("**THE %s IS NO BIGGER FOR THE RULES THAN THE GREY FIGURE: at most 3 percent more room (%d against %d)**"), Who, Room, RoomAsMade),
					 Room <= RoomAsMade * 1.03);
			TestTrue(FString::Printf(TEXT("**AND AT LEAST 95 PERCENT OF THE GREY FIGURE'S ROOM IS KEPT (%d against %d)**"), Room, RoomAsMade), Room >= RoomAsMade * 0.95);
		}
		else
		{
			// THE GREY FIGURE AT EVERY HEIGHT is the body as it was made, in the very same places.
			TestTrue(FString::Printf(TEXT("**THE GREY FIGURE DRESSED AS A %s IS FOUND WHERE THE BODY AS IT WAS MADE IS FOUND**"), Who), At[0] == BegunAnew);
			TestEqual(TEXT("and in as much room"), Room, RoomAsMade);
		}
	}

	if (TouchedAsMade == 0 || !bHasAHead)
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the player's model has no body parts here, so only its capsule was compared at the two heights."));
		return true;
	}
	if (!bOwnBodies)
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the files of /Game/PlayerBodies are not on this machine: the room of a body of the player's own was not compared with the grey figure's."));
	}
	AddInfo(FString::Printf(TEXT("WORN LOOK HIT ZONE: %d of the 12 cm grid's places touch a part of the body as it was spawned and %d after its animation began anew (%s); "
								 "the drawn %s lies up to %.1f cm apart at 160 and 195 cm"),
							TouchedAsMade, TouchedBegunAnew, AsMade == BegunAnew ? TEXT("the same places") : TEXT("OTHER PLACES"), *Head.ToString(), HeadsApart));
	return true;
}

CATACLYSM_WORN_LOOK_TEST(FCataclysmWornLookSpeedTest, "Cataclysm.WornLook.TheSpeedIsTheSameAt160And195Cm")
{
	UWorld* World = CataclysmWornLookTest::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmPlayerCharacter* Player = CataclysmWornLookTest::SpawnPossessedPlayer(World);
	ACataclysmPlayerState* State = Player ? Player->GetPlayerState<ACataclysmPlayerState>() : nullptr;
	if (!TestNotNull(TEXT("set-up: a possessed player with a state"), State))
	{
		return false;
	}
	const UCharacterMovementComponent* Movement = Player->GetCharacterMovement();
	const float Speed = Movement->MaxWalkSpeed;
	const float Acceleration = Movement->MaxAcceleration;
	TestTrue(TEXT("set-up: it walks at some speed"), Speed > 0.0f);
	for (const FCataclysmCharacterLook& Look : {CataclysmWornLookTest::Woman(160), CataclysmWornLookTest::Man(195)})
	{
		State->SetLook(Look);
		TestEqual(FString::Printf(TEXT("the walking speed at %d cm"), Look.HeightCm), Movement->MaxWalkSpeed, Speed);
		TestEqual(FString::Printf(TEXT("and how fast it gets there at %d cm"), Look.HeightCm), Movement->MaxAcceleration, Acceleration);
	}
	return true;
}

CATACLYSM_WORN_LOOK_TEST(FCataclysmWornLookCameraTest, "Cataclysm.WornLook.TheCameraIsTheSameAt160And195Cm")
{
	UWorld* World = CataclysmWornLookTest::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmPlayerCharacter* Player = CataclysmWornLookTest::SpawnPossessedPlayer(World);
	ACataclysmPlayerState* State = Player ? Player->GetPlayerState<ACataclysmPlayerState>() : nullptr;
	const USpringArmComponent* Boom = Player ? Player->FindComponentByClass<USpringArmComponent>() : nullptr;
	const UCameraComponent* Camera = Player ? Player->FindComponentByClass<UCameraComponent>() : nullptr;
	if (!TestNotNull(TEXT("set-up: a possessed player with a state"), State) || !TestNotNull(TEXT("set-up: its camera's arm"), Boom)
		|| !TestNotNull(TEXT("set-up: its camera"), Camera))
	{
		return false;
	}
	TestTrue(TEXT("the camera's arm does not hang on the body"), !Boom->IsAttachedTo(Player->GetMesh()));
	const FTransform Arm = Boom->GetComponentTransform();
	const float Length = Boom->TargetArmLength;
	const FVector Offset = Boom->TargetOffset;
	const float Distance = Player->GetTargetCameraDistance();
	const FTransform Sees = Camera->GetComponentTransform();
	for (const FCataclysmCharacterLook& Look : {CataclysmWornLookTest::Woman(160), CataclysmWornLookTest::Man(195)})
	{
		State->SetLook(Look);
		const FString At = FString::Printf(TEXT(" at %d cm"), Look.HeightCm);
		TestTrue(TEXT("the arm stands where it stood") + At, Boom->GetComponentTransform().Equals(Arm, 1.0e-4));
		TestEqual(TEXT("it is as long") + At, Boom->TargetArmLength, Length);
		TestTrue(TEXT("it aims at the same place") + At, Boom->TargetOffset.Equals(Offset, 0.0));
		TestEqual(TEXT("the distance the wheel chose") + At, Player->GetTargetCameraDistance(), Distance);
		TestTrue(TEXT("the camera sees from where it saw") + At, Camera->GetComponentTransform().Equals(Sees, 1.0e-4));
	}
	return true;
}

CATACLYSM_WORN_LOOK_TEST(FCataclysmWornLookReachTest, "Cataclysm.WornLook.ABlowBeginsWhereItBeganAndTheWeaponKeepsItsSize")
{
	UWorld* World = CataclysmWornLookTest::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmPlayerCharacter* Player = CataclysmWornLookTest::SpawnPossessedPlayer(World, FVector(300.0, -200.0, 50.0));
	ACataclysmPlayerState* State = Player ? Player->GetPlayerState<ACataclysmPlayerState>() : nullptr;
	if (!TestNotNull(TEXT("set-up: a possessed player with a state"), State))
	{
		return false;
	}
	// A BLOW REACHES FROM WHERE THE CHARACTER STANDS (`UCataclysmSkillTemplate::CastOrigin`), never from a hand.
	const FVector Stands = Player->GetActorLocation();
	const FVector Size = Player->GetActorScale3D();
	const TArray<UStaticMeshComponent*> Hands = CataclysmWornLookTest::HandsOf(*Player);
	if (!TestEqual(TEXT("set-up: the player's two hands hang on its body"), Hands.Num(), 2))
	{
		return false;
	}
	TArray<FTransform> Held;
	TArray<FVector> FromTheHand;
	for (const UStaticMeshComponent* Hand : Hands)
	{
		Held.Add(Hand->GetRelativeTransform());
		FromTheHand.Add(Hand->GetComponentLocation() - Player->GetMesh()->GetSocketLocation(Hand->GetAttachSocketName()));
	}
	for (const FCataclysmCharacterLook& Look : {CataclysmWornLookTest::Woman(160), CataclysmWornLookTest::Man(195)})
	{
		State->SetLook(Look);
		const FString At = FString::Printf(TEXT(" at %d cm"), Look.HeightCm);
		TestTrue(TEXT("it stands where it stood") + At, Player->GetActorLocation().Equals(Stands, 0.0));
		TestTrue(TEXT("the actor is not scaled") + At, Player->GetActorScale3D().Equals(Size, 0.0));
		// ONCE AS `Dress` LEFT THE HANDS, AND ONCE AFTER THE WEAPONS ARE DRAWN ANEW, as a change of gear draws them.
		for (const bool bDrawnAnew : {false, true})
		{
			if (bDrawnAnew)
			{
				Player->RefreshWeaponMeshes();
			}
			for (int32 Index = 0; Index < Hands.Num(); ++Index)
			{
				const FString Which = At + (bDrawnAnew ? TEXT(", drawn anew") : TEXT(", as dressed")) + FString::Printf(TEXT(", hand %d"), Index);
				TestTrue(TEXT("what the hand holds is as large as it was") + Which,
						 Hands[Index]->GetComponentScale().Equals(Held[Index].GetScale3D(), 1.0e-3));
				TestTrue(TEXT("and as far from the hand") + Which,
						 (Hands[Index]->GetComponentLocation() - Player->GetMesh()->GetSocketLocation(Hands[Index]->GetAttachSocketName()))
							 .Equals(FromTheHand[Index], 1.0e-2));
			}
		}
	}
	return true;
}

// --------------------------------------------------------------------------
// The walk
// --------------------------------------------------------------------------

CATACLYSM_WORN_LOOK_TEST(FCataclysmWornLookStepTest, "Cataclysm.WornLook.ATallFiguresLegsStepMoreSlowlyAndOnlyWhileItWalks")
{
	UWorld* World = CataclysmWornLookTest::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmPlayerCharacter* Player = CataclysmWornLookTest::SpawnPossessedPlayer(World);
	ACataclysmPlayerState* State = Player ? Player->GetPlayerState<ACataclysmPlayerState>() : nullptr;
	if (!TestNotNull(TEXT("set-up: a possessed player with a state"), State))
	{
		return false;
	}
	USkeletalMeshComponent* Body = Player->GetMesh();
	UCharacterMovementComponent* Movement = Player->GetCharacterMovement();

	State->SetLook(CataclysmWornLookTest::Man(195));
	TestTrue(TEXT("a figure of its own size goes on ticking, for its legs are asked in every tick"), Player->IsActorTickEnabled());
	Player->StepAtTheFiguresSize();
	TestEqual(TEXT("standing, the body plays at its own pace"), Body->GlobalAnimRateScale, 1.0f);

	Movement->Velocity = FVector(300.0, 0.0, 0.0);
	Player->StepAtTheFiguresSize();
	TestEqual(TEXT("**WALKING, THE TALLEST MAN'S BODY PLAYS AT 180.5 / 195 OF ITS PACE**"), Body->GlobalAnimRateScale, 180.5f / 195.0f, 1.0e-5f);

	State->SetLook(CataclysmWornLookTest::Woman(160));
	Player->StepAtTheFiguresSize();
	TestEqual(TEXT("**AND THE SHORTEST WOMAN'S AT 180.5 / 160**"), Body->GlobalAnimRateScale, 180.5f / 160.0f, 1.0e-5f);

	// A SWING ON THE MOVE TAKES ITS TIME WHATEVER THE HEIGHT: the number would slow or hasten its clip too.
	Player->PlayAttackAnimation();
	const UAnimInstance* Graph = Body->GetAnimInstance();
	if (Graph && Graph->IsAnyMontagePlaying())
	{
		Player->StepAtTheFiguresSize();
		TestEqual(TEXT("**DURING A SWING ON THE MOVE THE BODY PLAYS AT ITS OWN PACE**"), Body->GlobalAnimRateScale, 1.0f);
	}
	else
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("no swing's clip plays here (the Mannequin's art or its graph is absent), so the pace during a swing on the move was not asked."));
	}

	Movement->Velocity = FVector::ZeroVector;
	Player->StepAtTheFiguresSize();
	TestEqual(TEXT("standing again, at its own pace"), Body->GlobalAnimRateScale, 1.0f);

	// AND SOMEBODY ELSE'S NUMBER IS NOT WRITTEN OVER WHILE IT STANDS.
	Body->GlobalAnimRateScale = 0.5f;
	Player->StepAtTheFiguresSize();
	TestEqual(TEXT("a pace somebody else set while it stands is left"), Body->GlobalAnimRateScale, 0.5f);
	return true;
}

// --------------------------------------------------------------------------
// A death, coming back, and what hangs in the hands
// --------------------------------------------------------------------------

CATACLYSM_WORN_LOOK_TEST(FCataclysmWornLookAfterADeathTest, "Cataclysm.WornLook.AWomanStandsAsAWomanAfterADeathAndHerHandsHoldWhatHangsInThem")
{
	UWorld* World = CataclysmWornLookTest::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmPlayerCharacter* Player = CataclysmWornLookTest::SpawnPossessedPlayer(World);
	ACataclysmPlayerState* State = Player ? Player->GetPlayerState<ACataclysmPlayerState>() : nullptr;
	if (!TestNotNull(TEXT("set-up: a possessed player with a state"), State))
	{
		return false;
	}
	USkeletalMeshComponent* Body = Player->GetMesh();
	State->SetLook(CataclysmWornLookTest::Woman(170));
	const auto HandsOf = [Body]() { return Cast<UCataclysmPlayerHandsAnimInstance>(Body->GetPostProcessInstance()); };
	const UCataclysmPlayerHandsAnimInstance* const First = HandsOf();
	if (!CataclysmPlayerFigure::HasOwnBodies())
	{
		TestNull(TEXT("the grey figure has no hands of this kind"), First);
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the files of /Game/PlayerBodies are not on this machine: her stance after a death and what her hands hold were not checked"));
		return true;
	}
	if (!TestNotNull(TEXT("set-up: a body of our own has the hands' Blueprint after its movement"), First))
	{
		return false;
	}
	UStaticMeshComponent* InHand[2] = {nullptr, nullptr};
	TInlineComponentArray<UStaticMeshComponent*> Things(Player);
	for (UStaticMeshComponent* const Thing : Things)
	{
		if (Thing && Thing->GetAttachParent() == Body && Thing->GetAttachSocketName() == UCataclysmWeaponMeshes::RightHandSocket)
		{
			InHand[0] = Thing;
		}
		else if (Thing && Thing->GetAttachParent() == Body && Thing->GetAttachSocketName() == UCataclysmWeaponMeshes::LeftHandSocket)
		{
			InHand[1] = Thing;
		}
	}
	UStaticMesh* const Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (!TestNotNull(TEXT("set-up: the player's right hand has its weapon's component"), InHand[0]) || !TestNotNull(TEXT("set-up: and its left"), InHand[1])
		|| !TestNotNull(TEXT("set-up: something to hold"), Cube))
	{
		return false;
	}
	const auto IsHers = [](const UCataclysmPlayerHandsAnimInstance& Hands)
	{ return !Hands.ShoulderLeft.IsNearlyZero(0.1) && !Hands.ShoulderRight.IsNearlyZero(0.1) && !Hands.LegLeft.IsNearlyZero(0.1); };

	// NOBODY TELLS THESE HANDS ANYTHING: they read what hangs in them.
	InHand[0]->SetStaticMesh(nullptr);
	InHand[1]->SetStaticMesh(nullptr);
	Body->TickAnimation(1.0f, false);
	TestTrue(TEXT("CONTROL: she stands as a woman, her shoulders lowered and her feet nearer"), IsHers(*First));
	TestEqual(TEXT("CONTROL: an empty right hand is open"), First->GripRight, 0.0f);
	InHand[0]->SetStaticMesh(Cube);
	Body->TickAnimation(1.0f, false);
	TestEqual(TEXT("**A RIGHT HAND IN WHICH A WEAPON HANGS IS CLOSED, AND NOBODY TOLD IT**"), First->GripRight, 1.0f);
	TestEqual(TEXT("the left, in which nothing hangs, is open"), First->GripLeft, 0.0f);
	FCataclysmEmptyHand::LetGoByTheMovement(*InHand[0], true);
	Body->TickAnimation(1.0f, false);
	TestEqual(TEXT("**A HAND THAT HAS THROWN ITS WEAPON IS OPEN WHILE IT IS EMPTY**"), First->GripRight, 0.0f);
	FCataclysmEmptyHand::LetGoByTheMovement(*InHand[0], false);
	Body->TickAnimation(1.0f, false);
	TestEqual(TEXT("and closes round it again"), First->GripRight, 1.0f);
	InHand[1]->SetStaticMesh(Cube);
	Body->TickAnimation(1.0f, false);
	TestEqual(TEXT("a second weapon closes the left hand"), First->GripLeft, 1.0f);
	InHand[1]->SetStaticMesh(nullptr);

	// A DEATH PLAYS ITS CLIP IN SINGLE-NODE MODE (`PlayDeathAnimation`), and the engine makes the post-process instance anew for it.
	Body->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	const UCataclysmPlayerHandsAnimInstance* const InDeath = HandsOf();
	if (TestNotNull(TEXT("the dead body has its hands' Blueprint"), InDeath))
	{
		TestTrue(TEXT("CONTROL: it is a new instance, which was told nothing"), InDeath != First);
		Body->TickAnimation(1.0f, false);
		TestTrue(TEXT("**DEAD, SHE IS STILL SHAPED AS A WOMAN STANDS**"), IsHers(*InDeath));
		TestEqual(TEXT("**AND STILL HOLDS HER WEAPON**"), InDeath->GripRight, 1.0f);
	}
	// COMING BACK PUTS THE BLUEPRINT ON AGAIN (`Revive`), and the engine makes one more.
	Body->SetAnimationMode(EAnimationMode::AnimationBlueprint);
	const UCataclysmPlayerHandsAnimInstance* const Back = HandsOf();
	if (TestNotNull(TEXT("the body that came back has its hands' Blueprint"), Back))
	{
		TestTrue(TEXT("CONTROL: and that is a new instance again"), Back != InDeath);
		Body->TickAnimation(1.0f, false);
		TestTrue(TEXT("**BACK FROM THE DEAD, SHE STANDS AS A WOMAN**"), IsHers(*Back));
		TestEqual(TEXT("**AND HOLDS HER WEAPON**"), Back->GripRight, 1.0f);
	}

	// A MAN OF MIDDLE WEIGHT STANDS AS THE CLIPS HAVE HIM, before a death and after it: the look is asked, not remembered.
	State->SetLook(CataclysmWornLookTest::Man(180));
	Body->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	Body->SetAnimationMode(EAnimationMode::AnimationBlueprint);
	if (const UCataclysmPlayerHandsAnimInstance* const His = HandsOf(); TestNotNull(TEXT("the man's body has hands of its own too"), His))
	{
		Body->TickAnimation(1.0f, false);
		TestTrue(TEXT("a man who came back stands as a man"), His->ShoulderLeft.IsNearlyZero(0.01) && His->LegLeft.IsNearlyZero(0.01));
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
