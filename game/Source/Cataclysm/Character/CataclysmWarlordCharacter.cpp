// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmWarlordCharacter.h"
#include "Cataclysm.h"
#include "AbilitySystem/CataclysmDeviceWire.h"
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
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmPsykerCharacter.h"
#include "Character/CataclysmSiegeStandardCharacter.h"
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
#include "EngineUtils.h"
#include "GameplayTagContainer.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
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
const TCHAR* ACataclysmWarlordCharacter::LeapClipName = TEXT("Ability_E");
const TCHAR* ACataclysmWarlordCharacter::StoneClipName = TEXT("Ability_Ultimate");
const TCHAR* ACataclysmWarlordCharacter::StoneColourHex = TEXT("8C8C8C");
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

	// THE STONE'S MATERIAL: the engine's basic one, which the arena's gates paint (ruling J7 of 2026-12-12).
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Basic(
		TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (Basic.Succeeded())
	{
		StoneBase = Basic.Object;
	}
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
		LeapAnimation = Load(LeapClipName);
		StoneAnimation = Load(StoneClipName);
		if (!LeapAnimation || !StoneAnimation)
		{
			UE_LOG(LogCataclysm, Warning, TEXT("Warlord Reforged animations missing: leap %s, stone %s."),
				   LeapAnimation ? TEXT("found") : TEXT("MISSING"), StoneAnimation ? TEXT("found") : TEXT("MISSING"));
		}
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
	StepTheReforging(Now);
	StepTheSalvos(Now);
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

	TArray<AActor*> Caught = CaughtIn(VolleyFirst, VolleySecond);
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

	// "EACH ONE STANDING ADDS ONE MORE SALVO", the first on the pair of quarters this Volley spared (row 6, slice L3).
	SalvosThisVolley = 0;
	if (StandardsStanding() > 0)
	{
		SalvoFirst = SparedBy(VolleyFirst);
		SalvoSecond = OppositeQuarter(SalvoFirst);
		MarkTheSalvo(static_cast<float>(World->GetTimeSeconds()));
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
	// AND ANY SALVO STILL TO COME of the Volley before (slice L3).
	ClearTheSalvo();
	SalvosThisVolley = 0;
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
	// REFORGED (row 8, slice L3). IT ENDS WHATEVER IS UNDER WAY, a wind-up the brain began included (ruling U11 of
	// 2026-12-12): unlike the Gatekeeper's change, which lets a begun attack land, his leaves the fight for the stone.
	EndEverythingUnderWay();
	if (ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController()))
	{
		Brain->CancelWindUp();
	}
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	++ReforgesBegun;

	// "HE LEAPS TO THE CENTRE STONE": the colosseum's centre, or with none the floor under him (ruling U9).
	ACataclysmDungeonFloor* Room = ACataclysmDungeonFloor::FindColosseum(World);
	ReforgeRoom = Room;
	ReforgeShape = FCataclysmColosseumShape();
	if (Room)
	{
		ReforgeShape = Room->ColosseumShape();
	}
	else
	{
		ReforgeShape.Centre = ACataclysmEnemyController::FloorUnder(this, GetActorLocation());
	}
	ReforgeAt = ReforgeShape.Centre;
	LeapFrom = GetActorLocation();
	LeapBeganAt = static_cast<float>(World->GetTimeSeconds());
	bLeaping = true;
	bStone = false;
	bCircleShown = false;
	FVector Facing = ReforgeAt - LeapFrom;
	Facing.Z = 0.0f;
	if (!Facing.IsNearlyZero())
	{
		SetActorRotation(Facing.Rotation());
	}
	if (LeapAnimation)
	{
		PlayOneShot(LeapAnimation.Get(), ReforgeLeapSeconds);
	}
	UE_LOG(LogCataclysm, Log, TEXT("%s is Reforged (%d): a leap of %.0f cm to the centre over %.3f s, then stone for %.1f s."),
		   *GetNameSafe(this), ReforgesBegun, FVector::Dist2D(LeapFrom, ReforgeAt), ReforgeLeapSeconds, ReforgeStoneSeconds);
}

bool ACataclysmWarlordCharacter::IsLeaping() const
{
	return bLeaping;
}

