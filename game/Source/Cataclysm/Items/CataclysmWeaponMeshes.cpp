// Copyright Stephen Dubois. All Rights Reserved.

#include "Items/CataclysmWeaponMeshes.h"
#include "Cataclysm.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmPlayerFigure.h"
#include "Data/CataclysmDataRows.h"
#include "Data/CataclysmHeldTable.h"
#include "Engine/DataTable.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmItem.h"
#include "UObject/SoftObjectPath.h"

const TCHAR* UCataclysmWeaponMeshes::TableAssetPath =
	TEXT("/Game/Data/DT_WeaponMeshes.DT_WeaponMeshes");

const FName UCataclysmWeaponMeshes::RightHandSocket = TEXT("HandGrip_R");
const FName UCataclysmWeaponMeshes::LeftHandSocket = TEXT("HandGrip_L");

const UDataTable* UCataclysmWeaponMeshes::LoadTable()
{
	const UDataTable* Table = CataclysmHeldTable::Load(TableAssetPath);
	if (!Table)
	{
		// NAMING BOTH SCRIPTS, because the two failures look the same from
		// here: the workbook never produced the CSV, or the CSV was never
		// imported as an asset. The same wording and the same reason as
		// UCataclysmItemModifiers::LoadBaseTable.
		UE_LOG(LogCataclysm, Error,
			TEXT("Could not load %s. It is produced by "
				 "tools/generate_datatable_assets.py from "
				 "game/Data/WeaponMeshes.csv, which "
				 "tools/generate_datatables.py produces from the Weapon Meshes "
				 "sheet of docs/All_Things_Cataclysm.xlsx. No weapon will be "
				 "drawn in anybody's hand until it loads."),
			TableAssetPath);
	}
	return Table;
}

namespace
{
	/** The row for a base, or null. Shared by the two functions below so they
	 *  cannot disagree about what "found" means. */
	const FCataclysmWeaponMeshRow* FindRow(const UDataTable* Table, FName Base)
	{
		if (!Table || Base.IsNone())
		{
			return nullptr;
		}

		// No warning on a miss. Both callers below decide for themselves what a
		// miss means, and a warning here would fire for the ordinary case as
		// well as the faulty one.
		return Table->FindRow<FCataclysmWeaponMeshRow>(
			Base, TEXT("UCataclysmWeaponMeshes"), /*bWarnIfRowMissing=*/false);
	}

	/**
	 * AN UNREAL ASSET PATH REPEATS THE ASSET'S NAME after the package path, and the table holds only the package path so
	 * that the sheet a person edits does not have to say everything twice.
	 */
	FString AssetPathOf(const FCataclysmWeaponMeshRow& Row)
	{
		int32 LastSlash = INDEX_NONE;
		return Row.Mesh.FindLastChar(TEXT('/'), LastSlash)
			? FString::Printf(TEXT("%s.%s"), *Row.Mesh, *Row.Mesh.Mid(LastSlash + 1))
			: Row.Mesh;
	}

	/** How large a mesh is drawn, wherever it is seen: in the hand, thrown, stuck in a body and standing in the floor. */
	FVector DrawnAt(float Scale)
	{
		return FVector(Scale > 0.0f ? Scale : 1.0f);
	}
}

