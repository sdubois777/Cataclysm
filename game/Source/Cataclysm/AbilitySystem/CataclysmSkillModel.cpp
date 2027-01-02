// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmSkillModel.h"

#include "AbilitySystem/CataclysmBuriedWeapon.h"
#include "AbilitySystem/CataclysmEffectPlacement.h"
#include "AbilitySystem/CataclysmElementVisuals.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "AbilitySystem/CataclysmSkillBodies.h"
#include "Character/CataclysmPlayerFigure.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameplayTagContainer.h"
#include "Items/CataclysmWeaponMeshes.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

namespace CataclysmSkillModelFile
{
	struct FRow
	{
		const TCHAR* SkillRow;
		ECataclysmVisualMoment Moment;
		ECataclysmSkillModel Kind;
		/** The base in `WeaponMeshes.csv` whose model it is, or null for the stone. */
		const TCHAR* Weapon;
	};
	constexpr FRow Rows[] = {
		{TEXT("Demonic_Spear_Heavy"), ECataclysmVisualMoment::Pinned, ECataclysmSkillModel::WeaponInTheEnemy, TEXT("Item.Weapon.Spear")},
		{TEXT("Demonic_Spear_Movement"), ECataclysmVisualMoment::Pinned, ECataclysmSkillModel::WeaponInTheEnemy, TEXT("Item.Weapon.Spear")},
		{TEXT("Demonic_Spear_Special"), ECataclysmVisualMoment::LeftBehind, ECataclysmSkillModel::WeaponInTheGround, TEXT("Item.Weapon.Spear")},
		{TEXT("Demonic_Spear_Ultimate"), ECataclysmVisualMoment::Open, ECataclysmSkillModel::WoodOfWeapons, TEXT("Item.Weapon.Spear")},
		{TEXT("Demonic_Greatsword_Support"), ECataclysmVisualMoment::While, ECataclysmSkillModel::StoneOnTheLegs, nullptr},
	};

	const FRow* Find(FName SkillRow, TOptional<ECataclysmVisualMoment> Moment)
	{
		for (const FRow& Row : Rows)
		{
			if (SkillRow == Row.SkillRow && (!Moment.IsSet() || Row.Moment == Moment.GetValue()))
			{
				return &Row;
			}
		}
		return nullptr;
	}

	/** Dark iron that rises out of the ground and sinks again, with the heat in its cracks. For the wood. */
	constexpr const TCHAR* IronPaint = TEXT("/Game/Effects/Materials/M_FX_HotIron.M_FX_HotIron");
	/**
	 * THE CRUST'S OWN STONE, on the slabs every Demonic skill throws: dark basalt that the scene lights, and only a thin seam round a plate's sides
	 * glows (`tools/generate_body_materials.py`). Until 2026-12-30 the plates wore `M_FX_Rock`, which on a lit leg was as grey as the floor.
	 */
	constexpr const TCHAR* CrustPaint = TEXT("/Game/Effects/Materials/M_FX_CrustStone.M_FX_CrustStone");
	const TCHAR* const Slabs[] = {
		TEXT("/Game/Effects/Meshes/SM_FX_Stone_Slab_1.SM_FX_Stone_Slab_1"),
		TEXT("/Game/Effects/Meshes/SM_FX_Stone_Slab_2.SM_FX_Stone_Slab_2"),
		TEXT("/Game/Effects/Meshes/SM_FX_Stone_Slab_3.SM_FX_Stone_Slab_3"),
		TEXT("/Game/Effects/Meshes/SM_FX_Stone_Slab_4.SM_FX_Stone_Slab_4")};

	/** The nearest a weapon of a wood stands to its middle, where the user is, and how much floor each has to itself. */
	constexpr float NearestCm = 170.0f;
	constexpr float FloorEachSquareCm = 325.0f * 325.0f;
	constexpr int32 FewestInAWood = 8;
	/** Along a line one stands this far after another. */
	constexpr float AlongEveryCm = 80.0f;
	/** The farthest one comes this long after the nearest. */
	constexpr float WoodRisesInSeconds = 0.45f;
	/** What lies lower or higher than this from the middle's floor is another floor. */
	constexpr float SameFloorCm = 120.0f;
	/** Longer than the last needs to sink: 0.55 seconds and three times its own lateness. */
	constexpr float WoodSinksInSeconds = 2.2f;

	/** A plate grows on in this time, falls for this long, and then is gone within the last part of it. */
	constexpr float PlateGrowsInSeconds = 0.14f;
	constexpr float PlateFallsForSeconds = 1.1f;
	constexpr float PlateShrinksInSeconds = 0.25f;
	/** How the cracks of the stone glow while it is worn, how much brighter at the first step, and how fast that is over. */
	constexpr float CracksGlow = 1.0f;
	constexpr float CracksBlaze = 1.0f;
	constexpr float BlazesForSeconds = 0.35f;
	/**
	 * STONE FIRST, AND THE GLOW ONLY AS THIN CRACKS. What glows is a seam round each plate's sides, `SeamIsWideCm` wide and `SeamIsUp` of the
	 * plate's thickness above its underside: between two plates that is a crack, and on a plate that flies its broken edge, which glows
	 * `EdgeGlowsAtTheBreak` at that moment and is dark `EdgeIsDarkAfterSeconds` later. Both its faces are dark stone. A plate is `PlateIsThick` of
	 * its width thick, so it is a shell on the leg and a piece with sides in flight, and its upper end stands out from the leg by between
	 * `LeansFrom` and that plus `LeansMore`, as bark does.
	 *
	 * UNTIL 2026-12-30 a larger copy of each plate lay under it and glowed all over. Its rim was as wide as the stones and yellow, "so the legs
	 * wear a burning net, not stone", and a plate in flight was "whole yellow on one side" and read "as scraps of paper" (the film of that day).
	 */
	constexpr float SeamIsWideCm = 1.4f;
	constexpr float SeamIsUp = 0.4f;
	constexpr float EdgeGlowsAtTheBreak = 2.0f;
	constexpr float EdgeIsDarkAfterSeconds = 0.4f;
	constexpr float PlateIsThick = 0.42f;
	constexpr float LeansFrom = 0.08f;
	constexpr float LeansMore = 0.12f;
	constexpr float TurnsUpToDegrees = 14.0f;

