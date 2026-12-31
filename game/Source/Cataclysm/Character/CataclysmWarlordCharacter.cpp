// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmWarlordCharacter.h"
#include "Cataclysm.h"
#include "AbilitySystem/CataclysmDeviceWire.h"
#include "AbilitySystem/CataclysmMovement.h"
#include "AbilitySystem/CataclysmParticleEffect.h"
#include "AbilitySystem/CataclysmFallingArrow.h"
#include "AbilitySystem/CataclysmGroundLook.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "AnimationRuntime.h"
#include "Animation/AnimSequence.h"
#include "Character/CataclysmArtLookup.h"
#include "Character/CataclysmCreatureAnimInstance.h"
#include "Character/CataclysmBodySlide.h"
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
const TCHAR* ACataclysmWarlordCharacter::StruckGroundSkillRow = TEXT("War_Warhammer_Special");
const TCHAR* ACataclysmWarlordCharacter::StoneMaterialPath = TEXT("/Game/Effects/M_WarlordGranite.M_WarlordGranite");
const TCHAR* ACataclysmWarlordCharacter::StoneBreaksParameter = TEXT("Breaks");
const TCHAR* ACataclysmWarlordCharacter::DeflectEffectPath = TEXT(
	"/Game/ParagonGreystone/FX/Particles/Greystone/Abilities/Deflect/FX/P_Greystone_Deflect_Looping.P_Greystone_Deflect_Looping");
// THE PROPOSAL'S ROW 7: "Ability_Q 0.933, repeated; the effects P_Greystone_SwordSpinning_*" (ruling M7).
const TCHAR* ACataclysmWarlordCharacter::MakeWayClipName = TEXT("Ability_Q");
const TCHAR* ACataclysmWarlordCharacter::MakeWaySpinEffectPath = TEXT(
	"/Game/ParagonGreystone/FX/Particles/Greystone/Abilities/ClearAPath/FX/P_Greystone_SwordSpinning_01.P_Greystone_SwordSpinning_01");
const TCHAR* ACataclysmWarlordCharacter::MakeWayStartEffectPath = TEXT(
	"/Game/ParagonGreystone/FX/Particles/Greystone/Abilities/ClearAPath/FX/P_Greystone_SwordSpinning_Start.P_Greystone_SwordSpinning_Start");
const TCHAR* ACataclysmWarlordCharacter::MakeWayEndEffectPath = TEXT(
	"/Game/ParagonGreystone/FX/Particles/Greystone/Abilities/ClearAPath/FX/P_Greystone_SwordSpinning_End.P_Greystone_SwordSpinning_End");
// THE PROPOSAL'S ROW 9: "Ultimate_Entry 0.967 and Ultimate_Part1 1.667 ... Ultimate_Part2 2.267 for his blow" (ruling K3).
const TCHAR* ACataclysmWarlordCharacter::KingsfallEntryClipName = TEXT("Ultimate_Entry");
const TCHAR* ACataclysmWarlordCharacter::KingsfallRaiseClipName = TEXT("Ultimate_Part1");
const TCHAR* ACataclysmWarlordCharacter::KingsfallBlowClipName = TEXT("Ultimate_Part2");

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

// FOUR GUARD LET THROUGH 20% OF A BLOW, level 3's "80% less with four" (slice L4, ruling A2).
static_assert(ACataclysmWarlordCharacter::GuardDamageTakenShare(ACataclysmWarlordCharacter::MostGuardAtLevelThree) > 0.2f - 1.0e-5f
	&& ACataclysmWarlordCharacter::GuardDamageTakenShare(ACataclysmWarlordCharacter::MostGuardAtLevelThree) < 0.2f + 1.0e-5f,
	"Four Guard must let through 20% of a blow, the proposal's 80% less with four.");

