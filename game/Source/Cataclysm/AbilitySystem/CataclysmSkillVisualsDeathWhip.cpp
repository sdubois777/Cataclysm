// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmDeathLookParts.h"

#include "AbilitySystem/CataclysmDeathGraves.h"
#include "AbilitySystem/CataclysmDeathGrips.h"
#include "AbilitySystem/CataclysmDeathSign.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillVisualRows.h"
#include "Character/CataclysmBodyBones.h"
#include "Character/CataclysmBodySlide.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"

/** THE LOOKS OF DEATH'S WHIP (`docs/Skill_Looks.md`, "Death"): it takes hold of bodies and hauls them in. As `CataclysmSkillVisualsDeathFist.cpp`. THE SIZES AND
 *  SECONDS ARE FIRST FIGURES (2026-12-25), to be judged in pictures at the game's own camera. */
namespace CataclysmSkillVisualsDeathWhipFile
{
	using EMoment = ECataclysmVisualMoment;
	using ESize = ECataclysmVisualSize;
	using ESign = ECataclysmDeathSign;
	using CataclysmSkillVisualRows::StruckAtOnce;
	using namespace CataclysmDeathLookParts;
	/** By its own name here: the engine has a class called FScene. */
	using FScene = FCataclysmDeathScene;

	constexpr const TCHAR* DeathSnap = TEXT("/Game/Effects/Systems/Skills/NS_Death_Snap.NS_Death_Snap");
	constexpr const TCHAR* DeathDrag = TEXT("/Game/Effects/Systems/Skills/NS_Death_Drag.NS_Death_Drag");
	constexpr const TCHAR* DeathGust = TEXT("/Game/Effects/Systems/Skills/NS_Death_Gust.NS_Death_Gust");
	constexpr const TCHAR* DeathPlaster = TEXT("/Game/Effects/Systems/Skills/NS_Death_Plaster.NS_Death_Plaster");
	constexpr const TCHAR* DeathJumps = TEXT("/Game/Effects/Systems/Skills/NS_Death_Jumps.NS_Death_Jumps");
	constexpr const TCHAR* DeathSweeps = TEXT("/Game/Effects/Systems/Skills/NS_Death_Sweeps.NS_Death_Sweeps");
	constexpr const TCHAR* DeathRag = TEXT("/Game/Effects/Systems/Skills/NS_Death_Rag.NS_Death_Rag");
	constexpr const TCHAR* DeathShuts = TEXT("/Game/Effects/Systems/Skills/NS_Death_Shuts.NS_Death_Shuts");

	// HOW LARGE EACH IS AT SCALE ONE, as `tools/generate_death_effects.py` builds it.
	constexpr float DragCm = 200.0f;
	constexpr float GustCm = 400.0f;
	constexpr float JumpsCm = 100.0f;
	constexpr float RagCm = 400.0f;

	/** The game asks for this name of none of these skills: it is where this file keeps the ring of dust that it plays itself. */
	constexpr EMoment DustJumps = EMoment::Under;
	/** And this one, where it keeps the dust along a rope or a chain on its way. */
	constexpr EMoment DustOffTheRope = EMoment::Ploughed;

	constexpr float EachFrameSeconds = 1.0f / 60.0f;
	/** What holds an enemy lets go so soon after the longest slide is over (`FCataclysmBodySlide::MostSeconds`). */
	constexpr float HoldsSeconds = 1.0f;

	FName HandBone(const USkeletalMeshComponent* Mesh)
	{
		return Mesh ? FCataclysmBodyBones::Find(Mesh, ECataclysmBodyPart::RightHand) : FName();
	}

	/** Where the user's hand is, or chest height for a body without one. */
	FVector HandOf(const AActor& User)
	{
		const ACharacter* Body = Cast<ACharacter>(&User);
		const USkeletalMeshComponent* Mesh = Body ? Body->GetMesh() : nullptr;
		const FName Hand = HandBone(Mesh);
		return Hand.IsNone() ? User.GetActorLocation() + User.GetActorForwardVector() * 30.0 : Mesh->GetSocketLocation(Hand);
	}

	/** Where an enemy is hauled to that goes from `At` to `Toward`: the user's hand. A TRAP'S OR A GADGET'S own hauling comes from beyond where the body stops. */
	FVector PulledTo(const FScene& Scene)
	{
		constexpr double BeyondCm = 70.0;
		return Scene.Place.bFromADevice ? Scene.Place.Toward + (Scene.Place.Toward - Scene.Place.At).GetSafeNormal2D() * BeyondCm : HandOf(Scene.User);
	}

	/** Its rope or chain runs from the hand, wherever that is now, to the body as it is seen; or from `To` for a trap or a gadget. */
	void KeepsUp(const FScene& Scene, const FCataclysmDeathHold& Hold, const FVector& To)
	{
		if (!Hold.Holds.IsValid())
		{
			return;
		}
		Scene.Shown.Add(Hold.Holds.Get());
		if (!Hold.Tow.IsValid())
		{
			return;
		}
		Scene.Shown.Add(Hold.Tow.Get());
		Scene.Shown.Every(EachFrameSeconds, [Hold, To, bDevice = Scene.Place.bFromADevice, Whose = TWeakObjectPtr<const AActor>(&Scene.User)](ACataclysmDeathShown&)
		{
			FCataclysmDeathGrips::TowKeepsUp(Hold, !bDevice && Whose.IsValid() ? HandOf(*Whose) : To);
		});
	}

