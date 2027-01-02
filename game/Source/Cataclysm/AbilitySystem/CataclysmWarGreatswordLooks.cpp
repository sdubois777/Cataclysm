// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmWarGreatswordLooks.h"
#include "AbilitySystem/CataclysmEmptyHand.h"

#include "AbilitySystem/CataclysmEffectPlacement.h"
#include "AbilitySystem/CataclysmEnemyVisuals.h"
#include "AbilitySystem/CataclysmGroundLook.h"
#include "AbilitySystem/CataclysmMinionBodies.h"
#include "AbilitySystem/CataclysmMinionBodyComponent.h"
#include "AbilitySystem/CataclysmModelLook.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "AbilitySystem/CataclysmSkillBodies.h"
#include "AbilitySystem/CataclysmWarPaint.h"
#include "AbilitySystem/CataclysmWarSign.h"
#include "AbilitySystem/CataclysmWarWorn.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Camera/CameraComponent.h"
#include "Character/CataclysmPlayerFigure.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"

namespace CataclysmWarGreatswordLooksFile
{
	using EMoment = ECataclysmVisualMoment;
	using ESign = ECataclysmWarSign;
	using EPiece = ACataclysmGreatswordPiece::EDoes;

	constexpr const TCHAR* Shout = TEXT("War_Greatsword_Support");
	constexpr const TCHAR* Sentence = TEXT("War_Greatsword_Heavy");
	constexpr const TCHAR* Decree = TEXT("War_Greatsword_Ultimate");
	constexpr const TCHAR* Cleave = TEXT("War_Greatsword_Movement");
	constexpr const TCHAR* Throw = TEXT("War_Greatsword_Special");

	struct FMomentRow
	{
		const TCHAR* SkillRow;
		EMoment Moment;
	};

	/** Every moment one of them shows a model at that is no sign. */
	constexpr FMomentRow Shows[] = {
		{Shout, EMoment::Shout}, {Shout, EMoment::AllRound}, {Shout, EMoment::Open},
		{Sentence, EMoment::Eaten},
		{Decree, EMoment::Way}, {Decree, EMoment::HoldsAPlace}, {Decree, EMoment::Wound},
		{Cleave, EMoment::Arrive}, {Cleave, EMoment::LineAhead},
		{Throw, EMoment::Flight}, {Throw, EMoment::Recalled},
	};

	struct FSignRow
	{
		const TCHAR* SkillRow;
		EMoment Moment;
		ESign Sign;
		int32 Steps;
	};

	constexpr FSignRow Signs[] = {
		{Shout, EMoment::While, ESign::BannerCloth, 1},
		{Shout, EMoment::Sheltered, ESign::BannerCloth, 1},
		{Cleave, EMoment::Wound, ESign::Earth, 2},
		{Throw, EMoment::Wound, ESign::OpenCut, 2},
	};

	/** The planted banner's own cloth, which moves in the wind by its material. */
	constexpr const TCHAR* Cloth = TEXT("/Game/Models/War/SM_War_Banner_cloth.SM_War_Banner_cloth");
	/** The two largest slabs of the floor, in War's stone. The ground's row reads them in (`CataclysmWarGround.cpp`). */
	constexpr const TCHAR* Slabs[] = {TEXT("/Game/Effects/Meshes/SM_FX_Stone_Slab_6.SM_FX_Stone_Slab_6"),
									  TEXT("/Game/Effects/Meshes/SM_FX_Stone_Slab_5.SM_FX_Stone_Slab_5")};
	/** `M_War_Rock` with light earth on the side that faces away from the sun. */
	constexpr const TCHAR* SlabStone = TEXT("/Game/Effects/Materials/M_War_Slab.M_War_Slab");

	/** WHAT IS LEFT WHERE A HEAD WAS: a lump of a ragged stone's shape in dark wet flesh, and the blood that jumps out of it three times, each time lower. */
	constexpr const TCHAR* Lump = TEXT("/Game/Effects/Meshes/SM_FX_Stone_Flying_5.SM_FX_Stone_Flying_5");
	constexpr const TCHAR* Flesh = TEXT("/Game/Effects/Materials/M_War_Stump.M_War_Stump");
	constexpr const TCHAR* NeckBleeds = TEXT("/Game/Effects/Systems/Skills/NS_War_Neck_Blood.NS_War_Neck_Blood");
	/** As wide as a neck, as a share of the half of a body's height. */
	constexpr float NeckShare = 0.3f;
	constexpr const TCHAR* HeldCloth = TEXT("/Game/Effects/Materials/M_War_Cloth_Held.M_War_Cloth_Held");
	/** ON THE FLOOR IT IS ANOTHER: solid, dull, in folds, with one long edge up. `Gone` from 0 to 1 lets it sink between the stones. */
	constexpr const TCHAR* LyingCloth = TEXT("/Game/Effects/Materials/M_War_Cloth_Lies.M_War_Cloth_Lies");
	constexpr const TCHAR* ClothGoes = TEXT("/Game/Effects/Systems/Skills/NS_War_Cloth_Goes.NS_War_Cloth_Goes");

	constexpr FCataclysmRingPiece Torn[] = {{0.0f, 58.0f}, {74.0f, 33.0f}, {131.0f, 79.0f}, {221.0f, 24.0f}, {272.0f, 64.0f}};
	constexpr FCataclysmRingPiece Trodden[] = {{4.0f, 47.0f}, {57.0f, 38.0f}, {101.0f, 52.0f}, {159.0f, 34.0f}, {199.0f, 43.0f}, {248.0f, 29.0f}, {283.0f, 55.0f}};

