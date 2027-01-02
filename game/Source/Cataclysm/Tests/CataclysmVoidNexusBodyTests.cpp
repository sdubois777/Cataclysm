// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmBodyLayers.h"
#include "AbilitySystem/CataclysmEnemyVisuals.h"
#include "AbilitySystem/CataclysmModelLook.h"
#include "Animation/AnimSequence.h"
#include "Cataclysm.h"
#include "Character/CataclysmArtLookup.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmVoidNexusCharacter.h"
#include "Character/CataclysmVoidNexusLooks.h"
#include "Character/CataclysmVoidNexusMoves.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Dungeon/CataclysmNexusSeal.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/Material.h"
#include "Misc/PackageName.h"
#include "Rendering/SkeletalMeshLODRenderData.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmVoidNexusFixture.h"

/**
 * THE VOID NEXUS'S OWN BODY: what its files hold, which `tools/models/void_nexus_import.py` made; that it wears it wherever they are, with
 * every number of its fight as it was; and that its looks are drawn where the fight says so.
 *
 * WITHOUT THE FILES each test checks what needs none and says what it left out: in a worktree the Nexus wears its placeholder, and in the main
 * folder the bought golem until the body is brought in.
 */
namespace CataclysmVoidNexusBodyTest
{
	using FMoves = FCataclysmVoidNexusMoves;
	using FLooks = FCataclysmVoidNexusLooks;
	using FFight = FCataclysmVoidNexusFight;
	using FNexus = ACataclysmVoidNexusCharacter;

	/** The order's limits: its three levels, and its bones with the root among them. */
	constexpr int32 MostTriangles[] = {60000, 25000, 10000};
	constexpr int32 MostBones = 160;
	/** Its two picture sets: the skin, and what the player looks at the whole fight. */
	const TCHAR* const Slots[] = {TEXT("nexus_skin"), TEXT("nexus_mouth")};

	bool IsHere(const FString& File)
	{
		return FPackageName::DoesPackageExist(FPackageName::ObjectPathToPackageName(File));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidNexusBodyFilesTest, "Cataclysm.VoidNexusBody.ItsFilesHoldWhatTheFightReachesFor",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmVoidNexusBodyFilesTest::RunTest(const FString&)
{
	using namespace CataclysmVoidNexusBodyTest;

	// THE TABLE NEEDS NO FILE: every attack's movement has its blow where the fight's warning ends, so it is played at its own speed.
	TestEqual(TEXT("**Smash's blow is its warning**"), FMoves::Smash.BlowSeconds, FFight::SmashWarningSeconds);
	TestEqual(TEXT("**every third Smash's is the longer one**"), FMoves::SmashRound.BlowSeconds, FFight::RoundSmashWarningSeconds);
	TestEqual(TEXT("**the Black Shot's**"), FMoves::Shot.BlowSeconds, FFight::ShotWarningSeconds);
	TestEqual(TEXT("**Erase's**"), FMoves::Erase.BlowSeconds, FFight::EraseWarningSeconds);
	TestEqual(TEXT("**Devour's five seconds before**"), FMoves::DevourIn.Seconds, FFight::DevourWarningSeconds);
	TestEqual(TEXT("**its drag, whose end is the hit**"), FMoves::DevourPull.BlowSeconds, FFight::DevourDragSeconds);
	TestEqual(TEXT("**its rest**"), FMoves::Spent.Seconds, FFight::DevourRestSeconds);
	TestEqual(TEXT("**its roar**"), FMoves::Roar.Seconds, FFight::RoarSeconds);
	TSet<FString> Named;
	for (const FMoves::FMove* Move : FMoves::All())
	{
		Named.Add(Move->Name);
		TestTrue(FString::Printf(TEXT("%s: its blow is inside it"), Move->Name), Move->BlowSeconds <= Move->Seconds && Move->Seconds > 0.0f);
	}
	TestEqual(TEXT("**seventeen movements, each named once**"), Named.Num(), 17);

	TArray<FString> Missing;
	if (!IsHere(FMoves::BodyPath))
	{
		Missing.Add(TEXT("SK_VoidNexus"));
	}
	for (const FMoves::FMove* Move : FMoves::All())
	{
		if (!IsHere(FMoves::ClipPath(*Move)))
		{
			Missing.Add(Move->Name);
		}
	}
	if (!Missing.IsEmpty())
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, FString::Printf(TEXT("%d of the %d files of the Void Nexus's own body are not here: %s"), Missing.Num(),
																   FMoves::All().Num() + 1, *FString::Join(Missing, TEXT(", "))));
	}
	const USkeletalMesh* const Body =
		Missing.Contains(TEXT("SK_VoidNexus")) ? nullptr : Cast<USkeletalMesh>(CataclysmArtLookup::TryLoad(FMoves::BodyPath));
	if (!Body)
	{
		TestTrue(TEXT("**the body loads when its file is here**"), Missing.Contains(TEXT("SK_VoidNexus")));
		return true;
	}