	/** What a later moment of the same use has to find again. Those that are gone are dropped as the next is put in. IT LIVES AS LONG AS THE GAME. */
	using FFoundAgain = TMap<TWeakObjectPtr<const AActor>, TArray<TWeakObjectPtr<ACataclysmModelLook>>>;

	void Remember(FFoundAgain& All, const AActor& User, ACataclysmModelLook* Look)
	{
		for (auto One = All.CreateIterator(); One; ++One)
		{
			One.Value().RemoveAll([](const TWeakObjectPtr<ACataclysmModelLook>& Its) { return !Its.IsValid(); });
			if (!One.Key().IsValid() || One.Value().IsEmpty())
			{
				One.RemoveCurrent();
			}
		}
		if (Look)
		{
			All.FindOrAdd(&User).Add(Look);
		}
	}

	/** The one of this user's that is nearest to a place, and no longer among them. Null for none within so far. */
	ACataclysmModelLook* TakeTheNearest(FFoundAgain& All, const AActor& User, const FVector& To, double WithinCm)
	{
		TArray<TWeakObjectPtr<ACataclysmModelLook>>* Its = All.Find(&User);
		int32 Nearest = INDEX_NONE;
		double Least = WithinCm;
		for (int32 Index = 0; Its && Index < Its->Num(); ++Index)
		{
			const double Far = (*Its)[Index].IsValid() ? FVector::Dist2D((*Its)[Index]->GetActorLocation(), To) : TNumericLimits<double>::Max();
			if (Far <= Least)
			{
				Least = Far;
				Nearest = Index;
			}
		}
		if (Nearest == INDEX_NONE)
		{
			return nullptr;
		}
		ACataclysmModelLook* Found = (*Its)[Nearest].Get();
		Its->RemoveAtSwap(Nearest);
		return Found;
	}

	/** Soul Lash's lashes that are out, and Gallows Chain's collars that fly. */
	FFoundAgain LashesOut, CollarsFlying;

	/** The lash that draws its user in, and the instant it began: THE RULES PULL THE USER BEFORE THE SWING IS DRAWN, so the swing's own lash is asked for after this one. */
	struct FDrawsIn
	{
		TWeakObjectPtr<ACataclysmModelLook> Spine;
		double At = 0.0;
	};
	TMap<TWeakObjectPtr<const AActor>, FDrawsIn> LashesThatDrawIn;

	// ---------------------------------------------------------------- the basic attack and Soul Lash

	/** One low ring of dust jumps off the floor. */
	void DustJumpsNow(const AActor& User, FName Row, const FVector& At, float RadiusCm, bool bDevice)
	{
		FCataclysmVisualPlace Ring;
		Ring.At = Ring.Toward = At;
		Ring.RadiusCm = RadiusCm;
		Ring.bFromADevice = bDevice;
		FCataclysmSkillVisuals::Play(&User, Row, DustJumps, Death, Ring);
	}

	/** The same once, after so long. */
	void DustJumpsAfter(const FScene& Scene, float AfterSeconds, const FVector& At, float RadiusCm)
	{
		Scene.Shown.Every(FMath::Max(0.01f, AfterSeconds), [At, RadiusCm, Whose = TWeakObjectPtr<const AActor>(&Scene.User), Row = Scene.SkillRow, bDevice = Scene.Place.bFromADevice,
															bDone = false](ACataclysmDeathShown&) mutable
		{
			if (bDone || !Whose.IsValid())
			{
				return;
			}
			bDone = true;
			DustJumpsNow(*Whose, Row, At, RadiusCm, bDevice);
		});
	}

	/** The dry spine cracks to where it strikes: straight down over the head, from the right, or low from the left, as the arm does. */
	void SpineCracks(const FScene& Scene)
	{
		constexpr float SweepsDegrees = 32.0f;
		// THE THREE CRACKS COME IN THEIR ORDER, and only the last says of itself that it comes from the left. A swing that begins again begins with the first.
		static TMap<TWeakObjectPtr<const AActor>, TPair<int32, double>> SinceTheLast;
		constexpr double BeginsAgainAfterSeconds = 2.5;
		TPair<int32, double>& Turn = SinceTheLast.FindOrAdd(&Scene.User);
		const double Now = Scene.World.GetTimeSeconds();
		Turn.Key = Now - Turn.Value > BeginsAgainAfterSeconds || Now < Turn.Value ? 0 : Turn.Key;
		Turn.Value = Now;
		const float Sweeps = Scene.Place.bFromTheLeft ? -SweepsDegrees : Turn.Key % 2 == 0 ? 0.0f : SweepsDegrees;
		Turn.Key = Scene.Place.bFromTheLeft ? 0 : Turn.Key + 1;
		const FVector From = IsTheUsersOwnSwing(Scene) ? HandOf(Scene.User) : Scene.Place.At;
		const FVector To = Scene.Place.Body ? FCataclysmBodySlide::ChestSeenAt(*Scene.Place.Body) : Scene.Place.Toward;
		const float Long = static_cast<float>(FMath::Max(60.0, FVector::Dist2D(From, To)));
		FCataclysmModelHold Holds;
		if (const ACharacter* Body = IsTheUsersOwnSwing(Scene) ? Cast<ACharacter>(&Scene.User) : nullptr)
		{
			Holds.On = Body->GetMesh();
			Holds.Bone = HandBone(Body->GetMesh());
			Holds.bKeepsItsDirection = true;
		}
		Scene.Shown.Add(FCataclysmDeathGrips::Lash(Scene.User, From, To, Long, Sweeps, /*bHooks=*/false, Holds));
		// DUST JUMPS WHERE THE TIP SNAPS, whether it struck somebody or not.
		constexpr float SnapsAfterSeconds = 0.05f;
		constexpr float SnapCm = 65.0f;
		DustJumpsAfter(Scene, SnapsAfterSeconds, From + (To - From).GetSafeNormal2D() * Long, SnapCm);
	}