	/** Where the point goes round, of a Decree that strikes 8 m wide. `NS_War_Decree` rolls out from the same place. */
	constexpr float TornAtShare = 230.0f / 800.0f;
	constexpr float TornInSeconds = 0.16f;
	constexpr float StaysOpenSeconds = 2.5f;
	constexpr float SplitHalfWidthCm = 30.0f;
	/** What `TearARing` makes pictures of about 1.4 m from; the trodden earth in them is about 90 cm wide. */
	constexpr float RutHalfWidthCm = 80.0f;
	/** The pole stands beside its shouter and not in it. */
	constexpr float PoleAheadCm = 85.0f;
	constexpr float SwordInTheFloorCm = 28.0f;

	/** What a `Begin` has shown, by the actor its caller holds. */
	struct FShown
	{
		TWeakObjectPtr<const AActor> User;
		TArray<TWeakObjectPtr<ACataclysmModelLook>> Looks;
		TWeakObjectPtr<ACataclysmGroundLook> Ring;
	};

	TMap<TWeakObjectPtr<AActor>, FShown>& AllShown()
	{
		static TMap<TWeakObjectPtr<AActor>, FShown> Now;
		return Now;
	}

	bool Has(FName SkillRow, TOptional<EMoment> Moment)
	{
		const auto Is = [&](const auto& Row) { return SkillRow == FName(Row.SkillRow) && (!Moment || *Moment == Row.Moment); };
		for (const FMomentRow& Row : Shows)
		{
			if (Is(Row))
			{
				return true;
			}
		}
		for (const FSignRow& Row : Signs)
		{
			if (Is(Row))
			{
				return true;
			}
		}
		return false;
	}

	void AddFilesOf(FName SkillRow, const TCHAR* Type, TArray<FString>& Files)
	{
		if (const FCataclysmMinionBody* const Body = FCataclysmMinionBodies::Find(SkillRow, Type, NAME_None))
		{
			for (const FString& File : FCataclysmMinionBodies::FilesOf(*Body))
			{
				Files.AddUnique(File);
			}
		}
	}

