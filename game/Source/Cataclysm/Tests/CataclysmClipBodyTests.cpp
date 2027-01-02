// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmMinionBodies.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "Cataclysm.h"
#include "Character/CataclysmArtLookup.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmVoidNexusCharacter.h"
#include "Character/CataclysmWarlordCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmClipBody.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestWorld.h"
#include "UObject/UObjectIterator.h"

namespace CataclysmClipBodyTest
{
	/**
	 * A body is taken away when the middle of its bones leaves where it was made by more than this, in its own cm: what
	 * a boss's drawn body is held to (`ACataclysmEnemyCharacter::BonesMayBeAwayCm`). THREE QUARTERS OF ITS STANDING
	 * HEIGHT AND NEVER LESS THAN 2 m; TWICE ITS HEIGHT for a clip a body falls dead, rises or is put together with.
	 */
	float MostAwayCm(float StandsHighCm, bool bFallsOrRises)
	{
		return ACataclysmEnemyCharacter::BonesMayBeAwayCm(StandsHighCm, bFallsOrRises);
	}

	/** And it is drawn too small below this, in percent of the size it was made in. */
	constexpr float LeastSizePercent = 50.0f;

	/**
	 * A CLIP THAT MEANS IT: it takes its body away on purpose, or is never played where it does. Each stands here by its
	 * file, with its reason. `PlayedUntilSeconds` and `PlayedFrom` name what of it IS played: from its beginning until
	 * the one (nought or less: nothing of its beginning), and from what the other answers for the clip's length to its
	 * end (none: nothing of its end); those parts are held to the limits like any clip. Below nought and none: all of
	 * it is played and all of it is meant.
	 *
	 * AN ENTRY WHOSE CLIP NO LONGER LEAVES ITS LIMITS FAILS the check, so the list cannot keep what it does not need.
	 */
	struct FMeansIt
	{
		const TCHAR* Path;
		float PlayedUntilSeconds;
		float (*PlayedFrom)(float ClipSeconds);
		const TCHAR* Why;
	};

	TArray<FMeansIt> ClipsThatMeanIt()
	{
		using Warlord_t = ACataclysmWarlordCharacter;
		return {
			{TEXT("/Game/ParagonGreystone/Characters/Heroes/Greystone/Animations/Ability_Ultimate"), Warlord_t::StoneClipHoldAtSeconds,
			 &Warlord_t::StoneClipRisesFromSeconds,
			 TEXT("Greystone's leap into the sky and his landing: the root is 39 m up from 1.6 s to 3.3 s. The Warlord plays "
				  "its first 1.3 s, holds that pose, and plays its last second; the middle is never played "
				  "(ACataclysmWarlordCharacter::StoneClipHoldAtSeconds)")},
			{TEXT("/Game/ParagonMinions/Characters/Minions/Prime_Helix/Animations/Spawn"), 0.0f,
			 [](float) { return ACataclysmVoidNexusCharacter::RoarClipBeginsAtSeconds; },
			 TEXT("The golem's fall out of the air as it is spawned: on its first frame the pelvis is 235 cm over where it "
				  "stands, and it has landed by 0.33 s. The Void Nexus plays it as its roar from there, and what lies before "
				  "is never played (ACataclysmVoidNexusCharacter::RoarClipBeginsAtSeconds)")},
			{TEXT("/Game/Creatures/Angler/Clips/Walk"), -1.0f, nullptr,
			 TEXT("Its long arm with the five threads at its fingers, 55 of its 76 bones, lies before it in the pose it was "
				  "made in and is dragged behind it as it walks. Its root does not move and its trunk stays over its capsule; "
				  "the arm is no part of what is hit (FCataclysmVoidBodies::Angler)")},
		};
	}

	/** Every class of ours made from this one that a world can hold, by name. */
	TArray<UClass*> EveryKindOf(const UClass* Base)
	{
		TArray<UClass*> Kinds;
		for (TObjectIterator<UClass> It; It; ++It)
		{
			if (It->IsChildOf(Base) && It->IsNative() && !It->HasAnyClassFlags(CLASS_Abstract | CLASS_NewerVersionExists))
			{
				Kinds.Add(*It);
			}
		}
		Kinds.Sort([](const UClass& A, const UClass& B) { return A.GetName() < B.GetName(); });
		return Kinds;
	}

