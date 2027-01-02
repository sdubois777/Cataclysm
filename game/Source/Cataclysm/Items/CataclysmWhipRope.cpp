// Copyright Stephen Dubois. All Rights Reserved.

#include "Items/CataclysmWhipRope.h"

#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "Character/CataclysmPlayerFigure.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Data/CataclysmDataRows.h"
#include "Engine/DataTable.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Items/CataclysmItem.h"
#include "Items/CataclysmWeaponMeshes.h"
#include "Materials/MaterialInterface.h"

namespace CataclysmWhipRopeFile
{
	constexpr double GravityCm = 980.0;
	/** What the air takes of its speed. */
	constexpr double AirPerSecond = 4.0;
	/** How much of its weight the floor brakes it with. */
	constexpr double FloorBrakes = 0.6;
	/** How often the distances are put right in one step, and how much shorter than it is made a piece may lie: its slack lies in bends too
	 *  small to draw. */
	constexpr int32 Rounds = 12;
	constexpr double ShortestShare = 0.7;
	/** So close to the floor a point lies on it, and what moves less than this in one step there does not move. */
	constexpr double OnTheFloorCm = 0.3;
	constexpr double RestsBelowCm = 0.03;
	constexpr double FastestCm = 1500.0;
	/** THE HANDLE LEADS the first pieces, each less. IN EVERY STEP, so a little is much: 0.08 for the fourth held half a metre out like a rod. */
	constexpr double HandleLeads[] = {0.25, 0.05, 0.01};
	/** What hangs in the air stays so far from the middle of its holder. The pieces nearest the hand are free: the hand is beside the hip. */
	constexpr double BodyCm = 24.0;
	constexpr int32 FreeOfTheBody = 2;
	constexpr double HangsAboveCm = 8.0;
	/** Further round its holder than this it slips through, until it is less far round than that. */
	constexpr double WoundRadians = 3.6;
	constexpr double FreeRadians = 2.0;
	/** So fast its holder walks, and so fast one that stands turns. */
	constexpr double WalksCm = 60.0;
	constexpr double TurnsRadians = 0.7;
	/** Laid down it lies in soft bends, so far to either side: nobody's lash lies straight as a ruler. */
	constexpr double BendsDegrees = 40.0;
	constexpr double BendsEachPiece = 0.42;

	/** The hand went further than this in one picture: a blink, a stair or a load. And a floor that is so much higher or lower is another. */
	constexpr double JumpCm = 250.0;
	constexpr double OtherFloorCm = 60.0;
	/** So long in the air and so far is a leap. */
	constexpr double LeapSeconds = 0.2;
	constexpr double LeapCm = 150.0;

	/** The slot of the lash in the model; the handle's is before it. */
	constexpr int32 LashSlot = 1;
	/** The handle's bone comes first, then one at the beginning of each piece. */
	constexpr int32 Bones = 1 + FCataclysmWhipRope::Pieces;

	using EMoment = ECataclysmVisualMoment;

	/** What the hand's lash does while a skill shows this moment. */
	enum class EDoes : uint8
	{
		/** Not drawn for so many seconds: the skill draws a lash of its own. */
		Away,
		/** Not drawn for as long as the blow says it takes, and so many seconds more. */
		AwayAsLongAsItTakes,
		/** Not drawn as long as that is seen. */
		AwayWhileSeen,
		/** Makes the blow itself: the skill draws none. */
		Shoots,
		/** Laid down anew: the holder comes up somewhere else. */
		LaidAnew,
	};

	struct FBlow
	{
		const TCHAR* SkillRow;
		EMoment Moment;
		EDoes Does;
		float Seconds = 0.0f;
	};

