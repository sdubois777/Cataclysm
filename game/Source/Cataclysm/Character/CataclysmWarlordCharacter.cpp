// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmWarlordCharacter.h"
#include "Cataclysm.h"
#include "AbilitySystem/CataclysmParticleEffect.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "AnimationRuntime.h"
#include "Animation/AnimSequence.h"
#include "Character/CataclysmCreatureAnimInstance.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmPsykerCharacter.h"
#include "Dungeon/CataclysmArenaGate.h"
#include "Dungeon/CataclysmArenaStands.h"
#include "Dungeon/CataclysmColosseumShape.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameplayTagContainer.h"
#include "Particles/ParticleSystemComponent.h"
#include "UObject/SoftObjectPath.h"

const TCHAR* ACataclysmWarlordCharacter::WarlordName = TEXT("The Warlord");

// THE OWNER'S CHOICE OF 2026-12-09: Greystone in the White Tiger skin, with its bear (tiger) helm.
const TCHAR* ACataclysmWarlordCharacter::WarlordMeshPath =
	TEXT("/Game/ParagonGreystone/Characters/Heroes/Greystone/Skins/WhiteTiger/Meshes/Greystone_WhiteTiger.Greystone_WhiteTiger");
const TCHAR* ACataclysmWarlordCharacter::WarlordAnimationFolder =
	TEXT("/Game/ParagonGreystone/Characters/Heroes/Greystone/Animations");
const TCHAR* ACataclysmWarlordCharacter::WarlordHelmPath = TEXT(
	"/Game/ParagonGreystone/Characters/Heroes/Greystone/Skins/WhiteTiger/Meshes/SM_Greystone_TigerHelm.SM_Greystone_TigerHelm");

const FName ACataclysmWarlordCharacter::HelmBone(TEXT("head"));
const FName ACataclysmWarlordCharacter::EyesSocket(TEXT("Eyes_Position"));
const FName ACataclysmWarlordCharacter::ShieldBone(TEXT("shield_outer"));

const TCHAR* ACataclysmWarlordCharacter::DeflectClipName = TEXT("Deflect_InPlace");

// THE PROPOSAL'S ROW 2: the run on `TravelMode_Fwd`, the crash on `Stun_Start`, the turn on `HitReact_Front`.
const TCHAR* ACataclysmWarlordCharacter::ChargeRunClipName = TEXT("TravelMode_Fwd");
const TCHAR* ACataclysmWarlordCharacter::CrashClipName = TEXT("Stun_Start");
const TCHAR* ACataclysmWarlordCharacter::WallTurnClipName = TEXT("HitReact_Front");
// THE PROPOSAL'S ROW 5: he points his sword on `Emote_Taunt_SwordPoint_T1` for the warning.
const TCHAR* ACataclysmWarlordCharacter::VolleyClipName = TEXT("Emote_Taunt_SwordPoint_T1");
const TCHAR* ACataclysmWarlordCharacter::VolleyLandedColourHex = TEXT("FFE680");
// WRITTEN OUT RATHER THAN READ FROM THE PSYKER'S, so no static's order of construction matters; a test holds the two
// the same.
const TCHAR* ACataclysmWarlordCharacter::VolleyTags = TEXT("Type.AOE.PointBlank, Type.Ranged");
const TCHAR* ACataclysmWarlordCharacter::DeflectEffectPath = TEXT(
	"/Game/ParagonGreystone/FX/Particles/Greystone/Abilities/Deflect/FX/P_Greystone_Deflect_Looping.P_Greystone_Deflect_Looping");

namespace CataclysmWarlord
{
	/** Each swing's clip, angle and measured strike, in the order the proposal's table gives them. */
	const TCHAR* const SwingClips[ACataclysmWarlordCharacter::SwordChainSwings] = {
		TEXT("Attack_A_Med"), TEXT("Attack_B_Med"), TEXT("Attack_C_Med")};
	constexpr float SwingAngles[ACataclysmWarlordCharacter::SwordChainSwings] = {120.0f, 120.0f, 180.0f};
	constexpr float SwingStrikes[ACataclysmWarlordCharacter::SwordChainSwings] = {0.275f, 0.242f, 0.284f};

	/** The clips' made lengths, measured: 0.800, 1.333 and 1.867 s. */
	constexpr float SwingClipSeconds[ACataclysmWarlordCharacter::SwordChainSwings] = {0.8f, 1.3333f, 1.8667f};

	constexpr bool EveryStrikeIsInsideItsClipAndItsWarning()
	{
		for (int32 Swing = 0; Swing < ACataclysmWarlordCharacter::SwordChainSwings; ++Swing)
		{
			if (SwingStrikes[Swing] <= 0.0f || SwingStrikes[Swing] >= SwingClipSeconds[Swing]
				|| SwingStrikes[Swing] >= ACataclysmWarlordCharacter::SwingWindUpSeconds)
			{
				return false;
			}
		}
		return true;
	}
	static_assert(EveryStrikeIsInsideItsClipAndItsWarning(),
		"Each swing's measured strike must fall inside its clip and inside its warning, or the clip cannot start before it.");
}

// THE MARKER'S RAYS FALL ON EACH PATH'S MIDDLE LINE, every quarter of a turn, so a ray left at nought marks each line.
static_assert(ACataclysmWarlordCharacter::VolleyRays % 4 == 0,
	"The Volley's rays must include the four that lie on the paths' middle lines, or the marked area crosses a line.");