	// ITS LEVELS, each inside the order's limit.
	const FSkeletalMeshRenderData* const Drawn = Body->GetResourceForRendering();
	if (TestNotNull(TEXT("the body can be drawn"), Drawn)
		&& TestEqual(TEXT("**it has three levels**"), Drawn->LODRenderData.Num(), static_cast<int32>(UE_ARRAY_COUNT(MostTriangles))))
	{
		for (int32 Level = 0; Level < UE_ARRAY_COUNT(MostTriangles); ++Level)
		{
			const int32 Triangles = static_cast<int32>(Drawn->LODRenderData[Level].GetTotalFaces());
			TestTrue(FString::Printf(TEXT("**level %d has at most %d triangles: %d**"), Level, MostTriangles[Level], Triangles),
					 Triangles <= MostTriangles[Level]);
		}
	}

	// ITS BONES, by the names its looks hang on.
	const FReferenceSkeleton& Skeleton = Body->GetRefSkeleton();
	TestTrue(FString::Printf(TEXT("**at most %d bones: %d**"), MostBones, Skeleton.GetNum()), Skeleton.GetNum() <= MostBones);
	TArray<const TCHAR*> Bones = {FMoves::LipBone, FMoves::LipBoneOpposite, FMoves::BackBone, FMoves::LeftHandBone, FMoves::RightHandBone,
								  FMoves::GreatEyeBone};
	Bones.Append(FMoves::NewEyeBones, UE_ARRAY_COUNT(FMoves::NewEyeBones));
	for (const TCHAR* Bone : Bones)
	{
		TestTrue(FString::Printf(TEXT("**it has the bone %s**"), Bone), Skeleton.FindBoneIndex(Bone) != INDEX_NONE);
	}

	// ITS TWO PICTURE SETS, each a material slot by name.
	for (const TCHAR* Slot : Slots)
	{
		TestTrue(FString::Printf(TEXT("**it has the material slot %s**"), Slot), Body->GetMaterials().ContainsByPredicate([Slot](const FSkeletalMaterial& One)
		{
			return One.MaterialSlotName == Slot && One.MaterialInterface != nullptr;
		}));
	}

