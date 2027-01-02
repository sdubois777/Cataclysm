// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmSkillBodies.h"
#include "AbilitySystem/CataclysmReadyAssets.h"

#include "AbilitySystem/CataclysmBodyLayers.h"
#include "AbilitySystem/CataclysmElementVisuals.h"
#include "AbilitySystem/CataclysmSkillModel.h"
#include "AbilitySystem/CataclysmSkillMovements.h"
#include "AbilitySystem/CataclysmSwingBand.h"
#include "AbilitySystem/CataclysmSwingTiming.h"
#include "Animation/AnimSequence.h"
#include "Character/CataclysmCreatureAnimInstance.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmPlayerFigure.h"
#include "Components/CapsuleComponent.h"
#include "Components/MeshComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Items/CataclysmWeaponMeshes.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "TimerManager.h"
#include "UObject/ObjectKey.h"

namespace CataclysmSkillBodiesFile
{
	UMaterialInterface* Embers()
	{
		return FCataclysmReadyAssets::Get<UMaterialInterface>(FCataclysmSkillBodies::EmbersPath);
	}
	UMaterialInterface* HeatMaterial()
	{
		return FCataclysmReadyAssets::Get<UMaterialInterface>(FCataclysmSkillBodies::HeatPath);
	}

	const FName BuffsGlow(TEXT("BuffsGlow"));

	template <typename PaintType>
	void Colour(PaintType& Paint, FName DamageType)
	{
		FLinearColor Primary;
		FLinearColor Secondary;
		if (UCataclysmElementVisuals::ColoursFor(DamageType, Primary, Secondary))
		{
			Paint.SetVectorParameterValue(TEXT("ElementColour"), Primary);
			Paint.SetVectorParameterValue(TEXT("ElementColourDark"), Secondary);
		}
	}

	/**
	 * The copy, on `On`, placed as if the character stood with its middle at `On`'s location. `FallsIn` above nought: it falls to ash
	 * within that many seconds. Below nought: it is ash now and forms within that many.
	 */
	USkinnedMeshComponent* Copy(AActor& On, const ACharacter& Of, FName DamageType, float FallsIn)
	{
		USkeletalMeshComponent* Theirs = Of.GetMesh();
		UMaterialInterface* Material = Embers();
		if (!Theirs || !Theirs->GetSkeletalMeshAsset() || !Material || !On.GetRootComponent())
		{
			return nullptr;
		}
		const float Half = Of.GetCapsuleComponent() ? Of.GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 90.0f;
		const auto Burns = [&On, DamageType, FallsIn, Half](UMaterialInstanceDynamic& Paint)
		{
			Colour(Paint, DamageType);
			Paint.SetScalarParameterValue(TEXT("FloorZ"), static_cast<float>(On.GetActorLocation().Z) - Half);
			if (FallsIn != 0.0f)
			{
				// BACKWARD WHEN IT FORMS: the material reads how much has fallen as (now - FallsAt) / FallsIn, which goes from one to
				// nought when the first lies ahead and the second is negative.
				Paint.SetScalarParameterValue(TEXT("FallsAt"), static_cast<float>(On.GetWorld()->GetTimeSeconds()) + FMath::Max(0.0f, -FallsIn));
				Paint.SetScalarParameterValue(TEXT("FallsIn"), FallsIn);
			}
		};
		// WHERE THE MESH SITS ON ITS CAPSULE, and turned as the character is.
		const FTransform Stands = Theirs->GetRelativeTransform() * FTransform(Of.GetActorQuat(), On.GetActorLocation());
		if (CataclysmPlayerFigure::IsOurOwn(Of, *Theirs))
		{
			// A FIGURE OF THE PLAYER'S OWN IS A BODY WITHOUT A HEAD, A HEAD, HAIR AND WHAT IT WEARS: the copy is all of them, each
			// in the embers, the hair in the embers cut by its own cards. Ash leaves the brows and the lashes out.
			CataclysmPlayerFigure::FCopyAs As;
			As.Paint = Material;
			As.PaintOnCards = CataclysmPlayerFigure::ForCards(*Material);
			As.bBrowsAndLashes = false;
			const CataclysmPlayerFigure::FFigureCopy Made = CataclysmPlayerFigure::CopyOf(On, *Theirs, As);
			if (Made.Body)
			{
				Made.Body->SetWorldTransform(Stands);
				Made.ForEachPaint(Burns);
			}
			return Made.Body;
		}
		UPoseableMeshComponent* Look = NewObject<UPoseableMeshComponent>(&On);
		Look->SetupAttachment(On.GetRootComponent());
		Look->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Look->SetCanEverAffectNavigation(false);
		Look->SetCastShadow(false);
		Look->SetSkinnedAssetAndUpdate(Theirs->GetSkeletalMeshAsset());
		Look->RegisterComponent();
		Look->SetWorldTransform(Stands);
		Look->CopyPoseFromSkeletalComponent(Theirs);

		UMaterialInstanceDynamic* Paint = UMaterialInstanceDynamic::Create(Material, Look);
		Burns(*Paint);
		for (int32 Slot = 0; Slot < Look->GetNumMaterials(); ++Slot)
		{
			Look->SetMaterial(Slot, Paint);
		}
		return Look;
	}
}

