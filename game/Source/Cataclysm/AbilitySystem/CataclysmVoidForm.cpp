// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmVoidForm.h"

#include "AbilitySystem/CataclysmEffectPlacement.h"
#include "AbilitySystem/CataclysmElementVisuals.h"
#include "AbilitySystem/CataclysmEnemyVisuals.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"

namespace CataclysmVoidFormFile
{
#if !UE_BUILD_SHIPPING
	/** DEVELOPMENT ONLY: the form of this name (`Cloth`) is not drawn, so that a film of the same scene with and without it says what it costs. */
	TAutoConsoleVariable<FString> LeftOut(TEXT("Cataclysm.VoidFormLeftOut"), FString(), TEXT("The form of the Void of this name is not drawn. For its times."));
#endif

	bool IsLeftOut(const TCHAR* Model)
	{
#if !UE_BUILD_SHIPPING
		const FString Name = LeftOut.GetValueOnGameThread();
		return !Name.IsEmpty() && FString(Model).EndsWith(TEXT("SM_Void_") + Name);
#else
		return false;
#endif
	}

	struct FFiles
	{
		const TCHAR* Model;
		const TCHAR* Material;
	};

	/** In the order of `ECataclysmVoidForm`. Null for one that is not made yet; one whose files are not there is left out. */
	constexpr FFiles Files[] = {
		{TEXT("/Game/Effects/Meshes/SM_Void_Threads.SM_Void_Threads"), TEXT("/Game/Effects/Materials/M_Void_Threads.M_Void_Threads")},
		{TEXT("/Game/Effects/Meshes/SM_Void_Tear.SM_Void_Tear"), TEXT("/Game/Effects/Materials/M_Void_Tear.M_Void_Tear")},
		{TEXT("/Game/Effects/Meshes/SM_Void_Hole.SM_Void_Hole"), TEXT("/Game/Effects/Materials/M_Void_Hole.M_Void_Hole")},
		{TEXT("/Game/Effects/Meshes/SM_Void_Arm.SM_Void_Arm"), TEXT("/Game/Effects/Materials/M_Void_Arm.M_Void_Arm")},
		{TEXT("/Game/Effects/Meshes/SM_Void_Eye.SM_Void_Eye"), TEXT("/Game/Effects/Materials/M_Void_Eye.M_Void_Eye")},
		{TEXT("/Game/Effects/Meshes/SM_Void_Mouth.SM_Void_Mouth"), TEXT("/Game/Effects/Materials/M_Void_Mouth.M_Void_Mouth")},
		// ITS MATERIAL IS MADE BY `tools/generate_void_dagger.py`: at most 12 cm out of a body of human size and 20 out of a giant (2027-01-01).
		{TEXT("/Game/Effects/Meshes/SM_Void_Shards.SM_Void_Shards"), TEXT("/Game/Effects/Materials/M_Void_ShardsIn.M_Void_ShardsIn")},
		{TEXT("/Game/Effects/Meshes/SM_Void_Drips.SM_Void_Drips"), TEXT("/Game/Effects/Materials/M_Void_Drips.M_Void_Drips")},
		// WHAT ONLY THE STAFF SHOWS: `tools/generate_void_staff.py`.
		{TEXT("/Game/Effects/Meshes/SM_Void_Ball.SM_Void_Ball"), TEXT("/Game/Effects/Materials/M_Void_Ball.M_Void_Ball")},
		{TEXT("/Game/Effects/Meshes/SM_Void_Lens.SM_Void_Lens"), TEXT("/Game/Effects/Materials/M_Void_Lens.M_Void_Lens")},
		{TEXT("/Game/Effects/Meshes/SM_Void_Stones.SM_Void_Stones"), TEXT("/Game/Effects/Materials/M_Void_Stones.M_Void_Stones")},
		{TEXT("/Game/Effects/Meshes/SM_Void_Sack.SM_Void_Sack"), TEXT("/Game/Effects/Materials/M_Void_Sack.M_Void_Sack")},
		{TEXT("/Game/Effects/Meshes/SM_Void_Fold.SM_Void_Fold"), TEXT("/Game/Effects/Materials/M_Void_Fold.M_Void_Fold")},
		{TEXT("/Game/Effects/Meshes/SM_Void_Page.SM_Void_Page"), TEXT("/Game/Effects/Materials/M_Void_Page.M_Void_Page")},
		// AND WHAT THE GREATSWORD SHOWS, by the same script.
		{TEXT("/Game/Effects/Meshes/SM_Void_Clot.SM_Void_Clot"), TEXT("/Game/Effects/Materials/M_Void_Clot.M_Void_Clot")},
		{TEXT("/Game/Effects/Meshes/SM_Void_Cloth.SM_Void_Cloth"), TEXT("/Game/Effects/Materials/M_Void_Cloth.M_Void_Cloth")},
		{TEXT("/Game/Effects/Meshes/SM_Void_BladeEye.SM_Void_BladeEye"), TEXT("/Game/Effects/Materials/M_Void_BladeEye.M_Void_BladeEye")},
	};
	static_assert(UE_ARRAY_COUNT(Files) == static_cast<int32>(ECataclysmVoidForm::Count));