	/**
	 * Where a plate sits: from a bone toward the next one, how far along, to which side of the leg it faces (degrees from the front, outward), how
	 * long it is along the leg, how wide, and how far the middle of its underside stands from the bone, which is where the leg's skin is.
	 */
	struct FPlatePlace
	{
		const TCHAR* Bone;
		const TCHAR* Next;
		float Along;
		float Side;
		float LongCm;
		float WideCm;
		float OutCm;
	};
	/**
	 * A CRUST ROUND BOTH LEGS, SIXTEEN PLATES A LEG, from the feet up, right and left in turn. EIGHT AT A TIME, four a leg, one step for each second
	 * that the user stands: ankles, shins, knees, thighs. Each ring's four face the four sides of the leg, turned against the ring below, and each
	 * is longer than the rings stand apart, so they lie over one another like bark and close round the leg as a shell; the topmost four end at four
	 * heights, which is its broken upper edge.
	 *
	 * 12 TO 15 CM WIDE AND 16 TO 21 LONG. Until 2026-12-30 sixteen of 36 to 62 cm, which from the game's camera were one or two flat black plates
	 * in front of one leg; then twelve a leg, thinner and standing in the leg, between which the light body showed (the films of that day). The
	 * order asked for 8 to 15 cm each; plates of that size do not close round a shin and a thigh, so they are that wide and longer along the leg.
	 * THE LAST NUMBER IS WHERE THE SKIN IS, from the bone: an estimate of the mannequin's leg, a little inside it, so no plate floats.
	 */
	constexpr FPlatePlace OnTheLegs[] = {
		{TEXT("foot_r"), TEXT("ball_r"), 0.45f, 0.0f, 16.0f, 12.0f, 3.5f},	{TEXT("foot_l"), TEXT("ball_l"), 0.45f, 0.0f, 16.0f, 12.0f, 3.5f},
		{TEXT("calf_r"), TEXT("foot_r"), 0.90f, 45.0f, 16.0f, 12.0f, 4.2f},	{TEXT("calf_l"), TEXT("foot_l"), 0.91f, 55.0f, 16.0f, 12.0f, 4.2f},
		{TEXT("calf_r"), TEXT("foot_r"), 0.84f, 185.0f, 17.0f, 12.0f, 4.4f},	{TEXT("calf_l"), TEXT("foot_l"), 0.83f, 175.0f, 17.0f, 12.0f, 4.4f},
		{TEXT("calf_r"), TEXT("foot_r"), 0.76f, -75.0f, 17.0f, 13.0f, 4.8f},	{TEXT("calf_l"), TEXT("foot_l"), 0.77f, -65.0f, 17.0f, 13.0f, 4.8f},
		{TEXT("calf_r"), TEXT("foot_r"), 0.63f, 110.0f, 18.0f, 13.0f, 5.4f},	{TEXT("calf_l"), TEXT("foot_l"), 0.61f, 120.0f, 18.0f, 13.0f, 5.4f},
		{TEXT("calf_r"), TEXT("foot_r"), 0.51f, 5.0f, 19.0f, 13.0f, 5.6f},	{TEXT("calf_l"), TEXT("foot_l"), 0.52f, 15.0f, 19.0f, 13.0f, 5.6f},
		{TEXT("calf_r"), TEXT("foot_r"), 0.39f, 215.0f, 19.0f, 14.0f, 5.8f},	{TEXT("calf_l"), TEXT("foot_l"), 0.40f, 205.0f, 19.0f, 14.0f, 5.8f},
		{TEXT("calf_r"), TEXT("foot_r"), 0.26f, -60.0f, 18.0f, 13.0f, 5.8f},	{TEXT("calf_l"), TEXT("foot_l"), 0.25f, -50.0f, 18.0f, 13.0f, 5.8f},
		{TEXT("calf_r"), TEXT("foot_r"), 0.06f, 15.0f, 17.0f, 14.0f, 6.0f},	{TEXT("calf_l"), TEXT("foot_l"), 0.06f, 5.0f, 17.0f, 14.0f, 6.0f},
		{TEXT("thigh_r"), TEXT("calf_r"), 0.90f, 125.0f, 18.0f, 14.0f, 6.4f},	{TEXT("thigh_l"), TEXT("calf_l"), 0.89f, 135.0f, 18.0f, 14.0f, 6.4f},
		{TEXT("thigh_r"), TEXT("calf_r"), 0.80f, -40.0f, 19.0f, 14.0f, 6.8f},	{TEXT("thigh_l"), TEXT("calf_l"), 0.81f, -50.0f, 19.0f, 14.0f, 6.8f},
		{TEXT("thigh_r"), TEXT("calf_r"), 0.70f, 230.0f, 20.0f, 15.0f, 7.2f},	{TEXT("thigh_l"), TEXT("calf_l"), 0.69f, 220.0f, 20.0f, 15.0f, 7.2f},
		{TEXT("thigh_r"), TEXT("calf_r"), 0.59f, 70.0f, 20.0f, 15.0f, 7.6f},	{TEXT("thigh_l"), TEXT("calf_l"), 0.60f, 80.0f, 20.0f, 15.0f, 7.6f},
		{TEXT("thigh_r"), TEXT("calf_r"), 0.49f, 180.0f, 21.0f, 15.0f, 8.0f},	{TEXT("thigh_l"), TEXT("calf_l"), 0.47f, 170.0f, 21.0f, 15.0f, 8.0f},
		{TEXT("thigh_r"), TEXT("calf_r"), 0.39f, -75.0f, 20.0f, 15.0f, 8.4f},	{TEXT("thigh_l"), TEXT("calf_l"), 0.41f, -65.0f, 20.0f, 15.0f, 8.4f},
		{TEXT("thigh_r"), TEXT("calf_r"), 0.30f, 5.0f, 19.0f, 14.0f, 8.6f},	{TEXT("thigh_l"), TEXT("calf_l"), 0.33f, 15.0f, 19.0f, 14.0f, 8.6f}};
	static_assert(UE_ARRAY_COUNT(OnTheLegs) == ACataclysmSkillModel::MostPlates);

