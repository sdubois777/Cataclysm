// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmWarSpearLooks.h"

#include "AbilitySystem/CataclysmEffectPlacement.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmMinionBodyComponent.h"
#include "AbilitySystem/CataclysmModelLook.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "AbilitySystem/CataclysmSkillBodies.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmWarSign.h"
#include "AbilitySystem/CataclysmWarWorn.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Camera/CameraComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

#define CATACLYSM_WAR(Name) TEXT("/Game/Models/War/SM_War_" Name ".SM_War_" Name)

namespace CataclysmWarSpearLooksFile
{
	using EMoment = ECataclysmVisualMoment;
	using ESign = ECataclysmWarSign;
	using EPiece = ACataclysmSpearPiece::EDoes;

	constexpr const TCHAR* Phalanx = TEXT("War_Spear_Support");
	constexpr const TCHAR* Impaler = TEXT("War_Spear_Heavy");
	constexpr const TCHAR* Ballista = TEXT("War_Spear_Special");

	struct FSignRow
	{
		const TCHAR* SkillRow;
		EMoment Moment;
		ESign Sign;
	};
	constexpr FSignRow Signs[] = {
		{Phalanx, EMoment::While, ESign::BannerCloth},
		{Impaler, EMoment::Pinned, ESign::Stake},
		{Impaler, EMoment::Wound, ESign::OpenCut},
		{Ballista, EMoment::Pinned, ESign::Bolt},
	};

	constexpr const TCHAR* ShieldFoot = CATACLYSM_WAR("PlankShield_foot");
	constexpr const TCHAR* ShieldPlanks = CATACLYSM_WAR("PlankShield_shield");
	constexpr const TCHAR* ShieldProp = CATACLYSM_WAR("PlankShield_prop");
	constexpr const TCHAR* ShieldCloth = CATACLYSM_WAR("PlankShield_cloth");
	constexpr const TCHAR* StakeKinds[] = {CATACLYSM_WAR("StakePlate_stake1"), CATACLYSM_WAR("StakePlate_stake2"), CATACLYSM_WAR("StakePlate_stake3")};
	constexpr const TCHAR* Clod = TEXT("/Game/Effects/Meshes/SM_FX_Stone_Flying_5.SM_FX_Stone_Flying_5");
	constexpr const TCHAR* Earth = TEXT("/Game/Effects/Materials/M_War_Slab.M_War_Slab");

	/** WHERE THE PARTS OF A SHIELD TURN, from the middle of its foot; +x is its front (`tools/models/war_spear_things.py`, Y the other way). */
	const FVector ShieldTurnsAt(0.0, 0.0, 3.0);
	const FVector PropOnTheShield(-5.0, -0.6, 31.5);
	const FVector ClothOnTheShield(2.2, 17.3, 36.0);
	constexpr float PropFoldsDegrees = 28.0f;

	/** NOT EVENLY ROUND THE MACHINE, and none as high as another. The one in the middle has the cloth. */
	constexpr float ShieldAt[] = {28.0f, 141.0f, 262.0f};
	constexpr float ShieldSize[] = {1.0f, 0.92f, 0.98f};
	/** Under the turning bow of a ballista, and nearer to a slimmer machine. */
	constexpr float RoundABallistaCm = 59.0f;
	constexpr float RoundATurretCm = 48.0f;

	/** How high a stake stands out of the floor, and how far a clod lies in it. */
	constexpr double StakeHighCm = 114.0;
	constexpr double ClodCm = 26.0;

	bool Has(FName SkillRow, TOptional<EMoment> Moment)
	{
		const auto Is = [&](const TCHAR* Row, EMoment At) { return SkillRow == FName(Row) && (!Moment || *Moment == At); };
		for (const FSignRow& Row : Signs)
		{
			if (Is(Row.SkillRow, Row.Moment))
			{
				return true;
			}
		}
		return Is(Phalanx, EMoment::Sheltered) || Is(Impaler, EMoment::AtTheDevice);
	}

	TArray<FString> FilesOf(FName SkillRow)
	{
		TArray<ESign> Its;
		for (const FSignRow& Row : Signs)
		{
			if (SkillRow == FName(Row.SkillRow))
			{
				Its.AddUnique(Row.Sign);
			}
		}
		TArray<FString> Files = FCataclysmWarSigns::FilesOf(Its);
		if (SkillRow == FName(Phalanx))
		{
			Files.Append({ShieldFoot, ShieldPlanks, ShieldProp, ShieldCloth});
		}
		if (SkillRow == FName(Impaler))
		{
			Files.Append({StakeKinds[0], StakeKinds[1], StakeKinds[2], Clod, Earth});
		}
		return Files;
	}

