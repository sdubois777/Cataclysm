// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmMinionBodies.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "Cataclysm.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmWarlordCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmClipBody.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestWorld.h"
#include "UObject/UObjectIterator.h"

namespace CataclysmClipBodyTest
{
	/** A body is taken away when the middle of its bones leaves where it was made by more than this, in its own cm: the
	 *  figure a boss's drawn body is held to. At a body's size in the world it is 2 m times its scale. */
	constexpr float MostAwayCm = ACataclysmEnemyCharacter::BossBodyBonesAwayCm;

	/** And it is drawn too small below this, in percent of the size it was made in. */
	constexpr float LeastSizePercent = 50.0f;

	/**
	 * A CLIP THAT MEANS IT: it takes its body away on purpose, or is never played where it does. Each stands here by its
	 * file, with its reason. `PlayedUntilSeconds` and `PlayedLastSeconds` name what of it IS played: from its beginning
	 * until the one, and its last so many seconds; those parts are held to the limits like any clip. Both below nought:
	 * all of it is played and all of it is meant (a burrow, a leap the creature makes with its body).
	 *
	 * AN ENTRY WHOSE CLIP NO LONGER LEAVES ITS LIMITS FAILS the check, so the list cannot keep what it does not need.
	 */
	struct FMeansIt
	{
		const TCHAR* Path;
		float PlayedUntilSeconds;
		float PlayedLastSeconds;
		const TCHAR* Why;
	};