	UMaterialInstanceDynamic* PaintedWith(const TCHAR* Path, UObject& Owner, FName DamageType, double Now)
	{
		UMaterialInterface* const From = FCataclysmReadyAssets::Get<UMaterialInterface>(Path);
		UMaterialInstanceDynamic* const Made = From ? UMaterialInstanceDynamic::Create(From, &Owner) : nullptr;
		FLinearColor Primary;
		FLinearColor Secondary;
		if (Made && UCataclysmElementVisuals::ColoursFor(DamageType, Primary, Secondary))
		{
			Made->SetVectorParameterValue(TEXT("Fire"), Primary);
		}
		if (Made)
		{
			Made->SetScalarParameterValue(TEXT("BornAt"), static_cast<float>(Now));
		}
		return Made;
	}

	void OnlyALook(UPrimitiveComponent& Part)
	{
		Part.SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part.SetGenerateOverlapEvents(false);
		Part.SetCanEverAffectNavigation(false);
	}
}

const FCataclysmOtherLook ACataclysmSkillModel::Look = {
	[](FName SkillRow, TOptional<ECataclysmVisualMoment> Moment) { return CataclysmSkillModelFile::Find(SkillRow, Moment) != nullptr; },
	[](FName SkillRow)
	{
		using namespace CataclysmSkillModelFile;
		// NOT THE WEAPON'S OWN MODEL: it is a bought one that a checkout may lack, and the skill is then drawn without it.
		TArray<FString> Files;
		for (const FRow& Row : Rows)
		{
			if (SkillRow != Row.SkillRow)
			{
				continue;
			}
			switch (Row.Kind)
			{
			case ECataclysmSkillModel::WeaponInTheEnemy:
			case ECataclysmSkillModel::WeaponInTheGround:
				Files.AddUnique(FCataclysmSkillBodies::WeaponHeatPath);
				break;
			case ECataclysmSkillModel::WoodOfWeapons:
				Files.AddUnique(IronPaint);
				break;
			case ECataclysmSkillModel::StoneOnTheLegs:
				Files.AddUnique(CrustPaint);
				for (const TCHAR* const Slab : Slabs)
				{
					Files.AddUnique(Slab);
				}
				break;
			}
		}
		return Files;
	},
	// NONE OF THEM IS SHOWN ONCE AND GOES: each has something that keeps it.
	[](const AActor&, FName, ECataclysmVisualMoment, FName, const FCataclysmVisualPlace&) {},
	&ACataclysmSkillModel::Begin,
	&ACataclysmSkillModel::EndIt,
	&ACataclysmSkillModel::Strengthen};

ACataclysmSkillModel::ACataclysmSkillModel()
{
	PrimaryActorTick.bCanEverTick = true;
	// ONLY WHILE A PLATE GROWS OR FALLS. The spears are moved by their material, which costs the game thread nothing.
	PrimaryActorTick.bStartWithTickEnabled = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Anchor")));
}

TOptional<ECataclysmSkillModel> ACataclysmSkillModel::KindFor(FName SkillRow, ECataclysmVisualMoment Moment)
{
	const CataclysmSkillModelFile::FRow* const Row = CataclysmSkillModelFile::Find(SkillRow, Moment);
	return Row ? Row->Kind : TOptional<ECataclysmSkillModel>();
}