	const FName Violet(TEXT("Violet"));

	/** Added to how thick the gripped body is, for an arm that goes along with it: `BEND` in `tools/generate_void_forms.py` knows it by that. */
	constexpr float GoesAlong = 1000.0f;

	/** Which way the game's camera looks, or its usual way when there is none. */
	FVector CameraLooks(const UWorld& World)
	{
		const APlayerController* Controller = World.GetFirstPlayerController();
		return Controller && Controller->PlayerCameraManager ? Controller->PlayerCameraManager->GetCameraRotation().Vector()
															 : FRotator(-60.0f, 0.0f, 0.0f).Vector();
	}

	/** This direction, brought round until it is at most so far from the way to the camera. */
	FVector TowardCameraWithin(const FVector& Wanted, const FVector& Camera, double MostDegrees)
	{
		const double Apart = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Wanted, Camera), -1.0, 1.0)));
		const FVector About = FVector::CrossProduct(Wanted, Camera).GetSafeNormal(UE_SMALL_NUMBER, FVector::RightVector);
		return Apart <= MostDegrees ? Wanted : Wanted.RotateAngleAxis(Apart - MostDegrees, About);
	}

	/** The own number of an arm out of a body that winds least to the side and up as the blow lands. ITS WAVES ARE THOSE OF `BEND` in
	 *  `tools/generate_void_forms.py`, added up from its foot to its tip. */
	float OwnThatHitsTrue(double Seconds)
	{
		// AFTER A TWENTIETH OF A SECOND, in the middle of what is seen of it at its whole length.
		const double Now = Seconds + 0.05;
		constexpr int32 Tries = 64;
		constexpr int32 Steps = 8;
		float Best = 0.0f;
		double Least = TNumericLimits<double>::Max();
		for (int32 Try = 0; Try < Tries; ++Try)
		{
			const double Own = (Try + 0.5) / Tries;
			double Up = 0.0;
			double Side = 0.0;
			for (int32 Step = 0; Step < Steps; ++Step)
			{
				const double Along = (Step + 0.5) / Steps;
				// WHAT TURNS IT NEAR ITS FOOT MOVES ALL THAT IS BEYOND.
				const double Moves = (1.0 - Along) / Steps;
				Up += Moves * (0.18 + 0.42 * Along) * FMath::Sin(Now * 2.6 + Own * 6.28 - 5.5 * Along);
				Side += Moves * (0.12 + 0.45 * Along) * FMath::Sin(Now * 1.9 + Own * 17.0 - 4.5 * Along);
			}
			if (const double Off = Up * Up + Side * Side; Off < Least)
			{
				Least = Off;
				Best = static_cast<float>(Own);
			}
		}
		return Best;
	}

	/** Where one stands and which way round. */
	FTransform Stands(const UWorld& World, const FCataclysmVoidFormAsk& Ask)
	{
		const FVector& At = Ask.At;
		if (Ask.Form == ECataclysmVoidForm::Tear && Ask.RoundDegrees > 0.0f)
		{
			// LYING, its middle on the side of its own +Z, and it runs open from the user's right to the left.
			const FVector Inward = (Ask.Toward - Ask.At).GetSafeNormal2D(UE_SMALL_NUMBER, FVector::BackwardVector);
			return FTransform(FRotationMatrix::MakeFromZX(Inward, FVector::CrossProduct(FVector::UpVector, Inward)).ToQuat(), At);
		}
		if (Ask.Form == ECataclysmVoidForm::Tear)
		{
			// ALONG ITS LINE, AND ITS OPEN SIDE TO THE CAMERA as far as the line allows: seen from the edge a tear is a line.
			const FVector Along = (Ask.Toward - Ask.At).GetSafeNormal(UE_SMALL_NUMBER, FVector::RightVector);
			return FTransform(FRotationMatrix::MakeFromXY(Along, -CameraLooks(World)).ToQuat(), At);
		}
		if (Ask.Form == ECataclysmVoidForm::Threads)
		{
			return FTransform((Ask.Toward - Ask.At).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector).ToOrientationQuat(), At);
		}
		if (Ask.Form == ECataclysmVoidForm::BladeEye)
		{
			// ON A BLADE: out of its flat, its corners along it. Turned to the camera it would stand across the steel.
			return FTransform(FRotationMatrix::MakeFromXY((Ask.Toward - Ask.At).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector), Ask.LiesAlong).ToQuat(), At);
		}
		if (Ask.Form == ECataclysmVoidForm::Eye)
		{
			return FTransform(FCataclysmVoidForms::EyeLooks(World, At, Ask.Toward), At);
		}
		if (Ask.Form == ECataclysmVoidForm::Mouth && Ask.bOutOfABody)
		{
			return FTransform((Ask.Toward - Ask.At).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector).ToOrientationQuat(), At);
		}
		if (Ask.Form == ECataclysmVoidForm::Mouth && Ask.bLooksUp)
		{
			return FTransform(FRotationMatrix::MakeFromXZ(FVector::UpVector, FVector::ForwardVector).ToQuat(), At);
		}
		if (Ask.Form == ECataclysmVoidForm::Mouth)
		{
			// TURNED UP UNTIL THE CAMERA SEES ITS THROAT AND THE RINGS OF TEETH: tilted by 40 degrees and away from the camera, it showed its
			// back (2026-12-23).
			const FVector Ahead = (Ask.Toward - Ask.At).GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);
			const FVector Looks = TowardCameraWithin(Ahead, -CameraLooks(World), 50.0);
			return FTransform(FRotationMatrix::MakeFromXZ(Looks, FVector::UpVector).ToQuat(), At);
		}
		if (Ask.Form == ECataclysmVoidForm::Shards && Ask.OnlyBundle > 0)
		{
			return FTransform((Ask.Toward - Ask.At).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector).ToOrientationQuat(), At);
		}
		if (Ask.Form == ECataclysmVoidForm::Ball || Ask.Form == ECataclysmVoidForm::Lens || Ask.Form == ECataclysmVoidForm::Clot)
		{
			// A BALL'S FRONT IS THE WAY IT FLIES: it is round there and torn behind, and the light bent round it lies before it (`BALL` and `LENS_LIGHT` in
			// `tools/void_staff_texts.py`). Told no way, it stands as the world does.
			return FTransform((Ask.Toward - Ask.At).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector).ToOrientationQuat(), At);
		}
		if (Ask.Form == ECataclysmVoidForm::Cloth)
		{
			// IT LIES ON THE FLOOR AS THE FLOOR LEANS: what is higher or lower than its plane is not floor to it (`CLOTH_TAKES` in `tools/void_staff_texts.py`).
			constexpr double ReadAtShare = 0.75;
			return FTransform(FQuat::FindBetweenNormals(FVector::UpVector, FCataclysmVoidForms::FloorFaces(World, At, 0.5 * Ask.SizeCm * ReadAtShare)), At);
		}
		if (Ask.Form == ECataclysmVoidForm::Shards || Ask.Form == ECataclysmVoidForm::Hole || Ask.Form == ECataclysmVoidForm::Drips
			|| Ask.Form == ECataclysmVoidForm::Stones || Ask.Form == ECataclysmVoidForm::Sack)
		{
			// UNTURNED: a hole's and a sack's material take the world's directions for their own, and what hangs hangs down.
			return FTransform(At);
		}
		if (Ask.bOutOfABody)
		{
			// AN ARM OUT OF A HAND begins a little higher than its way, by as much as it bends down on it on average (`BEND` in
			// `tools/generate_void_forms.py`), so that its tip comes down where it was sent.
			const FVector Way = (Ask.Toward - Ask.At).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
			const FQuat Along = FRotationMatrix::MakeFromZX(Way, FVector::DownVector).ToQuat();
			const float Higher = 0.12f + Ask.Bend / 2.4f;
			return FTransform(Along * FQuat(FVector::YAxisVector, -Higher), At);
		}
		return FTransform(
			FRotationMatrix::MakeFromXZ((Ask.Toward - Ask.At).GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector), FVector::UpVector)
				.ToQuat(),
			At);
	}
}

