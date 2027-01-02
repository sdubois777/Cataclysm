// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmVoidNexusLooks.h"

#include "AbilitySystem/CataclysmEffectPlacement.h"
#include "AbilitySystem/CataclysmEnemyVisuals.h"
#include "AbilitySystem/CataclysmGroundLook.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmModelLook.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmVoidForm.h"
#include "Character/CataclysmAbominationLooks.h"
#include "Character/CataclysmVoidNexusCharacter.h"
#include "Character/CataclysmVoidNexusFight.h"
#include "Character/CataclysmVoidNexusMoves.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Dungeon/CataclysmNexusSeal.h"
#include "NiagaraComponent.h"

namespace CataclysmVoidNexusLooksFile
{
	using Looks = FCataclysmVoidNexusLooks;
	using EForm = ECataclysmVoidForm;

	/** The stones and the dust a blow of its arms breaks out of the room's floor are the floor's own, as the Abomination's are. */
	const FName Rock(TEXT("War"));
	const TCHAR* const Chips = TEXT("War_Warhammer_Special");
	const TCHAR* const Crack = TEXT("War_Spear_Ultimate");

	/** How long the wedge is that `NS_VoidNexus_Chews` was made for, along its X. */
	constexpr float ChewsMadeCm = 1800.0f;

	/** At most so many forms in one look. */
	constexpr int32 MostInOne = 12;

	void Play(const ACataclysmVoidNexusCharacter& Boss, const TCHAR* What, const FVector& At, float RadiusCm, double Yaw)
	{
		FCataclysmEnemyVisuals::PlayStrike(Boss, What, At, RadiusCm, nullptr, Looks::Owner, static_cast<float>(Yaw));
	}

	FVector Floor(const AActor& Of, const FVector& At)
	{
		return CataclysmEffectPlacement::OnTheFloor(&Of, At);
	}

	/** From 0 to 1, the same at every asking, so that nothing it sets out is a ring of equal things. */
	float Uneven(int32 Index, int32 Which)
	{
		return FMath::Frac(FMath::Abs(FMath::Sin(static_cast<float>(Index) * 12.9898f + static_cast<float>(Which) * 78.233f)) * 43758.5453f);
	}

	/** How large it stands against the body it was made as, 7.2 m: one in its fight. */
	float SizeOf(const ACataclysmVoidNexusCharacter& Boss)
	{
		constexpr float MadeHalfHeightCm = 358.3f;
		return Boss.GetCapsuleComponent() ? Boss.GetCapsuleComponent()->GetScaledCapsuleHalfHeight() / MadeHalfHeightCm : 1.0f;
	}

	bool BoneAt(const ACataclysmVoidNexusCharacter& Boss, const TCHAR* Bone, FVector& Out)
	{
		const USkeletalMeshComponent* const Mesh = Boss.GetMesh();
		if (!Boss.WearsItsOwnBody() || !Mesh || Mesh->GetBoneIndex(Bone) == INDEX_NONE)
		{
			return false;
		}
		Out = Mesh->GetSocketLocation(Bone);
		return true;
	}

	FCataclysmVoidFormAsk MouthInTheFloor(const FVector& At, float WideCm, float LipsCm, float Seconds, float LateSeconds)
	{
		FCataclysmVoidFormAsk Ask;
		Ask.Form = EForm::Mouth;
		Ask.At = At;
		Ask.Toward = At + FVector::UpVector * 100.0;
		Ask.SizeCm = WideCm;
		Ask.LengthCm = LipsCm;
		Ask.Seconds = Seconds;
		Ask.LateSeconds = LateSeconds;
		Ask.bInTheFloor = true;
		Ask.bLooksUp = true;
		return Ask;
	}

	/** Shows them in looks of at most `MostInOne`, and answers the first. */
	ACataclysmModelLook* ShowAll(const AActor& User, const TArray<FCataclysmVoidFormAsk>& Asks)
	{
		ACataclysmModelLook* First = nullptr;
		for (int32 From = 0; From < Asks.Num(); From += MostInOne)
		{
			ACataclysmModelLook* const Made =
				FCataclysmVoidForms::Show(User, MakeArrayView(Asks.GetData() + From, FMath::Min(MostInOne, Asks.Num() - From)));
			First = First ? First : Made;
		}
		return First;
	}