// THREE GUARD LET THROUGH 40% OF A BLOW, the proposal's "20% less damage taken per stack", three stacks. Here and not in
// the header, where the class is not yet complete and its constexpr function cannot be evaluated.
static_assert(ACataclysmWarlordCharacter::GuardDamageTakenShare(ACataclysmWarlordCharacter::MostGuard) > 0.4f - 1.0e-5f
	&& ACataclysmWarlordCharacter::GuardDamageTakenShare(ACataclysmWarlordCharacter::MostGuard) < 0.4f + 1.0e-5f,
	"Three Guard must let through 40% of a blow, the proposal's 60% less.");

// THE CONE RULE IS THE PSYKER'S MIND LASH'S, at the same 3 m, so the two bosses cannot come to follow different ones.
static_assert(ACataclysmWarlordCharacter::SwordChainRadiusCm == ACataclysmPsykerCharacter::MindLashRadiusCm
	&& ACataclysmWarlordCharacter::SwingWindUpSeconds == ACataclysmPsykerCharacter::MindLashWindUpSeconds,
	"Each swing's warning must be the project's cone rule at 3 m, which Mind Lash's is.");

ACataclysmWarlordCharacter::ACataclysmWarlordCharacter()
{
	// THE GATEKEEPER'S ROW, as the proposal assumes, which its parent's constructor has already named. Its phases at 66%
	// and 33%, its reach and its flinches are its own.
	PhaseHealthFractions = {0.66f, 0.33f};
	MeleeReachCm = SwordChainRadiusCm;
	GetCapsuleComponent()->InitCapsuleSize(WarlordCapsuleRadius, WarlordCapsuleHalfHeight);
	SetHitReactionClipsIn(WarlordAnimationFolder, TEXT("HitReact_Front"), TEXT("HitReact_Back"), TEXT("HitReact_Left"),
						  TEXT("HitReact_Right"));

	// THE HELM ON THE HEAD BONE, no offset; its turn is set when the body is (`ResolveBody`). It touches nothing.
	HelmMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Helm"));
	HelmMesh->SetupAttachment(GetMesh(), HelmBone);
	HelmMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HelmMesh->SetGenerateOverlapEvents(false);
	HelmMesh->SetCanEverAffectNavigation(false);
	HelmMesh->CanCharacterStepUpOn = ECB_No;
}

float ACataclysmWarlordCharacter::SwingAngleDegrees(int32 Swing)
{
	return CataclysmWarlord::SwingAngles[FMath::Clamp(Swing, 0, SwordChainSwings - 1)];
}

const TCHAR* ACataclysmWarlordCharacter::SwingClipName(int32 Swing)
{
	return CataclysmWarlord::SwingClips[FMath::Clamp(Swing, 0, SwordChainSwings - 1)];
}

float ACataclysmWarlordCharacter::SwingStrikeSeconds(int32 Swing)
{
	return CataclysmWarlord::SwingStrikes[FMath::Clamp(Swing, 0, SwordChainSwings - 1)];
}

float ACataclysmWarlordCharacter::SwingClipDelaySeconds(int32 Swing)
{
	// AT ITS MADE SPEED, started its strike time before the warning ends, waiting in idle before: the Death boss's way.
	return SwingWindUpSeconds - SwingStrikeSeconds(Swing);
}

FQuat ACataclysmWarlordCharacter::HelmRotationFor(const USkeletalMesh* Body)
{
	if (!Body)
	{
		return FQuat::Identity;
	}
	const FReferenceSkeleton& Skeleton = Body->GetRefSkeleton();
	const int32 Head = Skeleton.FindBoneIndex(HelmBone);
	if (Head == INDEX_NONE)
	{
		return FQuat::Identity;
	}
	// THE HELM WAS MODELLED IN THE BODY'S FRAME, AT ITS ORIGIN (measured 2026-12-11), so on the bone it needs the bone's
	// own turn undone: the inverse of `head`'s reference-pose rotation in component space. The coordinating session's
	// ruling of 2026-12-11; provisional until it has been looked at in play.
	TArray<FTransform> ComponentSpace;
	FAnimationRuntime::FillUpComponentSpaceTransforms(Skeleton, Skeleton.GetRefBonePose(), ComponentSpace);
	return ComponentSpace.IsValidIndex(Head) ? ComponentSpace[Head].GetRotation().Inverse() : FQuat::Identity;
}