/** The weapon of a type that somebody wears, the one in the hand that makes the blow first, or null. */
static const FCataclysmItem* WornOfType(const AActor* Whose, FName OfType, FName SkillRow)
{
	const UCataclysmEquipmentComponent* const Equipment = Whose ? Whose->FindComponentByClass<UCataclysmEquipmentComponent>() : nullptr;
	if (!Equipment || OfType.IsNone())
	{
		return nullptr;
	}
	// A LATER BASE'S ROW NAME IS ITS TYPE'S FIRST BASE'S WITH ITS OWN AFTER IT (`base_row_key` in tools/generate_datatables.py).
	const FString Later = OfType.ToString() + TEXT("_");
	// THE HAND THAT MAKES THE BLOW FIRST, as `FCataclysmSkillBodies::WeaponInTheHand` chooses the weapon that leaves it: two of a type take turns.
	const ACataclysmPlayerCharacter* const Player = Cast<ACataclysmPlayerCharacter>(Whose);
	const bool bLeft = Player && Player->StrikesFromTheLeft(SkillRow);
	for (const ECataclysmGearSlot Slot : {bLeft ? ECataclysmGearSlot::Weapon2 : ECataclysmGearSlot::Weapon1, bLeft ? ECataclysmGearSlot::Weapon1 : ECataclysmGearSlot::Weapon2})
	{
		const FCataclysmItem* const Worn = Equipment->EquippedAt(Slot);
		if (Worn && (Worn->Base == OfType || Worn->Base.ToString().StartsWith(Later)))
		{
			return Worn;
		}
	}
	return nullptr;
}

FName UCataclysmWeaponMeshes::WornAs(const AActor* Whose, FName OfType, FName SkillRow)
{
	const FCataclysmItem* const Worn = WornOfType(Whose, OfType, SkillRow);
	return Worn ? Worn->Base : OfType;
}

float UCataclysmWeaponMeshes::WornKept(const AActor* Whose, FName OfType, FName SkillRow)
{
	const FCataclysmItem* const Worn = Cast<ACataclysmPlayerCharacter>(Whose) ? WornOfType(Whose, OfType, SkillRow) : nullptr;
	return Worn ? CataclysmPlayerFigure::ConditionOfItem(*Worn) : CataclysmPlayerFigure::AsMade;
}

bool UCataclysmWeaponMeshes::HasAModelOfItsOwn(const UDataTable* Table, FName Base)
{
	const FCataclysmWeaponMeshRow* const Row = FindRow(Table, Base);
	FString Rest;
	return Row && Row->Mesh.Split(TEXT("/Models/Weapons/"), nullptr, &Rest) && Rest.Contains(TEXT("/"));
}

bool UCataclysmWeaponMeshes::IsWornOnTheHand(const UStaticMesh& Mesh)
{
	return Mesh.GetPathName().StartsWith(TEXT("/Game/Models/Weapons/Fist/"));
}

FString UCataclysmWeaponMeshes::AssetPathFor(const UDataTable* Table, FName Base)
{
	const FCataclysmWeaponMeshRow* const Row = FindRow(Table, Base);
	return Row && !Row->Mesh.IsEmpty() ? AssetPathOf(*Row) : FString();
}

TArray<FString> UCataclysmWeaponMeshes::AllAssetPaths(const UDataTable* Table)
{
	TArray<FString> Paths;
	if (Table && Table->GetRowStruct() == FCataclysmWeaponMeshRow::StaticStruct())
	{
		Table->ForeachRow<FCataclysmWeaponMeshRow>(TEXT("UCataclysmWeaponMeshes"),
			[&Paths](const FName&, const FCataclysmWeaponMeshRow& Row)
			{
				if (!Row.Mesh.IsEmpty())
				{
					Paths.AddUnique(AssetPathOf(Row));
				}
			});
	}
	return Paths;
}

UStaticMesh* UCataclysmWeaponMeshes::MeshFor(const UDataTable* Table, FName Base,
											 float& OutScale)
{
	const FCataclysmWeaponMeshRow* Row = FindRow(Table, Base);
	if (!Row || Row->Mesh.IsEmpty())
	{
		// OutScale IS LEFT ALONE rather than written to 1. A caller that passes
		// a scale it is already using keeps it, and a caller that passes 1 keeps
		// that. Writing here would be the only way this function could change
		// something while answering "nothing to draw".
		return nullptr;
	}

	const FString Path = AssetPathOf(*Row);

	UStaticMesh* Mesh = Cast<UStaticMesh>(FSoftObjectPath(Path).TryLoad());
	if (!Mesh)
	{
		// NOT FATAL: the character fights identically with an empty hand. But every model is ours and in git since 2026-12-31.
		UE_LOG(LogCataclysm, Warning,
			TEXT("%s names the mesh %s, which did not load, so nothing will be "
				 "drawn in the hand. See game/docs/weapon-source-assets.md."),
			*Row->BaseName, *Path);
		return nullptr;
	}

	OutScale = Row->Scale > 0.0f ? Row->Scale : 1.0f;
	return Mesh;
}