	/** What the check says of one clip. */
	struct FLine
	{
		FString Path;
		FString WornBy;
		float Seconds = 0.0f;
		float StandsHighCm = 0.0f;
		float MayBeAwayCm = 0.0f;
		bool bFallsOrRises = false;
		bool bRootHeld = false;
		CataclysmClipBody::FWhole Whole;
		FString Verdict;
	};

	/** The file of a clip named by its whole path, as a package is named. */
	FString FileOf(const TCHAR* ClipPath)
	{
		return ClipPath ? FSoftObjectPath(ClipPath).GetLongPackageName() : FString();
	}
}

/**
 * EVERY CLIP THE GAME HAS LOADED FOR A BODY AN ENEMY OR A MINION WEARS, read at sixty steps: at no time is the middle of its
 * bones further from where the body was made than three quarters of the body's standing height, or 2 m for a body lower
 * than 2.67 m, and at no time are its bones below half their size. A clip that means it stands in `ClipsThatMeanIt` with
 * its reason.
 *
 * A CLIP A BODY FALLS DEAD, RISES OR IS PUT TOGETHER WITH MAY TAKE IT TWICE ITS HEIGHT: it leaves the place it stood at
 * on purpose. WHICH CLIPS THOSE ARE IS ASKED OF THE GAME AND NOT OF THEIR NAMES: the death clips each kind of enemy holds
 * once it is made (`ACataclysmEnemyCharacter::DeathAnimations`), the Mannequin's six, which the player and its copies die
 * with, and the clips a minion's body rises and falls apart with (`FCataclysmMinionBody::Clips`).
 *
 * A ROOT THE CLIP GIVES UP AS ROOT MOTION IS READ HELD, as it is drawn (`CataclysmClipBody::At`).
 *
 * "LOADED FOR ITS BODY" IS HOW A CLIP IS FOUND: every kind of enemy is made in a world that has begun play and every minion
 * with bones is summoned, and each loads its clips as it is made. A clip a creature loads only at its first use is not seen
 * here. A kind whose model is not here is named as a skipped half.
 *
 * THE TABLE IS WRITTEN TO THE LOG, one line a clip under `CLIPBODY|`, the furthest first.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmClipBodyEveryClipTest,
								 "Cataclysm.ClipBody.NoClipOfAnEnemyOrAMinionTakesItsBodyAwayOrDrawsItBelowHalfItsSize",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmClipBodyEveryClipTest::RunTest(const FString&)
{
	using namespace CataclysmClipBodyTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	// WHO WEARS WHICH SKELETON.
	TMap<const USkeleton*, TArray<FString>> WornBy;
	TArray<FString> Bare;
	int32 Made = 0;
	const auto Note = [&WornBy, &Bare, &Made](const FString& Kind, const AActor* Creature)
	{
		if (!Creature)
		{
			Bare.Add(Kind + TEXT(" (not made)"));
			return;
		}
		++Made;
		bool bHasBones = false;
		TInlineComponentArray<USkeletalMeshComponent*> Bodies(Creature);
		for (const USkeletalMeshComponent* const Body : Bodies)
		{
			const USkeletalMesh* const Model = Body ? Body->GetSkeletalMeshAsset() : nullptr;
			if (Model && Model->GetSkeleton())
			{
				WornBy.FindOrAdd(Model->GetSkeleton()).AddUnique(Kind);
				bHasBones = true;
			}
		}
		if (!bHasBones)
		{
			Bare.Add(Kind);
		}
	};
	// THE CLIPS A BODY FALLS DEAD, RISES OR IS PUT TOGETHER WITH, by their files.
	TSet<FString> FallsOrRises;
	for (const TCHAR* const Name : ACataclysmPlayerCharacter::DeathAnimationNames)
	{
		FallsOrRises.Add(FString(ACataclysmPlayerCharacter::DeathAnimationFolder) / Name);
	}
	// THE CLIPS ARE TAKEN AS EACH IS MADE, while what it loaded is surely still held.
	TSet<const UAnimSequence*> Clips;
	const auto TakeTheClips = [&Clips, &WornBy]()
	{
		for (TObjectIterator<UAnimSequence> It; It; ++It)
		{
			if (WornBy.Contains(It->GetSkeleton()) && It->GetPathName().StartsWith(TEXT("/Game/")) && It->GetPlayLength() > 0.0f)
			{
				Clips.Add(*It);
			}
		}
	};

	const TArray<UClass*> Kinds = EveryKindOf(ACataclysmEnemyCharacter::StaticClass());
	for (UClass* const Kind : Kinds)
	{
		ACataclysmEnemyCharacter* const Creature =
			World->SpawnActor<ACataclysmEnemyCharacter>(Kind, FVector::ZeroVector, FRotator::ZeroRotator, Params);
		Note(Kind->GetName(), Creature);
		TakeTheClips();
		if (Creature)
		{
			for (const UAnimSequence* const Death : Creature->DeathAnimations)
			{
				if (Death)
				{
					FallsOrRises.Add(Death->GetPackage()->GetName());
				}
			}
			Creature->Destroy();
		}
	}
	TSet<FString> Types;
	for (const FCataclysmMinionBody* const Each : FCataclysmMinionBodies::All())
	{
		if (Each && Each->Skeletal && Each->TypeName)
		{
			Types.Add(Each->TypeName);
			for (const TCHAR* const Clip : {Each->Clips.Rises, Each->Clips.FallsApart})
			{
				if (Clip)
				{
					FallsOrRises.Add(FileOf(Clip));
				}
			}
		}
	}
	ACataclysmPlayerCharacter* const Player =
		World->SpawnActor<ACataclysmPlayerCharacter>(FVector(0.0f, 3000.0f, 0.0f), FRotator::ZeroRotator, Params);
	for (const FString& Type : Types)
	{
		ACataclysmMinion* const Minion =
			Player ? ACataclysmMinion::Spawn(Player, FVector(500.0f, 0.0f, 0.0f), /*Lifetime=*/30.0f, /*bBurns=*/false, Type) : nullptr;
		// A MINION IS DRESSED A TICK AFTER IT IS MADE.
		CataclysmTestWorld::RunClock(World, 0.05f);
		Note(TEXT("the player's ") + Type, Minion);
		TakeTheClips();
		if (Minion)
		{
			Minion->Destroy();
		}
	}
	TestTrue(TEXT("set-up: more than thirty kinds of enemy and minion were made"), Made > 30);

	// EACH CLIP, AND WHAT IS SAID OF IT.
	const TArray<FMeansIt> MeansIt = ClipsThatMeanIt();
	TArray<bool> Met;
	Met.Init(false, MeansIt.Num());
	TArray<FLine> Lines;
	int32 Wrong = 0;
	for (const UAnimSequence* const Clip : Clips)
	{
		FLine Line;
		Line.Path = Clip->GetPackage()->GetName();
		Line.Seconds = Clip->GetPlayLength();
		if (const TArray<FString>* const Wearers = WornBy.Find(Clip->GetSkeleton()))
		{
			Line.WornBy = FString::Join(*Wearers, TEXT(", "));
		}
		Line.Whole = CataclysmClipBody::Between(*Clip, 0.0f, Line.Seconds);
		Line.StandsHighCm = CataclysmClipBody::StandsHighCm(*Clip);
		Line.bFallsOrRises = FallsOrRises.Contains(Line.Path);
		Line.bRootHeld = CataclysmClipBody::RootIsHeld(*Clip);
		Line.MayBeAwayCm = MostAwayCm(Line.StandsHighCm, Line.bFallsOrRises);
		const bool bLeaves = Line.Whole.FurthestCm > Line.MayBeAwayCm;
		const bool bShrinks = Line.Whole.SmallestPercent < LeastSizePercent;
		const int32 Listed = MeansIt.IndexOfByPredicate([&Line](const FMeansIt& Each) { return Line.Path == Each.Path; });
		if (Listed != INDEX_NONE)
		{
			const FMeansIt& Entry = MeansIt[Listed];
			Met[Listed] = true;
			Line.Verdict = FString::Printf(TEXT("MEANS IT: %s"), Entry.Why);
			TestTrue(FString::Printf(TEXT("**%s stands in the list of clips that mean it, and still leaves its limits** "
										  "(furthest %.0f cm, smallest %.0f %%): one that no longer does must leave the list"),
									 *Line.Path, Line.Whole.FurthestCm, Line.Whole.SmallestPercent),
					 bLeaves || bShrinks);
			// WHAT IS PLAYED OF IT: its beginning, its end, both or neither.
			TArray<TPair<float, float>> Parts;
			if (Entry.PlayedUntilSeconds > 0.0f)
			{
				Parts.Emplace(0.0f, FMath::Min(Entry.PlayedUntilSeconds, Line.Seconds));
			}
			if (Entry.PlayedFrom)
			{
				Parts.Emplace(FMath::Clamp(Entry.PlayedFrom(Line.Seconds), 0.0f, Line.Seconds), Line.Seconds);
			}
			for (const TPair<float, float>& Part : Parts)
			{
				const CataclysmClipBody::FWhole Played = CataclysmClipBody::Between(*Clip, Part.Key, Part.Value);
				const bool bHolds = Played.FurthestCm <= Line.MayBeAwayCm && Played.SmallestPercent >= LeastSizePercent;
				Wrong += bHolds ? 0 : 1;
				TestTrue(FString::Printf(TEXT("**%s: what is played of it, %.3f to %.3f s, keeps the body within its limits** "
											  "(furthest %.0f cm at %.3f s, at most %.0f; smallest %.0f %% at %.3f s)"),
										 *Line.Path, Part.Key, Part.Value, Played.FurthestCm, Played.FurthestAtSeconds, Line.MayBeAwayCm,
										 Played.SmallestPercent, Played.SmallestAtSeconds),
						 bHolds);
			}
		}
		else if (bLeaves || bShrinks)
		{
			++Wrong;
			Line.Verdict = bLeaves && bShrinks ? TEXT("LEAVES AND SHRINKS") : bLeaves ? TEXT("LEAVES") : TEXT("SHRINKS");
			TestTrue(FString::Printf(TEXT("**%s (%s) keeps its body: the middle of its bones is %.0f cm from where it was made "
										  "at %.3f s (at most %.0f for a body that stands %.0f cm high%s), and its bones are at "
										  "%.0f %% of their size at %.3f s (at least %.0f)**. Its root goes %.0f cm in the clip "
										  "and is %s. A clip that means it belongs in `ClipsThatMeanIt` with its reason"),
									 *Line.Path, *Line.WornBy, Line.Whole.FurthestCm, Line.Whole.FurthestAtSeconds, Line.MayBeAwayCm,
									 Line.StandsHighCm, Line.bFallsOrRises ? TEXT(" and falls or rises with it") : TEXT(""),
									 Line.Whole.SmallestPercent, Line.Whole.SmallestAtSeconds, LeastSizePercent, Line.Whole.RootGoesCm,
									 Line.bRootHeld ? TEXT("held still as it is played") : TEXT("drawn where the clip has it")),
					 false);
		}
		else
		{
			Line.Verdict = TEXT("ok");
		}
		Lines.Add(MoveTemp(Line));
	}

	// THE TABLE, the furthest first.
	Lines.Sort([](const FLine& A, const FLine& B)
			   { return A.Whole.FurthestCm != B.Whole.FurthestCm ? A.Whole.FurthestCm > B.Whole.FurthestCm : A.Path < B.Path; });
	UE_LOG(LogCataclysm, Display,
		   TEXT("CLIPBODY| %d clips of %d skeletons, worn by %d kinds; %d outside their limits; %d of them fall or rise; limits %.2f "
				"of the standing height and at least %.0f cm, %.2f for a fall or a rise, and %.0f %%"),
		   Lines.Num(), WornBy.Num(), Made - Bare.Num(), Wrong,
		   Lines.FilterByPredicate([](const FLine& Each) { return Each.bFallsOrRises; }).Num(),
		   ACataclysmEnemyCharacter::BodyBonesAwayHeights, ACataclysmEnemyCharacter::BossBodyBonesAwayCm,
		   ACataclysmEnemyCharacter::FallenBodyBonesAwayHeights, LeastSizePercent);
	UE_LOG(LogCataclysm, Display, TEXT("CLIPBODY| furthest cm | at s | may be cm | stands cm | kind | root goes cm | root | smallest %% | "
									   "at s | length s | verdict | clip | worn by"));
	for (const FLine& Line : Lines)
	{
		UE_LOG(LogCataclysm, Display, TEXT("CLIPBODY| %6.0f | %6.3f | %6.0f | %6.0f | %s | %6.0f | %s | %4.0f | %6.3f | %6.3f | %s | %s | %s"),
			   Line.Whole.FurthestCm, Line.Whole.FurthestAtSeconds, Line.MayBeAwayCm, Line.StandsHighCm,
			   Line.bFallsOrRises ? TEXT("falls or rises") : TEXT("stands"), Line.Whole.RootGoesCm,
			   Line.bRootHeld ? TEXT("held") : TEXT("as it is"), Line.Whole.SmallestPercent, Line.Whole.SmallestAtSeconds, Line.Seconds,
			   *Line.Verdict, *Line.Path, *Line.WornBy);
	}

	// A LISTED CLIP THAT WAS NOT MET: its pack is not here, or nothing loads it any longer.
	TArray<FString> NotMet;
	for (int32 Index = 0; Index < MeansIt.Num(); ++Index)
	{
		if (!Met[Index])
		{
			NotMet.Add(MeansIt[Index].Path);
		}
	}
	if (!Bare.IsEmpty() || !NotMet.IsEmpty() || Lines.IsEmpty())
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, FString::Printf(
			TEXT("%d clips were read. Without a model with bones here, so their clips were not read: %s. Listed as meaning it and "
				 "not met: %s"),
			Lines.Num(), Bare.IsEmpty() ? TEXT("none") : *FString::Join(Bare, TEXT(", ")),
			NotMet.IsEmpty() ? TEXT("none") : *FString::Join(NotMet, TEXT(", "))));
	}
	return true;
}

