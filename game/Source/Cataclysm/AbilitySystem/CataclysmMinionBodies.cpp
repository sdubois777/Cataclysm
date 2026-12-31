// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmMinionBodies.h"

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmDamageCalculation.h"
#include "AbilitySystem/CataclysmElementVisuals.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmMinionBodyRows.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Components/MeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

namespace CataclysmMinionBodiesFile
{
	/** A test's rows, or null. */
	const TConstArrayView<FCataclysmMinionBody>* InsteadOfTheTable = nullptr;
	TConstArrayView<FCataclysmMinionBody> TestRows;

	/** How well a row fits, or -1 when it names something else. */
	int32 Fit(const FCataclysmMinionBody& Body, FName SkillRow, FName TypeName, FName DamageType)
	{
		struct FAsked
		{
			const TCHAR* Named;
			FName Is;
			int32 Worth;
		};
		int32 Fits = 0;
		for (const FAsked& Each : {FAsked{Body.SkillRow, SkillRow, 4}, FAsked{Body.TypeName, TypeName, 2},
								   FAsked{Body.DamageType, DamageType, 1}})
		{
			if (!Each.Named)
			{
				continue;
			}
			if (FName(Each.Named) != Each.Is)
			{
				return -1;
			}
			Fits += Each.Worth;
		}
		return Fits;
	}

	void AddFile(TArray<FString>& Files, const TCHAR* Path)
	{
		if (Path)
		{
			Files.AddUnique(Path);
		}
	}
}

const FName FCataclysmMinionBodies::LightParameter(TEXT("LightColor"));

FTransform FCataclysmBodyPart::PlaceOpenBy(float Share) const
{
	const float Closed = 1.0f - Share;
	return FTransform(OpenTurned + ClosedTurned * Closed, OpenAt + ClosedMoved * Closed,
					  FVector(FMath::Max(0.01f, FMath::Lerp(1.0f, ClosedSize, Closed))));
}

FTransform FCataclysmBodyPart::PlaceAfter(float Seconds) const
{
	if (Lasts <= 0.0f)
	{
		return PlaceOpenBy(1.0f);
	}
	const float Along = FMath::Clamp((Seconds - Starts) / Lasts, 0.0f, 1.0f);
	// PAST THE END BY A TWENTIETH OF THE WAY AND BACK, the usual curve for it: a cubic with a square beside it.
	constexpr float Swing = 1.3f;
	const float Left = Along - 1.0f;
	return PlaceOpenBy(1.0f + (Swing + 1.0f) * Left * Left * Left + Swing * Left * Left);
}

const FCataclysmBodyPart* FCataclysmMinionBody::Head() const
{
	return Parts.FindByPredicate([](const FCataclysmBodyPart& Each) { return Each.Job == ECataclysmBodyPartJob::Head; });
}

// ==========================================================================
// Where the parts are
// ==========================================================================

namespace CataclysmMinionBodiesFile
{
	/** From nought to one while a thing begun `Since` seconds ago takes `Lasts`, and one after it. */
	float Share(double Since, float Lasts)
	{
		return Lasts > 0.0f ? static_cast<float>(FMath::Clamp(Since / Lasts, 0.0, 1.0)) : 1.0f;
	}

	/** One at the end of `Out`, and back at nought `Back` later. */
	float ThereAndBack(double Since, float Out, float Back)
	{
		return Since < 0.0 ? 0.0f : Since < Out ? Share(Since, Out) : 1.0f - Share(Since - Out, Back);
	}

	/** How far a part is on its way, so long after its trap went off: there, for as long as it stays there, and back. */
	float SetOffShare(const FCataclysmBodyPart& Part, double Since)
	{
		return Part.SetOffHolds < 0.0f || Since < Part.SetOffSeconds + Part.SetOffHolds
			? Share(Since, Part.SetOffSeconds)
			: 1.0f - Share(Since - Part.SetOffSeconds - Part.SetOffHolds, FCataclysmBodyPose::ComesBackInSeconds);
	}