	void Play(const AActor& User, FName SkillRow, EMoment Moment, FName, const FCataclysmVisualPlace& Place)
	{
		if (SkillRow != FName(Impaler) || Moment != EMoment::AtTheDevice)
		{
			return;
		}
		// THE ONE WHOSE TRAP THIS IS: it stands where that went off, and the trap itself may be gone in this very moment.
		constexpr double SamePlaceCm = 40.0;
		for (TActorIterator<ACataclysmSpearPiece> It(User.GetWorld()); It; ++It)
		{
			if (It->Does() == EPiece::Tips && FVector::Dist2D(It->GetActorLocation(), Place.At) < SamePlaceCm)
			{
				It->GoOff();
			}
		}
	}

	AActor* Begin(const AActor& User, FName SkillRow, EMoment Moment, FName, const FCataclysmVisualPlace& Place, USceneComponent* On)
	{
		AActor* const Body = On ? On->GetOwner() : nullptr;
		if (!Body)
		{
			return nullptr;
		}
		if (SkillRow == FName(Phalanx) && Moment == EMoment::Sheltered)
		{
			return ACataclysmSpearPiece::Show(*Body, SkillRow, EPiece::Shields);
		}
		TArray<ACataclysmModelLook*> Shown;
		for (const FSignRow& Row : Signs)
		{
			if (Row.Moment != Moment || SkillRow != FName(Row.SkillRow))
			{
				continue;
			}
			FCataclysmWarSignAsk Ask;
			Ask.Sign = Row.Sign;
			Ask.Steps = 2;
			if (!Place.Toward.Equals(Place.At))
			{
				Ask.From = Body->GetActorLocation() + (Place.Toward - Place.At).GetSafeNormal() * 300.0;
			}
			if (FCataclysmWarWorn::Follows(Ask.Sign))
			{
				// ITS STATE KEEPS IT AND ENDS IT.
				FCataclysmWarWorn::PutOn(*Body, Ask, Place.LaidSeconds);
				continue;
			}
			Shown.Append(FCataclysmWarSigns::Show(User, *Body, Ask));
		}
		const bool bOnTheSpear = SkillRow == FName(Phalanx) && !Place.bFromADevice && !Place.bFromACopy;
		if (Shown.IsEmpty() && !bOnTheSpear)
		{
			return nullptr;
		}
		ACataclysmSpearPiece* Piece = bOnTheSpear ? ACataclysmSpearPiece::Show(*Body, SkillRow, EPiece::ClothOnTheSpear) : nullptr;
		Piece = Piece ? Piece : ACataclysmSpearPiece::Show(*Body, SkillRow, EPiece::Holds);
		if (Piece)
		{
			Piece->Keep(Shown);
		}
		return Piece;
	}

	bool End(AActor& Shown)
	{
		ACataclysmSpearPiece* const Piece = Cast<ACataclysmSpearPiece>(&Shown);
		if (Piece)
		{
			Piece->Close();
		}
		return Piece != nullptr;
	}

	/** Where a machine is seen to stand. */
	FVector FootOf(const AActor& Machine)
	{
		const UCataclysmMinionBodyComponent* const Shown = UCataclysmMinionBodyComponent::Of(&Machine);
		return Shown && Shown->GetStand() ? Shown->GetStand()->GetComponentLocation()
										  : Machine.GetActorLocation() - FVector(0.0, 0.0, Machine.GetSimpleCollisionHalfHeight());
	}

	/** Differs for each number and is the same every time. */
	float Lot(int32 Of, float Salt)
	{
		return static_cast<float>(FMath::Frac(FMath::Abs(FMath::Sin((Of + 1) * 12.9898 + Salt) * 437.585)));
	}
}

const FCataclysmOtherLook& FCataclysmWarSpearLooks::Look()
{
	using namespace CataclysmWarSpearLooksFile;
	static constexpr FCataclysmOtherLook Its{&Has, &FilesOf, &Play, &Begin, &End, nullptr};
	return Its;
}