bool ACataclysmWarlordCharacter::ResolveBody(bool bIncludeAnimation)
{
	USkeletalMeshComponent* MeshComponent = GetMesh();
	if (!MeshComponent)
	{
		return false;
	}
	USkeletalMesh* Body = Cast<USkeletalMesh>(FSoftObjectPath(WarlordMeshPath).TryLoad());
	if (!Body)
	{
		UE_LOG(LogCataclysm, Warning,
			   TEXT("Warlord art not found at %s, so it is keeping the placeholder cylinder. This is expected anywhere "
					"but the main checkout, which alone has the ParagonGreystone pack."),
			   WarlordMeshPath);
		return false;
	}
	MeshComponent->SetSkeletalMesh(Body);
	// FEET AT THE CAPSULE'S FOOT, turned to face along the capsule's forward, as every Paragon body here is.
	MeshComponent->SetRelativeLocationAndRotation(FVector(0.0f, 0.0f, -WarlordCapsuleHalfHeight),
												  FRotator(0.0f, -90.0f, 0.0f));

	if (HelmMesh)
	{
		HelmMesh->SetStaticMesh(Cast<UStaticMesh>(FSoftObjectPath(WarlordHelmPath).TryLoad()));
		HelmMesh->SetRelativeLocationAndRotation(FVector::ZeroVector, HelmRotationFor(Body));
	}

	// GUARD'S EFFECT ON HIM, AND ITS BRIGHTER COPY ON THE SHIELD FOR THE STANCE. Off until they are wanted.
	if (!GuardGlow)
	{
		GuardGlow = FCataclysmParticleEffect::Attach(MeshComponent, DeflectEffectPath,
													 FVector(0.0f, 0.0f, WarlordCapsuleHalfHeight), 1.0f, false);
	}
	if (!ShieldStanceGlow)
	{
		ShieldStanceGlow =
			FCataclysmParticleEffect::Attach(MeshComponent, DeflectEffectPath, FVector::ZeroVector, ShieldGlowScale, false);
		if (ShieldStanceGlow)
		{
			ShieldStanceGlow->AttachToComponent(MeshComponent, FAttachmentTransformRules::KeepRelativeTransform, ShieldBone);
		}
	}
	ShowGuard();

	if (bIncludeAnimation)
	{
		auto Load = [](const TCHAR* Name)
		{ return Cast<UAnimSequence>(FSoftObjectPath(ClipPathIn(WarlordAnimationFolder, Name)).TryLoad()); };

		// THE PARENT'S IDLE AND WALK SLOTS, so its looping animation plays the Warlord's.
		IdleAnimation = Load(TEXT("Idle"));
		JogAnimation = Load(TEXT("Jog_Fwd"));
		ChargeRunAnimation = Load(ChargeRunClipName);
		CrashAnimation = Load(CrashClipName);
		WallTurnAnimation = Load(WallTurnClipName);
		VolleyAnimation = Load(VolleyClipName);
		SwingAnimations.Reset();
		for (int32 Swing = 0; Swing < SwordChainSwings; ++Swing)
		{
			SwingAnimations.Add(Load(SwingClipName(Swing)));
		}
		DeflectAnimation = Load(DeflectClipName);
		DeathAnimations.Reset();
		DeathAnimations.Add(Load(TEXT("Death")));
		// NONE OF THE GATEKEEPER'S CLIPS: it plays none of its attacks.
		CleaveAnimation = nullptr;
		SoulfallAnimation = nullptr;
		CallAnimation = nullptr;
		UltimateAnimation = nullptr;

		LoadHitReactionClips();
		UCataclysmCreatureAnimInstance::UseOn(MeshComponent);

		bool bEverySwing = true;
		for (const TObjectPtr<UAnimSequence>& Swing : SwingAnimations)
		{
			bEverySwing &= Swing != nullptr;
		}
		if (!IdleAnimation || !JogAnimation || !bEverySwing || !DeflectAnimation || !ChargeRunAnimation || !CrashAnimation
			|| !WallTurnAnimation || !VolleyAnimation)
		{
			UE_LOG(LogCataclysm, Warning,
				   TEXT("Warlord animations missing: idle %s, walk %s, swings %s, Deflect %s, run %s, crash %s, turn %s, "
						"Volley %s."),
				   IdleAnimation ? TEXT("found") : TEXT("MISSING"), JogAnimation ? TEXT("found") : TEXT("MISSING"),
				   bEverySwing ? TEXT("found") : TEXT("MISSING"), DeflectAnimation ? TEXT("found") : TEXT("MISSING"),
				   ChargeRunAnimation ? TEXT("found") : TEXT("MISSING"), CrashAnimation ? TEXT("found") : TEXT("MISSING"),
				   WallTurnAnimation ? TEXT("found") : TEXT("MISSING"), VolleyAnimation ? TEXT("found") : TEXT("MISSING"));
		}
	}

	if (PlaceholderBody)
	{
		PlaceholderBody->SetVisibility(false);
	}
	UE_LOG(LogCataclysm, Verbose, TEXT("The Warlord is wearing %s."), WarlordMeshPath);
	return true;
}

TArray<FCataclysmEnemyAbility> ACataclysmWarlordCharacter::EnemyAbilities() const
{
	// DEFLECT: A STANCE, NOT AN AREA, so no marker; it lands at once and holds him for its length.
	FCataclysmEnemyAbility Deflect;
	Deflect.Name = TEXT("Deflect");
	Deflect.Phase = 1;
	Deflect.MinRangeCm = DeflectMinRangeCm;
	Deflect.MaxRangeCm = 10000.0f;
	Deflect.CooldownSeconds = DeflectCooldownSeconds;
	Deflect.WindUpSeconds = 0.0f;
	Deflect.Shape = ECataclysmSkillShape::SelfBuff;
	Deflect.bArcsOntoItsTarget = false;
	Deflect.bDrawsNoMarker = true;
	Deflect.MarkerRadiusCm = 0.0f;

	// THE SWORD CHAIN: the brain winds up and lands the first swing; the Warlord the second and third.
	FCataclysmEnemyAbility Chain;
	Chain.Name = TEXT("Sword Chain");
	Chain.Phase = 1;
	Chain.MinRangeCm = 0.0f;
	Chain.MaxRangeCm = SwordChainRadiusCm;
	Chain.CooldownSeconds = 0.0f;
	Chain.WindUpSeconds = SwingWindUpSeconds;
	Chain.Shape = ECataclysmSkillShape::Strike;
	Chain.bArcsOntoItsTarget = false;
	Chain.MarkerRadiusCm = SwordChainRadiusCm;
	Chain.ConeAngleDegrees = SwingAngleDegrees(0);
	Chain.bIsBasicAttack = true;

	// SHIELD CHARGE: a line he draws himself as the wind-up begins, so the brain draws none; he runs it himself.
	FCataclysmEnemyAbility Charge;
	Charge.Name = TEXT("Shield Charge");
	Charge.Phase = 1;
	Charge.MinRangeCm = ShieldChargeMinRangeCm;
	Charge.MaxRangeCm = 10000.0f;
	Charge.CooldownSeconds = ShieldChargeCooldownSeconds;
	Charge.WindUpSeconds = ShieldChargeWindUpSeconds;
	Charge.Shape = ECataclysmSkillShape::Movement;
	Charge.bArcsOntoItsTarget = false;
	Charge.bDrawsNoMarker = true;
	Charge.MarkerRadiusCm = ShieldChargeHalfWidthCm;

	// THE VOLLEY: HIS STANDS FIRE, at any range. He marks its two quarters himself as the wind-up begins, so the brain
	// draws nothing; it lands where it was marked, as the Psyker's Psychic Nova does.
	FCataclysmEnemyAbility Volley;
	Volley.Name = TEXT("Volley");
	Volley.Phase = 1;
	Volley.MinRangeCm = 0.0f;
	Volley.MaxRangeCm = 10000.0f;
	Volley.CooldownSeconds = VolleyCooldownSeconds;
	Volley.WindUpSeconds = VolleyWindUpSeconds;
	Volley.Shape = ECataclysmSkillShape::Strike;
	Volley.bArcsOntoItsTarget = false;
	Volley.bDrawsNoMarker = true;
	Volley.MarkerRadiusCm = 0.0f;

	TArray<FCataclysmEnemyAbility> Abilities;
	Abilities.SetNum(4);
	Abilities[DeflectAbility] = Deflect;
	Abilities[SwordChainAbility] = Chain;
	Abilities[ShieldChargeAbility] = Charge;
	Abilities[VolleyAbility] = Volley;
	return Abilities;
}