	/** Its ribs stand open as hooks. AS LONG AND AS WIDE AS IT STRIKES, and so from the middle of the user and not from the hand. */
	void RibsLash(const FScene& Scene)
	{
		/** THE ROW STATES 45 degrees. */
		constexpr float HalfDegrees = 22.5f;
		// ONE LASH IS SEEN AND NEVER TWO: this same swing is already the lash that draws the user in, and it stands elsewhere now.
		const FDrawsIn* const Already = IsTheUsersOwnSwing(Scene) ? LashesThatDrawIn.Find(&Scene.User) : nullptr;
		if (Already && Already->Spine.IsValid() && Already->At == Scene.World.GetTimeSeconds())
		{
			return;
		}
		FVector From = Scene.Place.At;
		From.Z = IsTheUsersOwnSwing(Scene) ? HandOf(Scene.User).Z : From.Z;
		ACataclysmModelLook* Spine = FCataclysmDeathGrips::Lash(Scene.User, From, Scene.Place.Toward, Scene.Place.RadiusCm, HalfDegrees, /*bHooks=*/true);
		Scene.Shown.Add(Spine);
		if (IsTheUsersOwnSwing(Scene))
		{
			Remember(LashesOut, Scene.User, Spine);
		}
	}

	void RotsWhereItCaught(const FScene& Scene)
	{
		RotTheWound(Scene);
	}

	/** Its enchantment: the last hook of the lash sits in the farthest enemy, and THE LASH ITSELF, from the hand to there, draws the user in as it grows shorter. */
	void HookAndSlidesThere(const FScene& Scene)
	{
		if (!Scene.Place.Body || Scene.Place.bFromADevice)
		{
			return;
		}
		/** Not nought, which is a blow from above. */
		constexpr float HardlySweepsDegrees = 0.05f;
		constexpr float ShortestCm = 60.0f;
		constexpr double WhereverItIsCm = 1000.0;
		// IN THE PLACE OF THE ONE THAT STRUCK, or two would lie side by side.
		if (ACataclysmModelLook* Struck = TakeTheNearest(LashesOut, Scene.User, Scene.Place.At, WhereverItIsCm))
		{
			Struck->Destroy();
		}
		const FVector Hand = HandOf(Scene.User);
		const FVector Chest = FCataclysmBodySlide::ChestSeenAt(*Scene.Place.Body);
		ACataclysmModelLook* Spine = FCataclysmDeathGrips::Lash(Scene.User, Hand, Chest, FMath::Max(ShortestCm, static_cast<float>(FVector::Dist(Hand, Chest))), HardlySweepsDegrees, /*bHooks=*/true, {},
																 HoldsSeconds);
		if (!Spine)
		{
			return;
		}
		Scene.Shown.Add(Spine);
		for (auto One = LashesThatDrawIn.CreateIterator(); One; ++One)
		{
			if (!One.Key().IsValid() || !One.Value().Spine.IsValid())
			{
				One.RemoveCurrent();
			}
		}
		LashesThatDrawIn.Add(&Scene.User, {Spine, Scene.World.GetTimeSeconds()});
		Scene.Shown.Every(EachFrameSeconds, [Its = TWeakObjectPtr<ACataclysmModelLook>(Spine), Whose = TWeakObjectPtr<const AActor>(&Scene.User), Who = TWeakObjectPtr<const AActor>(Scene.Place.Body),
											 Began = (Chest - Hand).GetSafeNormal2D().ToOrientationQuat(), BeganAt = Scene.World.GetTimeSeconds()](ACataclysmDeathShown&)
		{
			if (!Its.IsValid() || !Whose.IsValid() || !Who.IsValid() || Its->IsEnding())
			{
				return;
			}
			const FVector From = HandOf(*Whose);
			const FVector Way = FCataclysmBodySlide::ChestSeenAt(*Who) - From;
			Its->MoveTo(From);
			if (Way.Size() > 5.0)
			{
				Its->SetActorRotation(Way.ToOrientationQuat() * Began.Inverse());
			}
			// ITS LAST HOOK STAYS IN THE ENEMY, though the material hauls it back.
			const float Out = FCataclysmDeathGrips::LashIsOut(static_cast<float>(Its->GetWorld()->GetTimeSeconds() - BeganAt));
			Its->SetLength(FMath::Max(ShortestCm, static_cast<float>(Way.Size())) / Out);
		});
	}