void FCataclysmWarSpearLooks::TrapIsArmed(const ACataclysmMinion& Trap)
{
	using namespace CataclysmWarSpearLooksFile;
	FCataclysmWeaponSkill Skill;
	if (!Trap.IsSkillTrap() || Trap.IsWorn() || !Trap.SkillTrapsSkill(Skill) || Skill.RowName != FName(Impaler)
		|| ACataclysmMinion::TrapBlastGrowsCmPerSecondFor(Trap.Summoner.Get(), Skill.Tags) <= 0.0f)
	{
		return;
	}
	for (TActorIterator<ACataclysmSpearPiece> It(Trap.GetWorld()); It; ++It)
	{
		if (It->Does() == EPiece::Tips && It->WhatItIsOn() == &Trap && !It->IsClosing())
		{
			return;
		}
	}
	ACataclysmSpearPiece::Show(Trap, Skill.RowName, EPiece::Tips);
}

void FCataclysmWarSpearLooks::IsHauled(const ACataclysmMinion& Machine, FName SkillRow, float Seconds)
{
	if (ACataclysmSpearPiece* const Rope = ACataclysmSpearPiece::Show(Machine, SkillRow, ACataclysmSpearPiece::EDoes::Rope))
	{
		Rope->HaulsForSeconds = Seconds;
		Rope->PlaceTheRope();
	}
}

// ==========================================================================

ACataclysmSpearPiece::ACataclysmSpearPiece()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Anchor")));
}

UStaticMeshComponent* ACataclysmSpearPiece::Add(const TCHAR* Model, USceneComponent* To)
{
	UStaticMeshComponent* const Made = NewObject<UStaticMeshComponent>(this);
	Made->SetupAttachment(To ? To : GetRootComponent());
	Made->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Made->SetGenerateOverlapEvents(false);
	Made->SetCanEverAffectNavigation(false);
	Made->SetStaticMesh(FCataclysmReadyAssets::Get<UStaticMesh>(Model));
	Made->RegisterComponent();
	Models.Add(Made);
	return Made;
}

ACataclysmSpearPiece* ACataclysmSpearPiece::Show(const AActor& On, FName SkillRow, EDoes What)
{
	using namespace CataclysmWarSpearLooksFile;
	UWorld* const World = On.GetWorld();
	const ACharacter* const Bearer = What == EDoes::ClothOnTheSpear ? Cast<ACharacter>(&On) : nullptr;
	const UStaticMeshComponent* const Spear = Bearer ? FCataclysmSkillBodies::WeaponInTheHand(*Bearer, SkillRow) : nullptr;
	if (!World || (What == EDoes::ClothOnTheSpear && !Spear))
	{
		return nullptr;
	}
	FActorSpawnParameters Asked;
	Asked.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Asked.ObjectFlags |= RF_Transient;
	ACataclysmSpearPiece* const Made = World->SpawnActor<ACataclysmSpearPiece>(StaticClass(), FootOf(On), FRotator::ZeroRotator, Asked);
	if (!Made)
	{
		return nullptr;
	}
	Made->On = &On;
	Made->SkillRow = SkillRow;
	Made->Doing = What;
	switch (What)
	{
	case EDoes::Holds:
		Made->SetActorTickEnabled(false);
		break;
	case EDoes::ClothOnTheSpear:
		Made->TiedTo = Spear->GetStaticMesh();
		Made->Add(ShieldCloth);
		Made->Add(ShieldCloth);
		Made->PlaceTheCloth();
		break;
	case EDoes::Shields:
		Made->MakeShields();
		break;
	case EDoes::Tips:
		Made->MakeTips();
		break;
	case EDoes::Rope:
		break;
	}
	return Made;
}

int32 ACataclysmSpearPiece::EndWithTheFloor(UWorld& World)
{
	TArray<ACataclysmSpearPiece*> Left;
	for (TActorIterator<ACataclysmSpearPiece> It(&World); It; ++It)
	{
		if (IsValid(*It) && !It->On.IsValid())
		{
			Left.Add(*It);
		}
	}
	for (ACataclysmSpearPiece* const One : Left)
	{
		One->Destroy();
	}
	return Left.Num();
}

void ACataclysmSpearPiece::Keep(TConstArrayView<ACataclysmModelLook*> Signs)
{
	for (ACataclysmModelLook* const One : Signs)
	{
		Its.Add(One);
	}
}