	/** A SKILL'S OWN GROUND IS READ IN WITH IT ALREADY, the slabs and their stone with it. */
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
		if (SkillRow == FName(Shout))
		{
			Files.AddUnique(Cloth);
			Files.Append({HeldCloth, LyingCloth, ClothGoes});
			AddFilesOf(SkillRow, FCataclysmMinionBodies::PlantedBanner, Files);
		}
		else if (SkillRow == FName(Decree))
		{
			Files.AddUnique(FCataclysmWarPaint::StripeFile());
		}
		else if (SkillRow == FName(Throw))
		{
			AddFilesOf(SkillRow, FCataclysmMinionBodies::StandingSword, Files);
			AddFilesOf(SkillRow, FCataclysmMinionBodies::StandingSplinters, Files);
		}
		if (SkillRow == FName(Sentence))
		{
			Files.Append({Lump, Flesh, NeckBleeds});
		}
		if (SkillRow == FName(Cleave))
		{
			Files.Append({Slabs[0], Slabs[1], SlabStone});
		}
		return Files;
	}

	float YawOf(const AActor& User)
	{
		return static_cast<float>(User.GetActorRotation().Yaw);
	}

	FVector OnTheFloor(const AActor& User, const FVector& At)
	{
		float FloorZ = static_cast<float>(User.GetActorLocation().Z - User.GetSimpleCollisionHalfHeight());
		CataclysmEffectPlacement::FloorSurfaceUnder(User.GetWorld(), At, FloorZ);
		return FVector(At.X, At.Y, FloorZ);
	}

	bool ABannerStandsFor(const AActor& User)
	{
		for (const auto& Each : AllShown())
		{
			if (Each.Value.User == &User && Cast<ACataclysmGreatswordPiece>(Each.Key.Get()))
			{
				return true;
			}
		}
		return false;
	}

	/** THE BROKEN SIDES AND UNDERSIDES OF STONE are nearly black in `M_War_Rock`, which is right for a stone as large as a hand. On what is as large as a
	 *  plate that side is most of what one sees, and it is earth and broken stone. The two slabs have a material of their own for it. */
	constexpr float EarthIsSeen = 5.0f;

	void ShowTheEarthOn(const AActor* Stones)
	{
		if (!Stones)
		{
			return;
		}
		for (const UStaticMeshComponent* const One : TInlineComponentArray<UStaticMeshComponent*>(Stones))
		{
			if (UMaterialInstanceDynamic* const Paint = Cast<UMaterialInstanceDynamic>(One->GetMaterial(0)))
			{
				Paint->SetScalarParameterValue(TEXT("Sides"), EarthIsSeen);
			}
		}
	}

	/** NO HEAD COMES OFF A BOSS, nor off a body that has no bone for one. It is not seen to fall: there is no model of one. */
	void TakeTheHead(const AActor* Killed)
	{
		const ACataclysmEnemyCharacter* const Enemy = Cast<ACataclysmEnemyCharacter>(Killed);
		USkeletalMeshComponent* const Body = Enemy && !Enemy->IsBoss() ? Enemy->GetMesh() : nullptr;
		const FName Head(TEXT("head"));
		if (!Body || Body->GetBoneIndex(Head) == INDEX_NONE || Body->IsBoneHiddenByName(Head))
		{
			return;
		}
		// WHERE IT WAS CUT, asked before the bone is drawn together into one point, which leaves a flat disc of the body's own colour.
		const FVector Cut = Body->GetBoneLocation(Head);
		const FName Neck = Body->GetParentBone(Head);
		Body->HideBoneByName(Head, EPhysBodyOp::PBO_None);
		UStaticMesh* const Shape = FCataclysmReadyAssets::Get<UStaticMesh>(Lump);
		UMaterialInterface* const Wet = FCataclysmReadyAssets::Get<UMaterialInterface>(Flesh);
		const double ItsCm = Shape ? Shape->GetBounds().BoxExtent.GetMax() * 2.0 : 0.0;
		if (Neck.IsNone() || ItsCm < 1.0 || !Wet)
		{
			return;
		}
		// IT HANGS ON THE NECK and goes where the body falls, and it goes with that body.
		UStaticMeshComponent* const Stump = NewObject<UStaticMeshComponent>(Body->GetOwner());
		Stump->SetupAttachment(Body, Neck);
		Stump->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Stump->SetGenerateOverlapEvents(false);
		Stump->SetCanEverAffectNavigation(false);
		Stump->SetStaticMesh(Shape);
		Stump->SetMaterial(0, Wet);
		Stump->RegisterComponent();
		// THE CAPSULE'S OWN SIZE: the dead collide with nothing, and `GetSimpleCollisionHalfHeight` calls such a body nought high.
		const float HalfHighCm = Enemy->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		Stump->SetWorldLocation(Cut);
		Stump->SetWorldScale3D(FVector(HalfHighCm * NeckShare / ItsCm));
		UNiagaraSystem* const Bleeds = FCataclysmReadyAssets::Get<UNiagaraSystem>(NeckBleeds);
		UNiagaraComponent* const Blood = !Bleeds ? nullptr : UNiagaraFunctionLibrary::SpawnSystemAttached(
			Bleeds, Stump, NAME_None, FVector::ZeroVector, FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset, /*bAutoDestroy=*/true, /*bAutoActivate=*/false);
		if (Blood)
		{
			// UPRIGHT, whichever way the neck leans.
			Blood->SetUsingAbsoluteRotation(true);
			Blood->SetWorldRotation(FRotator::ZeroRotator);
			Blood->SetUsingAbsoluteScale(true);
			Blood->SetWorldScale3D(FVector(HalfHighCm / 90.0f));
			Blood->SetTranslucentSortPriority(FCataclysmEnemyVisuals::DrawnBeforeWarnings);
			Blood->Activate(/*bReset=*/true);
		}
	}

	/** What needs nobody to end it. */
	void Play(const AActor& User, FName SkillRow, EMoment Moment, FName DamageType, const FCataclysmVisualPlace& Place)
	{
		// THE LOOKS ARE HUNG ON THE USER, whom they do not change otherwise.
		AActor& By = const_cast<AActor&>(User);
		// WHAT LIES ON THE FLOOR LIES AS THE USER LOOKS NOW, and stays so when that one turns.
		const float Yaw = YawOf(User);
		if (SkillRow == FName(Shout) && Moment == EMoment::Shout)
		{
			// NOT OUT OF THE SWORD AS WELL when the banner stands on its pole.
			if (!Place.bFromADevice && !Place.bFromACopy && !ABannerStandsFor(User))
			{
				ACataclysmGreatswordPiece::Show(User, SkillRow, DamageType, EPiece::DropsOpen, Place.At, Yaw);
			}
		}
		else if (SkillRow == FName(Shout) && Moment == EMoment::AllRound)
		{
			ACataclysmGreatswordPiece::Show(User, SkillRow, DamageType, EPiece::SlapsDown, OnTheFloor(User, Place.At), Yaw);
		}
		else if (SkillRow == FName(Sentence) && Moment == EMoment::Eaten)
		{
			// ONLY THE NEARLY DEAD LOSE THEIR HEADS, not everybody the blow kills.
			if (Place.bTearsSomethingOut)
			{
				TakeTheHead(Place.Body);
			}
		}
		else if (SkillRow == FName(Decree) && Moment == EMoment::Way)
		{
			FCataclysmTornRing Ring;
			Ring.Pieces = Torn;
			Ring.RadiusCm = Place.RadiusCm * TornAtShare;
			Ring.FacingDegrees = Yaw;
			Ring.RunsSeconds = TornInSeconds;
			Ring.bSlabs = true;
			Ring.Seconds = StaysOpenSeconds;
			ACataclysmGroundLook::TearARing(By, SkillRow, Place.At, Ring, DamageType);
		}
		else if (SkillRow == FName(Cleave) && Moment == EMoment::Arrive)
		{
			const FVector Ahead = FRotator(0.0f, Yaw, 0.0f).Vector();
			ACataclysmGroundLook::OpenALine(By, SkillRow, Place.At - Ahead * 40.0, Place.At + Ahead * Place.RadiusCm, SplitHalfWidthCm, DamageType, StaysOpenSeconds);
			ACataclysmGreatswordPiece::Show(User, SkillRow, DamageType, EPiece::TipsUp, OnTheFloor(User, Place.At), Yaw);
		}
		else if (SkillRow == FName(Cleave) && Moment == EMoment::LineAhead)
		{
			FCataclysmPlateWave Wave;
			Wave.RadiusCm = 100.0f;
			// ONE EDGE OF EACH STAYS ON THE FLOOR: its middle rises no farther than half its length allows as it tips.
			Wave.HighCm = 29.0f;
			Wave.LongCm = 85.0f;
			Wave.RunsSeconds = 0.3f;
			ACataclysmGroundLook::OpenALine(By, SkillRow, Place.At, Place.Toward, SplitHalfWidthCm, DamageType, StaysOpenSeconds);
			ShowTheEarthOn(ACataclysmGroundLook::RunAWaveAlong(By, SkillRow, Place.At, Place.Toward, Wave, DamageType));
		}
		else if (SkillRow == FName(Throw) && Moment == EMoment::Recalled)
		{
			ACataclysmSwordOnAChain::CallBackFrom(User, SkillRow, DamageType, Place.At);
		}
	}

	AActor* Begin(const AActor& User, FName SkillRow, EMoment Moment, FName DamageType, const FCataclysmVisualPlace& Place, USceneComponent* On)
	{
		for (auto It = AllShown().CreateIterator(); It; ++It)
		{
			if (!It.Key().IsValid())
			{
				It.RemoveCurrent();
			}
		}
		AActor& By = const_cast<AActor&>(User);
		const bool bByTheUser = !Place.bFromADevice && !Place.bFromACopy;
		if (SkillRow == FName(Throw) && Moment == EMoment::Flight)
		{
			return On ? ACataclysmSwordOnAChain::GoWith(User, SkillRow, DamageType, *On, bByTheUser) : nullptr;
		}
		if (SkillRow == FName(Decree) && Moment == EMoment::HoldsAPlace)
		{
			return bByTheUser ? ACataclysmSwordOnAChain::SendTo(User, SkillRow, DamageType, Place.At) : nullptr;
		}
		if (SkillRow == FName(Shout) && Moment == EMoment::Open)
		{
			const float Yaw = YawOf(User);
			const FVector Foot = OnTheFloor(User, Place.At + FRotator(0.0f, Yaw, 0.0f).Vector() * PoleAheadCm);
			ACataclysmGreatswordPiece* const Pole = ACataclysmGreatswordPiece::Show(User, SkillRow, DamageType, EPiece::Holds, Foot, Yaw);
			if (!Pole)
			{
				return nullptr;
			}
			UCataclysmMinionBodyComponent::GiveTo(*Pole, SkillRow, FCataclysmMinionBodies::PlantedBanner, Foot, Yaw, /*InsteadOf=*/nullptr);
			// AS WIDE AS IT REACHES, for as long as it stands: whoever is outside has no strips.
			FCataclysmTornRing Ring;
			Ring.Pieces = Trodden;
			Ring.RadiusCm = Place.RadiusCm;
			Ring.HalfWidthCm = RutHalfWidthCm;
			Ring.FacingDegrees = Yaw;
			Ring.RunsSeconds = 0.3f;
			FShown& Its = AllShown().Add(Pole);
			Its.User = &User;
			Its.Ring = ACataclysmGroundLook::TearARing(By, SkillRow, Place.At, Ring, DamageType);
			return Pole;
		}
		if (!On || !On->GetOwner())
		{
			return nullptr;
		}
		AActor& Body = *On->GetOwner();
		if (SkillRow == FName(Decree) && Moment == EMoment::Wound)
		{
			// THE STRIPE ENDS BY ITS OWN TIME, which is the mark's.
			FCataclysmWarPaint::Stripe(Body, Place.LaidSeconds > 0.0f ? Place.LaidSeconds : FCataclysmWarGreatswordLooks::StripeSeconds);
			return nullptr;
		}
		FShown Worn;
		Worn.User = &User;
		for (const FSignRow& Sign : Signs)
		{
			if (Sign.Moment != Moment || SkillRow != FName(Sign.SkillRow))
			{
				continue;
			}
			FCataclysmWarSignAsk Ask;
			Ask.Sign = Sign.Sign;
			Ask.Steps = Sign.Steps;
			if (!Place.Toward.Equals(Place.At))
			{
				Ask.From = Body.GetActorLocation() + (Place.Toward - Place.At).GetSafeNormal() * 300.0;
			}
			if (FCataclysmWarWorn::Follows(Ask.Sign))
			{
				// ITS STATE KEEPS IT AND ENDS IT.
				FCataclysmWarWorn::PutOn(Body, Ask, Place.LaidSeconds);
				continue;
			}
			for (ACataclysmModelLook* const Look : FCataclysmWarSigns::Show(User, Body, Ask))
			{
				Worn.Looks.Add(Look);
			}
		}
		if (Worn.Looks.IsEmpty())
		{
			return nullptr;
		}
		AActor* const First = Worn.Looks[0].Get();
		AllShown().Add(First, MoveTemp(Worn));
		return First;
	}

	bool End(AActor& Shown)
	{
		if (ACataclysmSwordOnAChain* const Sword = Cast<ACataclysmSwordOnAChain>(&Shown))
		{
			if (Sword->Does() == ACataclysmSwordOnAChain::EDoes::InTheAir)
			{
				Sword->Destroy();
			}
			else
			{
				Sword->ComeBack();
			}
			return true;
		}
		FShown Its;
		if (!AllShown().RemoveAndCopyValue(&Shown, Its))
		{
			return false;
		}
		for (const TWeakObjectPtr<ACataclysmModelLook>& One : Its.Looks)
		{
			if (One.IsValid() && !One->IsEnding())
			{
				One->Close();
			}
		}
		if (ACataclysmGroundLook* const Ring = Its.Ring.Get())
		{
			Ring->Close();
		}
		if (ACataclysmGreatswordPiece* const Pole = Cast<ACataclysmGreatswordPiece>(&Shown))
		{
			// ITS BODY SEES TO ITS OWN END (`UCataclysmMinionBodyComponent::EndPlay`).
			Pole->Destroy();
		}
		return true;
	}
}