	/** How long a part takes for all it does as its trap goes off. */
	float SetOffLasts(const FCataclysmBodyPart& Part)
	{
		switch (Part.SetOff)
		{
		case ECataclysmBodyPartSetOff::Closes:
			return FCataclysmBodyPose::ShutsInSeconds;
		case ECataclysmBodyPartSetOff::Moves:
		case ECataclysmBodyPartSetOff::RisesRoundTheEnemy:
			return Part.SetOffSeconds
				+ (Part.SetOffHolds >= 0.0f ? Part.SetOffHolds + FCataclysmBodyPose::ComesBackInSeconds : 0.0f);
		case ECataclysmBodyPartSetOff::MovesAndIsHidden:
			return Part.SetOffSeconds;
		default:
			return 0.0f;
		}
	}
}

bool FCataclysmBodyPose::LeavesItsPlace(const FCataclysmBodyPart& Part) const
{
	switch (Part.SetOff)
	{
	case ECataclysmBodyPartSetOff::Closes:
	case ECataclysmBodyPartSetOff::Hidden:
	case ECataclysmBodyPartSetOff::MovesAndIsHidden:
		return true;
	case ECataclysmBodyPartSetOff::Moves:
		return Part.SetOffHolds < 0.0f && !bStays;
	default:
		return false;
	}
}

void FCataclysmBodyPose::IsBack(const FCataclysmMinionBody& Body, double Time)
{
	float First = TNumericLimits<float>::Max();
	for (const FCataclysmBodyPart& Part : Body.Parts)
	{
		First = LeavesItsPlace(Part) ? FMath::Min(First, Part.Starts) : First;
	}
	WentOffAt = Never;
	BackAt = First < TNumericLimits<float>::Max() ? Time - First : Never;
}

FTransform FCataclysmBodyPose::OwnPlaceOf(const FCataclysmBodyPart& Part, double Time) const
{
	using namespace CataclysmMinionBodiesFile;
	const double SinceOff = Time - WentOffAt;
	const bool bWentOff = WentOffAt != Never && SinceOff >= 0.0;
	if (Part.Job == ECataclysmBodyPartJob::Stabs)
	{
		return Part.PlaceOpenBy(ThereAndBack(Time - StruckAt, StabsInSeconds, SlidesInSeconds));
	}
	if (Part.SetOff == ECataclysmBodyPartSetOff::RisesRoundTheEnemy)
	{
		FTransform Risen = Part.PlaceOpenBy(bWentOff ? SetOffShare(Part, SinceOff) : 0.0f);
		Risen.AddToTranslation(EnemyAt);
		return Risen;
	}

	const float OpenAfter = Part.Starts + Part.Lasts;
	const double BackSince = LeavesItsPlace(Part) ? BackAt : Never;
	double Along = Time - FMath::Max(PlacedAt, BackSince);
	if (Part.IsAShot() && ShotIsBackAt != Never)
	{
		Along = Part.Starts + Part.Lasts * (Time - ShotIsBackAt) / LoadsInSeconds;
	}
	else if (Part.Opens == ECataclysmBodyPartOpens::AsArmed)
	{
		// THE WAY BACK is the way there, run backwards; and never armed is closed.
		Along = bArmed ? Time - FMath::Max(ArmedChangedAt, BackSince) : (ArmedChangedAt == Never ? 0.0 : OpenAfter - (Time - ArmedChangedAt));
	}
	else if (FoldsAt != Never)
	{
		Along = FMath::Min(Along, Time < OpensAgainAt ? OpenAfter * (1.0 - Share(Time - FoldsAt, FoldsInSeconds)) : Time - OpensAgainAt);
	}
	FTransform Place = Part.PlaceAfter(static_cast<float>(FMath::Clamp(Along, 0.0, static_cast<double>(OpenAfter))));
	if (!bWentOff)
	{
		return Place;
	}
	if (Part.SetOff == ECataclysmBodyPartSetOff::Closes)
	{
		return Part.PlaceOpenBy(1.0f - Share(SinceOff, ShutsInSeconds));
	}
	if ((Part.SetOff == ECataclysmBodyPartSetOff::Moves && (Part.SetOffHolds >= 0.0f || !bStays))
		|| Part.SetOff == ECataclysmBodyPartSetOff::MovesAndIsHidden)
	{
		const float Gone = SetOffShare(Part, SinceOff);
		// DEGREES ARE SHARED OUT, NOT A TURN, so a part may go round more than once.
		Place.AddToTranslation((Part.SetOffMoved + (Part.bSetOffToTheEnemy ? EnemyAt : FVector::ZeroVector)) * Gone);
		Place.SetRotation((Part.SetOffTurned * Gone).Quaternion() * Place.GetRotation());
	}
	return Place;
}