	/**
	 * WHICH BLOWS OF THE WHIP DRAW A LASH, read out of what each skill shows (`CataclysmSkillVisualsDemonic.cpp`, `...WarCunning.cpp`,
	 * `...Void.cpp`, `...DeathWhip.cpp`) with how long its lash is SEEN: read off films of 90 pictures a second (basic attacks of Demonic and Void)
	 * and of 30 (Death), the others from the life their effect is made with. NEVER LONGER, or no lash at all is seen for a while. A moment that is
	 * not here leaves the rope alone: arms that come out of the floor, a trap that strikes, a chain between two enemies. A blow whose skill has no look
	 * of its own comes by `OnPlainBlow`.
	 */
	constexpr FBlow BlowsOf[] = {
		{TEXT("Demonic_Whip_Basic"), EMoment::Way, EDoes::Away, 0.13f},
		{TEXT("Demonic_Whip_Support"), EMoment::ThrownOut, EDoes::Away, 0.18f},
		{TEXT("Demonic_Whip_Heavy"), EMoment::Way, EDoes::Away, 0.26f},
		{TEXT("Demonic_Whip_Ultimate"), EMoment::Way, EDoes::Shoots},
		{TEXT("Demonic_Whip_Ultimate"), EMoment::Dragged, EDoes::Away, 0.33f},
		{TEXT("Demonic_Whip_Movement"), EMoment::Leave, EDoes::Away, 0.3f},
		{TEXT("Demonic_Whip_Movement"), EMoment::Dragged, EDoes::Away, 0.33f},
		{TEXT("Demonic_Whip_Special"), EMoment::Flight, EDoes::AwayWhileSeen},

		// WAR'S OWN LASH IS THE SAME LEATHER, and so thin and short that hardly a picture of a film shows it: the hand's makes the blow.
		{TEXT("War_Whip_Basic"), EMoment::Way, EDoes::Shoots},
		{TEXT("War_Whip_Support"), EMoment::Cast, EDoes::Shoots},
		{TEXT("War_Whip_Heavy"), EMoment::Way, EDoes::Shoots},
		{TEXT("War_Whip_Ultimate"), EMoment::While, EDoes::AwayWhileSeen},
		{TEXT("War_Whip_Movement"), EMoment::Swung, EDoes::AwayAsLongAsItTakes},

		{TEXT("Void_Whip_Basic"), EMoment::Way, EDoes::Away, 0.24f},
		{TEXT("Void_Whip_Heavy"), EMoment::Way, EDoes::Away, 0.24f},
		{TEXT("Void_Whip_Movement"), EMoment::Arrive, EDoes::LaidAnew},
		{TEXT("Void_Whip_Special"), EMoment::Arrive, EDoes::Shoots},

		{TEXT("Death_Whip_Basic"), EMoment::Way, EDoes::Away, 0.57f},
		// NOT DEATH GRIP: its hand of bone hangs from the LEFT hand for six seconds, and the lash in the right one goes on dragging.
		{TEXT("Death_Whip_Heavy"), EMoment::Way, EDoes::Away, 0.57f},
		{TEXT("Death_Whip_Heavy"), EMoment::Step, EDoes::Away, 0.84f},
		{TEXT("Death_Whip_Ultimate"), EMoment::Way, EDoes::Away, 1.5f},
		{TEXT("Death_Whip_Ultimate"), EMoment::Fester, EDoes::Away, 3.0f},
		{TEXT("Death_Whip_Movement"), EMoment::Dragged, EDoes::Away, 1.2f},
		{TEXT("Death_Whip_Special"), EMoment::Flight, EDoes::AwayWhileSeen},
		{TEXT("Death_Whip_Special"), EMoment::Hit, EDoes::Away, 1.2f},
		{TEXT("Death_Whip_Special"), EMoment::AllRound, EDoes::Away, 1.1f},
	};

	const FBlow* Find(FName SkillRow, EMoment Moment)
	{
		// MADE ONCE: this is asked for every moment of every skill in the game.
		static const TMap<TPair<FName, EMoment>, const FBlow*> All = []()
		{
			TMap<TPair<FName, EMoment>, const FBlow*> Made;
			for (const FBlow& One : BlowsOf)
			{
				Made.Add({FName(One.SkillRow), One.Moment}, &One);
			}
			return Made;
		}();
		const FBlow* const* Found = All.Find({SkillRow, Moment});
		return Found ? *Found : nullptr;
	}

	/** Level, or this when it points straight up. */
	FVector Level(const FVector& Way, const FVector& Else)
	{
		const FVector Flat = Way.GetSafeNormal2D();
		return Flat.IsNearlyZero() ? Else : Flat;
	}

	/** A blow goes across at the height of the hand, a little down, so that its end is at an enemy's waist. */
	FVector AtAWaist(const FVector& Along)
	{
		return Along * 6.0 - FVector::UpVector;
	}
}

// ---------------------------------------------------------------- the rope

double FCataclysmWhipRope::HalfThickAt(int32 Point)
{
	// AS `tools/models/whip_model.py` MAKES IT: 4.6 cm at the ring, 7 cm a hand's breadth further, 3 cm where the tail begins.
	constexpr double SwellsCm = 22.0;
	constexpr double TailAtCm = LengthCm - 25.0;
	const double Cm = Point * PieceCm;
	return Cm < SwellsCm ? FMath::Lerp(2.3, 3.5, Cm / SwellsCm) : FMath::Lerp(3.5, 1.5, FMath::Min((Cm - SwellsCm) / (TailAtCm - SwellsCm), 1.0));
}

