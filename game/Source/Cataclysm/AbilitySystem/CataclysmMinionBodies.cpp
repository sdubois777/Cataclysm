// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmMinionBodies.h"

#include "AbilitySystem/CataclysmDamageCalculation.h"
#include "AbilitySystem/CataclysmElementVisuals.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmMinionBodyRows.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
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

FTransform FCataclysmBodyPart::PlaceAfter(float Seconds) const
{
	if (Lasts <= 0.0f)
	{
		return FTransform(OpenTurned, OpenAt);
	}
	const float Along = FMath::Clamp((Seconds - Starts) / Lasts, 0.0f, 1.0f);
	// PAST THE END BY A TWENTIETH OF THE WAY AND BACK, the usual curve for it: a cubic with a square beside it.
	constexpr float Swing = 1.3f;
	const float Left = Along - 1.0f;
	const float Open = 1.0f + (Swing + 1.0f) * Left * Left * Left + Swing * Left * Left;
	const float Closed = 1.0f - Open;
	return FTransform(OpenTurned + ClosedTurned * Closed, OpenAt + ClosedMoved * Closed,
					  FVector(FMath::Max(0.01f, FMath::Lerp(1.0f, ClosedSize, Closed))));
}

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

const FCataclysmMinionBody* FCataclysmMinionBodies::Find(FName SkillRow, const FString& TypeName, FName DamageType)
{
	const FCataclysmMinionBody* Best = nullptr;
	// A ROW THAT NAMES NOTHING FITS NOTHING.
	int32 BestFit = 0;
	for (const FCataclysmMinionBody* Row : All())
	{
		const int32 Fits = CataclysmMinionBodiesFile::Fit(*Row, SkillRow, FName(*TypeName), DamageType);
		if (Fits > BestFit)
		{
			Best = Row;
			BestFit = Fits;
		}
	}
	return Best;
}

const FCataclysmMinionBody* FCataclysmMinionBodies::For(const ACataclysmMinion& Minion)
{
	// A TRAP A ROW OF ITS OWN PLACED KNOWS THAT ROW, and has no summoning skill written on it.
	const FName SkillRow = Minion.SummoningSkillRow.IsNone() && Minion.bSkillTrapCastsItsOwnRow ? Minion.SkillTrapOwnRow.RowName
																								: Minion.SummoningSkillRow;
	return Find(SkillRow, Minion.TypeName, DamageTypeInside(Minion));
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
	for (const TCHAR* Clip :
		 {Body.Clips.Rises, Body.Clips.Waits, Body.Clips.Walks, Body.Clips.Strikes, Body.Clips.FallsApart})
	{
		AddFile(Files, Clip);
	}
	return Files;
}

TArray<FString> FCataclysmMinionBodies::FilesFor(TConstArrayView<FCataclysmWeaponSkill> Skills)
{
	TArray<FString> Files;
	const auto Add = [&Files](const FCataclysmMinionBody* Body)
	{
		if (Body)
		{
			for (const FString& File : FilesOf(*Body))
			{
				Files.AddUnique(File);
			}
		}
	};
	for (const FCataclysmWeaponSkill& Skill : Skills)
	{
		const FName DamageType = UCataclysmDamageCalculation::DamageTypeFromTags(Skill.Tags);
		for (const FCataclysmMinionSpawn& Each : Skill.Params.Minions)
		{
			Add(Find(Skill.RowName, Each.Type, NAME_None));
		}
		// ANY SKILL MAY BE TURNED INTO ONE by what is worn, and some rows place a trap themselves.
		Add(Find(Skill.RowName, ACataclysmMinion::SkillTrapTypeName, DamageType));
		Add(Find(NAME_None, ACataclysmMinion::SkillGadgetTypeName, DamageType));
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

FCataclysmMinionBodies::FScopedRows::FScopedRows(TConstArrayView<FCataclysmMinionBody> Rows)
{
	CataclysmMinionBodiesFile::TestRows = Rows;
	CataclysmMinionBodiesFile::InsteadOfTheTable = &CataclysmMinionBodiesFile::TestRows;
}

FCataclysmMinionBodies::FScopedRows::~FScopedRows()
{
	CataclysmMinionBodiesFile::InsteadOfTheTable = nullptr;
}