void ACataclysmWarlordCharacter::StepTheReforging(float NowSeconds)
{
	if (bLeaping)
	{
		// "THE LEAP": a straight line from where he stood to the centre, over the clip's 1.267 s (ruling J6).
		const float Share = FMath::Clamp((NowSeconds - LeapBeganAt) / ReforgeLeapSeconds, 0.0f, 1.0f);
		const float HalfHeight = GetCapsuleComponent() ? GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 0.0f;
		const FVector To(ReforgeAt.X, ReforgeAt.Y, ReforgeAt.Z + HalfHeight);
		SetActorLocation(FMath::Lerp(LeapFrom, To, Share), /*bSweep=*/false, nullptr, ETeleportType::TeleportPhysics);
		if (Share >= 1.0f)
		{
			TurnToStone(LeapBeganAt + ReforgeLeapSeconds);
		}
	}
	if (!bStone)
	{
		return;
	}
	const float EndsAt = StoneBeganAt + ReforgeStoneSeconds;
	// "THE CIRCLE MARKED FOR THE LAST 1.7 s".
	if (!bCircleShown && NowSeconds + UE_KINDA_SMALL_NUMBER >= EndsAt - ReforgeCircleMarkedSeconds)
	{
		bCircleShown = true;
		CircleMarker = ACataclysmTelegraphMarker::ShowCircle(this, ReforgeAt, ReforgeCircleRadiusCm, EndsAt - NowSeconds);
	}
	if (NowSeconds + UE_KINDA_SMALL_NUMBER >= EndsAt)
	{
		BreakOut();
	}
}

void ACataclysmWarlordCharacter::TurnToStone(float NowSeconds)
{
	bLeaping = false;
	bStone = true;
	StoneBeganAt = NowSeconds;
	bCircleShown = false;
	WearTheStone(true);
	if (StoneAnimation)
	{
		PlayOneShot(StoneAnimation.Get(), ReforgeStoneSeconds);
	}
	// "THE STANDARDS RISE" as the stone begins, the player's quarter read then (ruling U7).
	PlantTheStandards();
}

void ACataclysmWarlordCharacter::BreakOut()
{
	bStone = false;
	WearTheStone(false);
	if (ACataclysmTelegraphMarker* Shown = CircleMarker.Get())
	{
		Shown->Dismiss();
	}
	CircleMarker = nullptr;
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	// "HE BREAKS OUT: A CIRCLE 8 m IN RADIUS ROUND THE CENTRE, 450%", by the place each one he fights stands, along the
	// floor. A blow round his feet, so the Gatekeeper's cleave tags.
	TArray<AActor*> Caught;
	for (AActor* One : UCataclysmTargeting::FindEnemiesInSphere(World, this, ReforgeAt, ReforgeCircleRadiusCm * 2.0f))
	{
		if (IsValid(One) && FVector::Dist2D(One->GetActorLocation(), ReforgeAt) <= ReforgeCircleRadiusCm)
		{
			Caught.Add(One);
		}
	}
	StrikeThese(Caught, ReforgeCircleDamagePercent, CleaveTags);
	LastCircleHit = Caught.Num();
	UE_LOG(LogCataclysm, Log, TEXT("%s breaks out of the stone; the circle caught %d."), *GetNameSafe(this), LastCircleHit);
}

void ACataclysmWarlordCharacter::WearTheStone(bool bStoneNow)
{
	UMeshComponent* Parts[] = {GetMesh(), HelmMesh.Get(), PlaceholderBody.Get()};
	if (bStoneNow)
	{
		if (!OwnMaterials.IsEmpty() || !StoneBase)
		{
			return;
		}
		UMaterialInstanceDynamic* Grey = UMaterialInstanceDynamic::Create(StoneBase, this);
		if (!Grey)
		{
			return;
		}
		Grey->SetVectorParameterValue(TEXT("Color"), FLinearColor(FColor::FromHex(StoneColourHex)));
		for (UMeshComponent* Part : Parts)
		{
			for (int32 Slot = 0; Part && Slot < Part->GetNumMaterials(); ++Slot)
			{
				OwnMaterials.Add(Part->GetMaterial(Slot));
				Part->SetMaterial(Slot, Grey);
			}
		}
		return;
	}
	// HIS OWN AGAIN, slot for slot in the order they were taken off.
	int32 Taken = 0;
	for (UMeshComponent* Part : Parts)
	{
		for (int32 Slot = 0; Part && Slot < Part->GetNumMaterials() && Taken < OwnMaterials.Num(); ++Slot)
		{
			Part->SetMaterial(Slot, OwnMaterials[Taken++]);
		}
	}
	OwnMaterials.Reset();
}

