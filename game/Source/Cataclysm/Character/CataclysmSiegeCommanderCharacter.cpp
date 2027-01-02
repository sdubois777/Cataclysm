// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmSiegeCommanderCharacter.h"

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmBodyLayers.h"
#include "AbilitySystem/CataclysmEnemyVisuals.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "AbilitySystem/CataclysmBodyPlaces.h"
#include "Animation/AnimSequence.h"
#include "Cataclysm.h"
#include "Character/CataclysmArtLookup.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmShieldbearerCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmSupplyWagon.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameplayTagContainer.h"

namespace
{
	/** An order he may not give now: nobody is this close, so his brain passes it over. */
	constexpr float CommanderNobodyIsThisClose = -1.0f;

	/** A mark outlives its blow by a moment, so that it never goes before it. The blow takes it away. */
	constexpr float CommanderMarkOutlivesSeconds = 0.25f;

	/** A circle on the floor is struck from about the middle of a standing body. */
	constexpr double CommanderStruckFromCm = 90.0;

	const TCHAR* const CommanderAreaTags = TEXT("Type.AOE");
	const TCHAR* const CommanderKickTags = TEXT("Type.AOE, Type.Strike, Type.Melee");
	const TCHAR* const CommanderPistolTags = TEXT("Type.Projectile, Type.Ranged");

	const TCHAR* const CommanderOwnClips = TEXT("/Game/EnemyMovementsFromPacks/");
	const TCHAR* const CommanderModels = TEXT("/Game/Models/SiegeCommander/");

	/** A bone of the body where it lies at rest, in the body's space. */
	FTransform CommanderAtRest(const FReferenceSkeleton& Bones, FName Name)
	{
		FTransform At = FTransform::Identity;
		for (int32 Bone = Bones.FindBoneIndex(Name); Bone != INDEX_NONE; Bone = Bones.GetParentIndex(Bone))
		{
			At = At * Bones.GetRefBonePose()[Bone];
		}
		return At;
	}

	UAnimSequence* CommanderOwnClip(const TCHAR* Name)
	{
		return Cast<UAnimSequence>(CataclysmArtLookup::TryLoad(*FString::Printf(TEXT("%s%s.%s"), CommanderOwnClips, Name, Name)));
	}

	void CommanderTakeAway(TWeakObjectPtr<ACataclysmTelegraphMarker>& Marker)
	{
		if (ACataclysmTelegraphMarker* const Shown = Marker.Get())
		{
			Shown->Dismiss();
		}
		Marker = nullptr;
	}

	/** Where his things lie against the bone they hang on, in cm of his body at rest: +Y is before him, +X his left. */
	const FVector MapFromTheSpine(0.0, -39.0, 2.0);
	constexpr float MapTiltDegrees = 38.0f;
	constexpr float PistolAlongTheHandCm = 7.0f;
	/** The guns his body was made with and what it carries them by: each with all that hangs on it. `HIDDEN` of `tools/models/commander_coat.py`. */
	const TCHAR* const CommanderHides[] = {TEXT("gun"), TEXT("shotgun_base"), TEXT("sniper_can_arm_01"), TEXT("trap_handle")};
	/** `PISTOL_MUZZLE` of `tools/models/commander_things.py`. */
	const FVector PistolMuzzle(45.0, 0.0, 11.0);

	/** Supply Lines' wagon waits at the near end while he lives and cannot step out of a strip, and he orders only against the player. */
	bool CommanderSparesIt(const AActor* Who)
	{
		return Who && Who->IsA<ACataclysmSupplyWagonCharacter>();
	}

	bool CommanderIsAlive(const AActor* Who)
	{
		return IsValid(Who) && !UCataclysmSkillEffects::IsDead(Who);
	}
}

const TCHAR* ACataclysmSiegeCommanderCharacter::CommanderName = TEXT("Siege Commander");

ACataclysmSiegeCommanderCharacter::ACataclysmSiegeCommanderCharacter()
{
	CreatureLabel = TEXT("Siege Commander");
	// THE ARMOUR THE OWNER CHOSE on 2027-01-01, "Armor 1", as it is in the pack: rusty iron and a bone-coloured mask. The coat is his only other garment.
	BodyMeshPath = TEXT("/Game/ParagonMurdock/Characters/Heroes/Murdock/Skins/Tier_1_5/Wasteland/Mesh/Murdock_Wasteland_GDC.Murdock_Wasteland_GDC");
	PhaseHealthFractions = {HalfHealthFraction};
	ResistancePercent = CommanderResistancePercent;
	NoticeRadiusCm = CommanderNoticeCm;
	AttackIntervalSeconds = SecondsBetweenOrders;
	MeleeReachCm = WholeFieldCm;

	// IN THE ORDER OF `EnemyAbilities`.
	AbilityClipNames = {TEXT("TheEleven"), TEXT("SpreadShot"), TEXT("TheEleven"), TEXT("TheEleven"), TEXT("SpreadShot")};
	AbilityReleaseSeconds = {TheElevenReleaseSeconds, SpreadShotReleaseSeconds, TheElevenReleaseSeconds, TheElevenReleaseSeconds, SpreadShotReleaseSeconds};
	AbilitiesItStandsFor = {GreatWeaponAbility, KickAbility, ForwardAbility, SignalShotAbility, PistolAbility};
}