void FCataclysmWhipRope::LayDown(FPoints& Points, const FVector& Hand, const FVector& Along, double FloorZ)
{
	const FVector Down = (Along * 0.5 - FVector::UpVector).GetSafeNormal();
	Points[0] = Hand;
	for (int32 Index = 1; Index <= Pieces; ++Index)
	{
		const double Floor = FloorZ + HalfThickAt(Index);
		FVector Point = Points[Index - 1] + Down * PieceCm;
		if (Point.Z < Floor)
		{
			const double Up = FMath::Max(Points[Index - 1].Z - Floor, 0.0);
			const double Turned = FMath::DegreesToRadians(CataclysmWhipRopeFile::BendsDegrees) * FMath::Sin(Index * CataclysmWhipRopeFile::BendsEachPiece);
			const FVector Way = Along * FMath::Cos(Turned) + FVector(-Along.Y, Along.X, 0.0) * FMath::Sin(Turned);
			Point = Points[Index - 1] + Way * FMath::Sqrt(FMath::Max(FMath::Square(PieceCm) - FMath::Square(Up), 0.0));
			Point.Z = Floor;
		}
		Points[Index] = Point;
	}
}

void FCataclysmWhipRope::Lay(const FVector& Hand, const FVector& HandleWay, const FVector& Behind, double FloorZ)
{
	BeginAt(Hand);
	LayDown(At, Hand, CataclysmWhipRopeFile::Level(Behind, FVector::BackwardVector), FloorZ);
	for (int32 Settling = 0; Settling < Settles; ++Settling)
	{
		Step(Hand, HandleWay, FloorZ);
	}
}

void FCataclysmWhipRope::FallFrom(const FVector& Hand, const FVector& Toward, double ReachCm, double FloorZ)
{
	BeginAt(Hand);
	Shoot(Toward, ReachCm);
	ShotSeconds = OutSeconds + HeldSeconds;
	for (int32 Index = 0; Index <= Pieces; ++Index)
	{
		At[Index] = Hand + ShotToward * (ShotCm * Index / Pieces);
	}
	Hold(At, FloorZ);
}

void FCataclysmWhipRope::BeginAt(const FVector& Hand)
{
	Speed = FPoints(InPlace, FVector::ZeroVector);
	LastHand = Hand;
	LastBody = Body.Get(FVector::ZeroVector);
	LastMiddle = Hand + LastBody;
	bGoesRound = Body.IsSet();
	bWound = false;
	LeftSeconds = 0.0;
	ShotSeconds = -1.0;
	DrawnOut = 1.0;
}

void FCataclysmWhipRope::Hold(FPoints& Points, double FloorZ) const
{
	const double Longest = PieceCm * DrawnOut;
	for (int32 Index = 1; Index <= Pieces; ++Index)
	{
		FVector& Point = Points[Index];
		const FVector& Before = Points[Index - 1];
		const FVector Along = Point - Before;
		if (const double Long = Along.Size(); Long > Longest)
		{
			Point = Before + Along * (Longest / Long);
		}
		if (const double Floor = FloorZ + HalfThickAt(Index); Point.Z < Floor)
		{
			const double Up = FMath::Max(Before.Z - Floor, 0.0);
			const double Far = FMath::Sqrt(FMath::Max(FMath::Square(Longest) - FMath::Square(Up), 0.0));
			const FVector Flat(Point.X - Before.X, Point.Y - Before.Y, 0.0);
			const double Is = Flat.Size();
			const double Share = Is > Far ? Far / Is : 1.0;
			Point = FVector(Before.X + Flat.X * Share, Before.Y + Flat.Y * Share, Floor);
		}
	}
}

