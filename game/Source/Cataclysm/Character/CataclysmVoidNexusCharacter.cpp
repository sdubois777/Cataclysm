// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmVoidNexusCharacter.h"

#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmHurtingFloor.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "Animation/AnimSequence.h"
#include "Cataclysm.h"
#include "Character/CataclysmArtLookup.h"
#include "Character/CataclysmCreatureAnimInstance.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmNexusSeal.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/SoftObjectPath.h"

const TCHAR* ACataclysmVoidNexusCharacter::NexusName = TEXT("The Void Nexus");
const TCHAR* ACataclysmVoidNexusCharacter::NexusMeshPath =
	TEXT("/Game/ParagonMinions/Characters/Minions/Prime_Helix/Meshes/Prime_Helix.Prime_Helix");
const TCHAR* ACataclysmVoidNexusCharacter::NexusAnimationFolder =
	TEXT("/Game/ParagonMinions/Characters/Minions/Prime_Helix/Animations");
const TCHAR* ACataclysmVoidNexusCharacter::TorsoLinesParameter = TEXT("HeatUpColor");
const TCHAR* ACataclysmVoidNexusCharacter::VisorBrightnessParameter = TEXT("VisorIntensity");
const TCHAR* ACataclysmVoidNexusCharacter::LayerColourHex = TEXT("1E1030");

// ERASE: both hands are raised together before its head, then thrown apart and down. SMASH: both fists go up and come down
// on the ground. BLACK SHOT: its right arm kicks back as the clip begins, as from a shot that has just left it.
const TCHAR* const ACataclysmVoidNexusCharacter::AttackClipNames[] = {
	TEXT("Attack_Special_1"), TEXT("Attack_Special_3"), TEXT("Primary_Fire")};
// THE LAST IS NOT NOUGHT, which `StrikeAlignedDelaySeconds` takes for a clip with no blow and begins with the warning.
const float ACataclysmVoidNexusCharacter::AttackClipStrikeSeconds[] = {0.8f, 0.9f, 0.025f};
const TCHAR* ACataclysmVoidNexusCharacter::DevourTags = TEXT("Type.AOE.PointBlank, Type.Ranged");
const TCHAR* ACataclysmVoidNexusCharacter::DevourClipName = TEXT("Attack_Special_2");
const TCHAR* ACataclysmVoidNexusCharacter::RoarClipName = TEXT("Spawn");

static_assert(FCataclysmVoidNexusFight::RoomReachCm == ACataclysmDungeonFloor::NexusRoomWallRadiusCm,
	"A wedge and a Black Shot must end at the room's wall.");
static_assert(FCataclysmVoidNexusFight::EraseBurnSeconds <= FCataclysmVoidNexusFight::RoundSeconds,
	"A wedge that burned for longer than a round would still burn beside every Erase of the next one.");
static_assert(FCataclysmVoidNexusFight::DevoursASealStaysDark == 3, "The page's rule: three voidlings at most.");
static_assert(ACataclysmDungeonFloor::NexusSealCount - FCataclysmVoidNexusFight::DevoursASealStaysDark >= 2,
	"The page's rule: two seals are always lit.");

ACataclysmVoidNexusCharacter::ACataclysmVoidNexusCharacter()
{
	PhaseHealthFractions = {FCataclysmVoidNexusFight::VoidlingsHealthFraction,
							FCataclysmVoidNexusFight::TwoWedgesHealthFraction};
	WedgesBurn = MakeShared<FCataclysmOneCastsSweeps>();
	GetCapsuleComponent()->InitCapsuleSize(NexusCapsuleRadius, NexusCapsuleHalfHeight);
	SetHitReactionClipsIn(NexusAnimationFolder, TEXT("Hitreact_Fwd"), TEXT("Hitreact_Bwd"), TEXT("Hitreact_Left"),
						  TEXT("Hitreact_Right"));

	// DESIGNED NOT TO WALK. `BeginPlay` reads its designed speed from here, and a creature designed at nought stays there
	// whatever hastens it, so a floor rule that needs a creature led somewhere knows this one cannot be
	// (`ACataclysmDungeonGameMode::CreatureCannotMove`).
	GetCharacterMovement()->MaxWalkSpeed = 0.0f;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, FCataclysmVoidNexusFight::TurnDegreesPerSecond, 0.0f);
}