FTransform FCataclysmBodyPose::HeadPlace(const FCataclysmMinionBody& Body, const FCataclysmBodyPart& Head, double Time) const
{
	using namespace CataclysmMinionBodiesFile;
	const double Since = Time - StruckAt;
	const double SinceOff = Time - WentOffAt;
	float Yaw = HeadYaw - StandYaw;
	if (WentOffAt != Never)
	{
		const float Whips = Body.bHeadWhipsRound ? 1.0f - Share(SinceOff, ShutsInSeconds) : 0.0f;
		Yaw += FMath::FindDeltaAngleDegrees(HeadYaw, HeadYawBefore) * Whips
			+ Body.HeadSpinsDegrees * Share(SinceOff, Body.HeadSpinsInSeconds);
	}
	float Pitch = 0.0f;
	if (Since >= 0.0 && Since < Body.RocksForSeconds)
	{
		Pitch = Since < SwingsInSeconds
			? FMath::Lerp(Body.SwingsFromPitch, Body.SwingsToPitch, Share(Since, SwingsInSeconds))
			: Body.SwingsToPitch * (1.0f - FMath::SmoothStep(SwingsInSeconds, Body.RocksForSeconds, static_cast<float>(Since)));
	}
	const float Back = Body.RocksBackCm * ThereAndBack(Since, RocksBackInSeconds, FMath::Max(0.01f, Body.RocksForSeconds - RocksBackInSeconds));

	// ROUND THE HEAD'S OWN TURNING POINT. What hangs below that point goes forward as it pitches up.
	FTransform Place = OwnPlaceOf(Head, Time);
	Place.AddToTranslation(FRotator(0.0f, Yaw, 0.0f).RotateVector(FVector(-Back, 0.0f, 0.0f)));
	Place.SetRotation(FRotator(Pitch, Yaw, 0.0f).Quaternion() * Place.GetRotation());
	return Place;
}

FTransform FCataclysmBodyPose::PlaceOf(const FCataclysmMinionBody& Body, int32 Index, double Time) const
{
	const FCataclysmBodyPart& Part = Body.Parts[Index];
	if (Part.Job == ECataclysmBodyPartJob::Head)
	{
		return HeadPlace(Body, Part, Time);
	}
	FTransform Own = OwnPlaceOf(Part, Time);
	if (Body.WireHalfCm > 0.0f)
	{
		Own.SetLocation(Own.GetLocation() * FVector(1.0f, WireLength, 1.0f));
		Own.SetScale3D(Own.GetScale3D() * FVector(1.0f, Part.bLongAsTheWire ? WireLength : 1.0f, 1.0f));
	}
	if (Part.Job == ECataclysmBodyPartJob::Stabs)
	{
		return Own * FTransform(FRotator(0.0f, HeadYaw - StandYaw, 0.0f));
	}
	const FCataclysmBodyPart* const Head = Part.GoesWithTheHead() ? Body.Head() : nullptr;
	return Head ? Own.GetRelativeTransform(Head->PlaceOpenBy(1.0f)) * HeadPlace(Body, *Head, Time) : Own;
}

bool FCataclysmBodyPose::IsSeen(const FCataclysmMinionBody& Body, int32 Index, double Time) const
{
	const FCataclysmBodyPart& Part = Body.Parts[Index];
	if (Time < PlacedAt)
	{
		return false;
	}
	if (Part.IsAShot() && Time < ShotIsBackAt)
	{
		return false;
	}
	if (Part.Job == ECataclysmBodyPartJob::Stabs)
	{
		return Time >= StruckAt && Time < StruckAt + StabsInSeconds + SlidesInSeconds;
	}
	const bool bWentOff = WentOffAt != Never && Time >= WentOffAt;
	switch (Part.SetOff)
	{
	case ECataclysmBodyPartSetOff::Hidden:
		return !bWentOff;
	case ECataclysmBodyPartSetOff::MovesAndIsHidden:
		return !bWentOff || Time < WentOffAt + Part.SetOffSeconds;
	case ECataclysmBodyPartSetOff::RisesRoundTheEnemy:
		return bWentOff && (Part.SetOffHolds < 0.0f || Time < WentOffAt + CataclysmMinionBodiesFile::SetOffLasts(Part));
	default:
		return true;
	}
}