	void Close(TWeakObjectPtr<ACataclysmModelLook>& Look)
	{
		if (Look.IsValid())
		{
			Look->Close();
		}
		Look.Reset();
	}
}

TArray<FString> FCataclysmVoidNexusLooks::Files()
{
	using namespace CataclysmVoidNexusLooksFile;
	TArray<FString> Out = FCataclysmEnemyVisuals::FilesOf(Owner);
	Out.Add(Chews);
	Out.Append(FCataclysmVoidForms::FilesOf(
		{EForm::Threads, EForm::Mouth, EForm::Eye, EForm::Ball, EForm::Page, EForm::Stones, EForm::Arm, EForm::Tear}));
	for (const TCHAR* Ground : {Chips, Crack})
	{
		Out.Append(ACataclysmGroundLook::FilesOf(Ground));
	}
	return Out;
}

FVector FCataclysmVoidNexusLooks::MouthAt(const FBoss& Boss)
{
	using namespace CataclysmVoidNexusLooksFile;
	FVector Lip, Other;
	if (BoneAt(Boss, FCataclysmVoidNexusMoves::LipBone, Lip) && BoneAt(Boss, FCataclysmVoidNexusMoves::LipBoneOpposite, Other))
	{
		return (Lip + Other) * 0.5;
	}
	// THE BOUGHT GOLEM HAS NO MOUTH: before its chest.
	return Boss.GetActorLocation() + Boss.GetActorForwardVector() * (Boss.GetCapsuleComponent()->GetScaledCapsuleRadius() * 0.8);
}

FVector FCataclysmVoidNexusLooks::BackAt(const FBoss& Boss)
{
	using namespace CataclysmVoidNexusLooksFile;
	FVector Hump;
	if (BoneAt(Boss, FCataclysmVoidNexusMoves::BackBone, Hump))
	{
		return Hump + FVector::UpVector * (70.0 * SizeOf(Boss));
	}
	return Boss.GetActorLocation() + FVector::UpVector * Boss.GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
}

void FCataclysmVoidNexusLooks::StepThePull(FBoss& Boss, FHeld& Held, const AActor* Pulled, bool bOnALitSeal)
{
	using namespace CataclysmVoidNexusLooksFile;
	ACataclysmModelLook* const Look = Held.Threads.Get();
	if (!Pulled || bOnALitSeal)
	{
		if (Look)
		{
			Look->BreakIntoDots(ThreadsSnapSeconds);
			if (Pulled)
			{
				// TURNED TO THE MOUTH: what snaps is thrown back along the threads.
				const FVector Feet = Floor(Boss, Pulled->GetActorLocation());
				Play(Boss, Snap, Feet, 0.0f, (MouthAt(Boss) - Feet).Rotation().Yaw);
			}
		}
		Held.Threads.Reset();
		return;
	}
	const FVector At = Floor(Boss, Pulled->GetActorLocation()) + FVector::UpVector * 6.0;
	const FVector Mouth = MouthAt(Boss);
	const FVector Way = Mouth - At;
	if (!Look)
	{
		FCataclysmVoidFormAsk Ask;
		Ask.Form = EForm::Threads;
		Ask.At = At;
		Ask.Toward = Mouth;
		Ask.SizeCm = ThreadCm;
		// THEY STAY WHILE IT PULLS, and are there at once in their full length, as the Angler's are.
		Ask.Seconds = 0.0f;
		Ask.LateSeconds = -0.13f;
		Held.Threads = FCataclysmVoidForms::Show(Boss, {Ask});
		Held.ThreadsShownAs = Way.ToOrientationQuat();
		return;
	}
	Look->SetActorLocationAndRotation(At, Way.ToOrientationQuat() * Held.ThreadsShownAs.Inverse());
	Look->SetLength(static_cast<float>(Way.Size()));
}