USkinnedMeshComponent* FCataclysmSkillBodies::StandIn(AActor& On, const ACharacter& Of, FName DamageType)
{
	return CataclysmSkillBodiesFile::Copy(On, Of, DamageType, /*FallsIn=*/0.0f);
}

void FCataclysmSkillBodies::TakeAway(USkinnedMeshComponent* Copy)
{
	if (!Copy)
	{
		return;
	}
	// THE COPY OF A FIGURE OF THE PLAYER'S OWN IS SEVERAL MESHES, which hang on its body.
	TArray<USceneComponent*> Parts;
	Copy->GetChildrenComponents(/*bIncludeAllDescendants=*/true, Parts);
	for (USceneComponent* const Part : Parts)
	{
		if (Part && Part->GetOwner() == Copy->GetOwner())
		{
			Part->DestroyComponent();
		}
	}
	Copy->DestroyComponent();
}

bool FCataclysmSkillBodies::LeavesItsOwnFigure(FName SkillRow)
{
	return SkillRow == TEXT("Death_Wand_Movement");
}

bool FCataclysmSkillBodies::BuriesItsOwnFigure(FName SkillRow)
{
	return SkillRow == TEXT("Death_Wand_Heavy");
}

bool FCataclysmSkillBodies::LeavesTheBody(FName SkillRow)
{
	return SkillRow == TEXT("Death_Staff_Movement");
}

bool FCataclysmSkillBodies::FallsToAsh(FName SkillRow)
{
	return SkillRow == TEXT("Demonic_Dagger_Movement") || SkillRow == TEXT("Demonic_Dagger_Ultimate") || SkillRow == TEXT("Demonic_Wand_Movement");
}

bool FCataclysmSkillBodies::KicksOffTheirFeet(FName SkillRow)
{
	return SkillRow == TEXT("War_Whip_Movement");
}

AActor* FCataclysmSkillBodies::FallToAsh(const ACharacter& Of, const FVector& At, FName DamageType)
{
	UWorld* World = Of.GetWorld();
	AActor* Ash = World && Of.GetMesh() && Of.GetMesh()->GetSkeletalMeshAsset() ? World->SpawnActor<AActor>() : nullptr;
	if (!Ash)
	{
		return nullptr;
	}
	USceneComponent* Root = NewObject<USceneComponent>(Ash);
	Ash->SetRootComponent(Root);
	Root->RegisterComponent();
	Ash->SetActorLocation(At);
	Ash->SetLifeSpan(AshSeconds + 0.1f);
	if (!CataclysmSkillBodiesFile::Copy(*Ash, Of, DamageType, AshSeconds))
	{
		Ash->Destroy();
		return nullptr;
	}
	return Ash;
}

bool FCataclysmSkillBodies::SinksAway(FName SkillRow)
{
	return SkillRow == TEXT("Void_Whip_Movement");
}