void ACataclysmSpearPiece::Close()
{
	if (bCloses)
	{
		return;
	}
	bCloses = true;
	for (const TWeakObjectPtr<ACataclysmModelLook>& One : Its)
	{
		if (One.IsValid() && !One->IsEnding())
		{
			One->Close();
		}
	}
	if (Doing == EDoes::Holds)
	{
		Destroy();
	}
}

void ACataclysmSpearPiece::PlaceTheCloth()
{
	const ACharacter* const Bearer = Cast<ACharacter>(On.Get());
	const UStaticMeshComponent* const Spear = Bearer ? FCataclysmSkillBodies::WeaponInTheHand(*Bearer, SkillRow) : nullptr;
	const bool bSeen = Spear && Spear->IsVisible() && Spear->GetStaticMesh() == TiedTo.Get() && !Bearer->IsHidden();
	for (UStaticMeshComponent* const Strip : Models)
	{
		Strip->SetVisibility(bSeen);
	}
	if (!bSeen)
	{
		return;
	}
	const double Grip = Spear->GetRelativeTransform().InverseTransformPosition(FVector::ZeroVector).Z;
	const double End = FCataclysmSkillBodies::StrikingEndCm(*Spear), Way = End < 0.0 ? -1.0 : 1.0;
	// WITH THEIR BROAD SIDE TO WHOEVER LOOKS, as wind turns a cloth round its pole.
	const UCameraComponent* const Eye = Bearer->FindComponentByClass<UCameraComponent>();
	const float Looks = static_cast<float>(Eye ? Eye->GetComponentRotation().Yaw : Bearer->GetActorRotation().Yaw) + 180.0f;
	// THEY DROP OPEN, and are drawn up as they go.
	const float Long = FMath::Clamp(Since / 0.15f, 0.04f, 1.0f) * (bCloses ? FMath::Clamp(1.0f - ClosesSince / 0.2f, 0.04f, 1.0f) : 1.0f);
	constexpr double UnderThePointCm[] = {38.0, 52.0};
	constexpr double Large[] = {1.9, 1.4};
	for (int32 Index = 0; Index < Models.Num(); ++Index)
	{
		const FVector Top = Spear->GetComponentTransform().TransformPosition(FVector(0.0, 0.0, Grip + End - Way * UnderThePointCm[Index]));
		const float Sways = 7.0f * FMath::Sin(Since * (5.3f + 1.7f * Index) + Index);
		Models[Index]->SetWorldTransform(FTransform(FRotator(Sways, Looks + 18.0f * Index - 9.0f, 0.6f * Sways), Top, FVector(Large[Index], Large[Index], Large[Index] * Long)));
	}
}

bool ACataclysmSpearPiece::PlaceTheRope()
{
	using namespace CataclysmWarSpearLooksFile;
	const ACataclysmMinion* const Machine = Cast<ACataclysmMinion>(On.Get());
	const ACharacter* const Puller = Machine ? Cast<ACharacter>(Machine->Summoner) : nullptr;
	if (!Puller || Since >= HaulsForSeconds)
	{
		Line.End();
		return false;
	}
	constexpr double TiedAtCm = 45.0;
	const FVector Tied = FootOf(*Machine) + FVector(0.0, 0.0, TiedAtCm);
	const UStaticMeshComponent* const Spear = FCataclysmSkillBodies::WeaponInTheHand(*Puller, SkillRow);
	const FVector Hands = Spear && Spear->GetAttachParent() ? Spear->GetAttachParent()->GetSocketLocation(Spear->GetAttachSocketName()) : Puller->GetActorLocation();
	if (!Line.HasBegun())
	{
		Line.Begin(*Puller, SkillRow, FName(TEXT("War")), Tied, Hands, 1.0f);
	}
	Line.Follow(Tied, Hands, 1.0f);
	return true;
}

void ACataclysmSpearPiece::MakeShields()
{
	using namespace CataclysmWarSpearLooksFile;
	const ACataclysmMinion* const Machine = Cast<ACataclysmMinion>(On.Get());
	const UCataclysmMinionBodyComponent* const Shown = UCataclysmMinionBodyComponent::Of(On.Get());
	Yaw = Shown ? Shown->GetPose().StandYaw : static_cast<float>(On->GetActorRotation().Yaw);
	OutCm = Machine && Machine->TypeName == TEXT("Ballista") ? RoundABallistaCm : RoundATurretCm;
	for (int32 Index = 0; Index < ShieldsEach; ++Index)
	{
		// FOUR MODELS EACH, in this order: foot, planks, prop, and cloth on the middle one alone. The last two hang on the planks.
		Add(ShieldFoot);
		UStaticMeshComponent* const Planks = Add(ShieldPlanks);
		Add(ShieldProp, Planks);
		UStaticMeshComponent* const Strip = Add(ShieldCloth, Planks);
		Strip->SetRelativeLocation(ClothOnTheShield);
		Strip->SetVisibility(Index == 1);
	}
	PlaceTheShields(0.0f);
}