TArray<ACataclysmVoidNexusCharacter::FTint> ACataclysmVoidNexusCharacter::Tints(bool bTorso)
{
	// THE NAMES AND THE PACK'S OWN VALUES WERE READ FROM THE MATERIAL FILES. The torso's metals are 1.3 to 1.5 as
	// shipped, which is silver. The two glows light the lines of its limbs, for all their names: they are multiplied with
	// each other and by 25, and what comes through the layer of that is about as strong as the pack ships it. THE TORSO'S
	// MATERIAL READS THE LIMBS' LINES TOO, which land across its panels, so there the glow is put out.
	const FLinearColor Black(0.10f, 0.07f, 0.16f);
	const FLinearColor Purple(FColor::FromHex(ACataclysmDungeonFloor::NexusLineColourHex));
	const FLinearColor Glow = bTorso ? FLinearColor::Black : (Purple * 0.8f).CopyWithNewOpacity(1.0f);
	return {
		{TEXT("BaseMetalTint"), Black},
		{TEXT("\\"), Black}, // The pack's own name for its second metal's tint.
		{TEXT("GoldTint"), (Purple * 0.4f).CopyWithNewOpacity(1.0f)},
		{TEXT("Torso Emissive Color 1"), Glow},
		{TEXT("Torso Emissive Color 2"), Glow},
	};
}

void ACataclysmVoidNexusCharacter::WearItsColours()
{
	USkeletalMeshComponent* MeshComponent = GetMesh();
	UMaterialInterface* Ghost = LoadObject<UMaterialInterface>(nullptr, GhostMaterialPath);
	UMaterialInstanceDynamic* Layer = Ghost ? UMaterialInstanceDynamic::Create(Ghost, MeshComponent) : nullptr;
	if (Layer)
	{
		Layer->SetVectorParameterValue(GhostTintParameter, FLinearColor(FColor::FromHex(LayerColourHex)));
		Layer->SetScalarParameterValue(GhostOpacityParameter, LayerOpacity);
	}
	for (int32 Slot = 0; Slot < MeshComponent->GetNumMaterials(); ++Slot)
	{
		UMaterialInstanceDynamic* Instance = MeshComponent->CreateDynamicMaterialInstance(Slot);
		if (!Instance)
		{
			continue;
		}
		// WHICH PART IT IS, ASKED OF THE PACK'S MATERIAL: an instance answers for a value written to it whether its
		// material has the parameter or not.
		const UMaterialInterface* Pack = Instance->Parent;
		FLinearColor LinesAsShipped;
		float EyeAsShipped = 0.0f;
		const bool bTorso = Pack->GetVectorParameterValue(FMaterialParameterInfo(TorsoLinesParameter), LinesAsShipped);
		const bool bEye = Pack->GetScalarParameterValue(FMaterialParameterInfo(VisorBrightnessParameter), EyeAsShipped);
		for (const FTint& Tint : Tints(bTorso))
		{
			Instance->SetVectorParameterValue(Tint.Parameter, Tint.Colour);
		}
		Instance->SetScalarParameterValue(VisorBrightnessParameter, VisorBrightness);
		MeshComponent->SetOverlayMaterial(bEye ? nullptr : Layer, /*bSetMaterialSlot=*/true, Slot);
	}
}

bool ACataclysmVoidNexusCharacter::ResolveBody(bool bIncludeAnimation)
{
	USkeletalMeshComponent* MeshComponent = GetMesh();
	if (!MeshComponent)
	{
		return false;
	}
	USkeletalMesh* Body = Cast<USkeletalMesh>(CataclysmArtLookup::TryLoad(NexusMeshPath));
	if (!Body)
	{
		UE_CLOG(CataclysmArtLookup::FirstTimeMissing(NexusMeshPath), LogCataclysm, Warning,
				TEXT("Void Nexus art not found at %s, so it is keeping the placeholder cylinder. This is expected anywhere "
					 "but the main checkout, which alone has the ParagonMinions pack."),
				NexusMeshPath);
		return false;
	}
	MeshComponent->SetSkeletalMesh(Body);
	// FEET AT THE CAPSULE'S FOOT, turned to face along the capsule's forward, as every Paragon body here is.
	MeshComponent->SetRelativeLocationAndRotation(FVector(0.0f, 0.0f, -NexusCapsuleHalfHeight),
												  FRotator(0.0f, -90.0f, 0.0f));
	MeshComponent->SetRelativeScale3D(FVector(NexusMeshScale));
	WearItsColours();

	if (bIncludeAnimation)
	{
		auto Load = [](const TCHAR* Name)
		{ return Cast<UAnimSequence>(FSoftObjectPath(ClipPathIn(NexusAnimationFolder, Name)).TryLoad()); };

		IdleAnimation = Load(TEXT("Idle"));
		DeathAnimations.Reset();
		DeathAnimations.Add(Load(TEXT("Death")));
		// ITS ROAR IS IN SOULFALL'S PLACE, because the clip the Gatekeeper plays in a phase change, which this keeps
		// (`PlayPhaseChangeClip`), is that one. It has no other clip of the Gatekeeper's: it never walks, and its own
		// attacks are in `AttackClips`.
		SoulfallAnimation = Load(RoarClipName);
		JogAnimation = nullptr;
		CleaveAnimation = nullptr;
		CallAnimation = nullptr;
		UltimateAnimation = nullptr;
		AttackClips.Reset();
		for (const TCHAR* Name : AttackClipNames)
		{
			AttackClips.Add(Load(Name));
		}
		DevourClip = Load(DevourClipName);

		LoadHitReactionClips();
		UCataclysmCreatureAnimInstance::UseOn(MeshComponent);
		if (!IdleAnimation || !DeathAnimations[0] || !SoulfallAnimation || !DevourClip || AttackClips.Contains(nullptr))
		{
			UE_LOG(LogCataclysm, Warning, TEXT("Void Nexus animations missing: idle %s, death %s, roar %s, attacks %s."),
				   IdleAnimation ? TEXT("found") : TEXT("MISSING"), DeathAnimations[0] ? TEXT("found") : TEXT("MISSING"),
				   SoulfallAnimation ? TEXT("found") : TEXT("MISSING"),
				   !DevourClip || AttackClips.Contains(nullptr) ? TEXT("MISSING at least one") : TEXT("found"));
		}
	}

	if (PlaceholderBody)
	{
		PlaceholderBody->SetVisibility(false);
	}
	UE_LOG(LogCataclysm, Verbose, TEXT("The Void Nexus is wearing %s."), NexusMeshPath);
	return true;
}