FName ACataclysmSiegeCommanderCharacter::FiguresRow() const
{
	return TEXT("Gatekeeper");
}

double ACataclysmSiegeCommanderCharacter::FloorZ() const
{
	return GetActorLocation().Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
}

FCataclysmCommanderGround ACataclysmSiegeCommanderCharacter::Ground() const
{
	return FCataclysmCommanderGround::In(GetWorld(), FVector2D(GetActorLocation()));
}

AActor* ACataclysmSiegeCommanderCharacter::WhoHisOrdersAreFor(AActor* Target) const
{
	const UWorld* World = GetWorld();
	const APlayerController* Watching = World ? World->GetFirstPlayerController() : nullptr;
	AActor* const Player = Watching ? Watching->GetPawn() : nullptr;
	return CommanderIsAlive(Player) ? Player : Target;
}

// ---------------------------------------------------------------------------
// What he may order, and giving it
// ---------------------------------------------------------------------------

TConstArrayView<ACataclysmSiegeCommanderCharacter::FMovement> ACataclysmSiegeCommanderCharacter::Movements()
{
	static const FMovement All[] = {{TEXT("Commander_Weapon"), 0.8f}, {TEXT("Commander_Kick"), 1.3f}, {TEXT("Commander_Forward"), 0.6f}, {TEXT("Commander_Signal"), 0.5f}, {TEXT("Commander_Pistol"), 1.0f}};
	return All;
}

void ACataclysmSiegeCommanderCharacter::LoadItsOtherClips()
{
	// HIS OWN MOVEMENTS LIE ON THE PACK'S SKELETON, so they are made on the machine that has it and are not in git. Without them he moves as the Gunner does.
	if (UAnimSequence* const Stands = CommanderOwnClip(TEXT("Commander_Stands")))
	{
		IdleAnimation = Stands;
	}
	if (UAnimSequence* const Walks = CommanderOwnClip(TEXT("Commander_Walks")))
	{
		JogAnimation = Walks;
	}
	TearsTheMap = CommanderOwnClip(TEXT("Commander_Tears"));
	const TConstArrayView<FMovement> Own = Movements();
	for (int32 Order = 0; Order < Own.Num(); ++Order)
	{
		if (UAnimSequence* const Clip = CommanderOwnClip(Own[Order].Clip))
		{
			AbilityAnimations[Order] = Clip;
			AbilityReleaseSeconds[Order] = Own[Order].StrikeSeconds;
		}
	}
}

void ACataclysmSiegeCommanderCharacter::BeginPlay()
{
	Super::BeginPlay();
	// HIS EFFECTS ARE ASKED FOR WITH EVERY CREATURE'S (`EffectsRow`), and the models his orders raise here.
	FCataclysmReadyAssets::LoadAhead(FCataclysmCommanderLooks::Files(), /*bWait=*/false);
	Dress();
}

UStaticMeshComponent* ACataclysmSiegeCommanderCharacter::PutOn(const TCHAR* Model, FName Bone, const FTransform& InTheBody)
{
	UStaticMesh* const Shape = Cast<UStaticMesh>(CataclysmArtLookup::TryLoad(*FString::Printf(TEXT("%s%s.%s"), CommanderModels, Model, Model)));
	if (!Shape)
	{
		return nullptr;
	}
	UStaticMeshComponent* const Thing = NewObject<UStaticMeshComponent>(this);
	Thing->SetupAttachment(GetMesh(), Bone);
	Thing->SetStaticMesh(Shape);
	Thing->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Thing->SetCanEverAffectNavigation(false);
	Thing->SetRelativeTransform(InTheBody.GetRelativeTransform(CommanderAtRest(GetMesh()->GetSkeletalMeshAsset()->GetRefSkeleton(), Bone)));
	Thing->RegisterComponent();
	WornThings.Add(Thing);
	return Thing;
}

