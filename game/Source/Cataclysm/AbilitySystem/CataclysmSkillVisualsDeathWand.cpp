// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmDeathLookParts.h"

#include "AbilitySystem/CataclysmBuriedWeapon.h"
#include "AbilitySystem/CataclysmDeathGraves.h"
#include "AbilitySystem/CataclysmDeathStones.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "AbilitySystem/CataclysmSkillVisualRows.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "NiagaraSystem.h"

/** THE LOOKS OF DEATH'S WAND (`docs/Skill_Looks.md`, "Death"). As `CataclysmSkillVisualsDeath.cpp`, which joins these rows to its own. THE SIZES AND SECONDS
 *  ARE FIRST FIGURES (2026-12-23), to be judged in pictures at the game's own camera. */
namespace CataclysmSkillVisualsDeathWandFile
{
	using EMoment = ECataclysmVisualMoment;
	using ESize = ECataclysmVisualSize;
	using ESign = ECataclysmDeathSign;
	using CataclysmSkillVisualRows::StruckAtOnce;
	using namespace CataclysmDeathLookParts;
	/** By its own name here: the engine has a class called FScene. */
	using FScene = FCataclysmDeathScene;
	using FLooks = TArray<TWeakObjectPtr<UObject>>;

	constexpr const TCHAR* DeathSplinter = TEXT("/Game/Effects/Systems/Skills/NS_Death_Splinter.NS_Death_Splinter");
	constexpr const TCHAR* DeathSplinterBreaks = TEXT("/Game/Effects/Systems/Skills/NS_Death_Splinter_Breaks.NS_Death_Splinter_Breaks");
	constexpr const TCHAR* DeathLoop = TEXT("/Game/Effects/Systems/Skills/NS_Death_Loop.NS_Death_Loop");
	constexpr const TCHAR* DeathWisp = TEXT("/Game/Effects/Systems/Skills/NS_Death_Wisp.NS_Death_Wisp");
	constexpr const TCHAR* DeathGnaws = TEXT("/Game/Effects/Systems/Skills/NS_Death_Gnaws.NS_Death_Gnaws");
	constexpr const TCHAR* DeathRidgeLine = TEXT("/Game/Effects/Systems/Skills/NS_Death_Ridge_Line.NS_Death_Ridge_Line");
	constexpr const TCHAR* DeathOpens = TEXT("/Game/Effects/Systems/Skills/NS_Death_Opens.NS_Death_Opens");

	// HOW LARGE EACH IS AT SCALE ONE, as `tools/generate_death_effects.py` builds it.
	constexpr float LoopCm = 400.0f;
	constexpr float RidgeLineCm = 500.0f;
	constexpr float OpensCm = 300.0f;

	// The game asks for none of these names of these skills: they are where this file keeps effects that it plays itself.
	constexpr EMoment TheKnot = EMoment::Finish;
	constexpr EMoment HeldWispFlies = EMoment::TornFree;
	constexpr EMoment GnawsInTheChest = EMoment::Fester;
	constexpr EMoment EdgeOfTheRidge = EMoment::Round;

	const FName SoulSnare(TEXT("Death_Wand_Support"));

	constexpr float EachFrameSeconds = 1.0f / 60.0f;

	/** What is kept for a user is forgotten with that user. */
	template <typename TKept>
	void ForgetTheGone(TMap<TWeakObjectPtr<const AActor>, TKept>& Kept)
	{
		for (auto It = Kept.CreateIterator(); It; ++It)
		{
			if (!It.Key().IsValid())
			{
				It.RemoveCurrent();
			}
		}
	}

	// ---------------------------------------------------------------- Soul Snare

	/** Where each user threw the loop last. Its enchantment's knot sinks there. */
	TMap<TWeakObjectPtr<const AActor>, FVector>& ThrownAt()
	{
		static TMap<TWeakObjectPtr<const AActor>, FVector> All;
		return All;
	}

	void LoopIsThrown(const FScene& Scene)
	{
		ForgetTheGone(ThrownAt());
		ThrownAt().Add(&Scene.User, Scene.Place.Toward);
	}

	/** Its soul is pulled half out, away from the wand that pulls: A CURSE IS LAID FROM THE CURSED ONE'S OWN PLACE, so the way is taken from the user. */
	void SoulPulledOut(const FScene& Scene)
	{
		if (const ACharacter* Enemy = EnemyOf(Scene))
		{
			FCataclysmVisualPlace FromTheUser = Scene.Place;
			FromTheUser.At = Enemy->GetActorLocation();
			FromTheUser.Toward = Scene.User.GetActorLocation();
			SoulOut(FScene{Scene.User, Scene.World, Scene.SkillRow, FromTheUser, Scene.Shown});
		}
	}