	/** Its other one: the rot is torn off one enemy and slaps onto this one. */
	void RotSlapsOn(const FScene& Scene)
	{
		/** `NS_Death_Rag` arrives after so long. */
		constexpr float ArrivesSeconds = 0.36f;
		constexpr float RagCmWide = 95.0f;
		if (Scene.Place.Body)
		{
			const FVector Chest = FCataclysmBodySlide::ChestSeenAt(*Scene.Place.Body);
			Scene.Shown.Add(FCataclysmDeathGrips::RagFlies(Scene.User, FVector(Scene.Place.At.X, Scene.Place.At.Y, FMath::Max(Scene.Place.At.Z, Chest.Z)), Chest, RagCmWide, ArrivesSeconds));
		}
		Scene.Shown.Every(ArrivesSeconds, [Who = TWeakObjectPtr<const AActor>(Scene.Place.Body), Whose = TWeakObjectPtr<const AActor>(&Scene.User), Row = Scene.SkillRow,
										   From = Scene.Place.At, bThere = false](ACataclysmDeathShown& Shown) mutable
		{
			if (bThere || !Who.IsValid() || !Whose.IsValid())
			{
				return;
			}
			bThere = true;
			FCataclysmVisualPlace Place;
			const FVector Side = (From - Who->GetActorLocation()).GetSafeNormal2D(UE_SMALL_NUMBER, Who->GetActorForwardVector());
			Place.At = FCataclysmBodySlide::ChestSeenAt(*Who) + Side * Who->GetSimpleCollisionRadius() * 0.6;
			Place.Toward = From;
			Place.Body = Who.Get();
			RotTheWound({*Whose, *Whose->GetWorld(), Row, Place, Shown}, 0.34f);
		});
	}

	// ---------------------------------------------------------------- Death Grip

	/** The bone hand hangs from the user's own by a rope, until the buff is over. */
	void HandHangsReady(const FScene& Scene)
	{
		if (const ACharacter* User = Cast<ACharacter>(&Scene.User))
		{
			Scene.Shown.Add(FCataclysmDeathGrips::HandHangsFrom(Scene.User, *User, /*bLeft=*/true));
		}
	}

	void HandGripsAndHauls(const FScene& Scene)
	{
		if (const AActor* Enemy = Scene.Place.Body)
		{
			constexpr float GripsSeconds = 0.85f;
			const FVector To = PulledTo(Scene);
			KeepsUp(Scene, FCataclysmDeathGrips::HandGrips(Scene.User, *Enemy, To, GripsSeconds), To);
		}
	}

	// ---------------------------------------------------------------- Last Toll

	/** As wide as what it has hauled to the feet, and as wide as one body for a noose of its own. */
	constexpr float HeapCm = 170.0f;
	constexpr float OneCm = 75.0f;

	/** A NOOSE AS WIDE AS IT STRIKES lies on the floor and draws shut as fast as the farthest body is seen to slide. As it is shut the dust jumps, and they fall. */
	void NooseDrawsShut(const FScene& Scene)
	{
		constexpr float LiesOnSeconds = 1.0f;
		const float Shuts = FCataclysmBodySlide::MostSeconds;
		Scene.Shown.Add(FCataclysmDeathGrips::NooseShuts(Scene.User, Scene.Place.At, Scene.Place.RadiusCm, FMath::Min(HeapCm, Scene.Place.RadiusCm), Shuts, Shuts + LiesOnSeconds));
		DustJumpsAfter(Scene, Shuts, Scene.Place.At, FMath::Min(HeapCm, Scene.Place.RadiusCm));
		// AND IT THROWS UP DUST ALONG ITS WHOLE LENGTH ON THE WAY, so many times: rings as wide as `NOOSE` in `tools/generate_death_signs.py` has it at that moment.
		constexpr int32 Rings = 6;
		Scene.Shown.Every(EachFrameSeconds, [At = Scene.Place.At, Wide = Scene.Place.RadiusCm, Shut = FMath::Min(HeapCm, Scene.Place.RadiusCm), Shuts, Began = Scene.World.GetTimeSeconds(),
											 Whose = TWeakObjectPtr<const AActor>(&Scene.User), Row = Scene.SkillRow, bDevice = Scene.Place.bFromADevice, Done = 0](ACataclysmDeathShown& Shown) mutable
		{
			const float Share = static_cast<float>(Shown.GetWorld()->GetTimeSeconds() - Began) / Shuts;
			if (Done >= Rings || !Whose.IsValid() || Share < static_cast<float>(Done) / Rings)
			{
				return;
			}
			++Done;
			const float Draws = FMath::SmoothStep(0.1f, 1.0f, Share);
			FCataclysmVisualPlace Ring;
			Ring.At = Ring.Toward = At;
			Ring.RadiusCm = FMath::Lerp(Wide, Shut, Draws * Draws);
			Ring.bFromADevice = bDevice;
			FCataclysmSkillVisuals::Play(Whose.Get(), Row, DustOffTheRope, Death, Ring);
		});
	}