void FCataclysmVoidNexusLooks::Smash(FBoss& Boss, const FVector& Middle, const FVector& Way, bool bAllRound)
{
	using namespace CataclysmVoidNexusLooksFile;
	const double Yaw = Way.Rotation().Yaw;
	const float Reach = FCataclysmVoidNexusFight::SmashReachCm;
	Play(Boss, bAllRound ? SmashRound : SmashWedge, Middle, Reach, Yaw);
	if (!bAllRound)
	{
		// THE FLOOR BREAKS ALONG THE WEDGE'S MIDDLE, where the great arm came down, and its chips lie and sink.
		ACataclysmGroundLook::OpenALine(Boss, Crack, Middle + Way * (Reach * 0.35), Middle + Way * (Reach * 0.95), 70.0f, Rock, 1.6f);
		ACataclysmGroundLook::ThrowUpChips(Boss, Chips, Floor(Boss, Middle + Way * (Reach * 0.6)), 220.0f, 16, 1.6f, Rock);
		return;
	}
	// SMALL MOUTHS ALL ROUND IT, none as large or as far out as the next, which bite once and are gone.
	TArray<FCataclysmVoidFormAsk> Mouths;
	for (int32 Index = 0; Index < SmallMouths; ++Index)
	{
		const double Turn = Yaw + (Index + 0.7 * Uneven(Index, 1)) * 360.0 / SmallMouths;
		const double Out = Reach * (0.62 + 0.3 * Uneven(Index, 2));
		Mouths.Add(MouthInTheFloor(Floor(Boss, Middle + FRotator(0.0, Turn, 0.0).Vector() * Out), 80.0f + 70.0f * Uneven(Index, 3), LipsCm, 0.62f,
								   0.1f * Uneven(Index, 4)));
	}
	ShowAll(Boss, Mouths);
	ACataclysmGroundLook::ThrowUpChips(Boss, Chips, Middle, Reach * 0.8f, 20, 1.6f, Rock);
}

void FCataclysmVoidNexusLooks::HangOnTheShot(FBoss& Boss, ACataclysmProjectile& Shot, const FVector& Way)
{
	using namespace CataclysmVoidNexusLooksFile;
	const float Radius = FCataclysmVoidNexusFight::ShotRadiusCm;
	const FVector At = Shot.GetActorLocation();
	FCataclysmVoidFormAsk Ball;
	Ball.Form = EForm::Ball;
	Ball.At = At;
	Ball.Toward = At + Way * 600.0;
	Ball.SizeCm = Radius * 2.0f;
	Ball.Seconds = 0.0f;
	FCataclysmVoidFormAsk Eye;
	Eye.Form = EForm::Eye;
	// IN ITS FRONT, looking down its lane.
	Eye.At = At + Way * (Radius * 0.72);
	Eye.Toward = At + Way * 600.0;
	Eye.SizeCm = Radius * 1.1f;
	Eye.Seconds = 0.0f;
	FCataclysmModelHold Holds;
	Holds.On = Shot.GetRootComponent();
	Holds.bStaysWhereItEnds = true;
	if (ACataclysmModelLook* const Look = FCataclysmVoidForms::Show(Boss, {Ball, Eye}, Holds))
	{
		// IT BURSTS AT THE WALL: the ball and its eye go where the shot stops, and the row of the shot draws the burst.
		Shot.OnFinished.AddLambda([Weak = TWeakObjectPtr<ACataclysmModelLook>(Look)](ACataclysmProjectile*)
		{
			if (Weak.IsValid())
			{
				Weak->BreakIntoDots(0.15f);
			}
		});
	}
}

void FCataclysmVoidNexusLooks::TurnAnEye(FBoss& Boss, const FVector& To, float Seconds)
{
	using namespace CataclysmVoidNexusLooksFile;
	FCataclysmVoidFormAsk Eye;
	Eye.Form = EForm::Eye;
	Eye.At = BackAt(Boss);
	Eye.Toward = To;
	Eye.SizeCm = 120.0f * SizeOf(Boss);
	Eye.Seconds = Seconds;
	FCataclysmModelHold Holds;
	Holds.On = Boss.WearsItsOwnBody() ? static_cast<USceneComponent*>(Boss.GetMesh()) : Boss.GetRootComponent();
	Holds.Bone = Boss.WearsItsOwnBody() ? FName(FCataclysmVoidNexusMoves::BackBone) : FName(NAME_None);
	// IT TURNS TO THE PLACE AND STAYS ON IT, however the body under it moves.
	Holds.bKeepsItsDirection = true;
	FCataclysmVoidForms::Show(Boss, {Eye}, Holds);
}