AActor* FCataclysmSkillBodies::SinkAway(const ACharacter& Of, const FVector& At)
{
	UWorld* World = Of.GetWorld();
	const USkeletalMeshComponent* Theirs = Of.GetMesh();
	AActor* Figure = World && Theirs && Theirs->GetSkeletalMeshAsset() ? World->SpawnActor<AActor>() : nullptr;
	if (!Figure)
	{
		return nullptr;
	}
	USceneComponent* Root = NewObject<USceneComponent>(Figure);
	Figure->SetRootComponent(Root);
	Root->RegisterComponent();
	Figure->SetActorLocation(At);
	Figure->SetLifeSpan(SinkSeconds + 0.05f);

	const FTransform Stands = Theirs->GetRelativeTransform() * FTransform(Of.GetActorQuat(), At);
	if (CataclysmPlayerFigure::IsOurOwn(Of, *Theirs))
	{
		// THE WHOLE PERSON AS IT LOOKS, with what it holds: body, head, hair, brows and what it wears, each in its own materials.
		CataclysmPlayerFigure::FCopyAs As;
		As.bWhatItHolds = true;
		if (USkeletalMeshComponent* const Body = CataclysmPlayerFigure::CopyOf(*Figure, const_cast<USkeletalMeshComponent&>(*Theirs), As).Body)
		{
			Body->SetWorldTransform(Stands);
		}
	}
	else
	{
		const auto Dress = [](UMeshComponent& Part, const UMeshComponent& Like)
		{
			Part.SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Part.SetCanEverAffectNavigation(false);
			Part.RegisterComponent();
			for (int32 Slot = 0; Slot < Part.GetNumMaterials(); ++Slot)
			{
				Part.SetMaterial(Slot, Like.GetMaterial(Slot));
			}
		};
		UPoseableMeshComponent* Look = NewObject<UPoseableMeshComponent>(Figure);
		Look->SetupAttachment(Root);
		Look->SetSkinnedAssetAndUpdate(Theirs->GetSkeletalMeshAsset());
		Dress(*Look, *Theirs);
		Look->SetWorldTransform(Stands);
		Look->CopyPoseFromSkeletalComponent(const_cast<USkeletalMeshComponent*>(Theirs));
		// AND WHAT IS IN ITS HANDS, except what is not drawn there: a whip's stiff coil, whose rope is drawn in its place.
		TInlineComponentArray<UStaticMeshComponent*> Held(&Of);
		for (const UStaticMeshComponent* One : Held)
		{
			// NOT A SWING'S BAND, which is a static mesh on the body too: a copy would stand in a strip of 3.7 m.
			if (One && One->GetStaticMesh() && One->GetAttachParent() == Theirs && One->IsVisible() && One->bRenderInMainPass
				&& !One->IsA<UCataclysmSwingBandComponent>())
			{
				UStaticMeshComponent* Copied = NewObject<UStaticMeshComponent>(Figure);
				Copied->SetStaticMesh(One->GetStaticMesh());
				CataclysmPlayerFigure::KeptLike(*Copied, *One);
				Copied->SetupAttachment(Look, One->GetAttachSocketName());
				Copied->SetRelativeTransform(One->GetRelativeTransform());
				Dress(*Copied, *One);
			}
		}
	}

	// ITS WHOLE HEIGHT AND A LITTLE MORE, so that nothing of it is left over the floor when it is taken away.
	const double Down = (Of.GetCapsuleComponent() ? Of.GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 90.0) * 2.0 + 30.0;
	const double Began = World->GetTimeSeconds();
	FTimerManagerTimerParameters EachFrame;
	EachFrame.bLoop = true;
	EachFrame.bMaxOncePerFrame = true;
	FTimerHandle Sinking;
	Figure->GetWorldTimerManager().SetTimer(Sinking, FTimerDelegate::CreateWeakLambda(Figure, [Figure, At, Down, Began]()
	{
		const double Part = FMath::Clamp((Figure->GetWorld()->GetTimeSeconds() - Began) / SinkSeconds, 0.0, 1.0);
		Figure->SetActorLocation(At - FVector(0.0, 0.0, Down * Part * Part));
	}), 0.001f, EachFrame);
	return Figure;
}

namespace CataclysmSkillBodiesFile
{
	/** The clip a figure of embers plays, the part of it, and how fast: AS LONG AS IT STANDS, and never slower than it was made. */
	struct FGhostsClip
	{
		UAnimSequence* Clip = nullptr;
		float From = 0.0f;
		float Until = 0.0f;
		float Rate = 1.0f;
	};

	FGhostsClip GhostsClip(const ACataclysmPlayerCharacter& Of, FName SkillRow, float WithinSeconds)
	{
		FGhostsClip Plays;
		const FCataclysmSkillMovement* Movement = FCataclysmSkillMovements::Find(SkillRow, ECataclysmMovementPart::Start, 0);
		Plays.Clip = Movement ? FCataclysmSkillMovements::ClipAt(Movement->Path) : Of.OrdinarySwing();
		if (Plays.Clip)
		{
			Plays.From = Movement ? Movement->From : 0.0f;
			Plays.Until = Movement && Movement->Until > 0.0f ? Movement->Until : Plays.Clip->GetPlayLength();
			Plays.Rate = FMath::Max(1.0f, (Plays.Until - Plays.From) / FCataclysmSkillBodies::GhostStandsFor(WithinSeconds));
		}
		return Plays;
	}
}

