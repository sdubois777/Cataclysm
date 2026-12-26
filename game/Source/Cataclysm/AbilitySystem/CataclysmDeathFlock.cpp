// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmDeathFlock.h"

#include "AbilitySystem/CataclysmDeathLookParts.h"
#include "AbilitySystem/CataclysmDeathSign.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "Character/CataclysmBodySlide.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace CataclysmDeathFlockFile
{
	using ESign = ECataclysmDeathSign;

	/** `CROWS` in `tools/generate_death_signs.py`: how far the beat is, how much of it is gliding, how far the wings are folded. */
	const FName Flies(TEXT("Flies"));
	/** The game asks for this name of this skill never: it is where `CataclysmSkillVisualsDeathCrossbow.cpp` keeps what flies off as a crow strikes. */
	constexpr ECataclysmVisualMoment CrowStrikes = ECataclysmVisualMoment::Ploughed;

	/** OFTENER THAN A FRAME, so that a crow is carried in every one of them. What comes twice in a frame does nothing. */
	constexpr float AsksEverySeconds = 1.0f / 120.0f;
	/** One beat of the wings, as its maker made it (`tools/models/death_crow_turns.json`). */
	constexpr float BeatSeconds = 0.36f;
	constexpr float ClimbsSeconds = 0.85f;
	constexpr float WheelsSeconds = 0.55f;
	constexpr float WheelTurns = 1.4f;
	constexpr double GravityCm = 980.0;

	enum class EFlight : uint8
	{
		Circles,
		Dives,
		/** To its place in the circle, from wherever it is. */
		Climbs,
		Wheels,
		Leaves,
	};

	struct FCrow
	{
		TWeakObjectPtr<UStaticMeshComponent> Body;
		TWeakObjectPtr<UMaterialInstanceDynamic> Paint;
		int32 Which = 0;
		EFlight Flight = EFlight::Climbs;
		/** When this flight began, or will. */
		double Since = 0.0;
		float Lasts = ClimbsSeconds;
		FVector From = FVector::ZeroVector;
		FVector FromSpeed = FVector::ZeroVector;
		FVector At = FVector::ZeroVector;
		FVector Speed = FVector::ForwardVector;
		double Yaw = 0.0;
		double Bank = 0.0;
		float Beat = 0.0f;
		float Glides = 0.0f;
		float Folds = 0.0f;
		TWeakObjectPtr<const AActor> Prey;
		FVector PreyAt = FVector::ZeroVector;
	};

	struct FFlock
	{
		TArray<FCrow> Crows;
		TWeakObjectPtr<const AActor> User;
		TWeakObjectPtr<ACataclysmDeathShown> HeldBy;
		FName SkillRow;
		FVector Middle = FVector::ZeroVector;
		/** What they circle over: the enemy they hunt, or the user. As high as the user's middle. */
		FVector Over = FVector::ZeroVector;
		TWeakObjectPtr<const AActor> Hunted;
		double LooksAgainAt = 0.0;
		double Last = 0.0;
		float WheelCm = 0.0f;
		/** One that came for a single dive has no circle to go back to. */
		bool bStays = true;
	};
	/** AS LONG AS THE GAME. Those of users that are gone are dropped as the next flock comes. */
	TMap<TWeakObjectPtr<const AActor>, TSharedPtr<FFlock>> Flocks;

	/** An uneven share from 0 to 1, always the same for one crow. */
	double Uneven(int32 Which, double Step)
	{
		return FMath::Frac(0.37 + Which * Step);
	}

	/** The nearest enemy, for as long as it is one and near. They glide over to another. */
	void Hunt(FFlock& Flock, double Now, double Seconds)
	{
		constexpr float SeesCm = 900.0f;
		constexpr double LooksEverySeconds = 0.4;
		const AActor* User = Flock.User.Get();
		const bool bFirst = Flock.LooksAgainAt <= 0.0;
		if (User && Now >= Flock.LooksAgainAt)
		{
			Flock.LooksAgainAt = Now + LooksEverySeconds;
			const TArray<AActor*> Near = UCataclysmTargeting::FindEnemiesInSphere(User->GetWorld(), User, User->GetActorLocation(), SeesCm);
			if (!Near.Contains(Flock.Hunted.Get()))
			{
				Flock.Hunted = Near.IsEmpty() ? nullptr : Near[0];
			}
		}
		FVector To = Flock.Middle;
		if (const AActor* Hunted = Flock.Hunted.Get())
		{
			const FVector At = FCataclysmBodySlide::SeenAt(*Hunted);
			To.X = At.X;
			To.Y = At.Y;
		}
		Flock.Over = bFirst ? To : FMath::Lerp(Flock.Over, To, 1.0 - FMath::Exp(-Seconds * 3.0));
	}

	/** Its place in the circle, NEVER MORE THAN THREE METRES OUT. FROM THE MIDDLE OF THE USER'S BODY, 90 cm over the floor. */
	FVector CirclesAt(const FCrow& Crow, const FVector& Middle, double Now)
	{
		const double Far = 110.0 + 155.0 * Uneven(Crow.Which, 0.618034);
		const double High = 100.0 + 150.0 * Uneven(Crow.Which, 0.754878);
		const double Fast = 320.0 + 120.0 * Uneven(Crow.Which, 0.569840);
		const double Way = Crow.Which % 3 == 2 ? -1.0 : 1.0;
		const double Turn = Way * Now * Fast / Far + UE_TWO_PI * Uneven(Crow.Which, 0.438579);
		const double Wide = Far * (1.0 + 0.13 * FMath::Sin(Now * 0.7 + Crow.Which * 2.0));
		return Middle + FVector(FMath::Cos(Turn) * Wide, FMath::Sin(Turn) * Wide, High + 24.0 * FMath::Sin(Now * 0.9 + Crow.Which * 1.7));
	}

	/** Its place in the last wheel: low over the floor, some near and some far, and none farther out than the flock strikes. */
	FVector WheelsAt(const FCrow& Crow, const FFlock& Flock, float Share)
	{
		constexpr double WingCm = 45.0;
		const double Far = FMath::Max(60.0, (Flock.WheelCm - WingCm) * (0.30 + 0.70 * (Crow.Which + 0.5 * Uneven(Crow.Which, 0.618034)) / FMath::Max(1, Flock.Crows.Num())));
		const double Turn = UE_TWO_PI * (Uneven(Crow.Which, 0.438579) + WheelTurns * Share);
		return Flock.Middle + FVector(FMath::Cos(Turn) * Far, FMath::Sin(Turn) * Far, -30.0 + 60.0 * Uneven(Crow.Which, 0.754878));
	}

	void Begin(FCrow& Crow, EFlight Flight, double Now, float Lasts)
	{
		Crow.Flight = Flight;
		Crow.Since = Now;
		Crow.Lasts = Lasts;
		Crow.From = Crow.At;
		Crow.FromSpeed = Crow.Speed;
	}

	/** They are drawn by this look from now on, and by no other. */
	void HoldBy(FFlock& Flock, ACataclysmDeathShown& Shown)
	{
		UStaticMesh* Model = FCataclysmReadyAssets::Get<UStaticMesh>(FCataclysmDeathSigns::ModelOf(ESign::Crow, 0));
		UMaterialInterface* Material = FCataclysmReadyAssets::Get<UMaterialInterface>(FCataclysmDeathSigns::MaterialOf(ESign::Crow));
		Flock.HeldBy = &Shown;
		for (FCrow& Crow : Flock.Crows)
		{
			if (UStaticMeshComponent* Old = Crow.Body.Get())
			{
				Old->DestroyComponent();
			}
			Crow.Body.Reset();
			Crow.Paint.Reset();
			if (!Model || !Material)
			{
				continue;
			}
			UStaticMeshComponent* Body = NewObject<UStaticMeshComponent>(&Shown);
			UMaterialInstanceDynamic* Paint = UMaterialInstanceDynamic::Create(Material, Body);
			Body->SetStaticMesh(Model);
			Body->SetMaterial(0, Paint);
			Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Body->SetGenerateOverlapEvents(false);
			// ITS SHADOW ON THE FLOOR says how high it is.
			Body->SetCastShadow(true);
			Body->SetWorldLocation(Crow.At);
			// NOBODY SEES IT WHERE IT STOOD BEFORE ITS FIRST FRAME.
			Body->SetVisibility(false);
			Body->RegisterComponent();
			Crow.Body = Body;
			Crow.Paint = Paint;
		}
	}

	void Strikes(const FFlock& Flock, const FCrow& Crow)
	{
		const AActor* User = Flock.User.Get();
		if (!User || Flock.SkillRow.IsNone())
		{
			return;
		}
		FCataclysmVisualPlace Place;
		Place.At = Crow.PreyAt;
		Place.Toward = Crow.PreyAt - (Crow.PreyAt - Crow.From).GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector) * 100.0;
		Place.Body = Crow.Prey.Get();
		FCataclysmSkillVisuals::Play(User, Flock.SkillRow, CrowStrikes, CataclysmDeathLookParts::Death, Place);
	}

	void Carry(FFlock& Flock, FCrow& Crow, double Now, double Seconds)
	{
		const double Gone = Now - Crow.Since;
		if (Gone < 0.0)
		{
			return;
		}
		const float Share = static_cast<float>(FMath::Clamp(Gone / Crow.Lasts, 0.0, 1.0));
		const FVector Was = Crow.At;
		float ToGlide = 0.0f;
		float ToFold = 0.0f;
		float BeatsFaster = 1.0f;
		switch (Crow.Flight)
		{
		case EFlight::Circles:
			Crow.At = CirclesAt(Crow, Flock.Over, Now);
			ToGlide = static_cast<float>(FMath::Clamp(0.2 + 1.7 * FMath::Sin(Now * 1.1 + Crow.Which * 1.9), 0.0, 1.0));
			break;
		case EFlight::Climbs:
			// AS IT WAS FLYING at first, and more and more toward its place.
			Crow.At = FMath::Lerp(Crow.From + Crow.FromSpeed * Gone, CirclesAt(Crow, Flock.Over, Now), static_cast<double>(FMath::SmoothStep(0.0f, 1.0f, Share)));
			BeatsFaster = 1.5f;
			if (Share >= 1.0f)
			{
				Begin(Crow, EFlight::Circles, Now, 1.0f);
			}
			break;
		case EFlight::Dives:
			if (const AActor* Prey = Crow.Prey.Get())
			{
				Crow.PreyAt = FCataclysmBodySlide::ChestSeenAt(*Prey);
			}
			// WITH OPEN WINGS, a little drawn in, so that it is seen coming.
			ToFold = 0.2f;
			ToGlide = 1.0f;
			Crow.At = FMath::Lerp(Crow.From, Crow.PreyAt, static_cast<double>(FMath::Pow(Share, 1.2f)));
			break;
		case EFlight::Wheels:
			Crow.At = FMath::Lerp(Crow.From, WheelsAt(Crow, Flock, Share), static_cast<double>(FMath::SmoothStep(0.0f, 0.25f, Share)));
			BeatsFaster = 1.6f;
			break;
		case EFlight::Leaves:
		{
			// OUTWARD THE WAY IT FLIES, and higher and faster all the time.
			constexpr double UpCm = 420.0;
			constexpr double FasterCm = 900.0;
			const FVector Out = Crow.FromSpeed.GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);
			Crow.At = Crow.From + Out * (FMath::Clamp(Crow.FromSpeed.Size2D(), 300.0, 900.0) * Gone + FasterCm * 0.5 * Gone * Gone) + FVector(0.0, 0.0, UpCm * Gone);
			BeatsFaster = 1.5f;
			break;
		}
		}
		if (Seconds > UE_SMALL_NUMBER)
		{
			Crow.Speed = (Crow.At - Was) / Seconds;
			const double Eases = 1.0 - FMath::Exp(-Seconds * 10.0);
			if (Crow.Speed.SizeSquared2D() > 1.0)
			{
				const double Yaw = Crow.Speed.Rotation().Yaw;
				const double Turned = FMath::FindDeltaAngleDegrees(Crow.Yaw, Yaw);
				Crow.Yaw = Yaw;
				// IT LEANS INTO ITS CURVE as far as its speed asks for it.
				const double Leans = FMath::RadiansToDegrees(FMath::Atan(FMath::DegreesToRadians(Turned / Seconds) * Crow.Speed.Size2D() / GravityCm));
				Crow.Bank += (FMath::Clamp(Crow.Flight == EFlight::Dives ? 0.0 : Leans, -55.0, 55.0) - Crow.Bank) * Eases;
			}
		}
		// THE WINGS FOLD AT ONCE and open again slower.
		Crow.Folds = static_cast<float>(FMath::FInterpConstantTo(Crow.Folds, ToFold, Seconds, ToFold > Crow.Folds ? 30.0f : 6.0f));
		Crow.Glides = static_cast<float>(FMath::FInterpConstantTo(Crow.Glides, ToGlide, Seconds, 4.0f));
		Crow.Beat = static_cast<float>(FMath::Frac(Crow.Beat + Seconds / BeatSeconds * BeatsFaster * (0.9 + 0.2 * Uneven(Crow.Which, 0.618034))));
		if (UStaticMeshComponent* Body = Crow.Body.Get())
		{
			const double Nose = FMath::Clamp(Crow.Speed.Rotation().Pitch, -80.0, 45.0);
			Body->SetWorldLocationAndRotation(Crow.At, FRotator(Nose, Crow.Yaw, Crow.Bank));
			Body->SetVisibility(true);
		}
		if (UMaterialInstanceDynamic* Paint = Crow.Paint.Get())
		{
			Paint->SetVectorParameterValue(Flies, FLinearColor(Crow.Beat, Crow.Glides, Crow.Folds));
		}
		// WHAT COMES NEXT, once it was seen where this ends.
		if (Crow.Flight == EFlight::Dives && Share >= 1.0f)
		{
			Strikes(Flock, Crow);
			const FVector On = (Crow.PreyAt - Crow.From).GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);
			Crow.Speed = On * 520.0 + FVector(0.0, 0.0, 420.0);
			Begin(Crow, Flock.bStays ? EFlight::Climbs : EFlight::Leaves, Now, ClimbsSeconds);
		}
		else if (Crow.Flight == EFlight::Wheels && Share >= 1.0f)
		{
			Begin(Crow, EFlight::Leaves, Now, FCataclysmDeathFlock::GoesSeconds);
		}
	}

	/** From now on this look carries them, and they go with it. */
	void CarriedBy(const TSharedRef<FFlock>& Flock, ACataclysmDeathShown& Shown)
	{
		HoldBy(*Flock, Shown);
		const TWeakObjectPtr<ACataclysmDeathShown> Its = &Shown;
		const auto Step = [Flock](const ACataclysmDeathShown& By)
		{
			const UWorld* World = By.GetWorld();
			const double Now = World ? World->GetTimeSeconds() : 0.0;
			const double Seconds = Now - Flock->Last;
			if (Flock->HeldBy.Get() != &By || Seconds <= UE_SMALL_NUMBER)
			{
				return;
			}
			Flock->Last = Now;
			if (const AActor* User = Flock->User.Get(); User && Flock->bStays)
			{
				Flock->Middle = FCataclysmBodySlide::SeenAt(*User);
			}
			Hunt(*Flock, Now, Seconds);
			for (FCrow& Crow : Flock->Crows)
			{
				Carry(*Flock, Crow, Now, Seconds);
			}
		};
		Shown.Every(AsksEverySeconds, [Step](ACataclysmDeathShown& By) { Step(By); });
		Shown.AtTheEnd([Flock, Its]
		{
			if (Flock->HeldBy != Its)
			{
				return;
			}
			for (FCrow& Crow : Flock->Crows)
			{
				if (UStaticMeshComponent* Body = Crow.Body.Get())
				{
					Body->DestroyComponent();
				}
			}
			Flock->Crows.Reset();
		});
	}

	/** The flock over this user, or null when there is none or none of it is left. */
	TSharedPtr<FFlock> Of(const AActor& User)
	{
		for (auto One = Flocks.CreateIterator(); One; ++One)
		{
			if (!One.Key().IsValid() || !One.Value() || One.Value()->Crows.IsEmpty() || !One.Value()->HeldBy.IsValid())
			{
				One.RemoveCurrent();
			}
		}
		return Flocks.FindRef(&User);
	}

	/** A new one, high over a place. */
	TSharedRef<FFlock> Make(const AActor& User, int32 Many, const FVector& Middle)
	{
		constexpr double ComesFromCm = 640.0;
		constexpr double ComesFromAboveCm = 620.0;
		constexpr double OneAfterAnotherSeconds = 0.09;
		const TSharedRef<FFlock> Made = MakeShared<FFlock>();
		const double Now = User.GetWorld() ? User.GetWorld()->GetTimeSeconds() : 0.0;
		Made->User = &User;
		Made->Middle = Middle;
		Made->Last = Now;
		for (int32 Which = 0; Which < Many; ++Which)
		{
			FCrow& Crow = Made->Crows.AddDefaulted_GetRef();
			Crow.Which = Which;
			const double Turn = UE_TWO_PI * Uneven(Which, 0.618034);
			const FVector Out(FMath::Cos(Turn), FMath::Sin(Turn), 0.0);
			Crow.At = Middle + Out * ComesFromCm + FVector(0.0, 0.0, ComesFromAboveCm);
			Crow.Speed = Out * -500.0 + FVector(0.0, 0.0, -380.0);
			Crow.Yaw = Crow.Speed.Rotation().Yaw;
			Crow.Beat = static_cast<float>(Uneven(Which, 0.754878));
			Begin(Crow, EFlight::Climbs, Now + Which * OneAfterAnotherSeconds, ClimbsSeconds);
		}
		return Made;
	}
}