const FCataclysmOtherLook& FCataclysmWarGreatswordLooks::Look()
{
	using namespace CataclysmWarGreatswordLooksFile;
	static constexpr FCataclysmOtherLook Its{&Has, &FilesOf, &Play, &Begin, &End, nullptr};
	return Its;
}

TConstArrayView<FCataclysmRingPiece> FCataclysmWarGreatswordLooks::TornPieces()
{
	return CataclysmWarGreatswordLooksFile::Torn;
}

TConstArrayView<FCataclysmRingPiece> FCataclysmWarGreatswordLooks::TroddenPieces()
{
	return CataclysmWarGreatswordLooksFile::Trodden;
}

// ==========================================================================
// The sword while it is not in the hand
// ==========================================================================

ACataclysmSwordOnAChain::ACataclysmSwordOnAChain()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Anchor")));
	Sword = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Sword"));
	Sword->SetupAttachment(GetRootComponent());
	Sword->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Sword->SetGenerateOverlapEvents(false);
	Sword->SetCanEverAffectNavigation(false);
	Sword->SetVisibility(false);
}

ACataclysmSwordOnAChain* ACataclysmSwordOnAChain::Of(const AActor& User)
{
	for (TActorIterator<ACataclysmSwordOnAChain> It(User.GetWorld()); It; ++It)
	{
		if (IsValid(*It) && It->User == &User && It->Hand.IsValid())
		{
			return *It;
		}
	}
	return nullptr;
}