float ACataclysmWarlordCharacter::StandardAngleDegrees(ECataclysmArenaQuarter PlayersQuarter, int32 Index, int32 Count)
{
	// EACH QUARTER'S FIRST EDGE, from plus X toward plus Y, by `FCataclysmColosseumShape::QuarterOf`: east-south from 0,
	// west-south from 90, west-north from 180, east-north from 270.
	float Starts = 0.0f;
	switch (PlayersQuarter)
	{
	case ECataclysmArenaQuarter::WestSouth:
		Starts = 90.0f;
		break;
	case ECataclysmArenaQuarter::WestNorth:
		Starts = 180.0f;
		break;
	case ECataclysmArenaQuarter::EastNorth:
		Starts = 270.0f;
		break;
	default:
		break;
	}
	const int32 Of = FMath::Max(1, Count);
	return FMath::Fmod(Starts + 90.0f + (static_cast<float>(Index) + 0.5f) * 270.0f / static_cast<float>(Of), 360.0f);
}

AActor* ACataclysmWarlordCharacter::TheOneHeFights() const
{
	if (const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController()))
	{
		if (IsValid(Brain->CurrentTarget))
		{
			return Brain->CurrentTarget;
		}
	}
	if (const UWorld* World = GetWorld())
	{
		for (TActorIterator<ACataclysmPlayerCharacter> It(World); It; ++It)
		{
			if (IsValid(*It) && !UCataclysmSkillEffects::IsDead(*It))
			{
				return *It;
			}
		}
	}
	return nullptr;
}

void ACataclysmWarlordCharacter::PlantTheStandards()
{
	// "ONE IN EACH QUARTER BUT THE PLAYER'S", every one of them spread over those three quarters (ruling U2).
	const AActor* Player = TheOneHeFights();
	const ECataclysmArenaQuarter PlayersQuarter = ReforgeShape.QuarterOf(
		Player ? Player->GetActorLocation() : GetActorLocation() + GetActorForwardVector() * 100.0f);
	const int32 Count = StandardsToPlant();
	int32 Planted = 0;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const float Angle = FMath::DegreesToRadians(StandardAngleDegrees(PlayersQuarter, Index, Count));
		const FVector Wanted = ReforgeAt + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f) * StandardRadiusCm;
		if (ACataclysmEnemyCharacter* Standard = ACataclysmFloorSourceCharacter::RaiseFor(
				this, ACataclysmSiegeStandardCharacter::StaticClass(), Wanted, StandardHealthFraction))
		{
			PlantedStandards.Add(Standard);
			++Planted;
		}
	}
	UE_LOG(LogCataclysm, Log, TEXT("%s plants %d Siege Standard%s of %d asked (3 and %d from Horde); %d stand now."),
		   *GetNameSafe(this), Planted, Planted == 1 ? TEXT("") : TEXT("s"), Count, Count - StandardsPlanted,
		   StandardsStanding());
}

int32 ACataclysmWarlordCharacter::StandardsStanding()
{
	PlantedStandards.RemoveAll([](const TWeakObjectPtr<ACataclysmEnemyCharacter>& Standard)
							   { return !Standard.IsValid() || UCataclysmSkillEffects::IsDead(Standard.Get()); });
	return PlantedStandards.Num();
}

int32 ACataclysmWarlordCharacter::SalvoLinesShown() const
{
	int32 Shown = 0;
	for (const TWeakObjectPtr<ACataclysmDeviceWire>& Line : SalvoLines)
	{
		Shown += Line.IsValid() && !Line->IsActorBeingDestroyed() ? 1 : 0;
	}
	return Shown;
}