// ----------------------------------------------------------------------
// The fight. Its figures and their reasons are `FCataclysmVoidNexusFight`'s.
// ----------------------------------------------------------------------

TArray<FCataclysmEnemyAbility> ACataclysmVoidNexusCharacter::EnemyAbilities() const
{
	using Fight = FCataclysmVoidNexusFight;

	// IN THE ORDER OF THE HEADER'S ENUM, which its brain reads as the order to choose in.
	TArray<FCataclysmEnemyAbility> Abilities;

	FCataclysmEnemyAbility& Erase = Abilities.AddDefaulted_GetRef();
	Erase.Name = TEXT("Erase");
	Erase.Phase = IsEraseDue() ? 1 : PhaseNeverReached;
	Erase.MaxRangeCm = NexusReachCm;
	Erase.WindUpSeconds = Fight::EraseWarningSeconds;
	Erase.DamagePercent = Fight::EraseBurnPercent;
	Erase.Shape = ECataclysmSkillShape::Strike;
	// IT DRAWS ITS OWN, `BeginEnemyAbilityWindUp`: a slice of the room, and two of them late in the fight.
	Erase.bDrawsNoMarker = true;

	const bool bRound = Fight::IsRoundSmash(SmashesLanded);
	FCataclysmEnemyAbility& Smash = Abilities.AddDefaulted_GetRef();
	Smash.Name = TEXT("Smash");
	Smash.MaxRangeCm = Fight::SmashReachCm;
	Smash.WindUpSeconds = bRound ? Fight::RoundSmashWarningSeconds : Fight::SmashWarningSeconds;
	Smash.DamagePercent = Fight::SmashDamagePercent;
	Smash.Shape = ECataclysmSkillShape::Strike;
	Smash.MarkerRadiusCm = Fight::SmashReachCm;
	Smash.ConeAngleDegrees = bRound ? 360.0f : Fight::SmashAngleDegrees;
	Smash.bIsBasicAttack = true;

	// ITS BASIC ATTACK AS WELL, at the distance Smash does not reach, so a silence takes Erase from it and nothing else.
	FCataclysmEnemyAbility& Shot = Abilities.AddDefaulted_GetRef();
	Shot.Name = TEXT("Black Shot");
	Shot.MinRangeCm = Fight::SmashReachCm;
	Shot.MaxRangeCm = NexusReachCm;
	Shot.WindUpSeconds = Fight::ShotWarningSeconds;
	Shot.DamagePercent = Fight::ShotDamagePercent;
	Shot.Shape = ECataclysmSkillShape::Projectile;
	// AND IT DRAWS ITS OWN LANE, to the wall: the brain's ends where it aimed, and the ball goes on.
	Shot.bDrawsNoMarker = true;
	Shot.MarkerRadiusCm = Fight::ShotRadiusCm;
	Shot.bIsBasicAttack = true;

	return Abilities;
}

float ACataclysmVoidNexusCharacter::FightSeconds() const
{
	const UWorld* World = GetWorld();
	return World && FightBeganAt >= 0.0f
		? SecondsBeforeTheLoad + static_cast<float>(World->GetTimeSeconds()) - FightBeganAt
		: -1.0f;
}

void ACataclysmVoidNexusCharacter::FightToSave(float& OutSeconds, TArray<int32>& OutDarkSeals) const
{
	// SAVED AGAIN BEFORE THE PLAYER'S FIRST ACTION AFTER A LOAD, it is what the load put back.
	OutSeconds = FightBeganAt < 0.0f && SecondsBeforeTheLoad > 0.0f ? SecondsBeforeTheLoad : FightSeconds();
	OutDarkSeals.Reset();
	for (const TWeakObjectPtr<ACataclysmNexusSeal>& Seal : DarkSeals)
	{
		if (Seal.IsValid())
		{
			OutDarkSeals.Add(Seal->Which());
		}
	}
}