// KINGSFALL'S SAFE PLACE IS THE STONE THE COLOSSEUM DRAWS, so the two cannot come apart.
static_assert(ACataclysmWarlordCharacter::KingsfallStoneRadiusCm == ACataclysmDungeonFloor::ColosseumCentreStoneRadiusCm,
	"Kingsfall's unmarked stone must be the colosseum's centre stone.");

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

	// THE STONE'S MATERIAL: dark granite, a project one marked for skeletal meshes. Not the engine's basic one of ruling
	// J7, which a packaged game draws as its default material on his body (the owner's play of 2026-12-12).
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Stone(StoneMaterialPath);
	if (Stone.Succeeded())
	{
		StoneBase = Stone.Object;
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
	if (bIncludeAnimation)
	{
		// THE STONES AND THE DUST HIS BLOWS THROW UP, so that the first Volley does not wait for them.
		FCataclysmReadyAssets::LoadAhead(ACataclysmGroundLook::FilesOf(StruckGroundSkillRow), /*bWait=*/false);
	}
	USkeletalMeshComponent* MeshComponent = GetMesh();
	if (!MeshComponent)
	{
		return false;
	}
	USkeletalMesh* Body = Cast<USkeletalMesh>(CataclysmArtLookup::TryLoad(WarlordMeshPath));
	if (!Body)
	{
		UE_CLOG(CataclysmArtLookup::FirstTimeMissing(WarlordMeshPath), LogCataclysm, Warning,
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
	// MAKE WAY'S THREE EFFECTS ON HIM, AT HIS MIDDLE, off until the spin begins and ends (ruling M7).
	const FVector Middle(0.0f, 0.0f, WarlordCapsuleHalfHeight);
	if (!SpinGlow)
	{
		SpinGlow = FCataclysmParticleEffect::Attach(MeshComponent, MakeWaySpinEffectPath, Middle, 1.0f, false);
	}
	if (!SpinStartGlow)
	{
		SpinStartGlow = FCataclysmParticleEffect::Attach(MeshComponent, MakeWayStartEffectPath, Middle, 1.0f, false);
	}
	if (!SpinEndGlow)
	{
		SpinEndGlow = FCataclysmParticleEffect::Attach(MeshComponent, MakeWayEndEffectPath, Middle, 1.0f, false);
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
		MakeWayAnimation = Load(MakeWayClipName);
		KingsfallEntryAnimation = Load(KingsfallEntryClipName);
		KingsfallRaiseAnimation = Load(KingsfallRaiseClipName);
		KingsfallBlowAnimation = Load(KingsfallBlowClipName);
		if (!MakeWayAnimation || !KingsfallEntryAnimation || !KingsfallRaiseAnimation || !KingsfallBlowAnimation)
		{
			UE_LOG(LogCataclysm, Warning, TEXT("Warlord L4 animations missing: Make Way %s, Kingsfall %s, %s, %s."),
				   MakeWayAnimation ? TEXT("found") : TEXT("MISSING"), KingsfallEntryAnimation ? TEXT("found") : TEXT("MISSING"),
				   KingsfallRaiseAnimation ? TEXT("found") : TEXT("MISSING"),
				   KingsfallBlowAnimation ? TEXT("found") : TEXT("MISSING"));
		}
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
	Chain.DamagePercent = SwordChainDamagePercent;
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
	Charge.DamagePercent = ShieldChargeDamagePercent;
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
	Volley.DamagePercent = VolleyDamagePercent;
	Volley.Shape = ECataclysmSkillShape::Strike;
	Volley.bArcsOntoItsTarget = false;
	Volley.bDrawsNoMarker = true;
	Volley.MarkerRadiusCm = 0.0f;

	// MAKE WAY (row 7, slice L4): within 8 m every 15 s, from his second life. He draws its ring himself as the wind-up
	// begins, so the brain draws none; the spin is his own channel once the wind-up lands.
	FCataclysmEnemyAbility MakeWay;
	MakeWay.Name = TEXT("Make Way");
	MakeWay.Phase = MakeWayPhase;
	MakeWay.MinRangeCm = 0.0f;
	MakeWay.MaxRangeCm = MakeWayMaxRangeCm;
	MakeWay.CooldownSeconds = MakeWayCooldownSeconds;
	MakeWay.WindUpSeconds = MakeWayWindUpSeconds;
	MakeWay.DamagePercent = MakeWayDamagePercent;
	MakeWay.Shape = ECataclysmSkillShape::Strike;
	MakeWay.bArcsOntoItsTarget = false;
	MakeWay.bDrawsNoMarker = true;
	MakeWay.MarkerRadiusCm = 0.0f;

	// KINGSFALL (row 9, slice L4): any range, its wind-up the leap to the stone and the 3.6 s on it; he marks the sand
	// himself. Its own clock and not a cooldown, as the Death boss's Reaping: only `IsKingsfallDue` lets it be chosen.
	FCataclysmEnemyAbility Kingsfall;
	Kingsfall.Name = TEXT("Kingsfall");
	Kingsfall.Phase = 1;
	Kingsfall.MinRangeCm = 0.0f;
	Kingsfall.MaxRangeCm = 10000.0f;
	Kingsfall.CooldownSeconds = 0.0f;
	Kingsfall.WindUpSeconds = ReforgeLeapSeconds + KingsfallWarningSeconds;
	Kingsfall.DamagePercent = KingsfallDamagePercent;
	Kingsfall.Shape = ECataclysmSkillShape::Strike;
	Kingsfall.bArcsOntoItsTarget = false;
	Kingsfall.bDrawsNoMarker = true;
	Kingsfall.MarkerRadiusCm = 0.0f;

	TArray<FCataclysmEnemyAbility> Abilities;
	Abilities.SetNum(AbilityCount);
	Abilities[DeflectAbility] = Deflect;
	Abilities[SwordChainAbility] = Chain;
	Abilities[ShieldChargeAbility] = Charge;
	Abilities[VolleyAbility] = Volley;
	Abilities[MakeWayAbility] = MakeWay;
	Abilities[KingsfallAbility] = Kingsfall;

	// ONCE KINGSFALL'S TIME HAS COME NOTHING ELSE IS STARTED, so the brain picks it as soon as what is under way ends
	// (ruling K1, and the coordinating session's "he starts nothing new"); AND IT IS CHOSEN ONLY WHEN IT CAN BEGIN, with
	// nothing of his under way (ruling K7). The order alone would give neither: the chain is always ready.
	const UWorld* World = GetWorld();
	const float Now = World ? static_cast<float>(World->GetTimeSeconds()) : 0.0f;
	const bool bTimeCome = World && IsKingsfallTimeCome(Now);
	const bool bDue = World && IsKingsfallDue(Now);
	for (int32 Index = 0; Index < Abilities.Num(); ++Index)
	{
		const bool bHeld = Index == KingsfallAbility ? !bDue : bTimeCome;
		if (bHeld)
		{
			Abilities[Index].Phase = PhaseNeverReached;
		}
	}
	return Abilities;
}

int32 ACataclysmWarlordCharacter::AbilityChosenFirst() const
{
	const UWorld* World = GetWorld();
	return World && IsKingsfallTimeCome(static_cast<float>(World->GetTimeSeconds())) ? KingsfallAbility
																					  : ShieldChargeAbility;
}

float ACataclysmWarlordCharacter::SalvoSpacingNow() const
{
	return ContributedAbilityLevel >= QuickerSalvosAtLevel ? SalvoSpacingSecondsAtLevelOne : SalvoSpacingSeconds;
}

int32 ACataclysmWarlordCharacter::MostGuardNow() const
{
	return ContributedAbilityLevel >= FourGuardAtLevel ? MostGuardAtLevelThree : MostGuard;
}

float ACataclysmWarlordCharacter::MakeWaySpinSecondsNow() const
{
	return ContributedAbilityLevel >= LongerMakeWayAtLevel ? MakeWaySpinSecondsAtLevelFour : MakeWaySpinSeconds;
}

void ACataclysmWarlordCharacter::ReadTheAbilityLevel()
{
	// A RISE GIVES THE DIFFERENCE ONCE: his contributions are given after he is made, with three already held.
	const int32 Cap = MostGuardNow();
	if (Cap != GuardCapRead)
	{
		GuardStacks = FMath::Clamp(GuardStacks + FMath::Max(0, Cap - GuardCapRead), 0, Cap);
		GuardCapRead = Cap;
		ShowGuard();
	}
}

float ACataclysmWarlordCharacter::DesignedSecondsBetweenAttacks() const
{
	// COUNTED FROM THE CHAIN'S LAST SWING: the brain counts from the landing it made, the first swing's, so the two the
	// Warlord strikes itself are added after a chain.
	// AND FROM THE END OF MAKE WAY'S SPIN AND OF KINGSFALL'S BLOW, which the brain's landing begins (slice L4).
	if (LastAttackUsed == MakeWayAbility)
	{
		return WarlordAttackIntervalSeconds + MakeWaySpinSecondsNow();
	}
	if (LastAttackUsed == KingsfallAbility)
	{
		return WarlordAttackIntervalSeconds + KingsfallBlowSeconds;
	}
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
	if (Index == MakeWayAbility)
	{
		// "A RING ON THE SAND AT 4 m THAT FOLLOWS HIM, DRAWN 0.6 s BEFORE THE FIRST TICK", and his spin's clip begins.
		// HE STANDS for it (ruling M2): his spin's clip begins with the spin.
		EndTheMakeWay();
		ShowTheMakeWayRing();
		SpinTarget = Target;
		return;
	}
	if (Index == KingsfallAbility)
	{
		BeginTheKingsfall();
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
		SetOffAlongTheLine(/*bSecondLine=*/false);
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
	if (Index == MakeWayAbility)
	{
		BeginTheSpin(Target);
		return;
	}
	if (Index == KingsfallAbility)
	{
		const UWorld* World = GetWorld();
		const float Now = World ? static_cast<float>(World->GetTimeSeconds()) : 0.0f;
		// A KINGSFALL NOBODY WOUND UP (a test, or a brain that skipped the wind-up) is on the stone at once.
		if (KingsfallStage == EKingsfallStage::None)
		{
			BeginTheKingsfall();
		}
		if (KingsfallStage == EKingsfallStage::Leap)
		{
			// THE REST OF THE WAY IN ONE FRAME is a jump from place to place, and drawn as one.
			PlaceOnTheLeap(KingsfallLeapFrom, KingsfallShape.Centre, 1.0f, ETeleportType::TeleportPhysics);
			LandForTheKingsfall(Now);
		}
		if (KingsfallStage == EKingsfallStage::Warning)
		{
			FireTheKingsfall(Now);
		}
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
	// WHAT IS LEFT OF THE LAST SWING'S CLIP ENDS ONCE HE WALKS, about 1.6 s of it.
	bWindUpsClipPlays = true;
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
	ReadTheAbilityLevel();
	StepTheMakeWay(Now);
	StepTheKingsfall(Now);
	// HIS THIRD LIFE REACHED WITH NO BREAK-OUT SEEN (a fight loaded there): the first Kingsfall 25 s from now.
	if (NextKingsfallAt < 0.0f && CurrentPhase() >= KingsfallPhase && !IsChangingPhase() && !bLeaping && !bStone)
	{
		NextKingsfallAt = Now + KingsfallIntervalSeconds;
	}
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
	StrikeThese(Caught, SwordChainDamagePercent, CleaveTags, TEXT("a Sword Chain swing"));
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
	// A WIND-UP THE BRAIN HAS DROPPED IS NO CHARGE: its line and its glow go, as a dropped swing leaves nothing. LEVEL
	// 2'S SECOND LINE IS NO WIND-UP OF THE BRAIN'S, so this rule leaves it alone (slice L5).
	if (bLineShown && !bChargeRunning && !bSecondLinePending)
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
	// LEVEL 2'S SECOND LINE SETS OFF the first line's 1.1 s after it was marked (slice L5, ruling F4).
	if (bSecondLinePending && !bHeldAfterCharge && NowSeconds + UE_KINDA_SMALL_NUMBER >= SecondLineSetsOffAt)
	{
		SetOffAlongTheLine(/*bSecondLine=*/true);
	}
}

void ACataclysmWarlordCharacter::SetOffAlongTheLine(bool bSecondLine)
{
	ClearTheChargeLine();
	FVector Along = LineEnd - GetActorLocation();
	Along.Z = 0.0f;
	if (!Along.IsNearlyZero())
	{
		SetActorRotation(Along.Rotation());
	}
	LastEnd = EChargeEnd::None;
	bHeldAfterCharge = false;
	bSecondLinePending = false;
	bOnSecondLine = bSecondLine;
	bChargeRunning = true;
	UseTheRunClip(true);
	if (const UWorld* World = GetWorld())
	{
		UE_LOG(LogCataclysm, Log, TEXT("BOSS BLOW: %s sets off on %s Shield Charge line at %.2f s: %.0f cm to run."),
			   *GetName(), bSecondLine ? TEXT("a second") : TEXT("a"), World->GetTimeSeconds(),
			   FVector::Dist2D(GetActorLocation(), LineEnd));
	}
	BeginCharge(LineEnd, ShieldChargeSpeedCmPerSecond, ShieldChargeHalfWidthCm, ShieldChargeDamagePercent);
}

void ACataclysmWarlordCharacter::EndTheCharge(float NowSeconds)
{
	bChargeRunning = false;
	UseTheRunClip(false);
	// ONLY A CHARGE THAT REACHED THE END OF ITS LINE MET THE WALL. One stopped short met nothing. Judgement of L1b.
	if (!bLineMeetsWall || FVector::Dist2D(GetActorLocation(), LineEnd) > ChargeReachedTheWallCm)
	{
		LastEnd = EChargeEnd::Short;
		bOnSecondLine = false;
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
		// LEVEL 2: "TURNS AT THE WALL AND RUNS A SECOND LINE, MARKED AS THE FIRST ENDS", through where the player stands
		// now, at the one the first was aimed at; one only, and none if that one is gone (slice L5, rulings F1-F8).
		AActor* Target = ChargeTarget.Get();
		if (!bOnSecondLine && ContributedAbilityLevel >= SecondLineAtLevel && IsValid(Target)
			&& !UCataclysmSkillEffects::IsDead(Target))
		{
			ShowTheChargeLine(Target);
			bSecondLinePending = true;
			SecondLineSetsOffAt = NowSeconds + ShieldChargeWindUpSeconds;
		}
	}
	bOnSecondLine = false;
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
	// ITS ARROWS ARE LET GO RATHER THAN TAKEN AWAY: they land with it.
	VolleyArrows.Reset();
	bVolleyArrowsDropped = false;
	SitTheVolleysStandsDown();

	// HIS POINTING ENDS AS THEY FIRE: "its first 3.0 s" of a clip 3.8 s long.
	if (VolleyAnimation && LastPlayedAnimation == VolleyAnimation)
	{
		UCataclysmCreatureAnimInstance::StopOneShots(GetMesh());
		// NOUGHT AND NOT NOW: a time rounded to a float can be a little later than now, and the clip then counted as playing.
		OneShotEndsAtSeconds = 0.0f;
	}
	if (!World)
	{
		return;
	}

	TArray<AActor*> Caught = CaughtIn(VolleyFirst, VolleySecond);
	StrikeThese(Caught, VolleyDamagePercent, VolleyTags, TEXT("the Volley"));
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
	ThrowUpTheStruckGround(VolleyShape.Centre, VolleyReachByRay(VolleyShape, VolleyFirst, VolleySecond), 0.0f);

	// "EACH ONE STANDING ADDS ONE MORE SALVO" (row 6, slice L3), on the player's quarter: `MarkTheSalvo` aims it.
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
	FCataclysmFallingArrow::TakeAway(VolleyArrows);
	bVolleyArrowsDropped = false;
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
		return;
	}
	// ITS ARROWS, SEEN FALLING onto its two quarters from `SecondsToFall` before it fires (falling projectiles, part 2):
	// read against the brain's own landing time, which is when `FireTheVolley` comes.
	const UWorld* World = GetWorld();
	const float Now = World ? static_cast<float>(World->GetTimeSeconds()) : 0.0f;
	if (World && !bVolleyArrowsDropped
		&& Now + UE_KINDA_SMALL_NUMBER >= Brain->WindUpLandsAt - ACataclysmProjectile::SecondsToFall)
	{
		bVolleyArrowsDropped = true;
		DropArrowsOver(VolleyShape, {VolleyFirst, VolleySecond}, FCataclysmFallingArrow::WarlordVolleyArrowsPerQuarter,
					   /*KeepOffCentreCm=*/0.0f, VolleyRoom.Get(), Brain->WindUpLandsAt - Now, VolleyArrows);
	}
}

TArray<FVector> ACataclysmWarlordCharacter::ArrowPointsIn(const FCataclysmColosseumShape& Shape,
														  ECataclysmArenaQuarter Quarter, int32 Count,
														  float KeepOffCentreCm)
{
	// EIGHT CANDIDATES FOR EVERY ONE WANTED over the whole oval, about two for every one in a quarter, the rest dropped:
	// the spread of a circle (`FCataclysmFallingArrow::SpreadPoint`, seeded, so the same every time) stretched to the
	// oval. KEPT A DRAWN ARROW'S WIDTH OFF THE TWO LINES BETWEEN THE QUARTERS: the spread's first point lies on one, where
	// an arrow would land on the path between two quarters and could be read as in either.
	constexpr double InsideTheWall = 0.9;
	const double OffTheLines = FCataclysmFallingArrow::VolleyArrowDrawnRadiusCm;
	const int32 Candidates = 8 * FMath::Max(0, Count);
	FRandomStream Stream(FCataclysmFallingArrow::SpreadSeed);
	TArray<FVector> Points;
	for (int32 Index = 0; Index < Candidates && Points.Num() < Count; ++Index)
	{
		const FVector2D Unit = FCataclysmFallingArrow::SpreadPoint(Index, Candidates, Stream);
		const FVector Along(Unit.X, Unit.Y, 0.0);
		const double Out = InsideTheWall * Shape.InnerAlong(Along) * Unit.Size();
		const FVector Point = Shape.Centre + Along.GetSafeNormal() * Out;
		if (Out > KeepOffCentreCm && FMath::Abs(Point.X - Shape.Centre.X) >= OffTheLines
			&& FMath::Abs(Point.Y - Shape.Centre.Y) >= OffTheLines && Shape.QuarterOf(Point) == Quarter)
		{
			Points.Add(Point);
		}
	}
	return Points;
}

void ACataclysmWarlordCharacter::DropArrowsOver(const FCataclysmColosseumShape& Shape,
												std::initializer_list<ECataclysmArenaQuarter> Quarters, int32 PerQuarter,
												float KeepOffCentreCm, const ACataclysmDungeonFloor* Room, float Seconds,
												TArray<TWeakObjectPtr<ACataclysmProjectile>>& Out)
{
	if (Seconds <= 0.0f)
	{
		return;
	}
	for (const ECataclysmArenaQuarter Quarter : Quarters)
	{
		const ACataclysmArenaStands* Stands = Room ? Room->StandsOver(Quarter) : nullptr;
		FCataclysmFallingArrow::Rain(this, ArrowPointsIn(Shape, Quarter, PerQuarter, KeepOffCentreCm),
									 Stands ? Stands->GetActorLocation() : GetActorLocation(), Seconds, Out);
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
	GuardStacks = FMath::Clamp(Stacks, 0, MostGuardNow());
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
		SetGuard(MostGuardNow());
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
		// A STEP OF A MOVEMENT AND NOT A TELEPORT: a teleport tells the renderer that nothing moved in this frame, and one
		// in every frame draws him grainy and without motion blur for the whole leap (2026-12-24).
		SetActorLocation(FMath::Lerp(LeapFrom, To, Share), /*bSweep=*/false);
		// AND HIS BODY IS ON THAT LINE WITH HIM. A slide that was under way as he leapt, or one a drag begins in the air,
		// would draw it beside the line for up to 0.3 s after each: the leap puts him back in the next frame and the slide
		// does not know (the second reader, 2026-12-30).
		FCataclysmBodySlide::End(this);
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
	// THE CROUCH IS HELD, and the clip's middle, his leap into the sky, is never played: see `StoneClipHoldAtSeconds`.
	if (!bStoneHeld && !bStoneRises && NowSeconds + UE_KINDA_SMALL_NUMBER >= StoneBeganAt + StoneClipHoldAtSeconds)
	{
		bStoneHeld = true;
		if (StoneAnimation && UCataclysmCreatureAnimInstance::HoldOneShots(GetMesh(), StoneClipHoldAtSeconds))
		{
			// IT COUNTS AS PLAYING FOR ALL OF THE STONE, so that no flinch takes the slot from the held pose.
			OneShotEndsAtSeconds = EndsAt;
		}
	}
	// AND HE RISES OUT OF IT for the stone's last second, on the clip's last second, as the stone cracks.
	if (!bStoneRises && NowSeconds + UE_KINDA_SMALL_NUMBER >= EndsAt - StoneRiseSeconds)
	{
		bStoneRises = true;
		bStoneHeld = false;
		if (StoneAnimation)
		{
			PlayOneShotAtRate(StoneAnimation.Get(), 1.0f, StoneClipRisesFromSeconds(StoneAnimation->GetPlayLength()),
							  StoneRiseBlendSeconds);
		}
		ShedStone();
	}
	// AND THE STONE BREAKS AS HE RISES: its cracks widen and an ember smoulders in them (`StoneBreaksShare`).
	if (bStoneRises && WornStone)
	{
		WornStone->SetScalarParameterValue(StoneBreaksParameter, StoneBreaksShare(NowSeconds - StoneBeganAt));
	}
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
	bStoneHeld = false;
	bStoneRises = false;
	StoneBeganAt = NowSeconds;
	bCircleShown = false;
	WearTheStone(true);
	if (WornStone)
	{
		// WHOLE AGAIN when he still wears the stone of the Reforged before this one, which had begun to break.
		WornStone->SetScalarParameterValue(StoneBreaksParameter, 0.0f);
	}
	if (StoneAnimation)
	{
		// FROM ITS BEGINNING, AT ITS OWN SPEED: he sinks into the crouch, which `StepTheReforging` then holds.
		PlayOneShotAtRate(StoneAnimation.Get(), 1.0f);
	}
	// "THE STANDARDS RISE" as the stone begins, the player's quarter read then (ruling U7).
	PlantTheStandards();
}

void ACataclysmWarlordCharacter::ShedStone()
{
	++StoneFellOffCount;
	const float HalfHeight = GetCapsuleComponent() ? GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 0.0f;
	ACataclysmGroundLook::ThrowUpChips(*this, StruckGroundSkillRow, GetActorLocation() - FVector(0.0, 0.0, HalfHeight),
									   StoneChipsRadiusCm, StoneChips, StoneChipsLieSeconds, TEXT("War"));
}

TArray<FVector> ACataclysmWarlordCharacter::StruckPlaces(const FVector& Centre, const TArray<float>& ReachByRayCm, float InnerRadiusCm)
{
	TArray<FVector> Places;
	const int32 Rays = ReachByRayCm.Num();
	if (Rays <= 0)
	{
		return Places;
	}
	for (int32 Bearing = 0; Bearing < StruckBearings; ++Bearing)
	{
		// HALF A STEP OFF THE PATHS' MIDDLE LINES, which lie at every quarter turn and on which a quarter's rays are nought.
		const double Turn = (Bearing + 0.5) / StruckBearings;
		const float Reach = ReachByRayCm[FMath::Clamp(FMath::RoundToInt32(Turn * Rays), 0, Rays - 1)];
		if (Reach <= InnerRadiusCm)
		{
			continue;
		}
		const FVector Out(FMath::Cos(UE_DOUBLE_TWO_PI * Turn), FMath::Sin(UE_DOUBLE_TWO_PI * Turn), 0.0);
		for (const float Share : {StruckNearShare, StruckFarShare})
		{
			Places.Add(Centre + Out * FMath::Lerp(InnerRadiusCm, Reach, Share));
		}
	}
	return Places;
}

void ACataclysmWarlordCharacter::ThrowUpTheStruckGround(const FVector& Centre, const TArray<float>& ReachByRayCm, float InnerRadiusCm)
{
	const TArray<FVector> Places = StruckPlaces(Centre, ReachByRayCm, InnerRadiusCm);
	LastStruckPlaceCount = Places.Num();
	for (const FVector& Place : Places)
	{
		ACataclysmGroundLook::ThrowUpChips(*this, StruckGroundSkillRow, Place, StruckChipsRadiusCm, StruckChips, StruckChipsLieSeconds,
										   TEXT("War"));
	}
}

void ACataclysmWarlordCharacter::BreakOut()
{
	bStone = false;
	bStoneHeld = false;
	bStoneRises = false;
	WearTheStone(false);
	// WHAT IS LEFT OF THE STONE FALLS OFF HIM as he stands.
	ShedStone();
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
	StrikeThese(Caught, ReforgeCircleDamagePercent, CleaveTags, TEXT("the Reforged circle"));
	LastCircleHit = Caught.Num();
	// HIS THIRD LIFE BEGINS HERE: the first Kingsfall is due 25 s after this break-out (ruling K1).
	if (CurrentPhase() >= KingsfallPhase)
	{
		NextKingsfallAt = static_cast<float>(World->GetTimeSeconds()) + KingsfallIntervalSeconds;
	}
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
		// ONE STONE FOR ALL OF HIM, whole as it is made: its one number is nought until he rises (`StepTheReforging`).
		WornStone = UMaterialInstanceDynamic::Create(StoneBase, this);
		if (!WornStone)
		{
			return;
		}
		for (UMeshComponent* Part : Parts)
		{
			for (int32 Slot = 0; Part && Slot < Part->GetNumMaterials(); ++Slot)
			{
				OwnMaterials.Add(Part->GetMaterial(Slot));
				Part->SetMaterial(Slot, WornStone);
			}
		}
		return;
	}
	WornStone = nullptr;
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
	SalvoDueAt = NowSeconds + SalvoSpacingNow();

	// ON THE PLAYER'S QUARTER AND THE ONE OPPOSITE, as the Volley falls: the owner, 2026-12-12, "Salvos aim at me
	// (Recommended)" (fix/warlord-play-1). The pair the last salvo spared, the proposal's first rule, is kept only for a
	// salvo with nobody to aim at.
	if (const AActor* Aimed = TheOneHeFights())
	{
		SalvoFirst = VolleyShape.QuarterOf(Aimed->GetActorLocation());
		SalvoSecond = OppositeQuarter(SalvoFirst);
	}

	// "MARKED FOR THOSE 2.0 s", as the Volley marks its own (ruling U4): their sections stand, and the reach marker
	// covers both.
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
													 SalvoSpacingNow());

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
	// ITS ARROWS, SEEN FALLING onto its two quarters from `SecondsToFall` before it fires (falling projectiles, part 2),
	// ONLY WHILE A STANDARD STILL STANDS FOR IT, by `FireTheSalvo`'s own count: and taken away if one breaks while they
	// fall, as that salvo will not fire.
	const bool bWillFire = SalvosThisVolley + 1 <= StandardsStanding();
	if (!bSalvoArrowsDropped && bWillFire && NowSeconds + UE_KINDA_SMALL_NUMBER >= SalvoDueAt - ACataclysmProjectile::SecondsToFall)
	{
		bSalvoArrowsDropped = true;
		DropArrowsOver(VolleyShape, {SalvoFirst, SalvoSecond}, FCataclysmFallingArrow::SalvoArrowsPerQuarter,
					   /*KeepOffCentreCm=*/0.0f, VolleyRoom.Get(), SalvoDueAt - NowSeconds, SalvoArrows);
	}
	else if (!bWillFire)
	{
		FCataclysmFallingArrow::TakeAway(SalvoArrows);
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
	// ITS ARROWS ARE LET GO RATHER THAN TAKEN AWAY: they land with it.
	SalvoArrows.Reset();
	ClearTheSalvo();

	TArray<AActor*> Caught = CaughtIn(SalvoFirst, SalvoSecond);
	StrikeThese(Caught, SalvoDamagePercent, VolleyTags, TEXT("a Siege Standard salvo"));
	++SalvosThisVolley;
	++SalvosLanded;
	LastSalvoHit = Caught.Num();
	if (Area && !Area->ShowItLanded(VolleyLandedColourHex, VolleyLandedSeconds))
	{
		Area->Dismiss();
	}
	ThrowUpTheStruckGround(VolleyShape.Centre, VolleyReachByRay(VolleyShape, SalvoFirst, SalvoSecond), 0.0f);

	// THE NEXT, while a standard stands for it, on the player's quarter again: `MarkTheSalvo` aims it.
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
	FCataclysmFallingArrow::TakeAway(SalvoArrows);
	bSalvoArrowsDropped = false;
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
	// LEVEL 2'S SECOND LINE, MARKED OR RUNNING (slice L5, ruling F9): its marker and glow went with the line above.
	bSecondLinePending = false;
	bOnSecondLine = false;
	// THE VOLLEY, AND ITS PENDING SALVOS WITH IT (`ClearTheVolley`).
	ClearTheVolley();
	// MAKE WAY (ruling M6) AND KINGSFALL (ruling K7), slice L4.
	EndTheMakeWay();
	EndTheKingsfall();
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
		bStoneHeld = false;
		bStoneRises = false;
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
	EndTheMakeWay();
	EndTheKingsfall();
	WearTheStone(false);
	Super::EndPlay(EndPlayReason);
}

// --------------------------------------------------------------------------
// Slice L4: Make Way (row 7) and Kingsfall (row 9)
// --------------------------------------------------------------------------

TArray<AActor*> ACataclysmWarlordCharacter::CaughtAround(const FVector& Centre, float RadiusCm, bool bBeyond) const
{
	// BY EACH ONE'S PLACE ALONG THE FLOOR, as the break-out circle's. Beyond reaches the whole sand, the wall included.
	TArray<AActor*> Caught;
	UWorld* World = GetWorld();
	if (!World)
	{
		return Caught;
	}
	const float Reach = bBeyond
		? static_cast<float>(FMath::Max(KingsfallShape.HalfLengthCm, KingsfallShape.HalfWidthCm))
			+ ACataclysmDungeonFloor::WallThicknessCm
		: RadiusCm * 2.0f;
	for (AActor* One : UCataclysmTargeting::FindEnemiesInSphere(World, this, Centre, Reach))
	{
		if (!IsValid(One))
		{
			continue;
		}
		// THE EDGE ITSELF IS INSIDE, to a hundredth of a millimetre, so a place exactly 4.7 m out is on the stone however
		// the subtraction rounds (ruling K5).
		const float Along = FVector::Dist2D(One->GetActorLocation(), Centre);
		const bool bInside = Along <= RadiusCm + EdgeToleranceCm;
		if (bBeyond ? !bInside : bInside)
		{
			Caught.Add(One);
		}
	}
	return Caught;
}

ACataclysmDungeonFloor* ACataclysmWarlordCharacter::FindTheRoom(FCataclysmColosseumShape& Shape) const
{
	// THE COLOSSEUM'S. With none, the same oval round the floor under him, as the Volley and Reforged keep theirs.
	ACataclysmDungeonFloor* Room = ACataclysmDungeonFloor::FindColosseum(GetWorld());
	Shape = FCataclysmColosseumShape();
	if (Room)
	{
		Shape = Room->ColosseumShape();
	}
	else
	{
		Shape.Centre = ACataclysmEnemyController::FloorUnder(this, GetActorLocation());
	}
	return Room;
}

void ACataclysmWarlordCharacter::PlaceOnTheLeap(const FVector& From, const FVector& To, float Share, ETeleportType MovedAs)
{
	// REFORGED'S LEAP: a straight line to his feet on `To`, `Share` of the way (ruling J6).
	const float HalfHeight = GetCapsuleComponent() ? GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 0.0f;
	const FVector Landing(To.X, To.Y, To.Z + HalfHeight);
	SetActorLocation(FMath::Lerp(From, Landing, FMath::Clamp(Share, 0.0f, 1.0f)), /*bSweep=*/false, nullptr, MovedAs);
	// HIS BODY WITH HIM, as in Reforged's leap (`StepTheReforging`).
	FCataclysmBodySlide::End(this);
}

void ACataclysmWarlordCharacter::ShowTheMakeWayRing()
{
	if (ACataclysmTelegraphMarker* Shown = SpinRing.Get())
	{
		Shown->Dismiss();
	}
	// IN THE TELEGRAPH'S RED (the owner, 2026-12-30): where an enemy's blow lands is red in this game, and his blade lands in all of it every half
	// second. Until then it was the violet of the Psyker's Psychic Pressure (ruling M5), which read as something other than a blow.
	SpinRing = ACataclysmTelegraphMarker::ShowAuraRing(this, ACataclysmEnemyController::FloorUnder(this, GetActorLocation()),
													   MakeWayRadiusCm, ACataclysmTelegraphMarker::DesignedRingHex);
	bMakeWayShown = true;
}

void ACataclysmWarlordCharacter::BeginTheSpin(AActor* Target)
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	// A SPIN NOBODY WOUND UP (a test, or a brain that skipped the wind-up) shows its ring now.
	if (!bMakeWayShown)
	{
		ShowTheMakeWayRing();
	}
	if (IsValid(Target))
	{
		SpinTarget = Target;
	}
	const float Now = static_cast<float>(World->GetTimeSeconds());
	bSpinning = true;
	SpinBeganAt = Now;
	SpinEndsAt = Now + MakeWaySpinSecondsNow();
	NextSpinTickAt = Now + MakeWayTickSeconds;
	LastSpinStepAt = Now;
	SpinTicks = 0;
	if (SpinStartGlow)
	{
		SpinStartGlow->Activate(/*bReset=*/true);
	}
	if (SpinGlow)
	{
		SpinGlow->Activate(/*bReset=*/true);
	}
	if (MakeWayAnimation)
	{
		PlayOneShotAtRate(MakeWayAnimation.Get(), 1.0f);
	}
	UE_LOG(LogCataclysm, Log, TEXT("%s spins (Make Way) for %.1f s, striking %.0f cm round him every %.1f s."),
		   *GetNameSafe(this), SpinEndsAt - SpinBeganAt, MakeWayRadiusCm, MakeWayTickSeconds);
}

void ACataclysmWarlordCharacter::StepTheMakeWay(float NowSeconds)
{
	if (!bMakeWayShown && !bSpinning)
	{
		return;
	}
	if (!bSpinning)
	{
		// THE WIND-UP: one the brain has dropped is no Make Way, and leaves no ring.
		const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController());
		if (!Brain || Brain->WindingUpAbility != MakeWayAbility)
		{
			EndTheMakeWay();
			return;
		}
	}
	else
	{
		// "HE WALKS AT THE PLAYER AT 4.5 m A SECOND", straight at where they stand now, swept so a wall stops him; within
		// 1 m of them he spins where he stands (ruling M3).
		const float Seconds = FMath::Max(0.0f, NowSeconds - LastSpinStepAt);
		LastSpinStepAt = NowSeconds;
		const AActor* Target = SpinTarget.Get();
		if (IsValid(Target) && !UCataclysmSkillEffects::IsDead(Target))
		{
			FVector Towards = Target->GetActorLocation() - GetActorLocation();
			Towards.Z = 0.0f;
			const float Apart = static_cast<float>(Towards.Size());
			if (Apart > MakeWayStopsWithinCm)
			{
				const float Step = FMath::Min(MakeWaySpeedCmPerSecond * Seconds, Apart - MakeWayStopsWithinCm);
				// THROUGH THE MOVEMENT COMPONENT: a plain swept move begun on the floor moves 0 cm (issue #2203).
				UCataclysmMovement::MoveWithoutSticking(this, Towards / Apart * Step);
			}
		}
		// "WHAT IS WITHIN 4 m OF HIM TAKES 60% EVERY HALF SECOND", the last tick at the spin's end.
		while (NextSpinTickAt <= NowSeconds + UE_KINDA_SMALL_NUMBER && NextSpinTickAt <= SpinEndsAt + UE_KINDA_SMALL_NUMBER)
		{
			StrikeTheSpinTick();
			NextSpinTickAt += MakeWayTickSeconds;
		}
		// "ABILITY_Q, REPEATED".
		if (MakeWayAnimation && NowSeconds + UE_KINDA_SMALL_NUMBER >= OneShotEndsAtSeconds
			&& NowSeconds + UE_KINDA_SMALL_NUMBER < SpinEndsAt)
		{
			PlayOneShotAtRate(MakeWayAnimation.Get(), 1.0f);
		}
	}
	// "A RING ON THE SAND AT 4 m THAT FOLLOWS HIM".
	if (ACataclysmTelegraphMarker* Ring = SpinRing.Get())
	{
		Ring->SetActorLocation(ACataclysmEnemyController::FloorUnder(this, GetActorLocation()));
	}
	if (bSpinning && NowSeconds + UE_KINDA_SMALL_NUMBER >= SpinEndsAt)
	{
		EndTheMakeWay();
	}
}

void ACataclysmWarlordCharacter::StrikeTheSpinTick()
{
	// A BLADE ROUND HIM, so the Gatekeeper's cleave tags, as the break-out circle's (ruling M4).
	TArray<AActor*> Caught = CaughtAround(GetActorLocation(), MakeWayRadiusCm, /*bBeyond=*/false);
	StrikeThese(Caught, MakeWayDamagePercent, CleaveTags, TEXT("a Make Way tick"));
	LastSpinTickHit = Caught.Num();
	++SpinTicks;
}

void ACataclysmWarlordCharacter::EndTheMakeWay()
{
	if (ACataclysmTelegraphMarker* Shown = SpinRing.Get())
	{
		Shown->Dismiss();
	}
	SpinRing = nullptr;
	if (bSpinning)
	{
		if (SpinGlow)
		{
			SpinGlow->Deactivate();
		}
		if (SpinEndGlow)
		{
			SpinEndGlow->Activate(/*bReset=*/true);
		}
	}
	if ((bSpinning || bMakeWayShown) && MakeWayAnimation && LastPlayedAnimation == MakeWayAnimation)
	{
		UCataclysmCreatureAnimInstance::StopOneShots(GetMesh());
		OneShotEndsAtSeconds = 0.0f; // Nought and not now, as `FireTheVolley` says.
	}
	bSpinning = false;
	bMakeWayShown = false;
}

bool ACataclysmWarlordCharacter::IsKingsfallTimeCome(float NowSeconds) const
{
	// IN HIS THIRD LIFE, AT ITS TIME, NOT ALREADY UNDER WAY, AND NOT IN REFORGED.
	return NextKingsfallAt >= 0.0f && NowSeconds + UE_KINDA_SMALL_NUMBER >= NextKingsfallAt
		&& CurrentPhase() >= KingsfallPhase && KingsfallStage == EKingsfallStage::None && !IsChangingPhase() && !bLeaping
		&& !bStone && !UCataclysmSkillEffects::IsDead(this);
}

bool ACataclysmWarlordCharacter::IsKingsfallDue(float NowSeconds) const
{
	// ITS TIME COME AND NOTHING OF HIS UNDER WAY: a Volley and its salvos, a charge, a chain, a stance and Make Way each
	// finish first (ruling K7).
	return IsKingsfallTimeCome(NowSeconds) && !bSpinning && !bMakeWayShown && ChainSwing == INDEX_NONE && !IsCharging() && !bLineShown
		&& !bHeldAfterCharge && !bDeflecting && !bVolleyShown && !bSalvoMarked;
}

TArray<float> ACataclysmWarlordCharacter::KingsfallReachByRay(const FCataclysmColosseumShape& Shape)
{
	// "ALL THE SAND": every ray to the wall's inner face, one every half degree as the Volley's; the stone is left by the
	// marker's inner radius (ruling K4).
	TArray<float> Reach;
	Reach.SetNumZeroed(VolleyRays);
	for (int32 Ray = 0; Ray < VolleyRays; ++Ray)
	{
		const double Angle = 2.0 * UE_DOUBLE_PI * Ray / VolleyRays;
		Reach[Ray] = static_cast<float>(Shape.InnerAlong(FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0)));
	}
	return Reach;
}

void ACataclysmWarlordCharacter::BeginTheKingsfall()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	EndTheKingsfall();
	// "HE GOES TO THE CENTRE STONE": Reforged's leap again (ruling K2).
	KingsfallRoom = FindTheRoom(KingsfallShape);
	KingsfallLeapFrom = GetActorLocation();
	KingsfallLeapBeganAt = static_cast<float>(World->GetTimeSeconds());
	KingsfallStage = EKingsfallStage::Leap;
	bKingsfallRaiseStarted = false;
	FVector Facing = KingsfallShape.Centre - KingsfallLeapFrom;
	Facing.Z = 0.0f;
	if (!Facing.IsNearlyZero())
	{
		SetActorRotation(Facing.Rotation());
	}
	if (LeapAnimation)
	{
		PlayOneShot(LeapAnimation.Get(), ReforgeLeapSeconds);
	}
	UE_LOG(LogCataclysm, Log, TEXT("%s begins Kingsfall: a leap of %.0f cm to the centre stone."), *GetNameSafe(this),
		   FVector::Dist2D(KingsfallLeapFrom, KingsfallShape.Centre));
}