void FCataclysmDeathFlock::Circles(const AActor& User, ACataclysmDeathShown& Shown)
{
	using namespace CataclysmDeathFlockFile;
	TSharedPtr<FFlock> Flock = Of(User);
	if (!Flock || Flock->Crows.ContainsByPredicate([](const FCrow& Crow) { return Crow.Flight == EFlight::Wheels || Crow.Flight == EFlight::Leaves; }))
	{
		// THOSE OF THE USE BEFORE fly away by themselves.
		Flock = Make(User, HowMany, FCataclysmBodySlide::SeenAt(User));
		Flocks.Add(&User, Flock);
	}
	CarriedBy(Flock.ToSharedRef(), Shown);
}

void FCataclysmDeathFlock::Dives(const AActor& User, const AActor& Enemy, FName SkillRow, ACataclysmDeathShown& Shown)
{
	using namespace CataclysmDeathFlockFile;
	const double Now = User.GetWorld() ? User.GetWorld()->GetTimeSeconds() : 0.0;
	const FVector Chest = FCataclysmBodySlide::ChestSeenAt(Enemy);
	TSharedPtr<FFlock> Flock = Of(User);
	FCrow* Nearest = nullptr;
	for (int32 Index = 0; Flock && Index < Flock->Crows.Num(); ++Index)
	{
		FCrow& One = Flock->Crows[Index];
		const bool bFree = One.Flight == EFlight::Circles || (One.Flight == EFlight::Climbs && Now - One.Since > One.Lasts * 0.5);
		if (bFree && (!Nearest || FVector::DistSquared(One.At, Chest) < FVector::DistSquared(Nearest->At, Chest)))
		{
			Nearest = &One;
		}
	}
	if (!Nearest)
	{
		constexpr double FromBeforeCm = 260.0;
		constexpr double FromAboveCm = 420.0;
		Flock = Make(User, 1, Chest);
		Flock->bStays = false;
		Nearest = &Flock->Crows[0];
		Nearest->At = Chest + FRotator(0.0, FMath::FRand() * 360.0, 0.0).Vector() * FromBeforeCm + FVector(0.0, 0.0, FromAboveCm);
		CarriedBy(Flock.ToSharedRef(), Shown);
	}
	else
	{
		// THE FLOCK'S OWN LOOK CARRIES IT, and this one nothing.
		Shown.Every(0.02f, [](ACataclysmDeathShown& Its) { Its.End(); });
	}
	Flock->SkillRow = SkillRow;
	Nearest->Prey = &Enemy;
	Nearest->PreyAt = Chest;
	Begin(*Nearest, EFlight::Dives, Now, DivesSeconds);
}