ACataclysmSwordOnAChain* ACataclysmSwordOnAChain::Make(const AActor& User, FName SkillRow, FName DamageType, EDoes What, bool bEmptiesTheHand)
{
	const ACharacter* const Whose = Cast<ACharacter>(&User);
	UWorld* const World = User.GetWorld();
	UStaticMeshComponent* const Held = Whose && bEmptiesTheHand ? FCataclysmSkillBodies::WeaponInTheHand(*Whose, SkillRow) : nullptr;
	if (!Whose || !World || (bEmptiesTheHand && !Held))
	{
		return nullptr;
	}
	if (ACataclysmSwordOnAChain* const Before = bEmptiesTheHand ? Of(User) : nullptr)
	{
		// THE NEXT ONE TAKES THE SWORD OVER.
		Before->Destroy();
	}
	FActorSpawnParameters Asked;
	Asked.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Asked.ObjectFlags |= RF_Transient;
	ACataclysmSwordOnAChain* const Made = World->SpawnActor<ACataclysmSwordOnAChain>(StaticClass(), User.GetActorLocation(), FRotator::ZeroRotator, Asked);
	if (!Made)
	{
		return nullptr;
	}
	Made->User = Whose;
	Made->SkillRow = SkillRow;
	Made->DamageType = DamageType;
	Made->Doing = What;
	if (Held)
	{
		Made->Hand = Held;
		Made->GripCm = static_cast<float>(Held->GetRelativeTransform().InverseTransformPosition(FVector::ZeroVector).Z);
		Made->PointCm = FCataclysmSkillBodies::StrikingEndCm(*Held);
		Made->Sword->SetStaticMesh(Held->GetStaticMesh());
		CataclysmPlayerFigure::KeptLike(*Made->Sword, *Held);
		for (int32 Index = 0; Index < Held->GetNumMaterials(); ++Index)
		{
			Made->Sword->SetMaterial(Index, Held->GetMaterial(Index));
		}
		Made->Sword->SetWorldScale3D(Held->GetComponentScale());
		// OUT OF THE HAND, as every thrown weapon is (`FCataclysmEmptyHand`), until this is gone or the next attack begins.
		FCataclysmEmptyHand::While(*Held, *Made);
	}
	return Made;
}

ACataclysmSwordOnAChain* ACataclysmSwordOnAChain::GoWith(const AActor& User, FName SkillRow, FName DamageType, USceneComponent& Shot, bool bFromTheHand)
{
	ACataclysmSwordOnAChain* const Made = Make(User, SkillRow, DamageType, EDoes::InTheAir, bFromTheHand);
	if (Made)
	{
		Made->Shot = &Shot;
		Made->BeganAt = Made->RutFrom = Shot.GetComponentLocation();
	}
	return Made;
}

ACataclysmSwordOnAChain* ACataclysmSwordOnAChain::SendTo(const AActor& User, FName SkillRow, FName DamageType, const FVector& To)
{
	ACataclysmSwordOnAChain* const Made = Make(User, SkillRow, DamageType, EDoes::FliesOut, /*bEmptiesTheHand=*/true);
	if (Made)
	{
		Made->BeganAt = Made->InTheHand();
		Made->StandAt(To);
		// IN THE HAND ONE FRAME AND OUT OF IT THE NEXT: it is drawn from here on.
		Made->Sword->SetVisibility(true);
		Made->Lay(Made->BeganAt, Made->StandsAt - Made->BeganAt);
	}
	return Made;
}

ACataclysmSwordOnAChain* ACataclysmSwordOnAChain::CallBackFrom(const AActor& User, FName SkillRow, FName DamageType, const FVector& From)
{
	ACataclysmSwordOnAChain* const Made = Make(User, SkillRow, DamageType, EDoes::ComesBack, /*bEmptiesTheHand=*/true);
	if (Made)
	{
		Made->StandAt(From);
		// UNSEEN UNTIL ITS FIRST TICK: what stood or flew there is drawn for the rest of this frame.
		Made->Lay(Made->StandsAt, Made->StandsTo);
	}
	return Made;
}

void ACataclysmSwordOnAChain::StandAt(const FVector& Foot)
{
	const FVector There = CataclysmWarGreatswordLooksFile::OnTheFloor(*User, Foot);
	const FVector Flew = (There - User->GetActorLocation()).GetSafeNormal2D(UE_SMALL_NUMBER, User->GetActorForwardVector());
	StandsTo = (Flew * 0.4 - FVector::UpVector).GetSafeNormal();
	const double LongCm = FMath::Abs(PointCm) * Sword->GetComponentScale().Z;
	StandsAt = There - StandsTo * FMath::Max(LongCm - CataclysmWarGreatswordLooksFile::SwordInTheFloorCm, 0.0);
}

FVector ACataclysmSwordOnAChain::InTheHand() const
{
	return Hand.IsValid() ? Hand->GetComponentTransform().TransformPosition(FVector(0.0, 0.0, GripCm)) : GetActorLocation();
}