void ACataclysmWarlordCharacter::LandForTheKingsfall(float NowSeconds)
{
	KingsfallStage = EKingsfallStage::Warning;
	KingsfallLandedAt = NowSeconds;
	bKingsfallRaiseStarted = false;
	// "ALL FOUR SECTIONS STAND".
	if (const ACataclysmDungeonFloor* Room = KingsfallRoom.Get())
	{
		for (const ECataclysmArenaQuarter Quarter : {ECataclysmArenaQuarter::EastNorth, ECataclysmArenaQuarter::EastSouth,
													 ECataclysmArenaQuarter::WestNorth, ECataclysmArenaQuarter::WestSouth})
		{
			if (ACataclysmArenaStands* Section = Room->StandsOver(Quarter))
			{
				Section->StandUp();
			}
		}
	}
	// "ALL THE SAND MARKED FOR 3.6 s, THE CENTRE STONE LEFT CLEAR", for the warning and one thinking interval more, as his
	// other markers are.
	if (ACataclysmTelegraphMarker* Shown = KingsfallSand.Get())
	{
		Shown->Dismiss();
	}
	KingsfallSand = ACataclysmTelegraphMarker::ShowReach(this, KingsfallShape.Centre, KingsfallReachByRay(KingsfallShape),
														 KingsfallWarningSeconds + ACataclysmEnemyController::ThinkIntervalSeconds,
														 KingsfallStoneRadiusCm);
	// "HE RAISES HIS SWORD": the entry at its own rate, then the raise slowed to fill the rest (ruling K3).
	if (KingsfallEntryAnimation)
	{
		PlayOneShotAtRate(KingsfallEntryAnimation.Get(), 1.0f);
	}
}