AActor* ACataclysmSkillModel::Begin(const AActor& User, FName SkillRow, ECataclysmVisualMoment Moment, FName DamageType,
									const FCataclysmVisualPlace& Place, USceneComponent* On)
{
	const TOptional<ECataclysmSkillModel> Asked = KindFor(SkillRow, Moment);
	UWorld* const World = User.GetWorld();
	if (!World || !Asked.IsSet())
	{
		return nullptr;
	}
	FActorSpawnParameters Told;
	Told.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Told.ObjectFlags |= RF_Transient;
	ACataclysmSkillModel* const Made = World->SpawnActor<ACataclysmSkillModel>(Place.At, FRotator::ZeroRotator, Told);
	if (!Made)
	{
		return nullptr;
	}
	Made->Kind = Asked.GetValue();
	bool bShown = false;
	switch (Made->Kind)
	{
	case ECataclysmSkillModel::WeaponInTheEnemy:
		bShown = Made->PutInTheEnemy(SkillRow, DamageType, Place, On ? On->GetOwner() : nullptr, User);
		break;
	case ECataclysmSkillModel::WeaponInTheGround:
		bShown = Made->StandInTheGround(SkillRow, DamageType, Place, User);
		break;
	case ECataclysmSkillModel::WoodOfWeapons:
		bShown = Made->RaiseAWood(SkillRow, DamageType, Place);
		break;
	case ECataclysmSkillModel::StoneOnTheLegs:
		bShown = Made->GrowOnTheLegs(DamageType, User);
		break;
	}
	if (!bShown)
	{
		Made->Destroy();
		return nullptr;
	}
	return Made;
}

bool ACataclysmSkillModel::PutInTheEnemy(FName SkillRow, FName DamageType, const FCataclysmVisualPlace& Place, AActor* Enemy, const AActor& User)
{
	const CataclysmSkillModelFile::FRow* const Row = CataclysmSkillModelFile::Find(SkillRow, ECataclysmVisualMoment::Pinned);
	const FGameplayTag Its = Row ? FGameplayTag::RequestGameplayTag(FName(Row->Weapon), /*ErrorIfNotFound=*/false) : FGameplayTag();
	if (!Enemy || !Its.IsValid())
	{
		return false;
	}
	// `Place` FACES THE ONE WHO STRUCK, and the weapon came from there.
	const FName Base = UCataclysmWeaponMeshes::WornAs(&User, UCataclysmBuriedWeapon::WeaponBaseFor(FGameplayTagContainer(Its)), SkillRow);
	if (!UCataclysmBuriedWeapon::DrawWeaponIn(Enemy, Base, Place.At + (Place.Toward - Place.At) * 200.0, Weapon,
											  UCataclysmWeaponMeshes::WornKept(&User, UCataclysmBuriedWeapon::WeaponBaseFor(FGameplayTagContainer(Its)), SkillRow)))
	{
		return false;
	}
	FCataclysmSkillBodies::HeatAModel(
		*Weapon,
		UCataclysmWeaponMeshes::StrikingPart(UCataclysmWeaponMeshes::LoadTable(), Base,
											 Weapon->GetStaticMesh()->GetBounds()),
		/*Part=*/1.4f, /*White=*/0.0f, DamageType, /*HottestInSeconds=*/3.0f);
	return true;
}

bool ACataclysmSkillModel::StandInTheGround(FName SkillRow, FName DamageType, const FCataclysmVisualPlace& Place, const AActor& User)
{
	using namespace CataclysmSkillModelFile;
	const FRow* const Row = Find(SkillRow, ECataclysmVisualMoment::LeftBehind);
	const FGameplayTag Its = Row ? FGameplayTag::RequestGameplayTag(FName(Row->Weapon), /*ErrorIfNotFound=*/false) : FGameplayTag();
	const FName Base = UCataclysmWeaponMeshes::WornAs(&User, UCataclysmBuriedWeapon::WeaponBaseFor(FGameplayTagContainer(Its)), SkillRow);
	const UDataTable* const Table = UCataclysmWeaponMeshes::LoadTable();
	float Scale = 1.0f;
	UStaticMesh* const Shape = Base.IsNone() ? nullptr : UCataclysmWeaponMeshes::MeshFor(Table, Base, Scale);
	if (!Shape)
	{
		return false;
	}
	float Floor = 0.0f;
	FVector Where = Place.At;
	Where.Z = (CataclysmEffectPlacement::FloorSurfaceUnder(GetWorld(), Where, Floor) ? Floor : static_cast<float>(Where.Z)) - 12.0f;
	// THE WAY IT CAME, which is from its user only when nothing says so: a trap may have thrown it.
	const FVector Along = Place.Toward - Place.At;
	const FVector Flew = (Along.Size2D() > 1.0 ? Along : Where - User.GetActorLocation()).GetSafeNormal2D();
	Weapon = NewObject<UStaticMeshComponent>(this);
	Weapon->SetupAttachment(GetRootComponent());
	Weapon->SetStaticMesh(Shape);
	CataclysmPlayerFigure::KeptAs(*Weapon, UCataclysmWeaponMeshes::WornKept(&User, UCataclysmBuriedWeapon::WeaponBaseFor(FGameplayTagContainer(Its)), SkillRow));
	OnlyALook(*Weapon);
	Weapon->RegisterComponent();
	Weapon->SetWorldTransform(UCataclysmWeaponMeshes::LodgedFor(Table, Base, Shape->GetBounds(), Scale, Where,
																Flew.IsNearlyZero() ? User.GetActorForwardVector() : Flew));
	FCataclysmSkillBodies::HeatAModel(*Weapon, UCataclysmWeaponMeshes::StrikingPart(Table, Base, Shape->GetBounds()), /*Part=*/0.8f, /*White=*/0.0f,
									  DamageType, /*HottestInSeconds=*/0.1f);
	return true;
}