float ACataclysmWarlordCharacter::DesignedSecondsBetweenAttacks() const
{
	// COUNTED FROM THE CHAIN'S LAST SWING: the brain counts from the landing it made, the first swing's, so the two the
	// Warlord strikes itself are added after a chain.
	return LastAttackUsed == SwordChainAbility
		? WarlordAttackIntervalSeconds + static_cast<float>(SwordChainSwings - 1) * SwingWindUpSeconds
		: WarlordAttackIntervalSeconds;
}

void ACataclysmWarlordCharacter::BeginEnemyAbilityWindUp(int32 Index, AActor* Target)
{
	if (Index == ShieldChargeAbility)
	{
		ShowTheChargeLine(Target);
		return;
	}
	if (Index == VolleyAbility)
	{
		BeginTheVolley(Target);
		return;
	}
	// NOT THE GATEKEEPER'S: its indices are not these.
	if (Index != SwordChainAbility)
	{
		return;
	}
	EndTheChain();
	const UWorld* World = GetWorld();
	ChainSwing = 0;
	ChainSwingsStruck = 0;
	SwingBeganAt = World ? static_cast<float>(World->GetTimeSeconds()) : 0.0f;
	bSwingClipStarted = false;
	SwingFrom = GetActorLocation();
	ChainTarget = Target;
}

void ACataclysmWarlordCharacter::UseEnemyAbility(int32 Index, AActor* Target, const FVector& AimedAt)
{
	if (Index == DeflectAbility)
	{
		BeginTheStance();
		return;
	}
	if (Index == ShieldChargeAbility)
	{
		// A CHARGE NOBODY WOUND UP (a test, or a brain that skipped the wind-up) fixes its line now.
		if (!bLineShown)
		{
			ShowTheChargeLine(Target);
		}
		ClearTheChargeLine();
		FVector Along = LineEnd - GetActorLocation();
		Along.Z = 0.0f;
		if (!Along.IsNearlyZero())
		{
			SetActorRotation(Along.Rotation());
		}
		LastEnd = EChargeEnd::None;
		bHeldAfterCharge = false;
		bChargeRunning = true;
		UseTheRunClip(true);
		BeginCharge(LineEnd, ShieldChargeSpeedCmPerSecond, ShieldChargeHalfWidthCm, ShieldChargeDamagePercent);
		return;
	}
	if (Index == VolleyAbility)
	{
		// A VOLLEY NOBODY WOUND UP (a test, or a brain that skipped the wind-up) fixes its quarters now.
		if (!bVolleyShown)
		{
			BeginTheVolley(Target);
		}
		FireTheVolley();
		return;
	}
	if (Index != SwordChainAbility)
	{
		return;
	}
	// A FIRST SWING NOBODY WOUND UP (a test, or a brain that skipped the wind-up) strikes from where he stands.
	if (ChainSwing != 0)
	{
		ChainSwing = 0;
		ChainSwingsStruck = 0;
		SwingFrom = GetActorLocation();
	}
	if (Target)
	{
		ChainTarget = Target;
	}
	SwingAimedAt = AimedAt;
	StrikeSwing();
	BeginSwing(1);
}

void ACataclysmWarlordCharacter::StartPendingWindUpClip()
{
	const UWorld* World = GetWorld();
	if (ChainSwing == INDEX_NONE || bSwingClipStarted || !World)
	{
		return;
	}
	// THE FIRST SWING IS THE BRAIN'S WIND-UP: one it has dropped is no swing, and leaves nothing behind.
	if (ChainSwing == 0)
	{
		const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController());
		if (!Brain || Brain->WindingUpAbility != SwordChainAbility)
		{
			EndTheChain();
			return;
		}
	}
	const float Elapsed = static_cast<float>(World->GetTimeSeconds()) - SwingBeganAt;
	if (Elapsed + UE_KINDA_SMALL_NUMBER < SwingClipDelaySeconds(ChainSwing))
	{
		return;
	}
	bSwingClipStarted = true;
	if (SwingAnimations.IsValidIndex(ChainSwing) && SwingAnimations[ChainSwing])
	{
		PlayOneShotAtRate(SwingAnimations[ChainSwing].Get(), 1.0f);
	}
}

void ACataclysmWarlordCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const UWorld* World = GetWorld();
	if (!World || UCataclysmSkillEffects::IsDead(this))
	{
		return;
	}
	const float Now = static_cast<float>(World->GetTimeSeconds());
	StepTheChain(Now);
	StepTheCharge(Now);
	StepTheVolley();
	if (bDeflecting && Now + UE_KINDA_SMALL_NUMBER >= StanceEndsAt)
	{
		EndTheStance();
	}
	ShowGuard();
}

void ACataclysmWarlordCharacter::StepTheChain(float NowSeconds)
{
	// THE SECOND AND THIRD SWINGS ARE HIS OWN; THE FIRST IS STRUCK WHEN THE BRAIN LANDS IT.
	if (ChainSwing < 1 || NowSeconds - SwingBeganAt + UE_KINDA_SMALL_NUMBER < SwingWindUpSeconds)
	{
		return;
	}
	StrikeSwing();
	if (ChainSwing + 1 < SwordChainSwings)
	{
		BeginSwing(ChainSwing + 1);
	}
	else
	{
		EndTheChain();
	}
}

void ACataclysmWarlordCharacter::BeginSwing(int32 Swing)
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	ChainSwing = Swing;
	SwingBeganAt = static_cast<float>(World->GetTimeSeconds());
	bSwingClipStarted = false;
	SwingFrom = GetActorLocation();

	// AT THE PLAYER AS IT BEGINS, so the next cone follows them; along his own forward when they are gone.
	const AActor* Target = ChainTarget.Get();
	const bool bTargetStands = IsValid(Target) && !UCataclysmSkillEffects::IsDead(Target);
	SwingAimedAt = bTargetStands ? Target->GetActorLocation() : SwingFrom + GetActorForwardVector() * SwordChainRadiusCm;
	FVector Facing = SwingAimedAt - SwingFrom;
	Facing.Z = 0.0f;
	if (Facing.IsNearlyZero())
	{
		Facing = GetActorForwardVector();
	}
	SetActorRotation(Facing.Rotation());

	// DRAWN AS THE LAST ONE LANDS, for the whole warning and one thinking interval more, as the brain's own are.
	if (ACataclysmTelegraphMarker* Previous = SwingMarker.Get())
	{
		Previous->Dismiss();
	}
	SwingMarker = ACataclysmTelegraphMarker::ShowCone(
		this, ACataclysmEnemyController::FloorUnder(this, SwingFrom), Facing, SwordChainRadiusCm, SwingAngleDegrees(Swing),
		SwingWindUpSeconds + ACataclysmEnemyController::ThinkIntervalSeconds);
}

void ACataclysmWarlordCharacter::StrikeSwing()
{
	UWorld* World = GetWorld();
	if (!World || ChainSwing == INDEX_NONE)
	{
		return;
	}
	if (ACataclysmTelegraphMarker* Shown = SwingMarker.Get())
	{
		Shown->Dismiss();
	}
	SwingMarker = nullptr;

	// THE GROUND THE CONE SHOWED: from where its warning began, toward where it was aimed (Dread Cleave's rule).
	FVector Facing = SwingAimedAt - SwingFrom;
	Facing.Z = 0.0f;
	if (Facing.IsNearlyZero())
	{
		Facing = GetActorForwardVector();
	}
	const float Angle = SwingAngleDegrees(ChainSwing);
	const TArray<AActor*> Caught = UCataclysmTargeting::FindEnemiesInCone(World, this, SwingFrom, Facing.GetSafeNormal(),
																		 SwordChainRadiusCm, Angle);
	// THE GATEKEEPER'S CLEAVE TAGS: a blade's sweep in front of him, melee, area so it is not evaded.
	StrikeThese(Caught, SwordChainDamagePercent, CleaveTags);
	LastStruckAngle = Angle;
	LastStruckCaught = Caught.Num();
	++ChainSwingsStruck;
}

void ACataclysmWarlordCharacter::EndTheChain()
{
	if (ACataclysmTelegraphMarker* Shown = SwingMarker.Get())
	{
		Shown->Dismiss();
	}
	SwingMarker = nullptr;
	ChainSwing = INDEX_NONE;
	bSwingClipStarted = false;
}

void ACataclysmWarlordCharacter::ShowTheChargeLine(AActor* Target)
{
	ClearTheChargeLine();
	const FVector From = GetActorLocation();
	FVector Aim = IsValid(Target) ? Target->GetActorLocation() - From : GetActorForwardVector();
	Aim.Z = 0.0f;
	if (Aim.IsNearlyZero())
	{
		Aim = GetActorForwardVector();
		Aim.Z = 0.0f;
	}
	const FVector Direction = Aim.GetSafeNormal();
	ChargeTarget = Target;

	// THROUGH WHERE THE PLAYER STANDS NOW, TO THE WALL; HIS BODY STOPS AGAINST IT. With no colosseum, the oval's length.
	bLineMeetsWall = false;
	LineGate = nullptr;
	WallPoint = From + Direction * ChargeLengthWithNoRoomCm;
	LineEnd = WallPoint;
	if (const ACataclysmDungeonFloor* Room = ACataclysmDungeonFloor::FindColosseum(GetWorld()))
	{
		const FCataclysmColosseumShape Shape = Room->ColosseumShape();
		FVector Met;
		if (Shape.WallPointAlong(From, Direction, Met))
		{
			bLineMeetsWall = true;
			WallPoint = Met;
			// THE WALL SHRUNK BY HIS BODY: where his centre stops with his capsule against the wall, at any angle.
			const float Body = (GetCapsuleComponent() ? GetCapsuleComponent()->GetScaledCapsuleRadius() : WarlordCapsuleRadius)
				+ ChargeWallClearanceCm;
			FCataclysmColosseumShape BodyShape = Shape;
			BodyShape.HalfLengthCm -= Body;
			BodyShape.HalfWidthCm -= Body;
			FVector Stop;
			LineEnd = BodyShape.WallPointAlong(From, Direction, Stop) ? Stop : From;

			const ECataclysmArenaGate GateMet = Shape.GateAt(WallPoint);
			if (GateMet != ECataclysmArenaGate::None)
			{
				for (ACataclysmArenaGate* Gate : Room->Gates())
				{
					if (Gate && Gate->Which() == GateMet)
					{
						LineGate = Gate;
					}
				}
			}
		}
	}

	// "A LINE MARKER 3 m WIDE FOR 1.1 s", for the warning and one thinking interval more, as his swings' cones are.
	LineMarker = ACataclysmTelegraphMarker::ShowLine(this, ACataclysmEnemyController::FloorUnder(this, From),
													 ACataclysmEnemyController::FloorUnder(this, LineEnd),
													 ShieldChargeHalfWidthCm,
													 ShieldChargeWindUpSeconds + ACataclysmEnemyController::ThinkIntervalSeconds);
	// "WHERE IT ENDS ON A GATE THAT WILL STOP HIM, THE GATE GLOWS": the gate itself declines when it will not.
	if (ACataclysmArenaGate* Gate = LineGate.Get())
	{
		Gate->ShowItWillStop(true);
	}
	bLineShown = true;
}