void ACataclysmVoidNexusCharacter::GoOnFromASave(float Seconds, const TArray<int32>& Dark)
{
	using Fight = FCataclysmVoidNexusFight;
	if (Seconds < 0.0f)
	{
		return;
	}
	bGoesOnFromASave = true;
	SecondsBeforeTheLoad = Fight::ResumeAt(Seconds);
	DevoursLanded = Fight::DevoursBy(SecondsBeforeTheLoad);
	ErasesBegun = Fight::ErasesDueBy(SecondsBeforeTheLoad);
	DarkSeals.Reset();
	const TArray<ACataclysmNexusSeal*> Room = ACataclysmNexusSeal::AllIn(GetWorld());
	for (const int32 Which : Dark)
	{
		if (Room.IsValidIndex(Which) && Room[Which]->IsLit() && DarkSeals.Num() < Fight::DevoursASealStaysDark)
		{
			Room[Which]->SetLit(false);
			DarkSeals.Add(Room[Which]);
		}
	}
	UE_LOG(LogCataclysm, Log, TEXT("Void Nexus: its fight goes on from %.1f s, saved at %.1f, with %d dark seal(s)"),
		   SecondsBeforeTheLoad, Seconds, DarkSeals.Num());
}

bool ACataclysmVoidNexusCharacter::IsEraseDue() const
{
	return FCataclysmVoidNexusFight::ErasesDueBy(FightSeconds()) > ErasesBegun;
}

FVector ACataclysmVoidNexusCharacter::FloorBelowIt() const
{
	return ACataclysmEnemyController::FloorUnder(this, GetActorLocation());
}

void ACataclysmVoidNexusCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	StepTheCamera();

	// NOTHING OF ITS OWN WHILE IT WAITS FOR THE PLAYER'S FIRST ACTION, its pull and its clock included.
	const UWorld* World = GetWorld();
	if (!World || bWaitsForThePlayersFirstAction || UCataclysmSkillEffects::IsDead(this))
	{
		return;
	}
	if (FightBeganAt < 0.0f)
	{
		FightBeganAt = static_cast<float>(World->GetTimeSeconds());
		for (ACataclysmNexusSeal* Seal : ACataclysmNexusSeal::AllIn(World))
		{
			Seals.Add(Seal);
		}
	}

	// AN ATTACK THAT WILL NOT LAND MARKS NOTHING: its brain has given up the wind-up its markers were drawn for.
	const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController());
	if (!Brain || Brain->WindingUpAbility == INDEX_NONE)
	{
		DismissItsMarkers();
		GetCharacterMovement()->RotationRate.Yaw = FCataclysmVoidNexusFight::TurnDegreesPerSecond;
	}
	StepDevour();
	LetALitSealTakeThemOff();
	DrawThemIn(DeltaSeconds);
}

void ACataclysmVoidNexusCharacter::StepTheCamera()
{
	bool bLives = false;
	bool bIsHere = false;
	for (TActorIterator<ACataclysmPlayerCharacter> It(GetWorld()); It; ++It)
	{
		if (!UCataclysmSkillEffects::IsDead(*It))
		{
			bLives = true;
			bIsHere |= FVector::Dist2D(It->GetActorLocation(), GetActorLocation()) < ACataclysmDungeonFloor::NexusRoomWallRadiusCm;
		}
	}
	bGoesOnFromASave &= bLives;
	KeepTheFightsCamera(bIsHere && !UCataclysmSkillEffects::IsDead(this)
							&& (!bWaitsForThePlayersFirstAction || bGoesOnFromASave),
						/*bAtOnce=*/bWaitsForThePlayersFirstAction);
}

ACataclysmDungeonGameMode* ACataclysmVoidNexusCharacter::Dungeon() const
{
	const TActorIterator<ACataclysmDungeonGameMode> Mode(GetWorld());
	return Mode ? *Mode : nullptr;
}

void ACataclysmVoidNexusCharacter::DrawThemIn(float DeltaSeconds)
{
	using Fight = FCataclysmVoidNexusFight;
	const bool bDevouring = DevourNow() == Fight::EDevour::Drag;
	const float Speed = bDevouring ? Fight::DevourDragCmPerSecond : Fight::PullCmPerSecond;

	// THROUGH EACH BODY'S OWN SWEEP, so the boss's body and the wall hold it, and by the one step every steady pull makes:
	// an immunity to crowd control stops it. The project owner, 2026-12-22: "Immunity stops them".
	for (TActorIterator<ACataclysmCharacterBase> It(GetWorld()); It; ++It)
	{
		ACataclysmCharacterBase* One = *It;
		if (!IsValid(One) || (!bDevouring && !One->IsA<ACataclysmPlayerCharacter>()) || UCataclysmSkillEffects::IsDead(One)
			|| ACataclysmNexusSeal::IsSafe(GetWorld(), One->GetActorLocation()))
		{
			continue;
		}
		UCataclysmSkillEffects::DrawSteadily(this, One, GetActorLocation(), Speed * DeltaSeconds);
	}
}