	/** Where somebody's feet are SEEN, a little over the floor. */
	FVector FeetOf(const AActor& One)
	{
		constexpr double OverTheFloorCm = 4.0;
		return FCataclysmBodySlide::SeenAt(One) - FVector(0.0, 0.0, One.GetSimpleCollisionHalfHeight() - OverTheFloorCm);
	}

	/**
	 * Its enchantment: a noose for each, and its rope tightens until its turn comes. AN ENEMY THAT WAITS IS HELD BY NOTHING AND WALKS ON: the noose and the rope's end go
	 * with its feet, and the rope begins at the user's. One that dies before its turn is not hauled in: both end, and no dust jumps.
	 */
	void NooseForEach(const FScene& Scene)
	{
		constexpr float TightensSeconds = 0.25f;
		constexpr float SlackCm = 26.0f;
		const AActor* Enemy = Scene.Place.Body;
		const float Waits = Scene.Place.Seconds;
		if (!Enemy || Waits <= 0.0f)
		{
			return;
		}
		const float Stays = Waits + FCataclysmBodySlide::MostSeconds;
		const FVector Feet = FeetOf(*Enemy);
		const FVector To = Scene.Place.bFromADevice ? FVector(Scene.Place.Toward.X, Scene.Place.Toward.Y, Feet.Z) : FeetOf(Scene.User);
		const float Shut = Enemy->GetSimpleCollisionRadius() + 6.0f;
		ACataclysmModelLook* Noose = FCataclysmDeathGrips::NooseShuts(Scene.User, Feet, FMath::Max(OneCm, Shut * 1.8f), Shut, TightensSeconds, Waits + 0.05f);
		ACataclysmModelLook* Rope = FCataclysmDeathGrips::TowBetween(Scene.User, To, Feet, Stays, /*bRope=*/true);
		for (ACataclysmModelLook* Look : {Noose, Rope})
		{
			if (Look)
			{
				Scene.Shown.Add(Look);
			}
		}
		Scene.Shown.Every(EachFrameSeconds, [ItsNoose = TWeakObjectPtr<ACataclysmModelLook>(Noose), ItsRope = TWeakObjectPtr<ACataclysmModelLook>(Rope), Who = TWeakObjectPtr<const AActor>(Enemy),
											 Whose = TWeakObjectPtr<const AActor>(&Scene.User), Row = Scene.SkillRow, bDevice = Scene.Place.bFromADevice, To, Waits, Stays, Shut,
											 Began = (Feet - To).ToOrientationQuat(), BeganAt = Scene.World.GetTimeSeconds(), bOver = false](ACataclysmDeathShown& Shown) mutable
		{
			if (bOver)
			{
				return;
			}
			const auto Ends = [](const TWeakObjectPtr<ACataclysmModelLook>& Look)
			{
				if (Look.IsValid() && !Look->IsEnding())
				{
					Look->Close();
				}
			};
			const float Since = static_cast<float>(Shown.GetWorld()->GetTimeSeconds() - BeganAt);
			const bool bGone = !Who.IsValid() || UCataclysmSkillEffects::IsDead(Who.Get());
			if (bGone || !Whose.IsValid() || UCataclysmSkillEffects::IsDead(Whose.Get()))
			{
				Ends(ItsNoose);
				Ends(ItsRope);
				// NOBODY IS HAULED IN whose turn had not come.
				bOver = Since < Waits || !Whose.IsValid();
			}
			if (bOver)
			{
				return;
			}
			const FVector From = bDevice ? To : FeetOf(*Whose);
			if (!bGone)
			{
				const FVector Now = FeetOf(*Who);
				if (Since < Waits && ItsNoose.IsValid() && !ItsNoose->IsEnding())
				{
					ItsNoose->MoveTo(Now);
				}
				if (ItsRope.IsValid() && !ItsRope->IsEnding())
				{
					const FVector Way = Now - From;
					ItsRope->MoveTo(From);
					if (Way.Size() > 5.0)
					{
						ItsRope->SetActorRotation(Way.ToOrientationQuat() * Began.Inverse());
					}
					// SLACK WHILE IT WAITS, taut and trembling in the last quarter of a second, and then hauled in with the body.
					const float Taut = 1.0f - FMath::Clamp((Waits - Since) / TightensSeconds, 0.0f, 1.0f);
					FCataclysmDeathGrips::TowIs(*ItsRope, FMath::Max(1.0f, static_cast<float>(Way.Size()) - Shut), 0.0f, FMath::Lerp(SlackCm * 0.1f, 5.0f, Taut));
				}
			}
			if (Since >= Stays)
			{
				bOver = true;
				DustJumpsNow(*Whose, Row, From, OneCm, bDevice);
			}
		});
	}