void ACataclysmWarlordCharacter::ClearTheChargeLine()
{
	if (ACataclysmTelegraphMarker* Shown = LineMarker.Get())
	{
		Shown->Dismiss();
	}
	LineMarker = nullptr;
	if (ACataclysmArenaGate* Gate = LineGate.Get())
	{
		Gate->ShowItWillStop(false);
	}
	bLineShown = false;
}

void ACataclysmWarlordCharacter::StepTheCharge(float NowSeconds)
{
	// A WIND-UP THE BRAIN HAS DROPPED IS NO CHARGE: its line and its glow go, as a dropped swing leaves nothing.
	if (bLineShown && !bChargeRunning)
	{
		const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController());
		if (!Brain || Brain->WindingUpAbility != ShieldChargeAbility)
		{
			ClearTheChargeLine();
		}
	}
	if (bChargeRunning && !IsCharging())
	{
		EndTheCharge(NowSeconds);
	}
	if (bHeldAfterCharge && NowSeconds + UE_KINDA_SMALL_NUMBER >= ChargeHoldEndsAt)
	{
		bHeldAfterCharge = false;
		// "HE STOPS, TURNS IN 0.8 s": facing the player again as the turn ends.
		const AActor* Target = ChargeTarget.Get();
		if (LastEnd == EChargeEnd::Wall && IsValid(Target))
		{
			FVector Facing = Target->GetActorLocation() - GetActorLocation();
			Facing.Z = 0.0f;
			if (!Facing.IsNearlyZero())
			{
				SetActorRotation(Facing.Rotation());
			}
		}
	}
}

void ACataclysmWarlordCharacter::EndTheCharge(float NowSeconds)
{
	bChargeRunning = false;
	UseTheRunClip(false);
	// ONLY A CHARGE THAT REACHED THE END OF ITS LINE MET THE WALL. One stopped short met nothing. Judgement of L1b.
	if (!bLineMeetsWall || FVector::Dist2D(GetActorLocation(), LineEnd) > ChargeReachedTheWallCm)
	{
		LastEnd = EChargeEnd::Short;
		return;
	}
	ACataclysmArenaGate* Gate = LineGate.Get();
	if (Gate && Gate->TakeACrash())
	{
		// "HE IS STOPPED FOR ABOUT 2.5 s, LOSES ONE GUARD, AND THE GATE TAKES ONE CRASH."
		SetGuard(GuardStacks - GuardLostPerCrash);
		LastEnd = EChargeEnd::Crashed;
		ChargeHoldEndsAt = NowSeconds + CrashHoldSeconds;
		if (CrashAnimation)
		{
			PlayOneShotAtRate(CrashAnimation.Get(), 1.0f);
		}
	}
	else
	{
		// "AT PLAIN WALL, OR AT A GATE THAT HAS TAKEN TWO, HE STOPS, TURNS IN 0.8 s AND LOSES NOTHING."
		LastEnd = EChargeEnd::Wall;
		ChargeHoldEndsAt = NowSeconds + WallTurnSeconds;
		if (WallTurnAnimation)
		{
			PlayOneShotAtRate(WallTurnAnimation.Get(), 1.0f);
		}
	}
	bHeldAfterCharge = true;
}

void ACataclysmWarlordCharacter::UseTheRunClip(bool bRunning)
{
	// THE GATEKEEPER'S LOOP PLAYS ITS WALK SLOT WHILE HE MOVES, and a charge's velocity is its run's, so the run's clip
	// stands in that slot while he charges.
	// NOTHING TO SWAP WITHOUT THE PACK'S RUN, so a body with no art keeps whatever walk it has.
	if (!ChargeRunAnimation)
	{
		return;
	}
	if (bRunning)
	{
		if (JogAnimation != ChargeRunAnimation)
		{
			WalkAnimation = JogAnimation;
			JogAnimation = ChargeRunAnimation;
		}
	}
	else if (JogAnimation == ChargeRunAnimation)
	{
		JogAnimation = WalkAnimation;
	}
}

ECataclysmArenaQuarter ACataclysmWarlordCharacter::OppositeQuarter(ECataclysmArenaQuarter Quarter)
{
	switch (Quarter)
	{
	case ECataclysmArenaQuarter::EastNorth:
		return ECataclysmArenaQuarter::WestSouth;
	case ECataclysmArenaQuarter::WestSouth:
		return ECataclysmArenaQuarter::EastNorth;
	case ECataclysmArenaQuarter::EastSouth:
		return ECataclysmArenaQuarter::WestNorth;
	case ECataclysmArenaQuarter::WestNorth:
	default:
		return ECataclysmArenaQuarter::EastSouth;
	}
}