TArray<FVector2D> ACataclysmSkillModel::PlacesInACircle(float RadiusCm)
{
	using namespace CataclysmSkillModelFile;
	const float Farthest = FMath::Max(RadiusCm - 30.0f, NearestCm);
	const int32 Count = FMath::Clamp(FMath::RoundToInt(UE_PI * FMath::Square(Farthest) / FloorEachSquareCm), FewestInAWood, MostInAWood);
	TArray<FVector2D> Places;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		// AS THE SEEDS OF A SUNFLOWER LIE, each with about the same floor to itself, and a little out of place.
		const float Share = (Index + 0.5f) / Count;
		const float Out = FMath::Sqrt(FMath::Lerp(FMath::Square(NearestCm), FMath::Square(Farthest), Share));
		const float Turn = Index * 2.39996f + FMath::FRandRange(-0.22f, 0.22f);
		Places.Add(FVector2D(FMath::Cos(Turn), FMath::Sin(Turn)) * FMath::Clamp(Out + FMath::FRandRange(-45.0f, 45.0f), NearestCm, Farthest));
	}
	return Places;
}

bool ACataclysmSkillModel::RaiseAWood(FName SkillRow, FName DamageType, const FCataclysmVisualPlace& Place)
{
	using namespace CataclysmSkillModelFile;
	const FRow* const Row = Find(SkillRow, ECataclysmVisualMoment::Open);
	const FGameplayTag Its = Row ? FGameplayTag::RequestGameplayTag(FName(Row->Weapon), /*ErrorIfNotFound=*/false) : FGameplayTag();
	const FName Base = UCataclysmBuriedWeapon::WeaponBaseFor(FGameplayTagContainer(Its));
	const UDataTable* const Table = UCataclysmWeaponMeshes::LoadTable();
	float Scale = 1.0f;
	UStaticMesh* const Shape = Base.IsNone() ? nullptr : UCataclysmWeaponMeshes::MeshFor(Table, Base, Scale);
	Paint = Shape ? PaintedWith(IronPaint, *this, DamageType, GetWorld()->GetTimeSeconds()) : nullptr;
	if (!Paint)
	{
		return false;
	}
	// THICKER THAN THE ONE IN A HAND: at its own size a shaft is one or two dots wide from the game's distance.
	Scale *= 1.6f;

	const FVector Along(Place.Toward.X - Place.At.X, Place.Toward.Y - Place.At.Y, 0.0);
	// A LINE IS SEVERAL TIMES AS LONG AS IT IS WIDE. A circle's `Toward` may lie anywhere in it.
	const bool bALine = Along.Size() > Place.RadiusCm * 2.0;
	TArray<FVector2D> Places;
	if (bALine)
	{
		const int32 Count = FMath::Clamp(FMath::RoundToInt(static_cast<float>(Along.Size()) / AlongEveryCm), FewestInAWood, MostInAWood);
		const FVector2D Way(Along.GetSafeNormal());
		const FVector2D Beside(-Way.Y, Way.X);
		for (int32 Index = 0; Index < Count; ++Index)
		{
			Places.Add(Way * (Along.Size() * (Index + 0.5) / Count)
					   + Beside * ((Index % 2 ? 1.0 : -1.0) * FMath::FRandRange(8.0f, FMath::Max(12.0f, Place.RadiusCm * 0.35f))));
		}
	}
	else
	{
		Places = PlacesInACircle(Place.RadiusCm);
	}

	Wood = NewObject<UInstancedStaticMeshComponent>(this);
	Wood->SetupAttachment(GetRootComponent());
	Wood->SetStaticMesh(Shape);
	OnlyALook(*Wood);
	Wood->SetReceivesDecals(false);
	Wood->SetNumCustomDataFloats(6);
	for (int32 Slot = 0; Slot < Shape->GetStaticMaterials().Num(); ++Slot)
	{
		Wood->SetMaterial(Slot, Paint);
	}

	const FVector Striking = UCataclysmWeaponMeshes::StrikingPart(Table, Base, Shape->GetBounds());
	const FQuat PointUp = FQuat::FindBetweenVectors(Striking.GetSafeNormal(), FVector::UpVector);
	double FarthestCm = 1.0;
	for (const FVector2D& One : Places)
	{
		FarthestCm = FMath::Max(FarthestCm, One.Size());
	}
	float MiddleZ = Place.At.Z;
	CataclysmEffectPlacement::FloorSurfaceUnder(GetWorld(), Place.At, MiddleZ);
	for (const FVector2D& One : Places)
	{
		FVector Foot(Place.At.X + One.X, Place.At.Y + One.Y, Place.At.Z);
		float ItsZ = MiddleZ;
		// NONE IN THE AIR, over a gap or in a wall. Where no floor is found at all, as in a test, every one stands as high as the middle.
		if (CataclysmEffectPlacement::FloorSurfaceUnder(GetWorld(), Foot, ItsZ) && FMath::Abs(ItsZ - MiddleZ) > SameFloorCm)
		{
			continue;
		}
		Foot.Z = ItsZ;
		// ITS POINT BETWEEN A CHEST AND A HAND ABOVE A HEAD HIGH, leaning away from the middle as if it had been driven through from there.
		const FVector Out = bALine ? FQuat(FVector::UpVector, FMath::FRandRange(-2.4f, 2.4f)).RotateVector(Along.GetSafeNormal())
								   : FVector(One.X, One.Y, 0.0).GetSafeNormal();
		const float HighCm = FMath::FRandRange(135.0f, 215.0f);
		const FQuat Leans = FQuat(FVector::CrossProduct(FVector::UpVector, Out), FMath::DegreesToRadians(FMath::FRandRange(4.0f, 21.0f)));
		const FQuat Turned = Leans * PointUp * FQuat(Striking.GetSafeNormal(), FMath::FRandRange(0.0f, UE_TWO_PI));
		const FVector Point = Foot + Leans.RotateVector(FVector::UpVector) * HighCm;
		const FTransform Stands(Turned, Point - Turned.RotateVector(Striking * Scale), FVector(Scale));
		const int32 Added = Wood->AddInstance(Stands.GetRelativeTransform(GetActorTransform()), /*bWorldSpace=*/false);
		// AS A STONE THAT RISES IS TOLD IT (`ACataclysmGroundLook::AddStone`): how late, how far, and one number of its own. AND WHERE ITS HEAD
		// LIES from its origin, because the embers stay there.
		const FVector Head = Point - Stands.GetLocation();
		const float Told[] = {WoodRisesInSeconds * static_cast<float>(One.Size() / FarthestCm), HighCm + 40.0f, FMath::FRand(),
							  static_cast<float>(Head.X), static_cast<float>(Head.Y), static_cast<float>(Head.Z)};
		Wood->SetCustomData(Added, MakeArrayView(Told), /*bMarkRenderStateDirty=*/false);
	}
	Wood->RegisterComponent();
	return Wood->GetInstanceCount() > 0;
}