void ACataclysmSiegeCommanderCharacter::Dress()
{
	const USkeletalMesh* const Body = GetMesh() ? GetMesh()->GetSkeletalMeshAsset() : nullptr;
	if (!Body || !WornThings.IsEmpty())
	{
		return;
	}
	for (const TCHAR* const Bone : CommanderHides)
	{
		GetMesh()->HideBoneByName(FName(Bone), PBO_None);
	}
	const FReferenceSkeleton& Bones = Body->GetRefSkeleton();
	const auto At = [&Bones](const TCHAR* Bone) { return CommanderAtRest(Bones, Bone).GetLocation(); };
	if (USkeletalMesh* const Cloth = Cast<USkeletalMesh>(CataclysmArtLookup::TryLoad(TEXT("/Game/Models/SiegeCommander/SKM_Commander_Coat.SKM_Commander_Coat"))))
	{
		Coat = NewObject<USkeletalMeshComponent>(this);
		Coat->SetupAttachment(GetMesh());
		Coat->SetSkeletalMeshAsset(Cloth);
		Coat->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Coat->SetCanEverAffectNavigation(false);
		Coat->bUseAttachParentBound = true;
		// RIME, ASH, ROT AND THE FLASH OF A HIT lie on it as on him.
		Coat->ComponentTags.Add(UCataclysmBodyLayers::OfTheSameBody);
		Coat->RegisterComponent();
		Coat->SetLeaderPoseComponent(GetMesh());
	}

	// A MODEL'S FRONT IS THE GAME'S -X, and the body looks along its own +Y.
	const FQuat Faces = FRotator(0.0f, -90.0f, 0.0f).Quaternion();
	MapOnHisBack = PutOn(TEXT("SM_Commander_Map_Roll"), TEXT("spine_03"),
						 FTransform(FQuat(FVector::YAxisVector, FMath::DegreesToRadians(MapTiltDegrees)) * Faces, At(TEXT("spine_03")) + MapFromTheSpine));

	// THE PISTOL LIES ALONG THE HAND: its barrel to the knuckles and its sights to the thumb's side, as `barrel_of` in `tools/commander_movements.py` has it.
	const FVector Wrist = At(TEXT("hand_r"));
	const FVector Ahead = (At(TEXT("middle_01_r")) - Wrist).GetSafeNormal();
	const FVector Thumb = At(TEXT("index_01_r")) - At(TEXT("pinky_01_r"));
	if (!Ahead.IsNearlyZero() && !Thumb.IsNearlyZero())
	{
		if (UStaticMeshComponent* const Pistol = PutOn(TEXT("SM_Commander_Pistol"), TEXT("hand_r"), FTransform(FRotationMatrix::MakeFromXZ(Ahead, Thumb).ToQuat(), Wrist + Ahead * PistolAlongTheHandCm)))
		{
			// WHERE ITS FLASH IS SEEN, and not at the muzzle of the gun his body was made with.
			USceneComponent* const Mouth = NewObject<USceneComponent>(this);
			Mouth->SetupAttachment(Pistol);
			Mouth->SetRelativeLocation(PistolMuzzle);
			Mouth->ComponentTags.Add(FCataclysmBodyPlaces::MuzzleSocket);
			Mouth->RegisterComponent();
		}
	}
}

TArray<FCataclysmEnemyAbility> ACataclysmSiegeCommanderCharacter::EnemyAbilities() const
{
	// AN ORDER'S GESTURE IS A STRIKE WITHOUT A MARK, so that he does not wait to have turned to the player. What the order
	// does marks itself, for as long as it takes to come.
	const auto Order = [](const TCHAR* Name, float GestureSeconds, float CooldownSeconds, float DamagePercent, bool bMay)
	{
		FCataclysmEnemyAbility Made;
		Made.Name = Name;
		Made.MaxRangeCm = bMay ? WholeFieldCm : CommanderNobodyIsThisClose;
		Made.CooldownSeconds = CooldownSeconds;
		Made.WindUpSeconds = GestureSeconds;
		Made.DamagePercent = DamagePercent;
		Made.Shape = ECataclysmSkillShape::Strike;
		Made.bDrawsNoMarker = true;
		Made.bDrawsNoCastFlare = true;
		return Made;
	};
	const FCataclysmEnemyAbility Weapon =
		Order(TEXT("The Great Weapon"), GreatWeaponGestureSeconds, Orders::GreatWeaponCooldownSeconds, Orders::StripDamagePercent, CurrentPhase() > 1 && !Line.bIsOut);
	const FCataclysmEnemyAbility Forward =
		Order(TEXT("Forward"), ForwardGestureSeconds, Orders::ForwardCooldownSeconds, Orders::ForwardDamagePercent, bMayOrderForward);
	const FCataclysmEnemyAbility Signal =
		Order(TEXT("Signal Shot"), SignalGestureSeconds, Orders::SignalCooldownSeconds, Orders::ShellDamagePercent, true);

	// HIS BRAIN DRAWS THE CIRCLE ROUND HIM AND THE LANE BEFORE HIM.
	FCataclysmEnemyAbility Kicks;
	Kicks.Name = TEXT("Kick");
	Kicks.MaxRangeCm = KickReachCm;
	Kicks.CooldownSeconds = KickCooldownSeconds;
	Kicks.WindUpSeconds = KickWarningSeconds;
	Kicks.DamagePercent = KickDamagePercent;
	Kicks.Shape = ECataclysmSkillShape::Strike;
	Kicks.MarkerRadiusCm = KickRadiusCm;

	FCataclysmEnemyAbility Pistol;
	Pistol.Name = TEXT("Pistol");
	Pistol.MaxRangeCm = PistolRangeCm;
	Pistol.CooldownSeconds = PistolCooldownSeconds;
	Pistol.WindUpSeconds = PistolWarningSeconds;
	Pistol.DamagePercent = PistolDamagePercent;
	Pistol.Shape = ECataclysmSkillShape::Projectile;
	Pistol.bArcsOntoItsTarget = false;
	Pistol.bFliesItsWholeRange = true;
	// HIS ORDINARY ATTACK: a silence leaves it to him, and a rule that orders him to strike somebody has him fire it there.
	Pistol.bIsBasicAttack = true;
	Pistol.MarkerRadiusCm = PistolHalfWidthCm;
	TArray<FCataclysmEnemyAbility> All = {Weapon, Kicks, Forward, Signal, Pistol};
	for (int32 Index = 0; OnlyOrder != AnyOrder && Index < All.Num(); ++Index)
	{
		if (Index != OnlyOrder)
		{
			All[Index].MaxRangeCm = CommanderNobodyIsThisClose;
		}
	}
	return All;
}