void ACataclysmWarlordCharacter::StepTheKingsfall(float NowSeconds)
{
	if (KingsfallStage == EKingsfallStage::None)
	{
		return;
	}
	if (KingsfallStage == EKingsfallStage::Leap || KingsfallStage == EKingsfallStage::Warning)
	{
		// A WIND-UP THE BRAIN HAS DROPPED IS NO KINGSFALL: its marker goes and the stands sit.
		const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController());
		if (!Brain || Brain->WindingUpAbility != KingsfallAbility)
		{
			EndTheKingsfall();
			return;
		}
	}
	if (KingsfallStage == EKingsfallStage::Leap)
	{
		const float Share = (NowSeconds - KingsfallLeapBeganAt) / ReforgeLeapSeconds;
		PlaceOnTheLeap(KingsfallLeapFrom, KingsfallShape.Centre, Share);
		if (Share >= 1.0f)
		{
			LandForTheKingsfall(KingsfallLeapBeganAt + ReforgeLeapSeconds);
		}
		return;
	}
	if (KingsfallStage == EKingsfallStage::Warning)
	{
		if (!bKingsfallRaiseStarted && NowSeconds + UE_KINDA_SMALL_NUMBER >= KingsfallLandedAt + KingsfallEntrySeconds)
		{
			bKingsfallRaiseStarted = true;
			if (KingsfallRaiseAnimation)
			{
				PlayOneShot(KingsfallRaiseAnimation.Get(), KingsfallWarningSeconds - KingsfallEntrySeconds);
			}
		}
		// ITS ARROWS, SEEN FALLING over all the sand off the stone from `SecondsToFall` before it fires (falling
		// projectiles, part 2): read against the brain's own landing time, which is when `FireTheKingsfall` comes.
		const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController());
		if (Brain && !bKingsfallArrowsDropped
			&& NowSeconds + UE_KINDA_SMALL_NUMBER >= Brain->WindUpLandsAt - ACataclysmProjectile::SecondsToFall)
		{
			bKingsfallArrowsDropped = true;
			DropArrowsOver(KingsfallShape,
						   {ECataclysmArenaQuarter::EastNorth, ECataclysmArenaQuarter::EastSouth,
							ECataclysmArenaQuarter::WestNorth, ECataclysmArenaQuarter::WestSouth},
						   FCataclysmFallingArrow::KingsfallArrows / 4,
						   KingsfallStoneRadiusCm + FCataclysmFallingArrow::VolleyArrowDrawnRadiusCm, KingsfallRoom.Get(),
						   Brain->WindUpLandsAt - NowSeconds, KingsfallArrows);
		}
		return;
	}
	if (NowSeconds + UE_KINDA_SMALL_NUMBER >= KingsfallBlowDueAt)
	{
		StrikeTheStone(NowSeconds);
	}
}