	TArray<FMeansIt> ClipsThatMeanIt()
	{
		using Warlord_t = ACataclysmWarlordCharacter;
		return {
			{TEXT("/Game/ParagonGreystone/Characters/Heroes/Greystone/Animations/Ability_Ultimate"), Warlord_t::StoneClipHoldAtSeconds,
			 Warlord_t::StoneRiseSeconds,
			 TEXT("Greystone's leap into the sky and his landing: the root is 39 m up from 1.6 s to 3.3 s. The Warlord plays "
				  "its first 1.3 s, holds that pose, and plays its last second; the middle is never played "
				  "(ACataclysmWarlordCharacter::StoneClipHoldAtSeconds)")},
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
		CataclysmClipBody::FWhole Whole;
		FString Verdict;
	};
}

/**
 * EVERY CLIP THE GAME HAS LOADED FOR A BODY AN ENEMY OR A MINION WEARS, read at sixty steps: at no time is the middle of its
 * bones more than 2 m (of the body's own size) from where the body was made, and at no time are its bones below half their
 * size. A clip that means it stands in `ClipsThatMeanIt` with its reason.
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
			Creature->Destroy();
		}
	}
	TSet<FString> Types;
	for (const FCataclysmMinionBody* const Each : FCataclysmMinionBodies::All())
	{
		if (Each && Each->Skeletal && Each->TypeName)
		{
			Types.Add(Each->TypeName);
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
		const bool bLeaves = Line.Whole.FurthestCm > MostAwayCm;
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
			if (Entry.PlayedUntilSeconds >= 0.0f && Entry.PlayedLastSeconds >= 0.0f)
			{
				for (const TPair<float, float>& Part : {TPair<float, float>(0.0f, FMath::Min(Entry.PlayedUntilSeconds, Line.Seconds)),
														TPair<float, float>(FMath::Max(0.0f, Line.Seconds - Entry.PlayedLastSeconds), Line.Seconds)})
				{
					const CataclysmClipBody::FWhole Played = CataclysmClipBody::Between(*Clip, Part.Key, Part.Value);
					const bool bHolds = Played.FurthestCm <= MostAwayCm && Played.SmallestPercent >= LeastSizePercent;
					Wrong += bHolds ? 0 : 1;
					TestTrue(FString::Printf(TEXT("**%s: what is played of it, %.3f to %.3f s, keeps the body within its limits** "
												  "(furthest %.0f cm at %.3f s, smallest %.0f %% at %.3f s)"),
											 *Line.Path, Part.Key, Part.Value, Played.FurthestCm, Played.FurthestAtSeconds,
											 Played.SmallestPercent, Played.SmallestAtSeconds),
							 bHolds);
				}
			}
		}
		else if (bLeaves || bShrinks)
		{
			++Wrong;
			Line.Verdict = bLeaves && bShrinks ? TEXT("LEAVES AND SHRINKS") : bLeaves ? TEXT("LEAVES") : TEXT("SHRINKS");
			TestTrue(FString::Printf(TEXT("**%s (%s) keeps its body: the middle of its bones is %.0f cm from where it was made "
										  "at %.3f s (at most %.0f), and its bones are at %.0f %% of their size at %.3f s (at "
										  "least %.0f)**. A clip that means it belongs in `ClipsThatMeanIt` with its reason"),
									 *Line.Path, *Line.WornBy, Line.Whole.FurthestCm, Line.Whole.FurthestAtSeconds, MostAwayCm,
									 Line.Whole.SmallestPercent, Line.Whole.SmallestAtSeconds, LeastSizePercent),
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
	UE_LOG(LogCataclysm, Display, TEXT("CLIPBODY| %d clips of %d skeletons, worn by %d kinds; %d outside their limits; limits %.0f cm and %.0f %%"),
		   Lines.Num(), WornBy.Num(), Made - Bare.Num(), Wrong, MostAwayCm, LeastSizePercent);
	UE_LOG(LogCataclysm, Display, TEXT("CLIPBODY| furthest cm | at s | smallest %% | at s | length s | verdict | clip | worn by"));
	for (const FLine& Line : Lines)
	{
		UE_LOG(LogCataclysm, Display, TEXT("CLIPBODY| %6.0f | %6.3f | %4.0f | %6.3f | %6.3f | %s | %s | %s"), Line.Whole.FurthestCm,
			   Line.Whole.FurthestAtSeconds, Line.Whole.SmallestPercent, Line.Whole.SmallestAtSeconds, Line.Seconds, *Line.Verdict,
			   *Line.Path, *Line.WornBy);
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
 * THE LIMITS AND THE LIST, which need no pack: the two limits are the ones a boss's drawn body is held to, every clip that
 * means it has a reason, and the measure sees a root lifted as Greystone's is.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmClipBodyLimitsTest, "Cataclysm.ClipBody.ItsLimitsAreTheOnesABosssDrawnBodyIsHeldTo",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmClipBodyLimitsTest::RunTest(const FString&)
{
	using namespace CataclysmClipBodyTest;
	TestEqual(TEXT("**2 m of the body's own size**"), MostAwayCm, 200.0f);
	TestEqual(TEXT("**and half its size**"), LeastSizePercent, 50.0f);
	for (const FMeansIt& Each : ClipsThatMeanIt())
	{
		TestTrue(FString::Printf(TEXT("%s: it stands there with a reason"), Each.Path), Each.Why && FCString::Strlen(Each.Why) > 20);
		TestTrue(FString::Printf(TEXT("%s: what is played of it is named whole or not at all"), Each.Path),
				 (Each.PlayedUntilSeconds >= 0.0f) == (Each.PlayedLastSeconds >= 0.0f));
	}
	// A BODY WHOSE ROOT IS LIFTED 39 m IS SEEN, with the same measure: three bones in a row, the root lifted.
	const TArray<FTransform> MadeIn = {FTransform::Identity, FTransform(FVector(0.0, 0.0, 100.0)), FTransform(FVector(0.0, 0.0, 50.0))};
	const TArray<int32> Parents = {INDEX_NONE, 0, 1};
	TArray<FTransform> Drawn = {FTransform(FVector(0.0, 0.0, 3944.0)), FTransform(FVector(0.0, 0.0, 4044.0)),
								FTransform(FVector(0.0, 0.0, 4094.0))};
	TestTrue(TEXT("**a root lifted 39 m is far outside the limit**"),
			 ACataclysmEnemyCharacter::BonesMiddleAwayCm(Drawn, MadeIn, Parents) > MostAwayCm);
	Drawn = {FTransform::Identity, FTransform(FVector(0.0, 0.0, 40.0)), FTransform(FVector(0.0, 0.0, 60.0))};
	TestTrue(TEXT("CONTROL: a crouch is within it"), ACataclysmEnemyCharacter::BonesMiddleAwayCm(Drawn, MadeIn, Parents) < MostAwayCm);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