bool ACataclysmSpearPiece::PlaceTheShields(float DeltaSeconds)
{
	using namespace CataclysmWarSpearLooksFile;
	const AActor* const Machine = On.Get();
	const UCataclysmMinionBodyComponent* const Shown = UCataclysmMinionBodyComponent::Of(Machine);
	if (Machine)
	{
		SetActorLocation(FootOf(*Machine));
	}
	if (Shown && Since <= ComesWithAShotWithinSeconds && Shown->Now() - Shown->GetPose().StruckAt <= Since + UE_KINDA_SMALL_NUMBER)
	{
		FlatUntil = Since - static_cast<float>(Shown->Now() - Shown->GetPose().StruckAt) + LiesFlatForAShotSeconds;
	}
	// A MACHINE THAT IS NOT THERE YET has no shields either.
	const bool bIsThere = !Shown || Shown->Now() >= Shown->GetPose().PlacedAt;
	bool bAnyUp = false;
	for (int32 Index = 0; Index < ShieldsEach; ++Index)
	{
		const bool bStands = !bCloses && bIsThere && Since >= FlatUntil + OneAfterAnotherSeconds * Index;
		const float Was = Up[Index];
		Up[Index] = FMath::Clamp(Was + DeltaSeconds * (bStands ? 1.0f / ClapsUpSeconds : -1.0f / FoldsDownSeconds), 0.0f, 1.0f);
		Stood[Index] = Up[Index] < 1.0f ? -1.0f : FMath::Max(Stood[Index], 0.0f) + DeltaSeconds;
		bAnyUp |= Up[Index] > 0.0f;
		const FRotator Faces(0.0f, Yaw + ShieldAt[Index], 0.0f);
		const FVector Foot = GetActorLocation() + Faces.Vector() * OutCm;
		const float Size = ShieldSize[Index];
		// SLOWLY OFF THE FLOOR AND HARD AGAINST ITS STOP, where it shakes; and so it falls too.
		const float Rocks = Stood[Index] >= 0.0f ? 6.0f * FMath::Exp(-13.0f * Stood[Index]) * FMath::Abs(FMath::Sin(34.0f * Stood[Index])) : 0.0f;
		const float Turned = LiesAtDegrees * (1.0f - Up[Index] * Up[Index]) + Rocks;
		// IT COMES OUT FROM UNDER THE DUST and goes back there: one that lies is just under the floor.
		const double Under = -8.0 * (1.0 - FMath::Clamp(Up[Index] * 6.0f, 0.0f, 1.0f));
		UStaticMeshComponent* const Iron = Models[Index * 4];
		UStaticMeshComponent* const Planks = Models[Index * 4 + 1];
		Iron->SetWorldTransform(FTransform(Faces, Foot + FVector(0.0, 0.0, Under), FVector(Size)));
		Planks->SetWorldTransform(FTransform((FRotationMatrix(Faces).ToQuat() * FRotator(-Turned, 0.0f, 0.0f).Quaternion()).Rotator(),
											 Foot + ShieldTurnsAt * Size + FVector(0.0, 0.0, Under), FVector(Size)));
		// THE PROP DROPS LAST.
		const float Folded = 1.0f - FMath::Clamp((Up[Index] - 0.6f) / 0.4f, 0.0f, 1.0f);
		Models[Index * 4 + 2]->SetRelativeLocationAndRotation(PropOnTheShield, FRotator(PropFoldsDegrees * Folded, 0.0f, 0.0f));
		const bool bSeen = Up[Index] > 0.0f && (!Machine || !Machine->IsHidden());
		Iron->SetVisibility(bSeen);
		Planks->SetVisibility(bSeen);
		Models[Index * 4 + 2]->SetVisibility(bSeen);
		Models[Index * 4 + 3]->SetVisibility(bSeen && Index == 1);
		if (Was < 1.0f && Up[Index] >= 1.0f && Machine)
		{
			// DUST UNDER THE ONE THAT CLAPS, and none of a second machine's in its place.
			FCataclysmVisualPlace Place;
			Place.At = Foot + FVector(0.0, 0.0, 60.0);
			Place.Toward = Place.At + Faces.Vector() * 100.0;
			Place.RadiusCm = 40.0f;
			Place.bFromADevice = true;
			FCataclysmSkillVisuals::Play(Machine, SkillRow, ECataclysmVisualMoment::Rises, FName(TEXT("War")), Place);
		}
	}
	return bAnyUp || !bCloses;
}