bool FCataclysmBodyPose::Moves(const FCataclysmMinionBody& Body, double Time) const
{
	const auto Runs = [Time](double Began, float Lasts) { return Began != Never && Time >= Began && Time < Began + Lasts; };
	bool bAny = Time < PlacedAt || Time < WentOffAt || Runs(StruckAt, Body.Head() ? Body.RocksForSeconds : 0.0f)
		|| Runs(WentOffAt, Body.HeadSpinsDegrees != 0.0f ? Body.HeadSpinsInSeconds : 0.0f)
		|| Runs(WentOffAt, Body.bHeadWhipsRound ? ShutsInSeconds : 0.0f);
	for (const FCataclysmBodyPart& Part : Body.Parts)
	{
		bAny |= Runs(Part.Opens == ECataclysmBodyPartOpens::AsArmed ? ArmedChangedAt : PlacedAt, Part.Starts + Part.Lasts)
			|| Runs(FoldsAt, static_cast<float>(OpensAgainAt - FoldsAt) + Part.Starts + Part.Lasts)
			|| Runs(ShotIsBackAt, Part.IsAShot() ? LoadsInSeconds : 0.0f)
			|| Runs(StruckAt, Part.Job == ECataclysmBodyPartJob::Stabs ? StabsInSeconds + SlidesInSeconds : 0.0f)
			|| Runs(WentOffAt, CataclysmMinionBodiesFile::SetOffLasts(Part))
			|| Runs(BackAt, LeavesItsPlace(Part) ? Part.Starts + Part.Lasts : 0.0f);
	}
	return bAny;
}

FCataclysmBodyPose FCataclysmBodyPose::FoldingUp(const FCataclysmMinionBody& Body, float& OutSeconds) const
{
	OutSeconds = 0.0f;
	for (const FCataclysmBodyPart& Part : Body.Parts)
	{
		OutSeconds = FMath::Max(OutSeconds, Part.Starts + Part.Lasts);
	}
	FCataclysmBodyPose Folds;
	Folds.PlacedAt = 0.0;
	Folds.bArmed = bArmed;
	Folds.ArmedChangedAt = bArmed ? 0.0 : Never;
	Folds.StandYaw = StandYaw;
	Folds.HeadYaw = HeadYaw;
	Folds.WireLength = WireLength;
	return Folds;
}

// ==========================================================================
// The table
// ==========================================================================

TArray<const FCataclysmMinionBody*> FCataclysmMinionBodies::All()
{
	using namespace CataclysmMinionBodiesFile;
	TArray<const FCataclysmMinionBody*> Rows;
	const auto Add = [&Rows](TConstArrayView<FCataclysmMinionBody> Some)
	{
		for (const FCataclysmMinionBody& Row : Some)
		{
			Rows.Add(&Row);
		}
	};
	if (InsteadOfTheTable)
	{
		Add(*InsteadOfTheTable);
		return Rows;
	}
	Add(CataclysmMinionBodyRows::Common());
	Add(CataclysmMinionBodyRows::Death());
	Add(CataclysmMinionBodyRows::Demonic());
	Add(CataclysmMinionBodyRows::Void());
	Add(CataclysmMinionBodyRows::War());
	return Rows;
}

FVector2D FCataclysmMinionBodies::PutDownAt(FName SkillRow)
{
	if (!SkillRow.IsNone())
	{
		for (const FCataclysmMinionBody* const Row : All())
		{
			if (Row->SkillRow && !Row->PutDownAtCm.IsZero() && SkillRow == FName(Row->SkillRow))
			{
				return Row->PutDownAtCm;
			}
		}
	}
	return FVector2D::ZeroVector;
}

bool FCataclysmMinionBodies::ComesUpRoundItsEnemy(const ACataclysmMinion& Trap)
{
	const FCataclysmMinionBody* const Body = For(Trap);
	return Body && Body->Parts.ContainsByPredicate([](const FCataclysmBodyPart& Part) { return Part.SetOff == ECataclysmBodyPartSetOff::RisesRoundTheEnemy; });
}