	/** Its enchantment: a thin rope from each to one knot in the middle, which sinks into the floor and pulls them all. */
	void RopesToOneKnot(const FScene& Scene)
	{
		constexpr float HaulsSeconds = 0.9f;
		/** Without a loop thrown that way, as from a gadget that throws none. */
		constexpr double BeyondCm = 300.0;
		constexpr double FarthestCm = 700.0;
		const FVector Way = (Scene.Place.Toward - Scene.Place.At).GetSafeNormal2D();
		if (Way.IsNearlyZero())
		{
			return;
		}
		FVector Knot = Scene.Place.At + Way * FMath::Max(BeyondCm, FVector::Dist2D(Scene.Place.At, Scene.Place.Toward));
		if (const FVector* Thrown = ThrownAt().Find(&Scene.User))
		{
			const FVector To(Thrown->X - Scene.Place.At.X, Thrown->Y - Scene.Place.At.Y, 0.0);
			if (To.Size2D() < FarthestCm && FVector::DotProduct(To.GetSafeNormal2D(), Way) > 0.9)
			{
				Knot = Scene.Place.At + To;
			}
		}
		const double Feet = Scene.Place.Toward.Z - HeightOf(Scene.Place.Body) * 0.5;
		Knot.Z = Feet + 8.0;
		Scene.Shown.Add(FCataclysmDeathGraves::HookedOn(Scene.User, Scene.Place.Toward, Knot, HaulsSeconds, /*bRope=*/true));

		// ONE KNOT, however many ropes go to it.
		static double LastAt = -1.0;
		static TWeakObjectPtr<const AActor> LastOf;
		const double Now = Scene.World.GetTimeSeconds();
		if (LastAt == Now && LastOf.Get() == &Scene.User)
		{
			return;
		}
		LastAt = Now;
		LastOf = &Scene.User;
		FCataclysmVisualPlace Sinks;
		Sinks.At = Sinks.Toward = Knot;
		Sinks.bFromADevice = Scene.Place.bFromADevice;
		FCataclysmSkillVisuals::Play(&Scene.User, Scene.SkillRow, TheKnot, Death, Sinks);
	}

	// ---------------------------------------------------------------- Hungering Soul, and the faces of Restless Spirits

	/** The faces that still cling to a user's shoulders. */
	TMap<TWeakObjectPtr<const AActor>, TArray<TWeakObjectPtr<ACataclysmModelLook>>>& Clinging()
	{
		static TMap<TWeakObjectPtr<const AActor>, TArray<TWeakObjectPtr<ACataclysmModelLook>>> All;
		return All;
	}

	/** `HalfTorn`: -1 for a restless spirit, which also looks up a little, toward the camera, or its brow alone would be seen. */
	void FaceFlies(const FScene& Scene, float LongCm, int32 HalfTorn = 0)
	{
		USceneComponent* Shot = Scene.Shown.On();
		if (Shot)
		{
			const FVector At = Shot->GetComponentLocation();
			Scene.Shown.Add(FCataclysmDeathStones::Face(Scene.User, At, At + Shot->GetForwardVector() + FVector(0.0, 0.0, HalfTorn < 0 ? 0.6 : 0.0), LongCm, ECataclysmShadeDoes::Flies, 0.0f, {Shot}, HalfTorn));
		}
	}

	void HungryFaceFlies(const FScene& Scene)
	{
		FaceFlies(Scene, 92.0f);
	}