TArray<float> ACataclysmWarlordCharacter::VolleyReachByRay(const FCataclysmColosseumShape& Shape,
														   ECataclysmArenaQuarter First, ECataclysmArenaQuarter Second)
{
	TArray<float> Reach;
	Reach.SetNumZeroed(VolleyRays);
	for (int32 Ray = 0; Ray < VolleyRays; ++Ray)
	{
		// ON A PATH'S MIDDLE LINE: left at nought, so the marked area does not cross into a quarter it spares.
		if (Ray % (VolleyRays / 4) == 0)
		{
			continue;
		}
		const double Angle = 2.0 * UE_DOUBLE_PI * Ray / VolleyRays;
		const FVector Bearing(FMath::Cos(Angle), FMath::Sin(Angle), 0.0);
		const ECataclysmArenaQuarter In = Shape.QuarterOf(Shape.Centre + Bearing * 100.0);
		if (In == First || In == Second)
		{
			Reach[Ray] = static_cast<float>(Shape.InnerAlong(Bearing));
		}
	}
	return Reach;
}

void ACataclysmWarlordCharacter::BeginTheVolley(AActor* Target)
{
	ClearTheVolley();
	// THE COLOSSEUM'S QUARTERS. With no colosseum, the same oval's, round the floor under him, so the attack keeps its
	// shape: a judgement of slice L2, as the charge keeps its length with no wall.
	ACataclysmDungeonFloor* Room = ACataclysmDungeonFloor::FindColosseum(GetWorld());
	VolleyRoom = Room;
	VolleyShape = FCataclysmColosseumShape();
	if (Room)
	{
		VolleyShape = Room->ColosseumShape();
	}
	else
	{
		VolleyShape.Centre = ACataclysmEnemyController::FloorUnder(this, GetActorLocation());
	}

	// "THE SECTION OF THE STANDS OVER THE PLAYER'S QUARTER AND THE SECTION OPPOSITE IT", fixed as he points.
	const FVector At = IsValid(Target) ? Target->GetActorLocation() : GetActorLocation() + GetActorForwardVector() * 100.0f;
	VolleyFirst = VolleyShape.QuarterOf(At);
	VolleySecond = OppositeQuarter(VolleyFirst);
	FVector Facing = At - GetActorLocation();
	Facing.Z = 0.0f;
	if (!Facing.IsNearlyZero())
	{
		SetActorRotation(Facing.Rotation());
	}

	// "TWO SECTIONS STAND AND RAISE BOWS; THEIR TWO QUARTERS OF SAND ARE MARKED", for the warning and one thinking
	// interval more, as his other markers are.
	if (Room)
	{
		for (const ECataclysmArenaQuarter Quarter : {VolleyFirst, VolleySecond})
		{
			if (ACataclysmArenaStands* Section = Room->StandsOver(Quarter))
			{
				Section->StandUp();
			}
		}
	}
	VolleyArea = ACataclysmTelegraphMarker::ShowReach(this, VolleyShape.Centre,
													  VolleyReachByRay(VolleyShape, VolleyFirst, VolleySecond),
													  VolleyWindUpSeconds + ACataclysmEnemyController::ThinkIntervalSeconds);
	bVolleyShown = true;
	if (VolleyAnimation)
	{
		PlayOneShotAtRate(VolleyAnimation.Get(), 1.0f);
	}
}

void ACataclysmWarlordCharacter::FireTheVolley()
{
	UWorld* World = GetWorld();
	bVolleyShown = false;
	SitTheVolleysStandsDown();

	// HIS POINTING ENDS AS THEY FIRE: "its first 3.0 s" of a clip 3.8 s long.
	if (VolleyAnimation && LastPlayedAnimation == VolleyAnimation)
	{
		UCataclysmCreatureAnimInstance::StopOneShots(GetMesh());
		if (World)
		{
			OneShotEndsAtSeconds = static_cast<float>(World->GetTimeSeconds());
		}
	}
	if (!World)
	{
		return;
	}

	// "BOTH FIRE ON THE WHOLE OF THEIR QUARTERS": everyone he fights whose place is in either, by `QuarterOf`.
	const float Reach = static_cast<float>(FMath::Max(VolleyShape.HalfLengthCm, VolleyShape.HalfWidthCm))
		+ ACataclysmDungeonFloor::WallThicknessCm;
	TArray<AActor*> Caught;
	for (AActor* One : UCataclysmTargeting::FindEnemiesInSphere(World, this, VolleyShape.Centre, Reach))
	{
		if (!IsValid(One))
		{
			continue;
		}
		const ECataclysmArenaQuarter In = VolleyShape.QuarterOf(One->GetActorLocation());
		if (In == VolleyFirst || In == VolleySecond)
		{
			Caught.Add(One);
		}
	}
	StrikeThese(Caught, VolleyDamagePercent, VolleyTags);
	LastVolleyHit = Caught.Num();
	++VolleysLanded;

	// AND THE TWO QUARTERS SHOWN STRUCK, for a moment: the coordinating session's condition of 2026-12-12.
	ACataclysmTelegraphMarker* Area = VolleyArea.Get();
	if (!Area)
	{
		Area = ACataclysmTelegraphMarker::ShowReach(this, VolleyShape.Centre,
													VolleyReachByRay(VolleyShape, VolleyFirst, VolleySecond),
													VolleyLandedSeconds);
		VolleyArea = Area;
	}
	if (Area && !Area->ShowItLanded(VolleyLandedColourHex, VolleyLandedSeconds))
	{
		Area->Dismiss();
		VolleyArea = nullptr;
	}
}