bool UCataclysmWeaponMeshes::HasRowFor(const UDataTable* Table, FName Base)
{
	return FindRow(Table, Base) != nullptr;
}

FTransform UCataclysmWeaponMeshes::GripFrom(const FVector& GripPoint, const FRotator& GripRotation, float Scale)
{
	const FVector Drawn = DrawnAt(Scale);
	const FQuat Turn = GripRotation.Quaternion();
	// THE COMPONENT DRAWS A MESH POINT P AT Turn(Drawn * P) + Location, so the grip point lands on the socket's origin
	// when Location is minus where the turn and the scale put it.
	const FVector Location = -Turn.RotateVector(GripPoint * Drawn);
	return FTransform(Turn, Location, Drawn);
}

FQuat UCataclysmWeaponMeshes::ThrownTurnFrom(const FRotator& GripRotation)
{
	// THE LAY, AS ROWS OF WHERE EACH AXIS GOES: X (the width) to Y, across the travel on the ground; Y (the flat's
	// face) to Z, up; and Z (the end away from the hand) to X, along the travel. A turn, not a mirror: the three axes
	// move round in order.
	const FMatrix Lay(FPlane(0.0f, 1.0f, 0.0f, 0.0f), FPlane(0.0f, 0.0f, 1.0f, 0.0f), FPlane(1.0f, 0.0f, 0.0f, 0.0f),
		FPlane(0.0f, 0.0f, 0.0f, 1.0f));
	// The grip turn first, then the lay.
	return Lay.ToQuat() * GripRotation.Quaternion();
}

FQuat UCataclysmWeaponMeshes::ThrownTurnFor(const UDataTable* Table, FName Base)
{
	const FCataclysmWeaponMeshRow* Row = FindRow(Table, Base);
	return ThrownTurnFrom(Row ? FRotator(Row->GripPitch, Row->GripYaw, Row->GripRoll) : FRotator::ZeroRotator);
}

FTransform UCataclysmWeaponMeshes::ThrownFor(const UDataTable* Table, FName Base, const FBoxSphereBounds& MeshBounds,
	float Scale, bool bSpins)
{
	const FCataclysmWeaponMeshRow* Row = FindRow(Table, Base);
	const FVector Drawn = DrawnAt(Scale);
	const FRotator Grip = Row ? FRotator(Row->GripPitch, Row->GripYaw, Row->GripRoll) : FRotator::ZeroRotator;
	const FQuat Turn = ThrownTurnFrom(Grip);

	if (bSpins)
	{
		// THE MIDDLE OF ITS BOUNDS AT THE SHOT'S CENTRE, so the spin turns it about its own middle.
		return FTransform(Turn, -Turn.RotateVector(MeshBounds.Origin * Drawn), Drawn);
	}

	// THE END THAT LEADS, in the mesh's own space: what the grip turn sends to +Z.
	const FVector Leading = Grip.Quaternion().Inverse().RotateVector(FVector::UpVector);
	// HOW FAR ALONG IT THE MESH REACHES: the farthest point of its bounding box in that direction.
	const FVector& Middle = MeshBounds.Origin;
	const FVector& Half = MeshBounds.BoxExtent;
	const double Lead = FVector::DotProduct(Middle, Leading) + FMath::Abs(Leading.X) * Half.X
		+ FMath::Abs(Leading.Y) * Half.Y + FMath::Abs(Leading.Z) * Half.Z;

	// The turn sends the leading direction along +X, so that end lands at `Lead` times the scale; moved back by that.
	return FTransform(Turn, -Turn.RotateVector(Leading * Lead * Drawn), Drawn);
}