void FCataclysmVoidNexusLooks::Peel(FBoss& Boss, FHeld& Held, ACataclysmGroundZone& Wedge, const FVector& Middle, const FVector& Facing,
									float ReachCm, float AngleDegrees, float Seconds)
{
	using namespace CataclysmVoidNexusLooksFile;
	const double Yaw = Facing.Rotation().Yaw;
	Play(Boss, Peels, Middle, ReachCm, Yaw);

	// FOUR PIECES OF FLOOR TURN OVER, from the boss outward, and under each a mouth opens that is as wide as the wedge lets it be there.
	const double WidePerCm = 2.0 * FMath::Tan(FMath::DegreesToRadians(AngleDegrees * 0.5));
	static const float Along[] = {0.3f, 0.5f, 0.7f, 0.9f};
	TArray<FCataclysmVoidFormAsk> Pages, Mouths;
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Along); ++Index)
	{
		const double Out = ReachCm * Along[Index];
		const FVector At = Floor(Boss, Middle + Facing * Out);
		const float Wide = static_cast<float>(WidePerCm * Out);
		FCataclysmVoidFormAsk& Page = Pages.AddDefaulted_GetRef();
		Page.Form = EForm::Page;
		Page.At = At;
		Page.Toward = At + Facing * 200.0;
		Page.SizeCm = FMath::Min(Wide * 0.8f, 520.0f);
		Page.Seconds = 0.9f;
		Page.LateSeconds = 0.07f * Index;
		FCataclysmVoidFormAsk& Mouth = Mouths.Add_GetRef(MouthInTheFloor(
			At, FMath::Min(Wide * 0.62f, 460.0f) * (0.85f + 0.3f * Uneven(Index, 5)), LipsCm, Seconds, 0.45f + 0.07f * Index));
		Mouth.Shut = 0.25f;
	}
	ShowAll(Boss, Pages);
	FHeld::FChewed& Chewed = Held.Chewed.AddDefaulted_GetRef();
	Chewed.Wedge = &Wedge;
	Chewed.Teeth = ShowAll(Boss, Mouths);
	Chewed.Slime = FCataclysmAbominationLooks::Begin(Boss, Chews, Floor(Boss, Middle), Yaw, ReachCm / ChewsMadeCm);
}

void FCataclysmVoidNexusLooks::StepTheChewing(FHeld& Held)
{
	using namespace CataclysmVoidNexusLooksFile;
	for (int32 Index = Held.Chewed.Num() - 1; Index >= 0; --Index)
	{
		FHeld::FChewed& One = Held.Chewed[Index];
		if (!One.Wedge.IsValid())
		{
			// THE SKIN CLOSES AGAIN: the mouths shut and what ran in the wedge runs out.
			Close(One.Teeth);
			FCataclysmAbominationLooks::LetGo(One.Slime);
			Held.Chewed.RemoveAt(Index);
		}
	}
}

void FCataclysmVoidNexusLooks::Drag(FBoss& Boss, TConstArrayView<AActor*> Taken, float Seconds)
{
	using namespace CataclysmVoidNexusLooksFile;
	const FVector Mouth = MouthAt(Boss);
	const FVector Middle = Floor(Boss, Boss.GetActorLocation());
	Play(Boss, Flows, Middle, FCataclysmVoidNexusFight::RoomReachCm, Boss.GetActorRotation().Yaw);

	TArray<FCataclysmVoidFormAsk> Asks;
	FCataclysmVoidFormAsk& Stones = Asks.AddDefaulted_GetRef();
	Stones.Form = EForm::Stones;
	// INTO THE FLOOR UNDER ITS MOUTH, from most of the room.
	Stones.At = Floor(Boss, FVector(Mouth.X, Mouth.Y, Middle.Z));
	Stones.SizeCm = 320.0f;
	Stones.LengthCm = 1300.0f;
	Stones.Seconds = Seconds;
	for (const AActor* One : Taken)
	{
		if (!One || Asks.Num() >= MostInOne)
		{
			continue;
		}
		FCataclysmVoidFormAsk& Threads = Asks.AddDefaulted_GetRef();
		Threads.Form = EForm::Threads;
		Threads.At = Floor(Boss, One->GetActorLocation()) + FVector::UpVector * 6.0;
		Threads.Toward = Mouth;
		Threads.SizeCm = ThreadCm * 1.5f;
		// THEY SLIDE ALONG THEIR WAY BY THEMSELVES in the time they last, as the body they took does.
		Threads.Seconds = Seconds;
	}
	ShowAll(Boss, Asks);
}