void ACataclysmWarlordCharacter::ClearTheVolley()
{
	if (ACataclysmTelegraphMarker* Shown = VolleyArea.Get())
	{
		Shown->Dismiss();
	}
	VolleyArea = nullptr;
	SitTheVolleysStandsDown();
	bVolleyShown = false;
}

void ACataclysmWarlordCharacter::SitTheVolleysStandsDown()
{
	if (const ACataclysmDungeonFloor* Room = VolleyRoom.Get())
	{
		for (const ECataclysmArenaQuarter Quarter : {VolleyFirst, VolleySecond})
		{
			if (ACataclysmArenaStands* Section = Room->StandsOver(Quarter))
			{
				Section->SitDown();
			}
		}
	}
}

void ACataclysmWarlordCharacter::StepTheVolley()
{
	// A WIND-UP THE BRAIN HAS DROPPED IS NO VOLLEY: its marker goes and its stands sit, as a dropped charge leaves
	// nothing.
	if (!bVolleyShown)
	{
		return;
	}
	const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController());
	if (!Brain || Brain->WindingUpAbility != VolleyAbility)
	{
		ClearTheVolley();
	}
}

void ACataclysmWarlordCharacter::BeginTheStance()
{
	const UWorld* World = GetWorld();
	bDeflecting = true;
	StanceEndsAt = (World ? static_cast<float>(World->GetTimeSeconds()) : 0.0f) + DeflectStanceSeconds;
	SentBackThisStance = 0;
	if (DeflectAnimation)
	{
		PlayOneShotAtRate(DeflectAnimation.Get(), 1.0f);
	}
	if (ShieldStanceGlow)
	{
		ShieldStanceGlow->Activate(/*bReset=*/true);
	}
}

void ACataclysmWarlordCharacter::EndTheStance()
{
	bDeflecting = false;
	if (ShieldStanceGlow)
	{
		ShieldStanceGlow->Deactivate();
	}
}

bool ACataclysmWarlordCharacter::SendsBackAShot(const ACataclysmProjectile& Shot)
{
	if (!bDeflecting || SentBackThisStance >= MostShotsSentBackPerStance || UCataclysmSkillEffects::IsDead(this)
		|| Shot.SpeedCmPerSecond <= 0.0f)
	{
		return false;
	}
	// BACK ALONG THE LINE IT CAME, AT ITS OWN SPEED AND SIZE, OVER THE GROUND IT HAD FLOWN: it ends about where it was
	// fired from. Drawn with the same body, at 100% of a Warlord hit, as a ranged shot the player can step out of.
	const FVector From = Shot.GetActorLocation();
	FVector Back = -Shot.TravelDirection();
	Back.Z = 0.0f;
	if (Back.IsNearlyZero())
	{
		return false;
	}
	Back.Normalize();
	const float Flown = FMath::Max(FVector::Dist2D(Shot.StartedAt, From), 1.0f);
	UStaticMesh* Body = Shot.PlaceholderBody ? Shot.PlaceholderBody->GetStaticMesh() : nullptr;
	ACataclysmProjectile* Returned = ACataclysmProjectile::Fire(
		this, From, From + Back * Flown, Shot.RadiusCm, Shot.SpeedCmPerSecond, /*InPierce=*/0, /*bInReturns=*/false,
		SentBackDamagePercent, UCataclysmSkillShapes::TagsFromCell(SoulfallTags), /*bInBurns=*/false, Body);
	if (!Returned)
	{
		return false;
	}
	++SentBackThisStance;
	SentBack.Add(Returned);
	return true;
}

float ACataclysmWarlordCharacter::DamageTakenShareFromItsOwnMechanics() const
{
	return Super::DamageTakenShareFromItsOwnMechanics() * GuardDamageTakenShare(GuardStacks)
		* (bDeflecting ? DeflectDamageTakenShare : 1.0f);
}

void ACataclysmWarlordCharacter::SetGuard(int32 Stacks)
{
	GuardStacks = FMath::Clamp(Stacks, 0, MostGuard);
	ShowGuard();
}

void ACataclysmWarlordCharacter::ShowGuard()
{
	if (!GuardGlow)
	{
		return;
	}
	const bool bWanted = GuardStacks > 0 && !UCataclysmSkillEffects::IsDead(this);
	if (bWanted != GuardGlow->IsActive())
	{
		if (bWanted)
		{
			GuardGlow->Activate(/*bReset=*/true);
		}
		else
		{
			GuardGlow->Deactivate();
		}
	}
}

void ACataclysmWarlordCharacter::HealthChanged()
{
	Super::HealthChanged();
	// GUARD IS WHOLE AGAIN AT EACH PHASE IT REACHES: "3 at the start of each life".
	if (CurrentPhase() > GuardRefilledInPhase)
	{
		GuardRefilledInPhase = CurrentPhase();
		SetGuard(MostGuard);
	}
}

void ACataclysmWarlordCharacter::PlayPhaseChangeClip(float Seconds)
{
	// NO CLIP YET: Reforged, the proposal's change of life, is a later slice. He stands in his idle for the change.
}

void ACataclysmWarlordCharacter::HandleDeath()
{
	Super::HandleDeath();
	// ONLY IF HE DIED: Super refuses a creature that is nobody's target.
	if (UCataclysmSkillEffects::IsDead(this))
	{
		EndTheChain();
		EndTheStance();
		ClearTheChargeLine();
		ClearTheVolley();
		bHeldAfterCharge = false;
		ShowGuard();
	}
}

void ACataclysmWarlordCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	EndTheChain();
	ClearTheChargeLine();
	ClearTheVolley();
	Super::EndPlay(EndPlayReason);
}