float FCataclysmSkillBodies::GhostStandsFor(float WithinSeconds)
{
	return WithinSeconds > 0.0f ? FMath::Min(WithinSeconds, GhostSeconds) : GhostSeconds;
}

float FCataclysmSkillBodies::GhostStrikesInSeconds(const ACataclysmPlayerCharacter& Of, FName SkillRow, float WithinSeconds)
{
	const CataclysmSkillBodiesFile::FGhostsClip Plays = CataclysmSkillBodiesFile::GhostsClip(Of, SkillRow, WithinSeconds);
	if (!Plays.Clip || !Of.GetMesh() || !Of.GetMesh()->GetSkeletalMeshAsset() || !CataclysmSkillBodiesFile::Embers())
	{
		return 0.0f;
	}
	const float Marked = UCataclysmSwingTiming::MarkedStrikeSeconds(Plays.Clip);
	return UCataclysmSwingTiming::SecondsUntilSwingConnects(
		Plays.Until - Plays.From, Marked >= Plays.From && Marked <= Plays.Until ? Marked - Plays.From : -1.0f, Plays.Rate, 0.0f);
}

AActor* FCataclysmSkillBodies::Ghost(const ACataclysmPlayerCharacter& Of, const FVector& Toward, FName SkillRow, FName DamageType,
									 const FVector* At, bool bOfEmbers, float WithinSeconds)
{
	const float Stays = GhostStandsFor(WithinSeconds);
	const FVector Stands = At ? *At : Of.GetActorLocation();
	UWorld* World = Of.GetWorld();
	const USkeletalMeshComponent* Theirs = Of.GetMesh();
	UMaterialInterface* Material = CataclysmSkillBodiesFile::Embers();
	const CataclysmSkillBodiesFile::FGhostsClip Plays = CataclysmSkillBodiesFile::GhostsClip(Of, SkillRow, WithinSeconds);
	if (!World || !Theirs || !Theirs->GetSkeletalMeshAsset() || !Material || !Plays.Clip)
	{
		return nullptr;
	}
	AActor* Figure = World->SpawnActor<AActor>();
	if (!Figure)
	{
		return nullptr;
	}
	USceneComponent* Root = NewObject<USceneComponent>(Figure);
	Figure->SetRootComponent(Root);
	Root->RegisterComponent();
	const FVector Way = (Toward - Stands).GetSafeNormal2D();
	Figure->SetActorLocationAndRotation(Stands, Way.IsNearlyZero() ? Of.GetActorRotation() : Way.Rotation());
	Figure->SetLifeSpan(Stays);

	const float Half = Of.GetCapsuleComponent() ? Of.GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 90.0f;
	const auto Burns = [DamageType, Half, Stays, &Stands, World](UMaterialInstanceDynamic& Paint)
	{
		CataclysmSkillBodiesFile::Colour(Paint, DamageType);
		Paint.SetScalarParameterValue(TEXT("FloorZ"), static_cast<float>(Stands.Z) - Half);
		Paint.SetScalarParameterValue(TEXT("FallsAt"), static_cast<float>(World->GetTimeSeconds()) + Stays * 0.55f);
		Paint.SetScalarParameterValue(TEXT("FallsIn"), Stays * 0.45f);
	};
	USkeletalMeshComponent* Look = nullptr;
	if (CataclysmPlayerFigure::IsOurOwn(Of, *Theirs))
	{
		// THE WHOLE PERSON, with what it holds: of embers, the hair cut by its own cards and without brows and lashes, or as it
		// looks. Its body plays the movement, and its hands' instance stands and holds as the maker's does (it reads the body).
		CataclysmPlayerFigure::FCopyAs As;
		As.Paint = bOfEmbers ? Material : nullptr;
		As.PaintOnCards = bOfEmbers ? CataclysmPlayerFigure::ForCards(*Material) : nullptr;
		As.bBrowsAndLashes = !bOfEmbers;
		As.bStill = false;
		As.bWhatItHolds = true;
		const CataclysmPlayerFigure::FFigureCopy Made = CataclysmPlayerFigure::CopyOf(*Figure, const_cast<USkeletalMeshComponent&>(*Theirs), As);
		Made.ForEachPaint(Burns);
		Look = Made.Body;
	}
	else
	{
		UMaterialInstanceDynamic* Paint = UMaterialInstanceDynamic::Create(Material, Figure);
		Burns(*Paint);
		const auto Dress = [Paint, bOfEmbers](UMeshComponent& Part)
		{
			Part.SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Part.SetCanEverAffectNavigation(false);
			Part.SetCastShadow(false);
			Part.RegisterComponent();
			for (int32 Slot = 0; bOfEmbers && Slot < Part.GetNumMaterials(); ++Slot)
			{
				Part.SetMaterial(Slot, Paint);
			}
		};
		Look = NewObject<USkeletalMeshComponent>(Figure);
		Look->SetupAttachment(Root);
		Look->SetRelativeTransform(Theirs->GetRelativeTransform());
		Look->SetSkeletalMeshAsset(Theirs->GetSkeletalMeshAsset());
		Dress(*Look);
		// AND WHAT IS IN ITS HANDS, except what is not drawn there: a whip's stiff coil, whose rope is drawn in its place.
		TInlineComponentArray<UStaticMeshComponent*> Held(&Of);
		for (const UStaticMeshComponent* One : Held)
		{
			// NOT A SWING'S BAND, which is a static mesh on the body too: a copy would stand in a strip of 3.7 m.
			if (One && One->GetStaticMesh() && One->GetAttachParent() == Theirs && One->IsVisible() && One->bRenderInMainPass
				&& !One->IsA<UCataclysmSwingBandComponent>())
			{
				UStaticMeshComponent* Copied = NewObject<UStaticMeshComponent>(Figure);
				Copied->SetStaticMesh(One->GetStaticMesh());
				CataclysmPlayerFigure::KeptLike(*Copied, *One);
				Copied->SetupAttachment(Look, One->GetAttachSocketName());
				Copied->SetRelativeTransform(One->GetRelativeTransform());
				Dress(*Copied);
			}
		}
	}
	if (!Look)
	{
		Figure->Destroy();
		return nullptr;
	}
	// THROUGH THE ONE HELPER, which refuses a clip that is only laid over another: played alone it would show the bare rest pose.
	UCataclysmCreatureAnimInstance::PlayOneShot(Look, Plays.Clip, Plays.Rate, /*BlendInSeconds=*/0.0f, /*BlendOutSeconds=*/0.0f, Plays.From);
	return Figure;
}