// ----------------------------------------------------------------------
// Devour. When each part of one comes is `FCataclysmVoidNexusFight::DevourAt`'s.
// ----------------------------------------------------------------------

FCataclysmVoidNexusFight::EDevour ACataclysmVoidNexusCharacter::DevourNow() const
{
	return Seals.IsEmpty() ? FCataclysmVoidNexusFight::EDevour::None : FCataclysmVoidNexusFight::DevourAt(FightSeconds());
}

float ACataclysmVoidNexusCharacter::SecondsToDevour() const
{
	return Seals.IsEmpty() ? -1.0f : FCataclysmVoidNexusFight::SecondsToDevour(FightSeconds());
}

TArray<ACataclysmNexusSeal*> ACataclysmVoidNexusCharacter::LitSeals() const
{
	TArray<ACataclysmNexusSeal*> Lit;
	for (const TWeakObjectPtr<ACataclysmNexusSeal>& Seal : Seals)
	{
		if (Seal.IsValid() && Seal->IsLit())
		{
			Lit.Add(Seal.Get());
		}
	}
	return Lit;
}

void ACataclysmVoidNexusCharacter::StepDevour()
{
	using Fight = FCataclysmVoidNexusFight;
	using EWarning = ACataclysmNexusSeal::EWarning;

	const Fight::EDevour Now = DevourNow();
	if (Now != DevourShown)
	{
		DevourShown = Now;
		for (ACataclysmNexusSeal* Seal : LitSeals())
		{
			Seal->Warn(Now == Fight::EDevour::Flash ? EWarning::Flashing
						   : Now == Fight::EDevour::Drag ? EWarning::Bright
														 : EWarning::None);
		}
		bDevourClipWaits = Now == Fight::EDevour::Drag;
		if (Now == Fight::EDevour::Drag)
		{
			// THE WHOLE FLOOR, FOR AS LONG AS IT DRAGS, and under the seals, so a lit one shows on it as the place left.
			DevourMarker =
				ACataclysmTelegraphMarker::ShowCircle(this, FloorBelowIt(), Fight::RoomReachCm, SecondsToDevour());
			if (DevourMarker.IsValid())
			{
				DevourMarker->DrawAtPriority(ACataclysmNexusSeal::DrawnBeforeMarkers - 1);
			}
		}
	}

	// ITS CLIP ONCE WHAT IS LEFT OF THE DRAG IS THE CLIP'S WAY TO ITS BLOW, as each attack's is (`StartPendingWindUpClip`).
	const float Rate =
		StrikeAlignedPlayRate(DevourClipStrikeSeconds, Fight::DevourDragSeconds, MinimumPlayRate, MaximumPlayRate);
	if (bDevourClipWaits && SecondsToDevour() <= DevourClipStrikeSeconds / Rate)
	{
		bDevourClipWaits = false;
		PlayOneShotAtRate(DevourClip, Rate);
	}

	if (!Seals.IsEmpty() && Fight::DevoursBy(FightSeconds()) > DevoursLanded)
	{
		LandTheDevour();
	}
}

void ACataclysmVoidNexusCharacter::LandTheDevour()
{
	using Fight = FCataclysmVoidNexusFight;
	DevoursLanded = Fight::DevoursBy(FightSeconds());
	if (DevourMarker.IsValid())
	{
		DevourMarker->Dismiss();
	}

	TArray<AActor*> Caught =
		UCataclysmTargeting::FindEnemiesInSphere(GetWorld(), this, FloorBelowIt(), Fight::RoomReachCm);
	Caught.RemoveAll([this](const AActor* One)
					 { return ACataclysmNexusSeal::IsSafe(GetWorld(), One->GetActorLocation()); });

	// THE SEAL THE PLAYER USED GOES DARK: the lit one nearest to them, which is the one they stand on if they stand on one.
	// The one that has been dark for three Devours is lit again. BEFORE THE HIT, because damage given back for the hit can
	// kill the Nexus, and its death lights every seal for good.
	TActorIterator<ACataclysmPlayerCharacter> Player(GetWorld());
	ACataclysmNexusSeal* Used =
		ACataclysmNexusSeal::Nearest(LitSeals(), Player ? Player->GetActorLocation() : GetActorLocation());
	if (DarkSeals.Num() >= Fight::DevoursASealStaysDark)
	{
		if (DarkSeals[0].IsValid())
		{
			DarkSeals[0]->SetLit(true);
		}
		DarkSeals.RemoveAt(0);
	}
	if (Used)
	{
		Used->SetLit(false);
		DarkSeals.Add(Used);
	}

	// AND ITS VOIDLINGS BEFORE THE HIT, for the same reason: its death ends those that stand.
	RaiseTheVoidlings();

	StrikeThese(Caught, Fight::DevourDamagePercent, DevourTags, TEXT("Devour"));
	PlayTheRoarItHeldBack();
}