FVector FCataclysmVoidForms::TowardTheCamera(const UWorld& World)
{
	return (-CataclysmVoidFormFile::CameraLooks(World)).GetSafeNormal2D(UE_SMALL_NUMBER, FVector::BackwardVector);
}

FVector FCataclysmVoidForms::SeenByTheCamera(const UWorld& World, const FVector& At)
{
	FRotator Turned = (-CataclysmVoidFormFile::CameraLooks(World)).Rotation();
	Turned.Pitch -= EyeLooksUpDegrees;
	return At + Turned.Vector() * 100.0;
}

FQuat FCataclysmVoidForms::EyeLooks(const UWorld& World, const FVector& At, const FVector& Toward)
{
	// AT WHAT IT WATCHES, BUT NEVER FAR FROM THE CAMERA: half way between them, only the lower rim of its iris was seen (2026-12-23).
	const FVector Camera = -CataclysmVoidFormFile::CameraLooks(World);
	const FVector Looks = CataclysmVoidFormFile::TowardCameraWithin((Toward - At).GetSafeNormal(UE_SMALL_NUMBER, Camera), Camera, 35.0);
	return FRotationMatrix::MakeFromXZ(Looks, FVector::UpVector).ToQuat();
}

const TCHAR* FCataclysmVoidForms::ModelOf(ECataclysmVoidForm Form)
{
	return Form < ECataclysmVoidForm::Count ? CataclysmVoidFormFile::Files[static_cast<int32>(Form)].Model : nullptr;
}