FVector UCataclysmWeaponMeshes::StrikingPart(const UDataTable* Table, FName Base, const FBoxSphereBounds& MeshBounds)
{
	const FCataclysmWeaponMeshRow* Row = FindRow(Table, Base);
	const FRotator Grip = Row ? FRotator(Row->GripPitch, Row->GripYaw, Row->GripRoll) : FRotator::ZeroRotator;
	const FVector Leading = Grip.Quaternion().Inverse().RotateVector(FVector::UpVector);
	const double Lead = FVector::DotProduct(MeshBounds.Origin, Leading) + (Leading.GetAbs() | MeshBounds.BoxExtent);
	return Leading * Lead * StrikingPartOfItsLength;
}

FTransform UCataclysmWeaponMeshes::LodgedFor(const UDataTable* Table, FName Base, const FBoxSphereBounds& MeshBounds, float Scale,
	const FVector& Where, const FVector& Toward)
{
	const FCataclysmWeaponMeshRow* Row = FindRow(Table, Base);
	const FVector Drawn = DrawnAt(Scale);
	const FRotator Grip = Row ? FRotator(Row->GripPitch, Row->GripYaw, Row->GripRoll) : FRotator::ZeroRotator;
	// THE WIDTH OF THE MESH LIES ALONG X, so a weapon with an edge stands across its own way into the body, and one with a point along it.
	// ASKED OF THE TYPE, which begins the row name of each of its bases: a Reaver and a Maul are no less an axe and a hammer.
	const FString Name = Base.ToString();
	const bool bHasAPoint = !Name.StartsWith(TEXT("Weapon_Axe")) && !Name.StartsWith(TEXT("Weapon_Greataxe")) && !Name.StartsWith(TEXT("Weapon_Warhammer"));
	const FQuat Turn = FRotator(bHasAPoint ? LodgedPointPitch : LodgedEdgePitch, Toward.Rotation().Yaw, 0.0f).Quaternion() * Grip.Quaternion();
	return FTransform(Turn, Where - Turn.RotateVector(StrikingPart(Table, Base, MeshBounds) * Drawn), Drawn);
}

FTransform UCataclysmWeaponMeshes::StandingInTheFloorFor(const UDataTable* Table, FName Base, const FBoxSphereBounds& MeshBounds, float Scale,
	const FVector& Where, const FVector& Toward)
{
	const FCataclysmWeaponMeshRow* Row = FindRow(Table, Base);
	const FVector Drawn = DrawnAt(Scale);
	const FRotator Grip = Row ? FRotator(Row->GripPitch, Row->GripYaw, Row->GripRoll) : FRotator::ZeroRotator;
	const FQuat Turn = FRotator(InTheFloorPitch, Toward.Rotation().Yaw, 0.0f).Quaternion() * Grip.Quaternion();
	return FTransform(Turn, Where - Turn.RotateVector(StrikingPart(Table, Base, MeshBounds) * Drawn), Drawn);
}

FTransform UCataclysmWeaponMeshes::GripFor(const UDataTable* Table, FName Base, float Scale, bool bInTheLeftHand)
{
	const FCataclysmWeaponMeshRow* Row = FindRow(Table, Base);
	if (!Row)
	{
		return GripFrom(FVector::ZeroVector, FRotator::ZeroRotator, Scale);
	}
	FTransform Held = GripFrom(FVector(Row->GripX, Row->GripY, Row->GripZ), FRotator(Row->GripPitch, Row->GripYaw, Row->GripRoll), Scale);
	if (bInTheLeftHand && Base.ToString().StartsWith(TEXT("Weapon_Fist")))
	{
		// WHAT IS WORN ON A HAND IS MADE FOR THE RIGHT ONE: its palm looks to the mesh's +X. The left's palm looks the other way.
		Held.SetScale3D(Held.GetScale3D() * FVector(-1.0, 1.0, 1.0));
	}
	return Held;
}