int32 ACataclysmSkillModel::WeaponsStanding() const
{
	return Wood ? Wood->GetInstanceCount() : 0;
}

int32 ACataclysmSkillModel::PlatesAt(float Strength)
{
	return Strength <= 0.0f ? 0 : FMath::Clamp(FMath::CeilToInt(Strength * MostPlates - 0.001f), 1, MostPlates);
}

TArray<FVector> ACataclysmSkillModel::PlateMeasures()
{
	TArray<FVector> Measures;
	for (const CataclysmSkillModelFile::FPlatePlace& One : CataclysmSkillModelFile::OnTheLegs)
	{
		Measures.Emplace(One.LongCm, One.WideCm, One.Side);
	}
	return Measures;
}

float ACataclysmSkillModel::PlateThickCm(float WideCm)
{
	return WideCm * CataclysmSkillModelFile::PlateIsThick;
}

float ACataclysmSkillModel::EdgeGlowAfter(float FlownSeconds)
{
	const float Hot = FMath::Clamp(1.0f - FlownSeconds / CataclysmSkillModelFile::EdgeIsDarkAfterSeconds, 0.0f, 1.0f);
	return Hot * Hot;
}

int32 ACataclysmSkillModel::LeftWithoutTheTopmostRing(int32 Worn)
{
	return Worn <= 0 ? 0 : FMath::Max((Worn - 1) / PlatesInARing * PlatesInARing, 1);
}

bool ACataclysmSkillModel::GrowOnTheLegs(FName DamageType, const AActor& User)
{
	using namespace CataclysmSkillModelFile;
	const ACharacter* const Body = Cast<ACharacter>(&User);
	Legs = Body ? Body->GetMesh() : nullptr;
	if (!Legs.IsValid() || !Legs->GetSkeletalMeshAsset() || !FCataclysmReadyAssets::Get<UMaterialInterface>(CrustPaint))
	{
		return false;
	}
	FindTheFloor(User);
	const double Now = GetWorld()->GetTimeSeconds();
	const FVector Ahead = User.GetActorForwardVector();
	for (int32 Index = 0; Index < MostPlates; ++Index)
	{
		const FPlatePlace& Its = OnTheLegs[Index];
		UStaticMesh* const Shape = FCataclysmReadyAssets::Get<UStaticMesh>(Slabs[Index % UE_ARRAY_COUNT(Slabs)]);
		FPlate& State = PlateStates.AddDefaulted_GetRef();
		PlateSits.Add(FTransform::Identity);
		UStaticMeshComponent* const Plate = NewObject<UStaticMeshComponent>(this);
		Plates.Add(Plate);
		// EACH HAS ITS OWN PAINT: the edge of one that has broken off goes dark while the cracks of those still worn glow on.
		UMaterialInstanceDynamic* const ItsPaint = PaintedWith(CrustPaint, *this, DamageType, Now);
		PlatePaints.Add(ItsPaint);
		OnlyALook(*Plate);
		Plate->SetStaticMesh(Shape);
		Plate->SetMaterial(0, ItsPaint);
		Plate->SetReceivesDecals(false);
		Plate->SetVisibility(false);
		if (!Shape || !Legs->DoesSocketExist(Its.Bone) || !Legs->DoesSocketExist(Its.Next))
		{
			Plate->RegisterComponent();
			continue;
		}
		const FVector From = Legs->GetSocketLocation(Its.Bone);
		const FVector Down = (Legs->GetSocketLocation(Its.Next) - From);
		const FVector Way = Down.GetSafeNormal();
		// OUTWARD IS TO THE USER'S RIGHT ON THE RIGHT LEG and to its left on the other.
		const float Outward = FString(Its.Bone).EndsWith(TEXT("_r")) ? Its.Side : -Its.Side;
		const FVector Asked = FQuat(FVector::UpVector, FMath::DegreesToRadians(Outward)).RotateVector(Ahead);
		// ON THE FOOT IT LIES ON TOP.
		const FVector Faces = FVector::VectorPlaneProject(FString(Its.Bone).StartsWith(TEXT("foot")) ? FVector::UpVector : Asked, Way).GetSafeNormal();
		const FVector Out = Faces.IsNearlyZero() ? Ahead : Faces;
		// AS LONG, AS WIDE AND AS THICK AS IT SAYS, whatever the stone's own measures are.
		const FBoxSphereBounds Box = Shape->GetBounds();
		const FVector SizeCm = Box.BoxExtent * 2.0;
		State.Scale = SizeCm.GetMin() > 0.1 ? FVector(Its.LongCm / SizeCm.X, Its.WideCm / SizeCm.Y, PlateThickCm(Its.WideCm) / SizeCm.Z) : FVector::OneVector;
		// THE SEAM THAT GLOWS, in the stone's own measures: that high above its underside, and that wide whatever the stone is scaled by.
		const double Underside = Box.Origin.Z - Box.BoxExtent.Z;
		if (ItsPaint)
		{
			ItsPaint->SetScalarParameterValue(TEXT("Glows"), CracksGlow);
			ItsPaint->SetScalarParameterValue(TEXT("SeamZ"), static_cast<float>(Underside + SizeCm.Z * SeamIsUp));
			ItsPaint->SetScalarParameterValue(TEXT("SeamThin"), static_cast<float>(SeamIsWideCm * 0.5 / State.Scale.Z));
		}
		// NO TWO LIE ALIKE: each is turned a little on the leg and its upper end stands out, each by its own share.
		const float Share = FMath::Frac(0.618034f * (Index + 1));
		const FVector Along = FQuat(Out, FMath::DegreesToRadians((Share - 0.5f) * 2.0f * TurnsUpToDegrees)).RotateVector(Way);
		const FVector Leaning = (Out + Way * (LeansFrom + LeansMore * FMath::Frac(0.381966f * (Index + 1)))).GetSafeNormal();
		// THE MIDDLE OF ITS UNDERSIDE LIES ON THE LEG, wherever the stone's own middle is: the whole of its thickness stands out from the skin.
		const FQuat Turned = FRotationMatrix::MakeFromZX(Leaning, Along).ToQuat();
		const FVector OnTheSkin = From + Down * Its.Along + Out * Its.OutCm;
		const FTransform Sits(Turned, OnTheSkin - Turned.RotateVector(FVector(Box.Origin.X, Box.Origin.Y, Underside) * State.Scale), FVector(KINDA_SMALL_NUMBER));
		PlateSits[Index] = Sits.GetRelativeTransform(Legs->GetSocketTransform(Its.Bone));
		Plate->SetupAttachment(Legs.Get(), Its.Bone);
		Plate->SetRelativeTransform(PlateSits[Index]);
		Plate->RegisterComponent();
	}
	return true;
}