void ACataclysmWarlordCharacter::FireTheKingsfall(float NowSeconds)
{
	SitTheKingsfallsStandsDown();
	// ITS ARROWS ARE LET GO RATHER THAN TAKEN AWAY: they land with it.
	KingsfallArrows.Reset();
	bKingsfallArrowsDropped = false;
	// "THEY FIRE ON ALL THE SAND, 1200%; THE CENTRE STONE IS NOT FIRED ON": everyone further than 4.7 m from the centre,
	// along the floor. Exactly 4.7 m is on the stone (ruling K5). The Volley's arrows, so its tags.
	TArray<AActor*> Caught = CaughtAround(KingsfallShape.Centre, KingsfallStoneRadiusCm, /*bBeyond=*/true);
	StrikeThese(Caught, KingsfallDamagePercent, VolleyTags, TEXT("Kingsfall on the sand"));
	LastKingsfallArmyHit = Caught.Num();
	++KingsfallsLanded;
	ACataclysmTelegraphMarker* Sand = KingsfallSand.Get();
	KingsfallSand = nullptr;
	if (Sand && !Sand->ShowItLanded(VolleyLandedColourHex, VolleyLandedSeconds))
	{
		Sand->Dismiss();
	}
	ThrowUpTheStruckGround(KingsfallShape.Centre, KingsfallReachByRay(KingsfallShape), KingsfallStoneRadiusCm);
	// "THEN THE CENTRE STONE MARKED FOR 2.3 s", and his blow on it.
	if (ACataclysmTelegraphMarker* Shown = KingsfallStone.Get())
	{
		Shown->Dismiss();
	}
	KingsfallStone = ACataclysmTelegraphMarker::ShowCircle(this, KingsfallShape.Centre, KingsfallStoneRadiusCm,
														   KingsfallBlowSeconds);
	KingsfallStage = EKingsfallStage::Blow;
	KingsfallBlowDueAt = NowSeconds + KingsfallBlowSeconds;
	if (KingsfallBlowAnimation)
	{
		PlayOneShot(KingsfallBlowAnimation.Get(), KingsfallBlowSeconds);
	}
	UE_LOG(LogCataclysm, Log, TEXT("%s: Kingsfall fires on the sand off the stone and caught %d; his blow is due in %.1f s."),
		   *GetNameSafe(this), LastKingsfallArmyHit, KingsfallBlowSeconds);
}