/**
 * EVERY PLACE OF A BODY WE MADE WEARS A MATERIAL OF THAT BODY. On 2026-12-30 the Pallbearer and his coffin stood grey in the
 * game: his model came in with two places and the script that brings it in had filled copies of them. The engine draws its
 * grey material there and says nothing.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmOwnBodiesMaterialsTest, "Cataclysm.ClipBody.EveryPlaceOfABodyWeMadeWearsAMaterialOfItsOwn",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmOwnBodiesMaterialsTest::RunTest(const FString&)
{
	struct FBody
	{
		const TCHAR* Name;
		int32 Places;
		/** The folder of the creature it belongs to, for what is part of one. */
		const TCHAR* Of = nullptr;
	};
	TArray<FString> NotHere;
	for (const FBody& One : {FBody{TEXT("Pallbearer"), 2}, FBody{TEXT("Nailer"), 1}, FBody{TEXT("Gorge"), 1}, FBody{TEXT("Splinterer"), 1},
							 FBody{TEXT("SplintererTear"), 1}, FBody{TEXT("Unburied"), 2}, FBody{TEXT("Heap/SK_UnburiedHeap.SK_UnburiedHeap"), 1, TEXT("Unburied")},
							 FBody{TEXT("WalkingGrave"), 2}, FBody{TEXT("Coffin0/SK_WalkingGrave_Coffin0.SK_WalkingGrave_Coffin0"), 1, TEXT("WalkingGrave")},
							 FBody{TEXT("Coffin1/SK_WalkingGrave_Coffin1.SK_WalkingGrave_Coffin1"), 1, TEXT("WalkingGrave")},
							 FBody{TEXT("Coffin2/SK_WalkingGrave_Coffin2.SK_WalkingGrave_Coffin2"), 1, TEXT("WalkingGrave")},
							 // ITS TWO SETS OF THE DEAD AND ITS OWN HEAD.
							 FBody{TEXT("Abomination"), 3}})
	{
		const FString Folder = FString::Printf(TEXT("/Game/Creatures/%s/"), One.Of ? One.Of : One.Name);
		const FString Path = Folder + (One.Of ? FString(One.Name) : FString::Printf(TEXT("SK_%s.SK_%s"), One.Name, One.Name));
		const USkeletalMesh* const Body = Cast<USkeletalMesh>(CataclysmArtLookup::TryLoad(*Path));
		if (!Body)
		{
			NotHere.Add(One.Name);
			continue;
		}
		TestEqual(FString::Printf(TEXT("**%s has so many places**"), One.Name), Body->GetMaterials().Num(), One.Places);
		for (const FSkeletalMaterial& Place : Body->GetMaterials())
		{
			const FString Wears = GetPathNameSafe(Place.MaterialInterface);
			TestTrue(FString::Printf(TEXT("**%s wears a material of its own at %s: %s**"), One.Name, *Place.MaterialSlotName.ToString(), *Wears),
					 Wears.StartsWith(Folder));
		}
	}
	if (!NotHere.IsEmpty())
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, FString::Printf(TEXT("without their bodies here: %s"), *FString::Join(NotHere, TEXT(", "))));
	}
	return true;
}