void ACataclysmSkillModel::FindTheFloor(const AActor& User)
{
	FloorZ = static_cast<float>(User.GetActorLocation().Z) - User.GetSimpleCollisionHalfHeight();
}

void ACataclysmSkillModel::WearPlates(int32 Count, bool bShatters)
{
	for (; PlatesWorn < Count; ++PlatesWorn)
	{
		FPlate& State = PlateStates[PlatesWorn];
		// ONE THAT IS STILL FALLING IS TAKEN BACK where it belongs: `BreakOff` has let go of it, so it is put on anew.
		if (State.FlownSeconds >= 0.0f)
		{
			if (Legs.IsValid())
			{
				Plates[PlatesWorn]->AttachToComponent(Legs.Get(), FAttachmentTransformRules::KeepRelativeTransform,
													  CataclysmSkillModelFile::OnTheLegs[PlatesWorn].Bone);
				Plates[PlatesWorn]->SetRelativeTransform(PlateSits[PlatesWorn]);
			}
			State.FlownSeconds = -1.0f;
		}
		State.Full = 0.0f;
		Plates[PlatesWorn]->SetVisibility(true);
		if (PlatePaints[PlatesWorn])
		{
			PlatePaints[PlatesWorn]->SetScalarParameterValue(TEXT("Glows"), CataclysmSkillModelFile::CracksGlow);
		}
	}
	while (PlatesWorn > Count)
	{
		BreakOff(--PlatesWorn, bShatters);
	}
	SetActorTickEnabled(true);
}

void ACataclysmSkillModel::BreakOff(int32 Index, bool bShatters)
{
	UStaticMeshComponent* const Plate = Plates[Index];
	FPlate& State = PlateStates[Index];
	// IT FALLS ON THE FLOOR THE USER STANDS ON NOW, which is another one after the stairs. In a leap it is still the one the leap left.
	const ACharacter* const Wearer = Legs.IsValid() ? Cast<ACharacter>(Legs->GetOwner()) : nullptr;
	if (Wearer && Wearer->GetCharacterMovement() && !Wearer->GetCharacterMovement()->IsFalling() && !Wearer->GetCharacterMovement()->IsFlying())
	{
		FindTheFloor(*Wearer);
	}
	const FVector Out = Plate->GetUpVector();
	Plate->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
	State.FlownSeconds = 0.0f;
	State.Speed = Out * (bShatters ? FMath::FRandRange(230.0f, 420.0f) : FMath::FRandRange(130.0f, 250.0f))
		+ FVector(0.0, 0.0, bShatters ? FMath::FRandRange(120.0f, 280.0f) : FMath::FRandRange(70.0f, 160.0f));
}