void ACataclysmSiegeCommanderCharacter::UseEnemyAbility(int32 Index, AActor* Target, const FVector& AimedAt)
{
	if (!GetWorld())
	{
		return;
	}
	switch (Index)
	{
	case GreatWeaponAbility:
		CallTheGreatWeapon();
		break;
	case KickAbility:
		Kick();
		break;
	case ForwardAbility:
		SendTheLine(Target);
		break;
	case SignalShotAbility:
		FireTheSignal(Target);
		break;
	case PistolAbility:
		LastPistolShot = ACataclysmProjectile::Fire(
			this, GetActorLocation(), AimedAt, PistolHalfWidthCm, PistolSpeedCmPerSecond, /*InPierce=*/0, /*bInReturns=*/false,
			PistolDamagePercent, UCataclysmSkillShapes::TagsFromCell(CommanderPistolTags), /*bInBurns=*/false);
		break;
	default:
		break;
	}
}

void ACataclysmSiegeCommanderCharacter::PlayPhaseChangeClip(float Seconds)
{
	PlayOneShot(TearsTheMap ? TearsTheMap.Get() : AbilityAnimations.IsValidIndex(GreatWeaponAbility) ? AbilityAnimations[GreatWeaponAbility].Get() : nullptr, Seconds);
	Looks.TearTheMap(*this);
}

void ACataclysmSiegeCommanderCharacter::Kick()
{
	const FVector From = GetActorLocation();
	const FGameplayTagContainer HitTags = UCataclysmSkillShapes::TagsFromCell(CommanderKickTags);
	for (AActor* One : UCataclysmTargeting::FindEnemiesInSphere(GetWorld(), this, From, KickRadiusCm))
	{
		UCataclysmSkillEffects::ApplyHit(this, One, KickDamagePercent, HitTags);
		UCataclysmSkillEffects::ApplyKnockbackFrom(this, One, From, KickPushCm);
	}
	// AND HE GOES BEHIND HIS MEN, however near his place is.
	bWalksToHisPlace = true;
}

bool ACataclysmSiegeCommanderCharacter::CirclePlaceFor(const AActor* Target, FVector& OutPlace)
{
	if (!Target)
	{
		return false;
	}
	TArray<FVector2D> Middles;
	for (const FSquad& Squad : SquadsStanding())
	{
		Middles.Add(Squad.Middle);
	}
	const FVector2D Here(GetActorLocation());
	const FVector2D Place = Orders::PlaceBehindHisMen(Ground(), Here, FVector2D(Target->GetActorLocation()), Middles);
	const double Off = FVector2D::Distance(Here, Place);
	bWalksToHisPlace = Off > (bWalksToHisPlace ? HasComeAtCm : SetsOutAtCm);
	OutPlace = FVector(Place, GetActorLocation().Z);
	return bWalksToHisPlace;
}

// ---------------------------------------------------------------------------
// Every frame
// ---------------------------------------------------------------------------

void ACataclysmSiegeCommanderCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (UCataclysmSkillEffects::IsDead(this))
	{
		return;
	}
	const ACataclysmEnemyController* const Brain = Cast<ACataclysmEnemyController>(GetController());
	StepWhatHeOrdered(DeltaSeconds, Brain && CommanderIsAlive(Brain->CurrentTarget.Get()));
}

void ACataclysmSiegeCommanderCharacter::StepWhatHeOrdered(float Seconds, bool bFights)
{
	LandShells(Seconds);
	StepTheLine(Seconds);
	StrikeStrips(Seconds);
	Looks.Step(*this, Seconds);
	if (MapOnHisBack && MapOnHisBack->IsVisible() && Looks.HasTakenTheMap())
	{
		MapOnHisBack->SetVisibility(false);
	}
	if (bFights)
	{
		FightSeconds += Seconds;
		SecondsToNextSquad -= Seconds;
		if (SecondsToNextSquad <= 0.0f)
		{
			// EVERY FORTY SECONDS, whether one came or not: with two standing nobody comes this time.
			SecondsToNextSquad += Orders::SecondsBetweenSquads;
			CallASquad();
		}
	}
	bMayOrderForward = MayOrderForward();
}

// ---------------------------------------------------------------------------
// The signal shot
// ---------------------------------------------------------------------------

void ACataclysmSiegeCommanderCharacter::FireTheSignal(AActor* Target)
{
	const AActor* const Who = WhoHisOrdersAreFor(Target);
	if (!Who)
	{
		return;
	}
	const TArray<FVector2D> Places = Orders::ShellPlaces(Ground(), FVector2D(GetActorLocation()), FVector2D(Who->GetActorLocation()));
	for (int32 Index = 0; Index < Places.Num(); ++Index)
	{
		FShell Shell;
		Shell.At = Places[Index];
		Shell.LandsInSeconds = Orders::ShellLandsAfter(Index);
		Shell.Marker = ACataclysmTelegraphMarker::ShowCircle(this, FVector(Shell.At, FloorZ()), Orders::ShellRadiusCm, Shell.LandsInSeconds + CommanderMarkOutlivesSeconds);
		Shells.Add(Shell);
	}
	if (!Places.IsEmpty())
	{
		Looks.FireTheSignal(*this, FVector(Places[0], FloorZ()));
	}
	UE_LOG(LogCataclysm, Log, TEXT("The Siege Commander's signal calls down %d shells."), Places.Num());
}