void ACataclysmSwordOnAChain::Lay(const FVector& Grip, const FVector& PointsTo)
{
	const FVector Up = PointsTo.GetSafeNormal(UE_SMALL_NUMBER, FVector::DownVector) * (PointCm < 0.0f ? -1.0 : 1.0);
	const FQuat Turned = FRotationMatrix::MakeFromZX(Up, FVector::CrossProduct(Up, FVector::UpVector).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector)).ToQuat();
	Sword->SetWorldLocationAndRotation(Grip - Turned.RotateVector(FVector(0.0, 0.0, GripCm * Sword->GetComponentScale().Z)), Turned);
}

bool ACataclysmSwordOnAChain::ShowsASword() const
{
	return Sword->GetStaticMesh() && Sword->GetVisibleFlag();
}

void ACataclysmSwordOnAChain::Begin(EDoes Next)
{
	Doing = Next;
	Since = 0.0f;
}

void ACataclysmSwordOnAChain::ComeBack()
{
	if (Doing == EDoes::FliesOut || Doing == EDoes::Stands)
	{
		Begin(EDoes::ComesBack);
	}
}

void ACataclysmSwordOnAChain::TearTheRutTo(const FVector& At)
{
	if (User.IsValid() && FVector::Dist2D(RutFrom, At) > 60.0)
	{
		ACataclysmGroundLook::OpenALine(const_cast<ACharacter&>(*User), SkillRow, RutFrom, At, CataclysmWarGreatswordLooksFile::RutHalfWidthCm, DamageType,
										CataclysmWarGreatswordLooksFile::StaysOpenSeconds);
	}
	RutFrom = At;
}

void ACataclysmSwordOnAChain::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Since += DeltaSeconds;
	if (!User.IsValid() || (Doing != EDoes::InTheAir && !Hand.IsValid()))
	{
		Destroy();
		return;
	}
	if (Doing == EDoes::InTheAir)
	{
		if (!Shot.IsValid())
		{
			Destroy();
			return;
		}
		SetActorLocation(Shot->GetComponentLocation());
		if (FVector::Dist2D(RutFrom, GetActorLocation()) > RutEveryCm)
		{
			TearTheRutTo(GetActorLocation());
		}
		return;
	}

	const FVector Holds = InTheHand();
	float Taut = 0.0f;
	Sword->SetVisibility(true);
	if (Doing == EDoes::FliesOut)
	{
		const float Share = FMath::Min(Since / FliesOutSeconds, 1.0f);
		// POINT FIRST, and over into the slant it stands in at the last.
		Lay(FMath::Lerp(BeganAt, StandsAt, static_cast<double>(Share)) + FVector::UpVector * 45.0 * FMath::Sin(UE_PI * Share),
			FMath::Lerp((StandsAt - BeganAt).GetSafeNormal(), StandsTo, static_cast<double>(Share * Share * Share)));
		if (Share >= 1.0f)
		{
			Begin(EDoes::Stands);
		}
	}
	else if (Doing == EDoes::ComesBack)
	{
		Taut = 1.0f;
		const float Share = FMath::Clamp((Since - PullsTautSeconds) / ComesBackSeconds, 0.0f, 1.0f);
		if (Share >= 1.0f)
		{
			// THE HAND IS FULL AGAIN in the same moment (`EndPlay`).
			Destroy();
			return;
		}
		// HILT FIRST, as the chain hangs on it.
		Lay(FMath::Lerp(StandsAt, Holds, static_cast<double>(Share * Share)) + FVector::UpVector * 35.0 * FMath::Sin(UE_PI * Share),
			FMath::Lerp(StandsTo, (StandsAt - Holds).GetSafeNormal(), static_cast<double>(FMath::Min(Share * 4.0f, 1.0f))));
	}
	const FVector Grip = Sword->GetComponentTransform().TransformPosition(FVector(0.0, 0.0, GripCm));
	if (!Chain.HasBegun())
	{
		Chain.Begin(*User, SkillRow, DamageType, Holds, Grip, Taut);
	}
	Chain.Follow(Holds, Grip, Taut);
}

void ACataclysmSwordOnAChain::EndPlay(const EEndPlayReason::Type Reason)
{
	Chain.End();
	FCataclysmEmptyHand::NoLonger(*this);
	Hand.Reset();
	if (Reason == EEndPlayReason::Destroyed && Doing == EDoes::InTheAir && GetWorld() && !GetWorld()->bIsTearingDown)
	{
		// THE LAST PIECE OF THE RUT, to where it stopped.
		TearTheRutTo(Shot.IsValid() ? Shot->GetComponentLocation() : GetActorLocation());
	}
	Super::EndPlay(Reason);
}

// ==========================================================================
// The banner's cloth and the two slabs
// ==========================================================================

ACataclysmGreatswordPiece::ACataclysmGreatswordPiece()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Anchor")));
}

UStaticMeshComponent* ACataclysmGreatswordPiece::Add(const TCHAR* Model)
{
	UStaticMeshComponent* const Made = NewObject<UStaticMeshComponent>(this);
	Made->SetupAttachment(GetRootComponent());
	Made->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Made->SetGenerateOverlapEvents(false);
	Made->SetCanEverAffectNavigation(false);
	Made->SetStaticMesh(FCataclysmReadyAssets::Get<UStaticMesh>(Model));
	Made->RegisterComponent();
	Models.Add(Made);
	return Made;
}