TArray<FCataclysmVoidNexusLooks::FTeeth> FCataclysmVoidNexusLooks::TeethOver(const FVector& Middle, float ReachCm, TConstArrayView<FVector> LitSeals)
{
	using namespace CataclysmVoidNexusLooksFile;
	struct FRound
	{
		float Share;
		int32 Count;
	};
	static const FRound Rounds[] = {{0.28f, 5}, {0.54f, 8}, {0.8f, 11}};
	TArray<FTeeth> Out;
	int32 Which = 0;
	for (const FRound& Round : Rounds)
	{
		for (int32 Index = 0; Index < Round.Count; ++Index, ++Which)
		{
			const double Turn = 40.0 * Round.Count + (Index + 0.6 * Uneven(Which, 6)) * 360.0 / Round.Count;
			const double Far = ReachCm * (Round.Share + 0.06 * (Uneven(Which, 7) - 0.5));
			const FVector At = Middle + FRotator(0.0, Turn, 0.0).Vector() * Far;
			const float Wide = 420.0f + 180.0f * Uneven(Which, 8);
			const bool bOnASeal = LitSeals.ContainsByPredicate([&At, Wide](const FVector& Seal)
			{
				return FVector::DistSquared2D(Seal, At) < FMath::Square(ACataclysmNexusSeal::RadiusCm + Wide * 0.5f);
			});
			if (!bOnASeal)
			{
				Out.Add({At, Wide, 0.12f * Uneven(Which, 9)});
			}
		}
	}
	return Out;
}

void FCataclysmVoidNexusLooks::CloseTheTeeth(FBoss& Boss, const FVector& Middle, float ReachCm, TConstArrayView<ACataclysmNexusSeal*> Lit)
{
	using namespace CataclysmVoidNexusLooksFile;
	Play(Boss, Sinks, Middle, ReachCm, Boss.GetActorRotation().Yaw);

	TArray<FVector> Seals;
	for (const ACataclysmNexusSeal* Seal : Lit)
	{
		if (Seal)
		{
			Seals.Add(Seal->GetActorLocation());
		}
	}
	TArray<FCataclysmVoidFormAsk> Mouths;
	for (const FTeeth& One : TeethOver(Middle, ReachCm, Seals))
	{
		Mouths.Add(MouthInTheFloor(Floor(Boss, One.At), One.WideCm, TeethCm, TeethSeconds, One.LateSeconds));
	}
	ShowAll(Boss, Mouths);
}

void FCataclysmVoidNexusLooks::Roar(FBoss& Boss, FHeld& Held, int32 Phase)
{
	using namespace CataclysmVoidNexusLooksFile;
	const float Size = SizeOf(Boss);
	if (Boss.IsChangingPhase())
	{
		Play(Boss, Roars, Floor(Boss, Boss.GetActorLocation()), 720.0f * Size, Boss.GetActorRotation().Yaw);
	}
	const int32 Shown = Held.PhaseShown;
	Held.PhaseShown = FMath::Max(Shown, Phase);
	USkeletalMeshComponent* const Mesh = Boss.GetMesh();
	if (!Boss.WearsItsOwnBody() || !Mesh)
	{
		return;
	}
	const FVector Core = Boss.GetActorLocation();
	if (Phase >= 2 && Shown < 2)
	{
		// NEW EYES ALL OVER IT, one after the other, each on the outside of the part it grows on, and none as large as the next.
		int32 Index = 0;
		for (const TCHAR* Bone : FCataclysmVoidNexusMoves::NewEyeBones)
		{
			FVector At;
			if (!BoneAt(Boss, Bone, At))
			{
				continue;
			}
			FVector Out = At - Core;
			Out.Z = FMath::Max(Out.Z, 0.0) + 120.0;
			Out = Out.GetSafeNormal();
			FCataclysmVoidFormAsk Eye;
			Eye.Form = EForm::Eye;
			Eye.At = At + Out * (55.0 * Size);
			Eye.Toward = Eye.At + Out * 300.0;
			Eye.SizeCm = (38.0f + 26.0f * Uneven(Index, 10)) * Size;
			Eye.Seconds = 0.0f;
			Eye.LateSeconds = 0.5f + 0.18f * Index;
			FCataclysmModelHold Holds;
			Holds.On = Mesh;
			Holds.Bone = Bone;
			Held.Grown.Add(FCataclysmVoidForms::Show(Boss, {Eye}, Holds));
			++Index;
		}
	}
	FVector Hump;
	if (Phase >= 3 && Shown < 3 && BoneAt(Boss, FCataclysmVoidNexusMoves::BackBone, Hump))
	{
		// A SECOND MOUTH ACROSS ITS BACK, which looks up and behind it.
		FCataclysmVoidFormAsk Mouth;
		Mouth.Form = EForm::Mouth;
		Mouth.At = Hump + FVector::UpVector * (20.0 * Size);
		Mouth.Toward = Mouth.At + (FVector::UpVector - Boss.GetActorForwardVector() * 0.4) * 200.0;
		Mouth.SizeCm = 240.0f * Size;
		Mouth.LengthCm = 80.0f * Size;
		Mouth.Seconds = 0.0f;
		Mouth.LateSeconds = 0.8f;
		Mouth.Shut = 0.3f;
		Mouth.bOutOfABody = true;
		FCataclysmModelHold Holds;
		Holds.On = Mesh;
		Holds.Bone = FCataclysmVoidNexusMoves::BackBone;
		Held.Grown.Add(FCataclysmVoidForms::Show(Boss, {Mouth}, Holds));
	}
}