	/** It bites into the chest and hangs there: its head is in the body and its linen out, on the side toward the user. */
	void BitesInTheChest(const FScene& Scene)
	{
		constexpr float LongCm = 88.0f;
		USceneComponent* On = Scene.Shown.On();
		AActor* Host = On ? On->GetOwner() : nullptr;
		if (!Host)
		{
			return;
		}
		const FVector Middle = Host->GetActorLocation();
		const FVector Out = (Scene.User.GetActorLocation() - Middle).GetSafeNormal2D(UE_SMALL_NUMBER, Host->GetActorForwardVector());
		const FVector Chest = Middle + FVector(0.0, 0.0, HeightOf(Host) * 0.17) + Out * Host->GetSimpleCollisionRadius() * 0.55;
		FName Bone = NAME_None;
		USceneComponent* Part = UCataclysmBuriedWeapon::PartNearest(*Host, Chest, Bone);
		if (!Part)
		{
			return;
		}
		// DOWNWARD A LITTLE, so that the linen hangs in sight of a camera from above.
		Scene.Shown.Add(FCataclysmDeathStones::Face(Scene.User, Chest, Chest - Out + FVector(0.0, 0.0, -0.35), LongCm, ECataclysmShadeDoes::Bites, 0.0f, {Part, Bone}));

		FCataclysmVisualPlace Wound = Scene.Place;
		Wound.Body = Host;
		Wound.At = Chest;
		Wound.Toward = Chest + Out * 100.0;
		RotTheWound(FScene{Scene.User, Scene.World, Scene.SkillRow, Wound, Scene.Shown}, 0.27f);

		const FVector Offset = Part->GetSocketTransform(Bone).InverseTransformPosition(Chest);
		const TSharedRef<FLooks> Gnaws = MakeShared<FLooks>(
			FCataclysmSkillVisuals::BeginLasting(const_cast<AActor*>(&Scene.User), Scene.SkillRow, Death, GnawsInTheChest, Part, Bone, Offset));
		for (const TWeakObjectPtr<UObject>& One : *Gnaws)
		{
			if (USceneComponent* Drawn = Cast<USceneComponent>(One.Get()))
			{
				Drawn->SetWorldRotation(Out.ToOrientationQuat());
			}
		}
		Scene.Shown.AtTheEnd([Gnaws] { FCataclysmSkillVisuals::EndLasting(*Gnaws); });
	}

	/**
	 * The host is dead: it tears free and flies on into the next. WITH ITS ENCHANTMENT IT GOES INTO TWO, which are told in the same moment from the same place:
	 * then each is one half, and grows whole again on its way. So it is made a moment later, when it is known how many there are.
	 */
	void TearsFree(const FScene& Scene)
	{
		constexpr float LongCm = 92.0f;
		constexpr float FliesSeconds = 0.25f;
		struct FTorn
		{
			TWeakObjectPtr<const UWorld> World;
			double When = -1.0;
			FVector From = FVector::ZeroVector;
			TSharedPtr<int32> Pieces;
		};
		static FTorn Last;
		const double Now = Scene.World.GetTimeSeconds();
		const FVector From = Scene.Place.At;
		if (Last.World.Get() != &Scene.World || Last.When != Now || !Last.From.Equals(From, 1.0) || !Last.Pieces.IsValid())
		{
			Last = {&Scene.World, Now, From, MakeShared<int32>(0)};
		}
		const int32 Mine = (*Last.Pieces)++;
		const auto Fly = [Mine, Of = Last.Pieces, From, To = Scene.Place.Toward, Began = Now, Whose = TWeakObjectPtr<const AActor>(&Scene.User),
						  Face = TWeakObjectPtr<ACataclysmModelLook>(), bMade = false](ACataclysmDeathShown& Shown) mutable
		{
			const float Share = static_cast<float>((Shown.GetWorld()->GetTimeSeconds() - Began) / FliesSeconds);
			if (!bMade && Whose.IsValid())
			{
				bMade = true;
				const int32 Half = *Of > 1 ? 1 + Mine % 2 : 0;
				Face = FCataclysmDeathStones::Face(*Whose, From, To, LongCm, ECataclysmShadeDoes::Flies, FliesSeconds, {}, Half);
				Shown.Add(Face.Get());
			}
			if (Face.IsValid() && Share <= 1.0f)
			{
				Face->MoveTo(FMath::Lerp(From, To, static_cast<double>(FMath::Clamp(Share, 0.0f, 1.0f))));
			}
		};
		Scene.Shown.Every(EachFrameSeconds, Fly);
	}

	void RotsInTheWound(const FScene& Scene)
	{
		RotTheWound(Scene);
	}

	// ---------------------------------------------------------------- Requiem