void ACataclysmSiegeCommanderCharacter::LandShells(float Seconds)
{
	for (int32 Index = 0; Index < Shells.Num();)
	{
		Shells[Index].LandsInSeconds -= Seconds;
		if (!Shells[Index].bIsSeen && Shells[Index].LandsInSeconds <= FCataclysmCommanderLooks::ShellIsSeenSeconds)
		{
			Shells[Index].bIsSeen = true;
			Looks.ShellFalls(*this, FVector(Shells[Index].At, FloorZ()));
		}
		if (Shells[Index].LandsInSeconds > UE_KINDA_SMALL_NUMBER)
		{
			++Index;
			continue;
		}
		FShell Landed = Shells[Index];
		Shells.RemoveAt(Index);
		CommanderTakeAway(Landed.Marker);
		// WHAT HE ORDERED STRIKES FROM `Tick`, outside his brain's attack: in its own, so that no blow draws the general burst beside it.
		const FCataclysmEnemyVisuals::FScopedAttack Its(this, TEXT("Shell"), EffectsRow());
		Looks.ShellStrikes(*this, FVector(Landed.At, FloorZ()));
		const FGameplayTagContainer HitTags = UCataclysmSkillShapes::TagsFromCell(CommanderAreaTags);
		for (AActor* One : UCataclysmTargeting::FindEnemiesInSphere(GetWorld(), this, FVector(Landed.At, FloorZ() + CommanderStruckFromCm), Orders::ShellRadiusCm))
		{
			UCataclysmSkillEffects::ApplyHit(this, One, Orders::ShellDamagePercent, HitTags);
		}
	}
}

// ---------------------------------------------------------------------------
// Forward: the line of shields
// ---------------------------------------------------------------------------

int32 ACataclysmSiegeCommanderCharacter::LeftOfTheLastLine() const
{
	int32 Left = 0;
	for (const TWeakObjectPtr<ACataclysmShieldbearerCharacter>& Shield : Line.Shields)
	{
		// ONE THE PLAYER TOOK FIGHTS FOR THEM NOW.
		Left += CommanderIsAlive(Shield.Get()) && !UCataclysmTargeting::IsHostileTo(Shield.Get(), this) ? 1 : 0;
	}
	return Left;
}

int32 ACataclysmSiegeCommanderCharacter::CalledSoldiersAlive() const
{
	int32 Alive = 0;
	for (TActorIterator<ACataclysmEnemyCharacter> It(GetWorld()); It; ++It)
	{
		Alive += It->bCalledOntoTheFloor && CommanderIsAlive(*It) && !UCataclysmTargeting::IsHostileTo(*It, this) ? 1 : 0;
	}
	return Alive;
}

bool ACataclysmSiegeCommanderCharacter::MayOrderForward() const
{
	if (Line.bIsOut || !Strips.IsEmpty() || FightSeconds < Orders::FirstForwardAfterSeconds || LeftOfTheLastLine() > Orders::MostLeftOfTheLastLine
		|| CalledSoldiersAlive() + Orders::ShieldsInTheLine > Orders::MostCalled)
	{
		return false;
	}
	const ACataclysmEnemyController* const Brain = Cast<ACataclysmEnemyController>(GetController());
	const AActor* const Who = WhoHisOrdersAreFor(Brain ? Brain->CurrentTarget.Get() : nullptr);
	return Who && Ground().StripOf(FVector2D(Who->GetActorLocation())) != INDEX_NONE;
}

void ACataclysmSiegeCommanderCharacter::SendTheLine(AActor* Target)
{
	ACataclysmDungeonGameMode* const Floor = ACataclysmDungeonGameMode::InWorld(GetWorld());
	const AActor* const Who = WhoHisOrdersAreFor(Target);
	const FCataclysmCommanderGround Here = Ground();
	// THE STRIP THE PLAYER STANDS IN as his arm comes down.
	const int32 Strip = Who ? Here.StripOf(FVector2D(Who->GetActorLocation())) : INDEX_NONE;
	// NEVER WITH THE GREAT WEAPON, in either order: two strips struck at once may leave no way out.
	if (!Floor || Strip == INDEX_NONE || Line.bIsOut || !Strips.IsEmpty())
	{
		return;
	}
	Line = FLine();
	Line.bIsOut = true;
	Line.Strip = Strip;
	Line.SetsOutInSeconds = Orders::ForwardWarningSeconds;
	Line.X = Orders::LineBegins(Here);
	Line.Places = Orders::ShieldPlaces(Here, Strip);
	for (const double Y : Line.Places)
	{
		ACataclysmShieldbearerCharacter* const Shield = Cast<ACataclysmShieldbearerCharacter>(
			Floor->CallASoldier(ECataclysmDungeonCreature::Shieldbearer, FVector(Line.X, Y, FloorZ()), INDEX_NONE));
		if (Shield)
		{
			Shield->JoinALine();
		}
		Line.Shields.Add(Shield);
	}
	Line.Marker = ACataclysmTelegraphMarker::ShowLine(this, FVector(Here.High.X, Here.MiddleOf(Strip), FloorZ()), FVector(Here.Low.X, Here.MiddleOf(Strip), FloorZ()),
		static_cast<float>(0.5 * Here.StripWideCm()), Orders::ForwardWarningSeconds + CommanderMarkOutlivesSeconds);
	++LinesSent;
	UE_LOG(LogCataclysm, Log, TEXT("The Siege Commander sends a line of %d shields down strip %d."), LeftOfTheLastLine(), Strip + 1);
}