	// EVERY MOVEMENT THAT IS HERE IS AS LONG AS THE TABLE SAYS, or its blow would land beside the fight's.
	for (const FMoves::FMove* Move : FMoves::All())
	{
		if (const UAnimSequence* const Clip = Missing.Contains(Move->Name) ? nullptr : LoadObject<UAnimSequence>(nullptr, *FMoves::ClipPath(*Move)))
		{
			TestEqual(FString::Printf(TEXT("**%s is as long as its table says**"), Move->Name), Clip->GetPlayLength(), Move->Seconds, 0.05f);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidNexusBodyWornTest, "Cataclysm.VoidNexusBody.ItWearsItWithEveryNumberOfItsFightAsItWas",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmVoidNexusBodyWornTest::RunTest(const FString&)
{
	using namespace CataclysmVoidNexusBodyTest;
	using namespace CataclysmVoidNexusTest;

	FNexusFight Fight(*this);
	FNexus* const Boss = StandTheNexus(*this, Fight, /*bWithItsBrain=*/false);
	if (!Boss)
	{
		return false;
	}

	// WHATEVER IT WEARS: its looks stand under its own name, and every third Smash has the other movement.
	TestEqual(TEXT("**its effects stand under a name of its own**"), Boss->EffectsRow(), FName(FLooks::Owner));
	TestEqual(TEXT("**and the Black Shot's ball and burst under the attack's name**"), Boss->EnemyAbilities()[FNexus::BlackShotAbility].Name,
			  FName(FLooks::BlackShot));
	for (int32 Landed = 0; Landed < 6; ++Landed)
	{
		Boss->SmashesLanded = Landed;
		const bool bRound = FFight::IsRoundSmash(Landed);
		TestTrue(FString::Printf(TEXT("**after %d Smashes the next plays %s**"), Landed, bRound ? TEXT("Smash_Round") : TEXT("Smash")),
				 &Boss->OwnMoveOf(FNexus::SmashAbility) == (bRound ? &FMoves::SmashRound : &FMoves::Smash));
	}
	Boss->SmashesLanded = 0;
	TestTrue(TEXT("Erase plays Erase"), &Boss->OwnMoveOf(FNexus::EraseAbility) == &FMoves::Erase);
	TestTrue(TEXT("the Black Shot plays Shot"), &Boss->OwnMoveOf(FNexus::BlackShotAbility) == &FMoves::Shot);

	// ITS CAPSULE IS THE FIGHT'S, whichever body it wears: what is hit and what it reaches does not change.
	TestEqual(TEXT("**it is 7.17 m tall**"), 2.0f * Boss->GetCapsuleComponent()->GetScaledCapsuleHalfHeight(), 716.6f, 0.2f);
	TestEqual(TEXT("**and 1.74 m from its middle to its side**"), Boss->GetCapsuleComponent()->GetScaledCapsuleRadius(), 174.2f, 0.2f);

	if (!IsHere(FMoves::BodyPath))
	{
		TestFalse(TEXT("**without the body's file it does not say it wears it**"), Boss->WearsItsOwnBody());
		TestNull(TEXT("**and has none of its movements**"), Boss->OwnClip(FMoves::Smash));
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the Void Nexus's own body is not here, so that it wears it, how large and which way "
														  "round, is not checked"));
		return true;
	}
	const USkeletalMeshComponent* const Mesh = Boss->GetMesh();
	TestTrue(TEXT("**it wears its own body**"), Boss->WearsItsOwnBody());
	TestEqual(TEXT("**that body**"), Mesh->GetSkeletalMeshAsset() ? Mesh->GetSkeletalMeshAsset()->GetPathName() : FString(), FString(FMoves::BodyPath));
	// MADE 7.2 M HIGH, and the boss's rung grows a body 2.48832 times: in the world it is as high as it was made.
	TestEqual(TEXT("**in the world it is as large as it was made**"), static_cast<float>(Mesh->GetComponentScale().X), 1.0f, 0.001f);
	TestEqual(TEXT("**its lowest point at the capsule's foot**"), static_cast<float>(Mesh->GetRelativeLocation().Z), -FNexus::NexusCapsuleHalfHeight, 0.01f);
	TestEqual(TEXT("**its mouth along the capsule's forward**"), static_cast<float>(Mesh->GetRelativeRotation().Yaw), -90.0f, 0.01f);
	TestEqual(TEXT("**its roar is played from its beginning**"), Boss->PhaseChangeClipBeginsAtSeconds(), 0.0f);
	for (const FMoves::FMove* Move : FMoves::All())
	{
		if (IsHere(FMoves::ClipPath(*Move)))
		{
			TestNotNull(FString::Printf(TEXT("**it has loaded %s**"), Move->Name), Boss->OwnClip(*Move));
		}
	}
	TestTrue(TEXT("**standing it breathes**"), Boss->IdleAnimation == Boss->OwnClip(FMoves::Idle));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidNexusLooksTest, "Cataclysm.VoidNexusBody.ItsLooksAreDrawnWhereTheFightSaysSo",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmVoidNexusLooksTest::RunTest(const FString&)
{
	using namespace CataclysmVoidNexusBodyTest;
	using namespace CataclysmVoidNexusTest;

	// ITS ROWS: one effect for each line of its looks that has one, and the shot's two under the attack's name.
	const TArray<FString> Effects = FCataclysmEnemyVisuals::FilesOf(FLooks::Owner);
	TestEqual(TEXT("**ten effects stand under its name**"), Effects.Num(), 10);
	for (const FString& One : Effects)
	{
		TestTrue(FString::Printf(TEXT("%s is one of its own"), *One), One.Contains(TEXT("/NS_VoidNexus_")));
	}

	// DEVOUR'S TEETH: over the whole floor, but never on a lit seal. Two seals as far from the middle as the room's are.
	const FVector Middle(100.0, -50.0, 0.0);
	const TArray<FVector> Seals = {Middle + FVector(1450.0, 0.0, 0.0), Middle + FRotator(0.0, 144.0, 0.0).Vector() * 1450.0};
	const TArray<FLooks::FTeeth> Bare = FLooks::TeethOver(Middle, FFight::RoomReachCm, TConstArrayView<FVector>());
	const TArray<FLooks::FTeeth> Teeth = FLooks::TeethOver(Middle, FFight::RoomReachCm, Seals);
	TestEqual(TEXT("**with no seal lit twenty-four mouths cover the floor**"), Bare.Num(), 24);
	TestTrue(FString::Printf(TEXT("**two lit seals leave some of them out: %d are left**"), Teeth.Num()), Teeth.Num() < Bare.Num() && Teeth.Num() >= 16);
	float Narrowest = TNumericLimits<float>::Max(), Widest = 0.0f;
	for (const FLooks::FTeeth& One : Teeth)
	{
		Narrowest = FMath::Min(Narrowest, One.WideCm);
		Widest = FMath::Max(Widest, One.WideCm);
		TestTrue(TEXT("**every mouth lies inside the room**"), FVector::Dist2D(One.At, Middle) + One.WideCm * 0.5f <= FFight::RoomReachCm + 1.0f);
		for (const FVector& Seal : Seals)
		{
			TestTrue(TEXT("**and none reaches onto a lit seal**"),
					 FVector::Dist2D(One.At, Seal) >= ACataclysmNexusSeal::RadiusCm + One.WideCm * 0.5f);
		}
	}
	TestTrue(FString::Printf(TEXT("**they are not one size: %.0f to %.0f cm**"), Narrowest, Widest), Widest - Narrowest > 60.0f);

	// IN ITS ROOM: what a phase grows is asked for once, and the threads of its pull are let go on a lit seal.
	FNexusFight Fight(*this);
	FNexus* const Boss = StandTheNexus(*this, Fight, /*bWithItsBrain=*/false);
	if (!Boss)
	{
		return false;
	}
	PassUntil(Fight, Boss, 0.5f);
	TestEqual(TEXT("**it begins in its first phase and has grown nothing**"), Boss->LooksHeld().PhaseShown, 1);
	TestEqual(TEXT("nothing grown"), Boss->LooksHeld().Grown.Num(), 0);
	const bool bThreads = Boss->LooksHeld().Threads.IsValid();
	if (!bThreads)
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the Void's forms are not here, so the threads of its pull and what it grows are not seen"));
	}
	TArray<ACataclysmNexusSeal*> Lit = Boss->LitSeals();
	if (TestTrue(TEXT("set-up: its room has lit seals"), !Lit.IsEmpty()))
	{
		Fight.Player->SetActorLocation(FNexusFight::Standing(*Fight.Player, Lit[0]->GetActorLocation()));
		Fight.Pass(Boss, 0.05f, [] {});
		TestFalse(TEXT("**on a lit seal no thread holds the player**"), Boss->LooksHeld().Threads.IsValid());
	}

	WoundTo(Boss, 0.59f);
	Fight.Pass(Boss, 0.05f, [] {});
	TestEqual(TEXT("**at 60% it has shown its second phase**"), Boss->LooksHeld().PhaseShown, 2);
	if (Boss->WearsItsOwnBody() && bThreads)
	{
		TestEqual(TEXT("**and new eyes have opened on eight parts of it**"), Boss->LooksHeld().Grown.Num(),
				  static_cast<int32>(UE_ARRAY_COUNT(FMoves::NewEyeBones)));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidNexusRoarsSkinTest, "Cataclysm.VoidNexusBody.ARimeBegunInItsRoarDoesNotLeaveItsBlackSkinOnIt",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmVoidNexusRoarsSkinTest::RunTest(const FString&)
{
	using namespace CataclysmVoidNexusBodyTest;
	using namespace CataclysmVoidNexusTest;
	FNexusFight Fight(*this);
	FNexus* const Boss = StandTheNexus(*this, Fight, /*bWithItsBrain=*/false);
	UMaterialInterface* const Rime = UMaterial::GetDefaultMaterial(MD_Surface);
	if (!Boss || !TestNotNull(TEXT("set-up: a material for the rime"), Rime))
	{
		return false;
	}
	if (!Boss->WearsItsOwnBody() || !LoadObject<UMaterialInterface>(nullptr, FNexus::GhostMaterialPath))
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the Void Nexus's own body is not here, and only that one is covered while it roars: that a "
														  "rime begun in its roar leaves no black skin on it is not checked"));
		return true;
	}
	USkeletalMeshComponent* const Mesh = Boss->GetMesh();
	PassUntil(Fight, Boss, 0.5f);
	TestNull(TEXT("set-up: nothing lies on its own body before it roars"), Mesh->GetOverlayMaterial());