	/** The dust and the splinters along the ridge's edge, asked for again and again as it grows. */
	void DustOfTheRidge(const FScene& Scene, float ReachCm, float OverSeconds)
	{
		constexpr float AgainEverySeconds = 0.04f;
		const auto Draw = [ReachCm, OverSeconds, From = Scene.Place.At, Way = (Scene.Place.Toward - Scene.Place.At).GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector),
						   Whose = TWeakObjectPtr<const AActor>(&Scene.User), Row = Scene.SkillRow, bDevice = Scene.Place.bFromADevice,
						   Began = Scene.World.GetTimeSeconds(), bThere = false](ACataclysmDeathShown& Shown) mutable
		{
			if (bThere || !Whose.IsValid())
			{
				return;
			}
			const float Share = FMath::Min(1.0f, static_cast<float>(Shown.GetWorld()->GetTimeSeconds() - Began) / OverSeconds);
			FCataclysmVisualPlace Edge;
			Edge.RadiusCm = ReachCm * Share;
			Edge.At = From;
			Edge.Toward = From + Way * Edge.RadiusCm;
			Edge.bFromADevice = bDevice;
			FCataclysmSkillVisuals::Play(Whose.Get(), Row, EdgeOfTheRidge, Death, Edge);
			bThere = Share >= 1.0f;
		};
		Scene.Shown.Every(AgainEverySeconds, Draw);
	}

	/**
	 * One ridge of black earth, to a knee where little Fervour was spent and to a hip where all of it was. IT DOES NOT ROLL SLOWLY: everybody within its reach is
	 * struck at the press, so it is at its edge three tenths of a second later. From a trap or a gadget it is low, and a skull sings there.
	 */
	void RidgeRolls(const FScene& Scene)
	{
		constexpr float ToTheEdgeSeconds = 0.3f;
		constexpr float KneeCm = 42.0f;
		constexpr float HipCm = 92.0f;
		constexpr float SingsSeconds = 1.4f;
		const float ReachCm = static_cast<float>(FVector::Dist2D(Scene.Place.At, Scene.Place.Toward));
		const float HighCm = FMath::Lerp(KneeCm, HipCm, FMath::Clamp(Scene.Place.Strength, 0.0f, 1.0f)) * (Scene.Place.bFromADevice ? 0.5f : 1.0f);
		Scene.Shown.Add(FCataclysmDeathStones::RidgeRolls(Scene.User, Scene.Place.At, ReachCm, HighCm, ToTheEdgeSeconds));
		if (Scene.Place.bFromADevice)
		{
			Scene.Shown.Add(FCataclysmDeathStones::SkullOn(Scene.User, Scene.Place.At, Scene.Place.Toward, SingsSeconds));
		}
		DustOfTheRidge(Scene, ReachCm, ToTheEdgeSeconds);
	}

	/** Its enchantment: a ring that strikes as it passes, so this one takes exactly as long as the ring does. */
	void NarrowRidgeRuns(const FScene& Scene)
	{
		constexpr float LowCm = 55.0f;
		const float OverSeconds = FMath::Max(0.1f, Scene.Place.Seconds);
		Scene.Shown.Add(FCataclysmDeathStones::RidgeRolls(Scene.User, Scene.Place.At, Scene.Place.RadiusCm, LowCm * (Scene.Place.bFromADevice ? 0.5f : 1.0f), OverSeconds));
		DustOfTheRidge(Scene, Scene.Place.RadiusCm, OverSeconds);
	}

	/** THE ROW STATES 40 of a hundred. */
	void RimeClimbs(const FScene& Scene)
	{
		constexpr float SlowedByPercent = 40.0f;
		if (ACharacter* Enemy = EnemyOf(Scene))
		{
			RimeWhileSlowed(Scene, *Enemy, SlowedByPercent);
		}
	}

	// ---------------------------------------------------------------- Grave Return

	/** The user's pale shade in an open grave for as long as they may return. THE USER OF THIS LOOK IS THE MARK, and the player owns that. */
	void GraveWithTheShade(const FScene& Scene)
	{
		const ACharacter* Player = Cast<ACharacter>(Scene.User.GetOwner());
		FCataclysmDeathStones::GraveOf(Scene.User, Player, Scene.Place.At, static_cast<float>((Player ? Player->GetActorRotation() : Scene.User.GetActorRotation()).Yaw), Scene.Shown);
	}

	/** Its enchantment: a bone hook on a chain from the user in each that was brought along. */
	void HookedAlong(const FScene& Scene)
	{
		constexpr float HaulsSeconds = 0.8f;
		if (Scene.Place.Body)
		{
			Scene.Shown.Add(FCataclysmDeathGraves::HookedOn(Scene.User, Scene.Place.Toward, Scene.User.GetActorLocation(), HaulsSeconds, /*bRope=*/false));
		}
	}

	// ---------------------------------------------------------------- Restless Spirits

	/** Six pale faces on the shoulders, three on each. They pull outward and up, and each `Flight` of this user takes one. */
	void FacesCling(const FScene& Scene)
	{
		constexpr int32 Faces = 6;
		/** The face alone is 32 cm high: smaller ones were thin dark streaks from the game's camera (2026-12-24). */
		constexpr float LongCm = 66.0f;
		const ACharacter* User = Cast<ACharacter>(&Scene.User);
		USkeletalMeshComponent* Body = User ? User->GetMesh() : nullptr;
		if (!Body || Scene.Place.bFromADevice || Scene.Place.bFromACopy)
		{
			return;
		}
		ForgetTheGone(Clinging());
		TArray<TWeakObjectPtr<ACataclysmModelLook>>& Mine = Clinging().Add(&Scene.User);
		const FVector Ahead = User->GetActorForwardVector();
		for (int32 Index = 0; Index < Faces; ++Index)
		{
			// THE RIGHT SHOULDER FIRST, as the movement jerks.
			const bool bRight = Index % 2 == 0;
			const FName Shoulder(bRight ? TEXT("upperarm_r") : TEXT("upperarm_l"));
			if (Body->GetBoneIndex(Shoulder) == INDEX_NONE)
			{
				continue;
			}
			const FVector Side = User->GetActorRightVector() * (bRight ? 1.0 : -1.0);
			const double Along = (Index / 2 - 1) * 22.0;
			const FVector At = Body->GetBoneLocation(Shoulder) + Side * (8.0 + 6.0 * (Index / 2 == 1)) + Ahead * Along + FVector(0.0, 0.0, 17.0 - FMath::Abs(Along) * 0.3);
			ACataclysmModelLook* Face = FCataclysmDeathStones::Face(Scene.User, At, At + Side * 0.6 + Ahead * (0.7 + Along * 0.02) + FVector(0.0, 0.0, 0.45), LongCm, ECataclysmShadeDoes::Floats,
																	0.0f, {Body, Shoulder}, /*HalfTorn=*/-1);
			Scene.Shown.Add(Face);
			Mine.Add(Face);
		}
	}

	/**
	 * Its enchantment: a face for every shot, asked for one at a time. They rise in one circle round the user and look outward, each the way it will fly. THE CIRCLE
	 * WALKS WITH THE USER and does not turn with them, because the shots leave from where they are by then.
	 */
	void FaceRisesInTheRing(const FScene& Scene)
	{
		constexpr float LongCm = 93.0f;
		constexpr double OutCm = 78.0;
		constexpr double OverTheMiddleCm = 22.0;
		constexpr double RisesCm = 95.0;
		/** Of the time until they leave: they hang still for the rest. */
		constexpr float RisesForShare = 0.65f;
		const FVector Out = (Scene.Place.Toward - Scene.Place.At).GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);
		const FVector At = Scene.Place.At + Out * OutCm + FVector(0.0, 0.0, OverTheMiddleCm);
		FCataclysmModelHold Holds;
		Holds.On = IsTheUsersOwnSwing(Scene) ? Scene.User.GetRootComponent() : nullptr;
		Holds.bKeepsItsDirection = Holds.On != nullptr;
		ACataclysmModelLook* Face = FCataclysmDeathStones::Face(Scene.User, At, At + Out + FVector(0.0, 0.0, 0.5), LongCm, ECataclysmShadeDoes::Floats, 0.0f, Holds, /*HalfTorn=*/-1);
		if (!Face || !Face->GetRootComponent())
		{
			return;
		}
		Scene.Shown.Add(Face);
		const auto Rise = [Its = TWeakObjectPtr<ACataclysmModelLook>(Face), Up = Face->GetRootComponent()->GetRelativeLocation(), Began = Scene.World.GetTimeSeconds(),
						   Over = FMath::Max(0.05, static_cast<double>(Scene.Place.Seconds * RisesForShare)), RisesCm](ACataclysmDeathShown& Shown)
		{
			if (Its.IsValid())
			{
				const double Left = 1.0 - FMath::Clamp((Shown.GetWorld()->GetTimeSeconds() - Began) / Over, 0.0, 1.0);
				Its->GetRootComponent()->SetRelativeLocation(Up - FVector(0.0, 0.0, RisesCm * Left * Left));
			}
		};
		Rise(Scene.Shown);
		Scene.Shown.Every(EachFrameSeconds, Rise);
	}

	/** One rips loose from the shoulders and flies. NOT FOR A SHOT THAT LEFT FROM ELSEWHERE, a gadget's or an afterimage's. */
	void SpiritFlies(const FScene& Scene)
	{
		constexpr double LeavesTheUserWithinCm = 200.0;
		const bool bFromTheUser = !Scene.Place.bFromADevice && FVector::Dist2D(Scene.Place.At, Scene.User.GetActorLocation()) < LeavesTheUserWithinCm;
		if (TArray<TWeakObjectPtr<ACataclysmModelLook>>* Mine = bFromTheUser ? Clinging().Find(&Scene.User) : nullptr)
		{
			while (!Mine->IsEmpty())
			{
				const TWeakObjectPtr<ACataclysmModelLook> Next = (*Mine)[0];
				Mine->RemoveAt(0);
				if (Next.IsValid() && !Next->IsEnding())
				{
					Next->Close();
					break;
				}
			}
		}
		FaceFlies(Scene, 93.0f, /*HalfTorn=*/-1);
	}

	constexpr FCataclysmSkillVisual Effects[] = {
		{TEXT("Death_Wand_Basic"), EMoment::Flight, DeathSplinter, ESize::Body, BodyCm, 8},
		{TEXT("Death_Wand_Basic"), EMoment::Hit, DeathSplinterBreaks, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("Death_Wand_Basic"), EMoment::Arrive, DeathSplinterBreaks, ESize::Body, BodyCm, 8},

		// Soul Snare, and the wisps it frees.
		{TEXT("Death_Wand_Support"), EMoment::Cast, DeathLoop, ESize::Length, LoopCm, 3},
		{TEXT("Death_Wand_Support"), EMoment::Rises, DeathLoose, ESize::Body, BodyCm, 6},
		{TEXT("Death_Wand_Support"), EMoment::Stands, DeathWisp, ESize::Body, BodyCm, 18},
		{TEXT("Death_Wand_Support"), TheKnot, DeathCrumbs, ESize::Body, BodyCm, 3},
		{TEXT("Death_Wand_Support"), HeldWispFlies, DeathFlies, ESize::Length, FliesCm, 6},

		// Hungering Soul.
		{TEXT("Death_Wand_Heavy"), EMoment::Flight, DeathWake, ESize::Radius, WakeCm, 12},
		{TEXT("Death_Wand_Heavy"), EMoment::Hit, DeathNick, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("Death_Wand_Heavy"), BreathToTheUser, DeathBreath, ESize::Length, BreathCm, StruckAtOnce},
		{TEXT("Death_Wand_Heavy"), GnawsInTheChest, DeathGnaws, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("Death_Wand_Heavy"), EMoment::TornFree, DeathFlies, ESize::Length, FliesCm, StruckAtOnce},

		// Requiem.
		{TEXT("Death_Wand_Ultimate"), EdgeOfTheRidge, DeathRidgeLine, ESize::Radius, RidgeLineCm, 24},
		{TEXT("Death_Wand_Ultimate"), EMoment::Hit, DeathNick, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("Death_Wand_Ultimate"), RimeCracksOff, DeathRimeOff, ESize::Body, BodyCm, StruckAtOnce},

		// Grave Return.
		{TEXT("Death_Wand_Movement"), EMoment::Leave, DeathCrumbs, ESize::Body, BodyCm, 3},
		{TEXT("Death_Wand_Movement"), EMoment::Arrive, DeathOpens, ESize::Radius, OpensCm, 4},
		{TEXT("Death_Wand_Movement"), EMoment::Hit, DeathNick, ESize::Body, BodyCm, StruckAtOnce},

		// Restless Spirits.
		{TEXT("Death_Wand_Special"), EMoment::Flight, DeathWake, ESize::Radius, WakeCm, StruckAtOnce},
		{TEXT("Death_Wand_Special"), EMoment::Hit, DeathNick, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("Death_Wand_Special"), BreathToTheUser, DeathBreath, ESize::Length, BreathCm, StruckAtOnce},
	};

	const FCataclysmDeathLook Signs[] = {
		{TEXT("Death_Wand_Support"), EMoment::Cast, &LoopIsThrown},
		{TEXT("Death_Wand_Support"), EMoment::Cursed, &SoulPulledOut, ESign::Count, FCataclysmDeathSigns::SoulMaterial},
		{TEXT("Death_Wand_Support"), EMoment::Dragged, &RopesToOneKnot, ESign::Chain},
		{TEXT("Death_Wand_Heavy"), EMoment::Flight, &HungryFaceFlies, ESign::Shade},
		{TEXT("Death_Wand_Heavy"), EMoment::Hit, &BreathOfTheKilled, ESign::Count, nullptr, nullptr, 0.5f},
		{TEXT("Death_Wand_Heavy"), EMoment::Buried, &BitesInTheChest, ESign::Shade, FCataclysmDeathSigns::BodyMaterial},
		{TEXT("Death_Wand_Heavy"), EMoment::TornFree, &TearsFree, ESign::Shade, nullptr, nullptr, 0.4f},
		{TEXT("Death_Wand_Ultimate"), EMoment::Way, &RidgeRolls, ESign::Ridge, nullptr, nullptr, 2.0f, ESign::Skull},
		{TEXT("Death_Wand_Ultimate"), EMoment::Wave, &NarrowRidgeRuns, ESign::Ridge},
		{TEXT("Death_Wand_Ultimate"), EMoment::Hit, &RimeClimbs, ESign::Count, FCataclysmDeathSigns::BodyMaterial, nullptr, 0.5f, ESign::Earth},
		{TEXT("Death_Wand_Movement"), EMoment::Mark, &GraveWithTheShade, ESign::Count, FCataclysmDeathSigns::SoulMaterial},
		{TEXT("Death_Wand_Movement"), EMoment::Dragged, &HookedAlong, ESign::Chain},
		{TEXT("Death_Wand_Special"), EMoment::Shoulders, &FacesCling, ESign::Shade},
		{TEXT("Death_Wand_Special"), EMoment::Cast, &FaceRisesInTheRing, ESign::Shade},
		{TEXT("Death_Wand_Special"), EMoment::Flight, &SpiritFlies, ESign::Shade},
		{TEXT("Death_Wand_Special"), EMoment::Hit, &BreathOfTheKilled, ESign::Count, nullptr, nullptr, 0.5f},
		{TEXT("Death_Wand_Special"), EMoment::Wound, &RotsInTheWound, ESign::Count, FCataclysmDeathSigns::BodyMaterial},
	};

	/** The small lights that hang still at a user's wand, one list for each light. */
	TMap<TWeakObjectPtr<const AActor>, TArray<FLooks>>& HeldLights()
	{
		static TMap<TWeakObjectPtr<const AActor>, TArray<FLooks>> All;
		return All;
	}

	/** The hand that holds the wand, or null for a body without one. */
	USkeletalMeshComponent* WandHandOf(const AActor& Curser, FName& OutHand)
	{
		OutHand = FName(TEXT("hand_r"));
		const ACharacter* Body = Cast<ACharacter>(&Curser);
		USkeletalMeshComponent* Mesh = Body ? Body->GetMesh() : nullptr;
		return Mesh && Mesh->GetBoneIndex(OutHand) != INDEX_NONE ? Mesh : nullptr;
	}
}