void ACataclysmSiegeCommanderCharacter::StepTheLine(float Seconds)
{
	if (!Line.bIsOut)
	{
		return;
	}
	const bool bWalked = Line.SetsOutInSeconds <= 0.0f;
	const float Walks = FMath::Max(0.0f, Seconds - FMath::Max(0.0f, Line.SetsOutInSeconds));
	Line.SetsOutInSeconds -= Seconds;
	if (!bWalked && Walks > 0.0f)
	{
		CommanderTakeAway(Line.Marker);
	}
	const FCataclysmCommanderGround Here = Ground();
	Line.X = FMath::Max(Orders::LineEnds(Here), Line.X - Walks * Orders::LineSpeedCmPerSecond);
	const FVector BeforeIt(Line.X, Here.MiddleOf(Line.Strip), FloorZ());
	if (!bWalked && Walks > 0.0f)
	{
		Looks.LineSetsOut(*this, BeforeIt);
	}
	Looks.LineGoesOn(BeforeIt);

	// THE LIVING KEEP THEIR PLACES, and where one fell is a gap.
	TArray<FVector2D> Living;
	TArray<ACataclysmShieldbearerCharacter*> Walking;
	for (int32 Index = 0; Index < Line.Shields.Num(); ++Index)
	{
		ACataclysmShieldbearerCharacter* const Shield = Line.Shields[Index].Get();
		if (!CommanderIsAlive(Shield) || !Shield->IsInALine())
		{
			continue;
		}
		if (UCataclysmTargeting::IsHostileTo(Shield, this))
		{
			// ONE THE PLAYER TOOK walks with them no longer.
			Shield->LeaveTheLine();
			continue;
		}
		Living.Add(FVector2D(Line.X, Line.Places[Index]));
		Walking.Add(Shield);
	}
	for (TPair<TWeakObjectPtr<AActor>, float>& Pushed : Line.SecondsToNextPush)
	{
		Pushed.Value -= Seconds;
	}
	const FVector Middle(Line.X, Here.MiddleOf(Line.Strip), FloorZ() + CommanderStruckFromCm);
	const TArray<AActor*> Near = Living.IsEmpty() ? TArray<AActor*>() : UCataclysmTargeting::FindEnemiesInSphere(GetWorld(), this, Middle, static_cast<float>(0.75 * Here.StripWideCm()));
	if (Walks > 0.0f)
	{
		const FGameplayTagContainer HitTags = UCataclysmSkillShapes::TagsFromCell(CommanderAreaTags);
		for (AActor* One : Near)
		{
			if (CommanderSparesIt(One))
			{
				continue;
			}
			if (!Orders::LineTouches(Living, ACataclysmShieldbearerCharacter::ShieldbearerCapsuleRadius, FVector2D(One->GetActorLocation()), One->GetSimpleCollisionRadius()))
			{
				continue;
			}
			if (!Line.Struck.Contains(One))
			{
				Line.Struck.Add(One);
				const FCataclysmEnemyVisuals::FScopedAttack Its(this, TEXT("Line"), EffectsRow());
				FCataclysmEnemyVisuals::PlayStrike(*this, TEXT("Line"), One->GetActorLocation(), 0.0f, One);
				UCataclysmSkillEffects::ApplyHit(this, One, Orders::ForwardDamagePercent, HitTags);
			}
			float& Wait = Line.SecondsToNextPush.FindOrAdd(One, 0.0f);
			if (Wait <= 0.0f)
			{
				Wait = Orders::SecondsBetweenPushes;
				// DOWN THE STRIP, and as far each time: the pushes of one line are one push, so the halving of repeated ones is not asked.
				const FVector At = One->GetActorLocation();
				UCataclysmSkillEffects::ApplyKnockbackFrom(this, One, At + FVector(100.0, 0.0, 0.0), Orders::LinePushCm, nullptr, /*bOutsideTheHalving=*/true);
			}
		}
	}
	// WHO COULD NOT BE PUSHED FAR ENOUGH is not walked through: the shield that would stand in them stays where it is and is an
	// ordinary soldier from here on. The others walk on.
	int32 Walk = 0;
	for (int32 Index = 0; Index < Walking.Num(); ++Index)
	{
		const bool bStandsInSomebody = Near.ContainsByPredicate([&](const AActor* One)
		{
			return IsValid(One) && !UCataclysmSkillEffects::IsDead(One) && !CommanderSparesIt(One)
				&& FVector2D::Distance(FVector2D(One->GetActorLocation()), Living[Index])
					< ACataclysmShieldbearerCharacter::ShieldbearerCapsuleRadius + One->GetSimpleCollisionRadius() - Orders::MayTouchCm;
		});
		if (bStandsInSomebody)
		{
			Walking[Index]->LeaveTheLine();
			continue;
		}
		Walking[Index]->WalkInTheLine(FVector(Living[Index], FloorZ()), Walks > 0.0f ? Orders::LineSpeedCmPerSecond : 0.0f);
		++Walk;
	}
	if (Walk == 0 || Line.X <= Orders::LineEnds(Here) + UE_KINDA_SMALL_NUMBER)
	{
		LineComesApart();
	}
}