TArray<TWeakObjectPtr<UPrimitiveComponent>> FCataclysmSkillBodies::Hide(const ACharacter& Body)
{
	TArray<TWeakObjectPtr<UPrimitiveComponent>> Hidden;
	TInlineComponentArray<UMeshComponent*> Parts(&Body);
	// AND THE STONE A SKILL HAS GROWN ON IT, which is an actor of its own whose plates hang on the body's bones (Unbroken).
	if (Body.GetMesh())
	{
		TArray<USceneComponent*> OnItsBones;
		Body.GetMesh()->GetChildrenComponents(/*bIncludeAllDescendants=*/true, OnItsBones);
		for (USceneComponent* const One : OnItsBones)
		{
			if (UMeshComponent* const Plate = Cast<UMeshComponent>(One); Plate && Cast<ACataclysmSkillModel>(Plate->GetOwner()))
			{
				Parts.Add(Plate);
			}
		}
	}
	for (UMeshComponent* Part : Parts)
	{
		// WHAT SOMETHING ELSE HAS HIDDEN IS LEFT ALONE, so that showing the rest again never shows it. A hand that has just thrown its weapon
		// is not drawn either and is hidden all the same: its weapon is given back while the body may still be away.
		if (Part && !Part->bHiddenInGame)
		{
			Part->SetHiddenInGame(true);
			Hidden.Add(Part);
		}
	}
	return Hidden;
}

void FCataclysmSkillBodies::Show(TArray<TWeakObjectPtr<UPrimitiveComponent>>& Hidden)
{
	for (const TWeakObjectPtr<UPrimitiveComponent>& Part : Hidden)
	{
		if (Part.IsValid())
		{
			Part->SetHiddenInGame(false);
		}
	}
	Hidden.Reset();
}

USkinnedMeshComponent* FCataclysmSkillBodies::FormAgain(ACharacter& Body, FName DamageType, float Seconds)
{
	return Seconds > 0.0f ? CataclysmSkillBodiesFile::Copy(Body, Body, DamageType, -Seconds) : nullptr;
}