void FCataclysmWhipRope::Step(const FVector& Hand, const FVector& HandleWay, double FloorZ)
{
	using namespace CataclysmWhipRopeFile;
	constexpr double Dt = StepSeconds;
	static const double Air = FMath::Exp(-AirPerSecond * Dt);
	const FPoints Was = At;
	bool bOnTheFloor[Pieces + 1];
	double Moves[Pieces + 1];
	double Floor[Pieces + 1];
	for (int32 Index = 0; Index <= Pieces; ++Index)
	{
		Floor[Index] = FloorZ + HalfThickAt(Index);
		bOnTheFloor[Index] = Index > 0 && Was[Index].Z <= Floor[Index] + OnTheFloorCm;
		Moves[Index] = Index == 0 ? 0.0 : bOnTheFloor[Index] ? 0.35 : 1.0;
	}
	for (int32 Index = 1; Index <= Pieces; ++Index)
	{
		FVector& Goes = Speed[Index];
		if (bOnTheFloor[Index])
		{
			// PULLED IT SLIDES AND THE FLOOR BRAKES IT; WHAT NOBODY PULLS STOPS.
			const double Fast = Goes.Size2D();
			const bool bPulled = FVector::DistSquared(Was[Index], Was[Index - 1]) > FMath::Square(0.98 * PieceCm);
			const double Keeps = bPulled ? FMath::Max(Fast - FloorBrakes * GravityCm * Dt, 0.0) / FMath::Max(Fast, 1e-6) : 0.6;
			Goes.X *= Keeps;
			Goes.Y *= Keeps;
		}
		Goes.Z -= GravityCm * Dt;
		Goes *= Air;
		At[Index] = Was[Index] + Goes * Dt;
	}
	At[0] = Hand;
	for (int32 Index = 1; Index <= UE_ARRAY_COUNT(HandleLeads); ++Index)
	{
		const FVector Along = At[Index] - At[Index - 1];
		const double Leads = HandleLeads[Index - 1];
		At[Index] = At[Index - 1] + (Along.GetSafeNormal() * (1.0 - Leads) + HandleWay * Leads).GetSafeNormal() * FMath::Max(Along.Size(), 1e-3);
	}
	for (int32 Index = 2; Index < Pieces; ++Index)
	{
		if (At[Index].Z > Floor[Index] + 1.0)
		{
			At[Index] += ((At[Index - 1] + At[Index + 1]) * 0.5 - At[Index]) * 0.12;
		}
	}
	for (int32 Round = 0; Round < Rounds; ++Round)
	{
		for (int32 Index = 1; Index <= Pieces; ++Index)
		{
			const FVector Along = At[Index] - At[Index - 1];
			const double Long = Along.Size();
			const double Should = Long > PieceCm ? PieceCm : Long < ShortestShare * PieceCm ? ShortestShare * PieceCm : Long;
			if (Should != Long)
			{
				const FVector Off = Along * ((Long - Should) / FMath::Max(Long, 1e-3) / (Moves[Index] + Moves[Index - 1]));
				At[Index] -= Off * Moves[Index];
				At[Index - 1] += Off * Moves[Index - 1];
			}
		}
		for (int32 Index = 1; Index <= Pieces; ++Index)
		{
			At[Index].Z = FMath::Max(At[Index].Z, Floor[Index]);
			if (bGoesRound && !bWound && Index > FreeOfTheBody && At[Index].Z > Floor[Index] + HangsAboveCm)
			{
				const FVector Middle = Hand + *Body;
				const FVector Off(At[Index].X - Middle.X, At[Index].Y - Middle.Y, 0.0);
				if (const double Far = Off.Size(); Far < BodyCm && Far > 0.1)
				{
					At[Index] += Off * ((BodyCm - Far) / Far);
				}
			}
		}
	}
	Hold(At, FloorZ);
	for (int32 Index = 1; Index <= Pieces; ++Index)
	{
		const FVector Moved = At[Index] - Was[Index];
		if (bOnTheFloor[Index] && Moved.SizeSquared() < FMath::Square(RestsBelowCm))
		{
			At[Index] = Was[Index];
			Speed[Index] = FVector::ZeroVector;
			continue;
		}
		Speed[Index] = (Moved / Dt).GetClampedToMaxSize(FastestCm);
		if (At[Index].Z <= Floor[Index] + OnTheFloorCm)
		{
			Speed[Index].Z = 0.0;
		}
	}
	// WHAT RESTED WHERE IT WAS MAY BE TOO FAR FROM WHAT DID NOT.
	Hold(At, FloorZ);
}

void FCataclysmWhipRope::Shoot(const FVector& Toward, double ReachCm)
{
	ShotToward = Toward.IsNearlyZero() ? FVector::ForwardVector : Toward.GetSafeNormal();
	// SHORTER THAN SO IT CANNOT LIE STRAIGHT.
	ShotCm = FMath::Clamp(ReachCm, LengthCm * CataclysmWhipRopeFile::ShortestShare, LengthCm * DrawnOutAtMost);
	DrawnOut = FMath::Max(ShotCm / LengthCm, 1.0);
	ShotFrom = At;
	ShotSeconds = 0.0;
}

void FCataclysmWhipRope::StepOfAShot(const FVector& Hand, const FVector& HandleWay, double FloorZ)
{
	ShotSeconds += StepSeconds;
	const double Falling = ShotSeconds - OutSeconds - HeldSeconds;
	FPoints Fallen;
	double Share = 0.0;
	if (Falling > 0.0)
	{
		LayDown(Fallen, Hand, CataclysmWhipRopeFile::Level(ShotToward, FVector::ForwardVector), FloorZ);
		Share = FMath::Pow(FMath::Min(Falling / FallsSeconds, 1.0), 1.5);
		DrawnOut = FMath::Lerp(FMath::Max(ShotCm / LengthCm, 1.0), 1.0, Share);
	}
	for (int32 Index = 0; Index <= Pieces; ++Index)
	{
		const double Along = static_cast<double>(Index) / Pieces;
		const FVector Straight = Hand + ShotToward * (ShotCm * Along);
		if (Falling > 0.0)
		{
			At[Index] = FMath::Lerp(Straight, Fallen[Index], Share);
		}
		else
		{
			// IT RUNS OUT FROM THE HAND: the end leaves the floor last.
			const double Out = FMath::Clamp(ShotSeconds / OutSeconds * 1.6 - Along * 0.6, 0.0, 1.0);
			At[Index] = FMath::Lerp(ShotFrom[Index], Straight, FMath::SmoothStep(0.0, 1.0, Out));
		}
	}
	At[0] = Hand;
	Hold(At, FloorZ);
	if (Falling >= FallsSeconds)
	{
		ShotSeconds = -1.0;
		DrawnOut = 1.0;
		Speed = FPoints(InPlace, FVector::ZeroVector);
	}
}