ACataclysmGreatswordPiece* ACataclysmGreatswordPiece::Show(const AActor& User, FName SkillRow, FName DamageType, EDoes What, const FVector& At, float Yaw)
{
	using namespace CataclysmWarGreatswordLooksFile;
	UWorld* const World = User.GetWorld();
	const ACharacter* const Whose = Cast<ACharacter>(&User);
	if (!World || (What == EDoes::DropsOpen && (!Whose || !FCataclysmSkillBodies::WeaponInTheHand(*Whose, SkillRow))))
	{
		return nullptr;
	}
	FActorSpawnParameters Asked;
	Asked.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Asked.ObjectFlags |= RF_Transient;
	ACataclysmGreatswordPiece* const Made = World->SpawnActor<ACataclysmGreatswordPiece>(StaticClass(), At, FRotator(0.0f, Yaw, 0.0f), Asked);
	if (!Made)
	{
		return nullptr;
	}
	Made->User = Whose;
	Made->SkillRow = SkillRow;
	Made->DamageType = DamageType;
	Made->Doing = What;
	if (What == EDoes::Holds)
	{
		Made->SetActorTickEnabled(false);
	}
	else if (What == EDoes::TipsUp)
	{
		for (const TCHAR* const Slab : Slabs)
		{
			if (UMaterialInterface* const Stone = FCataclysmReadyAssets::Get<UMaterialInterface>(SlabStone))
			{
				Made->Add(Slab)->SetMaterial(0, UMaterialInstanceDynamic::Create(Stone, Made));
			}
		}
	}
	else
	{
		UStaticMeshComponent* const Banner = Made->Add(Cloth);
		UMaterialInterface* const Its = FCataclysmReadyAssets::Get<UMaterialInterface>(What == EDoes::DropsOpen ? HeldCloth : LyingCloth);
		if (Its)
		{
			Banner->SetMaterial(0, What == EDoes::DropsOpen ? Its : UMaterialInstanceDynamic::Create(Its, Made));
		}
	}
	Made->Place();
	return Made;
}