/**
 * THE LIMITS AND THE LIST, which need no pack: the limits are the ones a boss's drawn body is held to and grow with the
 * body's standing height, every clip that means it has a reason, and the measure sees a root lifted as Greystone's is.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmClipBodyLimitsTest, "Cataclysm.ClipBody.ItsLimitsAreTheOnesABosssDrawnBodyIsHeldTo",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmClipBodyLimitsTest::RunTest(const FString&)
{
	using namespace CataclysmClipBodyTest;
	using FEnemy = ACataclysmEnemyCharacter;
	TestEqual(TEXT("**2 m for a body of a man's size: the Mannequin stands 163 cm**"), MostAwayCm(163.0f, false), 200.0f);
	TestEqual(TEXT("**and for Greystone's, 201 cm**"), MostAwayCm(201.0f, false), 200.0f);
	TestEqual(TEXT("**three quarters of its height for a taller one: the Prime Helix stands 412 cm**"), MostAwayCm(412.0f, false), 309.0f);
	TestTrue(TEXT("**both arms over the Helix's head, 271 cm, are within it**"), 271.0f <= MostAwayCm(412.0f, false));
	TestTrue(TEXT("**and its body in the air, 401 cm, is not**"), 401.0f > MostAwayCm(412.0f, false));
	TestEqual(TEXT("**twice its height for a body that falls: Kwang stands 179 cm**"), MostAwayCm(179.0f, true), 358.0f);
	TestTrue(TEXT("**his fall on his back, 273 cm, is within it**"), 273.0f <= MostAwayCm(179.0f, true));
	TestEqual(TEXT("**and never less than 2 m, for a body lower than 1 m that climbs out of the floor**"), MostAwayCm(80.0f, true), 200.0f);
	TestTrue(TEXT("**Greystone's leap, 4,091 cm, is far outside both**"), 4091.0f > MostAwayCm(201.0f, true));
	TestEqual(TEXT("**a drawn body is held to the same, times its scale: 2 m times 2.49 for the Warlord**"),
			  FEnemy::BonesMayBeAwayCm(201.0f * 2.49f, false, 2.49f), 200.0f * 2.49f);
	TestEqual(TEXT("**and half its size**"), LeastSizePercent, 50.0f);
	for (const FMeansIt& Each : ClipsThatMeanIt())
	{
		TestTrue(FString::Printf(TEXT("%s: it stands there with a reason"), Each.Path), Each.Why && FCString::Strlen(Each.Why) > 20);
	}
	// HOW HIGH A BODY STANDS: three bones in a row, the highest 150 cm over the lowest.
	const TArray<FTransform> Stands = {FTransform::Identity, FTransform(FVector(0.0, 0.0, 100.0)), FTransform(FVector(0.0, 0.0, 50.0))};
	TestEqual(TEXT("**a body stands as high as its highest bone over its lowest**"), FEnemy::StandsHighCm(Stands, {INDEX_NONE, 0, 1}), 150.0f);
	TestEqual(TEXT("a body without bones stands 0 cm high"),
			  FEnemy::StandsHighCm(TConstArrayView<FTransform>(), TConstArrayView<int32>()), 0.0f);
	// A BODY WHOSE ROOT IS LIFTED 39 m IS SEEN, with the same measure: three bones in a row, the root lifted.
	const TArray<FTransform> MadeIn = {FTransform::Identity, FTransform(FVector(0.0, 0.0, 100.0)), FTransform(FVector(0.0, 0.0, 50.0))};
	const TArray<int32> Parents = {INDEX_NONE, 0, 1};
	TArray<FTransform> Drawn = {FTransform(FVector(0.0, 0.0, 3944.0)), FTransform(FVector(0.0, 0.0, 4044.0)),
								FTransform(FVector(0.0, 0.0, 4094.0))};
	TestTrue(TEXT("**a root lifted 39 m is far outside the limit**"),
			 ACataclysmEnemyCharacter::BonesMiddleAwayCm(Drawn, MadeIn, Parents) > MostAwayCm(150.0f, true));
	Drawn = {FTransform::Identity, FTransform(FVector(0.0, 0.0, 40.0)), FTransform(FVector(0.0, 0.0, 60.0))};
	TestTrue(TEXT("CONTROL: a crouch is within it"), ACataclysmEnemyCharacter::BonesMiddleAwayCm(Drawn, MadeIn, Parents) < MostAwayCm(150.0f, false));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