	/** Its other one: ground frozen black, a pale light deep in its cracks. */
	void GraveCold(const FScene& Scene)
	{
		Scene.Shown.Add(FCataclysmDeathGraves::DeadEarth(Scene.User, Scene.Place.At, Scene.Place.RadiusCm * 2.0f, 0.0f, /*bWide=*/true));
	}

	// ---------------------------------------------------------------- Soul Herd

	void HookedFromBehind(const FScene& Scene)
	{
		if (const AActor* Enemy = Scene.Place.Body)
		{
			const FVector To = PulledTo(Scene);
			KeepsUp(Scene, FCataclysmDeathGrips::GreatHookIn(Scene.User, *Enemy, To, HoldsSeconds), To);
		}
	}

	// ---------------------------------------------------------------- Gallows Chain

	/** An open collar on a chain out of the hand. ITS ENCHANTMENT, which passes over the others, goes in a high arc onto the last one. */
	void CollarOnAChainFlies(const FScene& Scene)
	{
		constexpr float LongestCm = 1600.0f;
		constexpr double OverTheHeadsCm = 260.0;
		/** Half as long as one piece of that dust is, so that everywhere two lie over each other: one alone was hardly seen. */
		constexpr double EachDustCm = DragCm * 0.5;
		USceneComponent* On = Scene.Shown.On();
		if (!On)
		{
			return;
		}
		const FVector From = On->GetComponentLocation();
		const FVector Goes = On->GetForwardVector();
		ACataclysmModelLook* Look = FCataclysmDeathGrips::CollarFlies(Scene.User, From, Goes, LongestCm);
		if (!Look)
		{
			return;
		}
		Scene.Shown.Add(Look);
		Remember(CollarsFlying, Scene.User, Look);
		Scene.Shown.Every(EachFrameSeconds, [Its = TWeakObjectPtr<ACataclysmModelLook>(Look), From, Was = From, Began = Goes.Rotation(), Hand = From, DustyTo = 0.0, Whose = TWeakObjectPtr<const AActor>(&Scene.User), Row = Scene.SkillRow,
											 bDevice = Scene.Place.bFromADevice](ACataclysmDeathShown& Shown) mutable
		{
			const USceneComponent* Flies = Shown.On();
			if (!Flies || !Its.IsValid() || Its->IsEnding())
			{
				return;
			}
			const ACataclysmProjectile* Shot = Cast<ACataclysmProjectile>(Flies->GetOwner());
			const AActor* Only = Shot ? Shot->StrikesOnly() : nullptr;
			FVector Is = Flies->GetComponentLocation();
			if (Only)
			{
				const double Whole = FMath::Max(1.0, FVector::Dist2D(From, Only->GetActorLocation()));
				const double Share = FMath::Clamp(FVector::Dist2D(From, Is) / Whole, 0.0, 1.0);
				Is.Z += 4.0 * OverTheHeadsCm * Share * (1.0 - Share);
			}
			else if (Whose.IsValid() && FVector::Dist2D(From, Is) >= DustyTo + EachDustCm)
			{
				// DUST ON THE FLOOR ALONG ITS WAY, and none under one that goes high over all heads.
				const FVector Along = (Is - From).GetSafeNormal2D();
				FCataclysmVisualPlace Dust;
				Dust.At = From + Along * DustyTo;
				Dust.Toward = Dust.At + Along * DragCm;
				Dust.bFromADevice = bDevice;
				DustyTo += EachDustCm;
				FCataclysmSkillVisuals::Play(Whose.Get(), Row, DustOffTheRope, Death, Dust);
			}
			const FVector Step = Is - Was;
			Was = Is;
			const FVector Back = Is - Hand;
			Its->MoveTo(Is);
			// THE CHAIN RUNS BACK TO THE HAND, so the whole is turned along the line from there and not along the way of the moment.
			if (Back.Size() > 5.0 && !Step.IsNearlyZero())
			{
				Its->SetActorRotation(Back.ToOrientationQuat() * Began.Quaternion().Inverse());
			}
			FCataclysmDeathGrips::TowIs(*Its, static_cast<float>(FMath::Max(1.0, Back.Size() - 20.0)), 0.0f, 6.0f);
		});
	}

	/** ONE CHAIN GOES ONCE ROUND in so long, like the hand of a clock, and then it winds up with everybody on it. */
	constexpr float RoundSeconds = FCataclysmDeathGrips::SwingsRoundSeconds;
	constexpr float WindsSeconds = 0.30f;

	/** The chain that each user swings round, from which way and since when: the blows of the same moment ask when it comes past. IT LIVES AS LONG AS THE GAME. */
	struct FSwings
	{
		double BeganAt = -1.0;
		double FromYaw = 0.0;
		FVector Middle = FVector::ZeroVector;
	};
	TMap<TWeakObjectPtr<const AActor>, FSwings> SwingsRound;