void ACataclysmGreatswordPiece::Place()
{
	const FVector Ahead = GetActorForwardVector();
	if (Doing == EDoes::DropsOpen && User.IsValid())
	{
		const UStaticMeshComponent* const Held = FCataclysmSkillBodies::WeaponInTheHand(*User, SkillRow);
		if (!Held)
		{
			return;
		}
		// FROM UNDER THE POMMEL, a hand's width beyond the grip on the other side than the point.
		constexpr double BeyondTheGripCm = 18.0;
		const double Grip = Held->GetRelativeTransform().InverseTransformPosition(FVector::ZeroVector).Z;
		FVector Top = Held->GetComponentTransform().TransformPosition(
			FVector(0.0, 0.0, Grip + (FCataclysmSkillBodies::StrikingEndCm(*Held) < 0.0f ? BeyondTheGripCm : -BeyondTheGripCm)));
		// IT DROPS OPEN and swings a little past its length.
		const float Opens = FMath::Clamp(Since / ClothOpensSeconds, 0.0f, 1.0f);
		double Long = 1.25 * (Opens * Opens + 0.12f * FMath::Sin(UE_PI * Opens));
		// AS THE SWORD COMES DOWN THE CLOTH IS LET GO where it hung, falls straight down and sinks together on the floor. It went down with the hands before, and
		// lay round the hips.
		HighestCm = FMath::Max(HighestCm, Top.Z);
		if (LetGoSince < 0.0f && (Top.Z < HighestCm - LetsGoBelowCm || Since >= ClothHangsSeconds))
		{
			LetGoSince = Since;
			LetGoAt = FVector(Top.X, Top.Y, HighestCm);
		}
		if (LetGoSince >= 0.0f)
		{
			const double Falls = Since - LetGoSince, FloorCm = User->GetActorLocation().Z - User->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
			const double ItsCm = Models[0]->GetStaticMesh() ? Models[0]->GetStaticMesh()->GetBounds().BoxExtent.Z * 2.0 : 0.0;
			Top = LetGoAt - FVector::UpVector * (490.0 * Falls * Falls);
			const double AboveCm = Top.Z - FloorCm;
			bIsDown = AboveCm < 3.0 || ItsCm < 1.0;
			Long = bIsDown ? 0.0 : FMath::Min(Long, AboveCm / ItsCm);
		}
		// IT HANGS ON THE BODY'S OWN SWORD, and so turns with that; straight down whichever way the sword leans.
		// WITH ITS BROAD SIDE TO WHOEVER LOOKS, as wind turns a cloth round its pole: edge on it was a dark line beside the sword. And behind the sword, so that
		// it does not lie over the one who holds it.
		const UCameraComponent* const Eye = User->FindComponentByClass<UCameraComponent>();
		const float Looks = Eye ? static_cast<float>(Eye->GetComponentRotation().Yaw) : static_cast<float>(User->GetActorRotation().Yaw);
		Models[0]->SetWorldTransform(FTransform(FRotator(9.0f * FMath::Sin(Since * 11.0f) * (1.0f - Opens * 0.6f), Looks + 14.0f + 6.0f * FMath::Sin(Since * 7.0f), 0.0f),
												Top + FRotator(0.0f, Looks, 0.0f).Vector() * 14.0, FVector(1.0, 1.35, FMath::Max(Long, 0.02))));
	}
	else if (Doing == EDoes::SlapsDown)
	{
		// OUT OF THE AIR, faster and faster, and one end before the other. It lies ahead of its user. Its material sinks it at the end, the torn ends first.
		constexpr float FallsSeconds = 0.17f, BeginsHighCm = 175.0f;
		const float Fallen = FMath::Min(Since / FallsSeconds, 1.0f);
		const double High = BeginsHighCm * (1.0f - Fallen * Fallen) + 2.0f;
		const double Hangs = FMath::DegreesToRadians(55.0 * (1.0 - Fallen));
		// ITS TOP EDGE IS NEAREST TO THE USER, and it goes on from there along the floor.
		const FVector Runs = Ahead * FMath::Cos(Hangs) - FVector::UpVector * FMath::Sin(Hangs);
		Models[0]->SetWorldTransform(FTransform(FRotationMatrix::MakeFromZX(-Runs, FVector::UpVector).ToQuat(), GetActorLocation() + Ahead * 60.0 + FVector::UpVector * High,
												// WITHOUT THE FOLDS IT HANGS IN: with them it seemed to stay in the air. Those it lies in are its material's.
												FVector(FMath::Lerp(1.0f, 0.12f, Fallen), 1.35, 1.25)));
		const float Gone = FMath::Clamp((Since - ClothLiesSeconds) / ClothSinksSeconds, 0.0f, 1.0f);
		if (UMaterialInstanceDynamic* const Its = Cast<UMaterialInstanceDynamic>(Models[0]->GetMaterial(0)))
		{
			Its->SetScalarParameterValue(TEXT("Gone"), Gone);
		}
		if (Gone > 0.0f && !bCrumbled)
		{
			bCrumbled = true;
			if (UNiagaraSystem* const Dust = FCataclysmReadyAssets::Get<UNiagaraSystem>(CataclysmWarGreatswordLooksFile::ClothGoes))
			{
				if (UNiagaraComponent* const Made = UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Dust, GetActorLocation() + Ahead * (60.0 + 78.0), GetActorRotation()))
				{
					Made->SetVariableFloat(TEXT("Floor"), 0.0f);
					Made->SetTranslucentSortPriority(FCataclysmEnemyVisuals::DrawnBeforeWarnings);
				}
			}
		}
	}
	else if (Doing == EDoes::TipsUp)
	{
		const FVector Right(-Ahead.Y, Ahead.X, 0.0);
		const float Tips = FMath::Min(Since / TipsInSeconds, 1.0f), Settles = FMath::Max(Since - TipsInSeconds, 0.0f);
		// LIKE A TRAPDOOR, NOT QUITE UPRIGHT, and it rocks once. Never past that: it would hang over its own hinge.
		const float Degrees = 79.0f * FMath::InterpEaseOut(0.0f, 1.0f, Tips, 2.0f) + (Tips >= 1.0f ? 7.0f * FMath::Exp(-9.0f * Settles) * FMath::Sin(26.0f * Settles) : 0.0f);
		const double Angle = FMath::DegreesToRadians(static_cast<double>(Degrees));
		// IT GIVES WAY FROM BELOW until it is as high as a knee, and there it breaks: what is left goes under its own pieces.
		const float Falls = FMath::Clamp((Since - CrumblesAfterSeconds) / FallsToTheKneeSeconds, 0.0f, 1.0f);
		const float Breaks = FMath::Clamp((Since - CrumblesAfterSeconds - FallsToTheKneeSeconds) / 0.09f, 0.0f, 1.0f);
		const double Under = (ManHighCm - KneeHighCm) * Falls * Falls + (KneeHighCm + 12.0) * Breaks;
		// ITS LOWEST PART STAYS IN THE FLOOR: the model ends in a corner, and on that alone it would seem to stand in the air.
		const double InTheFloorCm = 0.2 * ManHighCm, LongCm = ManHighCm + InTheFloorCm;
		for (int32 Index = 0; Index < Models.Num(); ++Index)
		{
			const UStaticMesh* const Slab = Models[Index]->GetStaticMesh();
			const double ItsCm = Slab ? Slab->GetBounds().BoxExtent.X * 2.0 : 0.0;
			if (ItsCm < 1.0)
			{
				continue;
			}
			const double Side = Index == 0 ? -1.0 : 1.0;
			const FVector Out = Right * Side;
			// ITS FAR END IS THE HINGE: the edge at the split goes up and over. AHEAD OF THE USER, whose boots stand on both sides of the split. The one is a
			// little nearer than the other.
			const FVector Hinge = GetActorLocation() + Ahead * (135.0 + 22.0 * Side) + Out * (LongCm + 6.0) - FVector::UpVector * (InTheFloorCm * FMath::Sin(Angle));
			const FVector Along = Out * FMath::Cos(Angle) - FVector::UpVector * FMath::Sin(Angle);
			const FVector Top = Out * FMath::Sin(Angle) + FVector::UpVector * FMath::Cos(Angle);
			Models[Index]->SetWorldTransform(FTransform(FRotationMatrix::MakeFromXZ(Along, Top).ToQuat(),
														Hinge - Along * (LongCm * 0.5) - FVector::UpVector * Under, FVector(LongCm / ItsCm)));
		}
	}
}

void ACataclysmGreatswordPiece::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Since += DeltaSeconds;
	const float Ends = Doing == EDoes::DropsOpen ? ClothHangsSeconds + 1.0f : Doing == EDoes::SlapsDown ? ClothLiesSeconds + ClothSinksSeconds : CrumblesAfterSeconds + FallsToTheKneeSeconds + 0.1f;
	if (Since >= Ends || (Doing == EDoes::DropsOpen && (bIsDown || !User.IsValid())))
	{
		Destroy();
		return;
	}
	if (Doing == EDoes::TipsUp && !bCrumbled && Since >= CrumblesAfterSeconds + FallsToTheKneeSeconds)
	{
		bCrumbled = true;
		for (const UStaticMeshComponent* const Slab : Models)
		{
			// IN PIECES ROUND THE KNEES of whoever stands there.
			if (User.IsValid())
			{
				CataclysmWarGreatswordLooksFile::ShowTheEarthOn(
					ACataclysmGroundLook::ScatterPieces(const_cast<ACharacter&>(*User), SkillRow, Slab->GetComponentLocation(), 95.0f, 24, 1.4f, DamageType));
			}
		}
	}
	Place();
}