double FCataclysmWhipRope::WoundBy(const FVector& Middle) const
{
	double All = 0.0;
	for (int32 Index = 1; Index <= Pieces; ++Index)
	{
		const FVector A = At[Index - 1] - Middle;
		const FVector B = At[Index] - Middle;
		All += FMath::Atan2(A.X * B.Y - A.Y * B.X, A.X * B.X + A.Y * B.Y);
	}
	return FMath::Abs(All);
}

void FCataclysmWhipRope::SeeHowItGoesRound(const FVector& Hand, double Seconds)
{
	using namespace CataclysmWhipRopeFile;
	if (!Body)
	{
		return;
	}
	const FVector Middle = Hand + *Body;
	const double Turned = FMath::Abs(FMath::Atan2(LastBody.X * Body->Y - LastBody.Y * Body->X, LastBody.X * Body->X + LastBody.Y * Body->Y));
	if ((Middle - LastMiddle).Size2D() > WalksCm * Seconds)
	{
		bGoesRound = true;
	}
	else if (Turned > TurnsRadians * Seconds)
	{
		bGoesRound = false;
	}
	LastMiddle = Middle;
	LastBody = *Body;
	bWound = bGoesRound && WoundBy(Middle) > (bWound ? FreeRadians : WoundRadians);
}

void FCataclysmWhipRope::Advance(const FVector& Hand, const FVector& HandleWay, double FloorZ, double Seconds)
{
	LeftSeconds += FMath::Clamp(Seconds, 0.0, LongestPictureSeconds);
	const int32 Steps = static_cast<int32>(LeftSeconds / StepSeconds + 1e-6);
	if (Steps == 0)
	{
		return;
	}
	// WHERE THE HAND WAS AT EACH STEP'S OWN TIME, so that short and long pictures move it alike. What is left over is drawn by `Seen`.
	const double AllSeconds = LeftSeconds;
	SeeHowItGoesRound(Hand, AllSeconds);
	LeftSeconds = FMath::Max(LeftSeconds - Steps * StepSeconds, 0.0);
	const FVector From = LastHand;
	for (int32 Index = 1; Index <= Steps; ++Index)
	{
		const FVector Now = FMath::Lerp(From, Hand, FMath::Min(Index * StepSeconds / AllSeconds, 1.0));
		LastHand = Now;
		if (IsShooting())
		{
			StepOfAShot(Now, HandleWay, FloorZ);
		}
		else
		{
			Step(Now, HandleWay, FloorZ);
		}
	}
}

TStaticArray<FVector, FCataclysmWhipRope::Pieces + 1> FCataclysmWhipRope::Seen(const FVector& Hand, double FloorZ) const
{
	FPoints Points = At;
	Points[0] = Hand;
	Hold(Points, FloorZ);
	return Points;
}

// ---------------------------------------------------------------- the whip in a hand

const FName UCataclysmWhipRopeComponent::Base(TEXT("Weapon_Whip"));

FString UCataclysmWhipRopeComponent::MeshPathFor(FName WornBase)
{
	FString Path = IsAWhip(WornBase) ? UCataclysmWeaponMeshes::AssetPathFor(UCataclysmWeaponMeshes::LoadTable(), WornBase) : FString();
	Path.ReplaceInline(TEXT("SM_Weapon_"), TEXT("SK_Weapon_"), ESearchCase::CaseSensitive);
	return Path;
}

TArray<FString> UCataclysmWhipRopeComponent::MeshPaths()
{
	TArray<FString> Paths;
	if (const UDataTable* const Table = UCataclysmWeaponMeshes::LoadTable())
	{
		for (const FName& Each : Table->GetRowNames())
		{
			if (const FString Path = MeshPathFor(Each); !Path.IsEmpty())
			{
				Paths.AddUnique(Path);
			}
		}
	}
	return Paths;
}