void FCataclysmDeathFlock::Leaves(const AActor& User, ACataclysmDeathShown& Shown)
{
	using namespace CataclysmDeathFlockFile;
	const TSharedPtr<FFlock> Flock = Of(User);
	if (!Flock || Flock->Crows.ContainsByPredicate([](const FCrow& Crow) { return Crow.Flight == EFlight::Wheels; }))
	{
		return;
	}
	const double Now = User.GetWorld() ? User.GetWorld()->GetTimeSeconds() : 0.0;
	for (FCrow& Crow : Flock->Crows)
	{
		Begin(Crow, EFlight::Leaves, Now, GoesSeconds);
	}
	CarriedBy(Flock.ToSharedRef(), Shown);
}

void FCataclysmDeathFlock::Wheels(const AActor& User, float RadiusCm, ACataclysmDeathShown& Shown)
{
	using namespace CataclysmDeathFlockFile;
	TSharedPtr<FFlock> Flock = Of(User);
	if (!Flock)
	{
		Flock = Make(User, HowMany, FCataclysmBodySlide::SeenAt(User));
		Flocks.Add(&User, Flock);
	}
	const double Now = User.GetWorld() ? User.GetWorld()->GetTimeSeconds() : 0.0;
	Flock->WheelCm = RadiusCm;
	for (FCrow& Crow : Flock->Crows)
	{
		Begin(Crow, EFlight::Wheels, Now, WheelsSeconds);
	}
	CarriedBy(Flock.ToSharedRef(), Shown);
}

TArray<FVector> FCataclysmDeathFlock::CrowsOf(const AActor& User)
{
	using namespace CataclysmDeathFlockFile;
	TArray<FVector> Places;
	if (const TSharedPtr<FFlock> Flock = Of(User))
	{
		for (const FCrow& Crow : Flock->Crows)
		{
			Places.Add(Crow.At);
		}
	}
	return Places;
}