TConstArrayView<FCataclysmSkillVisual> CataclysmDeathLookParts::WandEffects()
{
	return CataclysmSkillVisualsDeathWandFile::Effects;
}

TConstArrayView<FCataclysmDeathLook> CataclysmDeathLookParts::WandSigns()
{
	return CataclysmSkillVisualsDeathWandFile::Signs;
}

void FCataclysmDeathLooks::DressARisen(AActor& Curser, ACataclysmMinion& Risen, const FString& Kind)
{
	using namespace CataclysmSkillVisualsDeathWandFile;
	if (!Kind.Equals(TEXT("Wisp"), ESearchCase::IgnoreCase) || !Risen.GetRootComponent())
	{
		return;
	}
	FCataclysmVisualPlace Place;
	Place.At = Place.Toward = Risen.GetActorLocation();
	FCataclysmSkillVisuals::Play(&Curser, SoulSnare, EMoment::Rises, Death, Place);
	FCataclysmSkillVisuals::BeginLasting(&Curser, SoulSnare, Death, EMoment::Stands, Risen.GetRootComponent());
	if (FCataclysmReadyAssets::Get<UNiagaraSystem>(DeathWisp))
	{
		NoPlainBody(Risen);
	}
}

void FCataclysmDeathLooks::ShowHeldWisps(AActor& Curser, int32 Count)
{
	using namespace CataclysmSkillVisualsDeathWandFile;
	/** The most its enchantment lets a wand hold. */
	constexpr int32 Most = 6;
	constexpr double RoundTheTipCm = 15.0;
	constexpr double OverTheHandCm = 26.0;
	FName Hand;
	USkeletalMeshComponent* Body = WandHandOf(Curser, Hand);
	ForgetTheGone(HeldLights());
	if (!Body || (Count <= 0 && !HeldLights().Contains(&Curser)))
	{
		return;
	}
	TArray<FLooks>& Lights = HeldLights().FindOrAdd(&Curser);
	while (Lights.Num() > FMath::Max(0, Count))
	{
		FLooks Gone = Lights.Pop();
		FCataclysmSkillVisuals::EndLasting(Gone);
	}
	while (Lights.Num() < FMath::Min(Count, Most))
	{
		const FVector Round = FRotator(0.0, 360.0 * Lights.Num() / Most, 0.0).Vector() * RoundTheTipCm;
		const FVector At = Body->GetBoneLocation(Hand) + Curser.GetActorForwardVector() * OverTheHandCm + Round + FVector(0.0, 0.0, 14.0 + 5.0 * (Lights.Num() % 2));
		Lights.Add(FCataclysmSkillVisuals::BeginLasting(&Curser, SoulSnare, Death, EMoment::Stands, Body, Hand, Body->GetSocketTransform(Hand).InverseTransformPosition(At)));
	}
}