bool UCataclysmWhipRopeComponent::IsAWhip(FName WornBase)
{
	if (WornBase == Base)
	{
		return true;
	}
	// BY ITS WEAPON TYPE, read off the Whip's own row, so a whip base added to the design drags without a line here.
	const UDataTable* Bases = UCataclysmItemModifiers::LoadBaseTable();
	const FCataclysmItemBaseRow* Whip = Bases ? Bases->FindRow<FCataclysmItemBaseRow>(Base, TEXT("IsAWhip"), /*bWarnIfMissing=*/false) : nullptr;
	const FCataclysmItemBaseRow* Worn = Bases ? Bases->FindRow<FCataclysmItemBaseRow>(WornBase, TEXT("IsAWhip"), /*bWarnIfMissing=*/false) : nullptr;
	return Whip && Worn && !Whip->WeaponType.IsEmpty() && Worn->WeaponType.Equals(Whip->WeaponType, ESearchCase::IgnoreCase);
}

UCataclysmWhipRopeComponent::UCataclysmWhipRopeComponent(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
	// AFTER THE BODY HAS MOVED ITS HAND.
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetGenerateOverlapEvents(false);
}

UCataclysmWhipRopeComponent* UCataclysmWhipRopeComponent::In(const UStaticMeshComponent* Hand)
{
	if (Hand)
	{
		for (USceneComponent* Child : Hand->GetAttachChildren())
		{
			if (UCataclysmWhipRopeComponent* const Whip = Cast<UCataclysmWhipRopeComponent>(Child); IsValid(Whip))
			{
				return Whip;
			}
		}
	}
	return nullptr;
}

void UCataclysmWhipRopeComponent::Dress(UStaticMeshComponent& Hand, FName WornBase)
{
	AActor* const Holder = Hand.GetOwner();
	UCataclysmWhipRopeComponent* Whip = In(&Hand);
	const FString Path = Holder && Holder->GetWorld() ? MeshPathFor(WornBase) : FString();
	USkeletalMesh* const Model = Path.IsEmpty() ? nullptr : Cast<USkeletalMesh>(FSoftObjectPath(Path).TryLoad());
	const bool bRope = Model && Model->GetRefSkeleton().GetNum() == CataclysmWhipRopeFile::Bones;
	// ANOTHER WHIP IS ANOTHER ROPE, laid down anew.
	if (Whip && (!bRope || Whip->GetSkinnedAsset() != Model))
	{
		Whip->DestroyComponent();
		Whip = nullptr;
	}
	if (!Whip && bRope)
	{
		Whip = NewObject<UCataclysmWhipRopeComponent>(Holder);
		Whip->SetupAttachment(&Hand);
		Whip->SetSkinnedAssetAndUpdate(Model);
		// AS THE HAND IS SEEN NOW: one that has thrown its weapon is empty until the throw is over.
		Whip->SetVisibility(Hand.GetVisibleFlag());
		Whip->SetHiddenInGame(Hand.bHiddenInGame);
		Whip->RegisterComponent();
		if (USceneComponent* const Body = Hand.GetAttachParent())
		{
			Whip->AddTickPrerequisiteComponent(Body);
		}
	}
	// AS WELL KEPT AS THE COIL, which the hand was told before this.
	if (Whip)
	{
		CataclysmPlayerFigure::KeptLike(*Whip, Hand);
	}
	// NOT DRAWN AND STILL THERE. Hidden, it would count as no weapon in the hand for every skill that asks.
	Hand.SetRenderInMainPass(!bRope);
	Hand.SetRenderInDepthPass(!bRope);
	Hand.SetCastShadow(!bRope);
}

UCataclysmWhipRopeComponent* UCataclysmWhipRopeComponent::Striking(const AActor& User, bool bLeft)
{
	UCataclysmWhipRopeComponent* Only = nullptr;
	for (UActorComponent* const One : User.GetComponents())
	{
		UCataclysmWhipRopeComponent* const Whip = Cast<UCataclysmWhipRopeComponent>(One);
		if (!IsValid(Whip) || !Whip->GetAttachParent())
		{
			continue;
		}
		const bool bInTheLeft = Whip->GetAttachParent()->GetAttachSocketName().ToString().EndsWith(TEXT("_L"));
		if (bInTheLeft == bLeft)
		{
			return Whip;
		}
		Only = Whip;
	}
	return Only;
}