void FCataclysmVoidNexusLooks::LiftAVoidling(FBoss& Boss, const FVector& OutOf, const AActor& One, float Seconds)
{
	using namespace CataclysmVoidNexusLooksFile;
	const FVector Foot = Floor(Boss, OutOf);
	FVector Aside = Boss.GetActorLocation() - Foot;
	Aside.Z = 0.0;
	FCataclysmVoidFormAsk Arm;
	Arm.Form = EForm::Arm;
	// OUT OF THE SEAL BESIDE IT, on the boss's side, and bent over to its neck.
	Arm.At = Foot + Aside.GetSafeNormal() * 90.0;
	Arm.Toward = FVector(OutOf.X, OutOf.Y, One.GetActorLocation().Z + 40.0);
	Arm.SizeCm = 38.0f;
	Arm.LengthCm = 230.0f;
	Arm.Bend = 2.3f;
	Arm.Seconds = Seconds;
	Arm.bHitsTrue = true;
	FCataclysmVoidForms::Show(Boss, {Arm});
}

void FCataclysmVoidNexusLooks::Die(FBoss& Boss, FHeld& Held, float BodyGoneAfterSeconds)
{
	using namespace CataclysmVoidNexusLooksFile;
	EndAll(Held);
	const float Size = SizeOf(Boss);
	const FVector Feet = Floor(Boss, Boss.GetActorLocation());
	Play(Boss, Dies, Feet, 720.0f * Size, Boss.GetActorRotation().Yaw);

	// A TEAR IS LEFT WHERE ITS MOUTH WAS, upright, once the body has been pulled into it. It stays: that is the way out.
	FCataclysmVoidFormAsk Tear;
	Tear.Form = EForm::Tear;
	Tear.At = Feet + FVector::UpVector * 170.0;
	Tear.Toward = Tear.At + FVector::UpVector * 150.0;
	Tear.SizeCm = 90.0f;
	Tear.LengthCm = 300.0f;
	Tear.Seconds = 0.0f;
	Tear.LateSeconds = BodyGoneAfterSeconds;
	FCataclysmVoidForms::Show(Boss, {Tear});
}

void FCataclysmVoidNexusLooks::EndAll(FHeld& Held)
{
	using namespace CataclysmVoidNexusLooksFile;
	if (Held.Threads.IsValid())
	{
		Held.Threads->BreakIntoDots(ThreadsSnapSeconds);
	}
	Held.Threads.Reset();
	for (FHeld::FChewed& One : Held.Chewed)
	{
		Close(One.Teeth);
		FCataclysmAbominationLooks::LetGo(One.Slime);
	}
	Held.Chewed.Reset();
	for (TWeakObjectPtr<ACataclysmModelLook>& One : Held.Grown)
	{
		Close(One);
	}
	Held.Grown.Reset();
}