bool FCataclysmSkillBodies::Heats(FName SkillRow)
{
	return SkillRow == TEXT("Demonic_Dagger_Support") || SkillRow == TEXT("Demonic_Greataxe_Support");
}

void FCataclysmSkillBodies::Heat(const ACharacter& Body, FName DamageType)
{
	UMaterialInterface* Material = CataclysmSkillBodiesFile::HeatMaterial();
	if (!Body.GetMesh() || !Body.GetWorld() || !Material)
	{
		return;
	}
	const FCataclysmLayerPaint Paint = UCataclysmBodyLayers::PutOn(*Body.GetMesh(), *Material, CataclysmSkillBodiesFile::BuffsGlow);
	if (!Paint)
	{
		return;
	}
	CataclysmSkillBodiesFile::Colour(Paint, DamageType);
	Paint.SetScalarParameterValue(TEXT("StartedAt"), Body.GetWorld()->GetTimeSeconds());
}

void FCataclysmSkillBodies::EndHeat(const ACharacter& Body)
{
	if (Body.GetMesh())
	{
		UCataclysmBodyLayers::TakeOff(*Body.GetMesh(), CataclysmSkillBodiesFile::BuffsGlow);
	}
}

const FCataclysmSkillBodies::FWeaponHeat* FCataclysmSkillBodies::WeaponHeatOf(FName SkillRow)
{
	static constexpr FWeaponHeat Rows[] = {
		// MOLTEN CRUSH: "the hammer's head glows white" (the approved page).
		{TEXT("Demonic_Warhammer_Heavy"), 1.0f, 0.42f, false},
		{TEXT("Demonic_Greataxe_Heavy"), 0.35f, 0.5f, false},
		{TEXT("Demonic_Greataxe_Movement"), 0.35f, 0.5f, false},
		{TEXT("Demonic_Greataxe_Ultimate"), 0.2f, 0.6f, true},
		{TEXT("Demonic_Greataxe_Support"), 0.0f, 0.6f, true},
		{TEXT("Demonic_Axe_Support"), 0.0f, 0.6f, true},
		// BACKSWING: "the blade heats from red to white while you hold" (the approved page).
		// THE WHOLE BLADE, since 2026-12-30: thin lines on a blade a hand wide were not seen at all (the film of 2026-12-26).
		{TEXT("Demonic_Greatsword_Heavy"), 1.0f, 0.75f, true, 0.0f, /*bWholeBlade=*/true},
		{TEXT("Demonic_Greatsword_Ultimate"), 0.3f, 0.7f, true, 0.0f, /*bWholeBlade=*/true},
		// ASHEN EDGE: "the blade turns grey and crumbling, embers along its edge" (the approved page).
		{TEXT("Demonic_Sword_Support"), 1.0f, 0.95f, true, 2.4f},
		// AND ANY WEAPON THAT THE LAST FIRE OF SOMEBODY IT KILLED FLIES INTO (Flashpoint's skill enchantment).
		{TEXT("Demonic_AnyStrike"), 0.6f, 0.7f, false},
	};
	for (const FWeaponHeat& Row : Rows)
	{
		if (SkillRow == FName(Row.SkillRow))
		{
			return &Row;
		}
	}
	return nullptr;
}

namespace CataclysmSkillBodiesFile
{
	UStaticMeshComponent* HeldIn(const ACharacter& Body, FName Hand)
	{
		TInlineComponentArray<UStaticMeshComponent*> All(&Body);
		UStaticMeshComponent** Found =
			All.FindByPredicate([Hand](const UStaticMeshComponent* One) { return One->GetFName() == Hand && One->GetStaticMesh()
				&& !UCataclysmWeaponMeshes::IsWornOnTheHand(*One->GetStaticMesh()); });
		return Found ? *Found : nullptr;
	}

	const FName RightHand(TEXT("RightHandWeapon"));
	const FName LeftHand(TEXT("LeftHandWeapon"));

	/** The glows on each weapon that last as long as their skills, the newest last. Whoever laid one keeps it alive. */
	TMap<TObjectKey<UStaticMeshComponent>, TArray<TWeakObjectPtr<UMaterialInstanceDynamic>>>& LastingGlows()
	{
		static TMap<TObjectKey<UStaticMeshComponent>, TArray<TWeakObjectPtr<UMaterialInstanceDynamic>>> Glows;
		return Glows;
	}