TArray<const FCataclysmMinionBody*> FCataclysmMinionBodies::FindAll(FName SkillRow, const FString& TypeName, FName DamageType)
{
	TArray<const FCataclysmMinionBody*> Best;
	// A ROW THAT NAMES NOTHING FITS NOTHING.
	int32 BestFit = 0;
	for (const FCataclysmMinionBody* Row : All())
	{
		const int32 Fits = CataclysmMinionBodiesFile::Fit(*Row, SkillRow, FName(*TypeName), DamageType);
		if (Fits > BestFit)
		{
			Best.Reset();
			BestFit = Fits;
		}
		if (Fits > 0 && Fits == BestFit)
		{
			Best.Add(Row);
		}
	}
	return Best;
}

const FCataclysmMinionBody* FCataclysmMinionBodies::Find(FName SkillRow, const FString& TypeName, FName DamageType)
{
	const TArray<const FCataclysmMinionBody*> Fit = FindAll(SkillRow, TypeName, DamageType);
	return Fit.IsEmpty() ? nullptr : Fit[0];
}

const FCataclysmMinionBody* FCataclysmMinionBodies::For(const ACataclysmMinion& Minion, FName AsPlacedBy)
{
	FName SkillRow = AsPlacedBy.IsNone() ? Minion.SummoningSkillRow : AsPlacedBy;
	if (SkillRow.IsNone() && Minion.bSkillTrapCastsItsOwnRow)
	{
		// A TRAP A ROW OF ITS OWN PLACED KNOWS THAT ROW, and has no summoning skill written on it.
		SkillRow = Minion.SkillTrapOwnRow.RowName;
	}
	const TArray<const FCataclysmMinionBody*> Fit = FindAll(SkillRow, Minion.TypeName, DamageTypeInside(Minion));
	// EACH THE NEXT, by its place among all minions as it was first made, so that one keeps its body however often it is asked for
	// and after a load.
	const FCataclysmMinionBody* Wears = Fit.IsEmpty() ? nullptr : Fit[Minion.BodyNumber % Fit.Num()];
	if (Wears && Wears->With)
	{
		const UCataclysmAbilitySystemComponent* const Theirs =
			Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Minion.Summoner));
		FGameplayTagContainer Asking = Minion.TypeAndPlacingSkillTags();
		if (FCataclysmWeaponSkill Inside; Minion.IsSkillTrap() && Minion.SkillTrapsSkill(Inside))
		{
			Asking.AppendTags(Inside.Tags);
		}
		while (Theirs && Wears->With && Theirs->StatForSkill(FName(Wears->WithStat), Asking, 0.0f) >= Wears->WithAtLeast)
		{
			Wears = Wears->With;
		}
	}
	return Wears;
}

FName FCataclysmMinionBodies::DamageTypeInside(const ACataclysmMinion& Minion)
{
	FCataclysmWeaponSkill Inside;
	const bool bHolds = Minion.IsSkillTrap() ? Minion.SkillTrapsSkill(Inside)
											 : Minion.IsSkillGadget() && Minion.SkillGadgetsSkill(Inside);
	return bHolds ? UCataclysmDamageCalculation::DamageTypeFromTags(Inside.Tags) : NAME_None;
}

TArray<FString> FCataclysmMinionBodies::FilesOf(const FCataclysmMinionBody& Body)
{
	using namespace CataclysmMinionBodiesFile;
	TArray<FString> Files;
	for (const FCataclysmBodyPart& Part : Body.Parts)
	{
		AddFile(Files, Part.Mesh);
		AddFile(Files, Part.Material);
	}
	AddFile(Files, Body.Skeletal);
	AddFile(Files, Body.ShotFliesAs);
	for (const TCHAR* Clip :
		 {Body.Clips.Rises, Body.Clips.Waits, Body.Clips.Walks, Body.Clips.Strikes, Body.Clips.FallsApart, Body.Clips.Flinches})
	{
		AddFile(Files, Clip);
	}
	return Files;
}