void ACataclysmSiegeCommanderCharacter::LineComesApart()
{
	CommanderTakeAway(Line.Marker);
	Looks.LineEnds();
	for (const TWeakObjectPtr<ACataclysmShieldbearerCharacter>& Shield : Line.Shields)
	{
		if (Shield.IsValid())
		{
			Shield->LeaveTheLine();
		}
	}
	// WHO WAS IN IT IS KEPT: no new line while more than three of them live.
	Line.bIsOut = false;
}

// ---------------------------------------------------------------------------
// The great weapon
// ---------------------------------------------------------------------------

void ACataclysmSiegeCommanderCharacter::CallTheGreatWeapon()
{
	if (!Strips.IsEmpty() || Line.bIsOut)
	{
		return;
	}
	if (Draws.GetInitialSeed() == 0)
	{
		Draws.GenerateNewSeed();
	}
	LastOrderOfStrips = Orders::OrderOfTheStrips(Draws, LastOrderOfStrips);
	const FCataclysmCommanderGround Here = Ground();
	for (int32 Turn = 0; Turn < LastOrderOfStrips.Num(); ++Turn)
	{
		FStripToStrike One;
		One.Strip = LastOrderOfStrips[Turn];
		One.Turn = Turn;
		One.StruckInSeconds = Orders::StripStruckAfter(Turn);
		One.Marker = ACataclysmTelegraphMarker::ShowLine(this, FVector(Here.High.X, Here.MiddleOf(One.Strip), FloorZ()), FVector(Here.Low.X, Here.MiddleOf(One.Strip), FloorZ()),
			static_cast<float>(0.5 * Here.StripWideCm()), One.StruckInSeconds + CommanderMarkOutlivesSeconds);
		Strips.Add(One);
		Looks.RaiseThePoles(*this, Here, FloorZ(), One.Strip, Turn + 1);
	}
	FillTheStrips();
	UE_LOG(LogCataclysm, Log, TEXT("The great weapon will strike strip %d, then %d, then %d."), LastOrderOfStrips[0] + 1, LastOrderOfStrips[1] + 1, LastOrderOfStrips[2] + 1);
}

void ACataclysmSiegeCommanderCharacter::FillTheStrips()
{
	for (int32 Index = 0; Index < Strips.Num(); ++Index)
	{
		if (ACataclysmTelegraphMarker* const Marker = Strips[Index].Marker.Get())
		{
			Marker->FillAtShare(StripFill[FMath::Min(Index, 2)]);
		}
	}
}

void ACataclysmSiegeCommanderCharacter::StrikeStrips(float Seconds)
{
	for (int32 Index = 0; Index < Strips.Num();)
	{
		Strips[Index].StruckInSeconds -= Seconds;
		if (!Strips[Index].bWeaponHasFired && Strips[Index].StruckInSeconds <= FCataclysmCommanderLooks::WeaponFiresBeforeSeconds)
		{
			Strips[Index].bWeaponHasFired = true;
			Looks.WeaponFires(*this, Ground(), FloorZ());
		}
		if (Strips[Index].StruckInSeconds > UE_KINDA_SMALL_NUMBER)
		{
			++Index;
			continue;
		}
		FStripToStrike Struck = Strips[Index];
		Strips.RemoveAt(Index);
		CommanderTakeAway(Struck.Marker);
		const FCataclysmEnemyVisuals::FScopedAttack Its(this, TEXT("Strip"), EffectsRow());
		Looks.StripGoesUp(*this, Ground(), FloorZ(), Struck.Strip);
		FillTheStrips();
		StrikeAStrip(Struck.Strip);
	}
}

void ACataclysmSiegeCommanderCharacter::StrikeAStrip(int32 Strip)
{
	const FCataclysmCommanderGround Here = Ground();
	const auto LiesInIt = [&Here, Strip](const AActor* Who) { return Here.StripOf(FVector2D(Who->GetActorLocation())) == Strip; };
	const FVector Middle(0.5 * (Here.Low.X + Here.High.X), Here.MiddleOf(Strip), FloorZ() + CommanderStruckFromCm);
	const FGameplayTagContainer HitTags = UCataclysmSkillShapes::TagsFromCell(CommanderAreaTags);
	for (AActor* One : UCataclysmTargeting::FindEnemiesInSphere(GetWorld(), this, Middle, static_cast<float>(0.55 * (Here.High.X - Here.Low.X))))
	{
		if (LiesInIt(One) && !CommanderSparesIt(One))
		{
			UCataclysmSkillEffects::ApplyHit(this, One, Orders::StripDamagePercent, HitTags);
		}
	}
	// AND HIS OWN SOLDIERS DIE IN IT, all of them, for nothing: no experience and no loot. NOT HE: he knows where it strikes.
	TArray<ACataclysmEnemyCharacter*> Killed;
	for (TActorIterator<ACataclysmEnemyCharacter> It(GetWorld()); It; ++It)
	{
		if (*It != this && CommanderIsAlive(*It) && It->IsA<ACataclysmWarCreatureCharacter>() && !It->bCannotBeHurt && !UCataclysmSkillEffects::IsBeingMarkedDead(*It)
			&& !UCataclysmTargeting::IsHostileTo(*It, this) && LiesInIt(*It))
		{
			Killed.Add(*It);
		}
	}
	for (ACataclysmEnemyCharacter* Soldier : Killed)
	{
		Soldier->bDiesUnpaid = true;
		// NOBODY'S KILL: one the player had struck last is not theirs.
		if (UCataclysmAbilitySystemComponent* const Its = Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Soldier)))
		{
			Its->RecordLastBlow(FCataclysmLastBlow());
		}
		Soldier->HandleDeath();
	}
	UE_LOG(LogCataclysm, Log, TEXT("The great weapon struck strip %d and killed %d of his own."), Strip + 1, Killed.Num());
}