void FCataclysmDeathLooks::ShowAHeldWispFly(AActor& Curser, const FVector& To)
{
	using namespace CataclysmSkillVisualsDeathWandFile;
	FName Hand;
	const USkeletalMeshComponent* Body = WandHandOf(Curser, Hand);
	FCataclysmVisualPlace Line;
	Line.At = Body ? Body->GetBoneLocation(Hand) : Curser.GetActorLocation();
	Line.Toward = To;
	FCataclysmSkillVisuals::Play(&Curser, SoulSnare, HeldWispFlies, Death, Line);
}

void FCataclysmDeathLooks::SoulComesBackTo(AActor& Thrower, FName SkillRow)
{
	using namespace CataclysmSkillVisualsDeathWandFile;
	constexpr float AskEverySeconds = 0.1f;
	constexpr float LongCm = 74.0f;
	static TMap<TWeakObjectPtr<const AActor>, TWeakObjectPtr<ACataclysmDeathShown>> Waiting;
	const ACharacter* Body = Cast<ACharacter>(&Thrower);
	if (SkillRow != TEXT("Death_Wand_Heavy") || !Body || !Body->GetMesh() || !Thrower.GetWorld())
	{
		return;
	}
	ForgetTheGone(Waiting);
	// ONE AT A TIME, as the soul itself: a second that comes back takes the first one's place.
	if (const TWeakObjectPtr<ACataclysmDeathShown>* Before = Waiting.Find(&Thrower); Before && Before->IsValid())
	{
		(*Before)->End();
	}
	ACataclysmDeathShown* Shown = ACataclysmDeathShown::Begin(*Thrower.GetWorld(), Body->GetMesh(), Thrower.GetActorLocation());
	if (!Shown)
	{
		return;
	}
	Waiting.Add(&Thrower, Shown);
	Shown->Every(AskEverySeconds, [bThere = false, bOver = false](ACataclysmDeathShown& Its) mutable
	{
		USceneComponent* On = Its.On();
		const ACharacter* Whose = On ? Cast<ACharacter>(On->GetOwner()) : nullptr;
		const UCataclysmWaitingWeapon* Soul = Whose ? UCataclysmWaitingWeapon::On(Whose) : nullptr;
		if (bOver)
		{
			return;
		}
		if (!Soul || (bThere && !Soul->IsWaiting()))
		{
			bOver = true;
			// NOT AT ONCE: this is asked from the look's own clock.
			Its.EndAfter(0.01f);
			return;
		}
		if (!bThere && Soul->IsWaiting())
		{
			bThere = true;
			const FName Shoulder(TEXT("clavicle_r"));
			const FVector Ahead = Whose->GetActorForwardVector();
			const FVector At = Whose->GetActorLocation() + FVector(0.0, 0.0, HeightOf(Whose) * 0.4) + Whose->GetActorRightVector() * 34.0 - Ahead * 24.0;
			const FName Bone = Whose->GetMesh()->GetBoneIndex(Shoulder) != INDEX_NONE ? Shoulder : NAME_None;
			Its.Add(FCataclysmDeathStones::Face(*Whose, At, At + Ahead, LongCm, ECataclysmShadeDoes::Floats, 0.0f, {On, Bone}));
		}
	});
}