TArray<FString> FCataclysmMinionBodies::FilesFor(TConstArrayView<FCataclysmWeaponSkill> Skills)
{
	TArray<FString> Files;
	const auto Add = [&Files](const TArray<const FCataclysmMinionBody*>& Bodies)
	{
		for (const FCataclysmMinionBody* const Body : Bodies)
		{
			for (const FCataclysmMinionBody* Each = Body; Each; Each = Each->With)
			{
				for (const FString& File : FilesOf(*Each))
				{
					Files.AddUnique(File);
				}
			}
		}
	};
	for (const FCataclysmWeaponSkill& Skill : Skills)
	{
		if (!Skill.RowName.IsNone())
		{
			for (const FCataclysmMinionBody* Row : All())
			{
				if (Row->SkillRow && FName(Row->SkillRow) == Skill.RowName)
				{
					Add({Row});
				}
			}
		}
		const FName DamageType = UCataclysmDamageCalculation::DamageTypeFromTags(Skill.Tags);
		for (const FCataclysmMinionSpawn& Each : Skill.Params.Minions)
		{
			Add(FindAll(Skill.RowName, Each.Type, NAME_None));
		}
		// ANY SKILL MAY BE TURNED INTO ONE by what is worn.
		Add(FindAll(NAME_None, ACataclysmMinion::SkillTrapTypeName, DamageType));
		Add(FindAll(NAME_None, ACataclysmMinion::SkillGadgetTypeName, DamageType));
	}
	return Files;
}

UStaticMeshComponent* FCataclysmMinionBodies::MakePart(AActor& Owner, USceneComponent& On, const FCataclysmBodyPart& Part,
													   FName DamageType)
{
	UStaticMesh* const Mesh = FCataclysmReadyAssets::Get<UStaticMesh>(Part.Mesh);
	if (!Mesh)
	{
		return nullptr;
	}
	UStaticMeshComponent* const Made = NewObject<UStaticMeshComponent>(&Owner, NAME_None, RF_Transient);
	Made->SetupAttachment(&On);
	// A PICTURE: nothing is stopped by it, finds it or walks round it.
	Made->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Made->SetGenerateOverlapEvents(false);
	Made->SetCanEverAffectNavigation(false);
	Made->SetStaticMesh(Mesh);
	if (UMaterialInterface* const Paint = Part.Material ? FCataclysmReadyAssets::Get<UMaterialInterface>(Part.Material) : nullptr)
	{
		Made->SetMaterial(0, Paint);
	}
	Made->RegisterComponent();
	FLinearColor Colour, Dark;
	if (Part.bLightOfTheSkill && UCataclysmElementVisuals::ColoursFor(DamageType, Colour, Dark))
	{
		if (UMaterialInstanceDynamic* const Lit = Made->CreateDynamicMaterialInstance(0))
		{
			Lit->SetVectorParameterValue(LightParameter, Colour);
		}
	}
	return Made;
}

const FName FCataclysmMinionBodies::SeedNumber(TEXT("Seed"));
const FName FCataclysmMinionBodies::FallsAtNumber(TEXT("FallsAt"));
const FName FCataclysmMinionBodies::BurnsOutInNumber(TEXT("BurnsOutIn"));
const FName FCataclysmMinionBodies::ServedNumber(TEXT("Served"));

void FCataclysmMinionBodies::ItsGlowGoesOut(UMeshComponent& Shown, float Seconds)
{
	const UWorld* const World = Shown.GetWorld();
	TellTheMaterials(Shown, BurnsOutInNumber, Seconds);
	TellTheMaterials(Shown, FallsAtNumber, World ? static_cast<float>(World->GetTimeSeconds()) : 0.0f);
}

void FCataclysmMinionBodies::TellTheMaterials(UMeshComponent& Shown, FName Number, float Is)
{
	for (int32 Slot = 0; Slot < Shown.GetNumMaterials(); ++Slot)
	{
		UMaterialInterface* const Paint = Shown.GetMaterial(Slot);
		float Was = 0.0f;
		if (!Paint || !Paint->GetScalarParameterValue(Number, Was))
		{
			continue;
		}
		UMaterialInstanceDynamic* const Own = Cast<UMaterialInstanceDynamic>(Paint);
		if (UMaterialInstanceDynamic* const Told = Own ? Own : Shown.CreateDynamicMaterialInstance(Slot, Paint))
		{
			Told->SetScalarParameterValue(Number, Is);
		}
	}
}

FCataclysmMinionBodies::FScopedRows::FScopedRows(TConstArrayView<FCataclysmMinionBody> Rows)
{
	CataclysmMinionBodiesFile::TestRows = Rows;
	CataclysmMinionBodiesFile::InsteadOfTheTable = &CataclysmMinionBodiesFile::TestRows;
}

FCataclysmMinionBodies::FScopedRows::~FScopedRows()
{
	CataclysmMinionBodiesFile::InsteadOfTheTable = nullptr;
}