void ACataclysmWarlordCharacter::StrikeTheStone(float NowSeconds)
{
	// "HE STRIKES THE WHOLE CENTRE STONE, 450%": a blow round his feet, so the cleave tags.
	TArray<AActor*> Caught = CaughtAround(KingsfallShape.Centre, KingsfallStoneRadiusCm, /*bBeyond=*/false);
	StrikeThese(Caught, KingsfallBlowDamagePercent, CleaveTags, TEXT("Kingsfall on the stone"));
	LastKingsfallBlowHit = Caught.Num();
	if (ACataclysmTelegraphMarker* Shown = KingsfallStone.Get())
	{
		Shown->Dismiss();
	}
	KingsfallStone = nullptr;
	KingsfallStage = EKingsfallStage::None;
	// "EVERY 25 s", from the end of this one (ruling K1).
	NextKingsfallAt = NowSeconds + KingsfallIntervalSeconds;
	UE_LOG(LogCataclysm, Log, TEXT("%s strikes the centre stone and caught %d; the next Kingsfall is due in %.0f s."),
		   *GetNameSafe(this), LastKingsfallBlowHit, KingsfallIntervalSeconds);
}

void ACataclysmWarlordCharacter::EndTheKingsfall()
{
	const bool bWasUnderWay = KingsfallStage != EKingsfallStage::None;
	if (KingsfallStage == EKingsfallStage::Warning)
	{
		SitTheKingsfallsStandsDown();
	}
	FCataclysmFallingArrow::TakeAway(KingsfallArrows);
	bKingsfallArrowsDropped = false;
	for (TWeakObjectPtr<ACataclysmTelegraphMarker>* Marker : {&KingsfallSand, &KingsfallStone})
	{
		if (ACataclysmTelegraphMarker* Shown = Marker->Get())
		{
			Shown->Dismiss();
		}
		*Marker = nullptr;
	}
	KingsfallStage = EKingsfallStage::None;
	// ONE GIVEN UP IS DUE AGAIN A WHOLE INTERVAL LATER, so a dropped wind-up is not begun again at once.
	if (bWasUnderWay)
	{
		if (const UWorld* World = GetWorld())
		{
			NextKingsfallAt = static_cast<float>(World->GetTimeSeconds()) + KingsfallIntervalSeconds;
		}
	}
}

void ACataclysmWarlordCharacter::SitTheKingsfallsStandsDown()
{
	if (const ACataclysmDungeonFloor* Room = KingsfallRoom.Get())
	{
		for (const ECataclysmArenaQuarter Quarter : {ECataclysmArenaQuarter::EastNorth, ECataclysmArenaQuarter::EastSouth,
													 ECataclysmArenaQuarter::WestNorth, ECataclysmArenaQuarter::WestSouth})
		{
			if (ACataclysmArenaStands* Section = Room->StandsOver(Quarter))
			{
				Section->SitDown();
			}
		}
	}
}