TArray<FString> FCataclysmVoidForms::FilesOf(TConstArrayView<ECataclysmVoidForm> Forms)
{
	TArray<FString> Files;
	for (const ECataclysmVoidForm Form : Forms)
	{
		if (const TCHAR* Model = ModelOf(Form))
		{
			Files.AddUnique(Model);
			Files.AddUnique(CataclysmVoidFormFile::Files[static_cast<int32>(Form)].Material);
		}
	}
	return Files;
}

FVector FCataclysmVoidForms::FloorFaces(const UWorld& World, const FVector& At, double FarCm)
{
	static_assert(ClothOrder < FCataclysmEnemyVisuals::BurningGround, "the cloth would wipe the flames off the floor");
	float Middle = 0.0f;
	if (FarCm <= 0.0 || !CataclysmEffectPlacement::FloorSurfaceUnder(&World, At, Middle))
	{
		return FVector::UpVector;
	}
	// HOW STEEP IT IS TO ONE SIDE, in three strides: a search looks only a metre up, so each begins where the one before says the floor goes on.
	const auto SteepToward = [&](const FVector& Way) -> TOptional<double>
	{
		constexpr int32 Strides = 3;
		constexpr double EvenWithinCm = 6.0;
		double Rises[Strides] = {};
		for (int32 Index = 0; Index < Strides; ++Index)
		{
			const double Expected = Index == 0 ? 0.0 : Rises[Index - 1] * (Index + 1.0) / Index;
			float There = 0.0f;
			const FVector Point = At + Way * FarCm * (Index + 1.0) / Strides;
			if (!CataclysmEffectPlacement::FloorSurfaceUnder(&World, FVector(Point.X, Point.Y, Middle + Expected), There))
			{
				return {};
			}
			Rises[Index] = There - Middle;
		}
		for (int32 Index = 0; Index < Strides - 1; ++Index)
		{
			if (FMath::Abs(Rises[Index] - Rises[Strides - 1] * (Index + 1.0) / Strides) > EvenWithinCm)
			{
				return 0.0;
			}
		}
		return Rises[Strides - 1] / FarCm;
	};
	const auto SteepAlong = [&SteepToward](const FVector& Way)
	{
		const TOptional<double> Ahead = SteepToward(Way), Behind = SteepToward(-Way);
		const double One = Ahead ? *Ahead : Behind ? -*Behind : 0.0, Other = Behind ? -*Behind : One;
		return One * Other <= 0.0 ? 0.0 : FMath::Abs(One) < FMath::Abs(Other) ? One : Other;
	};
	return FVector(-SteepAlong(FVector::ForwardVector), -SteepAlong(FVector::RightVector), 1.0).GetSafeNormal();
}