	WoundTo(Boss, 0.59f);
	Fight.Pass(Boss, 0.5f);
	TestTrue(TEXT("set-up: it roars"), Boss->IsChangingPhase());
	TestTrue(TEXT("**while it roars its black skin lies on it, as one of its body's layers**"), UCataclysmBodyLayers::Has(*Mesh, FNexus::RoarsSkin));
	const UMaterialInterface* const Black = Mesh->GetOverlayMaterial();
	TestNotNull(TEXT("**and is what is seen**"), Black);

	// A SKILL'S FIRST LAYER, PUT ON IN THE MIDDLE OF THE ROAR and taken off after it, as a rime that outlasts the roar is.
	const FName Why(TEXT("TestRime"));
	UCataclysmBodyLayers::PutOn(*Mesh, *Rime, Why);
	TestTrue(TEXT("**what is put on last is seen over it**"), Mesh->GetOverlayMaterial() && Mesh->GetOverlayMaterial() != Black);
	Fight.Pass(Boss, FFight::RoarSeconds);
	TestFalse(TEXT("set-up: the roar is over"), Boss->IsChangingPhase());
	TestFalse(TEXT("**the roar over, its black skin is off**"), UCataclysmBodyLayers::Has(*Mesh, FNexus::RoarsSkin));
	TestTrue(TEXT("**and the rime still lies on it**"), UCataclysmBodyLayers::Has(*Mesh, Why) && Mesh->GetOverlayMaterial());
	UCataclysmBodyLayers::TakeOff(*Mesh, Why);
	TestNull(TEXT("**THE RIME ENDED, NOTHING LIES ON IT: the rime did not take the roar's skin for what the body wears itself**"),
			 Mesh->GetOverlayMaterial());