	/** It shuts on the neck and hauls. */
	void CollarShuts(const FScene& Scene)
	{
		/** THE ROW STATES 30 of a hundred. */
		constexpr float SlowedByPercent = 30.0f;
		constexpr double DeviceStandsCm = 300.0;
		ACharacter* Enemy = EnemyOf(Scene);
		if (!Enemy)
		{
			return;
		}
		// CAUGHT BY THE ONE CHAIN THAT GOES ROUND: its collar shuts as that comes past, and all are hauled in together when it has been round (`UCataclysmProjectileSkill::SwingAround`).
		const FSwings* Swings = SwingsRound.Find(&Scene.User);
		if (Swings && Swings->BeganAt == Scene.World.GetTimeSeconds())
		{
			const double Yaw = (FCataclysmBodySlide::SeenAt(*Enemy) - Swings->Middle).Rotation().Yaw;
			const float Share = static_cast<float>(FMath::Fmod(Yaw - Swings->FromYaw + 720.0, 360.0) / 360.0);
			Scene.Shown.Add(FCataclysmDeathGrips::CollarAlone(Scene.User, *Enemy, Swings->Middle, Share * RoundSeconds, RoundSeconds + WindsSeconds + 0.6f));
			RimeWhileSlowed(Scene, *Enemy, SlowedByPercent);
			return;
		}
		// THE ONE THAT FLEW HERE IS GONE AT ONCE, or two chains are seen for as long as the shot's own look takes to end.
		constexpr double FlewHereCm = 500.0;
		if (ACataclysmModelLook* Flew = TakeTheNearest(CollarsFlying, Scene.User, Scene.Place.At, FlewHereCm))
		{
			Flew->Destroy();
		}
		const FVector To = Scene.Place.bFromADevice ? Scene.Place.At - (Scene.Place.Toward - Scene.Place.At).GetSafeNormal2D() * DeviceStandsCm : HandOf(Scene.User);
		KeepsUp(Scene, FCataclysmDeathGrips::CollarOn(Scene.User, *Enemy, To, HoldsSeconds), To);
		RimeWhileSlowed(Scene, *Enemy, SlowedByPercent);
	}

	/** Its other one: ONE chain with several collars along it goes once round, AS FAR AS IT STRIKES, and is wound up with everybody it caught. */
	void CollarsGoRound(const FScene& Scene)
	{
		constexpr int32 Collars = 4;
		constexpr float OutSeconds = 0.05f;
		/** It goes on round while it is wound up, by so many degrees. */
		constexpr float WindsDegrees = 300.0f;
		constexpr float ShortestCm = 45.0f;
		FVector Middle = Scene.Place.At;
		Middle.Z += 15.0;
		const float Far = Scene.Place.RadiusCm;
		const FVector Goes = (Scene.Place.Toward - Scene.Place.At).GetSafeNormal2D(UE_SMALL_NUMBER, Scene.User.GetActorForwardVector());
		for (auto One = SwingsRound.CreateIterator(); One; ++One)
		{
			if (!One.Key().IsValid())
			{
				One.RemoveCurrent();
			}
		}
		SwingsRound.Add(&Scene.User, {Scene.World.GetTimeSeconds(), Goes.Rotation().Yaw, Middle});
		ACataclysmModelLook* Look = FCataclysmDeathGrips::CollarsOnOneChain(Scene.User, Middle, Goes, Collars, Far);
		if (!Look)
		{
			return;
		}
		Scene.Shown.Add(Look);
		FCataclysmDeathGrips::TowIs(*Look, ShortestCm, 0.0f, 4.0f);
		Scene.Shown.Every(EachFrameSeconds, [Its = TWeakObjectPtr<ACataclysmModelLook>(Look), Far, Began = Scene.World.GetTimeSeconds()](ACataclysmDeathShown&)
		{
			if (!Its.IsValid() || Its->IsEnding())
			{
				return;
			}
			const float Since = static_cast<float>(Its->GetWorld()->GetTimeSeconds() - Began);
			if (Since >= RoundSeconds + WindsSeconds)
			{
				Its->Close();
				return;
			}
			const float Out = FMath::Clamp(Since / OutSeconds, 0.0f, 1.0f);
			const float Winds = FMath::Clamp((Since - RoundSeconds) / WindsSeconds, 0.0f, 1.0f);
			// AS FAST AS THE BODIES SLIDE, fast at first (`FCataclysmBodySlide`).
			const float In = Winds * (2.0f - Winds);
			FCataclysmDeathGrips::TowIs(*Its, FMath::Lerp(ShortestCm, FMath::Lerp(Far, ShortestCm, In), Out), 0.0f, 4.0f);
			Its->SetActorRotation(FRotator(0.0, 360.0 * FMath::Min(Since / RoundSeconds, 1.0f) + WindsDegrees * Winds, 0.0));
		});
	}