	/** The glow of a hot weapon on its model, at its hottest after so many seconds, and until then growing. */
	UMaterialInstanceDynamic* LayTheGlowOn(UStaticMeshComponent& Model, UMaterialInterface& Material, float EndZ, float HotCm, float White,
										   FName DamageType, float HottestInSeconds)
	{
		const float Now = static_cast<float>(Model.GetWorld()->GetTimeSeconds());
		UMaterialInstanceDynamic* const Paint = UMaterialInstanceDynamic::Create(&Material, &Model);
		Colour(*Paint, DamageType);
		Paint->SetScalarParameterValue(TEXT("EndZ"), EndZ);
		Paint->SetScalarParameterValue(TEXT("HotCm"), FMath::Max(HotCm, 1.0f));
		Paint->SetScalarParameterValue(TEXT("White"), White);
		Paint->SetScalarParameterValue(TEXT("StartedAt"), Now);
		Paint->SetScalarParameterValue(TEXT("HottestAt"), Now + HottestInSeconds);
		Model.SetOverlayMaterial(Paint);
		return Paint;
	}

	/** Takes `Paint` off this weapon after `Seconds`, unless another glow lies on it by then, and shows again what lasts under it. */
	void TakeOffAfter(UStaticMeshComponent& Weapon, UMaterialInstanceDynamic& Paint, float Seconds)
	{
		FTimerHandle Gone;
		Weapon.GetWorld()->GetTimerManager().SetTimer(Gone, FTimerDelegate::CreateWeakLambda(&Weapon, [On = &Weapon, Off = &Paint]()
		{
			if (On->GetOverlayMaterial() != Off)
			{
				return;
			}
			UMaterialInstanceDynamic* Under = nullptr;
			if (const TArray<TWeakObjectPtr<UMaterialInstanceDynamic>>* const Lasting = LastingGlows().Find(On))
			{
				for (const TWeakObjectPtr<UMaterialInstanceDynamic>& One : *Lasting)
				{
					Under = One.IsValid() ? One.Get() : Under;
				}
			}
			On->SetOverlayMaterial(Under);
		}), Seconds, /*bLoop=*/false);
	}
}

UStaticMeshComponent* FCataclysmSkillBodies::WeaponInTheHand(const ACharacter& Body, FName SkillRow)
{
	const ACataclysmPlayerCharacter* const Player = Cast<ACataclysmPlayerCharacter>(&Body);
	return CataclysmSkillBodiesFile::HeldIn(Body, Player && Player->StrikesFromTheLeft(SkillRow) ? CataclysmSkillBodiesFile::LeftHand
																								 : CataclysmSkillBodiesFile::RightHand);
}

float FCataclysmSkillBodies::StrikingEndCm(const UStaticMeshComponent& Weapon)
{
	const FBox Whole = Weapon.GetStaticMesh() ? Weapon.GetStaticMesh()->GetBoundingBox() : FBox(ForceInit);
	// THE HAND IS WHERE THE WEAPON HANGS, and the end farther from it is the one that strikes.
	const double Hand = Weapon.GetRelativeTransform().InverseTransformPosition(FVector::ZeroVector).Z;
	return static_cast<float>(Whole.Max.Z - Hand > Hand - Whole.Min.Z ? Whole.Max.Z - Hand : Whole.Min.Z - Hand);
}