void ACataclysmSpearPiece::MakeTips()
{
	using namespace CataclysmWarSpearLooksFile;
	UMaterialInterface* const Broken = FCataclysmReadyAssets::Get<UMaterialInterface>(Earth);
	const float Turned = 360.0f * FMath::Frac(On->GetUniqueID() * 0.618034f);
	for (int32 Index = 0; Index < MostTips; ++Index)
	{
		FTip& Tip = Tips.AddDefaulted_GetRef();
		// AS MANY ON EACH SQUARE METRE NEAR AS FAR, none in a circle with others.
		const float Share = (Index + 0.15f + 0.7f * Lot(Index, 3.1f)) / MostTips;
		Tip.OutCm = FMath::Sqrt(FMath::Lerp(FMath::Square(TipsFromCm), FMath::Square(TipsToCm), Share));
		const float Round = Turned + 137.5f * Index + 34.0f * (Lot(Index, 7.7f) - 0.5f);
		FVector At = GetActorLocation() + FRotator(0.0f, Round, 0.0f).Vector() * Tip.OutCm;
		float FloorZ = static_cast<float>(At.Z);
		CataclysmEffectPlacement::FloorSurfaceUnder(GetWorld(), At + FVector(0.0, 0.0, 60.0), FloorZ);
		At.Z = FloorZ;
		// EACH LEANS IN, more or less.
		Tip.Stands = FTransform(FRotator(0.0f, Round + 180.0f + 70.0f * (Lot(Index, 1.9f) - 0.5f), 0.0f), At, FVector(0.82 + 0.26 * Lot(Index, 5.3f)));
		// THREE MODELS EACH, unseen so far: the stake, and two clods at its foot.
		for (const TCHAR* const Model : {StakeKinds[Index % 3], Clod, Clod})
		{
			UStaticMeshComponent* const Made = Add(Model);
			Made->SetVisibility(false);
			if (Model == Clod)
			{
				Made->SetMaterial(0, Broken);
			}
		}
	}
}

int32 ACataclysmSpearPiece::TipsSeen() const
{
	int32 Seen = 0;
	for (const FTip& Tip : Tips)
	{
		Seen += Tip.Up > 0.0f ? 1 : 0;
	}
	return Seen;
}

void ACataclysmSpearPiece::GoOff()
{
	WentOffAt = WentOffAt < 0.0f ? Since : WentOffAt;
}