void ACataclysmVoidNexusCharacter::RaiseTheVoidlings()
{
	ACataclysmDungeonGameMode* Mode = RaisesVoidlings() ? Dungeon() : nullptr;
	if (!Mode)
	{
		return;
	}
	int32 Raised = 0;
	for (const TWeakObjectPtr<ACataclysmNexusSeal>& Seal : DarkSeals)
	{
		ACataclysmEnemyCharacter* One = Seal.IsValid() ? Mode->RaiseAVoidling(Seal->GetActorLocation()) : nullptr;
		if (!One)
		{
			continue;
		}
		// OUT OF THE SEAL'S MIDDLE: a floor places a creature in the middle of a cell, which is up to 2.8 m beside it.
		const FVector Middle = Seal->GetActorLocation();
		const double Stands = One->GetActorLocation().Z;
		One->SetActorLocation(FVector(Middle.X, Middle.Y, Stands), /*bSweep=*/false, nullptr,
							  ETeleportType::TeleportPhysics);
		One->BeginTheClimb(Stands);
		++Raised;
	}
	UE_LOG(LogCataclysm, Log, TEXT("Void Nexus: %d voidling(s) climb out of %d dark seal(s)"), Raised, DarkSeals.Num());
}

void ACataclysmVoidNexusCharacter::LetALitSealTakeThemOff()
{
	ACataclysmDungeonGameMode* Mode = Dungeon();
	const TActorIterator<ACataclysmPlayerCharacter> Player(GetWorld());
	if (Mode && Player && Mode->VoidParasiteStacksHeld() > 0
		&& ACataclysmNexusSeal::IsSafe(GetWorld(), Player->GetActorLocation()))
	{
		Mode->TakeTheVoidlingsOff(TEXT("a lit seal"));
	}
}

void ACataclysmVoidNexusCharacter::PlayPhaseChangeClip(float Seconds)
{
	if (DevourNow() != FCataclysmVoidNexusFight::EDevour::Drag)
	{
		Super::PlayPhaseChangeClip(Seconds);
	}
}

void ACataclysmVoidNexusCharacter::PlayTheRoarItHeldBack()
{
	if (IsChangingPhase())
	{
		PlayPhaseChangeClip(PhaseChangeEndsAtSeconds - static_cast<float>(GetWorld()->GetTimeSeconds()));
	}
}

// ----------------------------------------------------------------------
// The attacks its brain chooses
// ----------------------------------------------------------------------

void ACataclysmVoidNexusCharacter::BeginEnemyAbilityWindUp(int32 Index, AActor* Target)
{
	using Fight = FCataclysmVoidNexusFight;
	DismissItsMarkers();
	PendingWindUpAbility = INDEX_NONE;
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	WindUpBeganAtSeconds = static_cast<float>(World->GetTimeSeconds());
	PendingWindUpAbility = Index;

	// WHERE ITS BRAIN AIMED, which is what the blow is given when it lands.
	const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController());
	const FVector AimedAt = Brain && Brain->WindingUpAbility == Index
		? Brain->WindUpAimedAt
		: ACataclysmEnemyController::FloorUnder(this, (Target ? Target : this)->GetActorLocation());

	// EACH MARKER OUTLASTS THE BLOW BY A THOUGHT, as the brain's own do; the blow takes it away.
	const FVector Middle = FloorBelowIt();
	const FVector Way = Fight::WayTo(Middle, AimedAt, GetActorForwardVector());

	// IT LOOKS AT THE MARKED PLACE WHEN THE BLOW FALLS. Its brain has already pointed it there (`FaceTarget`).
	if (Brain && Brain->WindingUpAbility == Index)
	{
		const double Off = FMath::Abs(FRotator::NormalizeAxis(Way.Rotation().Yaw - GetActorRotation().Yaw));
		GetCharacterMovement()->RotationRate.Yaw = Fight::WindUpTurnDegreesPerSecond(
			static_cast<float>(Off), Brain->WindUpLandsAt - WindUpBeganAtSeconds);
	}

	if (Index == EraseAbility)
	{
		// ONE LET GO BY IS NOT MADE UP FOR, so a roar never leaves it with two to do in a row.
		ErasesBegun = Fight::ErasesDueBy(FightSeconds());
		MarkedFacings = FacingsOfAnErase(AimedAt);
		for (const FVector& Facing : MarkedFacings)
		{
			AttackMarkers.Add(ACataclysmTelegraphMarker::ShowCone(
				this, Middle, Facing, Fight::RoomReachCm, Fight::EraseAngleDegrees,
				Fight::EraseWarningSeconds + ACataclysmEnemyController::ThinkIntervalSeconds));
		}
	}
	else if (Index == BlackShotAbility)
	{
		AttackMarkers.Add(ACataclysmTelegraphMarker::ShowLine(
			this, Middle, Middle + Way * Fight::RoomReachCm, Fight::ShotRadiusCm,
			Fight::ShotWarningSeconds + ACataclysmEnemyController::ThinkIntervalSeconds));
	}
}