void ACataclysmSkillModel::Tick(float DeltaSeconds)
{
	using namespace CataclysmSkillModelFile;
	Super::Tick(DeltaSeconds);
	bool bMoves = false;
	if (Blaze > 0.0f)
	{
		// THE CRACKS OF WHAT IS STILL WORN BLAZE; what has broken off cools by its own time, below.
		Blaze = FMath::Max(Blaze - DeltaSeconds / BlazesForSeconds, 0.0f);
		for (int32 Index = 0; Index < PlatesWorn; ++Index)
		{
			if (PlatePaints[Index])
			{
				PlatePaints[Index]->SetScalarParameterValue(TEXT("Glows"), CracksGlow + CracksBlaze * Blaze * Blaze);
			}
		}
		bMoves = true;
	}
	for (int32 Index = 0; Index < Plates.Num(); ++Index)
	{
		UStaticMeshComponent* const Plate = Plates[Index];
		FPlate& State = PlateStates[Index];
		if (!Plate)
		{
			continue;
		}
		if (State.FlownSeconds >= 0.0f)
		{
			State.FlownSeconds += DeltaSeconds;
			const float Left = PlateFallsForSeconds - State.FlownSeconds;
			if (Left <= 0.0f)
			{
				Plate->SetVisibility(false);
				continue;
			}
			bMoves = true;
			// ITS BROKEN EDGE COOLS IN FLIGHT, and both its faces were dark all along.
			if (PlatePaints[Index])
			{
				PlatePaints[Index]->SetScalarParameterValue(TEXT("Glows"), EdgeGlowsAtTheBreak * EdgeGlowAfter(State.FlownSeconds));
			}
			FVector At = Plate->GetComponentLocation() + State.Speed * DeltaSeconds;
			State.Speed.Z -= 980.0f * DeltaSeconds;
			if (At.Z <= FloorZ + 2.0f)
			{
				At.Z = FloorZ + 2.0f;
				State.Speed = FVector(State.Speed.X * 0.3, State.Speed.Y * 0.3, State.Speed.Z < -150.0 ? -State.Speed.Z * 0.2 : 0.0);
			}
			else
			{
				Plate->AddWorldRotation(FRotator(340.0f * DeltaSeconds, 160.0f * DeltaSeconds, 0.0f));
			}
			Plate->SetWorldLocation(At);
			Plate->SetWorldScale3D(State.Scale * FMath::Min(Left / PlateShrinksInSeconds, 1.0f));
		}
		else if (Index < PlatesWorn && State.Full < 1.0f)
		{
			State.Full = FMath::Min(State.Full + DeltaSeconds / PlateGrowsInSeconds, 1.0f);
			// A LITTLE TOO LARGE AND BACK, as stone that breaks out.
			const float Over = State.Full - 1.0f;
			Plate->SetWorldScale3D(State.Scale * (1.0f + 2.2f * Over * Over * Over + 1.2f * Over * Over));
			bMoves = true;
		}
	}
	SetActorTickEnabled(bMoves);
}

void ACataclysmSkillModel::Strengthen(AActor& Shown, float Strength)
{
	ACataclysmSkillModel* const Its = Cast<ACataclysmSkillModel>(&Shown);
	if (!Its || Its->Kind != ECataclysmSkillModel::StoneOnTheLegs || Its->bEnding)
	{
		return;
	}
	// AT THE FIRST STEP THE TOPMOST RING BURSTS OFF AT ONCE and every crack blazes. The rest breaks off one by one, as the bonus falls, and what
	// burst off grows again only once the user stands.
	const bool bFalls = Strength < Its->ToldStrength;
	const bool bFirstStep = bFalls && Its->AtMostWhileWalking == MostPlates && Its->PlatesWorn > 0;
	if (bFirstStep)
	{
		Its->AtMostWhileWalking = LeftWithoutTheTopmostRing(Its->PlatesWorn);
		Its->Blaze = 1.0f;
	}
	else if (Strength > Its->ToldStrength)
	{
		Its->AtMostWhileWalking = MostPlates;
	}
	Its->ToldStrength = Strength;
	if (const int32 Count = FMath::Min(PlatesAt(Strength), Its->AtMostWhileWalking); Its->PlatesWorn != Count)
	{
		Its->WearPlates(Count, /*bShatters=*/bFirstStep);
	}
}

bool ACataclysmSkillModel::EndIt(AActor& Shown)
{
	using namespace CataclysmSkillModelFile;
	ACataclysmSkillModel* const Its = Cast<ACataclysmSkillModel>(&Shown);
	if (!Its)
	{
		return false;
	}
	if (Its->bEnding)
	{
		return true;
	}
	Its->bEnding = true;
	const float Now = static_cast<float>(Its->GetWorld()->GetTimeSeconds());
	switch (Its->Kind)
	{
	case ECataclysmSkillModel::WeaponInTheEnemy:
	case ECataclysmSkillModel::WeaponInTheGround:
		if (Its->Weapon)
		{
			FCataclysmSkillBodies::CoolAModel(*Its->Weapon);
		}
		Its->SetLifeSpan(0.2f);
		break;
	case ECataclysmSkillModel::WoodOfWeapons:
		Its->Paint->SetScalarParameterValue(TEXT("ClosesAt"), Now);
		Its->SetLifeSpan(WoodSinksInSeconds);
		break;
	case ECataclysmSkillModel::StoneOnTheLegs:
		while (Its->PlatesWorn > 0)
		{
			Its->BreakOff(--Its->PlatesWorn, /*bShatters=*/true);
		}
		Its->SetActorTickEnabled(true);
		Its->SetLifeSpan(PlateFallsForSeconds + 0.1f);
		break;
	}
	return true;
}

void ACataclysmSkillModel::EndPlay(const EEndPlayReason::Type Reason)
{
	// IT IS A PART OF THE ENEMY and does not go with this actor by itself.
	if (Weapon && Weapon->GetOwner() != this)
	{
		Weapon->DestroyComponent();
	}
	Super::EndPlay(Reason);
}