bool ACataclysmSpearPiece::PlaceTheTips(float DeltaSeconds)
{
	using namespace CataclysmWarSpearLooksFile;
	const ACataclysmMinion* const Trap = Cast<ACataclysmMinion>(On.Get());
	const float Gone = WentOffAt >= 0.0f ? Since - WentOffAt : -1.0f;
	constexpr float SeenLaterAtMostSeconds = 0.25f;
	TrapGoneSeconds += Trap ? 0.0f : DeltaSeconds;
	if (!Trap && Gone < 0.0f && TrapGoneSeconds > SeenLaterAtMostSeconds)
	{
		// IT IS GONE WITHOUT GOING OFF.
		bCloses = true;
	}
	if (Gone > StakesSinkAfterSeconds + StakesSinkSeconds)
	{
		if (!Trap)
		{
			return false;
		}
		// ONE THAT IS KEPT AND ARMED AGAIN begins anew, and so do its tips.
		WentOffAt = -1.0f;
	}
	float ReachCm = 0.0f;
	if (FCataclysmWeaponSkill Skill; Trap && Trap->SkillTrapsSkill(Skill))
	{
		ReachCm = Trap->GrownBlastRadiusCm(Skill.Params.RadiusCm, Skill.Tags);
	}
	const UStaticMesh* const Lump = Models[1]->GetStaticMesh();
	const double ClodIsCm = Lump ? FMath::Max(1.0, Lump->GetBounds().BoxExtent.GetMax() * 2.0) : 1.0;
	bool bAnyUp = false;
	for (int32 Index = 0; Index < Tips.Num(); ++Index)
	{
		FTip& Tip = Tips[Index];
		// ITS TIP, UP TO ONE; THEN ALL OF IT, UP TO TWO.
		const float Was = Tip.Up;
		if (Gone >= 0.0f)
		{
			if (Tip.Up > 0.0f)
			{
				const float Rises = FMath::Clamp(Gone / StakesRiseSeconds, 0.0f, 1.0f);
				const float Sinks = FMath::Clamp((Gone - StakesSinkAfterSeconds) / StakesSinkSeconds, 0.0f, 1.0f);
				Tip.Up = Sinks < 1.0f ? FMath::Max(0.01f, FMath::Lerp(1.0f + Rises, 0.0f, Sinks * Sinks)) : 0.0f;
			}
		}
		else
		{
			const bool bIsOut = !bCloses && (Trap ? ReachCm >= Tip.OutCm : Tip.Up > 0.0f);
			Tip.Up = FMath::Clamp(FMath::Min(Tip.Up, 1.0f) + DeltaSeconds * (bIsOut ? 1.0f : -1.0f) / TipComesSeconds, 0.0f, 1.0f);
		}
		bAnyUp |= Tip.Up > 0.0f;
		if (Tip.Up == Was)
		{
			continue;
		}
		for (int32 Part = 0; Part < 3; ++Part)
		{
			Models[Index * 3 + Part]->SetVisibility(Tip.Up > 0.0f && (!Trap || !Trap->IsHidden()));
		}
		const double Large = Tip.Stands.GetScale3D().X;
		const double Out = (Tip.Up <= 1.0f ? TipShowsCm * Tip.Up : FMath::Lerp(static_cast<double>(TipShowsCm), StakeHighCm, Tip.Up - 1.0)) * Large;
		FTransform At = Tip.Stands;
		At.AddToTranslation(FVector(0.0, 0.0, Out - StakeHighCm * Large));
		Models[Index * 3]->SetWorldTransform(At);
		for (int32 Side = 0; Side < 2; ++Side)
		{
			// TWO CLODS OF UNEVEN SIZE AT THE FOOT OF EACH, half in the floor: the broken earth, and no floor of its own.
			const int32 Number = Index * 2 + Side;
			const double Wide = ClodCm * (0.55 + 0.75 * Lot(Number, 2.3f)), Lifts = FMath::Min(Tip.Up, 1.0f);
			const FVector Beside = FRotator(0.0f, 360.0f * Lot(Number, 9.1f), 0.0f).Vector() * (9.0 + 8.0 * Lot(Number, 4.7f));
			Models[Index * 3 + 1 + Side]->SetWorldTransform(
				FTransform(FRotator(60.0f * Lot(Number, 6.1f), 360.0f * Lot(Number, 8.3f), 40.0f * Lot(Number, 0.7f)),
						   Tip.Stands.GetLocation() + Beside - FVector(0.0, 0.0, Wide * (0.62 - 0.44 * Lifts)), FVector(Wide / ClodIsCm)));
		}
	}
	return bAnyUp || !bCloses;
}

void ACataclysmSpearPiece::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Since += DeltaSeconds;
	ClosesSince += bCloses ? DeltaSeconds : 0.0f;
	bool bGoesOn = true;
	switch (Doing)
	{
	case EDoes::ClothOnTheSpear:
		PlaceTheCloth();
		bGoesOn = On.IsValid() && ClosesSince < 0.2f;
		break;
	case EDoes::Shields:
		if (!On.IsValid() || UCataclysmSkillEffects::IsDead(On.Get()))
		{
			// NONE STANDS ROUND A MACHINE THAT IS GONE.
			Close();
		}
		bGoesOn = PlaceTheShields(DeltaSeconds);
		break;
	case EDoes::Rope:
		bGoesOn = PlaceTheRope();
		break;
	case EDoes::Tips:
		bGoesOn = PlaceTheTips(DeltaSeconds);
		break;
	case EDoes::Holds:
		break;
	}
	if (!bGoesOn)
	{
		Close();
		Destroy();
	}
}

#undef CATACLYSM_WAR