void ACataclysmWarlordCharacter::MarkTheSalvo(float NowSeconds)
{
	ClearTheSalvo();
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	bSalvoMarked = true;
	SalvoDueAt = NowSeconds + SalvoSpacingSeconds;

	// "ON THE PAIR OF QUARTERS THE LAST SALVO SPARED, MARKED FOR THOSE 2.0 s", as the Volley marks its own (ruling U4):
	// their sections stand, and the reach marker covers both.
	const ACataclysmDungeonFloor* Room = VolleyRoom.Get();
	TArray<FVector> SectionMiddles;
	for (const ECataclysmArenaQuarter Quarter : {SalvoFirst, SalvoSecond})
	{
		ACataclysmArenaStands* Section = Room ? Room->StandsOver(Quarter) : nullptr;
		if (Section)
		{
			Section->StandUp();
			SectionMiddles.Add(Section->GetActorLocation());
		}
		else
		{
			// WITH NO STANDS, the line runs to the quarter's far wall on its middle line: the middle one of three standards
			// planted with the player across the centre from it is on that line.
			const float Angle = FMath::DegreesToRadians(StandardAngleDegrees(OppositeQuarter(Quarter), 1, 3));
			SectionMiddles.Add(VolleyShape.Centre
				+ FVector(FMath::Cos(Angle) * VolleyShape.HalfLengthCm, FMath::Sin(Angle) * VolleyShape.HalfWidthCm, 0.0f));
		}
	}
	SalvoArea = ACataclysmTelegraphMarker::ShowReach(this, VolleyShape.Centre,
													 VolleyReachByRay(VolleyShape, SalvoFirst, SalvoSecond),
													 SalvoSpacingSeconds);

	// "A LINE IS DRAWN FROM IT TO THE TWO SECTIONS THAT WILL FIRE", the Psyker's tether (ruling U5).
	StandardsStanding();
	for (const TWeakObjectPtr<ACataclysmEnemyCharacter>& Standard : PlantedStandards)
	{
		for (const FVector& To : SectionMiddles)
		{
			SalvoLines.Add(ACataclysmDeviceWire::Stretch(World, this, Standard->GetActorLocation(), To));
			SalvoLineStandards.Add(Standard);
		}
	}
}

void ACataclysmWarlordCharacter::StepTheSalvos(float NowSeconds)
{
	if (!bSalvoMarked)
	{
		return;
	}
	// A BROKEN STANDARD'S LINES GO AS IT FALLS.
	for (int32 Index = 0; Index < SalvoLines.Num(); ++Index)
	{
		const ACataclysmEnemyCharacter* Standard = SalvoLineStandards.IsValidIndex(Index) ? SalvoLineStandards[Index].Get() : nullptr;
		ACataclysmDeviceWire* Line = SalvoLines[Index].Get();
		if (Line && (!Standard || UCataclysmSkillEffects::IsDead(Standard)) && !Line->IsActorBeingDestroyed())
		{
			Line->Destroy();
		}
	}
	if (NowSeconds + UE_KINDA_SMALL_NUMBER >= SalvoDueAt)
	{
		FireTheSalvo(NowSeconds);
	}
}

void ACataclysmWarlordCharacter::FireTheSalvo(float NowSeconds)
{
	// "EACH ONE STANDING ADDS ONE MORE SALVO", COUNTED AS EACH COMES DUE (ruling U3): a standard broken in time has taken
	// its salvo with it.
	if (SalvosThisVolley + 1 > StandardsStanding())
	{
		ClearTheSalvo();
		return;
	}
	ACataclysmTelegraphMarker* Area = SalvoArea.Get();
	SalvoArea = nullptr;
	ClearTheSalvo();

	TArray<AActor*> Caught = CaughtIn(SalvoFirst, SalvoSecond);
	StrikeThese(Caught, SalvoDamagePercent, VolleyTags);
	++SalvosThisVolley;
	++SalvosLanded;
	LastSalvoHit = Caught.Num();
	if (Area && !Area->ShowItLanded(VolleyLandedColourHex, VolleyLandedSeconds))
	{
		Area->Dismiss();
	}

	// THE NEXT, ON THE PAIR THIS ONE SPARED, while a standard stands for it.
	if (SalvosThisVolley < StandardsStanding())
	{
		SalvoFirst = SparedBy(SalvoFirst);
		SalvoSecond = OppositeQuarter(SalvoFirst);
		MarkTheSalvo(NowSeconds);
	}
}