// ---------------------------------------------------------------------------
// Squads
// ---------------------------------------------------------------------------

TArray<ACataclysmSiegeCommanderCharacter::FSquad> ACataclysmSiegeCommanderCharacter::SquadsStanding() const
{
	TArray<FSquad> Squads;
	TArray<int32> Members;
	for (TActorIterator<ACataclysmWarCreatureCharacter> It(GetWorld()); It; ++It)
	{
		if (*It == this || It->PackGroup == INDEX_NONE || !CommanderIsAlive(*It) || UCataclysmTargeting::IsHostileTo(*It, this))
		{
			continue;
		}
		int32 Which = Squads.IndexOfByPredicate([&It](const FSquad& One) { return One.Group == It->PackGroup; });
		if (Which == INDEX_NONE)
		{
			Which = Squads.AddDefaulted();
			Members.Add(0);
			Squads[Which].Group = It->PackGroup;
		}
		Squads[Which].bShields |= It->IsA<ACataclysmShieldbearerCharacter>() || It->SquadKind() == ECataclysmDungeonCreature::Centurion;
		Squads[Which].Middle += FVector2D(It->GetActorLocation());
		++Members[Which];
	}
	for (int32 Which = 0; Which < Squads.Num(); ++Which)
	{
		Squads[Which].Middle /= Members[Which];
	}
	return Squads;
}

bool ACataclysmSiegeCommanderCharacter::CallASquad()
{
	using EKind = ECataclysmDungeonCreature;
	ACataclysmDungeonGameMode* const Floor = ACataclysmDungeonGameMode::InWorld(GetWorld());
	const TArray<FSquad> Standing = SquadsStanding();
	const bool bShieldsStand = Standing.ContainsByPredicate([](const FSquad& One) { return One.bShields; });
	const TArray<EKind> Who = bShieldsStand ? FCataclysmCommandersField::ShooterSquad() : FCataclysmCommandersField::ShieldSquad();
	if (!Floor || Standing.Num() >= Orders::MostSquads || CalledSoldiersAlive() + Who.Num() > Orders::MostCalled)
	{
		return false;
	}
	// OVER THE TRENCH AT THE FAR END, in the strip he stands in.
	const FCataclysmCommanderGround Here = Ground();
	const int32 Strip = FMath::Max(0, Here.StripOf(Here.HeldInside(FVector2D(GetActorLocation()), 1.0)));
	const int32 Group = Floor->NextSquadsGroup();
	constexpr double ApartCm = 180.0, InsideCm = 220.0;
	int32 Came = 0;
	for (int32 One = 0; One < Who.Num(); ++One)
	{
		const double Aside = (One - 0.5 * (Who.Num() - 1)) * ApartCm;
		Came += Floor->CallASoldier(Who[One], FVector(Here.High.X - InsideCm, Here.MiddleOf(Strip) + Aside, FloorZ()), Group) ? 1 : 0;
	}
	SquadsCalled += Came > 0 ? 1 : 0;
	UE_LOG(LogCataclysm, Log, TEXT("The Siege Commander calls a squad of %s: %d came."), bShieldsStand ? TEXT("shooters") : TEXT("shields"), Came);
	return Came > 0;
}

// ---------------------------------------------------------------------------
// His death
// ---------------------------------------------------------------------------

void ACataclysmSiegeCommanderCharacter::CallEverythingOff()
{
	// THE SHOT IN THE AIR TOO.
	if (IsValid(LastPistolShot))
	{
		LastPistolShot->Destroy();
	}
	LastPistolShot = nullptr;
	for (FShell& Shell : Shells)
	{
		CommanderTakeAway(Shell.Marker);
	}
	Shells.Reset();
	for (FStripToStrike& Strip : Strips)
	{
		CommanderTakeAway(Strip.Marker);
	}
	Strips.Reset();
	if (Line.bIsOut)
	{
		LineComesApart();
	}
	Looks.End();
}

void ACataclysmSiegeCommanderCharacter::HandleDeath()
{
	// BEFORE HIS DEATH'S OWN RULES, so nothing of his lands after it. His soldiers stay and fight on.
	CallEverythingOff();
	Super::HandleDeath();
}

void ACataclysmSiegeCommanderCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	CallEverythingOff();
	Super::EndPlay(EndPlayReason);
}