void ACataclysmVoidNexusCharacter::StartPendingWindUpClip()
{
	if (PendingWindUpAbility == INDEX_NONE)
	{
		return;
	}
	const UWorld* World = GetWorld();
	const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController());
	if (!World || !Brain || Brain->WindingUpAbility != PendingWindUpAbility)
	{
		PendingWindUpAbility = INDEX_NONE;
		return;
	}
	const float Strike = AttackClipStrikeSeconds[PendingWindUpAbility];
	const float LandsAfter = Brain->WindUpLandsAt - WindUpBeganAtSeconds;
	if (World->GetTimeSeconds() - WindUpBeganAtSeconds + UE_KINDA_SMALL_NUMBER
		< StrikeAlignedDelaySeconds(Strike, LandsAfter, MinimumPlayRate, MaximumPlayRate))
	{
		return;
	}
	UAnimSequence* Clip = AttackClips.IsValidIndex(PendingWindUpAbility) ? AttackClips[PendingWindUpAbility].Get() : nullptr;
	PendingWindUpAbility = INDEX_NONE;
	PlayOneShotAtRate(Clip, StrikeAlignedPlayRate(Strike, LandsAfter, MinimumPlayRate, MaximumPlayRate));
}

void ACataclysmVoidNexusCharacter::UseEnemyAbility(int32 Index, AActor* Target, const FVector& AimedAt)
{
	DismissItsMarkers();
	PendingWindUpAbility = INDEX_NONE;
	switch (Index)
	{
	case EraseAbility:
		LayTheWedges(AimedAt);
		break;
	case SmashAbility:
		LandTheSmash(AimedAt);
		break;
	case BlackShotAbility:
		FireTheBlackShot(AimedAt);
		break;
	default:
		return;
	}

	PlayTheRoarItHeldBack();
}

void ACataclysmVoidNexusCharacter::LandTheSmash(const FVector& AimedAt)
{
	using Fight = FCataclysmVoidNexusFight;
	const bool bRound = Fight::IsRoundSmash(SmashesLanded);
	++SmashesLanded;

	// THE GROUND ITS BRAIN MARKED: from the floor below it, towards where the wind-up was aimed.
	const FVector Middle = FloorBelowIt();
	StrikeThese(UCataclysmTargeting::FindEnemiesInCone(
					GetWorld(), this, Middle, Fight::WayTo(Middle, AimedAt, GetActorForwardVector()), Fight::SmashReachCm,
					bRound ? 360.0f : Fight::SmashAngleDegrees),
				Fight::SmashDamagePercent, CleaveTags, bRound ? TEXT("Smash all round") : TEXT("Smash"));
}

FVector ACataclysmVoidNexusCharacter::ShotLeavesFrom(const FVector& /*AimedAt*/) const
{
	return FloorBelowIt() + FVector(0.0, 0.0, FCataclysmVoidNexusFight::ShotHeightCm);
}

void ACataclysmVoidNexusCharacter::FireTheBlackShot(const FVector& AimedAt)
{
	using Fight = FCataclysmVoidNexusFight;
	const FVector Middle = FloorBelowIt();
	const FVector From = ShotLeavesFrom(AimedAt);
	LastBlackShot = ACataclysmProjectile::Fire(
		this, From, From + Fight::WayTo(Middle, AimedAt, GetActorForwardVector()) * Fight::RoomReachCm, Fight::ShotRadiusCm,
		Fight::ShotSpeedCmPerSecond, Fight::ShotPierce, /*bInReturns=*/false, Fight::ShotDamagePercent,
		UCataclysmSkillShapes::TagsFromCell(SoulfallTags), /*bInBurns=*/false);
}