UMaterialInstanceDynamic* FCataclysmSkillBodies::HeatWeapon(const ACharacter& Body, FName SkillRow, FName DamageType, float BlowInSeconds,
															FName HeldFor)
{
	const FWeaponHeat* Row = WeaponHeatOf(SkillRow);
	UStaticMeshComponent* Weapon = Row ? WeaponInTheHand(Body, HeldFor.IsNone() ? SkillRow : HeldFor) : nullptr;
	UWorld* World = Body.GetWorld();
	UMaterialInterface* Material = Weapon && World ? FCataclysmReadyAssets::Get<UMaterialInterface>(WeaponHeatPath) : nullptr;
	if (!Material)
	{
		return nullptr;
	}
	const float Now = static_cast<float>(World->GetTimeSeconds());
	const float Blow = Now + FMath::Max(BlowInSeconds, 0.08f);
	const float EndCm = StrikingEndCm(*Weapon);
	const double Hand = Weapon->GetRelativeTransform().InverseTransformPosition(FVector::ZeroVector).Z;
	UMaterialInstanceDynamic* const Paint = CataclysmSkillBodiesFile::LayTheGlowOn(
		*Weapon, *Material, static_cast<float>(Hand) + EndCm, FMath::Abs(EndCm) * Row->Part, Row->White, DamageType, Blow - Now);
	Paint->SetScalarParameterValue(TEXT("AshCm"), Row->AshCm);
	Paint->SetScalarParameterValue(TEXT("Whole"), Row->bWholeBlade ? 1.0f : 0.0f);
	if (Row->bForAsLongAsItLasts)
	{
		auto& Glows = CataclysmSkillBodiesFile::LastingGlows();
		for (auto It = Glows.CreateIterator(); It; ++It)
		{
			// WEAPONS THAT ARE GONE, and glows whose skill ended without cooling them.
			It.Value().RemoveAll([](const TWeakObjectPtr<UMaterialInstanceDynamic>& One) { return !One.IsValid(); });
			if (It.Value().IsEmpty() || !It.Key().ResolveObjectPtr())
			{
				It.RemoveCurrent();
			}
		}
		Glows.FindOrAdd(Weapon).Add(Paint);
		return Paint;
	}
	Paint->SetScalarParameterValue(TEXT("CoolsAt"), Blow + 0.1f);
	CataclysmSkillBodiesFile::TakeOffAfter(*Weapon, *Paint, Blow - Now + 0.1f + CoolsInSeconds);
	return Paint;
}

UMaterialInstanceDynamic* FCataclysmSkillBodies::HeatAModel(UStaticMeshComponent& Model, const FVector& StrikingPart, float Part, float White,
															FName DamageType, float HottestInSeconds, bool bWholeBlade)
{
	UMaterialInterface* const Material = Model.GetWorld() ? FCataclysmReadyAssets::Get<UMaterialInterface>(WeaponHeatPath) : nullptr;
	UMaterialInstanceDynamic* const Paint =
		Material ? CataclysmSkillBodiesFile::LayTheGlowOn(Model, *Material, static_cast<float>(StrikingPart.Z),
														  FMath::Abs(static_cast<float>(StrikingPart.Z)) * Part, White, DamageType,
														  FMath::Max(HottestInSeconds, 0.08f))
				 : nullptr;
	if (Paint)
	{
		Paint->SetScalarParameterValue(TEXT("Whole"), bWholeBlade ? 1.0f : 0.0f);
	}
	return Paint;
}

void FCataclysmSkillBodies::FlareUp(UMaterialInstanceDynamic& Glow, const UWorld& World)
{
	Glow.SetScalarParameterValue(TEXT("FlaredAt"), static_cast<float>(World.GetTimeSeconds()));
}

void FCataclysmSkillBodies::CoolAModel(const UStaticMeshComponent& Model)
{
	UMaterialInstanceDynamic* const Paint = Cast<UMaterialInstanceDynamic>(Model.GetOverlayMaterial());
	if (Paint && Model.GetWorld())
	{
		Paint->SetScalarParameterValue(TEXT("CoolsAt"), static_cast<float>(Model.GetWorld()->GetTimeSeconds()));
	}
}

void FCataclysmSkillBodies::CoolWeapon(const ACharacter& Body, const UMaterialInstanceDynamic* Only)
{
	UWorld* World = Body.GetWorld();
	for (const FName Hand : {CataclysmSkillBodiesFile::RightHand, CataclysmSkillBodiesFile::LeftHand})
	{
		UStaticMeshComponent* Weapon = CataclysmSkillBodiesFile::HeldIn(Body, Hand);
		UMaterialInstanceDynamic* Paint = Weapon ? Cast<UMaterialInstanceDynamic>(Weapon->GetOverlayMaterial()) : nullptr;
		// WHAT COOLS LASTS NO LONGER, also when another glow lies over it now.
		if (TArray<TWeakObjectPtr<UMaterialInstanceDynamic>>* const Lasting =
				Weapon ? CataclysmSkillBodiesFile::LastingGlows().Find(Weapon) : nullptr)
		{
			Lasting->RemoveAll([Only](const TWeakObjectPtr<UMaterialInstanceDynamic>& One) { return !Only || One.Get() == Only; });
		}
		if (!Paint || !World || Paint->Parent != FCataclysmReadyAssets::Find(WeaponHeatPath) || (Only && Paint != Only))
		{
			continue;
		}
		Paint->SetScalarParameterValue(TEXT("CoolsAt"), static_cast<float>(World->GetTimeSeconds()));
		CataclysmSkillBodiesFile::TakeOffAfter(*Weapon, *Paint, CoolsInSeconds);
	}
}