ACataclysmModelLook* FCataclysmVoidForms::Show(const AActor& User, TConstArrayView<FCataclysmVoidFormAsk> Asks, const FCataclysmModelHold& Holds)
{
	using namespace CataclysmVoidFormFile;
	const UWorld* World = User.GetWorld();
	if (!World)
	{
		return nullptr;
	}
	TArray<FCataclysmModelPiece> Pieces;
	for (const FCataclysmVoidFormAsk& Ask : Asks)
	{
		if (!ModelOf(Ask.Form) || IsLeftOut(ModelOf(Ask.Form)))
		{
			continue;
		}
		FCataclysmModelPiece& Piece = Pieces.AddDefaulted_GetRef();
		Piece.Model = Files[static_cast<int32>(Ask.Form)].Model;
		Piece.Material = Ask.OtherSkin ? Ask.OtherSkin : Files[static_cast<int32>(Ask.Form)].Material;
		Piece.Stands = Stands(*World, Ask);
		if ((Ask.Form == ECataclysmVoidForm::Arm && !Ask.bOutOfABody) || Ask.Form == ECataclysmVoidForm::Hole || Ask.Form == ECataclysmVoidForm::Stones
			|| Ask.Form == ECataclysmVoidForm::Sack || Ask.Form == ECataclysmVoidForm::Fold || Ask.Form == ECataclysmVoidForm::Page || Ask.Form == ECataclysmVoidForm::Cloth || Ask.bInTheFloor)
		{
			// OUT OF THE FLOOR. A hole's material lifts it over the floor by itself, and keeps it under a warning.
			Piece.OverTheFloorCm = 0.0f;
		}
		if (Ask.OverTheFloorCm)
		{
			Piece.OverTheFloorCm = Ask.OverTheFloorCm;
		}
		// AN ARM OUT OF THE FLOOR stands there as a body does. Out of a hand it is in the air. Round an enemy's feet it is a sign on that enemy, and casts none.
		Piece.bCastsShadow = Ask.Form == ECataclysmVoidForm::Arm && !Ask.bOutOfABody && !Holds.On;
		Piece.LateSeconds = Ask.LateSeconds;
		Piece.Seconds = Ask.Seconds;
		// THREADS AND A FOLD ARE AS LONG AS THEIR WAY, whatever was said.
		const bool bAsLongAsItsWay = Ask.Form == ECataclysmVoidForm::Threads || Ask.Form == ECataclysmVoidForm::Fold;
		Piece.LengthCm = bAsLongAsItsWay ? static_cast<float>(FVector::Dist(Ask.At, Ask.Toward)) : Ask.LengthCm;
		Piece.SizeCm = Ask.SizeCm;
		// WHAT A TEAR IS TOLD HERE IS HOW FAR ROUND IT RUNS, and a mouth how far it stays shut.
		Piece.Bend = Ask.Form == ECataclysmVoidForm::Tear ? FMath::DegreesToRadians(Ask.RoundDegrees) : Ask.Bend;
		if (Ask.Form == ECataclysmVoidForm::Mouth)
		{
			Piece.Bend = Ask.Shut;
		}
		if (Ask.Form == ECataclysmVoidForm::Shards)
		{
			Piece.Bend = static_cast<float>(Ask.OnlyBundle);
		}
		if (Ask.Form == ECataclysmVoidForm::Ball || Ask.Form == ECataclysmVoidForm::Lens)
		{
			// WHAT `WIDE` IN `tools/void_staff_texts.py` KNOWS THEM BY.
			Piece.Bend = !Ask.bEnds ? 0.0f : Ask.bBeforeABody ? 4.0f : 3.0f;
		}
		if (Ask.Form == ECataclysmVoidForm::Lens && Ask.bBendsAlone)
		{
			Piece.Bend = 1.0f;
		}
		if (Ask.Form == ECataclysmVoidForm::Clot)
		{
			Piece.Bend = static_cast<float>(Ask.Clot);
		}
		if (Ask.Form == ECataclysmVoidForm::Cloth)
		{
			Piece.Bend = Ask.bDips ? 1.0f : 0.0f;
		}
		if (Ask.Form == ECataclysmVoidForm::Tear && Ask.bOfAnEye)
		{
			Piece.Bend = -1.0f;
		}
		if (Ask.Form == ECataclysmVoidForm::Drips)
		{
			Piece.Bend = Ask.bFalls ? 1.0f : 0.0f;
		}
		if (Ask.Form == ECataclysmVoidForm::Arm && Ask.bHitsTrue)
		{
			Piece.Own = OwnThatHitsTrue(World->GetTimeSeconds());
		}
		if (Ask.Form == ECataclysmVoidForm::Stones)
		{
			Piece.Bend = Ask.bShrinks ? 1.0f : 0.0f;
		}
		if (Ask.Form == ECataclysmVoidForm::Lens && Ask.bDark)
		{
			Piece.Bend = 2.0f;
		}
		if (Ask.Form == ECataclysmVoidForm::Page)
		{
			Piece.Bend = Ask.bBed ? 1.0f : 0.0f;
		}
		if (Ask.Form == ECataclysmVoidForm::Sack)
		{
			Piece.Bend = static_cast<float>(Ask.SackHalf);
		}
		if (Ask.Form == ECataclysmVoidForm::Hole && Ask.bSlimePoursIn)
		{
			// ABOVE WHAT ANY BEND IS: the hole's material reads nothing else out of it (`THROAT`).
			Piece.Bend = FCataclysmVoidFormAsk::SlimePoursIn;
		}
		if (Ask.Form == ECataclysmVoidForm::Arm && Ask.GripsCm > 0.0f)
		{
			Piece.Bend = -Ask.GripsCm - (Ask.bGoesAlong ? GoesAlong : 0.0f);
		}
		Piece.SeeThrough = Ask.SeeThrough;
	}
	ACataclysmModelLook* Made = ACataclysmModelLook::Show(User, Pieces, Holds);
	if (Made)
	{
		// WHAT IS SEE-THROUGH, a lens or a fold of the floor, is drawn before every enemy's warning and so lies under it. Solid forms do not ask.
		// THE CLOTH STILL EARLIER (`ClothOrder`), and it is alone in its look.
		const bool bCloth = Asks.ContainsByPredicate([](const FCataclysmVoidFormAsk& One) { return One.Form == ECataclysmVoidForm::Cloth; });
		Made->SortAt(bCloth ? ClothOrder : FCataclysmEnemyVisuals::DrawnBeforeWarnings);
	}
	FLinearColor Primary;
	FLinearColor Secondary;
	if (Made && UCataclysmElementVisuals::ColoursFor(FName(TEXT("Void")), Primary, Secondary))
	{
		Made->Paint(Violet, Primary);
	}
	return Made;
}