	constexpr FCataclysmSkillVisual Effects[] = {
		{TEXT("Death_Whip_Basic"), EMoment::Hit, DeathSnap, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("Death_Whip_Basic"), DustJumps, DeathJumps, ESize::Radius, JumpsCm, 3},

		// Death Grip.
		{TEXT("Death_Whip_Support"), EMoment::Dragged, DeathDrag, ESize::Length, DragCm, StruckAtOnce},
		{TEXT("Death_Whip_Support"), EMoment::ThrownOut, DeathGust, ESize::Length, GustCm, StruckAtOnce},
		{TEXT("Death_Whip_Support"), EMoment::ThrownInto, DeathPlaster, ESize::Body, BodyCm, StruckAtOnce},

		// Soul Lash.
		{TEXT("Death_Whip_Heavy"), EMoment::Hit, DeathSnap, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("Death_Whip_Heavy"), EMoment::Dragged, DeathDrag, ESize::Length, DragCm, StruckAtOnce},
		{TEXT("Death_Whip_Heavy"), EMoment::HandedOn, DeathRag, ESize::Length, RagCm, StruckAtOnce},

		// Last Toll.
		{TEXT("Death_Whip_Ultimate"), DustOffTheRope, DeathSweeps, ESize::Radius, JumpsCm, 8},
		{TEXT("Death_Whip_Ultimate"), DustJumps, DeathJumps, ESize::Radius, JumpsCm, StruckAtOnce},
		{TEXT("Death_Whip_Ultimate"), EMoment::Dragged, DeathDrag, ESize::Length, DragCm, StruckAtOnce},
		{TEXT("Death_Whip_Ultimate"), BreathToTheUser, DeathBreath, ESize::Length, BreathCm, 6},

		// Soul Herd.
		{TEXT("Death_Whip_Movement"), EMoment::Dragged, DeathDrag, ESize::Length, DragCm, StruckAtOnce},
		{TEXT("Death_Whip_Movement"), EMoment::Arrive, DeathCrumbs, ESize::Body, BodyCm, 3},

		// Gallows Chain.
		{TEXT("Death_Whip_Special"), DustOffTheRope, DeathDrag, ESize::Length, DragCm, 18},
		{TEXT("Death_Whip_Special"), EMoment::Hit, DeathShuts, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("Death_Whip_Special"), EMoment::Dragged, DeathDrag, ESize::Length, DragCm, StruckAtOnce},
		{TEXT("Death_Whip_Special"), RimeCracksOff, DeathRimeOff, ESize::Body, BodyCm, StruckAtOnce},
	};

	const FCataclysmDeathLook Signs[] = {
		{TEXT("Death_Whip_Basic"), EMoment::Way, &SpineCracks, ESign::Lash, nullptr, nullptr, 0.8f},
		{TEXT("Death_Whip_Support"), EMoment::While, &HandHangsReady, ESign::Grasp, nullptr, nullptr, 0.0f, ESign::Tow},
		{TEXT("Death_Whip_Support"), EMoment::Dragged, &HandGripsAndHauls, ESign::Grasp, nullptr, nullptr, 1.0f, ESign::Tow},
		{TEXT("Death_Whip_Heavy"), EMoment::Way, &RibsLash, ESign::Lash, nullptr, nullptr, 0.8f},
		{TEXT("Death_Whip_Heavy"), EMoment::Wound, &RotsWhereItCaught, ESign::Count, FCataclysmDeathSigns::BodyMaterial},
		{TEXT("Death_Whip_Heavy"), EMoment::Step, &HookAndSlidesThere, ESign::Lash, nullptr, nullptr, 0.45f},
		{TEXT("Death_Whip_Heavy"), EMoment::HandedOn, &RotSlapsOn, ESign::Rag, FCataclysmDeathSigns::BodyMaterial, nullptr, 1.2f},
		{TEXT("Death_Whip_Ultimate"), EMoment::Way, &NooseDrawsShut, ESign::Noose, nullptr, nullptr, 1.5f},
		{TEXT("Death_Whip_Ultimate"), EMoment::Fester, &NooseForEach, ESign::Noose, nullptr, nullptr, 3.0f, ESign::Tow},
		{TEXT("Death_Whip_Ultimate"), EMoment::Wound, &RotsWhereItCaught, ESign::Count, FCataclysmDeathSigns::BodyMaterial},
		{TEXT("Death_Whip_Ultimate"), EMoment::Hit, &BreathOfTheKilled, ESign::Count, nullptr, nullptr, 0.5f},
		{TEXT("Death_Whip_Ultimate"), EMoment::LeftBehind, &GraveCold, ESign::Earth, nullptr, nullptr, 0.0f},
		{TEXT("Death_Whip_Movement"), EMoment::Dragged, &HookedFromBehind, ESign::GreatHook, nullptr, nullptr, 1.2f, ESign::Tow},
		{TEXT("Death_Whip_Special"), EMoment::Flight, &CollarOnAChainFlies, ESign::Collar, nullptr, nullptr, 0.0f, ESign::Tow},
		{TEXT("Death_Whip_Special"), EMoment::Hit, &CollarShuts, ESign::Collar, FCataclysmDeathSigns::BodyMaterial, nullptr, 1.2f, ESign::Tow},
		{TEXT("Death_Whip_Special"), EMoment::AllRound, &CollarsGoRound, ESign::Collar, nullptr, nullptr, 1.1f, ESign::Tow},
	};
}

TConstArrayView<FCataclysmSkillVisual> CataclysmDeathLookParts::WhipEffects()
{
	return CataclysmSkillVisualsDeathWhipFile::Effects;
}

TConstArrayView<FCataclysmDeathLook> CataclysmDeathLookParts::WhipSigns()
{
	return CataclysmSkillVisualsDeathWhipFile::Signs;
}