TArray<FVector> ACataclysmVoidNexusCharacter::FacingsOfAnErase(const FVector& AimedAt) const
{
	using Fight = FCataclysmVoidNexusFight;
	const FVector Middle = FloorBelowIt();
	const FVector Way = Fight::WayTo(Middle, AimedAt, GetActorForwardVector());

	// THE LIT SEALS THAT NO WEDGE BURNING NOW WILL STILL BURN AT THE NEXT DEVOUR. A wedge of the round before is out by then.
	TArray<double> Clear;
	const float ToDevour = SecondsToDevour();
	const TArray<ACataclysmGroundZone*> Burning = BurningWedges();
	for (const ACataclysmNexusSeal* Seal : LitSeals())
	{
		const double Bearing = (Seal->GetActorLocation() - Middle).Rotation().Yaw;
		const auto BurnsIt = [Bearing, ToDevour](const ACataclysmGroundZone* Wedge)
		{
			const double Off = FMath::UnwindDegrees(Wedge->GetActorRotation().Yaw - Bearing);
			return Wedge->GetLifeSpan() > ToDevour && FMath::Abs(Off) < Fight::WedgeReachesASealDegrees();
		};
		if (!Burning.ContainsByPredicate(BurnsIt))
		{
			Clear.Add(Bearing);
		}
	}
	const double Aimed = Way.Rotation().Yaw;
	const double Turn = Fight::TurnToLeaveASealClear(Aimed, ErasesTwice(), Clear);
	return Fight::EraseFacings(FRotator(0.0, Aimed + Turn, 0.0).Vector(), ErasesTwice());
}

void ACataclysmVoidNexusCharacter::LayTheWedges(const FVector& AimedAt)
{
	using Fight = FCataclysmVoidNexusFight;
	Wedges.RemoveAll([](const TWeakObjectPtr<ACataclysmGroundZone>& Wedge) { return !Wedge.IsValid(); });

	// PRICED ONCE, WHEN IT IS LAID, off its own attack damage, as the Gatekeeper's burning ground is.
	const float PerSecond = UCataclysmSkillEffects::WeaponDamageOf(UCataclysmTargeting::AbilitySystemOf(this))
		* Fight::EraseBurnPercent / 100.0f;
	const FVector Middle = FloorBelowIt();
	const TArray<FVector> Facings = MarkedFacings.IsEmpty() ? FacingsOfAnErase(AimedAt) : MarkedFacings;
	MarkedFacings.Reset();
	for (const FVector& Facing : Facings)
	{
		if (ACataclysmGroundZone* Wedge = ACataclysmGroundZone::SpawnWedge(
				this, Middle, Facing, Fight::RoomReachCm, Fight::EraseAngleDegrees, Fight::EraseBurnSeconds, PerSecond))
		{
			Wedge->OneCastsSweeps = WedgesBurn;
			Wedge->LieAs(ECataclysmFloorKind::Flesh);
			Wedges.Add(Wedge);
		}
	}
}

TArray<ACataclysmGroundZone*> ACataclysmVoidNexusCharacter::BurningWedges() const
{
	TArray<ACataclysmGroundZone*> Burning;
	for (const TWeakObjectPtr<ACataclysmGroundZone>& Wedge : Wedges)
	{
		if (Wedge.IsValid())
		{
			Burning.Add(Wedge.Get());
		}
	}
	return Burning;
}

void ACataclysmVoidNexusCharacter::DismissItsMarkers()
{
	for (const TWeakObjectPtr<ACataclysmTelegraphMarker>& Marker : AttackMarkers)
	{
		if (Marker.IsValid())
		{
			Marker->Dismiss();
		}
	}
	AttackMarkers.Reset();
}

void ACataclysmVoidNexusCharacter::ClearTheFloorOfItsAttacks()
{
	DismissItsMarkers();
	for (ACataclysmGroundZone* Wedge : BurningWedges())
	{
		Wedge->Destroy();
	}
	Wedges.Reset();

	if (DevourMarker.IsValid())
	{
		DevourMarker->Dismiss();
	}
	// THE DARK ONES BESIDE THE REST, because a load puts those out before the fight goes on and finds its seals.
	TArray<TWeakObjectPtr<ACataclysmNexusSeal>> ToLight = Seals;
	ToLight.Append(DarkSeals);
	for (const TWeakObjectPtr<ACataclysmNexusSeal>& Seal : ToLight)
	{
		if (Seal.IsValid())
		{
			Seal->SetLit(true);
			Seal->Warn(ACataclysmNexusSeal::EWarning::None);
		}
	}
	DarkSeals.Reset();
}

void ACataclysmVoidNexusCharacter::HandleDeath()
{
	ClearTheFloorOfItsAttacks();
	ACataclysmDungeonGameMode* Mode = Dungeon();
	if (Mode)
	{
		Mode->EndTheVoidlings(TEXT("the Void Nexus's death"));
	}
	// AND A SMASH'S WARNING, which its brain draws and not it: that blow will not land.
	if (ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController()))
	{
		Brain->CancelWindUp();
	}
	Super::HandleDeath();
	KeepTheFightsCamera(false);
}

void ACataclysmVoidNexusCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ClearTheFloorOfItsAttacks();
	KeepTheFightsCamera(false);
	Super::EndPlay(EndPlayReason);
}