void ACataclysmWarlordCharacter::ClearTheSalvo()
{
	if (ACataclysmTelegraphMarker* Shown = SalvoArea.Get())
	{
		Shown->Dismiss();
	}
	SalvoArea = nullptr;
	for (const TWeakObjectPtr<ACataclysmDeviceWire>& Line : SalvoLines)
	{
		if (Line.IsValid() && !Line->IsActorBeingDestroyed())
		{
			Line->Destroy();
		}
	}
	SalvoLines.Reset();
	SalvoLineStandards.Reset();
	if (bSalvoMarked)
	{
		if (const ACataclysmDungeonFloor* Room = VolleyRoom.Get())
		{
			for (const ECataclysmArenaQuarter Quarter : {SalvoFirst, SalvoSecond})
			{
				if (ACataclysmArenaStands* Section = Room->StandsOver(Quarter))
				{
					Section->SitDown();
				}
			}
		}
	}
	bSalvoMarked = false;
}

ECataclysmArenaQuarter ACataclysmWarlordCharacter::SparedBy(ECataclysmArenaQuarter Quarter)
{
	// THE OTHER DIAGONAL: a pair is a quarter and the one opposite, east-north with west-south or east-south with
	// west-north.
	return Quarter == ECataclysmArenaQuarter::EastNorth || Quarter == ECataclysmArenaQuarter::WestSouth
		? ECataclysmArenaQuarter::EastSouth
		: ECataclysmArenaQuarter::EastNorth;
}

TArray<AActor*> ACataclysmWarlordCharacter::CaughtIn(ECataclysmArenaQuarter First, ECataclysmArenaQuarter Second) const
{
	// "BOTH FIRE ON THE WHOLE OF THEIR QUARTERS": everyone he fights whose place is in either, by `QuarterOf`.
	TArray<AActor*> Caught;
	UWorld* World = GetWorld();
	if (!World)
	{
		return Caught;
	}
	const float Reach = static_cast<float>(FMath::Max(VolleyShape.HalfLengthCm, VolleyShape.HalfWidthCm))
		+ ACataclysmDungeonFloor::WallThicknessCm;
	for (AActor* One : UCataclysmTargeting::FindEnemiesInSphere(World, this, VolleyShape.Centre, Reach))
	{
		if (!IsValid(One))
		{
			continue;
		}
		const ECataclysmArenaQuarter In = VolleyShape.QuarterOf(One->GetActorLocation());
		if (In == First || In == Second)
		{
			Caught.Add(One);
		}
	}
	return Caught;
}

void ACataclysmWarlordCharacter::EndEverythingUnderWay()
{
	EndTheChain();
	EndTheStance();
	ClearTheChargeLine();
	if (IsCharging())
	{
		CancelCharge();
	}
	if (bChargeRunning)
	{
		bChargeRunning = false;
		UseTheRunClip(false);
	}
	bHeldAfterCharge = false;
	// THE VOLLEY, AND ITS PENDING SALVOS WITH IT (`ClearTheVolley`).
	ClearTheVolley();
}

void ACataclysmWarlordCharacter::HandleDeath()
{
	Super::HandleDeath();
	// ONLY IF HE DIED: Super refuses a creature that is nobody's target.
	if (UCataclysmSkillEffects::IsDead(this))
	{
		EndEverythingUnderWay();
		bLeaping = false;
		bStone = false;
		WearTheStone(false);
		if (ACataclysmTelegraphMarker* Shown = CircleMarker.Get())
		{
			Shown->Dismiss();
		}
		CircleMarker = nullptr;
		ShowGuard();
	}
}

void ACataclysmWarlordCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	EndTheChain();
	ClearTheChargeLine();
	ClearTheVolley();
	WearTheStone(false);
	Super::EndPlay(EndPlayReason);
}