void UCataclysmWhipRopeComponent::OnMoment(const AActor& User, FName SkillRow, ECataclysmVisualMoment Moment, const FCataclysmVisualPlace& Place)
{
	using namespace CataclysmWhipRopeFile;
	const FBlow* const Blow = Place.bFromADevice || Place.bFromACopy ? nullptr : Find(SkillRow, Moment);
	UCataclysmWhipRopeComponent* const Whip = Blow ? Striking(User, Place.bMirrored) : nullptr;
	if (!Whip)
	{
		return;
	}
	// WHAT IS HAULED GOES TOWARD THE USER, and the lash comes back where it was: toward the place the enemy was taken from.
	const bool bHauls = Moment == ECataclysmVisualMoment::Dragged || Moment == ECataclysmVisualMoment::Fester;
	const FVector Toward = bHauls ? Place.At - User.GetActorLocation() : Place.Toward - Place.At;
	const float ReachCm = Place.RadiusCm > 0.0f ? Place.RadiusCm : static_cast<float>(Toward.Size2D());
	switch (Blow->Does)
	{
	case EDoes::Away:
		Whip->HideFor(Blow->Seconds, Toward, ReachCm);
		break;
	case EDoes::AwayAsLongAsItTakes:
		Whip->HideFor(Place.Seconds + Blow->Seconds, Toward, ReachCm);
		break;
	case EDoes::Shoots:
		OnPlainBlow(User, Toward.IsNearlyZero() ? Place.At - User.GetActorLocation() : Toward, ReachCm, Place.bMirrored);
		break;
	case EDoes::LaidAnew:
		Whip->bLaid = false;
		Whip->bElsewhere = true;
		Whip->LastBlow = FVector::ZeroVector;
		break;
	case EDoes::AwayWhileSeen:
		// ASKED BY `OnLasting`.
		break;
	}
}

void UCataclysmWhipRopeComponent::OnLasting(const AActor& User, FName SkillRow, ECataclysmVisualMoment Moment,
											const TArray<TWeakObjectPtr<UObject>>& Shown, bool bFromADevice)
{
	using namespace CataclysmWhipRopeFile;
	const FBlow* const Blow = bFromADevice || !FCataclysmSkillVisuals::IsAnySeen(Shown) ? nullptr : Find(SkillRow, Moment);
	UCataclysmWhipRopeComponent* const Whip = Blow && Blow->Does == EDoes::AwayWhileSeen ? Striking(User, /*bLeft=*/false) : nullptr;
	if (Whip)
	{
		Whip->HiddenWhile.Append(Shown);
		Whip->HideFor(0.0f, FVector::ZeroVector, 0.0f);
	}
}

void UCataclysmWhipRopeComponent::OnPlainBlow(const AActor& User, const FVector& Toward, float ReachCm, bool bLeft)
{
	UCataclysmWhipRopeComponent* const Whip = Striking(User, bLeft);
	// A LASH OF THE SKILL'S OWN IS SEEN: that is the one.
	if (!Whip || !Whip->bLashSeen)
	{
		return;
	}
	const FVector Along = CataclysmWhipRopeFile::Level(Toward, User.GetActorForwardVector());
	Whip->Lash.Shoot(CataclysmWhipRopeFile::AtAWaist(Along), ReachCm);
	Whip->LastBlow = Along;
}

void UCataclysmWhipRopeComponent::HideFor(float Seconds, const FVector& Toward, float ReachCm)
{
	if (const UWorld* const World = GetWorld())
	{
		HiddenUntil = FMath::Max(HiddenUntil, World->GetTimeSeconds() + Seconds);
	}
	LastReachCm = ReachCm;
	LastBlow = Toward.GetSafeNormal2D();
	ShowLash(false);
}

void UCataclysmWhipRopeComponent::ShowLash(bool bShown)
{
	if (bLashSeen == bShown)
	{
		return;
	}
	bLashSeen = bShown;
	// THE HANDLE STAYS IN THE HAND.
	ShowMaterialSection(CataclysmWhipRopeFile::LashSlot, CataclysmWhipRopeFile::LashSlot, bShown, /*LODIndex=*/0);
}

double UCataclysmWhipRopeComponent::FloorZ()
{
	const AActor* const Holder = GetOwner();
	const double Feet = Holder->GetActorLocation().Z - Holder->GetSimpleCollisionHalfHeight();
	const ACharacter* const Walks = Cast<ACharacter>(Holder);
	const UCharacterMovementComponent* const Movement = Walks ? Walks->GetCharacterMovement() : nullptr;
	// IN A LEAP THE FLOOR STAYS WHERE IT WAS.
	if (!KnownFloor || !Movement || Movement->IsMovingOnGround() || Feet < *KnownFloor)
	{
		KnownFloor = Feet;
	}
	return *KnownFloor;
}

void UCataclysmWhipRopeComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	using namespace CataclysmWhipRopeFile;
	const AActor* const Holder = GetOwner();
	if (Holder && GetSkinnedAsset())
	{
		if (AtRest.Num() != Bones)
		{
			const FReferenceSkeleton& Skeleton = GetSkinnedAsset()->GetRefSkeleton();
			AtRest = Skeleton.GetRefBonePose();
			for (int32 Bone = 1; Bone < AtRest.Num(); ++Bone)
			{
				AtRest[Bone] = AtRest[Bone] * AtRest[Skeleton.GetParentIndex(Bone)];
			}
		}
		const FTransform& Here = GetComponentTransform();
		const FVector Hand = Here.TransformPosition(AtRest[1].GetLocation());
		const FVector HandleWay = Here.TransformVectorNoScale(FVector::UpVector);

		const TOptional<double> FloorBefore = KnownFloor;
		const double Floor = FloorZ();
		const UPawnMovementComponent* const Movement = Holder->FindComponentByClass<UPawnMovementComponent>();
		const bool bInTheAir = Movement && Movement->IsFalling();
		bool bLeapt = false;
		if (bInTheAir)
		{
			LeftTheFloorAt = InTheAirSeconds == 0.0 ? Hand : LeftTheFloorAt;
			InTheAirSeconds += DeltaTime;
		}
		else
		{
			bLeapt = InTheAirSeconds > LeapSeconds && FVector::DistSquared2D(LeftTheFloorAt, Hand) > FMath::Square(LeapCm);
			InTheAirSeconds = 0.0;
		}

		const bool bJumped = (Laid > 0 && FVector::DistSquared(HandBefore, Hand) > FMath::Square(JumpCm)) || bLeapt
			|| (FloorBefore && FMath::Abs(*FloorBefore - Floor) > OtherFloorCm);
		bElsewhere |= bJumped;
		const double Now = GetWorld()->GetTimeSeconds();
		if (!bLashSeen)
		{
			if (!HiddenWhile.IsEmpty() && !FCataclysmSkillVisuals::IsAnySeen(HiddenWhile))
			{
				HiddenWhile.Reset();
			}
			if (Now >= HiddenUntil && HiddenWhile.IsEmpty())
			{
				ShowLash(true);
				// OUT ALONG THE BLOW, as the skill's own lash was, and it falls from there.
				bLaid = false;
			}
		}
		else if (bLaid && bJumped)
		{
			bLaid = false;
			LastBlow = FVector::ZeroVector;
		}
		Lash.HangsBeside(Holder->GetActorLocation() - Hand);
		if (!bLaid)
		{
			if (bElsewhere)
			{
				Lash.Lay(Hand, HandleWay, LastBlow.IsNearlyZero() ? -Holder->GetActorForwardVector() : LastBlow, Floor);
			}
			else
			{
				Lash.FallFrom(Hand, AtAWaist(Level(LastBlow, Holder->GetActorForwardVector())), LastReachCm > 0.0 ? LastReachCm : FCataclysmWhipRope::LengthCm, Floor);
			}
			bLaid = true;
			bElsewhere = false;
			++Laid;
		}
		else if (bLashSeen)
		{
			Lash.Advance(Hand, HandleWay, Floor, DeltaTime);
		}
		HandBefore = Hand;
		Pose(Hand, Floor);
	}
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
}

void UCataclysmWhipRopeComponent::Pose(const FVector& Hand, double Floor)
{
	using namespace CataclysmWhipRopeFile;
	if (BoneSpaceTransforms.Num() != Bones)
	{
		return;
	}
	const FTransform& Here = GetComponentTransform();
	const TStaticArray<FVector, FCataclysmWhipRope::Pieces + 1> Points = Lash.Seen(Hand, Floor);
	SeenIn = FBox(Points.GetData(), Points.Num()).ExpandBy(20.0);
	BoneSpaceTransforms[0] = AtRest[0];
	FTransform Before = AtRest[0];
	FVector Way = FVector::UpVector;
	// TURNED FROM ONE PIECE TO THE NEXT AS LITTLE AS CAN BE, so that the braid does not twist.
	FQuat Turn = FQuat::Identity;
	for (int32 Bone = 1; Bone < Bones; ++Bone)
	{
		const FVector At = Here.InverseTransformPosition(Points[Bone - 1]);
		const FVector Next = (Here.InverseTransformPosition(Points[Bone]) - At).GetSafeNormal();
		if (!Next.IsNearlyZero())
		{
			Turn = (FQuat::FindBetweenNormals(Way, Next) * Turn).GetNormalized();
			Way = Next;
		}
		const FTransform Mine(Turn * AtRest[Bone].GetRotation(), At, AtRest[Bone].GetScale3D());
		BoneSpaceTransforms[Bone] = Mine.GetRelativeTransform(Before);
		Before = Mine;
	}
	MarkRefreshTransformDirty();
}

FBoxSphereBounds UCataclysmWhipRopeComponent::CalcBounds(const FTransform& LocalToWorld) const
{
	// THE LASH LIES FAR FROM THE HAND, and the engine asks this before it draws anything. In the first picture nothing is laid yet.
	return SeenIn.IsValid ? FBoxSphereBounds(SeenIn) : Super::CalcBounds(LocalToWorld);
}