	// AND THE OTHER WAY ROUND: a rime that lay there before the roar is seen again when the roar ends.
	UCataclysmBodyLayers::PutOn(*Mesh, *Rime, Why);
	const UMaterialInterface* const Rimed = Mesh->GetOverlayMaterial();
	WoundTo(Boss, 0.24f);
	Fight.Pass(Boss, 0.5f);
	TestTrue(TEXT("set-up: it roars again at 25%"), Boss->IsChangingPhase());
	TestTrue(TEXT("**the roar's skin is seen over a rime that lay there**"), Mesh->GetOverlayMaterial() && Mesh->GetOverlayMaterial() != Rimed);
	Fight.Pass(Boss, FFight::RoarSeconds);
	TestTrue(TEXT("**and the rime again when the roar is over**"), Mesh->GetOverlayMaterial() == Rimed);
	UCataclysmBodyLayers::TakeOff(*Mesh, Why);
	TestNull(TEXT("**and nothing after the rime**"), Mesh->GetOverlayMaterial());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidNexusWakesTest, "Cataclysm.VoidNexusBody.ItDoesNotWakeOverAnAttackItAlreadyWindsUp",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmVoidNexusWakesTest::RunTest(const FString&)
{
	using namespace CataclysmVoidNexusBodyTest;
	using namespace CataclysmVoidNexusTest;
	FNexusFight Fight(*this);
	FNexus* const Boss = StandTheNexus(*this, Fight, /*bWithItsBrain=*/true);
	ACataclysmEnemyController* const Brain = Boss ? Cast<ACataclysmEnemyController>(Boss->GetController()) : nullptr;
	if (!TestNotNull(TEXT("set-up: the Nexus with its brain"), Brain))
	{
		return false;
	}
	const UAnimSequence* const Wake = Boss->OwnClip(FMoves::Wake);
	if (!Wake)
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the Void Nexus's own body is not here, and the golem has no waking: that it does not wake over "
														  "an attack it winds up is not checked"));
		return true;
	}
	Boss->bWaitsForThePlayersFirstAction = false;
	TestTrue(TEXT("set-up: its fight has not begun"), Boss->FightBeganAt < 0.0f);

	// ITS BRAIN WINDS A SMASH UP BEFORE THE STEP IN WHICH ITS FIGHT BEGINS, as it can in play: the brain steps first.
	// DUE IN TWO SECONDS: one that is due lands in that very step, and then it winds nothing up.
	Brain->WindingUpAbility = FNexus::SmashAbility;
	Brain->WindUpLandsAt = static_cast<float>(Boss->GetWorld()->GetTimeSeconds()) + 2.0f;
	Boss->Tick(0.05f);
	TestTrue(TEXT("set-up: its fight began in that step"), Boss->FightBeganAt >= 0.0f);
	TestEqual(TEXT("set-up: and it still winds that Smash up"), Brain->WindingUpAbility, static_cast<int32>(FNexus::SmashAbility));
	TestTrue(TEXT("**it does not wake over the attack it winds up**"), Boss->LastPlayedAnimation.Get() != Wake);

	// CONTROL: the same step with nothing wound up, and it wakes.
	Brain->WindingUpAbility = INDEX_NONE;
	Boss->FightBeganAt = -1.0f;
	Boss->Tick(0.05f);
	TestTrue(TEXT("CONTROL: winding nothing up, it wakes as its fight begins"), Boss->LastPlayedAnimation.Get() == Wake);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
