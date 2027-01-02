// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmPlayerCharacter.h"
#include "AbilitySystem/CataclysmEmptyHand.h"
#include "Character/CataclysmClingingVoidlings.h"
#include "Character/CataclysmCreatureAnimInstance.h"
// For the one sentence every way of leaving a walk early is refused with. Issue #2733 slice 3.
#include "Interface/CataclysmCityScreenLayout.h"
#include "Interface/CataclysmEmpireMapLayout.h"
#include "Interface/CataclysmSkillBar.h"
#include "Interface/CataclysmWalkFromTheScreen.h"

#include "Cataclysm.h"
#include "Character/CataclysmPlayerBuild.h"
#include "Character/CataclysmPlayerFigure.h"
#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmBasicAttack.h"
#include "AbilitySystem/CataclysmMadnessSpread.h"
#include "AbilitySystem/CataclysmMovement.h"
#include "AbilitySystem/CataclysmFollowThrough.h"
#include "AbilitySystem/CataclysmSkillMovements.h"
#include "AbilitySystem/CataclysmTriggeredSkill.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmCombatEvents.h"
// For the Cataclysm.ShowDebuffs console command. Issue #962.
#include "AbilitySystem/CataclysmDebuffs.h"
// For the Cataclysm.ShowFervour console command. Issue #954.
#include "AbilitySystem/CataclysmFervour.h"
// For the Berserker's Fervour on a critical strike. Slice C of plan_death_and_war.md, 2026-11-24.
#include "AbilitySystem/CataclysmWarFervour.h"
#include "AbilitySystem/CataclysmBerserkerStates.h"
// For the Cataclysm.ShowDebt console command. Issue #1100.
#include "AbilitySystem/CataclysmHealthDebt.h"
#include "AbilitySystem/CataclysmLowHealthRelief.h"
// For a weapon left standing in the ground, whose hands are drawn empty.
// Issue #1141.
#include "AbilitySystem/CataclysmPlantedWeapon.h"
// For the potion heal paid on each step, and its step length. Issue #806.
#include "AbilitySystem/CataclysmPotions.h"
#include "AbilitySystem/CataclysmRegeneration.h"
#include "AbilitySystem/CataclysmRemains.h"
#include "AbilitySystem/CataclysmRisenImps.h"
// For who commands a killer, so The Swarm hears a kill by one of this
// character's minions. The demonic tree rework of 2026-11-24.
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmNecromancerArmy.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
// The Shadow's Afterimage and Shadow Clone, the Death line's finishing slice E (2026-11-26).
#include "AbilitySystem/CataclysmShadowImages.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmSwingBand.h"
// For the Cataclysm.ShowStacks console command. Issue #1002.
#include "AbilitySystem/CataclysmStacks.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
// For when the swing this clip is about to play actually connects. Issue #1133.
#include "AbilitySystem/CataclysmSwingTiming.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
// For the slain enemy's maximum health, which the kill event carries.
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Player/CataclysmPlayLoopLog.h"
#include "Character/CataclysmCharacterCreation.h"
#include "Data/CataclysmCityUpgradeMapping.h"
#include "Player/CataclysmCityUpgradePurchase.h"
#include "Player/CataclysmDungeonBribe.h"
#include "Data/CataclysmDataRows.h"
#include "Character/CataclysmPassivePoints.h"
#include "Character/CataclysmPassiveTree.h"
#include "Character/CataclysmPlayerClassStats.h"
#include "Character/CataclysmExperience.h"
#include "Dungeon/CataclysmDoubleWarning.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmCombatSummary.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Player/CataclysmGameInstance.h"
#include "Player/CataclysmPlayerController.h"
#include "Player/CataclysmPlayerState.h"
#include "Animation/AnimInstance.h"
// For reading an active effect back to find who applied it. Issue #1515.
#include "GameplayEffect.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Camera/CameraComponent.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmEnemyDeath.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DataTable.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Items/CataclysmWeaponMeshes.h"
#include "Items/CataclysmWhipRope.h"
#include "Items/CataclysmDroppedItem.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "AbilitySystem/CataclysmAllResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmDamageCalculation.h"
#include "Player/CataclysmGameMode.h"
#include "Items/CataclysmItem.h"
#include "Items/CataclysmInventoryComponent.h"
// Cataclysm.GrantGem, issue #46 slice G4.
#include "Items/CataclysmGems.h"
// Cataclysm.GrantMaterial, issue #46 slice G9.
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmWearing.h"
#include "Items/CataclysmWeaponSlotsComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/SpringArmComponent.h"
#include "TimerManager.h"
#include "UObject/SoftObjectPath.h"
#include "Save/CataclysmKeptCampaign.h"
#include "Save/CataclysmSaveWriter.h"
// For Reaper's Embrace's ten-piece: a minion's own blow does not cull, and a kill spawns a minion. Ruled 2026-10-19.
#include "AbilitySystem/CataclysmMinion.h"
#include "Misc/ScopeExit.h"
#include "AbilitySystem/CataclysmHordeAscendant.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "Empire/CataclysmSeedMix.h"

namespace
{
	/** Half-height and radius of the collision capsule, in centimetres. */
	constexpr float CapsuleRadius = 42.0f;
	constexpr float CapsuleHalfHeight = 96.0f;

	/**
	 * Whether a death announcement is an ENEMY'S death, as "an enemy dies near
	 * you" means it.
	 *
	 * ONE DEFINITION FOR TWO RULES, so they cannot disagree about a minion: the
	 * worn rows' `nearby_death`, ruled 2026-09-16 under issue #1815, and Fed by
	 * the Fallen, ruled 2026-09-17 under issue #1515. A summoner's own minion
	 * dying beside it is announced exactly as an enemy's death is, and is not
	 * one.
	 *
	 * `UCataclysmTeams::AttitudeBetween` AND NOT `UCataclysmTargeting::IsHostileTo`,
	 * which answers false for every dead character -- and a death is announced
	 * after the victim is marked dead, so that one would refuse every death.
	 */
	bool IsAnEnemysDeath(const AActor* Listener, const FCataclysmDeathNotice& Notice)
	{
		return Notice.Victim && Notice.Victim != Listener
			&& UCataclysmTeams::AttitudeBetween(Listener, Notice.Victim)
				== ETeamAttitude::Hostile;
	}
}

float ACataclysmPlayerCharacter::CapsuleRadiusCm()
{
	return CapsuleRadius;
}

const TCHAR* ACataclysmPlayerCharacter::MovementSpeedReductionSuppressedStat =
	TEXT("movement_speed_reduction_suppressed");

const TCHAR* ACataclysmPlayerCharacter::BodyMeshPath =
	TEXT("/Game/Characters/Mannequins/Meshes/"
		 "SKM_Manny_Simple.SKM_Manny_Simple");

const TCHAR* ACataclysmPlayerCharacter::AnimationBlueprintPath =
	// OUR COPY OF `ABP_Unarmed`, in which the legs walk on while a clip plays above the hips. Made by
	// `tools/generate_player_animation.py`, 2026-12-22. What comments here say of `ABP_Unarmed`'s walk holds for it too.
	TEXT("/Game/Characters/Mannequins/Anims/Unarmed/"
		 "ABP_Player.ABP_Player_C");

const TCHAR* ACataclysmPlayerCharacter::AttackAnimationFolder =
	TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack");

// THREE OF THE FOUR THE ENGINE SHIPS, AND THE ORDER IS THE CYCLE. See the
// header for why MM_ChargedAttack is not among them.
const TCHAR* ACataclysmPlayerCharacter::AttackAnimationNames[3] = {
	TEXT("MM_Attack_01"),
	TEXT("MM_Attack_02"),
	TEXT("MM_Attack_03"),
};

const FName ACataclysmPlayerCharacter::AttackSlotName = TEXT("DefaultSlot");
const FName ACataclysmPlayerCharacter::LeftHandSlotName = TEXT("LeftHandSlot");

const TCHAR* ACataclysmPlayerCharacter::DeathAnimationFolder =
	TEXT("/Game/Characters/Mannequins/Anims/Death");

// ALL SIX, AND THE ORDER IS THE DRAW. `UCataclysmEnemyDeath::ClipToPlay` picks
// an index into this array, so reordering these changes which clip a given
// death plays. There is no reason to prefer one over another: nothing carries
// the direction a killing blow came from, which is what would let the front,
// back, left and right clips be chosen rather than drawn.
const TCHAR* ACataclysmPlayerCharacter::DeathAnimationNames[6] = {
	TEXT("MM_Death_Front_01"),
	TEXT("MM_Death_Front_02"),
	TEXT("MM_Death_Front_03"),
	TEXT("MM_Death_Back_01"),
	TEXT("MM_Death_Left_01"),
	TEXT("MM_Death_Right_01"),
};

ACataclysmPlayerCharacter::ACataclysmPlayerCharacter()
{
	// The base class turns ticking off, because most characters have nothing to
	// do every frame. This one eases the camera toward a new distance after the
	// wheel moves. Ticking starts disabled and is switched on only while that
	// glide is running, so a character nobody is zooming costs nothing.
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	// A second player in a co-operative session is this same class, so both are
	// on the Players side and neither is a legal target for the other's skills.
	TeamId = UCataclysmTeams::IdFor(ECataclysmTeam::Players);

	GetCapsuleComponent()->InitCapsuleSize(CapsuleRadius, CapsuleHalfHeight);

	// The character faces where it is going, not where the camera points. A
	// top-down game has no independent aim direction to keep the body aligned
	// with, and letting the controller drive yaw would make the character spin
	// with the mouse rather than turn toward its destination.
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->bOrientRotationToMovement = true;
	Movement->RotationRate = FRotator(0.0f, 640.0f, 0.0f);

	// A CLICKED WALK IS DRIVEN BY ACCELERATION, SO IT PLAYS THE RUN. Issue #1174.
	// Every click-to-move order goes through `SimpleMoveToLocation`, and the path
	// following component it starts moves a character in one of two ways. With
	// this false, the engine's default, it hands the movement component a
	// velocity (`RequestDirectMove`) and the component's acceleration stays at
	// zero; with it true it hands over a direction as movement input
	// (`RequestPathMove`), exactly as holding the button does. `ABP_Unarmed` sets
	// `ShouldMove` from `GroundSpeed > 0.01 AND GetCurrentAcceleration != 0`, so a
	// clicked walk played the idle pose while it travelled -- the "slides there"
	// the project owner reported.
	//
	// THE TURN WAS NEVER PART OF IT, whatever the issue guessed.
	// `bOrientRotationToMovement`, set above, turns toward the acceleration and,
	// when there is none, toward the path follower's requested velocity
	// (`UCharacterMovementComponent::ComputeOrientToMovementRotation`), so a
	// clicked walk faced its path either way. The navigation test measures both.
	//
	// HERE, ON THE PLAYER'S OWN COMPONENT, AND NOT IN THE ANIMATION BLUEPRINT.
	// Changing `ShouldMove` to ground speed alone would change braking for every
	// character that reads the shared asset, and would be lost by anyone
	// re-copying it from the engine's template.
	//
	// WHAT ELSE IT CHANGES. The end of a walk: the path follower calls a walk
	// finished about 50 cm short of the point -- a tenth of the agent's radius
	// plus 1.1 times it, for this 42 cm capsule -- and then lets go, and the
	// character brakes as it does when a held key is released, over about
	// 15 cm, instead of being stopped dead where the follower finished
	// (`ShouldStopMovementOnPathFinished` is false for a walk driven by
	// acceleration). The follower's own easing, over speed squared over twice
	// `BrakingDecelerationWalking` -- about 39 cm at 400 cm/s
	// (`GetPathFollowingBrakingDistance`) -- would begin nearer the point than
	// that, so it never starts. Read in the engine source on 2026-11-02, and
	// the 15 cm worked out from its default friction and braking, not
	// measured. Shoulder Through now fires on a clicked walk,
	// which is the "ordinary walking" its ruling of 2026-09-25 names; a walk to a
	// clicked enemy is still excluded by the controller's `PendingAttack` test.
	// A charge is unaffected: `PawnCannotWalk` stops every path while one runs.
	Movement->GetNavMovementProperties()->bUseAccelerationForPaths = true;

	// Movement is confined to the horizontal plane. Dungeon floors are flat and
	// this keeps a click on a wall from pushing the character upward.
	Movement->bConstrainToPlane = true;
	Movement->bSnapToPlaneAtStart = true;

	// A DESIGNED SPEED RATHER THAN THE ENGINE'S 600. Without this line the
	// player moved at UCharacterMovementComponent's own default and no figure
	// from game/Data/ClassStats.csv reached the game at all -- issue #391.
	//
	// THE STARTING POINT, NOT THE ANSWER. The ability system lives on the player
	// state and does not exist yet here, so this is what the pawn walks at until
	// InitAbilityActorInfo hands it over to the MovementSpeed attribute.
	Movement->MaxWalkSpeed = DefaultWalkSpeedCmPerSecond;

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);

	// Absolute rotation: the arm keeps its world angle while the character turns
	// underneath it. Without this the whole view swings every time the character
	// changes direction.
	CameraBoom->SetUsingAbsoluteRotation(true);
	CameraBoom->TargetArmLength = 800.0f;
	CameraBoom->SetRelativeRotation(FRotator(-60.0f, 0.0f, 0.0f));

	// No collision test. The arm would otherwise pull the camera in whenever
	// scenery passed between it and the character, which in a dungeon corridor
	// is most of the time.
	CameraBoom->bDoCollisionTest = false;

	TopDownCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("TopDownCamera"));
	TopDownCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	TopDownCamera->bUsePawnControlRotation = false;

	// The arm length and the sixty degree pitch are a starting point taken from
	// Unreal's own top-down template, not a tuned choice. They are expected to
	// change once there is art and a real sense of scale.

	WeaponSlots = CreateDefaultSubobject<UCataclysmWeaponSlotsComponent>(TEXT("WeaponSlots"));

	// WHAT THE CHARACTER CARRIES: a bag of 20 by 12 cells, empty until something picks a drop up.
	Inventory = CreateDefaultSubobject<UCataclysmInventoryComponent>(TEXT("Inventory"));

	// WHAT THE CHARACTER IS WEARING. Issue #828. Empty until something is
	// equipped, which is the state every character was permanently in before.
	Equipment = CreateDefaultSubobject<UCataclysmEquipmentComponent>(TEXT("Equipment"));

	ClingingVoidlings = CreateDefaultSubobject<UCataclysmClingingVoidlings>(TEXT("ClingingVoidlings"));

	// THE BODY IS PUT ON AFTER CONSTRUCTION, NOT HERE. Issue #1124. What used to
	// be here was a cylinder and a cone from /Engine/BasicShapes, found with
	// ConstructorHelpers because they are engine content and cost nothing to
	// reference. The Mannequin is project content and is loaded by path instead,
	// so that the class default object built during module startup does not drag
	// a 15 MB skeletal mesh in with it. In a game world PreRegisterAllComponents
	// puts the model on, and ResolveBody does the rest in BeginPlay.
	//
	// THE MESH COMPONENT ITSELF ALREADY EXISTS. `ACharacter` creates one in its
	// own constructor and `GetMesh()` returns it; nothing here has to make one.
	// It is empty until the model is put on.

	// WHAT IS HELD IN EACH HAND. Issue #1125. Empty until something is
	// equipped, and attached to the mesh's hand sockets rather than to the
	// capsule so that they follow the animation instead of floating beside it.
	//
	// ATTACHED IN THE CONSTRUCTOR AND FILLED LATER. Naming a socket here is safe
	// because nothing asks for it yet. It is asked for when these two register,
	// and in a game world PreRegisterAllComponents has put the model on by then:
	// a mesh with no model cannot answer, and the engine warns each time it is
	// asked. Issue #1542.
	//
	// THROUGH `MakeHand`, which the creatures that copy a player use too. Issue #2806.
	RightHandWeapon = MakeHand(this, TEXT("RightHandWeapon"), UCataclysmWeaponMeshes::RightHandSocket);
	LeftHandWeapon = MakeHand(this, TEXT("LeftHandWeapon"), UCataclysmWeaponMeshes::LeftHandSocket);
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(SwingBands); ++Index)
	{
		SwingBands[Index] = CreateDefaultSubobject<UCataclysmSwingBandComponent>(FName(*FString::Printf(TEXT("SwingBand%d"), Index)));
		SwingBands[Index]->SetupAttachment(GetMesh());
	}
}

UStaticMeshComponent* ACataclysmPlayerCharacter::MakeHand(ACharacter* Owner, FName Name, FName Socket)
{
	UStaticMeshComponent* Hand = Owner->CreateDefaultSubobject<UStaticMeshComponent>(Name);
	Hand->SetupAttachment(Owner->GetMesh(), Socket);

	// NO COLLISION. A weapon in this game hits through the ability system rather
	// than by touching anything -- see UCataclysmStrikeTemplate -- so collision
	// here would only push the character around and catch on scenery.
	Hand->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Hand->SetGenerateOverlapEvents(false);
	return Hand;
}

void ACataclysmPlayerCharacter::WeaponsInHands(const UCataclysmEquipmentComponent* FromEquipment,
											   const FCataclysmItem*& OutRight,
											   const FCataclysmItem*& OutLeft)
{
	OutRight = FromEquipment ? FromEquipment->EquippedAt(ECataclysmGearSlot::Weapon1) : nullptr;
	OutLeft = FromEquipment ? FromEquipment->EquippedAt(ECataclysmGearSlot::Weapon2) : nullptr;

	// ONE WEAPON WORN IS DRAWN IN THE RIGHT HAND, WHICHEVER SLOT HOLDS IT. Ruled
	// 2026-10-25. "There is no primary hand" (docs/Cataclysm_GDD_v2.md), so which
	// slot a lone weapon sits in means nothing, and `Equip` leaves a one-handed
	// weapon put on over a two-handed one in Weapon2 with Weapon1 empty. Drawing
	// it by slot showed it in the left hand alone. Two worn are drawn by slot.
	if (!OutRight && OutLeft)
	{
		OutRight = OutLeft;
		OutLeft = nullptr;
	}
}

void ACataclysmPlayerCharacter::RefreshWeaponMeshes()
{
	if (!RightHandWeapon || !LeftHandWeapon)
	{
		return;
	}

	// A WEAPON LEFT STANDING IN THE GROUND IS NOT IN A HAND. The Greatsword's
	// Buried Fire: "drive the greatsword into the ground and leave it there ...
	// you fight unarmed until you do." The item is still worn -- nothing is
	// unequipped, and what makes the character unarmed is a refusal asked in
	// `UCataclysmSkillTemplate::CanActivateAbility` -- so the ordinary path below
	// would go on drawing a greatsword the player can see is somewhere else.
	//
	// ASKED HERE RATHER THAN FLAGGED ON THE CHARACTER, which is the shape
	// `ACataclysmPlantedWeapon::HeldBy`'s other callers take. Nothing has to be
	// cleared when the sword comes back: the actor is destroyed, and its own
	// `EndPlay` calls this again to fill the hands.
	if (ACataclysmPlantedWeapon::HeldBy(this))
	{
		RightHandWeapon->SetStaticMesh(nullptr);
		LeftHandWeapon->SetStaticMesh(nullptr);
		UCataclysmWhipRopeComponent::Dress(*RightHandWeapon, NAME_None);
		UCataclysmWhipRopeComponent::Dress(*LeftHandWeapon, NAME_None);
		return;
	}

	// THE SAME DRAWING THE CREATURES THAT COPY A PLAYER USE. Issue #2806.
	FName InRightHand;
	FName InLeftHand;
	DrawWeaponsInHands(Equipment, RightHandWeapon, LeftHandWeapon, InRightHand, InLeftHand);
}

void ACataclysmPlayerCharacter::DrawWeaponsInHands(const UCataclysmEquipmentComponent* FromEquipment,
												   UStaticMeshComponent* RightHand, UStaticMeshComponent* LeftHand,
												   FName& OutRightBase, FName& OutLeftBase, const bool bAsMade)
{
	OutRightBase = NAME_None;
	OutLeftBase = NAME_None;
	if (!RightHand || !LeftHand)
	{
		return;
	}

	const UDataTable* Table = UCataclysmWeaponMeshes::LoadTable();

	// RIGHT THEN LEFT, AS `WeaponsInHands` CHOOSES THEM. A two-handed weapon sits
	// in Weapon1 and blocks Weapon2, so it draws in the right hand and the left
	// stays empty. See the header for why that is a limitation and not a
	// decision.
	const FCataclysmItem* InRightHand = nullptr;
	const FCataclysmItem* InLeftHand = nullptr;
	WeaponsInHands(FromEquipment, InRightHand, InLeftHand);
	OutRightBase = InRightHand ? InRightHand->Base : NAME_None;
	OutLeftBase = InLeftHand ? InLeftHand->Base : NAME_None;
	const TPair<const FCataclysmItem*, UStaticMeshComponent*> Hands[] = {
		{InRightHand, RightHand},
		{InLeftHand, LeftHand},
	};

	for (const TPair<const FCataclysmItem*, UStaticMeshComponent*>& Hand : Hands)
	{
		const FCataclysmItem* Worn = Hand.Key;

		if (!Worn)
		{
			// EMPTIED RATHER THAN LEFT ALONE, AND THIS IS THE HALF THAT WOULD
			// BREAK SILENTLY. Taking a weapon off has to remove it from the
			// hand, or the character goes on holding a weapon it no longer has
			// while every number says otherwise.
			Hand.Value->SetStaticMesh(nullptr);
			UCataclysmWhipRopeComponent::Dress(*Hand.Value, NAME_None);
			continue;
		}

		// SAID WHEN A BASE HAS NO ROW AT ALL, which is a different thing from a
		// base that draws nothing on purpose. tools/generate_datatables.py
		// writes a row for every weapon base -- a later base of a weapon type
		// gets its type's first base's -- and refuses only a type whose FIRST
		// base has none, so reaching this means the table on disk is older than
		// the design -- exactly the case that would otherwise look like a weapon
		// quietly failing to appear.
		if (Table && !UCataclysmWeaponMeshes::HasRowFor(Table, Worn->Base))
		{
			UE_LOG(LogCataclysm, Warning,
				TEXT("%s is worn but has no row in DT_WeaponMeshes, so nothing "
					 "is drawn for it. Every weapon base needs a row, including "
					 "the ones that draw nothing. Regenerate the table with "
					 "tools/generate_datatable_assets.py."),
				*Worn->Base.ToString());
		}

		// NOT CALLED `Mesh`. `ACharacter` has a member of that name -- the
		// character's own skeletal mesh -- and the build refuses a local that
		// hides it, which is the right call twice over here: the two are one
		// letter apart in meaning and the wrong one would compile.
		float Scale = 1.0f;
		UStaticMesh* WeaponMesh =
			UCataclysmWeaponMeshes::MeshFor(Table, Worn->Base, Scale);

		Hand.Value->SetStaticMesh(WeaponMesh);
		CataclysmPlayerFigure::KeptAs(*Hand.Value, bAsMade ? CataclysmPlayerFigure::AsMade : CataclysmPlayerFigure::ConditionOfItem(*Worn));
		// HELD BY ITS GRIP, AT ITS SCALE. The owner, 2026-11-27: "he's holding the greatsword by the tip.. instead of
		// the handle". The row says which point of the mesh is its grip; `GripFor` puts that point on the socket. Set
		// every time a mesh is drawn, so a weapon held one way cannot leave its turn on the next.
		// AS LARGE AS IT WAS MADE ON A FIGURE OF ANY HEIGHT: a body `CataclysmPlayerFigure::Dress` made taller would make the
		// weapon larger and hold it farther from the hand. Nothing changes on a body nobody dressed.
		const FTransform Grip = UCataclysmWeaponMeshes::GripFor(Table, Worn->Base, Scale, /*bInTheLeftHand=*/Hand.Value == LeftHand);
		const USkeletalMeshComponent* const Holder = Cast<USkeletalMeshComponent>(Hand.Value->GetAttachParent());
		Hand.Value->SetRelativeTransform(Holder ? CataclysmPlayerFigure::HeldAtItsOwnSize(*Holder, Grip) : Grip);
		// A WHIP'S LASH FALLS TO THE FLOOR AND DRAGS. The coil stays the hand's model and is not drawn. The owner, 2026-12-25.
		UCataclysmWhipRopeComponent::Dress(*Hand.Value, WeaponMesh ? Worn->Base : FName(NAME_None));
	}
}

bool ACataclysmPlayerCharacter::ResolveBody()
{
	USkeletalMeshComponent* MeshComponent = GetMesh();
	if (!MeshComponent)
	{
		return false;
	}

	// THE BODY, PLACED, THROUGH THE STEP THE CREATURES THAT COPY A PLAYER TAKE
	// TOO. Issue #2806.
	if (!WearTheMannequinsBody(MeshComponent, CapsuleHalfHeight))
	{
		// NOT AN ERROR, AND NOT FATAL. A checkout without the Mannequin assets
		// gets an invisible capsule that still walks, still fights and still
		// dies. Everything this class does other than being looked at is
		// unaffected, which is why this is a warning and the function returns
		// rather than refusing to start.
		UE_LOG(LogCataclysm, Warning,
			TEXT("The player's Mannequin mesh was not found at %s, so the "
				 "character will be invisible. It still walks and still "
				 "fights. See game/docs/player-source-assets.md."),
			BodyMeshPath);
		return false;
	}

	ResolveAnimationBlueprint(MeshComponent);

	// THE DEATH CLIPS, AND A NULL ENTRY IS KEPT rather than skipped: see
	// `LoadTheMannequinsDeathClips`.
	const int32 Found = LoadTheMannequinsDeathClips(DeathAnimations);

	if (Found < static_cast<int32>(UE_ARRAY_COUNT(DeathAnimationNames)))
	{
		// SAID EVEN THOUGH THE MESH LOADED, because these are separate assets
		// and one can be missing while the body is not. A character with no
		// death clip dies exactly as it did before this change: it stops, and
		// stands there until it comes back.
		UE_LOG(LogCataclysm, Warning,
			TEXT("The player found %d of %d death clips in %s. A death with no "
				 "clip stands still instead of falling."),
			Found, static_cast<int32>(UE_ARRAY_COUNT(DeathAnimationNames)),
			DeathAnimationFolder);
	}

	// THE ATTACK CLIPS. Issue #1126. Loaded here for the same reason the death
	// clips above are: once, when the body goes on, rather than on every swing.
	// A basic attack fires every two thirds of a second at a fast weapon, so
	// resolving a path each time would be a load attempt several times a second.
	//
	// THE SAME STEP THE CREATURES THAT COPY A PLAYER TAKE. Issue #2811. A null
	// entry is dropped there; see `LoadTheMannequinsAttackClips`.
	LoadTheMannequinsAttackClips(AttackAnimations);
	NextAttackAnimation = 0;

	if (AttackAnimations.Num() < UE_ARRAY_COUNT(AttackAnimationNames))
	{
		// SAID EVEN THOUGH THE MESH LOADED, for the same reason the death clip
		// warning above is. A character with no attack clip fights exactly as it
		// did before this change: damage lands and the body does not move.
		UE_LOG(LogCataclysm, Warning,
			TEXT("The player found %d of %d attack clips in %s. A skill with no "
				 "clip deals its damage without the character moving."),
			AttackAnimations.Num(),
			static_cast<int32>(UE_ARRAY_COUNT(AttackAnimationNames)),
			AttackAnimationFolder);
	}

	UE_LOG(LogCataclysm, Verbose,
		TEXT("The player character is wearing %s."), BodyMeshPath);

	return true;
}

void ACataclysmPlayerCharacter::PlayAttackAnimation()
{
	// THE SAME STEP THE CREATURES THAT COPY A PLAYER TAKE, issue #2811: the Corrupted Stalker and the Worn Residue
	// double swing through it too, so the two cannot drift. It answers nought from every path that plays nothing,
	// so this line is the whole of "cleared first" (issue #1133).
	SwingConnectsInSeconds =
		PlayTheMannequinsSwing(GetMesh(), GetAbilitySystemComponent(), AttackAnimations, NextAttackAnimation);
}

void ACataclysmPlayerCharacter::PlayAttackAnimationForSkill(const FGameplayTagContainer& SkillTags, float UseTime)
{
	SwingConnectsInSeconds = PlayTheMannequinsSwing(GetMesh(), GetAbilitySystemComponent(), AttackAnimations,
													NextAttackAnimation, &SkillTags, UseTime);
}

FString ACataclysmPlayerCharacter::WeaponTypeOf(const FCataclysmItem* Weapon)
{
	const UDataTable* Bases = Weapon ? UCataclysmItemModifiers::LoadBaseTable() : nullptr;
	const FCataclysmItemBaseRow* Base = Bases
		? Bases->FindRow<FCataclysmItemBaseRow>(Weapon->Base, TEXT("WeaponTypeOf"), /*bWarnIfMissing=*/false)
		: nullptr;
	return Base ? Base->WeaponType : FString();
}

bool ACataclysmPlayerCharacter::BeginsAUse(ECataclysmMovementPart Part)
{
	return Part == ECataclysmMovementPart::Start || Part == ECataclysmMovementPart::Wide || Part == ECataclysmMovementPart::Round
		|| Part == ECataclysmMovementPart::FromAStance || Part == ECataclysmMovementPart::ByAnother
		|| Part == ECataclysmMovementPart::ForTheBasic
		|| Part == ECataclysmMovementPart::Otherwise;
}

bool ACataclysmPlayerCharacter::PlayTheMovementOn(USkeletalMeshComponent* Mesh, const FCataclysmSkillMovement* Movement, float SwingSeconds,
												  float UseTime, bool bLeft, float& OutConnectsInSeconds)
{
	UAnimSequence* Clip = Movement ? FCataclysmSkillMovements::ClipAt(Movement->Path) : nullptr;
	UAnimInstance* AnimInstance = Mesh ? Mesh->GetAnimInstance() : nullptr;
	if (!Clip || !AnimInstance)
	{
		return false;
	}
	const float Whole = Clip->GetPlayLength();
	const float Until = Movement->Until > 0.0f ? FMath::Min(Movement->Until, Whole) : Whole;
	const float Length = Until - Movement->From;
	if (Length <= 0.0f)
	{
		return false;
	}
	// A MOVEMENT IN THE AIR ENDS WHEN THE LEAP DOES, however slow the attack: its last pose is the blow's.
	const bool bInTheAir =
		(Movement->Part == ECataclysmMovementPart::Air || Movement->Part == ECataclysmMovementPart::Ploughs) && SwingSeconds > 0.0f;
	const float Rate = bInTheAir ? Length / SwingSeconds : AttackClipPlayRate(Length, SwingSeconds, UseTime);
	if (BeginsAUse(Movement->Part))
	{
		// A CUT THAT LEAVES THE CLIP'S MARKER OUT HAS NONE, and connects in its middle as every unmarked clip does.
		const float Marked = UCataclysmSwingTiming::MarkedStrikeSeconds(Clip);
		const bool bInTheCut = Marked >= Movement->From && Marked <= Until;
		OutConnectsInSeconds = UCataclysmSwingTiming::SecondsUntilSwingConnects(
			Length, bInTheCut ? Marked - Movement->From : -1.0f, Rate, SwingSeconds * FMath::Max(UseTime, 0.0f));
	}
	// ENDED EARLY BY BLENDING OUT AT `Until`: the engine counts that from the clip's end, and takes a negative figure for the
	// usual blending, which is over at the clip's end. IN THE AIR IT BEGINS ONLY AT THE END: over a leap's 0.3 seconds the usual one
	// would begin after 0.05 and the weapon would be back at the side when the blow falls. AND WHAT LEADS INTO A RUN ends in that run.
	const bool bToItsEnd = bInTheAir || Movement->Part == ECataclysmMovementPart::SetsOff;
	AnimInstance->PlaySlotAnimationAsDynamicMontage(Clip, bLeft ? LeftHandSlotName : AttackSlotName,
													AttackBlendInSeconds, AttackBlendOutAt(Rate), Rate, /*LoopCount=*/1,
													Until < Whole ? Whole - Until : bToItsEnd ? 0.0f : -1.0f, Movement->From);
	return true;
}

bool ACataclysmPlayerCharacter::PlaySkillMovement(FName SkillRow, ECataclysmMovementPart Part, float SwingSeconds,
												  float UseTime)
{
	if (BeginsAUse(Part))
	{
		// NOUGHT UNLESS A CLIP BEGINS BELOW, so a blow never waits for the swing before it. Issue #1133.
		SwingConnectsInSeconds = 0.0f;
	}
	// THE FEET STAY WHERE A STANCE HAS SET THEM (Unbroken: "fights without moving them"), for a strike that has such a movement.
	const FName Stance = Part == ECataclysmMovementPart::Start ? StanceItIsIn() : NAME_None;
	const bool bFromAStance = !Stance.IsNone() && Stance != SkillRow
		&& FCataclysmSkillMovements::Find(SkillRow, ECataclysmMovementPart::FromAStance, 0);
	const FCataclysmSkillMovement* Movement =
		FCataclysmSkillMovements::Find(SkillRow, bFromAStance ? ECataclysmMovementPart::FromAStance : Part, SkillMovementsBegun);
	if (const FCataclysmSkillMovement* const Wild = Part == ECataclysmMovementPart::Start ? BasicOfWhatLasts(SkillRow) : nullptr)
	{
		Movement = Wild;
	}
	if (!Movement)
	{
		return false;
	}
	const FCataclysmItem* InRightHand = nullptr;
	const FCataclysmItem* InLeftHand = nullptr;
	WeaponsInHands(Equipment, InRightHand, InLeftHand);
	const double Now = GetWorld()->GetTimeSeconds();
	const bool bLeftIsNext = bLeftStrikesNext && Now - LastStrikeBeganAt <= HandsBeginAgainAfterSeconds;
	const bool bLeft = MovesTheLeft(*Movement, WeaponTypeOf(InRightHand), WeaponTypeOf(InLeftHand), bLeftIsNext);
	if (!PlayTheMovementOn(GetMesh(), Movement, SwingSeconds, UseTime, bLeft, SwingConnectsInSeconds))
	{
		return false;
	}
	++SkillMovementsBegun;
	LastSkillMovement = Movement;
	bLastMovementWasTheLefts = bLeft;
	FillTheHand();
	// BOTH HANDS ON ONE WEAPON, on a body of the player's own: its left hand closes and is brought to the weapon while the movement
	// plays, and lets go as the movement blends out. The grey figure has no such hands, and nothing is told.
	if (bWearsALook && Movement->Hand == ECataclysmMovementHand::Both && Equipment && Equipment->TwoHandedOccupiesBothWeaponSlots())
	{
		const UAnimSequence* const Clip = FCataclysmSkillMovements::ClipAt(Movement->Path);
		const TArray<FAnimMontageInstance*>& Begun = GetMesh()->GetAnimInstance()->MontageInstances;
		if (Clip && !Begun.IsEmpty() && Begun.Last())
		{
			const float Whole = Clip->GetPlayLength();
			const float Until = Movement->Until > 0.0f ? FMath::Min(Movement->Until, Whole) : Whole;
			const float Rate = FMath::Max(Begun.Last()->GetPlayRate(), UE_KINDA_SMALL_NUMBER);
			CataclysmPlayerFigure::MovesWithBothHands(*GetMesh(), FMath::Max((Until - Movement->From) / Rate - AttackBlendOutSeconds, 0.0f));
		}
	}
	ShowTheSwingBand(SkillRow, *Movement, bLeft);
	if (Movement->bLetsGo)
	{
		const float Strike = UCataclysmSwingTiming::MarkedStrikeSeconds(FCataclysmSkillMovements::ClipAt(Movement->Path));
		HandThatLetsGo = bLeft ? LeftHandWeapon : RightHandWeapon;
		// THE ONE JUST BEGUN, which the engine adds as the last.
		const TArray<FAnimMontageInstance*>& Playing = GetMesh()->GetAnimInstance()->MontageInstances;
		LetsGoIn = Playing.IsEmpty() || !Playing.Last() ? nullptr : Playing.Last()->Montage.Get();
		LetsGoAtSeconds = Strike >= 0.0f ? Strike : Movement->From;
		GetWorldTimerManager().SetTimer(HandTimer, this, &ACataclysmPlayerCharacter::KeepTheHandEmpty, 1.0f / 60.0f, /*bLoop=*/true);
	}
	if (Movement->Hand == ECataclysmMovementHand::Strikes)
	{
		bLeftStrikesNext = !bLastMovementWasTheLefts;
		LastStrikeBeganAt = Now;
	}
	return true;
}

void ACataclysmPlayerCharacter::ShowTheSwingBand(FName SkillRow, const FCataclysmSkillMovement& Movement, bool bLeft)
{
	// ONLY WHERE THE SKILL DRAWS ITS OWN EFFECTS: with them switched off, or not loaded yet, a swing shows what it showed before them.
	if (!FCataclysmSwingLook::Find(SkillRow, Movement.Path) || !FCataclysmSkillVisuals::HasOwn(SkillRow))
	{
		return;
	}
	// THE MONTAGE JUST BEGUN, which the engine adds as the last: its position is the clip's seconds, at any speed of the attack.
	const TArray<FAnimMontageInstance*>& Playing = GetMesh()->GetAnimInstance()->MontageInstances;
	const UAnimMontage* const Its = Playing.IsEmpty() || !Playing.Last() ? nullptr : Playing.Last()->Montage.Get();
	UCataclysmSwingBandComponent* const Band = SwingBands[SwingBandsBegun % UE_ARRAY_COUNT(SwingBands)];
	// WHAT THE STRIKING HAND HOLDS: the band's front is where its tip is seen in each picture, and not where the clip's time says a blade
	// is. An empty hand has no tip to read, and the band then goes by the clip.
	const UStaticMeshComponent* const Holds = bLeft ? LeftHandWeapon : RightHandWeapon;
	const UStaticMesh* const Model = Holds && Holds->IsVisible() ? Holds->GetStaticMesh() : nullptr;
	const FVector Tip = Model ? UCataclysmSwingBandComponent::TipOf(Model->GetBoundingBox(), Holds->GetRelativeTransform()) : FVector::ZeroVector;
	// THE FIGURE'S SIZE IS NOT SAID: the strip hangs on the mesh and is scaled with it, so a body of another height has a band of its size.
	if (Its && Band && Band->Begin(SkillRow, Movement.Path, GetMesh(), Its, bLeft, Model ? Holds : nullptr, Tip))
	{
		++SwingBandsBegun;
	}
}

const FCataclysmSkillMovement* ACataclysmPlayerCharacter::BasicOfWhatLasts(FName SkillRow) const
{
	// THE SAME WEAPON'S: the fury of the fists changes nothing of what the other hand's weapon does.
	const FString Row = SkillRow.ToString();
	if (!Row.EndsWith(TEXT("_Basic")))
	{
		return nullptr;
	}
	for (int32 Index = HeldMovements.Num() - 1; Index >= 0; --Index)
	{
		if (const FCataclysmSkillMovement* const Its =
				FCataclysmSkillMovements::Find(HeldMovements[Index], ECataclysmMovementPart::ForTheBasic, SkillMovementsBegun);
			Its && HeldMovements[Index].ToString().StartsWith(Row.LeftChop(5)))
		{
			return Its;
		}
	}
	return nullptr;
}

void ACataclysmPlayerCharacter::KeepTheHandEmpty()
{
	// ASKED OF THE CLIP AND NOT OF A CLOCK, so a swing that is held raised lets go later, and one that is cut short gives the weapon back.
	const UAnimInstance* const AnimInstance = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
	UStaticMeshComponent* const Hand = HandThatLetsGo.Get();
	if (!AnimInstance || !Hand || !LetsGoIn.IsValid() || !AnimInstance->Montage_IsActive(LetsGoIn.Get()))
	{
		FillTheHand();
		return;
	}
	// ONE PLACE SAYS WHETHER THE HAND IS SEEN (`FCataclysmEmptyHand`): what flies keeps it empty after this clip is over.
	FCataclysmEmptyHand::LetGoByTheMovement(*Hand, AnimInstance->Montage_GetPosition(LetsGoIn.Get()) >= LetsGoAtSeconds);
}

void ACataclysmPlayerCharacter::FillTheHand()
{
	GetWorldTimerManager().ClearTimer(HandTimer);
	// THE CLIP HOLDS IT AGAIN. Until 2026-12-30 that showed the weapon, also while its copy was in the air.
	if (UStaticMeshComponent* const Hand = HandThatLetsGo.Get())
	{
		FCataclysmEmptyHand::LetGoByTheMovement(*Hand, false);
	}
	HandThatLetsGo.Reset();
	LetsGoIn.Reset();
}

bool ACataclysmPlayerCharacter::HoldSkillMovement(FName SkillRow)
{
	// OR ONE THAT ONLY CHANGES THE BASIC ATTACK for as long as it lasts, and holds the body in nothing.
	if (!FCataclysmSkillMovements::Find(SkillRow, ECataclysmMovementPart::Held, 0)
		&& !FCataclysmSkillMovements::Find(SkillRow, ECataclysmMovementPart::ForTheBasic, 0))
	{
		return false;
	}
	// ONCE FOR EACH THAT HOLDS IT: two skills may look as one, and the first to end must not take the stance from the other.
	HeldMovements.Add(SkillRow);
	GetWorldTimerManager().SetTimer(HeldMovementTimer, this, &ACataclysmPlayerCharacter::KeepTheHeldMovement,
									HeldMovementAskedEverySeconds, /*bLoop=*/true);
	KeepTheHeldMovement();
	return true;
}

bool ACataclysmPlayerCharacter::LetGoOfSkillMovement(FName SkillRow)
{
	const int32 Its = HeldMovements.FindLast(SkillRow);
	if (Its == INDEX_NONE)
	{
		return false;
	}
	HeldMovements.RemoveAt(Its);
	if (HeldMovements.Contains(SkillRow))
	{
		return false;
	}
	UAnimInstance* const AnimInstance = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
	const bool bWasSeen = AnimInstance && HeldMontageIsOf == SkillRow && HeldMontage.IsValid()
		&& AnimInstance->Montage_IsActive(HeldMontage.Get());
	if (bWasSeen)
	{
		AnimInstance->Montage_Stop(AttackBlendOutSeconds, HeldMontage.Get());
	}
	if (HeldMovements.IsEmpty())
	{
		GetWorldTimerManager().ClearTimer(HeldMovementTimer);
	}
	return bWasSeen;
}

FName ACataclysmPlayerCharacter::StanceItIsIn() const
{
	for (int32 Index = HeldMovements.Num() - 1; Index >= 0; --Index)
	{
		if (FCataclysmSkillMovements::Find(HeldMovements[Index], ECataclysmMovementPart::Held, 0))
		{
			return HeldMovements[Index];
		}
	}
	return NAME_None;
}

void ACataclysmPlayerCharacter::KeepTheHeldMovement()
{
	UAnimInstance* const AnimInstance = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
	if (HeldMovements.IsEmpty() || !AnimInstance)
	{
		return;
	}
	// EVERY OTHER MOVEMENT COMES FIRST, and one that has begun to blend out is over. A stance held longer gives way to a newer one.
	const FName Skill = StanceItIsIn();
	const FAnimMontageInstance* const Playing = AnimInstance->GetActiveMontageInstance();
	if (Playing && (Playing->Montage != HeldMontage.Get() || HeldMontageIsOf == Skill))
	{
		return;
	}
	const FCataclysmSkillMovement* const Movement = FCataclysmSkillMovements::Find(Skill, ECataclysmMovementPart::Held, 0);
	UAnimSequence* const Clip = Movement ? FCataclysmSkillMovements::ClipAt(Movement->Path) : nullptr;
	if (!Clip)
	{
		return;
	}
	const FCataclysmItem* InRightHand = nullptr;
	const FCataclysmItem* InLeftHand = nullptr;
	WeaponsInHands(Equipment, InRightHand, InLeftHand);
	const bool bLefts = MovesTheLeft(*Movement, WeaponTypeOf(InRightHand), WeaponTypeOf(InLeftHand), /*bLeftIsNext=*/false);
	UAnimMontage* const Montage = AnimInstance->PlaySlotAnimationAsDynamicMontage(
		Clip, bLefts ? LeftHandSlotName : AttackSlotName, AttackBlendInSeconds, AttackBlendOutSeconds, /*InPlayRate=*/1.0f);
	HeldMontage = Montage;
	HeldMontageIsOf = Skill;
	if (Montage)
	{
		// ROUND AND ROUND: the one section such a montage has follows itself, so it never blends out by itself.
		static const FName TheOnlySection(TEXT("Default"));
		AnimInstance->Montage_SetNextSection(TheOnlySection, TheOnlySection, Montage);
	}
}

void ACataclysmPlayerCharacter::StopTheMovement(float BlendOutSeconds)
{
	if (UAnimInstance* const AnimInstance = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr)
	{
		AnimInstance->StopSlotAnimation(BlendOutSeconds, AttackSlotName);
		AnimInstance->StopSlotAnimation(BlendOutSeconds, LeftHandSlotName);
	}
}

void ACataclysmPlayerCharacter::NotePutOnAFloor()
{
	++PutOnAFloor;
	LandTheBody();
	// WHAT FLEW STAYED ON THE FLOOR ABOVE: the hands are full here. THE CLIP THAT LET GO IS ASKED NO MORE (`FillTheHand`), or it would empty the hand
	// again on its next frame.
	FillTheHand();
	FCataclysmEmptyHand::Fill(*this);
}

void ACataclysmPlayerCharacter::HoldTheSwingRaised(float Seconds)
{
	UAnimInstance* const AnimInstance = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
	const FAnimMontageInstance* const Playing = AnimInstance ? AnimInstance->GetActiveMontageInstance() : nullptr;
	if (Seconds <= 0.0f || SwingConnectsInSeconds <= 0.0f || !Playing || !Playing->Montage)
	{
		return;
	}
	// THIS SWING AND NO LATER ONE: each is played as a montage of its own. One that has been cut short is no longer active, and pausing or
	// going on with it does nothing.
	const TWeakObjectPtr<UAnimInstance> Body(AnimInstance);
	const TWeakObjectPtr<UAnimMontage> Swing(Playing->Montage);
	const float RaisedIn = SwingConnectsInSeconds * RaisedAtShare;
	FTimerHandle Stops;
	GetWorldTimerManager().SetTimer(Stops, FTimerDelegate::CreateWeakLambda(this, [Body, Swing]
	{
		if (Body.IsValid() && Swing.IsValid() && Body->Montage_IsActive(Swing.Get()))
		{
			Body->Montage_Pause(Swing.Get());
		}
	}), RaisedIn, /*bLoop=*/false);
	FTimerHandle GoesOn;
	GetWorldTimerManager().SetTimer(GoesOn, FTimerDelegate::CreateWeakLambda(this, [Body, Swing]
	{
		if (Body.IsValid() && Swing.IsValid() && Body->Montage_IsActive(Swing.Get()))
		{
			Body->Montage_Resume(Swing.Get());
		}
	}), RaisedIn + Seconds, /*bLoop=*/false);
}

bool ACataclysmPlayerCharacter::BladeCameFromTheLeft(FName SkillRow) const
{
	return LastSkillMovement && SkillRow == LastSkillMovement->SkillRow
		&& LastSkillMovement->Goes == ECataclysmBladeGoes::FromTheLeft;
}

bool ACataclysmPlayerCharacter::StruckWithTheLeft(FName SkillRow) const
{
	return LastSkillMovement && SkillRow == LastSkillMovement->SkillRow && bLastMovementWasTheLefts;
}

bool ACataclysmPlayerCharacter::OnlyTheLeftHolds(FName SkillRow, const FString& TypeInRight, const FString& TypeInLeft)
{
	return FCataclysmSkillMovements::BelongsTo(SkillRow, TypeInLeft) && !FCataclysmSkillMovements::BelongsTo(SkillRow, TypeInRight);
}

bool ACataclysmPlayerCharacter::StrikesFromTheLeft(FName SkillRow) const
{
	if (SkillRow.IsNone())
	{
		return false;
	}
	if (LastSkillMovement && SkillRow == LastSkillMovement->SkillRow)
	{
		return bLastMovementWasTheLefts;
	}
	const FCataclysmItem* InRightHand = nullptr;
	const FCataclysmItem* InLeftHand = nullptr;
	WeaponsInHands(Equipment, InRightHand, InLeftHand);
	return OnlyTheLeftHolds(SkillRow, WeaponTypeOf(InRightHand), WeaponTypeOf(InLeftHand));
}

bool ACataclysmPlayerCharacter::MovesTheLeft(const FCataclysmSkillMovement& Movement, const FString& TypeInRight,
											 const FString& TypeInLeft, bool bLeftIsNext)
{
	const FName Skill(Movement.SkillRow);
	if (Movement.Hand == ECataclysmMovementHand::Both || !FCataclysmSkillMovements::BelongsTo(Skill, TypeInLeft))
	{
		return false;
	}
	return !FCataclysmSkillMovements::BelongsTo(Skill, TypeInRight)
		|| (Movement.Hand == ECataclysmMovementHand::Strikes && bLeftIsNext);
}

int32 ACataclysmPlayerCharacter::LoadTheMannequinsAttackClips(TArray<TObjectPtr<UAnimSequence>>& OutClips)
{
	// A NULL ENTRY IS DROPPED HERE, UNLIKE THE DEATH CLIPS. Those keep their
	// nulls because a random draw over a fixed count decides which one plays,
	// and removing one would change every other draw. These are cycled through
	// in order, so a missing clip should simply not be part of the cycle rather
	// than showing as a swing where the character does nothing.
	OutClips.Reset();
	for (const TCHAR* Name : AttackAnimationNames)
	{
		const FString Path = FString::Printf(TEXT("%s/%s.%s"),
											 AttackAnimationFolder, Name, Name);
		if (UAnimSequence* Clip =
				Cast<UAnimSequence>(FSoftObjectPath(Path).TryLoad()))
		{
			OutClips.Add(Clip);
		}
	}
	return OutClips.Num();
}

float ACataclysmPlayerCharacter::PlayTheMannequinsSwing(USkeletalMeshComponent* MeshComponent,
													  const UAbilitySystemComponent* Abilities,
													  const TArray<TObjectPtr<UAnimSequence>>& Clips,
													  int32& InOutNext, const FGameplayTagContainer* SkillTags,
													  float UseTime)
{
	// NOUGHT FROM EVERY EARLY RETURN, AND THE CALLER STORES WHAT THIS ANSWERS. Issue #1133.
	// Zero means "the blow lands now". Four of the paths through this function
	// give up without playing anything -- no clips, no animation Blueprint, a
	// null clip, a clip of no length -- and each one has to leave a character
	// that deals damage at once rather than one still holding the delay its
	// previous swing worked out. Setting it only on success would make a
	// refused animation silently reuse the last figure; answering nought from
	// each return, which the caller writes in full, cannot.

	if (Clips.Num() == 0)
	{
		return 0.0f;
	}

	UAnimInstance* AnimInstance =
		MeshComponent ? MeshComponent->GetAnimInstance() : nullptr;
	if (!AnimInstance)
	{
		// NO ANIMATION BLUEPRINT MEANS NO SLOT TO PLAY INTO, which is the state
		// a checkout without the Mannequin assets is in. Playing the clip onto
		// the component instead is deliberately not done: that is what a death
		// does, and it would leave the character holding the last frame of a
		// swing until something else took the mesh back.
		return 0.0f;
	}

	// IN TURN RATHER THAN AT RANDOM. See the header: a basic attack fires often
	// enough that a random draw over three clips repeats one about a third of
	// the time, which reads as the animation sticking rather than as variety.
	UAnimSequence* Clip =
		Clips[InOutNext % Clips.Num()].Get();
	InOutNext = (InOutNext + 1) % Clips.Num();

	if (!Clip)
	{
		return 0.0f;
	}

	const float Length = Clip->GetPlayLength();
	if (Length <= 0.0f)
	{
		return 0.0f;
	}

	// NEVER SLOWER THAN AUTHORED, ONLY FASTER, AND ONLY WHEN IT MUST BE. The
	// Abyssal Warden's rule, and it is here for a sharper version of the same
	// reason. Every attack clip is longer than the interval a weapon's attack
	// speed allows: the shortest is 1.0 second against an interval of 0.833 down
	// to 0.667. Stretching a clip to fill a longer window reads as slow motion,
	// which is why the floor is 1. EXCEPT FOR A USE LONGER THAN ONE SWING, a
	// Heavy since 2026-12-16, whose floor is `MinimumSkillPlayRate`: below.
	//
	// AN INTERVAL OF ZERO MEANS NOTHING IS DRIVING A RATE. A character with no
	// weapon, or one whose ability system has not arrived yet, has no attack
	// speed to fit to, so the clip plays at the speed it was authored at.
	float Rate = 1.0f;
	float Interval = 0.0f;
	if (const UCataclysmAbilitySystemComponent* AbilitySystem =
			Cast<const UCataclysmAbilitySystemComponent>(Abilities))
	{
		Interval = SkillTags ? UCataclysmBasicAttack::SecondsBetweenSwingsForTags(AbilitySystem, *SkillTags)
							 : UCataclysmBasicAttack::SecondsBetweenSwingsFor(AbilitySystem);
		Rate = AttackClipPlayRate(Length, Interval, UseTime);
		// THE WHOLE USE'S TIME, for when the swing connects below: a Heavy's is its swing times its use time.
		Interval *= FMath::Max(UseTime, 0.0f);
	}

	// WHEN THIS SWING WILL CONNECT, LEFT FOR THE SKILL TO READ. Issue #1133.
	// Until this line every skill dealt its damage in the frame it activated,
	// while the swing played for a second or more beside it, so an enemy was
	// hurt while the weapon was still going backwards.
	//
	// THIS IS THE ONLY PLACE THAT CAN WORK IT OUT, which is why it is here and
	// not in the skill. The answer depends on which of the three clips came up
	// in the cycle and on the rate that clip is being played at, and both are
	// decided immediately above.
	//
	// THE CLIP'S OWN MARKER FIRST. `MarkedStrikeSeconds` answers negative for a
	// clip that carries no `UCataclysmSwingConnectsNotify`, and
	// `SecondsUntilSwingConnects` falls back to the middle of the clip for that
	// case, so an unmarked clip behaves sensibly rather than failing.
	const float ConnectsInSeconds = UCataclysmSwingTiming::SecondsUntilSwingConnects(
		Length, UCataclysmSwingTiming::MarkedStrikeSeconds(Clip), Rate, Interval);

	// THE SWING DOES NOT MOVE THE CHARACTER, AND WHAT STOPS IT IS NOT HERE. The
	// animation instance is set to ERootMotionMode::IgnoreRootMotion when the
	// animation Blueprint is bound; see ResolveAnimationBlueprint, which also
	// records what was tried first and why it did nothing.
	AnimInstance->PlaySlotAnimationAsDynamicMontage(
		Clip, AttackSlotName, AttackBlendInSeconds, AttackBlendOutAt(Rate),
		Rate, /*LoopCount=*/1);
	return ConnectsInSeconds;
}

float ACataclysmPlayerCharacter::AttackClipPlayRate(float ClipSeconds, float SwingSeconds, float UseTime)
{
	// A USE LONGER THAN ONE SWING, a Heavy since 2026-12-16, is fitted to its whole use time, and may play down to
	// `MinimumSkillPlayRate` rather than 1, so a slower Heavy visibly swings slower. See that constant.
	const float Floor = UseTime > 1.0f ? MinimumSkillPlayRate : 1.0f;
	const float UseSeconds = SwingSeconds * FMath::Max(UseTime, 0.0f);
	if (ClipSeconds <= 0.0f || UseSeconds <= 0.0f)
	{
		return 1.0f;
	}
	return FMath::Clamp(ClipSeconds / UseSeconds, Floor, MaximumAttackPlayRate);
}

bool ACataclysmPlayerCharacter::ResolveAnimationBlueprint(
	USkeletalMeshComponent* MeshComponent)
{
	// THE SAME STEP THE CREATURES THAT COPY A PLAYER TAKE. Issue #2806.
	if (!MeshComponent)
	{
		return false;
	}
	if (!PlayTheMannequinsAnimationOn(MeshComponent))
	{
		// THE SAME FALLBACK THE ABYSSAL WARDEN HAS, and for once it is expected
		// not to be reached: ABP_Unarmed ships with the Mannequin and is copied
		// beside it, unlike ABP_AbyssalWarden which has never been authored.
		// Without it the character stands in its reference pose and slides.
		UE_LOG(LogCataclysm, Warning,
			TEXT("The player's animation Blueprint was not found at %s, so the "
				 "character will slide rather than walk. Its death clips are "
				 "played onto the component directly and are unaffected."),
			AnimationBlueprintPath);
		return false;
	}
	return true;
}

bool ACataclysmPlayerCharacter::PlayTheMannequinsAnimationOn(USkeletalMeshComponent* MeshComponent)
{
	if (!MeshComponent)
	{
		return false;
	}

	UClass* AnimationClass =
		FSoftClassPath(AnimationBlueprintPath).TryLoadClass<UAnimInstance>();

	if (!AnimationClass)
	{
		// THE CALLER SAYS SO: the player warns in `ResolveAnimationBlueprint`, a copy in its own `ResolveBody`.
		//
		// SAID OUTRIGHT RATHER THAN LEFT AT THE DEFAULT, as the Warden's fallback
		// does. THE LINE IS NEEDED: this comment used to say a mesh component
		// starts in single-node mode so the line changed nothing, and window
		// additive-w2 (issue #2976) found that false for the Warden's mesh, where
		// removing the same line left a mesh with no art out of single-node mode.
		MeshComponent->SetAnimationMode(EAnimationMode::AnimationSingleNode);
		return false;
	}

	MeshComponent->SetAnimationMode(EAnimationMode::AnimationBlueprint);
	MeshComponent->SetAnimInstanceClass(AnimationClass);

	// NO ANIMATION EVER MOVES THIS CHARACTER. Issue #1126.
	//
	// WHAT WENT WRONG WITHOUT IT. The project owner played the first version of
	// the attack animations on 2026-09-01 and reported that every ability made
	// the character surge forward: "it's just a slide forward". All three attack
	// clips carry root motion, and a character's animation instance defaults to
	// `RootMotionFromMontagesOnly`, so every swing drove the capsule.
	//
	// `IgnoreRootMotion` MEANS "EXTRACT IT BUT DO NOT APPLY IT", which is the
	// one that is wanted. `NoRootMotionExtraction` leaves the motion in the pose
	// instead, so the mesh would walk away from the capsule it is attached to.
	//
	// WHAT WAS TRIED FIRST AND DOES NOTHING, recorded so it is not tried again:
	// clearing `bEnableRootMotionTranslation` and `bEnableRootMotionRotation` on
	// the montage after playing it. Those two are read in `UAnimMontage::PostLoad`
	// and nowhere else at run time -- they push a setting onto the referenced
	// sequence when the asset loads. What actually decides it is
	// `UAnimMontage::HasRootMotion()`, which asks each sequence and never looks
	// at either flag, and `UAnimInstance::Montage_Play` consults it while
	// starting the montage, so a flag set afterwards is set too late twice over.
	//
	// ON THE ANIMATION INSTANCE RATHER THAN PER MONTAGE, because it is a
	// statement about this character: nothing it plays is meant to move it. A
	// skill that should move the character has a Movement shape and moves it
	// through the movement component, which this does not touch.
	if (UAnimInstance* AnimInstance = MeshComponent->GetAnimInstance())
	{
		AnimInstance->SetRootMotionMode(ERootMotionMode::IgnoreRootMotion);
	}

	return true;
}

bool ACataclysmPlayerCharacter::WearTheMannequinsBody(USkeletalMeshComponent* MeshComponent,
													  float HalfHeightCm)
{
	USkeletalMesh* Body = MeshComponent
		? Cast<USkeletalMesh>(FSoftObjectPath(BodyMeshPath).TryLoad())
		: nullptr;
	if (!Body)
	{
		return false;
	}

	MeshComponent->SetSkeletalMesh(Body);

	// FEET ON THE CAPSULE BOTTOM, AND THE ENGINE'S YAW. The same two lines the
	// Brute and the Abyssal Warden use, for the same two reasons. A skeletal
	// mesh is authored with its origin at the feet and a capsule's origin is its
	// centre, so the mesh drops by the half-height or the character walks around
	// with its waist at floor level. The -90 degree yaw is the engine's
	// convention for character meshes, which face -Y while the actor faces +X;
	// without it the character walks sideways.
	MeshComponent->SetRelativeLocationAndRotation(
		FVector(0.0f, 0.0f, -HalfHeightCm),
		FRotator(0.0f, -90.0f, 0.0f));
	return true;
}

int32 ACataclysmPlayerCharacter::LoadTheMannequinsDeathClips(TArray<TObjectPtr<UAnimSequence>>& OutClips)
{
	// A NULL ENTRY IS KEPT rather than skipped, which is the rule
	// ACataclysmEnemyCharacter::PlayDeathAnimation already follows: dropping one
	// would change how many clips there are and therefore which one every other
	// death draws.
	OutClips.Reset();
	int32 Found = 0;
	for (const TCHAR* Name : DeathAnimationNames)
	{
		const FString Path = FString::Printf(TEXT("%s/%s.%s"),
											 DeathAnimationFolder, Name, Name);
		UAnimSequence* Clip =
			Cast<UAnimSequence>(FSoftObjectPath(Path).TryLoad());
		OutClips.Add(Clip);
		Found += Clip ? 1 : 0;
	}
	return Found;
}

float ACataclysmPlayerCharacter::PlayDeathAnimation()
{
	USkeletalMeshComponent* MeshComponent = GetMesh();
	if (!MeshComponent)
	{
		return 0.0f;
	}

	// ITS OWN STREAM, seeded from this character and the moment it died, so two
	// deaths in the same session do not always fall the same way.
	//
	// NO SALT, UNLIKE THE ENEMIES'. `ACataclysmEnemyCharacter` salts its death
	// draw so it cannot share a stream with the one its drops were rolled from.
	// A player character drops nothing on death -- issue #529 is where that
	// would be decided -- so there is no second stream to be kept apart from.
	const UWorld* World = GetWorld();
	const float Now = World ? World->GetTimeSeconds() : 0.0f;
	// Its identity, a salt of its own ("pd") and the clock, through the mix since issue #2749's placement seeding
	// slice; until it this was their XOR.
	FRandomStream Stream(CataclysmSeedMix::Mix(static_cast<int32>(GetUniqueID()), 0x7064,
		static_cast<int32>(Now * 1000.0f)));

	const int32 Index =
		UCataclysmEnemyDeath::ClipToPlay(DeathAnimations.Num(), Stream);
	if (!DeathAnimations.IsValidIndex(Index))
	{
		return 0.0f;
	}

	UAnimSequence* Clip = DeathAnimations[Index].Get();
	if (!Clip)
	{
		return 0.0f;
	}

	// SINGLE-NODE MODE, WHICH IS WHAT MAKES THE BODY STAY DOWN. See the header:
	// the clips are about 1.1 seconds and the character lies dead for 3, so a
	// montage through the animation Blueprint's slot would blend back to an
	// idle stand and hold it for the rest. Played onto the component the clip
	// holds its last frame. `Revive` puts the animation Blueprint back.
	MeshComponent->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	// THROUGH THE ONE HELPER, issue #2976: single-node mode was set just above, so the same two calls as before.
	UCataclysmCreatureAnimInstance::PlayLoop(MeshComponent, Clip, /*bLooping=*/false, /*PlayRate=*/1.0f);

	return Clip->GetPlayLength();
}

void ACataclysmPlayerCharacter::PreRegisterAllComponents()
{
	Super::PreRegisterAllComponents();

	// BEFORE THE WEAPONS REGISTER. RightHandWeapon and LeftHandWeapon hang from
	// the HandGrip sockets from the constructor on, and until issue #1542 the
	// mesh had no model before BeginPlay, so registering them asked an empty
	// mesh for both sockets: four warnings for each socket in each of the two
	// runs counted on 2026-09-10.
	WearBodyBeforeComponentsRegister(BodyMeshPath);
}

void ACataclysmPlayerCharacter::BeginPlay()
{
	Super::BeginPlay();

	// THE CHARACTER PUTS ITS BODY ON. Issue #1124. Before this the player was a
	// cylinder with a cone on the front and could not play anything at all.
	// A failure here is logged and survivable; see ResolveBody.
	ResolveBody();

	// HERE RATHER THAN IN THE CONSTRUCTOR. A constructor also runs for the
	// class default object, and binding a live pawn's handler from it would
	// put the archetype in the delegate's list. BeginPlay runs once, on the
	// instance, which is what this needs.
	if (Equipment)
	{
		Equipment->EquipmentChanged.AddUObject(
			this, &ACataclysmPlayerCharacter::OnEquipmentChanged);
	}

	// THE CHARACTER PUTS ON ITS STARTING WEAPON. Issue #840: before this, a
	// character wearing nothing still swung a Greataxe, because the ability
	// slots were filled from a weapon TYPE and no item existed to show. The gear
	// panel drew an empty weapon slot and equipping a whip looked like the
	// character getting weaker for no reason.
	//
	// HERE RATHER THAN AT POSSESSION, AND THE ORDER MATTERS. Wearing an item
	// broadcasts EquipmentChanged, which reaches OnEquipmentChanged, which
	// applies the whole class stat line through
	// UCataclysmEquipmentComponent::RefreshAttributes. At this point the ability
	// system does not exist yet -- it lives on the player state and arrives with
	// possession -- so that call does nothing, which is exactly what is wanted.
	// Doing this at possession instead applies a stat line over attributes
	// something else has already set, and fails
	// Cataclysm.Player.MovementSpeedFollowsTheAttribute among others.
	//
	// The axe still reaches the character's attributes: ApplyChosenClassStats
	// runs at possession and asks the equipment for its modifiers.
	//
	// SERVER ONLY, because giving a character an item is a server decision, in
	// the same way granting its abilities is.
	if (HasAuthority())
	{
		GiveStartingWeapon();
	}

	// AND WHATEVER IS WORN GETS DRAWN. Issue #1125.
	//
	// HERE AS WELL AS ON OnEquipmentChanged, AND BOTH ARE NEEDED. Equipping
	// broadcasts, so the starting weapon above already reaches
	// RefreshWeaponMeshes through the handler bound earlier in this function.
	// A character that arrives ALREADY WEARING something broadcasts nothing --
	// GiveStartingWeapon deliberately does nothing when a weapon is already on,
	// which is the case for a character restored from a save -- and without
	// this line that character would stand there with empty hands and a full
	// gear panel.
	//
	// RUNNING TWICE COSTS A TABLE LOOKUP AND CHANGES NOTHING, because the
	// function reads what is worn rather than toggling anything.
	RefreshWeaponMeshes();

	// Taken from the boom rather than repeated as a number here. The resting
	// distance is stated once, in the constructor, and clamping it means a boom
	// set outside the range cannot leave the first wheel notch jumping.
	TargetCameraDistance = FMath::Clamp(CameraBoom->TargetArmLength,
		MinCameraDistance, MaxCameraDistance);
	CameraBoom->TargetArmLength = TargetCameraDistance;

	// NOTHING STARTS THE BASIC ATTACK ANY MORE, and that is the change rather
	// than an omission. Issue #1187: it used to run off a timer that re-armed
	// itself at the weapon's attack speed and swung whenever any creature was
	// inside its reach, which is what "The basic attack is on no key. It fires
	// automatically" asked for. The project owner reversed that on 2026-09-02
	// after playing it, so a swing now happens because the player clicked a
	// creature. `ACataclysmPlayerController` owns that.
}

void ACataclysmPlayerCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// THE HIT LOG'S OPEN TOTALS ARE SAID, so leaving a level in the second after a burn ticked loses none of it. Issue
	// #2749 (B1). The timer goes with the world.
	SayHitLogLines(HitLog.All());
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(HitLogTimer);
	}

	Super::EndPlay(EndPlayReason);
}

void ACataclysmPlayerCharacter::WearLook()
{
	const ACataclysmPlayerState* const State = GetPlayerState<ACataclysmPlayerState>();
	USkeletalMeshComponent* const Body = GetMesh();
	if (!State || !State->HasLook() || !Body)
	{
		return;
	}
	// IN WHAT IT HAS ON: each worn item's base shows its piece, and a slot that shows none the linen (`CataclysmPlayerFigure::ShownFor`).
	CataclysmPlayerFigure::Dress(*this, *Body, State->GetLook(), CataclysmPlayerFigure::WornOf(CataclysmPlayerFigure::BasesWornBy(Equipment)));
	bWearsALook = true;
	// A DEATH AND COMING BACK EACH MAKE THE BODY'S POST-PROCESS INSTANCE ANEW. The new one reads off the body whose it is and how
	// much is on it (`CataclysmPlayerFigure::ReadOff`), so nothing is bound to that here.
	// A FIGURE OF ITS OWN SIZE STEPS AT ITS OWN PACE, which is asked every tick; this character's tick is off while nothing needs it.
	if (HasAFigureOfItsOwnSize())
	{
		SetActorTickEnabled(true);
	}
}

float ACataclysmPlayerCharacter::FigureScale() const
{
	const USkeletalMeshComponent* const Body = GetMesh();
	return bWearsALook && Body ? CataclysmPlayerFigure::ScaleOf(*Body) : 1.0f;
}

bool ACataclysmPlayerCharacter::HasAFigureOfItsOwnSize() const
{
	return !FMath::IsNearlyEqual(FigureScale(), 1.0f, 1.0e-4f);
}

void ACataclysmPlayerCharacter::StepAtTheFiguresSize()
{
	USkeletalMeshComponent* const Body = GetMesh();
	if (!Body)
	{
		return;
	}
	const UAnimInstance* const Graph = Body->GetAnimInstance();
	const bool bSteps = HasAFigureOfItsOwnSize() && GetVelocity().Size2D() > 10.0f && !(Graph && Graph->IsAnyMontagePlaying());
	if (bSteps)
	{
		Body->GlobalAnimRateScale = 1.0f / FigureScale();
	}
	else if (bStepsAtTheFiguresSize)
	{
		// GIVEN BACK ONCE, and not set to 1 in every tick: nobody else's number is written over.
		Body->GlobalAnimRateScale = 1.0f;
	}
	bStepsAtTheFiguresSize = bSteps;
}

void ACataclysmPlayerCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	StepAtTheFiguresSize();
	DrawTheBodyInTheAir();
	const bool bLooksAside = StepLookingToward(DeltaSeconds);
	const bool bFacesAnAim = KeepFacingTheAim() || IsTheBodyFlying();
	const float Current = CameraBoom->TargetArmLength;

	// THE WAY BACK FOR A FIGHT AND FROM IT, eased at both ends and over in exactly its time.
	if (CameraHasGlidedSeconds >= 0.0f)
	{
		CameraHasGlidedSeconds += DeltaSeconds;
		const float Share = FMath::Clamp(CameraHasGlidedSeconds / FightCameraGlideSeconds, 0.0f, 1.0f);
		CameraBoom->TargetArmLength = FMath::InterpEaseInOut(CameraGlidesFrom, TargetCameraDistance, Share, 2.0f);
		if (Share >= 1.0f)
		{
			CameraHasGlidedSeconds = -1.0f;
		}
		return;
	}

	// Half a centimetre. FInterpTo approaches its target without ever arriving,
	// so without a threshold the character would tick forever after one notch.
	if (FMath::IsNearlyEqual(Current, TargetCameraDistance, 0.5f))
	{
		CameraBoom->TargetArmLength = TargetCameraDistance;
		// A FIGURE OF ITS OWN SIZE GOES ON TICKING: its legs are asked for their pace in every one.
		SetActorTickEnabled(bFacesAnAim || HasAFigureOfItsOwnSize() || bLooksAside);
		return;
	}

	CameraBoom->TargetArmLength = FMath::FInterpTo(Current, TargetCameraDistance,
		DeltaSeconds, CameraZoomInterpSpeed);
}

void ACataclysmPlayerCharacter::BeginLookingToward(const AActor* Fight, float MostCm, float MostShareOfTheWay)
{
	if (!Fight || MostCm <= 0.0f || MostShareOfTheWay <= 0.0f)
	{
		return;
	}
	LooksToward = Fight;
	LooksTowardMostCm = MostCm;
	LooksTowardMostShare = MostShareOfTheWay;
	SetActorTickEnabled(true);
}

void ACataclysmPlayerCharacter::EndLookingToward(const AActor* Fight)
{
	if (Fight && LooksToward.Get() == Fight)
	{
		LooksToward = nullptr;
	}
}

bool ACataclysmPlayerCharacter::StepLookingToward(float DeltaSeconds)
{
	// A FIGHT THAT IS GONE FROM THE WORLD no longer draws it either: the pointer is empty then.
	const AActor* const Toward = LooksToward.Get();
	if (!Toward && LooksTowardShare <= 0.0f)
	{
		return false;
	}
	if (Toward)
	{
		// FROM WHERE THE PLAYER IS SEEN, which in a leap is not where the character is. Measured from the character, the point jumped at
		// a leap's beginning by up to a third of the leap, and a leap across the fight threw it to the other side at once.
		const FVector Way = (Toward->GetActorLocation() - IsSeenAt()) * FVector(1.0, 1.0, 0.0);
		const double Far = Way.Size();
		LooksBesideWanted = Far > UE_KINDA_SMALL_NUMBER
			? Way / Far * FMath::Min<double>(LooksTowardMostCm, Far * LooksTowardMostShare)
			: FVector::ZeroVector;
	}
	LooksTowardShare = FMath::Clamp(LooksTowardShare + (Toward ? DeltaSeconds : -DeltaSeconds) / LookTowardSeconds, 0.0f, 1.0f);
	LooksBesideNow = LooksBesideWanted * FMath::InterpEaseInOut(0.0f, 1.0f, LooksTowardShare, 2.0f);
	// THE CAMERA'S END, NOT THE BOOM'S BEGINNING: a leap moves `TargetOffset` and puts back what it found there. The end is
	// counted in the boom's own directions, and the boom does not turn, so the whole picture moves by exactly this much.
	CameraBoom->SocketOffset = CameraBoom->GetComponentRotation().UnrotateVector(LooksBesideNow);
	return Toward || LooksTowardShare > 0.0f;
}

FVector ACataclysmPlayerCharacter::IsSeenAt() const
{
	return GetActorLocation() + (CameraBoom ? CameraBoom->TargetOffset : FVector::ZeroVector);
}

float ACataclysmPlayerCharacter::HeightInTheAir(float Share)
{
	return FMath::Sin(UE_PI * FMath::Pow(FMath::Clamp(Share, 0.0f, 1.0f), 1.25f));
}

void ACataclysmPlayerCharacter::FlyTheBodyHereFrom(const FVector& From, float Seconds, float HighestCm, const FVector& Bow)
{
	// A BODY THAT HAS FALLEN lies where its bones lie until the character comes back: no leap lifts it.
	if (bBodyHasFallen)
	{
		return;
	}
	LandTheBody();
	const UWorld* const World = GetWorld();
	if (!World || !GetMesh() || !CameraBoom || Seconds <= 0.0f)
	{
		return;
	}
	FliesFrom = From - GetActorLocation();
	BodyRestsAt = GetMesh()->GetRelativeLocation();
	BoomRestsAt = CameraBoom->TargetOffset;
	FliesForSeconds = Seconds;
	FliesHighestCm = HighestCm;
	FliesInABow = Bow;
	FlewOffAt = World->GetTimeSeconds();
	// THIS FRAME TOO, or the body is seen for one picture where it lands.
	DrawTheBodyInTheAir();
	SetActorTickEnabled(true);
}

void ACataclysmPlayerCharacter::DrawTheBodyInTheAir()
{
	if (!IsTheBodyFlying())
	{
		return;
	}
	const float Share = static_cast<float>((GetWorld()->GetTimeSeconds() - FlewOffAt) / FliesForSeconds);
	if (Share >= 1.0f)
	{
		LandTheBody();
		return;
	}
	const FVector StillToGo = FliesFrom * (1.0f - Share);
	const FVector Up(0.0, 0.0, FliesHighestCm * HeightInTheAir(Share));
	// ASIDE FROM THE STRAIGHT LINE, farthest at its middle. THE CAMERA GOES STRAIGHT.
	const FVector Aside = FliesInABow * (4.0f * Share * (1.0f - Share));
	GetMesh()->SetRelativeLocation(BodyRestsAt + GetActorTransform().InverseTransformVector(StillToGo + Up + Aside));
	CameraBoom->TargetOffset = BoomRestsAt + StillToGo;
}

void ACataclysmPlayerCharacter::LandTheBody()
{
	if (!IsTheBodyFlying())
	{
		return;
	}
	FliesForSeconds = 0.0f;
	GetMesh()->SetRelativeLocation(BodyRestsAt);
	CameraBoom->TargetOffset = BoomRestsAt;
}

void ACataclysmPlayerCharacter::FaceTheAimDuring(UCataclysmSkillTemplate* Skill, float Seconds)
{
	const UWorld* World = GetWorld();
	FacesTheAimOf = Skill;
	FacesTheAimUntil = World ? World->GetTimeSeconds() + Seconds : 0.0;
	// OFF, OR THE MOVEMENT COMPONENT TURNS A WALKING BODY BACK TO THE WAY IT WALKS between two ticks. `StopFacingTheAim`
	// switches it on again.
	GetCharacterMovement()->bOrientRotationToMovement = false;
	SetActorTickEnabled(true);
}

void ACataclysmPlayerCharacter::KeepTheFacingOfTheBlow(const UCataclysmSkillTemplate* Skill)
{
	if (FacesTheAimOf == Skill)
	{
		FacesTheAimOf.Reset();
	}
}

void ACataclysmPlayerCharacter::StopFacingTheAim()
{
	if (FacesTheAimUntil > 0.0)
	{
		FacesTheAimOf.Reset();
		FacesTheAimUntil = 0.0;
		GetCharacterMovement()->bOrientRotationToMovement = true;
	}
}

void ACataclysmPlayerCharacter::BreakOffTheSwing()
{
	StopFacingTheAim();
	++SwingsBrokenOff;
	// THE CLIP OF A LEAP IN THE AIR IS NO SWING: it plays to the landing, whatever other use gives up its blow meanwhile.
	if (!UCataclysmMovementSkill::IsInTheAir(this))
	{
		StopTheMovement(UCataclysmAbilitySystemComponent::CancelledSwingBlendOutSeconds);
	}
}

bool ACataclysmPlayerCharacter::KeepFacingTheAim()
{
	if (FacesTheAimUntil <= 0.0)
	{
		return false;
	}
	const UWorld* World = GetWorld();
	const bool bBlowIsToCome = !FacesTheAimOf.IsExplicitlyNull();
	UCataclysmSkillTemplate* const Skill = FacesTheAimOf.Get();
	// A USE CANCELLED BEFORE ITS BLOW WAITS FOR NOTHING ANY MORE, and gives the turning back although its time still runs.
	const bool bCancelled = bBlowIsToCome && !(Skill && Skill->IsWaitingForTheSwingToConnect());
	if (bCancelled || !World || World->GetTimeSeconds() >= FacesTheAimUntil || UCataclysmSkillEffects::CannotAct(this)
		|| UCataclysmSkillEffects::IsDead(this))
	{
		StopFacingTheAim();
		return false;
	}
	// BEFORE THE BLOW THE BODY FOLLOWS THE AIM; after it, it keeps the way the blow struck.
	if (Skill)
	{
		Skill->FaceTheAim();
	}
	return true;
}

void ACataclysmPlayerCharacter::ContinueFollowThrough()
{
	UCataclysmFollowThrough::MakePendingRepeat(this);

	// STILL WAITING MEANS THE KILLING USE HAS NOT ENDED YET. `MakePendingRepeat`
	// clears the wait whenever it gives up or makes the repeat, and keeps it only
	// for that one reason, and the wait gives up by itself after the keystone's
	// interval.
	const UCataclysmAbilitySystemComponent* Acting =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponent());
	if (Acting && Acting->PendingFollowThrough().IsValid())
	{
		GetWorldTimerManager().SetTimerForNextTick(
			FTimerDelegate::CreateWeakLambda(this, [this]() { ContinueFollowThrough(); }));
	}
}

void ACataclysmPlayerCharacter::SetSightDarkness(float RadiusCm)
{
	SightDarknessRadius = FMath::Max(0.0f, RadiusCm);
	if (!TopDownCamera)
	{
		return;
	}
	// THE CAMERA'S OWN SETTINGS, OVERRIDDEN ONLY WHILE SIGHT IS LIMITED, and handed back to the map's when it is not.
	// A vignette and a darker picture: visible in play, and not a true edge at the radius, which a radial
	// darkness material would be, as its own change.
	FPostProcessSettings& Settings = TopDownCamera->PostProcessSettings;
	const bool bLimited = SightDarknessRadius > 0.0f;
	Settings.bOverride_VignetteIntensity = bLimited;
	Settings.VignetteIntensity = bLimited ? LimitedSightVignette : 0.4f;
	Settings.bOverride_AutoExposureBias = bLimited;
	Settings.AutoExposureBias = bLimited ? LimitedSightExposure : 0.0f;
}

void ACataclysmPlayerCharacter::AddCameraZoom(float Notches)
{
	if (FMath::IsNearlyZero(Notches))
	{
		return;
	}

	// THE PLAYER'S HAND ENDS WHAT A FIGHT DOES TO THE CAMERA, and a glide under way stops where it is: this notch counts
	// from there, so the camera never goes on moving away from a player who turns the wheel towards them.
	bWheelTurnedInTheFight = true;
	if (CameraHasGlidedSeconds >= 0.0f)
	{
		CameraHasGlidedSeconds = -1.0f;
		TargetCameraDistance = CameraBoom->TargetArmLength;
	}

	// Subtracted, because a wheel pushed forward reports a positive value and
	// means "closer", and closer is a shorter boom.
	TargetCameraDistance = FMath::Clamp(TargetCameraDistance - Notches * CameraZoomStep,
		MinCameraDistance, MaxCameraDistance);

	SetActorTickEnabled(true);
}

float ACataclysmPlayerCharacter::CameraDistanceNow() const
{
	return CameraBoom->TargetArmLength;
}

void ACataclysmPlayerCharacter::GlideTheCameraTo(float DistanceCm)
{
	TargetCameraDistance = DistanceCm;
	CameraGlidesFrom = CameraBoom->TargetArmLength;
	CameraHasGlidedSeconds = 0.0f;
	SetActorTickEnabled(true);
}

void ACataclysmPlayerCharacter::BeginAFightsCamera(const AActor* Fight, float DistanceCm, bool bAtOnce)
{
	if (!Fight || DistanceCm <= 0.0f || CameraFight.Get() == Fight)
	{
		return;
	}
	// ONE FIGHT AFTER ANOTHER WITHOUT AN END BETWEEN THEM keeps the distance before the first.
	if (!CameraFight.IsValid() || bWheelTurnedInTheFight)
	{
		CameraDistanceBeforeTheFight = TargetCameraDistance;
	}
	CameraFight = Fight;
	bWheelTurnedInTheFight = false;

	const float Wanted = FMath::Max(TargetCameraDistance, FMath::Min(DistanceCm, MaxCameraDistance));
	if (FMath::IsNearlyEqual(Wanted, TargetCameraDistance, 0.5f))
	{
		return;
	}
	GlideTheCameraTo(Wanted);
	if (bAtOnce)
	{
		CameraHasGlidedSeconds = -1.0f;
		CameraBoom->TargetArmLength = Wanted;
	}
}

void ACataclysmPlayerCharacter::EndAFightsCamera(const AActor* Fight)
{
	if (!Fight || CameraFight.Get() != Fight)
	{
		return;
	}
	CameraFight = nullptr;
	if (!bWheelTurnedInTheFight && !FMath::IsNearlyEqual(CameraDistanceBeforeTheFight, TargetCameraDistance, 0.5f))
	{
		GlideTheCameraTo(CameraDistanceBeforeTheFight);
	}
}

void ACataclysmPlayerCharacter::ApplyMovementSpeed(float MetresPerSecond)
{
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (!Movement)
	{
		return;
	}

	// Refused rather than written. See the header for why zero is not a legal
	// speed here and what would happen if it were.
	if (MetresPerSecond <= 0.0f)
	{
		return;
	}

	Movement->MaxWalkSpeed = MetresPerSecond * CentimetresPerMetre;
	UseShareInTheWalkSpeed = 1.0f;
}

void ACataclysmPlayerCharacter::ApplyWalkSpeedWithTheSkillUseSlow(float MetresPerSecond, bool bSlowRemoved)
{
	if (MetresPerSecond <= 0.0f)
	{
		return;
	}

	// LAST, AFTER EVERY INCREASE AND EVERY OTHER SLOW. The owner's ruling of 2026-12-06: a final multiplier.
	const UCataclysmAbilitySystemComponent* Cataclysm =
		Cast<const UCataclysmAbilitySystemComponent>(GetAbilitySystemComponent());
	float Share = 1.0f;
	if (!bSlowRemoved)
	{
		// A HELD SWING'S OWN SHARE FIRST, and whether a use is counted is not asked then: a movement skill's press ends the
		// count and leaves the swing held.
		const float HeldPercent = UCataclysmStrikeSkill::HeldWalkPercentOn(this);
		if (HeldPercent > 0.0f)
		{
			Share = HeldPercent / 100.0f;
		}
		else if (Cataclysm && Cataclysm->IsSlowedBySkillUse())
		{
			Share = SkillUseMovementSpeedShare;
		}
	}
	ApplyMovementSpeed(MetresPerSecond * Share);
	UseShareInTheWalkSpeed = GetCharacterMovement() ? Share : 1.0f;
}

float ACataclysmPlayerCharacter::WalkSpeedToKeepPaceWithCm() const
{
	// THE SPEED NOW, WITH THE SLOW TAKEN BACK OUT. The share is above nought: 1, the constant, or a row's figure.
	return Super::WalkSpeedToKeepPaceWithCm() / UseShareInTheWalkSpeed;
}

void ACataclysmPlayerCharacter::OnMovementSpeedChanged(const FOnAttributeChangeData& Data)
{
	// THE NEW VALUE IS IGNORED AND THE STAT IS ASKED FOR INSTEAD. Issue #959.
	// `Data.NewValue` is the attribute, which by design carries no bonus that
	// depends on the character's state, so using it here would drop the
	// Masochist's Desperate Measures node every time gear changed.
	RefreshMovementSpeed();
}

void ACataclysmPlayerCharacter::OnClassResourceChanged(const FOnAttributeChangeData& Data)
{
	// THE SAME ANSWER AS ABOVE AND FOR THE SAME REASON. Issue #1825. The speed
	// is asked for again, so that a bonus conditioned on the pool -- which is
	// never folded into the speed attribute -- reaches the movement component.
	//
	// ONE HANDLER FOR BOTH THE POOL AND ITS MAXIMUM, because for the refresh
	// neither says anything beyond "ask again".
	//
	// AND THE BERSERKER'S STATE BEFORE IT, the moment the pool fills or empties: Wrath and Frenzy begin at a full pool
	// and end at an empty one, and Berserking arms at a full one. First, so a speed row under `in_frenzy` reads the
	// state this change made. The Berserker's states, 2026-11-25.
	FCataclysmBerserkerStates::Judge(Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponent()));
	RefreshMovementSpeed();

	// AND THE TWO WINDOWS A THRESHOLD CROSSING OPENS. Issue #1815. "When your
	// class resource hits zero, gain 20%-40% increased damage for 5 seconds"
	// and "When your class resource is full, gain 10%-20% damage reduction for
	// 3 seconds" are the rows.
	//
	// WHAT CHANGED IS READ HERE, WHICH THE REFRESH ABOVE DOES NOT NEED. These
	// are EVENTS, not states: "when your class resource is full" opens a window
	// at the moment the pool becomes full, and the window then ages while the
	// pool sits there. A stamp written on every change would re-open it on
	// every point gained at maximum, and the window would never age at all.
	// `Data` carries both the old and the new value, so a crossing is a
	// comparison rather than something that has to be remembered.
	//
	// THE OTHER ATTRIBUTE IS READ AT ITS CURRENT VALUE, because fullness
	// depends on both and only one of them moved. Which one is `Data.Attribute`.
	// THE MAXIMUM FALLING TO MEET A STATIC POOL IS A REAL CASE, not a
	// hypothetical: giving back the point in the Ritualist keystone Room for
	// One More, whose row grants 30 maximum Fervour, lowers the maximum by 30
	// while the Fervour held does not move.
	UCataclysmAbilitySystemComponent* Cataclysm =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponent());
	if (!Cataclysm)
	{
		return;
	}

	using FResource = UCataclysmClassResourceAttributeSet;
	const bool bPoolMoved = Data.Attribute == FResource::GetClassResourceAttribute();

	const float HeldBefore = bPoolMoved
		? Data.OldValue
		: Cataclysm->GetNumericAttribute(FResource::GetClassResourceAttribute());
	const float HeldNow = bPoolMoved
		? Data.NewValue
		: Cataclysm->GetNumericAttribute(FResource::GetClassResourceAttribute());
	const float MaximumBefore = bPoolMoved
		? Cataclysm->GetNumericAttribute(FResource::GetMaxClassResourceAttribute())
		: Data.OldValue;
	const float MaximumNow = bPoolMoved
		? Cataclysm->GetNumericAttribute(FResource::GetMaxClassResourceAttribute())
		: Data.NewValue;

	// `ClassResourceAtMaximum`'S OWN RULE, NOT A SECOND OPINION ON IT. That
	// predicate requires the maximum to be above zero, so a character with no
	// pool at all is not "at maximum" however its two readings compare. If the
	// stamp did not apply the same rule the window and the condition would
	// disagree, and every character with no class resource would be handed a
	// bonus written for a full one.
	//
	// AND THE TOP IS THE MAXIMUM LESS WHAT MINIONS HOLD BACK, as that predicate
	// now judges it. Ruled by the coordinating session on 2026-11-25 (the Death
	// trees' slice C): every gain stops at the maximum less the reserve, so a
	// character with a minion out never reached the gross maximum, never
	// crossed into "full", and never opened this window. The reserve is read
	// once, now, for both sides: a reservation starting cuts the pool to what
	// is left (`UCataclysmCommand::ClampFervourToSpendable`), and a bar full
	// before it is full after it, so no crossing is reported for that.
	const float Reserved = FMath::Max(0.0f, UCataclysmCommand::ReservedFervourOf(this));
	const auto IsFull = [Reserved](float Held, float Maximum)
	{
		const float Fillable = Maximum - Reserved;
		return Maximum > 0.0f && Fillable > 0.0f && Held >= Fillable;
	};

	// FULL LANTERN'S ATTRIBUTES COME AND GO WITH THE FULL BAR: "+10 to all attributes when at maximum Fervour" (the
	// Soul Collector tree's slice 5, 2026-12-20). An attribute is worked out only where the stat line is built
	// (`UCataclysmPlayerClassStats::ApplyTo`), so the line is built again, pools left where they are, each time the bar
	// becomes full or stops being full, and only for a character holding the row.
	if (IsFull(HeldBefore, MaximumBefore) != IsFull(HeldNow, MaximumNow) && !bRebuildingForFullLantern
		&& Cataclysm->StatWithNoReading(FName(UCataclysmAbilitySystemComponent::AttributesAtFullFervourStat)) > 0.0f)
	{
		if (const ACataclysmPlayerState* Player = GetPlayerState<ACataclysmPlayerState>())
		{
			TGuardValue<bool> Rebuilding(bRebuildingForFullLantern, true);
			Player->RefreshCharacterStats();
		}
	}

	if (!IsFull(HeldBefore, MaximumBefore) && IsFull(HeldNow, MaximumNow))
	{
		Cataclysm->NoteClassResourceFull();

		// AND SECOND WIND'S HEAL, ON THE SAME CROSSING AND NO OTHER. The Ravager
		// tree rework of 2026-11-24: "Each time your Fervour becomes full,
		// restore 2% of your maximum health per point." Beside the stamp, so the
		// heal and the window it opens cannot disagree about when the pool
		// filled; a pool sitting at its maximum restores nothing more. Nought
		// for every character without the node.
		UCataclysmFervour::RestoreHealthOnFervourFull(Cataclysm);

		// AND BITE OFF MORE IS READY, on the same crossing: hunger takes from a full bar at once, so the hit cannot ask whether it
		// is full now (The Maw, 2026-12-22).
		UCataclysmMawPrey::NoteFervourFull(Cataclysm);
	}

	// EMPTY IS ONLY EVER THE POOL, NOT THE MAXIMUM. "Hits zero" is about what
	// the character holds; a maximum of zero is a character with no pool, which
	// is a different thing and is already the reason `IsFull` refuses above.
	if (bPoolMoved && HeldBefore > 0.0f && HeldNow <= 0.0f)
	{
		Cataclysm->NoteClassResourceEmptied();

		// AND BLOOD PRICE'S DAMAGE, HELD FOR THE NEXT MELEE BLOW THAT LANDS, on the same crossing and for any reason the
		// pool emptied (the Berserker's Blood Price, 2026-11-25). Nought for every character without the node.
		FCataclysmWarFervour::ArmBloodPrice(Cataclysm);
	}
}

void ACataclysmPlayerCharacter::OnSomethingWasHit(
	const FCataclysmHitNotice& Notice)
{
	// A BLOW THIS CHARACTER TOOK GOES TO ITS HIT LOG FIRST, whoever dealt it, this character included: Echo Chamber's
	// copy strikes its caster, and the test below ends this function for every blow dealt by somebody else. Issue
	// #2749 (B1). The log changes nothing about the blow.
	if (Notice.Target == this)
	{
		NoteBlowTakenInTheHitLog(Notice);
		// AND A CREATURE'S BLOW IS A MOMENT OF COMBAT for the floor's combat summary (`CataclysmCombatSummary`).
		if (Cast<ACataclysmEnemyCharacter>(Notice.Attacker))
		{
			CataclysmCombatSummary::NoteMoment(this);
		}
	}

	// AND A BLOW SOMEBODY ELSE STRUCK ON ONE OF THIS CHARACTER'S MINIONS, said as it lands, ticks left out. 2026-12-05:
	// the owner's Psyker fight could not say whether the boss had spent its attacks on their Bolt Turrets. The log
	// changes nothing about the blow.
	if (!Notice.bDamageOverTime && Notice.Target != this && Cast<ACataclysmMinion>(Notice.Target)
		&& UCataclysmTeams::IsOwnedBy(Notice.Target, this) && !UCataclysmTeams::IsOwnedBy(Notice.Attacker, this))
	{
		SayHitLogLines(TArray<FString>{FCataclysmHitLog::MinionStruckLine(Notice)});
	}

	// THE BLOWS THIS CHARACTER DEALT, not the ones it took. The clock for those
	// is `seconds_after_hit_taken` and it is stamped on whoever was hit.
	if (Notice.Attacker != this)
	{
		return;
	}

	// WHAT THIS CHARACTER HAS TAKEN OFF A BOSS, for the pieces The Maw's Bite Through bites off it (2026-12-22): everything that
	// reached its health, damage over time and damage that is no hit included, because the sentence says "taken".
	UCataclysmMawPrey::NoteHealthTaken(Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponent()), Notice.Target,
									   Notice.bEvaded ? 0.0f : Notice.DealtToHealth);

	// A FOLLOWER'S BLOW CREDITED HERE IS A HIT OF THIS CHARACTER'S IN FULL: Conduit, under the project owner's rulings of
	// 2026-12-20 ("any on kill effects you have should be triggered by conduit"; "what the player expects is what we
	// should be building"), so nothing below leaves it out. A minion's, a machine's, a thrall's. Only two things that
	// are not effects still ask, each through `IsACountedFollowersBlow`: the combat summary, which the minion already
	// counted, and the drawbacks' "hit of the wearer", ruled R3 on 2026-12-18. Its rows are matched by what the blow
	// physically is (`FollowerBlowTags`) when it names no skill, which a minion's never does.
	const bool bAFollowersBlow = UCataclysmCombatEvents::IsACountedFollowersBlow(Notice.Attacker, Notice.DealtBy);
	FGameplayTagContainer FollowerTags;
	if (bAFollowersBlow && !Notice.SkillTags)
	{
		FollowerTags =
			UCataclysmCombatEvents::FollowerBlowTags(Notice.DealtBy, Notice.bArea, Notice.bIsMelee, Notice.bIsRanged);
	}
	const FGameplayTagContainer* EventTags =
		Notice.SkillTags ? Notice.SkillTags : bAFollowersBlow ? &FollowerTags : nullptr;

	// AND EVERY BLOW CREDITED TO THIS CHARACTER THAT IS NOT DAMAGE OVER TIME GOES TO THE HIT LOG AS AN OUTGOING LINE,
	// before the rules below refuse any: an evaded blow, one on itself, a returned one and the consequence of a death
	// included. Issue #2749, ruled by the coordinating session on 2026-11-19. TICKS ARE LEFT OUT, because a burn on a
	// pack would bury every other line and Thorns of Glass strikes back at no tick. The log changes nothing about the
	// blow.
	if (!Notice.bDamageOverTime)
	{
		SayHitLogLines(TArray<FString>{FCataclysmHitLog::OutgoingLine(Notice)});
		// AND THE SAME BLOW, ON A CREATURE, FOR THE FLOOR'S COMBAT SUMMARY (`CataclysmCombatSummary`): what the line says
		// landed and reached health. NOT A FOLLOWER'S BLOW, which `ACataclysmMinion::DeliverBlowTo` already counted as a
		// minion's: under Conduit it was counted twice until 2026-12-20.
		if (Cast<ACataclysmEnemyCharacter>(Notice.Target) && !bAFollowersBlow)
		{
			CataclysmCombatSummary::NoteBlow(this, /*bByMinion=*/false, Notice.Landed, Notice.DealtToHealth);
		}
	}

	// ONLY A BLOW THAT CONNECTED: NOT A DAMAGE OVER TIME TICK, AND NOT AN EVADED
	// BLOW. Ruled 2026-09-16 under the project owner's delegation. Issue #1815.
	//
	// A TICK IS NOT A HIT, the rule retaliation already applies in
	// `UCataclysmVitalAttributeSet` with Path of Exile, Diablo IV and Last Epoch
	// behind it. Without it a strike's burn would generate resource on every
	// tick, because an ailment carries the skill that applied it and so every
	// tick arrives tagged `Type.Strike`.
	//
	// AN EVADED BLOW IS NOT A HIT DEALT, and that differs on purpose from the
	// defender's side, where `NoteHitTaken` counts one. "On hit" means a blow
	// that landed.
	//
	// THE CRITICAL STRIKE HALF CANNOT BE SEEN TODAY. A tick has no critical
	// strike chance and an evaded blow is never reported critical, so nothing
	// refused here carries `bCritical`. It is refused all the same, so that the
	// rule does not rest on either of those staying true.
	// A TICK OF THE CHARACTER'S OWN DAMAGE OVER TIME ON A BOSS PAYS A KILL'S FERVOUR, at most once every so many
	// seconds: Patient Blade, the Death trees' slice C4d2 (2026-11-25). Here, before ticks are dropped below; a
	// follower's tick credited here under Conduit pays it too (2026-12-20).
	if (Notice.bDamageOverTime && !Notice.bEvaded)
	{
		UCataclysmFervour::PayForABossTick(GetAbilitySystemComponent(), Notice.Target);
	}

	if (Notice.bDamageOverTime || Notice.bEvaded)
	{
		return;
	}

	// NOR A BLOW THAT IS THE CONSEQUENCE OF A DEATH. Ruled 2026-10-07 under the project owner's delegation: an
	// overkill explosion is not a blow this character struck, so it raises none of the three events below.
	// Without this a kill among a pack would fire every on-hit row once for each enemy within 5 metres of the
	// body, which the sentence does not ask for. The kill such a blow makes is still this character's kill.
	if (Notice.bConsequenceOfADeath)
	{
		return;
	}

	// NOR A BLOW ITS TARGET REFUSED AS IMMUNE TO THIS CHARACTER. Ruled 2026-10-12, for "Enemies that have been
	// alive for more than 15 seconds become immune to your damage until you disengage for 3 seconds": an immune
	// enemy feeds no on-hit row, so none of the three events below is raised for a blow it emptied. The blow is
	// still a combat event for this character, which `UCataclysmVitalAttributeSet` records and not this function.
	// A BLOW EMPTIED BY THE NO-DAMAGE WINDOW OR BY A CREATURE NO DAMAGE REACHES STILL RAISES THEM, as before.
	if (Notice.bRefusedByImmunityToAttacker)
	{
		return;
	}

	// NOR THE EXPLOSION AN AILMENT OF THIS CHARACTER'S MADE WHEN IT ENDED BY TIME. Ruled 2026-10-13 under the project
	// owner's delegation, for "Your burn effects have a 20%-40% chance to explode for double their remaining damage
	// when they expire": the explosion is not a blow this character struck, so it raises none of the three events
	// below, as an overkill explosion raises none. The kill such a blow makes is still this character's kill.
	if (Notice.bExplosionAtAnAilmentsEnd)
	{
		return;
	}

	// NOR DAMAGE THAT IS NOT A HIT, which one of the Masochist tree's novas deals: "It is not a hit". The owner's edit of
	// 2026-12-21. The kill such damage makes is still this character's kill.
	if (Notice.bNotAHit)
	{
		return;
	}

	// BUT ONE OF FLURRY OF THE DEAD'S EXTRA STRIKES GOES ON, AS ANY HIT: the project owner's ruling of 2026-11-26 ("yes",
	// its extra strikes do trigger on-hit effects), so each raises `hit_dealt` and `critical_strike` and pays a critical
	// strike's Fervour. The bundle had returned here for it, by an earlier ruling the owner's replaced.

	// NOR A WEARER'S SHARE OF WHAT A BLOW OF THIS CHARACTER'S DID TO THE WEARER'S ALLY. Ruled 2026-10-15, for "You take
	// 5%-15% damage done to nearby allies": the share is not a blow this character struck, so it raises none of the
	// three events below. Its kill is still this character's kill.
	if (Notice.bShareOfDamageDoneToAnAlly)
	{
		return;
	}

	// NOR THE SHARE OF ONE OF THIS CHARACTER'S POINT-BLANK SKILLS STRUCK AT AN ALLY INSIDE ITS AREA. Ruled 2026-10-15, for
	// "Your AOE skills deal 50%-75% of their damage to nearby allies as well as enemies" (R6): it raises none of the
	// three events below, and its kill none of this character's kill rows (see `OnSomethingDied`).
	if (Notice.bAreaSkillShareOnAnAlly)
	{
		return;
	}

	UCataclysmAbilitySystemComponent* Acting =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponent());
	if (!Acting)
	{
		return;
	}
	// A PHANTOM BLADES ECHO EARNS NO FERVOUR AND RAISES NO EVENT (2026-11-27): "Phantom strikes can trigger leech and
	// critical strikes independently but do not generate Fervour". Its critical strike and its leech are the blow's own.
	if (Acting->IsStrikingAnEcho())
	{
		return;
	}

	// THE SKILL'S OWN TAGS GO ACROSS, which is what a scoped row tests. One
	// authored row is scoped this way: "strike skills generate ... on hit", and
	// `Type.Strike` is on 31 of the 403 weapon skills.
	//
	// AND WHO WAS STRUCK, which only a row counting hits in a row on one enemy
	// reads. Issue #1833, phase 2.
	//
	// AND WHAT REACHED THEIR HEALTH, since issue #1833 group E part 1, ruled
	// 2026-10-01: "Strike skills have a 15%-30% chance to apply a random debuff
	// on hit" asks the owner's rule of #917 (a tenth of maximum health until the
	// ruling of 2026-11-26, a blow that dealt more than nought since). No row
	// read the amount before, measured 2026-10-01: only `health_cost` lets a row
	// take a fraction of its event's amount, and only `health_falls_below` rows
	// state a threshold.
	//
	// AND, BEFORE IT, REAPER'S EMBRACE'S TEN-PIECE CULL IS ASKED FOR, ON EXACTLY THE HITS THAT RAISE IT. Ruled 2026-10-19
	// (C2): a skill's, the basic attack's, a skill gadget's or a Tyrant's Minion's cast, each dealt by this character;
	// AND, SINCE 2026-12-20, A FOLLOWER'S BLOW CREDITED HERE UNDER CONDUIT, which until then was left out as "dealt by
	// the minion": the project owner's ruling that every on-hit effect fires for it. Only a hit that took something from
	// health, as an execute asks it. The request is left on the enemy and judged once the hit's damage is written:
	// `UCataclysmAbilitySystemComponent::AskToCullOnHit`.
	if (Notice.DealtToHealth > 0.0f)
	{
		Acting->AskToCullOnHit(Notice.Target);
	}
	// AND THE MAW ASKS TO EAT IT, ON THE SAME HITS (2026-12-22), a hit that an energy shield took included. NOT A BLOW RETURNED
	// FOR A BLOW TAKEN, which is no blow of a skill or of the basic attack, unless Reciprocity makes it strike as one.
	if (Notice.Landed > 0.0f && (!Notice.bRetaliation || Notice.bReturnedAsAHit))
	{
		UCataclysmEating::AskToEat(Acting, Notice.Target);
		// AND WHAT A HIT ON LARGE PREY DOES BESIDES: Bite Off More and Gnaw. After the request, which the first of them replaces.
		UCataclysmMawPrey::NoteHit(Acting, Notice.Target, Notice.DealtToHealth, EventTags);
	}
	// AND WHAT AN ATTACK SENT, HELD WHILE THE EVENT'S ROWS ACT, for Thousand Deaths' chain (V3b, 2026-11-25): "your
	// attacks chain ... for 60% damage", ruled a share of what the hit sent before defences. NOUGHT FOR WHAT IS NOT AN
	// ATTACK: a spell, a tick and a retaliation payment. A follower's blow credited here under Conduit is one (2026-12-20).
	// Put back afterwards.
	const bool bAnAttackThatMayChain = !Notice.bIsSpell && !Notice.bDamageOverTime && !Notice.bRetaliation;
	const float WasSent = Acting->SetAttackBeingAnnouncedSent(bAnAttackThatMayChain ? Notice.Sent : 0.0f);
	// AND WHAT ANY HIT CREDITED TO THIS CHARACTER SENT, SPELLS INCLUDED, for Crossfire's repeats (V5a, ruled X1) and
	// Flaying Lash's echo: nought for a tick and a retaliation payment. A follower's blow under Conduit counts (2026-12-20).
	const bool bAHitThatMayBeRepeated = !Notice.bDamageOverTime && !Notice.bRetaliation;
	const float WasHitSent = Acting->SetHitBeingAnnouncedSent(bAHitThatMayBeRepeated ? Notice.Sent : 0.0f);
	// AND EVERYTHING THE HIT LANDED, its shield's part included, for the rows that lay an ailment on it: the owner's
	// ruling of 2026-11-26. Held across the three events below, which are all this hit's, and put back after them.
	const float WasHitLanded = Acting->SetHitBeingAnnouncedLanded(Notice.Landed);
	// AND WHETHER IT WAS CRITICAL, HELD WHILE `hit_dealt`'S ROWS ACT, for Killing Rhythm's reset on a hit that is not
	// critical (the War trees' engine slice E2, 2026-11-27). Put back straight after.
	const int32 WasCriticalForHitDealt = Acting->SetHitBeingAnnouncedCritical(Notice.bCritical ? 1 : 0);
	// WHETHER THIS IS A HIT OF THE WEARER'S, held around every event this function raises for it, for the two drawbacks
	// that change the chance rolls made for a hit (`CataclysmChanceRolls`). Not a follower's blow and not a blow returned
	// for a blow taken, as the coordinating session ruled on 2026-12-18 (R3), unless Reciprocity makes it strike as this
	// character's own hits do. The new-code drawbacks' slice 5. ONE OF
	// THE TWO THINGS HERE THAT STILL TELL A FOLLOWER'S BLOW APART: the drawbacks' own question, not an effect.
	const bool bThisCharactersHit = !bAFollowersBlow && (!Notice.bRetaliation || Notice.bReturnedAsAHit);
	const int32 WasTheWearers =
		Acting->SetHitBeingAnnouncedAsTheWearers(bThisCharactersHit ? (Notice.bCritical ? 1 : 0) : -1);
	ON_SCOPE_EXIT { Acting->SetHitBeingAnnouncedAsTheWearers(WasTheWearers); };
	// AND THE MULTIPLIER IT WAS DEALT AT, for an `echo_hit_later` echo struck at it (issue #3258, 2026-12-11).
	const float WasCritMultiplier = Acting->SetHitBeingAnnouncedCritMultiplier(Notice.CritMultiplier);
	// THE ATTACK'S FIRST LANDED BLOW, TAKEN BEFORE `hit_dealt` IS RAISED. Seismic Slam, ruled 2026-12-18: "yes, every
	// attack at max fervour". A row answering `hit_dealt` may deal a blow of its own, which comes back through here
	// while that event is being acted on; taking the flag first means that blow finds it cleared, and cannot use the
	// attack's one event up while the event it would raise is dropped (`ActOnEvent` acts at depth one). Never for a
	// retaliation. A FOLLOWER'S BLOW TAKES ITS OWN ATTACK'S FLAG, from the follower's ability system: each swing or
	// shot of a minion is an attack (`ACataclysmMinion::AttackTarget`), ruled by the coordinating session on
	// 2026-12-20, so a minion never uses up this character's attack and its own attacks count.
	UCataclysmAbilitySystemComponent* WhoseAttack =
		bAFollowersBlow ? Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Notice.DealtBy))
						: Acting;
	const bool bFirstOfTheAttack = !Notice.bRetaliation && WhoseAttack && WhoseAttack->TakeAttacksFirstHit();
	// AND THE HIT AGAIN LATER, WHILE A BUFF SAYS SO: the Void Dagger's Hollow Edge, 2026-12-22. Before the rows act, so
	// it is this hit's figures that are held and not those of a blow a row deals.
	Acting->RepeatThisHitLater(Notice.Target, EventTags);
	// AND THOSE BOUND TO THE STRUCK ONE TAKE THEIR SHARE (Crack Together, 2026-12-23). OF A HIT AND NOT OF A BLOW RETURNED FOR
	// A BLOW TAKEN, unless Reciprocity makes that strike as a hit.
	if (!Notice.bRetaliation || Notice.bReturnedAsAHit)
	{
		Acting->PassOnToTheBound(Notice.Target, Notice.Sent * (Notice.bCritical ? Notice.CritMultiplier / 100.0f : 1.0f));
	}
	Acting->ActOnEvent(FName(TEXT("hit_dealt")), EventTags,
					   /*EventAmount=*/Notice.DealtToHealth, /*bLanded=*/true,
					   Notice.Target);
	Acting->SetHitBeingAnnouncedCritMultiplier(WasCritMultiplier);
	Acting->SetHitBeingAnnouncedCritical(WasCriticalForHitDealt);
	Acting->SetHitBeingAnnouncedSent(WasHitSent);
	Acting->SetAttackBeingAnnouncedSent(WasSent);

	// AND MUTUAL ATTRACTION OF THE SINGULARITY'S TREE, on the same hits: "when you hit an enemy" (2026-12-22). With the hit's
	// tags, which say whether it is the basic attack's, for the pull of that tree's starting node.
	UCataclysmEnemyMoves::NoteHit(Acting, Notice.Target, EventTags ? *EventTags : FGameplayTagContainer());
	// AND WHAT THE ENEMIES NEAR THE STRUCK ONE TAKE, the same tree's stage 3: One Body, Shared Burden, Slow Crush, Quick in the
	// Press and Pressed Too Close (2026-12-22).
	UCataclysmNeighbourHits::NoteHit(Acting, Notice, EventTags ? *EventTags : FGameplayTagContainer());
	// AND WHAT A HIT OF THE AVATAR OF MADNESS DOES WITHOUT A ROLL: First Glance, Steady Voice and Shared Nightmare.
	UCataclysmMadnessSpread::NoteHit(Acting, Notice);

	// AND A HIT ON A BOSS STARTS THE SINGULARITY'S WAIT BEFORE DECAY AGAIN, as a move of an enemy does: "Fervour decays at
	// 5 per second after 4 seconds without either" (2026-12-21). HERE, ON EXACTLY THE HITS THAT RAISE `hit_dealt`, because
	// the 1 Fervour such a hit pays is a row on that event under `target_is_boss`, which asks `IsBoss` as this does.
	if (const ACataclysmEnemyCharacter* Struck = Cast<ACataclysmEnemyCharacter>(Notice.Target); Struck && Struck->IsBoss())
	{
		Acting->NoteMoveDecayRestarted();
	}

	// AND FERVOUR FOR A BLOW CREDITED TO THIS CHARACTER: the Berserker's Frenzy, "all melee hits generate 2 additional
	// Fervour", a row scoped to melee under `in_frenzy`, read with the blow's tags. The Berserker's states, 2026-11-25. A
	// FOLLOWER'S BLOW UNDER CONDUIT PAYS IT TOO since 2026-12-20, read with the tags of what the blow physically is.
	{
		// WITH WHETHER THE BLOW WAS CRITICAL IN HAND, for Relentless' "every melee hit that does not crit" (the War
		// trees' slice E1, 2026-11-27), put back after.
		const int32 WasCritical = Acting->SetHitBeingAnnouncedCritical(Notice.bCritical ? 1 : 0);
		FCataclysmWarFervour::GainOnHitDealt(Acting, EventTags ? *EventTags : FGameplayTagContainer());
		Acting->SetHitBeingAnnouncedCritical(WasCritical);
	}

	// THE ATTACKER'S FIRST BLOW TO GET THROUGH TO THIS TARGET is a third event.
	// Issue #1833 group E part 1, ruled 2026-10-01: "Your first hit against each
	// enemy has a 50%-100% chance to stagger them". It cannot be `hit_dealt`
	// with `target_not_yet_struck_by_you`, because the target's record holds
	// this blow before the blow is announced, so the condition is false on
	// every hit by now. The answer was taken when the record was written.
	if (Notice.bFirstFromAttacker)
	{
		Acting->ActOnEvent(FName(TEXT("first_hit_dealt")), EventTags,
						   /*EventAmount=*/Notice.DealtToHealth, /*bLanded=*/true,
						   Notice.Target);
	}
	// ONCE PER ATTACK, ON ITS FIRST LANDED BLOW, whatever was struck before: Seismic Slam's shockwave and the four line
	// enchantments' "the swing's first hit". With the same tags, amount and target as `first_hit_dealt`.
	if (bFirstOfTheAttack)
	{
		Acting->ActOnEvent(FName(TEXT("first_hit_of_an_attack")), EventTags,
						   /*EventAmount=*/Notice.DealtToHealth, /*bLanded=*/true,
						   Notice.Target);
	}

	// A CRITICAL STRIKE IS A KIND OF HIT, so it is a second event rather than a
	// different one, and a row may want either. Fired after the hit so that a
	// character wearing both rows gets both, in the order they are written.
	//
	// WITH WHO WAS STRUCK AND WHAT REACHED THEIR HEALTH, since issue #1833 group
	// D: "Critical strikes apply a random DoT to the target" acts on the target,
	// and the owner's rule of 2026-09-02 (#917) asks whether the blow took a
	// tenth of its maximum health (until the ruling of 2026-11-26; since then
	// whether it dealt more than nought). No row read either before, measured
	// 2026-09-30: no critical_strike row takes a fraction of its event's amount,
	// and none carries a condition on the target.
	if (Notice.bCritical)
	{
		// AND THE FERVOUR A CRITICAL STRIKE PAYS, the Shadow's starting node and Telling Blows (the Death trees' slice
		// C4d1, 2026-11-25): "each critical strike you land". A FOLLOWER'S REAL CRITICAL STRIKE UNDER CONDUIT PAYS IT
		// since 2026-12-20; a summoned minion strikes critically only with Master's Edge, and that is reported now.
		// THE BERSERKER'S TOO, "Gain 1 Fervour per critical strike", one stat and one payment since the bundle 3 merge
		// (obligation 5): read with the blow's tags, so Battle Lust's "on every critical melee strike" adds to a
		// melee one only. Before the critical_strike rows act, as ruled.
		UCataclysmFervour::GainOnCriticalStrike(Acting, Notice.Target, EventTags ? *EventTags : FGameplayTagContainer());
		Acting->ActOnEvent(FName(TEXT("critical_strike")), EventTags,
						   /*EventAmount=*/Notice.DealtToHealth, /*bLanded=*/true,
						   Notice.Target);

		// AND SKULL SPLITTER'S ARMOR REDUCTION AND DEATHMARK'S MARK ON THE CREATURE STRUCK, each paying its own cost, the
		// first first. The Berserker's nodes of 2026-11-25. Nought for every character without them.
		const FGameplayTagContainer CritTags = EventTags ? *EventTags : FGameplayTagContainer();
		FCataclysmWarFervour::SkullSplitterOnCriticalStrike(Acting, Notice.Target, CritTags);
		FCataclysmWarFervour::DeathmarkOnCriticalStrike(Acting, Notice.Target, CritTags);
	}
	Acting->SetHitBeingAnnouncedLanded(WasHitLanded);

	// AND EVERY Nth LANDED HIT OF THE CHARACTER'S OWN ON A BOSS COUNTS AS A KILL OF IT: Death by Inches, the Death trees'
	// slice C4d2 (2026-11-25). After the hit's own rows, so the kill's rows act on a hit already heard. A follower's hit
	// credited here under Conduit counts (2026-12-20).
	UCataclysmFervour::CountAHitOnABoss(Acting, Notice.Target);

	// AND THE CHARACTER'S MINIONS NEAR THE ENEMY STRIKE IT TOO, once this hit's damage is written: Strength in Numbers, the
	// Necromancer's tree edit of 2026-12-21. A follower's hit credited here under Conduit counts, as it does for every other
	// rule above, BUT NOT ONE OF THOSE STRIKES: they "never set off more of them".
	if (!Notice.bStrikeWithTheSummoner)
	{
		UCataclysmNecromancerArmy::NoteYourHit(this, Notice.Target);
	}
}

void ACataclysmPlayerCharacter::OnSkillWasUsed(
	const FCataclysmSkillUsedNotice& Notice)
{
	// AN AURA SWITCHED ON IS NO USE OF A SKILL: `UCataclysmSkillTemplate::OnlySwitchesOn`.
	if (Notice.User != this || Notice.bOnlySwitchedOn)
	{
		return;
	}

	// `skill_use` IS NOT RAISED FOR THE BASIC ATTACK. Ruled 2026-09-14: it is the
	// one slot the design calls automatic and free, and a row generating
	// resource on every use would generate constantly. The slot is on the
	// notice, so this is one comparison rather than a guess about the skill's
	// name.
	//
	// `attack_use` IS, ruled 2026-10-06: a row has to ask for it by that event,
	// so no row written before it fires on the automatic swing. For the basic
	// attack the row is asked against the attack's tags and the melee or ranged
	// tag its shape gives; see `UCataclysmTriggeredSkill::BasicAttackUseTags`.
	const bool bBasicAttack = Notice.Slot == ECataclysmAbilitySlot::BasicAttack;

	if (UCataclysmAbilitySystemComponent* Acting =
			Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponent()))
	{
		// WITH THE SKILL IT IS ABOUT, so a row that repeats the skill just used knows which and where. Mechanism B2.
		if (bBasicAttack)
		{
			const FGameplayTagContainer Asked = UCataclysmTriggeredSkill::BasicAttackUseTags(this, Notice.SkillTags);
			Acting->ActOnSkillUse(Notice.SkillName, &Asked, Notice.Aim, /*bBasicAttack=*/true, Notice.bHasCooldown);
		}
		else
		{
			Acting->ActOnSkillUse(Notice.SkillName, Notice.SkillTags, Notice.Aim, /*bBasicAttack=*/false,
								  Notice.bHasCooldown);
		}

		// AND ANY REPEAT A ROW ASKED FOR IS MADE ON THE NEXT TICK. This runs inside the used skill's activation,
		// where a skill cannot be granted; Follow Through, Wild Magic and Echo Chamber wait a tick for the same reason.
		// AND SO IS A TRIGGER OF A DIFFERENT HELD SKILL, after the repeat. Ruled 2026-10-06. Each asks the ability
		// system whether anything is pending for it, so one timer serves both.
		// AND SO ARE THE CASTS A ROW ASKED FOR BY SPENDING ITS KEPT STACKS, after the repeat and before the trigger of a
		// different skill. Ruled 2026-10-12. The same timer serves all three.
		if (!Acting->PendingRepeatSkill().IsNone() || !Acting->PendingHeldTriggerUsedSkill().IsNone()
			|| !Acting->PendingKeptStackCastSkill().IsNone())
		{
			GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]()
			{
				UCataclysmTriggeredSkill::MakePendingRepeat(this);
				UCataclysmTriggeredSkill::MakePendingKeptStackCasts(this);
				UCataclysmTriggeredSkill::MakePendingHeldTrigger(this);
			}));
		}

		// AND THE SHADOW'S AFTERIMAGE (the Death line's finishing slice E, 2026-11-26): "A shadow of you stays where your
		// movement skill started and repeats your next attack." A paid use of the movement skill leaves it where the use
		// started, which is where the character stood as the use was announced; the next paid use of a SKILL that is an
		// attack gives it that attack (never a basic swing: the coordinating session's ruling of 2026-11-26 at the
		// bundle's assembly), and it repeats it on the next tick, for the reason the repeats above wait. A free start sends no notice, so neither the afterimage's repeat nor a clone's swing reaches here.
		if (UCataclysmShadowImages::IsAMovementSkillUse(this, Notice))
		{
			UCataclysmShadowImages::LeaveAfterimage(this, Notice.Location,
													Notice.SkillTags ? *Notice.SkillTags : FGameplayTagContainer());
		}
		else if (UCataclysmShadowImages::GiveTheAttackToTheAfterimage(this, Notice, bBasicAttack))
		{
			GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]()
			{
				UCataclysmShadowImages::MakeAfterimageRepeats(this);
			}));
		}

		// AND THE LAST SKILL ITS GADGETS COPY IS RECORDED. Ruled 2026-10-14, for "Gadgets copy the last skill you
		// used and fire it at their target once every 2 seconds": the last skill whose use sent this notice and that
		// a row may cast again, `UCataclysmTriggeredSkill::RepeatsFromARow`, found among the skills this character
		// HOLDS, and kept AS ITS ROW, so a change of weapon afterwards does not lose it (the coordinating session's
		// ruling of 2026-10-14). A use of any other leaves the record as it was. Only a paid use sends this notice, so
		// no free cast reaches here. See `UCataclysmAbilitySystemComponent::SkillGadgetsCopy`.
		//
		// NOT THE BASIC ATTACK, ruled by the coordinating session on 2026-10-14 by the ruling of 2026-09-14 above:
		// the basic attack is not a skill use. Otherwise the record would be the basic attack almost always.
		FCataclysmWeaponSkill Used;
		if (!bBasicAttack && UCataclysmTriggeredSkill::HeldSkillNamed(this, Notice.SkillName, Used)
			&& UCataclysmTriggeredSkill::RepeatsFromARow(Used))
		{
			Acting->NoteSkillGadgetsCopy(Used);

			// AND MAGNUM OPUS: the eldest gadget casts the same skill once, at its own target, with the whole of the
			// damage (the War vow options' fourth slice, second half, V4b, ruled 2026-11-25). Skills only: NOT THE
			// BASIC ATTACK, which is left out above, AND NOT THE MOVEMENT SKILL. ON THE NEXT TICK, for the reason the
			// repeats above wait: this runs inside the used skill's activation, where a skill cannot be granted. The
			// eldest is chosen then, so a gadget gone in between is passed over.
			if (Notice.Slot != ECataclysmAbilitySlot::Movement && ACataclysmMinion::EldestGadgetCastsEverySkillFor(this))
			{
				GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this, Used]()
				{
					if (ACataclysmMinion* Eldest = ACataclysmMinion::EldestGadgetOf(this))
					{
						Eldest->CastSkillCopy(Used);
					}
				}));
			}

			// AND THE HORDE ASCENDANT: every follower within 10 metres casts it too, at 10% of its damage (the
			// Necromancer's Final Rite, option 3, built as written by the coordinating session's ruling of 2026-11-26).
			// Magnum Opus's skills, and ON THE NEXT TICK for its reason; who is near is asked then.
			if (UCataclysmHordeAscendant::Holds(this))
			{
				GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this, Used]()
				{
					UCataclysmHordeAscendant::EveryFollowerNearCasts(this, Used);
				}));
			}
		}
	}
}

void ACataclysmPlayerCharacter::NoteBlowTakenInTheHitLog(const FCataclysmHitNotice& Notice)
{
	const UAbilitySystemComponent* AbilitySystem = GetAbilitySystemComponent();
	UWorld* World = GetWorld();
	if (AbilitySystem == nullptr || World == nullptr)
	{
		return;
	}

	// THE HEALTH BEFORE THE BLOW, WHICH IS THE HEALTH NOW: `UCataclysmCombatEvents::NoteBlow` announces a blow before
	// `UCataclysmVitalAttributeSet` writes it to health.
	const float HealthBefore =
		AbilitySystem->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute());
	const float MaxHealth =
		AbilitySystem->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute());
	// AND THE ENERGY SHIELD AND THE TEMPORARY ABSORB BEFORE IT, WHICH ARE NOT WHAT THEY HOLD NOW: both are spent before
	// the blow is announced, so what each took is added back. For the death line. Issue #3016.
	const float EnergyShieldBefore =
		AbilitySystem->GetNumericAttribute(UCataclysmVitalAttributeSet::GetEnergyShieldAttribute())
		+ Notice.AbsorbedByShield;
	const UCataclysmAbilitySystemComponent* Absorbing = Cast<const UCataclysmAbilitySystemComponent>(AbilitySystem);
	const float AbsorbBefore = (Absorbing != nullptr ? Absorbing->TemporaryAbsorbHeld() : 0.0f)
		+ Notice.AbsorbedByTemporary;
	SayHitLogLines(HitLog.Note(Notice, HealthBefore, MaxHealth, World->GetTimeSeconds(), EnergyShieldBefore,
							   AbsorbBefore));

	// AND A DAMAGE OVER TIME TOTAL IS SAID WHEN ITS SECOND RUNS OUT, by a timer that runs only while one is open, so a
	// burn that stops is not left unsaid until the next blow. A quarter of a second, so a total is said at most that
	// long after its second ends.
	FTimerManager& Timers = World->GetTimerManager();
	if (HitLog.HasOpenTotals() && !Timers.IsTimerActive(HitLogTimer))
	{
		Timers.SetTimer(HitLogTimer, this, &ACataclysmPlayerCharacter::SayHitLogTotalsDue, 0.25f, /*bLoop=*/true);
	}
}

void ACataclysmPlayerCharacter::SayHitLogTotalsDue()
{
	UWorld* World = GetWorld();
	if (World == nullptr)
	{
		return;
	}
	SayHitLogLines(HitLog.Due(World->GetTimeSeconds()));
	if (!HitLog.HasOpenTotals())
	{
		World->GetTimerManager().ClearTimer(HitLogTimer);
	}
}

void ACataclysmPlayerCharacter::SayHitLogLines(const TArray<FString>& Lines)
{
	// DISPLAY, AS B1 RULED: the level the play loop's lines use, which a play session's log keeps at the editor's
	// default verbosity.
	for (const FString& Line : Lines)
	{
		UE_LOG(LogCataclysm, Display, TEXT("%s"), *Line);
	}
}

void ACataclysmPlayerCharacter::OnSomethingDied(
	const FCataclysmDeathNotice& Notice)
{
	// A DEATH THE SHARE OF ONE OF THIS CHARACTER'S POINT-BLANK SKILLS MADE OF AN ALLY IS HEARD AS A DEATH NOBODY
	// KILLED. Ruled 2026-10-15, for "Your AOE skills deal 50%-75% of their damage to nearby allies as well as enemies"
	// (R6): no `kill` event, and none of the kill counts, Follow Through, health on a kill or anything else below that
	// asks whether this character is the killer. ONCE, WITH THE KILLER TAKEN OFF A COPY, so every such question below
	// answers no without each being changed, and the rows on a death this character did not cause still hear it.
	// Every other listener still reads the striker as the killer.
	if (Notice.bByAnAreaSkillShareOnAnAlly && Notice.Killer == this)
	{
		FCataclysmDeathNotice Uncredited = Notice;
		Uncredited.Killer = nullptr;
		Uncredited.bByAnAreaSkillShareOnAnAlly = false;
		OnSomethingDied(Uncredited);
		return;
	}

	// THE WORN ROWS FIRST, BEFORE THE KILLER TEST BELOW, because one of them
	// fires on a death this character did NOT cause. Issue #1815.
	if (UCataclysmAbilitySystemComponent* Acting =
			Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponent()))
	{
		// CARRION OF THE MAW'S TREE EATS WHAT ANYBODY ELSE KILLED NEAR THIS CHARACTER, or what died of nothing (2026-12-22). The
		// kill still belongs to whoever made it. This character's own kills are eaten below.
		if (Notice.Killer != this && UCataclysmMawPrey::EatsTheDead(Acting, Notice.Victim))
		{
			UCataclysmEating::NoteEaten(Acting, Notice.Victim);
		}

		// A KILL IS THIS CHARACTER'S KILL, including one its damage over time
		// finished: the ruling of 2026-09-14 credits the character either way,
		// and "melee kills" is settled by the killing blow's own tags rather
		// than by how long ago it landed.
		if (Notice.Killer == this)
		{
			// COUNTED BEFORE THE ROWS ACT, so the kill that reaches a thousand
			// is one of the thousand. Issue #1833, the kill counter.
			if (ACataclysmPlayerState* Mine = GetPlayerState<ACataclysmPlayerState>())
			{
				Mine->NoteKill();
			}
			// AND IN THE FRENZY THIS CHARACTER IS IN, for Thousand Deaths (V3b, 2026-11-25): every kill of its own, a
			// chained blow's included, as ruled. Nothing outside Frenzy.
			Acting->NoteKillInFrenzy();
			// AND ON EACH WORN WEAPON, whose own count "This weapon has..." reads.
			if (UCataclysmEquipmentComponent* Gear = GetEquipment())
			{
				Gear->NoteKillOnWornWeapons(Acting);
			}

			// AND THE DEATH CLASSES' KILL GENERATOR, 2026-11-24. The Fervour this kill pays by the slain creature's
			// rarity rung first, nought for a character without a Death starting node or the Bulwark's (1 a kill, the
			// final bundle, 2026-11-26); then the stamp, for every
			// character: the clock a row under `seconds_after_kill` reads, and the grace before the decay after a
			// kill, asked against the slain creature. ON EVERY KILL CREDITED HERE, its damage over time's and a row's
			// included; a skill's own `KillFervour` (#2885) pays on top when that skill's blow made the kill.
			//
			// THE PAYMENT BEFORE THE STAMP, ruled by the coordinating session on 2026-11-25 (the Death trees' slice
			// C). Asked after it, `seconds_after_kill` on a kill's own stat read nought at every kill and always held;
			// asked before it, it reads the time since the PREVIOUS kill, which "kills within 2 seconds of each
			// other" needs. The grace is asked inside the stamp before the clock moves, so it reads the same.
			// MARKED AS AN EXECUTE'S KILL, OR NOT, FOR THE PAYMENT AND THE ROWS BELOW: Reaper's Edge's
			// `kill_was_an_execute` reads it. Cleared after the rows. The Death trees' slice C4d1 (2026-11-25).
			Acting->SetActingOnAKillByAnExecute(Notice.bByAnExecute);
			UCataclysmFervour::GainOnOwnKill(Acting, Notice.Victim);
			// AND WHAT EATING IT PAYS, when this character ate it: The Maw's Fervour, clocks and event (2026-12-22). Beside the
			// kill's own, so an execute's mark reaches both.
			// AND SO DOES CARRION'S, for one that died near this character of its doing but of no hit.
			if (Notice.bEatenByTheKiller || UCataclysmMawPrey::EatsTheDead(Acting, Notice.Victim))
			{
				UCataclysmEating::NoteEaten(Acting, Notice.Victim, Notice.KillingSkillTags);
			}
			UCataclysmFervour::NoteOwnKill(Acting, Notice.Victim);
			// AND GRIM WAKE'S MARK on the enemies near the body, the Death trees' slice C4c2 (2026-11-25).
			UCataclysmFervour::MarkNearAKill(Acting, Notice.Victim, Notice.Location);
			// AND WEARER OF THE DEAD'S MODIFIERS, from an Elite or stronger body, the Death trees' slice C4d3 (2026-11-25).
			UCataclysmFervour::WearTheModifiersOf(Acting, Notice.Victim);
			// AND INFALL OF THE SINGULARITY'S TREE: "when you kill an enemy, every enemy within 4 metres of it is pulled to
			// where it fell" (2026-12-22). Every kill credited here.
			UCataclysmEnemyMoves::NoteKill(Acting, Notice.Location);
			// AND SHADOW CLONE'S COUNT, every third Elite or stronger kill leaving a clone (the Death line's finishing slice
			// E, 2026-11-26). Every kill credited here counts, a row's and a clone's own included.
			UCataclysmShadowImages::NoteKillForShadowClone(this, Notice.Victim);
			// THE KILL CARRIES WHO WAS KILLED AND ITS MAXIMUM HEALTH, as the event's
			// target and amount. Ruled 2026-10-07, so that a row can be sized by the
			// slain enemy. No row read either on this event before; a row that takes
			// a share of its own pool, grants a stack or resets a cooldown reads
			// neither now.
			const UAbilitySystemComponent* Slain = UCataclysmTargeting::AbilitySystemOf(Notice.Victim);
			const float SlainMaximum = Slain
				? Slain->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute())
				: 0.0f;
			// NOT FOR A KILL A ROW MADE, so a row's kill does not fire rows again. See `bWhileTheKillersRowsActed`.
			if (!Notice.bWhileTheKillersRowsActed)
			{
				// MARKED WHILE THE ROWS ACT, as made by a hit or by a tick: Passed On's `killing_blow_was_a_hit` reads
				// it. The Death trees' slice C4c1 (2026-11-25).
				// A FOLLOWER'S KILL CREDITED HERE UNDER CONDUIT, naming no skill, is matched by what its killing blow
				// physically was, as its hits are (`FollowerBlowTags`, ruled 2026-12-20): a melee kill of yours, a
				// ranged one or an area one. Never a skill's tag.
				FGameplayTagContainer FollowerKillTags;
				const bool bAFollowersKill =
					UCataclysmCombatEvents::IsACountedFollowersBlow(Notice.Killer, Notice.KillingCauser);
				if (bAFollowersKill && !Notice.KillingSkillTags)
				{
					const bool bArea = Notice.KillingTags
						&& Notice.KillingTags->HasTag(UCataclysmDamageCalculation::AreaDamageTag());
					FollowerKillTags = UCataclysmCombatEvents::FollowerBlowTags(Notice.KillingCauser, bArea,
																				Notice.bIsMelee, Notice.bIsRanged);
				}
				const FGameplayTagContainer* KillTags =
					Notice.KillingSkillTags ? Notice.KillingSkillTags : bAFollowersKill ? &FollowerKillTags : nullptr;
				Acting->SetActingOnAKillByAHit(!Notice.bByDamageOverTime);
				// AND BY A TICK OF A BLEED OR A POISON: Relentless's `killing_blow_was_bleed_or_poison` (the Shadow
				// tree's slice S6, 2026-12-20).
				Acting->SetActingOnAKillByBleedOrPoison(
					UCataclysmAbilitySystemComponent::KilledByBleedOrPoison(Notice));
				Acting->ActOnEvent(FName(TEXT("kill")), KillTags, SlainMaximum,
								   /*bLanded=*/true, Notice.Victim);
				Acting->SetActingOnAKillByAHit(false);
				Acting->SetActingOnAKillByBleedOrPoison(false);
			}
			Acting->SetActingOnAKillByAnExecute(false);

			// AND A DEATH SENTENCE THIS KILL MAY LIFT, heard for exactly the kills that raise `kill` above. Ruled
			// 2026-10-18 (Q5) for the Demon King's Regalia's ten-piece. A call of its own rather than a row on
			// `kill`, because `ActOnEvent` drops an event raised while it is already running, and a kill made by a
			// blow a row deals would then lift nothing.
			Acting->NoteKillUnderDeathSentence(Notice.Victim);

			// AND A MINION OF THIS CHARACTER'S FIRST SUMMON SKILL MAY BE SPAWNED WHERE THE KILLED ENEMY DIED. Ruled
			// 2026-10-19 (C5-C7) for Reaper's Embrace's ten-piece: heard for exactly the kills that raise `kill` above,
			// the cull's own included, and a call of its own for the reason the death sentence's is. Free, refused when
			// the pool cannot hold its reserve, and nothing without a summon skill: `UCataclysmSummonSkill::SpawnOneAtAKill`.
			UCataclysmSummonSkill::SpawnOneAtAKill(this, Notice.Location);

			// THE EXPLOSION A WORN ROW ASKED FOR AT THIS KILL. Ruled 2026-10-07: "Enemies killed by you explode
			// for the overkill amount". What the rows recorded is taken at once, so no later kill can find it.
			//
			// IT IS NOT MADE HERE. IT IS HANDED TO THE ANNOUNCER, WHICH MAKES IT ONCE EVERY LISTENER HAS HEARD
			// THIS DEATH. See `UCataclysmCombatEvents::AfterThisDeathIsHeard`. Two reasons. The explosion may
			// kill, that kill raises `kill` again, and `ActOnEvent` answers nothing while it is already running;
			// made after it has returned, the second kill's row is heard and its body explodes in turn, for its
			// own, smaller overkill. And the dungeon's rules must hear this death before the one the explosion
			// causes, whichever of the two listeners the engine calls first.
			const float OverkillShare = Acting->TakePendingOverkillExplosionSharePercent();
			// AND ITS RADIUS, the largest any row that asked gives (the Death trees' slice C4c1, as ruled for Passed On).
			const float OverkillRadiusCm = Acting->TakePendingOverkillExplosionRadiusCm();
			if (OverkillShare > 0.0f)
			{
				const TWeakObjectPtr<ACataclysmPlayerCharacter> Killer(this);
				const TWeakObjectPtr<const AActor> SlainActor(Notice.Victim);
				const FVector At = Notice.Location;
				const float Overkill = Notice.Overkill;
				TFunction<void()> Explode = [Killer, SlainActor, At, Overkill, OverkillShare, OverkillRadiusCm]()
				{
					if (Killer.IsValid())
					{
						FCataclysmSkillVisuals::PlayForAnyStrike(Killer.Get(), ECataclysmVisualMoment::Blast, At, At, OverkillRadiusCm);
						UCataclysmSkillEffects::ExplodeForOverkill(Killer.Get(), SlainActor.Get(), At, Overkill,
																   OverkillShare, OverkillRadiusCm);
					}
				};
				if (UCataclysmCombatEvents* Events = UCataclysmCombatEvents::In(GetWorld()))
				{
					Events->AfterThisDeathIsHeard(MoveTemp(Explode));
				}
				else
				{
					Explode();
				}
			}

			// AND THE FERRYMAN'S BURST: "every enemy you kill bursts for 10% of its maximum health to enemies within 4
			// metres, and a creature the burst kills bursts too". The Death trees' slice C4c1 (2026-11-25). Made the way
			// the overkill explosion above is, and for its reasons: through `ExplodeForOverkill`, sized by the slain
			// creature's maximum health and unscaled by the killer's increases (Q5), handed to the announcer so a
			// creature the burst kills is a kill of its own, raises `kill`, and bursts in turn while the bar is full.
			// THROUGH THE ONE FUNCTION A FOLLOWER'S KILL UNDER DEATH'S TOLL USES TOO (`UCataclysmFervour::BurstTheSlain`).
			// AND RELENTLESS'S, the same burst laying a Bleed and a Poison on what it lands on (the Shadow tree's slice
			// S6).
			bool bBurstLaysBleedAndPoison = false;
			const float SlainBurstShare = Acting->TakePendingSlainBurstSharePercent(&bBurstLaysBleedAndPoison);
			UCataclysmFervour::BurstTheSlain(this, Notice.Victim, Notice.Location, SlainMaximum, SlainBurstShare,
											 bBurstLaysBleedAndPoison);

			// AND THE EXPLOSION OF AN ENEMY A TRAP KILLED. Ruled 2026-10-21 (traps layer 4, F10 to F12): "Enemies killed
			// by traps explode, dealing 50%-100% of the trap's damage to all enemies within 4 meters". A row on `kill`
			// requiring `Type.Trap` recorded its share above, which the killing skill's tags carry for a blow of a trap's
			// cast, instant or a late shot. THE KILLING BLOW'S OWN FIGURE BEFORE THE VICTIM'S MITIGATION, AT THAT SHARE
			// (F10), through the overkill explosion's blast at 4 m and handed to the announcer as that one is (F11): not a
			// trap's blow, so it raises no `deployable_hit` and takes no trap row, and a kill it makes carries no skill's
			// tags, so it explodes nothing in turn. NOT FOR A KILL BY A TICK (F12): a zone's sweep and the trap's own
			// damage over time are no hit. Taken either way, so no later kill finds it.
			const float TrapKillExplosionShare = Acting->TakePendingKillingBlowExplosionSharePercent();
			const float TrapKillExplosionRadiusCm = Acting->TakePendingKillingBlowExplosionRadiusCm();
			if (TrapKillExplosionShare > 0.0f && !Notice.bByDamageOverTime && Notice.KillingBlowDamage > 0.0f)
			{
				const TWeakObjectPtr<ACataclysmPlayerCharacter> TrapKiller(this);
				const TWeakObjectPtr<const AActor> TrapKilled(Notice.Victim);
				const FVector TrapKilledAt = Notice.Location;
				const float KillingBlowFigure = Notice.KillingBlowDamage;
				const FName TrapKilledAs =
					Notice.KillingTags ? UCataclysmDamageCalculation::DamageTypeFromTags(*Notice.KillingTags) : NAME_None;
				TFunction<void()> ExplodeForTheTrap =
					[TrapKiller, TrapKilled, TrapKilledAt, KillingBlowFigure, TrapKillExplosionShare, TrapKillExplosionRadiusCm,
					 TrapKilledAs]()
				{
					if (TrapKiller.IsValid())
					{
						// AS WIDE AS IT STRIKES, at the dead enemy (2026-12-23).
						FCataclysmSkillVisuals::PlayForADevice(TrapKiller.Get(), ECataclysmVisualMoment::DeviceBursts, TrapKilledAt, TrapKilledAt,
															   TrapKillExplosionRadiusCm, 1.0f, nullptr,
															   TrapKilledAs);
						UCataclysmSkillEffects::ExplodeForOverkill(TrapKiller.Get(), TrapKilled.Get(), TrapKilledAt,
																   KillingBlowFigure, TrapKillExplosionShare,
																   TrapKillExplosionRadiusCm);
					}
				};
				if (UCataclysmCombatEvents* Events = UCataclysmCombatEvents::In(GetWorld()))
				{
					Events->AfterThisDeathIsHeard(MoveTemp(ExplodeForTheTrap));
				}
				else
				{
					ExplodeForTheTrap();
				}
			}

			// AND AN ENEMY ITS NECROSIS KILLED MAY RISE FOR IT. Issue #1833 group E
			// part 4b: "Enemies killed by necrosis rise as temporary minions for 5-10
			// seconds". The killing tags, which a lethal tick fills with its ailment,
			// and not the killing skill's.
			UCataclysmRisenImps::RiseOnNecrosisKill(
				this, Notice.Victim, Notice.Location, Notice.KillingTags);
		}

		// THE SOUL COLLECTOR ON A DEATH THIS CHARACTER DID NOT MAKE, the Death trees' slice C4b2 (2026-11-25): a
		// follower's kill made this character's for everything the Soul Collector tree asks, which the starting node
		// grants since the keystone rework (issue #2951). Never for a kill this character made, which the block above
		// has paid.
		bool bCreditedAsAKill = Notice.Killer == this;
		if (Notice.Killer != this && Notice.Victim)
		{
			bCreditedAsAKill = UCataclysmFervour::CreditAFollowersKill(Acting, this, Notice);
		}

		// AND THE SOUL COLLECTOR'S LAST BREATH, BEFORE WRUNG OUT BELOW CAN BUY ANYTHING: health a kill restores at no
		// cost. AND THE RAVAGER'S LONG HOLD, whose held-back damage a kill takes from. A kill is this character's kill as
		// above, its damage over time's included.
		//
		// A MINION'S KILL IS NOT ONE OF THEM UNLESS CONDUIT IS TAKEN, since
		// 2026-09-17. It was until then, because a minion's blow was credited to
		// its summoner; the keystone `Ritualist_keystone_spine_003` is now what
		// makes a minion's kill the summoner's, and
		// `UCataclysmCombatEvents::NoteBlow` is the one place that decides it.
		// This line needs no check of its own either way.
		//
		// HERE AND NOT BESIDE WRUNG OUT AT THE END, because this block runs first.
		// Ruled 2026-09-17 under the project owner's delegation: the restoration
		// that costs nothing comes before the one bought with Fervour, so a kill
		// this heals to full leaves Wrung Out nothing to buy, and Wrung Out
		// spends nothing at full health.
		if (Notice.Killer == this && Notice.Victim)
		{
			UCataclysmFervour::RestoreHealthOnKillAtNoCost(Acting);
			if (Acting)
			{
				Acting->RemoveHeldBackDamageForAKill(Notice.Victim);
			}

			// AND THE SHADOW'S CLEAN KILL, FOR A KILL BY A CRITICAL STRIKE (a tick of damage over time is never one): the
			// Death trees' slice C4a (2026-11-25). Beside the restoration above, which costs nothing as this does.
			if (Notice.bByACriticalStrike)
			{
				UCataclysmFervour::RestoreHealthOnCriticalKill(Acting);
			}
		}

		// AND FOLLOW THROUGH. Issue #1515, `Ravager_keystone_b_kB`: "Killing an
		// enemy with a melee attack immediately repeats that attack at no cost".
		// The kill is announced while the killing use still runs, so the repeat
		// is recorded here and made next frame, once that use has ended.
		if (UCataclysmFollowThrough::IsOwnMeleeKill(Notice, this)
			&& UCataclysmFollowThrough::NoteMeleeKill(this, Notice.KillingSkillName))
		{
			GetWorldTimerManager().SetTimerForNextTick(
				FTimerDelegate::CreateWeakLambda(this, [this]() { ContinueFollowThrough(); }));
		}

		// AND A DEATH NEAR THIS CHARACTER IS AN ENEMY'S. The sentence says "when
		// an enemy dies near you", which includes one this character killed
		// while standing over it.
		//
		// AN ENEMY BY TEAM. Ruled 2026-09-16 under the project owner's
		// delegation, issue #1815: until then any death but this character's own
		// counted, and a summoner's own minion dying beside it is announced
		// exactly as an enemy's is. `UCataclysmTeams::AttitudeBetween` and NOT
		// `UCataclysmTargeting::IsHostileTo`, which answers false for every dead
		// character -- and a death is announced after the victim is marked dead,
		// so that one would refuse every death there is.
		//
		// NO TAGS GO ACROSS. The row is about a death happening nearby rather
		// than about what did it, and handing over the killing skill's tags
		// would let a scoped row fire on somebody else's blow.
		//
		// THE TEAM TEST IS `IsAnEnemysDeath` AT THE TOP OF THIS FILE, since
		// 2026-09-17, because Fed by the Fallen below asks the same question.
		//
		// OUT TO THE FARTHEST A ROW MAY ASK, CARRYING HOW FAR. Issue #2951: Gathered Souls reaches 6 metres and every
		// earlier row 3. `UCataclysmAbilitySystemComponent::EventThresholdCrossed` holds each row to its own radius.
		static_assert(NearbyDeathRadiusCm == UCataclysmAbilitySystemComponent::NearbyDeathDefaultMetres * 100.0f,
					  "a nearby_death row stating no radius reaches the 3 metres every such row reached before");
		const float DeathMetres = FVector::Dist(GetActorLocation(), Notice.Location) / 100.0f;
		if (IsAnEnemysDeath(this, Notice) && !Notice.bWhileTheKillersRowsActed
			&& DeathMetres <= UCataclysmAbilitySystemComponent::NearbyDeathFarthestMetres)
		{
			Acting->ActOnEvent(FName(TEXT("nearby_death")), nullptr, DeathMetres);
		}

		// AND FED BY THE FALLEN, ON THE SAME KIND OF DEATH. Issue #1515.
		// `Ritualist_capstone_50`'s second option: "You gain 10 Fervour whenever
		// an enemy dies within 10 metres of you."
		//
		// THE SAME ENEMY TEST AS THE ROW ABOVE, ruled 2026-09-17 under the project
		// owner's delegation: any enemy's death counts whoever killed it, this
		// character's own kills included, and its own minion's never does. ITS
		// OWN RADIUS, which is not the worn row's three metres:
		// `UCataclysmFervour::GainOnEnemyDeathNearby` holds the ten the sentence
		// states. 100 centimetres to the metre.
		//
		// AND, FOR A KILL OF ONE OF ITS MINIONS FURTHER AWAY, the Necromancer's own half: "or to one of your minions"
		// (the owner's tree edit of 2026-12-21).
		//
		// NOT FOR A KILL CREDITED TO THIS CHARACTER WHILE COLD BLOOD'S SKILL ENCHANTMENT TAKES ITS KILLS FOR TIME, "your
		// kills give no Fervour" (DTH-SW-P-4, 2026-12-21). A death somebody else made near it still pays.
		if (IsAnEnemysDeath(this, Notice)
			&& !(bCreditedAsAKill && UCataclysmSelfBuffSkill::TakingKillsForTime(Acting)))
		{
			UCataclysmFervour::GainOnEnemyDeathNearby(
				Acting, FVector::Dist(GetActorLocation(), Notice.Location) / 100.0f,
				UCataclysmCombatEvents::IsAKillByAFollowerOf(this, Notice));
		}
	}

	// AND THE NECROMANCER'S REMAINS, FOR ANY ENEMY'S DEATH, WHOEVER KILLED IT, and the Abomination's tally of this
	// character's kills and its followers': the Death finish's slice D (2026-11-26). Before the killer test below, which
	// returns for a death this character did not cause. `UCataclysmRemains::HearDeath` asks the team itself.
	UCataclysmRemains::HearDeath(this, Notice);

	// THIS CHARACTER HAS TO BE THE KILLER for what is left: the node below says
	// "Killing an enemy".
	if (Notice.Killer != this || !Notice.Victim)
	{
		return;
	}

	UCataclysmAbilitySystemComponent* Cataclysm =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponent());
	if (!Cataclysm)
	{
		return;
	}

	// A KILL MAY BUY HEALTH WITH FERVOUR. Issue #1515.
	// `Ravager_basic_d_c1` Wrung Out: "Killing an enemy spends 5 Fervour to
	// restore 1% of your maximum health per point."
	//
	// ITS RETURN VALUE IS DROPPED. Zero is the ordinary answer for every
	// character in the game, and it is returned for tests.
	UCataclysmFervour::RestoreHealthOnKill(Cataclysm);
}

void ACataclysmPlayerCharacter::OnCrippleChanged(const FGameplayTag /*Tag*/, int32 /*NewCount*/)
{
	RefreshMovementSpeed();
}

void ACataclysmPlayerCharacter::OnChannellingChanged(bool /*bIsChannelling*/)
{
	// WHICHEVER WAY IT WENT, THE SPEED IS WORKED OUT AGAIN. Ruled 2026-10-08. The
	// component raises this after its state has changed, so the pipeline pass
	// below reads the new answer; a character wearing no row under the condition
	// gets the speed it already had.
	RefreshMovementSpeed();
}

void ACataclysmPlayerCharacter::OnSkillUseSlowChanged(bool /*bIsSlowed*/)
{
	// WHICHEVER WAY IT WENT, THE SPEED IS WORKED OUT AGAIN, as for channelling above. The owner's ruling of 2026-12-06.
	RefreshMovementSpeed();
}

float ACataclysmPlayerCharacter::MovementSpeedOf(const UCataclysmAbilitySystemComponent& Holder,
												 bool bNothingMayReduceIt)
{
	// THE ATTRIBUTE IS THE FALLBACK AND NOT THE ANSWER. `StatForSkill` returns
	// it unchanged for a character whose movement speed has no modifier at all,
	// which is every character until one is granted, so nothing without a
	// conditional bonus behaves differently from before.
	//
	// AN EMPTY TAG CONTAINER, BECAUSE THERE IS NO SKILL IN HAND. Movement speed
	// is a property of the character rather than of anything it is doing, so the
	// only question being asked here is the character's own state.
	const float FromAttribute = Holder.GetNumericAttribute(
		UCataclysmCombatAttributeSet::GetMovementSpeedAttribute());
	const float Asked = Holder.StatForSkill(FName(TEXT("movement_speed")),
											FGameplayTagContainer(),
											FromAttribute);
	if (!bNothingMayReduceIt)
	{
		return Asked;
	}

	// THE REDUCING ROWS ARE DROPPED, THE EARNED ONES KEPT, AND THE DIFFERENCE
	// IS NOT ACADEMIC. Flooring the answer at the attribute would take away a
	// node's +20% along with a Singularity Well's -40% and leave the character
	// at their base speed; the row says the reduction does not apply, not that
	// the bonus does not either.
	//
	// ROW BY ROW, NOT BY FLOORING THE SUMS, SINCE 2026-11-24. The coordinating
	// session's ruling that day, on the Ravager tree rework's Relentless ("Your
	// Movement Speed and Attack Speed cannot be reduced by any effect"):
	// "cannot be reduced" means every reducing row is ignored on its own and
	// every bonus still counts, the same for both speeds. Until then each
	// bucket was summed first and the sum floored -- Flat at 0, the increases at
	// 0, the "more" product at 1 -- so +12% beside -40% in the increased bucket
	// summed to -28% and was floored to nothing, and the earned 12% was lost
	// with the reduction. Now each row is judged by its own sign before
	// anything is summed: a flat, an increase or a "more" stating a figure
	// below nought is a reduction, and so is a removal, and only those are
	// dropped. `UCataclysmBasicAttack::AttackSpeedAfterSlows` does the same for
	// attack speed. A scaled row's sign is its value's, since every scale
	// counts whole steps of nought or more.
	//
	// ONLY WHEN THE CALLER SAYS NOTHING MAY REDUCE IT. A character without that
	// -- every character slowed by a creature, a dungeon rule or Cripple outside
	// Relentless, Unstoppable's crowd, Nothing Moves You's 50 Fervour and an
	// immunity to Slow -- still sums its rows as the pipeline does, above.
	//
	// A SECOND PIPELINE PASS RATHER THAN ARITHMETIC ON THE FIRST ANSWER. The
	// single number `StatForSkill` returns cannot be taken apart again -- a
	// figure below the base could be a reduction or a small base, and nothing
	// in it says which. The rows say which, so they are what gets asked.
	const FCataclysmStatInputs* Inputs =
		Holder.GetStatInputs(FName(TEXT("movement_speed")));
	if (!Inputs)
	{
		// NO STAT LINE MEANS NOTHING TO DROP, so the answer above already is the
		// speed. That is every character before its first refresh.
		return Asked;
	}

	TArray<FCataclysmStatModifier> Earned;
	Earned.Reserve(Inputs->Modifiers.Num());
	for (const FCataclysmStatModifier& Row : Inputs->Modifiers)
	{
		if (Row.Bucket != ECataclysmStatBucket::Removed && Row.Value >= 0.0f)
		{
			Earned.Add(Row);
		}
	}

	// THE CONDITION STATE IS BUILT THE WAY `StatForSkill` BUILDS IT, and that is
	// not a detail. `CurrentConditions()` on its own knows nothing about who is
	// standing nearby, so Unstoppable's row -- which asks for an enemy within
	// four metres -- would never be satisfied and the whole clause would do
	// nothing while every test that grants the stat unconditionally still
	// passed. `WithEnemiesInReach` is what fills those distances in, and only
	// when a row in the list actually asks.
	const FCataclysmStatBreakdown Breakdown = UCataclysmStatPipeline::Evaluate(
		Inputs->Base, Earned, FGameplayTagContainer(),
		Holder.WithEnemiesInReach(
			Earned,
			UCataclysmAbilitySystemComponent::WithTargetState(
				Earned, /*Target=*/nullptr,
				Holder.CurrentConditions())));
	return FMath::Max(Breakdown.Final, 0.0f);
}

void ACataclysmPlayerCharacter::RefreshMovementSpeed()
{
	const UAbilitySystemComponent* AbilitySystem = GetAbilitySystemComponent();
	if (!AbilitySystem)
	{
		return;
	}

	UCataclysmAbilitySystemComponent* Cataclysm =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponent());

	// AN ACTOR IMMUNE TO SLOW IGNORES EVERY MOVEMENT REDUCTION, the coordinating session's ruling of 2026-11-25:
	// Grave Shroud's, Fevered Blood's and Living Pyre's `Immune=Slow` until then blocked nothing, because nothing that
	// slows asked the immunity. It takes the suppression branch below, which drops the reducing parts and keeps the
	// earned ones, as a node saying "nothing may lower this character's speed" does.
	const bool bImmuneToSlow = UCataclysmSkillTemplate::IsImmuneTo(this, TEXT("Slow"));
	bSlowImmuneAtLastSpeedRefresh = bImmuneToSlow;

	// AND WHAT AN AURA HOLDS ON IT: War's Blood and Iron raises an ally's movement 15% and slows an enemy's. Multiplied
	// last, after everything else; a slow share is a reduction and an immunity to Slow drops it. 2026-11-25.
	float AuraFactor = 1.0f;
	if (Cataclysm)
	{
		Cataclysm->PruneLapsedAuraShares();
		AuraFactor = 1.0f + Cataclysm->AuraSharePercentNow(ECataclysmAuraShareKind::MovementRaised) / 100.0f;
		if (!bImmuneToSlow)
		{
			AuraFactor *= 1.0f - FMath::Clamp(Cataclysm->AuraSharePercentNow(ECataclysmAuraShareKind::MovementReduced),
											  0.0f, 99.0f) / 100.0f;
		}
	}

	// WHAT CRIPPLE LEAVES OF IT, as a creature's walk is multiplied. Issue #2273. AND WHAT WITHER LEAVES, multiplied
	// with it as a separate slow. Issue #1722.
	const float Crippled = UCataclysmSkillEffects::CrippleMultiplierOn(this)
		* UCataclysmSkillEffects::WitherMultiplierOn(this);

	if (!Cataclysm)
	{
		// NO ABILITY SYSTEM OF OURS, SO NO STAT LINE TO ASK, and no use is counted, so there is no slow to apply.
		const float FromAttribute = AbilitySystem->GetNumericAttribute(
			UCataclysmCombatAttributeSet::GetMovementSpeedAttribute());
		ApplyWalkSpeedWithTheSkillUseSlow(FromAttribute * (bImmuneToSlow ? 1.0f : Crippled), /*bSlowRemoved=*/true);
		return;
	}

	// NOTHING MAY LOWER THIS CHARACTER'S SPEED, IF A NODE SAYS SO. Issue #1515.
	// `Ravager_keystone_d_kA` Relentless says it always; the third clause of
	// `Ravager_keystone_spine_003` Unstoppable says it while an enemy is within
	// four metres. One stat serves both, and which of the two a character has is
	// entirely a property of the row's condition rather than of this code.
	//
	// ASKED THROUGH THE PIPELINE AND NOT OFF THE ATTRIBUTE, because
	// Unstoppable's row carries a condition and a conditioned row is never
	// folded into a gameplay attribute. Reading the attribute here would report
	// the base for ever and that clause would do nothing at all.
	const float Suppressed = Cataclysm->StatForSkill(
		FName(MovementSpeedReductionSuppressedStat), FGameplayTagContainer(),
		AbilitySystem->GetNumericAttribute(
			UCataclysmCombatAttributeSet::
				GetMovementSpeedReductionSuppressedAttribute()));
	// AND THE SKILL-USE SLOW IS REMOVED UNDER THE SAME STAT, the owner's "Yes, it removes the slow" for Unstoppable on
	// 2026-12-06. NOT UNDER AN IMMUNITY TO SLOW, the coordinating session's ruling the same day: that immunity is about
	// the debuff, and this is the cost of acting. Each write below passes it.
	const bool bSkillUseSlowRemoved = Suppressed > 0.0f;
	if (Suppressed <= 0.0f && !bImmuneToSlow)
	{
		ApplyWalkSpeedWithTheSkillUseSlow(
			MovementSpeedOf(*Cataclysm, /*bNothingMayReduceIt=*/false) * Crippled * AuraFactor, bSkillUseSlowRemoved);
		return;
	}

	// NOTHING MAY REDUCE IT: THE ROW-BY-ROW ANSWER (issue #2912), with the reducing rows dropped and Cripple and Wither left
	// out, TIMES THE AURA'S SHARE (`AuraFactor`, the damage-type auras), as the other path above multiplies its own. The flag
	// is one stat for all three clauses that set it, so all three read the way Relentless does.
	ApplyWalkSpeedWithTheSkillUseSlow(MovementSpeedOf(*Cataclysm, /*bNothingMayReduceIt=*/true) * AuraFactor,
									  bSkillUseSlowRemoved);
}

bool ACataclysmPlayerCharacter::MovementSpeedCanChangeUnannounced() const
{
	const UCataclysmAbilitySystemComponent* Cataclysm =
		Cast<const UCataclysmAbilitySystemComponent>(GetAbilitySystemComponent());
	if (!Cataclysm)
	{
		return false;
	}

	// AN AURA'S SHARE AND AN IMMUNITY TO SLOW LAPSE WITH NO EVENT, so while either is held -- or the immunity was held
	// at the last refresh, which has to be undone once -- the speed is worked out again on every regeneration step.
	// 2026-11-25.
	if (Cataclysm->HoldsAnyAuraShare() || bSlowImmuneAtLastSpeedRefresh
		|| UCataclysmSkillTemplate::IsImmuneTo(this, TEXT("Slow")))
	{
		return true;
	}

	// BOTH STATS `RefreshMovementSpeed` ASKS FOR, because a row on either moves
	// the answer: Unstoppable's condition sits on the suppression flag, not on
	// the speed.
	const TCHAR* const Stats[] = {TEXT("movement_speed"),
								  MovementSpeedReductionSuppressedStat};
	for (const TCHAR* Stat : Stats)
	{
		const FCataclysmStatInputs* Inputs = Cataclysm->GetStatInputs(FName(Stat));
		if (!Inputs)
		{
			continue;
		}

		for (const FCataclysmStatModifier& Modifier : Inputs->Modifiers)
		{
			// A SCALED ROW MOVES WITH WHAT IT IS SCALED BY, and every scale
			// source measures something -- seconds stood still, distance, how
			// much of a pool is spent -- that changes without an event here.
			if (Modifier.Scale != ECataclysmStatScale::Fixed)
			{
				return true;
			}

			// THE THREE ANSWERS THIS CHARACTER ALREADY LISTENS FOR ARE LEFT
			// OUT, and so is the blow or skill, which a speed read has neither
			// of. Everything else can change with nothing written to health, the
			// class resource or the speed attribute.
			// BOTH CONDITIONS, since issue #1833 gave a row a second one: either
			// may change with nothing written here.
			for (const ECataclysmStatCondition Asked : {Modifier.Condition, Modifier.Condition2})
			{
				switch (UCataclysmStatPipeline::WhatConditionDependsOn(
					Asked))
				{
				case ECataclysmConditionDependsOn::Nothing:
				case ECataclysmConditionDependsOn::Health:
				case ECataclysmConditionDependsOn::ClassResource:
				case ECataclysmConditionDependsOn::TheBlowOrSkill:
				// AND A FOURTH THIS CHARACTER LISTENS FOR, since 2026-10-08:
				// `OnChannellingChanged` announces both edges of channelling.
				case ECataclysmConditionDependsOn::Channelling:
					break;
				case ECataclysmConditionDependsOn::OtherAttributes:
				case ECataclysmConditionDependsOn::Time:
				case ECataclysmConditionDependsOn::Motion:
				case ECataclysmConditionDependsOn::Surroundings:
					return true;
				}
			}
		}
	}
	return false;
}

void ACataclysmPlayerCharacter::RefreshMovementSpeedIfItCanChangeUnannounced()
{
	// THE GATE IS THE WHOLE COST ARGUMENT. Without it every player would run the
	// pipeline four times a second for nothing; with it, a character holding no
	// such row pays two map lookups a step.
	if (!MovementSpeedCanChangeUnannounced())
	{
		return;
	}

	++UnannouncedSpeedRefreshCount;
	RefreshMovementSpeed();
}

void ACataclysmPlayerCharacter::AfterRegenerationStep()
{
	Super::AfterRegenerationStep();

	// A QUARTER OF A SECOND LATE AT WORST, on the closing edge of a window and
	// on a body walking in or out of reach. Issue #1821. The health debt on the
	// same step takes the same allowance, for the reason it gives: a fraction
	// of a second is not something a player can perceive.
	RefreshMovementSpeedIfItCanChangeUnannounced();

	// AND A POTION HEAL IS PAID A STEP AT A TIME. Issue #806. Here rather than
	// beside leech in the shared step, because only a player drinks: this is
	// the player's own override of that step, run on the same quarter-second.
	UCataclysmPotions::HealStep(this, UCataclysmRegeneration::StepSeconds);
}

void ACataclysmPlayerCharacter::OnActionEvent(FName Event)
{
	// EVERY EVENT, NOT ONLY THE ONES WITH A CLOCK. Telling them apart would
	// need a list of clock events kept here in step with the component's; the
	// gate above already makes an event with nothing to change cost two map
	// lookups.
	RefreshMovementSpeedIfItCanChangeUnannounced();
}

void ACataclysmPlayerCharacter::HealthChanged()
{
	Super::HealthChanged();

	// HEALTH CROSSING A THRESHOLD CHANGES A SPEED AND NOTHING ELSE NOTICES.
	// Issue #959. The movement component is told a speed once and keeps it, and
	// the attribute-change delegate that normally re-tells it does not fire,
	// because a conditional bonus never writes the attribute.
	//
	// EVERY HEALTH CHANGE RATHER THAN ONLY THE ONES THAT CROSS A THRESHOLD.
	// Working out whether a threshold was crossed would need this to remember
	// where the health was, and there can be several thresholds at once with
	// different values. Re-asking is one pipeline pass over one stat's modifier
	// list, which for a character with no conditional speed bonus is an empty
	// list and a map lookup that misses.
	RefreshMovementSpeed();
}

void ACataclysmPlayerCharacter::HandleDeath()
{
	// IT DIES WITH ITS WEAPON IN THE HAND, whatever of it still flies (ruled 2026-12-30), and the clip that let go is asked no more.
	FillTheHand();
	FCataclysmEmptyHand::Fill(*this);
	// WHETHER THE PLAYER'S CORRUPTED DOUBLE KILLED THEM, SAID BEFORE THE WRITE BELOW, which keeps it with the walk: a death
	// by the double loses the run, and the run is lost when the character stands back up, `RespawnDelaySeconds` later. A
	// player who quits inside those seconds loads this record, and it is the only thing that says who killed them. Issue
	// #2693. Not for a character already dead, whose cause is settled.
	if (const UCataclysmAbilitySystemComponent* Dying =
			Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponent());
		Dying && !UCataclysmSkillEffects::IsDead(this) && FCataclysmDoublesDamage::IsKilling(*Dying))
	{
		if (ACataclysmDungeonGameMode* DyingIn = ACataclysmDungeonGameMode::InWorld(GetWorld()))
		{
			DyingIn->NoteThePlayerKilledByTheDouble();
		}
	}

	// THE SAVE IS WRITTEN FIRST, SYNCHRONOUSLY, AND BEFORE THE CHARACTER IS
	// EVEN MARKED DEAD. `docs/Save_System_Design.md` section 6 names this as
	// the one rule that cannot be relaxed: for a Hardcore character, death is
	// the event the whole feature exists to make stick, so it is written in
	// the same frame health reaches zero, before the death is otherwise
	// processed.
	//
	// BEFORE THE MARK, NOT AFTER IT, AND THAT IS THE POINT. The gather skips
	// a character it can see is dead, so a write placed one line lower would
	// record a floor with nobody standing on it -- and putting that back
	// would restore the fight without the death. Written here, the record
	// holds the character where it fell with the health it had, which is
	// none, so the death is what comes back.
	//
	// IT IS NOT INSIDE THE ONCE-ONLY GUARD BELOW FOR THAT REASON, and it does
	// not need to be: `UCataclysmVitalAttributeSet::NotifyIfHealthReachedZero`
	// already returns early for a character that is dead, so this is reached
	// once. Reaching it twice would write the same bytes twice.
	UCataclysmSaveWriter::NoteTriggerIn(GetWorld(),
										ECataclysmSaveTrigger::CharacterDied);

	if (!UCataclysmSkillEffects::MarkDead(this))
	{
		// Already dead. Health can be written at zero repeatedly -- a burn
		// ticking, two hits in one frame -- and the second of those must not
		// restart the timer and hold the player down for ever.
		return;
	}

	// AND THE LOG SAYS THE PLAYER DIED, WHICH IT DID NOT UNTIL ISSUE #1101.
	//
	// WHY THIS LINE EXISTS. On 2026-08-31 the project owner reported dying after
	// two or three abilities and asked what had happened. The play session log
	// could not answer it: nothing recorded a player death at all, and every
	// message about a health cost, a debt and a death by debt is logged at
	// `Verbose`, which is dropped. Working out the cause took reading the save
	// file, the passive tree data and the class stat line.
	//
	// NOT AT `Verbose`, BECAUSE A PLAYER DYING IS NOT A DETAIL (`Display` since
	// issue #2749; the paragraph below the next says why). It
	// happens rarely enough to cost nothing, and it is the single line somebody
	// reading a play session most needs.
	//
	// HEALTH OWED IS HERE AND IS THE POINT OF THE LINE. A Masochist holding The
	// Reckoning dies when its debt passes its current health, and with that
	// keystone no cost is ever taken from health -- so the health bar reads full
	// the whole way down and only this number moves. Issues #1098 and #1100.
	//
	// INSIDE THE ONCE-ONLY GUARD, unlike the save write above it, so a burn
	// ticking on a corpse does not print a second death.
	//
	// AND IT NAMES WHAT KILLED, OR SAYS NOTHING DID, SINCE ISSUE #2749 (B1, Q2,
	// ruled by the coordinating session on 2026-11-18). On 2026-11-18 a level 1
	// character died three times on floor 1 and this line could not say what
	// struck it. The hit log's damage over time totals are said first, so every
	// blow before the death is above this line, and the timer that says them is
	// stopped: the totals it would say are said here.
	//
	// AT `Display` SINCE THEN, NOT `Log`, the level the hit log's own lines use,
	// so a reader showing those lines sees the death among them. Both levels
	// reach a play session's log; `Verbose`, which issue #1101 moved this line
	// off, does not.
	const UWorld* DiedIn = GetWorld();
	SayHitLogLines(HitLog.All());
	if (DiedIn != nullptr)
	{
		DiedIn->GetTimerManager().ClearTimer(HitLogTimer);
	}
	if (const UAbilitySystemComponent* AbilitySystem = GetAbilitySystemComponent())
	{
		UE_LOG(LogCataclysm, Display,
			   TEXT("%s died at %.0f of %.0f health, owing %.0f health, with "
					"%.0f class resource; %s."),
			   *GetName(),
			   AbilitySystem->GetNumericAttribute(
				   UCataclysmVitalAttributeSet::GetHealthAttribute()),
			   AbilitySystem->GetNumericAttribute(
				   UCataclysmVitalAttributeSet::GetMaxHealthAttribute()),
			   AbilitySystem->GetNumericAttribute(
				   UCataclysmClassResourceAttributeSet::GetHealthOwedAttribute()),
			   AbilitySystem->GetNumericAttribute(
				   UCataclysmClassResourceAttributeSet::GetClassResourceAttribute()),
			   *HitLog.DeathClause(DiedIn != nullptr ? DiedIn->GetTimeSeconds() : 0.0));
	}

	// AND A WORN ROW ON THE PLAYER'S DEATH FIRES, once per death, inside the
	// once-only guard above. Issue #1833 group D part 3: "On death all nearby
	// enemies are healed for 10%-20% of their maximum HP". Before the respawn's
	// `ClearWhatDeathEnds`, which runs from `Revive`, and the respawn raises
	// nothing.
	if (UCataclysmAbilitySystemComponent* Acting =
			Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponent()))
	{
		Acting->NotePlayerDeath();
	}

	// WHATEVER IT WAS DOING STOPS, which is the second of the three things
	// `docs/DECISIONS.md` states an enemy's death is, and it transfers unchanged.
	// DisableMovement clears the velocity too: UCharacterMovementComponent::
	// OnMovementModeChanged runs StopMovementKeepPathing when the new mode is
	// MOVE_None.
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->DisableMovement();
	}

	// AND THE BODY FALLS OVER. Issue #1124. Nothing played a death animation on
	// a player before this, because a cylinder has nothing to play one on.
	//
	// AFTER MOVEMENT IS OFF, AND THAT ORDER MATTERS. The animation Blueprint
	// picks its pose from the movement component's velocity, so a death clip
	// started while the character was still sliding would be fighting the
	// locomotion graph for the first frames. DisableMovement clears the
	// velocity, so by here there is nothing to fight.
	const float ClipSeconds = PlayDeathAnimation();
	// AND WHEN THE CLIP IS NEARLY OVER THE BODY IS LET FALL: the clip ends with it on its feet. See `LetTheBodyFall`.
	if (UWorld* const FallsIn = GetWorld(); FallsIn && ClipSeconds > 0.0f)
	{
		GiveTheBodyItsParts();
		FallsIn->GetTimerManager().SetTimer(FallTimer, this, &ACataclysmPlayerCharacter::LetTheBodyFall,
											FMath::Max(ClipSeconds - FallsBeforeTheClipEndsSeconds, 0.05f), /*bLoop=*/false);
	}

	// AND THE PLAYER STOPS DRIVING IT. Without this a dead character still
	// answers the keyboard: it cannot walk, because movement is off, but it can
	// still swing, and a corpse attacking is worse than a corpse standing still.
	//
	// AN ABILITY ALREADY RUNNING IS NOT CANCELLED, and that is deliberate rather
	// than forgotten. This function runs inside the gameplay effect callback that
	// dealt the killing blow -- the same reason an enemy is destroyed on the next
	// tick rather than here -- so cancelling from inside it would tear down
	// something the ability system is still working through. Releasing input is
	// what stops a new one starting. A skill already in flight finishing after
	// its caster died is the rule a projectile already fired follows too.
	//
	// A SELF BUFF STILL RUNNING WHEN THE CHARACTER STANDS BACK UP IS ENDED THEN,
	// by `Revive`, which does not run inside that callback. Issue #1535.
	if (APlayerController* Driver = Cast<APlayerController>(GetController()))
	{
		DisableInput(Driver);
	}

	// CHOSEN NOW RATHER THAN AT REVIVAL, so a level with no player start puts the
	// character back where it fell instead of at the world origin, which is under
	// the floor in every level this project has.
	RespawnLocation = GetActorLocation();
	RespawnRotation = GetActorRotation();
	if (const UWorld* World = GetWorld())
	{
		for (TActorIterator<APlayerStart> It(World); It; ++It)
		{
			RespawnLocation = It->GetActorLocation();
			RespawnRotation = It->GetActorRotation();
			break;
		}
	}

	// NOT DESTROYED, UNLIKE AN ENEMY, and that is the design rather than a
	// shortcut. `docs/Cataclysm_GDD_v2.md`: "Ordinary death inside a dungeon is
	// not a run ending", and "A player can delete a character, and that is the
	// only thing that removes one. Nothing that happens in play does."
	//
	// WHAT A DEATH COSTS IS NOT CHARGED HERE. IT IS CHARGED WHEN THE CHARACTER
	// STANDS BACK UP, in `Revive`, which the timer below calls. Issue #41.
	// Inside a dungeon of the empire a death ends the walk of that dungeon,
	// resolves it at once if it is an ordinary one -- the 2026-09-10 ruling
	// "Dying in an ordinary dungeon resolves it at once" (docs/DECISIONS.md) --
	// and costs 5 days in Standard, 10 in Hardcore and 15 in Heretic. A death
	// in an arena of the Cataclysm boss dungeon is not ordinary: it loses the
	// run, and the next run begins at the same tier (issue #3034).
	// `ACataclysmDungeonGameMode::EndTheDungeonForADeath` does all three and
	// its comment carries the rulings for each kind of dungeon.
	//
	// NOT HERE, BECAUSE THIS RUNS INSIDE THE BLOW THAT KILLED. Ending the walk
	// empties the dungeon game mode's floor rules, and the killing blow may have
	// been dealt by one of those rules part way through its own step, which
	// goes on reading its own state after the blow returns. It is the reason
	// given above for not cancelling an ability from here. `Revive` runs from a
	// timer, outside every blow.
	//
	// SO FOR `RespawnDelaySeconds` THE DUNGEON IS STILL BOUND AND NOTHING HAS
	// BEEN CHARGED. No day passes in real time, so the empire is the same at
	// the end of that delay as at the start of it.
	//
	// WITH NO DUNGEON OF THE EMPIRE BOUND, OR WITH THE PLAYTEST SWITCH
	// `Cataclysm.DeathKeepsThePlayerInTheDungeon` SET TO 1, NOTHING IS CHARGED
	// AT ALL: the player stands back up where the floor starts them, which is
	// the whole of what a death did before issue #41.
	//
	// WHAT IS STILL NOT BUILT: the equipment a death costs in Hardcore and
	// Heretic, a capital to come back to (issue #48), and what a death does
	// when several players share a dungeon. WHAT THE DEATH COST IS ON SCREEN
	// since 2026-11-02: `Revive` posts it as a notice and the empire screen
	// keeps it as its line, both `UCataclysmEmpireMapLayout::LastDeathLine`.
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(
			RespawnTimer, this, &ACataclysmPlayerCharacter::Revive,
			RespawnDelaySeconds, /*bLoop=*/false);
	}
}

void ACataclysmPlayerCharacter::GiveTheBodyItsParts()
{
	USkeletalMeshComponent* const Body = GetMesh();
	if (bBodyHasParts || !Body || !Body->GetPhysicsAsset() || !UCataclysmSkillEffects::IsDead(this))
	{
		return;
	}
	BodyWasOfType = Body->GetCollisionObjectType();
	BodyAnswered = Body->GetCollisionResponseToChannels();
	// IT MEETS WHAT STANDS STILL AND NOTHING ELSE. Every floor, wall, stair and island of the game is of the kind WorldStatic and
	// blocks every kind (the profile `BlockAll`: `ACataclysmDungeonFloor`, `ACataclysmDungeonStairs`, `ACataclysmOpenGround`'s
	// solids). Creatures are Pawns and what flies is dynamic: none of them is pushed by a dead body or stopped by one.
	// PHYSICS ONLY: no trace and no sweep finds it, so no blow, no cursor and no search for bodies does.
	Body->SetCollisionObjectType(ECC_PhysicsBody);
	Body->SetCollisionResponseToAllChannels(ECR_Ignore);
	Body->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	// THIS MAKES THE BODIES: a mesh that collides with nothing has none in the scene (`UPrimitiveComponent::SetCollisionEnabled`
	// ends in `EnsurePhysicsStateCreated`, `PrimitiveComponentPhysics.cpp` line 1377).
	Body->SetCollisionEnabled(ECollisionEnabled::PhysicsOnly);
	bBodyHasParts = true;
}

void ACataclysmPlayerCharacter::LetTheBodyFall()
{
	USkeletalMeshComponent* const Body = GetMesh();
	if (bBodyHasFallen || !Body || !UCataclysmSkillEffects::IsDead(this))
	{
		return;
	}
	GiveTheBodyItsParts();
	if (!bBodyHasParts)
	{
		return;
	}
	// A LEAP THAT DEATH CUT SHORT has the figure in the air beside its capsule (`DrawTheBodyInTheAir`). It is set down first, so the
	// place kept here is the one it stands at, and its parts are made anew there: they would fall with the speed of that one step.
	const FTransform WasAt = Body->GetRelativeTransform();
	LandTheBody();
	BodyHungAt = Body->GetRelativeTransform();
	if (!BodyHungAt.Equals(WasAt, 0.1))
	{
		Body->RecreatePhysicsState();
	}
	// AND THIS LETS THEM GO, and has the pose read from them (`USkeletalMeshComponent::SetSimulatePhysics` sets `bBlendPhysics`,
	// `SkeletalMeshComponentPhysics.cpp` line 363). The mesh stays hung on the capsule.
	Body->SetSimulatePhysics(true);
	Body->WakeAllRigidBodies();
	bBodyHasFallen = true;
}

void ACataclysmPlayerCharacter::TakeTheBodyUpAgain()
{
	if (UWorld* const World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(FallTimer);
	}
	LandTheBody();
	USkeletalMeshComponent* const Body = GetMesh();
	if (!bBodyHasParts || !Body)
	{
		return;
	}
	const bool bLay = bBodyHasFallen;
	bBodyHasParts = false;
	bBodyHasFallen = false;
	Body->SetSimulatePhysics(false);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetCollisionObjectType(BodyWasOfType);
	Body->SetCollisionResponseToChannels(BodyAnswered);
	// OUT OF THE SCENE AGAIN, not only switched off in it: the engine keeps the bodies of a mesh whose collision was taken away
	// until its physics state is made anew, and a mesh that collides with nothing gets none (`ShouldCreatePhysicsState`).
	Body->RecreatePhysicsState();
	// WHERE IT HUNG. A body that lay was moved with its bones; its place on the capsule is the one every clip was made for.
	if (bLay)
	{
		Body->SetRelativeTransform(BodyHungAt);
	}
}

void ACataclysmPlayerCharacter::Revive()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RespawnTimer);
	}
	// THE BODY THAT LAY IS THE CHARACTER'S AGAIN before anything below moves or dresses it.
	TakeTheBodyUpAgain();

	// A DEATH INSIDE A DUNGEON OF THE EMPIRE ENDS THE WALK OF IT, AND THIS IS
	// WHERE. Issue #41. An ordinary dungeon resolves at once, the dungeon is
	// left as clearing its last floor leaves it, and the lethality mode's days
	// are charged. `ACataclysmDungeonGameMode::EndTheDungeonForADeath` does all
	// of it, decides whether any of it applies, and reads the playtest switch
	// `Cataclysm.DeathKeepsThePlayerInTheDungeon`.
	//
	// HERE AND NOT IN `HandleDeath`, which runs inside the blow that killed.
	// The comment at the end of that function has the reason.
	//
	// WHILE THE CHARACTER IS STILL MARKED DEAD, WHICH IS WHY IT IS ABOVE
	// `ClearDead`. Leaving a dungeon takes its rules off the character, and
	// the character's health is nought until the refill further down. A write
	// to health at nought raises a death for any character not marked dead --
	// `UCataclysmVitalAttributeSet::NotifyIfHealthReachedZero` -- so one line
	// lower, a rule that wrote health on its way off could kill the character
	// a second time as it stood up.
	//
	// ONLY FOR A CHARACTER THAT IS DEAD, which is the refusal `ClearDead` makes
	// below. Run on the living this would end a dungeon nobody died in.
	//
	// BEFORE THE PLACING AND BEFORE THE REFILL. The placing below still finds
	// the floor, which leaving a dungeon does not take down. The refill reads
	// the maximums, and a floor rule that had lowered one is off by then.
	//
	// THE SAME LOOKUP THE PLACING BELOW MAKES, for the reason given there: a
	// test world has no authority game mode to ask.
	// THE DUNGEON WHOSE WALK THIS DEATH ENDED, for the trip back to the capital at the end. Issue #2733 slice 3.
	ACataclysmDungeonGameMode* WalkEndedIn = nullptr;
	if (IsAwaitingRespawn())
	{
		if (ACataclysmDungeonGameMode* DungeonDiedIn =
				ACataclysmDungeonGameMode::InWorld(GetWorld()))
		{
			// AND THE PLAYER IS TOLD WHAT IT COST, for `DeathCostNoticeSeconds` from now, in the words the empire
			// screen uses. Only for a death that ended a walk: one that did not cost nothing. Issue #41, ruled
			// 2026-11-02.
			const bool bTheWalkEnded = DungeonDiedIn->EndTheDungeonForADeath();
			if (bTheWalkEnded)
			{
				WalkEndedIn = DungeonDiedIn;
				PostNotice(DungeonDiedIn->DeathCostLine());
			}
		}
	}

	if (!UCataclysmSkillEffects::ClearDead(this))
	{
		// Not dead, so there is nothing to undo. Refilling here anyway would make
		// this a free heal for anything that called it by mistake.
		return;
	}

	// MOVED BEFORE REFILLING, so a character that comes back in the middle of the
	// pack that killed it is somewhere else by the time it has health to lose.

	// IN A DUNGEON THE PLAYER START IS THE WRONG PLACE, AND IT IS WRONG BY A
	// WHOLE FLOOR. Issue #1103. `HandleDeath` records the first `APlayerStart`
	// in the level, which is right for a hand-built level and wrong for a
	// generated one: a dungeon floor is generated at run time and the player
	// start is wherever the map happens to have put it.
	// `ACataclysmDungeonGameMode::StartPlay` says exactly that in its own
	// comment -- "the player start is wherever the map put it, and where the
	// player arrives is decided by the generator and is different every floor"
	// -- and moves the player to the entrance when it first arrives. Reviving
	// did not, so dying in `L_Dungeon` put the player off the floor.
	//
	// `PlaceAtEntrance` RATHER THAN A LOCATION OF OUR OWN, because standing a
	// pawn on a floor is not a `SetActorLocation`. A character is a capsule
	// whose origin is its middle, so it has to be raised by its own half height,
	// read off the pawn because the designed classes are not all the same size.
	// That arithmetic exists in one place already.
	//
	// FOUND BY WALKING THE LEVEL RATHER THAN BY `GetAuthGameMode`. Both find the
	// same object in the running game, and only this one can be tested: the
	// world `CataclysmTestWorld::MakeWorldThatHasBegunPlay` builds has no
	// authority game mode on purpose, and `UWorld::AuthorityGameMode` is
	// private, so no test can supply one. It is the same lookup `HandleDeath`
	// makes to find a player start, and a revival happens once per death.
	bool bPlacedByTheDungeon = false;
	if (UWorld* World = GetWorld())
	{
		for (TActorIterator<ACataclysmDungeonGameMode> It(World); It; ++It)
		{
			bPlacedByTheDungeon = It->PlaceAtEntrance(this);
			break;
		}
	}

	// AND EVERY OTHER LEVEL KEEPS WHAT IT HAD. `PlaceAtEntrance` also answers
	// false inside a dungeon whose floor has not been built, which is worth
	// falling back from rather than leaving the player wherever it fell.
	// Swept off, because the destination is a spawn point and a sweep from where
	// the body fell would stop against the first thing in the way.
	if (!bPlacedByTheDungeon)
	{
		const FVector Was = GetActorLocation();
		SetActorLocationAndRotation(RespawnLocation, RespawnRotation,
									/*bSweep=*/false, nullptr,
									ETeleportType::TeleportPhysics);

		// AN INSTANT RELOCATION, not ground walked; the dungeon's own placement says so itself. Issue #2388.
		UCataclysmMovement::NoteRelocatedInstantly(this, Was);
	}

	// EVERYTHING TEMPORARY ON THE CHARACTER GOES, AND IT GOES BEFORE THE REFILL.
	// Issues #1535 and #1013, the project owner's ruling of 2026-09-10: the
	// passive tree, equipment, and anything that says it is permanent keep
	// working, and every temporary buff, debuff and stack is cleared, the health
	// debt with them. The owner's answers of the same day add both kinds of
	// cooldown, a skill's and a passive node's.
	// `UCataclysmAbilitySystemComponent::ClearWhatDeathEnds` lists what that
	// removes and what it keeps.
	//
	// NOTHING ELSE WOULD DO IT. A player's ability system is on the player state,
	// which survives the death, so a stack, a curse or a debt held there is still
	// held when the character stands up. Issue #1535 found Infernal Brand's
	// stacks surviving that way, so the first hit after a respawn could set off a
	// brand built up before the death.
	//
	// BEFORE THE REFILL, BECAUSE THE REFILL READS THE MAXIMUMS. An effect that
	// lowered one -- the dungeon modifier Wasting Sickness describes one --
	// would otherwise be refilled to the lowered figure and then lifted, and
	// the character would stand up short of full. That row was called
	// Withering Touch until 2026-09-13; it was renamed because an enemy
	// modifier of the same name describes a different effect.
	//
	// AFTER `ClearDead` HAS REFUSED A CHARACTER THAT WAS NOT DEAD, for the reason
	// the refill is after it: run on the living, this would be a free cleanse.
	if (UCataclysmAbilitySystemComponent* Cataclysm =
			Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponent()))
	{
		const FCataclysmWhatDeathEnded Ended = Cataclysm->ClearWhatDeathEnds();

		// AT `Log` AND NOT `Verbose`, for the reason the death line in
		// `HandleDeath` gives (that line is at `Display` since issue #2749): a
		// respawn is rare, and what it cleared is what somebody reading a play
		// session after a death needs to know.
		UE_LOG(LogCataclysm, Log,
			   TEXT("%s stood back up. The respawn removed %d timed effects, %d "
					"of them cooldowns, and %d stacks, cleared %.0f health owed, "
					"and ended %d running buffs."),
			   *GetName(), Ended.TimedEffects, Ended.Cooldowns, Ended.Stacks,
			   Ended.HealthOwed, Ended.BuffsEnded);
	}

	// THE THREE VITALS COME BACK FULL, NOT PARTIAL. No document says what a player
	// comes back with, so the least surprising reading is the one every game in
	// the genre uses: a respawned character is whole and what it lost is measured
	// in the world rather than on the character. Written as the base value rather
	// than through a gameplay effect because there is no heal effect in the
	// project and inventing one to serve a placeholder would be the larger change.
	//
	// THE CLASS RESOURCE IS THE EXCEPTION AND IS EMPTIED. See below.
	if (UAbilitySystemComponent* AbilitySystem = GetAbilitySystemComponent())
	{
		AbilitySystem->SetNumericAttributeBase(
			UCataclysmVitalAttributeSet::GetHealthAttribute(),
			AbilitySystem->GetNumericAttribute(
				UCataclysmVitalAttributeSet::GetMaxHealthAttribute()));
		// WHOLE, LESS WHAT IS RESERVED. Issue #1833, ruled 2026-09-30.
		if (UCataclysmAbilitySystemComponent* Holding =
				Cast<UCataclysmAbilitySystemComponent>(AbilitySystem))
		{
			Holding->HoldHealthToUnreserved();
		}
		AbilitySystem->SetNumericAttributeBase(
			UCataclysmVitalAttributeSet::GetEnergyShieldAttribute(),
			AbilitySystem->GetNumericAttribute(
				UCataclysmVitalAttributeSet::GetMaxEnergyShieldAttribute()));
		AbilitySystem->SetNumericAttributeBase(
			UCataclysmVitalAttributeSet::GetManaAttribute(),
			AbilitySystem->GetNumericAttribute(
				UCataclysmVitalAttributeSet::GetMaxManaAttribute()));
		// AND MANA WHOLE LESS WHAT A HELD AURA RESERVES, as health is above. Ruled 2026-11-27.
		if (UCataclysmAbilitySystemComponent* Holding =
				Cast<UCataclysmAbilitySystemComponent>(AbilitySystem))
		{
			Holding->HoldManaToUnreserved();
		}

		// AND THE CLASS RESOURCE IS EMPTIED, WHICH IS THE OPPOSITE DIRECTION.
		// Issue #956, decided by the project owner on 2026-08-26.
		//
		// A RESPAWN IS THE LARGEST AMOUNT OF HEALTH A CHARACTER EVER GETS BACK AT
		// ONCE, and the Masochist's whole rule is that health coming back takes
		// Fervour with it. Leaving it alone let a player bank a full bar through a
		// death, which is a reason to die. The rule the class is built on has no
		// exception for respawning, so neither does this.
		//
		// ONE ANSWER FOR ALL FOUR CLASSES, not four. The other three generators do
		// not exist yet; this is the resource attribute every class shares, so
		// whatever they fill it with, a respawn empties it.
		//
		// WRITTEN DIRECTLY RATHER THAN THROUGH THE HEALING PATH, for the same
		// reason the three refills above are. The refills do not run through
		// `UCataclysmRegeneration::TopUp`, so they never removed any Fervour of
		// their own accord -- that is exactly why this line has to exist rather
		// than falling out of the refill.
		const FCataclysmFervourSource FervourLogSource(AbilitySystem, TEXT("emptied on respawn"));
		AbilitySystem->SetNumericAttributeBase(
			UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(),
			0.0f);
	}

	// MOVE_Walking rather than whatever it was, because what it was is MOVE_None:
	// HandleDeath set that and DisableMovement does not remember the previous
	// mode.
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->SetMovementMode(MOVE_Walking);
	}

	// AND THE CHARACTER STANDS BACK UP. Issue #1124. `PlayDeathAnimation` put
	// the mesh into single-node mode so the corpse would hold the last frame of
	// its death clip, and nothing else would ever take it out again: without
	// this the revived character walks around frozen in the pose it died in.
	//
	// THE ANIMATION BLUEPRINT ONLY, NOT THE WHOLE BODY. The mesh and the six
	// death clips were loaded once at BeginPlay and are still loaded, so there
	// is nothing to reload -- only the animation mode to put back.
	ResolveAnimationBlueprint(GetMesh());

	if (APlayerController* Driver = Cast<APlayerController>(GetController()))
	{
		EnableInput(Driver);
	}

	// AND THE SAVE IS WRITTEN AGAIN, NOW THE DEATH IS PAID FOR. Issue #753, the start-up step, ruled 2026-10-30. The
	// record on disk holds the character dead, from `HandleDeath`, and a load runs the death again from such a record;
	// written here, after the dungeon is ended, the days charged and the character standing, the record holds the
	// death as paid. LAST, so the record holds everything above. Asynchronous, as every write but the death's is.
	UCataclysmSaveWriter::NoteTriggerIn(GetWorld(), ECataclysmSaveTrigger::DeathProcessed);

	// AND, WHEN THE DEATH ENDED A WALK, BACK TO THE CAPITAL: the design's "respawns the player at the capital". After
	// everything above, so the hand-over holds the character standing, whole and paid for. The notice above goes with
	// this level; the empire map in the capital shows the same words. Issue #2733 slice 3, ruled 2026-11-17. A death
	// that ended no walk -- with no dungeon bound, or under the playtest switch -- stands the player back up here, as
	// before. A death in an arena of the Cataclysm's own dungeon ends the walk and loses the run since issue #3034, and
	// so does a death by the player's corrupted double in any dungeon of the empire since issue #2693, so both come here
	// too, and the capital is the next run's, begun at the same tier.
	if (WalkEndedIn != nullptr)
	{
		WalkEndedIn->ReturnToTheCapital();
	}
}

bool ACataclysmPlayerCharacter::IsAwaitingRespawn() const
{
	return UCataclysmSkillEffects::IsDead(this);
}

bool ACataclysmPlayerCharacter::SkillPoolNoticeIsUpAt(float WorldSeconds) const
{
	// UP FROM THE MOMENT IT WAS POSTED UNTIL `SkillPoolNoticeSeconds` AFTER IT, both ends included, as the death cost's.
	if (SkillPoolNoticePostedAt < 0.0f || SkillPoolNotice.IsEmpty())
	{
		return false;
	}
	const float Since = WorldSeconds - SkillPoolNoticePostedAt;
	return Since >= 0.0f && Since <= SkillPoolNoticeSeconds;
}

FString ACataclysmPlayerCharacter::SkillPoolNoticeAt(float WorldSeconds) const
{
	return SkillPoolNoticeIsUpAt(WorldSeconds) ? SkillPoolNotice : FString();
}

FString ACataclysmPlayerCharacter::SkillPoolNoticeFor(const FString& Weapon, int32 Built, int32 NotBuilt)
{
	// THE WEAPON NAMED WHEN ONE WAS ADDED, "The Fist adds"; else "Your weapons add". The skills that do something are
	// counted first, and the ones that are not built yet after them, so the count a player can use is the one read.
	const FString Who =
		Weapon.IsEmpty() ? FString(TEXT("Your weapons add")) : FString::Printf(TEXT("The %s adds"), *Weapon);
	const auto Skills = [](int32 Count)
	{
		return FString::Printf(TEXT("%d skill%s"), Count, Count == 1 ? TEXT("") : TEXT("s"));
	};
	FString What;
	if (Built > 0 && NotBuilt > 0)
	{
		What = FString::Printf(TEXT("%s to your pool, and %d not built yet"), *Skills(Built), NotBuilt);
	}
	else if (Built > 0)
	{
		What = FString::Printf(TEXT("%s to your pool"), *Skills(Built));
	}
	else
	{
		What = FString::Printf(TEXT("%s not built yet to your pool"), *Skills(NotBuilt));
	}
	return FString::Printf(TEXT("%s %s. Press K, or click a skill box, to choose."), *Who, *What);
}

void ACataclysmPlayerCharacter::NoteSkillsAddedToThePool(const TArray<FCataclysmWeaponSkill>& PoolBefore,
														 const TArray<FString>& TypesBefore)
{
	// NEW TO THE POOL AND ON NO KEY: a skill the change put on a key needs no telling, and one already in the pool was
	// told of before. Rows, not names, since two weapons can make skills of one name.
	TSet<FName> Before;
	for (const FCataclysmWeaponSkill& Skill : PoolBefore)
	{
		Before.Add(Skill.RowName);
	}
	TSet<FName> OnKeys;
	for (const FCataclysmWeaponSkill& Skill : WeaponSlots->GetAvailableSkills())
	{
		OnKeys.Add(Skill.RowName);
	}
	int32 Built = 0;
	int32 NotBuilt = 0;
	for (const FCataclysmWeaponSkill& Skill : WeaponSlots->GetSkillPool())
	{
		if (Skill.RowName.IsNone() || Before.Contains(Skill.RowName) || OnKeys.Contains(Skill.RowName))
		{
			continue;
		}
		if (UCataclysmWeaponSkills::IsBuilt(Skill))
		{
			++Built;
		}
		else
		{
			++NotBuilt;
		}
	}
	if (Built + NotBuilt == 0)
	{
		return;
	}

	// THE WEAPON NAMED ONLY WHEN THE CHANGE ADDED EXACTLY ONE WEAPON TYPE.
	TArray<FString> Added;
	for (const FString& Type : WeaponSlots->GetWornWeaponTypes())
	{
		if (!TypesBefore.Contains(Type))
		{
			Added.AddUnique(Type);
		}
	}
	const FString Weapon = Added.Num() == 1 ? Added[0] : FString();
	SkillPoolNotice = SkillPoolNoticeFor(Weapon, Built, NotBuilt);
	SkillPoolNoticePostedAt = GetWorld() ? static_cast<float>(GetWorld()->GetTimeSeconds()) : 0.0f;
	FCataclysmPlayLoopLog::Say(FCataclysmPlayLoopLog::SkillsAddedLine(Weapon, Built, NotBuilt));
}

void ACataclysmPlayerCharacter::PostDoubleWarning(const FString& Words)
{
	DoubleWarning = Words;
	DoubleWarningPostedAt = GetWorld() ? static_cast<float>(GetWorld()->GetTimeSeconds()) : 0.0f;
}

bool ACataclysmPlayerCharacter::DoubleWarningIsUpAt(float WorldSeconds) const
{
	// UP FROM THE MOMENT IT WAS POSTED UNTIL ITS SECONDS AFTER IT, both ends included, as the two notices beside it.
	if (DoubleWarningPostedAt < 0.0f || DoubleWarning.IsEmpty())
	{
		return false;
	}
	const float Since = WorldSeconds - DoubleWarningPostedAt;
	return Since >= 0.0f && Since <= FCataclysmDoubleWarning::Seconds;
}

FString ACataclysmPlayerCharacter::DoubleWarningAt(float WorldSeconds) const
{
	return DoubleWarningIsUpAt(WorldSeconds) ? DoubleWarning : FString();
}

void ACataclysmPlayerCharacter::PostNotice(const FString& Notice)
{
	const UWorld* World = GetWorld();
	DeathCostNotice = Notice;
	DeathCostNoticePostedAt = World != nullptr ? static_cast<float>(World->GetTimeSeconds()) : 0.0f;
}

bool ACataclysmPlayerCharacter::DeathCostNoticeIsUpAt(float WorldSeconds) const
{
	// UP FROM THE MOMENT IT WAS POSTED UNTIL `DeathCostNoticeSeconds` AFTER IT, both ends included, the form
	// `UCataclysmCombatOverlay::NegatedTextFor` uses for its own timed word.
	if (DeathCostNoticePostedAt < 0.0f || DeathCostNotice.IsEmpty())
	{
		return false;
	}
	const float Since = WorldSeconds - DeathCostNoticePostedAt;
	return Since >= 0.0f && Since <= DeathCostNoticeSeconds;
}

FString ACataclysmPlayerCharacter::DeathCostNoticeAt(float WorldSeconds) const
{
	return DeathCostNoticeIsUpAt(WorldSeconds) ? DeathCostNotice : FString();
}

UAbilitySystemComponent* ACataclysmPlayerCharacter::GetAbilitySystemComponent() const
{
	if (const ACataclysmPlayerState* PS = GetPlayerState<ACataclysmPlayerState>())
	{
		return PS->GetAbilitySystemComponent();
	}
	return nullptr;
}

void ACataclysmPlayerCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);

	// Server path. The player state exists by the time possession happens.
	InitAbilityActorInfo();

	// THE CLASS STAT LINE, WHICH NOTHING APPLIED UNTIL ISSUE #806. Without it
	// the player kept the placeholder 100 health that
	// UCataclysmVitalAttributeSet's constructor writes, and whose own comment
	// says the real values come from a class stat line. A Brute deals 35 a hit,
	// so three of them killed the character and no dungeon floor could be
	// finished.
	//
	// HERE AND NOT IN InitAbilityActorInfo, AND THE DIFFERENCE IS NOT COSMETIC.
	// That function is documented as safe to run twice and really does: the
	// server reaches it from here and a client from OnRep_PlayerState. Writing a
	// whole stat line from it would overwrite any attribute something else had
	// already set, and would refill the character's health every time it ran.
	// Cataclysm.Player.MovementSpeedFollowsTheAttribute caught exactly that --
	// it sets the movement speed attribute before wiring the pawn up, and a stat
	// line applied from InitAbilityActorInfo overwrote it. Possession happens
	// once, which is what "this character is starting" actually means.
	//
	// WRITING THE MovementSpeed ATTRIBUTE FIRES THE HANDLER InitAbilityActorInfo
	// bound a moment ago, so the pawn's walking speed follows from this without
	// being applied again here.
	ApplyChosenClassStats();

	// AND WHAT THE PLAYER CHOSE WHEN THE CHARACTER WAS CREATED, which is where a
	// character coming back from the capital gets its weapon and its damage type
	// back. It does nothing at all when nobody has chosen, so every character
	// that existed before the creator did keeps exactly what it had. Issue #50.
	//
	// AFTER THE STAT LINE, NOT BEFORE. Changing the worn weapon broadcasts
	// EquipmentChanged, which applies the whole stat line again through
	// UCataclysmEquipmentComponent::RefreshAttributes. Doing it first would mean
	// the line was applied twice, and the second application is the one with the
	// right weapon in hand.
	ApplyCreationChoice();

	// AND ITS LOOK, when its state already holds one. A load or the creator sets it after possession, and dresses then.
	WearLook();
}

void ACataclysmPlayerCharacter::ApplyChosenClassStats()
{
	UCataclysmAbilitySystemComponent* ASC =
		Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponent());
	if (!ASC)
	{
		return;
	}

	// THROUGH THE EQUIPMENT COMPONENT, WHICH IS THE ONE PLACE THAT KNOWS EVERY
	// SOURCE A CHARACTER'S STATS COME FROM. Issue #1054.
	//
	// WHAT THIS USED TO DO AND WHY IT WAS WRONG. It gathered the class line, the
	// worn items, the weapons' swing rate and the spent attribute points itself,
	// and left the passive tree out -- because `RefreshAttributes` was where the
	// tree had been joined in and this was a second, older copy of the same
	// gathering. A character arriving in the world with points already spent got
	// nothing for them until it happened to change a worn item. The four sources
	// are now named in exactly one place.
	//
	// THE POOLS ARE FILLED, AND ONLY HERE. This runs from PossessedBy, which
	// happens once, and "this character is starting" is the one case where
	// health, mana and shield should go to their maximums.
	if (Equipment)
	{
		Equipment->RefreshAttributes(ASC, ECataclysmPoolFill::FillToMaximum);
		return;
	}

	// NO EQUIPMENT COMPONENT AT ALL: the class line and the spent attribute
	// points, and nothing that has to be read off an item. `Equipment` is a
	// default subobject and so is never null on a character the engine built,
	// but this function has always guarded it and a possessed character with no
	// stat line at all would be worse than one with a partial one.
	TMap<FName, float> Bases;

	// THE EIGHT ATTRIBUTES THE CHARACTER HAS SPENT POINTS ON. Issue #50.
	// They are a base rather than a modifier because no class line can state how
	// many points a particular character has spent.
	// THE LEVEL COMES FROM THE PLAYER STATE AND NOT FROM Cataclysm.PlayerLevel
	// ANY MORE. Reading the console variable here could not see a level the
	// character had gained, and a character that levels up has to resolve its
	// stat line at the level it now is. `GetCharacterLevel` still falls back to
	// that console variable until a level has been earned or loaded, so setting
	// it before pressing Play works exactly as it did. Issue #50.
	int32 Level = UCataclysmPlayerClassStats::ChosenLevel();
	if (const ACataclysmPlayerState* State = GetPlayerState<ACataclysmPlayerState>())
	{
		UCataclysmPlayerClassStats::MergeAttributeBases(
			State->AttributePointsThatCount(), Bases);
		Level = State->GetCharacterLevel();
	}

	UCataclysmPlayerClassStats::ApplyTo(
		ASC, UCataclysmPlayerClassStats::LoadTable(),
		UCataclysmPlayerClassStats::ChosenClass(),
		Level,
		// NO MODIFIERS AT ALL, because every one of them would have come off a
		// worn item or the passive tree, and both are read through the equipment
		// component this branch does not have.
		nullptr,
		// A CHARACTER STARTING. This runs from PossessedBy, which happens once,
		// so filling the pools is right here and is exactly what it did before.
		// OnEquipmentChanged is the path that must not fill them.
		ECataclysmPoolFill::FillToMaximum,
		&Bases);
}

ECataclysmWearResult ACataclysmPlayerCharacter::WearPastTheThreshold(int32 CarriedSlot,
																	 const FCataclysmItem* AskedAbout,
																	 ECataclysmGearSlot& OutSlot)
{
	return WearPastTheThreshold(CarriedSlot, AskedAbout, OutSlot, ECataclysmGearSlot::Count);
}

ECataclysmWearResult ACataclysmPlayerCharacter::WearPastTheThreshold(int32 CarriedSlot,
																	 const FCataclysmItem* AskedAbout,
																	 ECataclysmGearSlot& OutSlot,
																	 ECataclysmGearSlot Into)
{
	ACataclysmPlayerState* State = GetPlayerState<ACataclysmPlayerState>();
	// THE SLOT THE QUESTION WAS ABOUT, issue #837's slice 3: `Count` is `Equip`'s choice, as before it.
	const bool bCrosses = UCataclysmWearing::CrossingFor(Inventory, Equipment, CarriedSlot, 0, Into).Crosses();
	const bool bWasMarked = State && State->IsMarkedByConsumption();

	// MARKED FIRST, so the character record the equip writes already holds it. See the header.
	if (bCrosses && State) { State->MarkByConsumption(); } // The Consumption mark's: set before the equip writes.

	ECataclysmGearSlot Went = ECataclysmGearSlot::Count;
	const ECataclysmWearResult Result = AskedAbout
		? UCataclysmWearing::WearAfterConfirming(Inventory, Equipment, CarriedSlot, *AskedAbout, Went, 0, Into)
		: UCataclysmWearing::WearFromCarried(Inventory, Equipment, CarriedSlot, Went, /*bConfirmedPastThreshold=*/true,
											 0, Into);
	const bool bWorn = Result == ECataclysmWearResult::Worn || Result == ECataclysmWearResult::Swapped;
	if (bWorn)
	{
		OutSlot = Went;
	}

	// AN EQUIP THAT DID NOT HAPPEN TAKES BACK THE MARK IT SET, and says so to the record as well.
	if (bCrosses && State && !bWorn && !bWasMarked)
	{
		State->ClearConsumptionMark();
		UCataclysmSaveWriter::NoteTriggerIn(GetWorld(), ECataclysmSaveTrigger::InventoryChanged);
	}

	// AND THE BUILD THE DOUBLE WEARS, CAPTURED AFTER THE EQUIP, so it holds the item that crossed: the owner's decision
	// of 2026-11-02 (O4), "the double is the character as it was at the crossing". The mark stays set first, above,
	// so the record the equip wrote already holds it; the capture then writes the record again, so the last record
	// written holds the mark AND the build (writes to one slot run in launch order). ONLY WHEN NONE IS HELD: a
	// character already marked keeps the build of the crossing that marked it, so taking gear off and crossing again
	// cannot weaken its double; a character marked before the record kept builds (version 6) gets one here.
	if (bCrosses && bWorn && State && !State->HoldsConsumptionBuild())
	{
		State->SetConsumptionBuild(FCataclysmPlayerBuild::Of(*this)); // The capture's: after the equip (O4).
		UCataclysmSaveWriter::NoteTriggerIn(GetWorld(), ECataclysmSaveTrigger::InventoryChanged);
	}
	return Result;
}

TArray<FString> ACataclysmPlayerCharacter::NamesGrantedOnKey(ECataclysmAbilitySlot Key) const
{
	TArray<FString> Names;
	const UAbilitySystemComponent* Abilities = GetAbilitySystemComponent();
	const FGameplayTag KeyTag = CataclysmAbilitySlots::Tag(Key);
	if (!Abilities || !KeyTag.IsValid())
	{
		return Names;
	}
	// THE SAME TEST THE PRESS MAKES, `HasTagExact` on the spec's dynamic source tags, and THE SAME INSTANCE THE SKILL
	// BAR NAMES, the primary instance, since the skill's name is stamped there and not on the class default object.
	for (const FGameplayAbilitySpec& Spec : Abilities->GetActivatableAbilities())
	{
		if (!Spec.Ability || !Spec.GetDynamicSpecSourceTags().HasTagExact(KeyTag))
		{
			continue;
		}
		const UCataclysmGameplayAbility* Granted = Cast<UCataclysmGameplayAbility>(
			Spec.GetPrimaryInstance() ? Spec.GetPrimaryInstance() : Spec.Ability.Get());
		Names.Add(Granted ? Granted->DisplayedName() : Spec.Ability->GetName());
	}
	return Names;
}

FString ACataclysmPlayerCharacter::HandsAndKeysLine() const
{
	TArray<FString> Hands;
	for (const ECataclysmGearSlot Hand : UCataclysmGearSlots::WeaponSlots())
	{
		const FCataclysmItem* Held = Equipment ? Equipment->EquippedAt(Hand) : nullptr;
		Hands.Add(FString::Printf(TEXT("hand %d %s"), Hand == ECataclysmGearSlot::Weapon1 ? 1 : 2,
								  Held ? *Held->Base.ToString() : TEXT("empty")));
	}

	// EACH KEY FROM BOTH SOURCES: the row the weapon slots' list holds on it, and the name the skill bar draws, which it
	// reads off the ability granted with that key's tag. A display drawn from the wrong source would show as the two
	// disagreeing.
	TArray<FString> Keys;
	for (const FCataclysmSkillBarSlot& Box : UCataclysmSkillBar::Read(this))
	{
		const FCataclysmWeaponSkill* Listed = WeaponSlots
			? WeaponSlots->GetAvailableSkills().FindByPredicate(
				  [&Box](const FCataclysmWeaponSkill& Skill) { return Skill.Slot == Box.Slot; })
			: nullptr;
		// AND HOW MANY GRANTED ABILITIES CARRY THE KEY'S TAG: a press activates every one, so more than one is a grant
		// that was not taken back.
		Keys.Add(FString::Printf(TEXT("%s %s (bar: %s; granted on the key: %d)"),
								 *ACataclysmPlayerState::SkillSlotName(Box.Slot),
								 Listed && !Listed->RowName.IsNone() ? *Listed->RowName.ToString()
																	  : (Listed ? *Listed->Name : TEXT("-")),
								 Box.bFilled ? *Box.Name : TEXT("empty"), NamesGrantedOnKey(Box.Slot).Num()));
	}
	return FString::Printf(TEXT("Weapons and keys: %s; %s."), *FString::Join(Hands, TEXT(", ")),
						   *FString::Join(Keys, TEXT(", ")));
}

void ACataclysmPlayerCharacter::OnEquipmentChanged()
{
	if (UCataclysmAbilitySystemComponent* ASC =
			Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponent()))
	{
		if (Equipment)
		{
			Equipment->RefreshAttributes(ASC);

			// AND A SECOND TWO-HANDED WEAPON GOES BACK WHEN THE CHANGE OF GEAR
			// TOOK BOTH HANDS FULL AWAY. Ruled 2026-10-10 (J3). Since 2026-10-09
			// taking gear off can do that: gear can grant class points, and the
			// passive point that grants the option may count only because of
			// them. The stat line refreshed on the line above is what says
			// whether the option is still held, so this is asked after it.
			// `ACataclysmPlayerState::RefreshCharacterStats` asks the same after
			// a change to the allocation, and still does.
			//
			// IF A WEAPON CAME OFF, THIS CALL STOPS HERE, and that is what keeps
			// one change of gear from filling the ability slots twice. Taking the
			// weapon off announces a change of gear, so this function has already
			// run a second time, inside the call below, for the gear as it now is:
			// it refreshed the stat line, found no second weapon to hand back,
			// filled the ability slots and drew the hands. Those are the only
			// three things this function does, so nothing is left for this outer
			// call to do, and doing the last two again is the double grant issue
			// #1214 records.
			//
			// TO THE BAG AND TO THE FLOOR BOTH COUNT. Every other answer means no
			// weapon moved and nothing was announced, and this call goes on.
			const ECataclysmWearResult HandedBack =
				UCataclysmWearing::ReturnSecondTwoHandedWeapon(
					Inventory, Equipment, GetWorld(),
					UCataclysmDropSpawner::DropSpotInFrontOf(*this));
			if (HandedBack == ECataclysmWearResult::TakenOff
				|| HandedBack == ECataclysmWearResult::Dropped)
			{
				return;
			}
		}
	}

	// THE WEAPON DECIDES WHICH ABILITIES EXIST, so a change to what is worn
	// has to reach the ability slots and not only the numbers. EquipWeaponType
	// takes back everything it granted before it grants again, so calling it
	// for a change that was not a weapon refills the same six slots with the
	// same six abilities rather than doubling them.
	//
	// AND WHAT THE CHANGE ADDED TO THE POOL ON NO KEY IS SAID, since issue #837 slice 2 (the owner's Q4 of 2026-11-24):
	// slice 1 leaves the keys as they are, so a new weapon's skills wait in the pool, and the player is told where to
	// choose them. NOT FOR A LOAD, whose one announcement comes here too: what a loaded character carries is not news.
	const TArray<FCataclysmWeaponSkill> PoolBefore =
		WeaponSlots ? WeaponSlots->GetSkillPool() : TArray<FCataclysmWeaponSkill>();
	const TArray<FString> TypesBefore = WeaponSlots ? WeaponSlots->GetWornWeaponTypes() : TArray<FString>();
	FillAbilitySlotsFromWornWeapon();
	// WHERE EACH WEAPON WENT AND WHAT EACH KEY HOLDS, after every change of gear. Issue #2982: the owner reported a
	// second weapon replacing the skills on the keys, and no test reproduced it, so a repeat in play says the answer.
	UE_LOG(LogCataclysm, Log, TEXT("%s"), *HandsAndKeysLine());
	if (WeaponSlots && !(Equipment && Equipment->IsAnnouncingARestore()))
	{
		NoteSkillsAddedToThePool(PoolBefore, TypesBefore);
	}

	// AND WHAT IS IN THE CHARACTER'S HANDS. Issue #1125. Before this a player
	// could equip a Greataxe and see nothing change at all.
	//
	// ON EVERY EQUIPMENT CHANGE RATHER THAN ONLY A WEAPON ONE, which costs a
	// table lookup for a change of boots and is what makes taking a weapon off
	// reliably clear the hand. This function already recomputes the whole stat
	// line for a change of boots for the same reason.
	RefreshWeaponMeshes();
	// AND WHAT IS WORN NOW IS SEEN IN THE HAND, though the weapon thrown before the change still flies (ruled 2026-12-30), and the clip that let go
	// is asked no more.
	FillTheHand();
	FCataclysmEmptyHand::Fill(*this);
	// AND WHAT IS WORN IS SEEN ON THE FIGURE, at once: put on, taken off, another base at the forge, a save's gear put back.
	// The hit area, the reach and the speed are the capsule's and the numbers', and no piece changes them.
	WearLook();
}

void ACataclysmPlayerCharacter::FillAbilitySlotsFromWornWeapon(
	ECataclysmWeaponExpected Expected)
{
	if (!WeaponSlots)
	{
		return;
	}

	// THE ITEMS AND THE TYPE ARE TWO DIFFERENT QUESTIONS, and until issue #840
	// only the type was asked. **The type decides which six skills exist. The
	// items decide what a swing is worth**, and only the first of those is this
	// function's business.
	//
	// NOTHING ABOUT DAMAGE HAPPENS HERE. Since issue #845 the attack damage and
	// attack speed attributes are written in one place only,
	// UCataclysmPlayerClassStats::ApplyTo, from the modifiers every worn item
	// supplies. UCataclysmEquipmentComponent::RefreshAttributes runs it whenever
	// equipment changes, which is the first half of OnEquipmentChanged above.
	//
	// EVERY WORN WEAPON AND EVERY TYPE THEY CARRY, since issue #837 layer 2. The
	// slots pool each weapon with the types that weapon carries itself (the
	// owner's "Each weapon its own types", 2026-12-03) and fill each slot from it
	// by default: the types in fill order, the creation type first when a worn
	// weapon carries it (Q11), and the weapons in slot order, the first OCCUPIED
	// slot first, so a lone weapon in the second hand is the first weapon. With
	// nothing worn the carried list is the creation type alone, for the starting
	// weapon below, and the list of weapons with their types is empty.
	ACataclysmPlayerState* Chooser = GetPlayerState<ACataclysmPlayerState>();
	const FName CreationType = Chooser ? Chooser->GetChosenDamageType()
									   : UCataclysmCharacterCreation::DefaultDamageType;

	// AND THE PLAYER'S CHOSEN SKILLS, since issue #837 layer 3, handed over before every fill as the types are. None
	// with no player state, which is the default fill.
	WeaponSlots->UseSkillAssignment(Chooser ? Chooser->GetSkillAssignment() : TArray<FCataclysmSkillChoice>());

	// AND WHICH HELD WEAPON GIVES THE BASIC ATTACK, the skills page item of 2026-12-03, handed over the same way. None
	// with no player state, which is the first held weapon that has one.
	WeaponSlots->UseBasicAttackChoice(Chooser ? Chooser->GetBasicAttackWeaponType() : NAME_None);
	if (Equipment)
	{
		WeaponSlots->UseDamageTypes(UCataclysmWeaponSlotsComponent::InFillOrder(
			Equipment->CarriedDamageTypes(CreationType), CreationType));
		WeaponSlots->UseWeaponsCarrying(Equipment->WornWeaponsCarrying(CreationType));
	}
	const TArray<FString> WornTypes =
		Equipment ? Equipment->WornWeaponTypes() : TArray<FString>();
	if (!WornTypes.IsEmpty())
	{
		// AND WHAT EACH KEY HELD BY DEFAULT, since issue #837 slice 1 (the owner's Q1 of 2026-11-24, "the keys stay as
		// they are"): handed over before the fill and remembered again after it, so the next fill keeps every key whose
		// skill is still in the pool. Only a fill from worn weapons is remembered.
		//
		// AND WHAT LEFT A KEY WITH ITS WEAPON (`DefaultsForTheFill`), so it is back when the weapon is. 2026-12-24.
		const TArray<FCataclysmWeaponSkill> PoolBefore = WeaponSlots->GetSkillPool();
		WeaponSlots->UseRememberedDefaults(Chooser ? Chooser->DefaultsForTheFill() : TArray<FCataclysmSkillChoice>());
		WeaponSlots->EquipWeaponTypes(WornTypes);
		if (Chooser)
		{
			Chooser->NoteWhatLeftWithItsWeapon(PoolBefore, WeaponSlots->GetSkillPool());
			Chooser->RememberDefaults(WeaponSlots->GetAvailableSkills());
		}
		return;
	}

	// NO WEAPON WORN, SO NOTHING IS HANDED OVER OR REMEMBERED (slice 1's R4): the starting weapon type below is a
	// stand-in, and keys remembered from it would hold its skills over the first real weapon's. WHAT WAS REMEMBERED IS
	// FORGOTTEN ONLY WHEN A WEAPON WAS EXPECTED: at possession, before the weapon goes on (`NotYet`), the player state
	// may be carrying a character's keys into a new pawn (the player state outlives a death), and the gear put back
	// next must find them.
	WeaponSlots->UseRememberedDefaults(TArray<FCataclysmSkillChoice>());
	if (Chooser && Expected == ECataclysmWeaponExpected::Yes)
	{
		Chooser->NoteWhatLeftWithItsWeapon(TArray<FCataclysmWeaponSkill>(), TArray<FCataclysmWeaponSkill>());
		Chooser->ForgetRememberedDefaults();
	}

	// A CHARACTER WHO TOOK EVERY WEAPON OFF HOLDS NOTHING, AND HAS NO SKILL AND NO ATTACK. The project owner,
	// 2026-11-28: "Allow unarmed" and, for what an unarmed character has, "No attack for now" (issue #2983). So
	// with a weapon expected and none worn the slots are emptied: an empty fill takes every granted ability back
	// (`UCataclysmWeaponSlotsComponent::UnequipWeapon`), the basic attack included.
	//
	// THIS USED TO FILL THEM FROM THE STARTING WEAPON TYPE AND WARN, as a net under a case that could not arise while
	// `UCataclysmWearing::TakeOffInto` refused the last weapon (issue #841). With that refusal gone it is the ordinary
	// result of taking the last weapon off, and the net would hand an unarmed character the Greataxe's six skills
	// while the hands and the gear panel showed nothing: issue #840 again.
	//
	// THE STARTING WEAPON TYPE IS STILL THE STAND-IN AT POSSESSION (`NotYet`), which comes before `BeginPlay` wears
	// the starting weapon (measured 2026-08-25, issue #933); that fill is replaced as soon as the weapon goes on.
	if (Equipment && Expected == ECataclysmWeaponExpected::Yes)
	{
		WeaponSlots->EquipWeaponTypes(TArray<FString>());
		return;
	}

	WeaponSlots->EquipStartingWeapon();
}

void ACataclysmPlayerCharacter::RefillAbilitySlots()
{
	// THE SAME FILL A CHANGE OF GEAR MAKES: no stat line is written, for the reason
	// `FillAbilitySlotsFromWornWeapon` gives. Issue #837 layer 3.
	//
	// AND A SKILL A CHOICE MOVED TAKES ITS RUNNING COOLDOWN TO THE KEY IT LANDS ON. Issue #837 layer 4, ruled Q3a
	// 2026-10-25: "carry the running cooldown and charges with the skill". Here, because `AssignSkill` and
	// `ClearSkillChoice` are this function's callers, so the console obeys it as the screen does. A change of gear does
	// not come here and needs nothing: it never moves a skill to another key, only on or off them.
	const auto RowsOnKeys = [this]()
	{
		TMap<ECataclysmAbilitySlot, FName> OnKeys;
		for (const FCataclysmWeaponSkill& Skill : WeaponSlots->GetAvailableSkills())
		{
			OnKeys.Add(Skill.Slot, Skill.RowName);
		}
		return OnKeys;
	};
	const TMap<ECataclysmAbilitySlot, FName> KeysBefore =
		WeaponSlots ? RowsOnKeys() : TMap<ECataclysmAbilitySlot, FName>();
	FillAbilitySlotsFromWornWeapon();
	if (UCataclysmAbilitySystemComponent* Abilities =
			Cast<UCataclysmAbilitySystemComponent>(GetAbilitySystemComponent());
		Abilities && WeaponSlots)
	{
		Abilities->CarryCooldownsToNewKeys(KeysBefore, RowsOnKeys());
	}
}

bool ACataclysmPlayerCharacter::ApplyCreationChoice()
{
	const ACataclysmPlayerState* State = GetPlayerState<ACataclysmPlayerState>();
	if (!State || !State->HasChosenAtCreation())
	{
		// NOTHING WAS CHOSEN, SO NOTHING CHANGES, AND THAT IS THE ORDINARY CASE
		// RATHER THAN A FAILURE. Every character an automation test stands up is
		// here, and so is every character that existed before the creator did.
		return false;
	}

	if (!Equipment || !Inventory || !WeaponSlots)
	{
		UE_LOG(LogCataclysm, Warning,
			   TEXT("The creation choice cannot be applied: the character is "
					"missing its equipment, inventory or weapon slots."));
		return false;
	}

	const FName ChosenWeaponType = State->GetChosenWeaponType();
	const FName ChosenDamageType = State->GetChosenDamageType();

	const UDataTable* BaseTable = UCataclysmItemModifiers::LoadBaseTable();
	const FName ChosenBase =
		UCataclysmCharacterCreation::ItemBaseFor(BaseTable, ChosenWeaponType);
	if (ChosenBase.IsNone())
	{
		UE_LOG(LogCataclysm, Error,
			   TEXT("No row of game/Data/ItemBases.csv carries the weapon type "
					"%s, so the character cannot be given one."),
			   *ChosenWeaponType.ToString());
		return false;
	}

	// THE DAMAGE TYPE IS NOT SET ON THE WEAPON SLOTS ANY MORE, and it was until
	// issue #837 layer 2. The slots take the types the worn weapons carry at every
	// fill, and the weapon this gives carries the chosen one, so a failure to
	// change the weapon still leaves the skills agreeing with what is worn.
	WeaponSlots->SetStartingWeaponType(ChosenWeaponType.ToString());

	// ALREADY HOLDING ONE OF THE CHOSEN TYPE IS DONE, NOT REFUSED. Confirming
	// the same choice twice, or confirming a choice that only changed the damage
	// type, should not put a second axe in the bag.
	if (Equipment->EquippedWeaponType() == ChosenWeaponType.ToString())
	{
		// AND THE WEAPON ALREADY HELD CARRIES THE CHOSEN DAMAGE TYPE. Issue #857
		// layer 1. It was put on at `BeginPlay`, before the player state arrived,
		// with the default type; a changed type changes the trees, so the stat
		// line that possession wrote a moment ago is written again.
		if (Equipment->CarryCreationDamageType(ChosenWeaponType, ChosenDamageType))
		{
			State->RefreshCharacterStats();
		}
		FillAbilitySlotsFromWornWeapon();
		return true;
	}

	// ASKED BEFORE ANYTHING MOVES, which is the rule `UCataclysmWearing` keeps
	// and the reason an item is never destroyed here either. Both worn weapons may
	// come off, so there must be room for both.
	FCataclysmItem Chosen;
	Chosen.Base = ChosenBase;
	Chosen.GearLevel = 0;
	// CARRYING THE CHOSEN TYPE, as the starting weapon does. Issue #857 layer 1.
	Chosen.DamageTypes = {ChosenDamageType};
	// AND MARKED AS THE CREATION WEAPON, so a later change of only the damage
	// type finds it and no other weapon (Q-L1).
	Chosen.bMadeAtCreation = true;
	// ARRIVED AT +0, at the tier in play (#2848, slice S2).
	Chosen.GearLevelAtDrop = 0;
	Chosen.TierAtDrop = ACataclysmGameMode::DifficultyTierIn(GetWorld());

	TArray<FCataclysmItem> ComingOff;
	for (const ECataclysmGearSlot WeaponSlot : UCataclysmGearSlots::WeaponSlots())
	{
		// THE WEAPON MADE AT CREATION IS NOT COUNTED: it is dropped below, not
		// carried, so it needs no room in the bag.
		const FCataclysmItem* Worn = Equipment->EquippedAt(WeaponSlot);
		if (Worn && !Worn->bMadeAtCreation)
		{
			ComingOff.Add(*Worn);
		}
	}

	if (!Inventory->HasRoomForThese(ComingOff))
	{
		UE_LOG(LogCataclysm, Warning,
			   TEXT("The bag has no room for the %d worn weapons that would come "
					"off, so the creation choice was not applied and nothing "
					"moved."),
			   ComingOff.Num());
		return false;
	}

	FCataclysmItem CameOff;
	FCataclysmItem AlsoCameOff;
	ECataclysmGearSlot WentTo = ECataclysmGearSlot::Weapon1;
	const ECataclysmEquipResult Result =
		Equipment->Equip(Chosen, CameOff, AlsoCameOff, WentTo);

	if (Result != ECataclysmEquipResult::Equipped &&
		Result != ECataclysmEquipResult::Swapped)
	{
		UE_LOG(LogCataclysm, Error,
			   TEXT("A %s could not be worn, so the creation choice was not "
					"applied."),
			   *ChosenBase.ToString());
		return false;
	}

	// WHAT CAME OFF GOES INTO THE BAG, which was asked for the room above.
	for (const FCataclysmItem& Removed : {CameOff, AlsoCameOff})
	{
		if (Removed.Base.IsNone())
		{
			continue;
		}

		// THE WEAPON MADE AT CREATION IS DROPPED, NOT CARRIED. The project owner,
		// 2026-12-03: "every character I start gets a greataxe still. Regardless
		// of what I picked at the start." It is the starting Greataxe worn from
		// `BeginPlay` (`GiveStartingWeapon`), before anybody chose, and the choice
		// replaces it. Every other weapon that comes off is carried, the rule
		// `UCataclysmWearing` keeps.
		if (Removed.bMadeAtCreation)
		{
			continue;
		}

		Inventory->Stow(Removed);
	}

	// THE SIX ABILITY SLOTS FOLLOW THE WEAPON. `Equip` broadcasts
	// EquipmentChanged, which reaches OnEquipmentChanged, which does this --
	// but only once the ability system exists, and this is reachable from
	// possession where the order is not something to rely on. Running it twice
	// refills the same six slots with the same six abilities.
	FillAbilitySlotsFromWornWeapon();
	return true;
}

void ACataclysmPlayerCharacter::GiveStartingWeapon()
{
	if (!Equipment || StartingWeaponBase.IsNone())
	{
		return;
	}

	// ASKED RATHER THAN REMEMBERED, so that running twice cannot produce two
	// axes. InitAbilityActorInfo runs from PossessedBy and from
	// OnRep_PlayerState, and on a listen server both happen. Anything at all in
	// either weapon slot means there is nothing to do: either this already ran,
	// or the character loaded a save holding something better, and replacing
	// that would be worse than doing nothing.
	// SINCE #2290: by reading the engine, not by running it, "both happen" is
	// doubtful. `APawn::OnRep_PlayerState` is a RepNotify that no engine runtime
	// source calls directly, and `APawn::PossessedBy` calls `SetPlayerState` and
	// not `OnRep_PlayerState`, so in single play and for a listen server's own
	// pawn only PossessedBy should reach InitAbilityActorInfo. A second call
	// would come on a client whose player state replicates more than once, or
	// from a second possession. NOT TESTED.
	for (const ECataclysmGearSlot HeldWeaponSlot :
		 UCataclysmGearSlots::WeaponSlots())
	{
		if (!Equipment->SlotIsEmpty(HeldWeaponSlot))
		{
			return;
		}
	}

	// AN ITEM WITH NO RARITY AT ALL, AND THAT IS NOT A CHOICE MADE HERE. Rarity
	// is computed from what an item carries rather than stored, and
	// `UCataclysmItemValues::RarityOf` names a rarity for one affix or more, or
	// one enchantment or more, the least of them Everyday's none and one. A
	// base with no affix and no enchantment is none of the eight, so it has no
	// rarity -- this comment called it an Everyday until 2026-11-02, which was
	// false. So it has no whole name either: `UCataclysmItemName::NameOf`
	// answers an empty string for it, the item tooltip draws no name line, and
	// the comparison heading calls it by its base's own name (issue #832).
	FCataclysmItem Starting;
	Starting.Base = StartingWeaponBase;
	Starting.GearLevel = 0;

	// IT CARRIES THE CREATION TYPE. Ruled 2026-10-25, issue #857 layer 1: "the
	// starting weapon carries the chosen type in its list". At `BeginPlay` the
	// player state has usually not arrived, so this is the default type then, and
	// possession's `ApplyCreationChoice` moves it to the chosen one.
	const ACataclysmPlayerState* Chooser = GetPlayerState<ACataclysmPlayerState>();
	Starting.DamageTypes = {Chooser ? Chooser->GetChosenDamageType()
									: UCataclysmCharacterCreation::DefaultDamageType};
	// AND MARKED AS THE CREATION WEAPON (Q-L1). See `FCataclysmItem::bMadeAtCreation`.
	Starting.bMadeAtCreation = true;
	// ARRIVED AT +0, at the tier in play (#2848, slice S2).
	Starting.GearLevelAtDrop = 0;
	Starting.TierAtDrop = ACataclysmGameMode::DifficultyTierIn(GetWorld());

	FCataclysmItem CameOff;
	FCataclysmItem AlsoCameOff;
	ECataclysmGearSlot WentTo = ECataclysmGearSlot::Weapon1;
	const ECataclysmEquipResult Result =
		Equipment->Equip(Starting, CameOff, AlsoCameOff, WentTo);

	if (Result != ECataclysmEquipResult::Equipped)
	{
		// LOUD, BECAUSE THE SYMPTOM IS THE BUG THIS FIXED. A character who does
		// not get this weapon falls through to the starting weapon type above
		// and swings a Greataxe nobody can see.
		UE_LOG(LogCataclysm, Error,
			TEXT("The starting weapon %s could not be worn, so the character "
				 "begins holding nothing visible. Check that it names a weapon "
				 "row in game/Data/ItemBases.csv."),
			*StartingWeaponBase.ToString());
	}
}

void ACataclysmPlayerCharacter::OnRep_PlayerState()
{
	Super::OnRep_PlayerState();

	// Client path. PossessedBy does not run on clients, so without this the
	// owning client's ability system would never learn its avatar, and every
	// locally predicted activation and every attribute-driven widget would fail
	// with no obvious cause.
	InitAbilityActorInfo();
}

void ACataclysmPlayerCharacter::InitAbilityActorInfo()
{
	ACataclysmPlayerState* PS = GetPlayerState<ACataclysmPlayerState>();
	if (!PS)
	{
		return;
	}

	UCataclysmAbilitySystemComponent* ASC = PS->GetCataclysmAbilitySystemComponent();
	if (!ASC)
	{
		return;
	}

	// Owner is the player state, which holds the component and survives death.
	// Avatar is this pawn, which is what acts in the world.
	ASC->InitAbilityActorInfo(PS, this);

	// THE PAWN FOLLOWS THE ATTRIBUTE FROM HERE ON, RATHER THAN CARRYING A NUMBER.
	// Movement speed is a stat the design expects to be modified: game/Data/
	// Affixes.csv has an increased movement speed suffix, four boot bases in
	// ItemBases.csv carry one as an implicit, Agility scales it in
	// Attributes.csv, and several enchantments raise and lower it. Writing a
	// figure into MaxWalkSpeed once and leaving it would be the same defect as
	// issue #391 one number later: every one of those sources would move the
	// attribute and none of them would move the character.
	//
	// BOTH SIDES OF THE NETWORK. This runs from PossessedBy on the server and
	// from OnRep_PlayerState on the owning client, so the pawn a client is
	// predicting movement for uses the same speed the server does.
	FOnGameplayAttributeValueChange& SpeedChanged =
		ASC->GetGameplayAttributeValueChangeDelegate(
			UCataclysmCombatAttributeSet::GetMovementSpeedAttribute());

	// Removed before adding, because this function is safe to run twice and on a
	// listen server it does. Without this a second call would leave two handlers
	// on one pawn.
	// SINCE #2290: by reading the engine, not by running it, that a listen server
	// runs it twice is doubtful; see GiveStartingWeapon above. A second call is
	// still possible, from a client or a second possession, so every binding
	// below is replaced rather than added. NOT TESTED.
	// AND WHEN CRIPPLE IS GAINED OR LOST, WHICH MOVES NO ATTRIBUTE. Issue #2273. The walking speed is stored on
	// the movement component, so something has to say when the tag changes; a stronger Cripple replaces the
	// running one, which takes the tag off and puts it back, so that is heard too.
	const FGameplayTag CrippleTag = UCataclysmDebuffs::CrippleTag();
	if (CrippleTag.IsValid())
	{
		FOnGameplayEffectTagCountChanged& CrippleChanged =
			ASC->RegisterGameplayTagEvent(CrippleTag, EGameplayTagEventType::NewOrRemoved);
		CrippleChanged.Remove(CrippleChangedHandle);
		CrippleChangedHandle = CrippleChanged.AddUObject(this, &ACataclysmPlayerCharacter::OnCrippleChanged);
	}

	// AND WHEN WITHER IS GAINED OR LOST, for the same reason. Issue #1722. The handler is Cripple's: both only ask
	// for the walking speed to be worked out again.
	const FGameplayTag WitherTag = UCataclysmSkillShapes::StatusTagFor(TEXT("Wither"));
	if (WitherTag.IsValid())
	{
		FOnGameplayEffectTagCountChanged& WitherChanged =
			ASC->RegisterGameplayTagEvent(WitherTag, EGameplayTagEventType::NewOrRemoved);
		WitherChanged.Remove(WitherChangedHandle);
		WitherChangedHandle = WitherChanged.AddUObject(this, &ACataclysmPlayerCharacter::OnCrippleChanged);
	}

	// AND WHEN THE CHARACTER BEGINS OR STOPS CHANNELLING, WHICH MOVES NO ATTRIBUTE EITHER. Ruled 2026-10-08. A
	// speed row under `while_channelling` is a conditioned row, and a conditioned row is never folded into the
	// attribute, so nothing above hears it. No row of that day's is one ("You cannot move while channeling any
	// skill" is the flag `cannot_walk`); this is for the one somebody writes. Replaced rather than added, as above.
	ASC->OnChannellingChanged.Remove(ChannellingChangedHandle);
	ChannellingChangedHandle = ASC->OnChannellingChanged.AddUObject(
		this, &ACataclysmPlayerCharacter::OnChannellingChanged);

	// AND WHEN THE SKILL-USE SLOW BEGINS OR ENDS, which moves no attribute either. The owner's ruling of 2026-12-06.
	ASC->OnSkillUseSlowChanged.Remove(SkillUseSlowChangedHandle);
	SkillUseSlowChangedHandle = ASC->OnSkillUseSlowChanged.AddUObject(
		this, &ACataclysmPlayerCharacter::OnSkillUseSlowChanged);

	SpeedChanged.Remove(MovementSpeedChangedHandle);
	MovementSpeedChangedHandle = SpeedChanged.AddUObject(
		this, &ACataclysmPlayerCharacter::OnMovementSpeedChanged);

	// AND THE CLASS RESOURCE, BECAUSE A BONUS CAN DEPEND ON IT AND NOTHING
	// WROTE THE SPEED WHEN IT MOVED. Issue #1825. "When your class resource is
	// full your movement speed is increased by 15%-30%" is a shipped
	// enchantment row that never reached the character: a conditional bonus is
	// deliberately not folded into the attribute, so the delegate above does
	// not fire, and `HealthChanged` is the only other thing that re-asks.
	//
	// THE SAME ANSWER #959 GAVE FOR HEALTH, REACHED A DIFFERENT WAY. Health has
	// no attribute delegate at all -- `UCataclysmVitalAttributeSet` calls
	// `NotifyHealthChanged` from each of its own write sites, and that ends at
	// `HealthChanged` below. The class resource does not need that machinery,
	// because it IS a gameplay attribute and the pattern directly above already
	// watches one.
	//
	// BOTH ATTRIBUTES, NOT ONLY WHAT THE CHARACTER HOLDS.
	// `ClassResourceAtMaximum` compares the two readings, so the condition also
	// turns true when the MAXIMUM falls to meet a held value that never moved.
	// That is not hypothetical: giving back the point in the Ritualist
	// keystone Room for One More, whose row grants 30 maximum Fervour, is
	// exactly that shape.
	//
	// EVERY TIME-DEPENDENT CONDITION IS STILL UNSERVED BY THIS, and no amount
	// of binding will serve it. A delegate can only watch an attribute, and a
	// window a clock opened has none -- nothing writes anything when one shuts,
	// it simply stops being true. Issue #1821 carries that and the five
	// enchantment rows waiting on it.
	FOnGameplayAttributeValueChange& ResourceChanged =
		ASC->GetGameplayAttributeValueChangeDelegate(
			UCataclysmClassResourceAttributeSet::GetClassResourceAttribute());
	ResourceChanged.Remove(ClassResourceChangedHandle);
	ClassResourceChangedHandle = ResourceChanged.AddUObject(
		this, &ACataclysmPlayerCharacter::OnClassResourceChanged);

	FOnGameplayAttributeValueChange& ResourceMaximumChanged =
		ASC->GetGameplayAttributeValueChangeDelegate(
			UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute());
	ResourceMaximumChanged.Remove(MaxClassResourceChangedHandle);
	MaxClassResourceChangedHandle = ResourceMaximumChanged.AddUObject(
		this, &ACataclysmPlayerCharacter::OnClassResourceChanged);

	// AND EVERY EVENT, SO A TIMED WINDOW OPENS ON ITS OWN FRAME. Issue #1821.
	// Every `seconds_after_*` clock is stamped by a `NoteX()` that raises this
	// straight after the stamp. The quarter-second step below would reach the
	// same speed up to a quarter of a second later; this is the edge a player
	// causes and would notice. Replaced rather than added, as above.
	ASC->OnActionEvent.Remove(ActionEventHandle);
	ActionEventHandle = ASC->OnActionEvent.AddUObject(
		this, &ACataclysmPlayerCharacter::OnActionEvent);

	// AND A DEATH ANYWHERE REACHES `OnSomethingDied`. Issue #1515. Bound here
	// with the attribute delegates because it is the same kind of thing: an
	// event this character has to notice, which no attribute write announces.
	//
	// REPLACED RATHER THAN ADDED, as the bindings above are. Issue #2290: these
	// three were added with no handle, so a second run of this function bound
	// each a second time, and the character heard every death, every hit and
	// every skill use twice -- two kills counted, every `kill`, `hit_dealt` and
	// `skill_use` row acting twice.
	//
	// NOT UNBOUND WHEN THE CHARACTER GOES, AND THAT IS SAFE, for the reason the
	// dungeon game mode gives where it binds the same announcement: the
	// subsystem belongs to the world, so it cannot outlive this character, and a
	// binding to a destroyed object is skipped rather than called.
	if (UCataclysmCombatEvents* Events = UCataclysmCombatEvents::In(GetWorld()))
	{
		Events->OnDeath.Remove(SomethingDiedHandle);
		SomethingDiedHandle = Events->OnDeath.AddUObject(
			this, &ACataclysmPlayerCharacter::OnSomethingDied);

		// AND THE OTHER TWO ANNOUNCEMENTS, for the worn rows that act on a blow
		// this character dealt or a skill it used. Issue #1815. Bound here
		// beside the death one and safe for the same reason it gives.
		//
		// BINDING TURNS AN ANNOUNCEMENT ON. Both raisers return early when
		// nothing is listening, so before this nothing built a skill-use notice
		// at all. The hit one is already on in a dungeon, where the game mode
		// listens for its own rules.
		Events->OnHit.Remove(SomethingWasHitHandle);
		SomethingWasHitHandle = Events->OnHit.AddUObject(
			this, &ACataclysmPlayerCharacter::OnSomethingWasHit);
		Events->OnSkillUsed.Remove(SkillWasUsedHandle);
		SkillWasUsedHandle = Events->OnSkillUsed.AddUObject(
			this, &ACataclysmPlayerCharacter::OnSkillWasUsed);
	}

	// BOUND FIRST, THEN READ. A change arriving between the two would otherwise
	// be missed. The read answers zero rather than failing when the component
	// holds no combat attribute set, and ApplyMovementSpeed refuses zero, so a
	// pawn whose attributes have not arrived keeps the designed default from the
	// constructor.
	RefreshMovementSpeed();

	// Granting is server-only; the results replicate.
	if (!HasAuthority())
	{
		return;
	}

	if (StartingAbilitySet)
	{
		GrantedHandles.TakeFromAbilitySystem(ASC);
		StartingAbilitySet->GiveToAbilitySystem(ASC, &GrantedHandles, this);
	}

	// THE SIX WEAPON SLOTS ARE FILLED HERE AND NOWHERE ELSE, and until issue
	// #169 nothing filled them at all: UCataclysmWeaponSlotsComponent had no
	// caller outside the automation tests, so a play session granted no skill
	// and every skill key reached nothing.
	//
	// It has to happen here rather than in the component's own BeginPlay,
	// because the ability system lives on the PLAYER STATE and does not exist
	// until possession completes. The component says so itself: possession order
	// is not something it controls.
	//
	// Safe to run twice. EquipWeaponType takes back everything it granted before
	// it grants again, so a second possession refills rather than doubling.
	//
	// THE SLOTS ARE FILLED FROM THE WORN WEAPON SINCE ISSUE #840, and the weapon
	// itself is put on in BeginPlay rather than here. Before #840 this filled
	// them from a weapon type with no item behind it, so the gear panel showed
	// an empty weapon slot on a character swinging a Greataxe.
	//
	// FillAbilitySlotsFromWornWeapon AND NOT OnEquipmentChanged, which is the
	// same call with UCataclysmEquipmentComponent::RefreshAttributes in front of
	// it. That applies the whole class stat line, and this function runs more
	// than once -- the server reaches it from PossessedBy and a client from
	// OnRep_PlayerState -- so a stat line applied here overwrites attributes
	// something else has already set. Calling OnEquipmentChanged from here was
	// tried and failed three tests: Cataclysm.Player.MovementSpeedFollowsTheAttribute,
	// Cataclysm.PlayerStats.APlayerCharacterLeavesThePlaceholderBehind and
	// Cataclysm.Death.APlayerStandsBackUpRatherThanBeingRemoved. The comment on
	// ApplyChosenClassStats above says the same thing and names the same test.
	// NOTHING IS WORN YET AND THAT IS NOT A FAULT. See
	// ECataclysmWeaponExpected: possession happens before BeginPlay, which is
	// where the starting weapon is put on. The slots are still filled, from
	// the starting weapon TYPE, and OnEquipmentChanged fills them again from
	// the real item a moment later. Issue #933.
	FillAbilitySlotsFromWornWeapon(ECataclysmWeaponExpected::NotYet);
}

// ---------------------------------------------------------------------------
// Wearing something, from the console
// ---------------------------------------------------------------------------

/**
 * `Cataclysm.Equip`, `Cataclysm.Unequip` and `Cataclysm.ShowEquipment`.
 *
 * A TOOL FOR DEVELOPMENT: a player does this on the inventory screen (`UCataclysmInventoryWidget`). The commands came first, in issue
 * #828, when the screen had no gear on it, and they still put on what a test of the running game asks for without the mouse.
 *
 * THE BAG IS WHERE EVERYTHING COMES FROM AND GOES BACK TO, because an item that
 * is neither worn nor carried has been destroyed. `AddItem` answers where an
 * item went rather than assuming it went anywhere, and every use below reads
 * that answer.
 */
namespace CataclysmEquipConsole
{
	/** The player's pawn as this class, or null with the reason printed. */
	ACataclysmPlayerCharacter* Player(UWorld* World, FOutputDevice& Ar)
	{
		APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
		ACataclysmPlayerCharacter* Character =
			Controller ? Cast<ACataclysmPlayerCharacter>(Controller->GetPawn()) : nullptr;
		if (!Character)
		{
			Ar.Log(TEXT("There is no player character. Press Play first."));
		}
		return Character;
	}

	/** A gear slot named on the command line, or Count when it names none. */
	ECataclysmGearSlot SlotNamed(const FString& Name)
	{
		for (const ECataclysmGearSlot Slot : UCataclysmGearSlots::AllSlots())
		{
			const UEnum* Enum = StaticEnum<ECataclysmGearSlot>();
			const FString Plain = Enum
				? Enum->GetNameStringByValue(static_cast<int64>(Slot)) : FString();
			if (Plain.Equals(Name, ESearchCase::IgnoreCase))
			{
				return Slot;
			}
		}
		return ECataclysmGearSlot::Count;
	}

	/** Every slot name, for a message that has to tell somebody what to type. */
	FString SlotNames()
	{
		TArray<FString> Names;
		const UEnum* Enum = StaticEnum<ECataclysmGearSlot>();
		for (const ECataclysmGearSlot Slot : UCataclysmGearSlots::AllSlots())
		{
			if (Enum)
			{
				Names.Add(Enum->GetNameStringByValue(static_cast<int64>(Slot)));
			}
		}
		return FString::Join(Names, TEXT(", "));
	}
}

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmEquip(
	TEXT("Cataclysm.Equip"),
	TEXT("Wear a carried piece, by its number. Whatever comes "
		 "off goes back into the bag. Add confirm to wear it past the "
		 "Consumption Threshold."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			using namespace CataclysmEquipConsole;

			ACataclysmPlayerCharacter* Character = Player(World, Ar);
			if (!Character)
			{
				return;
			}

			if (Args.Num() < 1)
			{
				Ar.Log(TEXT("Cataclysm.Equip <carried piece's number> [confirm]. "
							"Cataclysm.ShowEquipment lists what is carried. confirm "
							"puts it on past the Consumption Threshold."));
				return;
			}

			// THE RULE IS NOT HERE, AND IT USED TO BE. Every step of taking an
			// item out of the bag, putting it on and stowing what came off lived
			// inside this lambda when the equipment slots landed in issue #828.
			// The gear panel of issue #831 needs exactly the same steps, and a
			// second copy of a rule whose failure mode is a destroyed item is
			// not a thing to have. UCataclysmWearing is the one copy, and unlike
			// a console command it can be tested.
			ECataclysmGearSlot Slot = ECataclysmGearSlot::Count;
			// "confirm" IS THE YES THE INVENTORY SCREEN ASKS FOR before the Worn
			// Residue crosses the Consumption Threshold. Issue #2687. Without it a
			// crossing equip is refused here, as it is asked about there; with it,
			// a crossing equip marks the character, as "Wear it" does (#2688).
			const bool bConfirmed = Args.Num() > 1 && Args[1].Equals(TEXT("confirm"), ESearchCase::IgnoreCase);
			const int32 Piece = FCString::Atoi(*Args[0]);
			const ECataclysmWearResult Result = bConfirmed
				? Character->WearPastTheThreshold(Piece, nullptr, Slot)
				: UCataclysmWearing::WearFromCarried(Character->GetInventory(), Character->GetEquipment(),
													 Piece, Slot);

			Ar.Log(*UCataclysmWearing::Explain(Result, UCataclysmWearing::NameOfWhatHasNoRoom(
				Character->GetInventory(), Character->GetEquipment(), Piece, ECataclysmGearSlot::Count)));

			if (Result == ECataclysmWearResult::Worn
				|| Result == ECataclysmWearResult::Swapped)
			{
				Ar.Logf(TEXT("It went in the %s slot."),
						*UCataclysmGearSlots::DisplayName(Slot));
			}
		}));

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmUnequip(
	TEXT("Cataclysm.Unequip"),
	TEXT("Take off what is worn in a named gear slot and put it in the bag."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			using namespace CataclysmEquipConsole;

			ACataclysmPlayerCharacter* Character = Player(World, Ar);
			if (!Character)
			{
				return;
			}

			if (Args.Num() < 1)
			{
				Ar.Logf(TEXT("Cataclysm.Unequip <slot>. The slots are: %s"),
						*SlotNames());
				return;
			}

			const ECataclysmGearSlot Slot = SlotNamed(Args[0]);
			if (Slot == ECataclysmGearSlot::Count)
			{
				Ar.Logf(TEXT("There is no slot called %s. The slots are: %s"),
						*Args[0], *SlotNames());
				return;
			}

			const FString WithoutRoom = UCataclysmWearing::NameOfWhatHasNoRoom(
				Character->GetInventory(), Character->GetEquipment(), INDEX_NONE, Slot);
			Ar.Log(*UCataclysmWearing::Explain(UCataclysmWearing::TakeOffInto(
				Character->GetInventory(), Character->GetEquipment(), Slot), WithoutRoom));
		}));

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmDrop(
	TEXT("Cataclysm.Drop"),
	TEXT("Take a carried piece, by its number, out of the bag "
		 "and leave it on the floor in front of the character."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			using namespace CataclysmEquipConsole;

			ACataclysmPlayerCharacter* Character = Player(World, Ar);
			if (!Character)
			{
				return;
			}

			if (Args.Num() < 1)
			{
				Ar.Log(TEXT("Cataclysm.Drop <carried piece's number>. "
							"Cataclysm.ShowEquipment lists what is carried."));
				return;
			}

			// THE SAME RULE THE SCREEN USES. A left press beside the panel while
			// holding an item runs UCataclysmWearing::DropCarried too, so this
			// command cannot drift away from the gesture it stands in for.
			// Issue #1190 asked for this because there was no way to drop an
			// item at all -- not by click, not by key, and not by console.
			Ar.Log(*UCataclysmWearing::Explain(UCataclysmWearing::DropCarried(
				Character->GetInventory(), FCString::Atoi(*Args[0]), World,
				UCataclysmDropSpawner::DropSpotInFrontOf(*Character))));
		}));

// ---------------------------------------------------------------------------
// Cataclysm.GrantGem. Issue #46, slice G4: gems can be socketed at the forge
// before anything drops one (slice G5), and this is how a player has one to
// socket until then. A developer's tool, as Cataclysm.GrantExperience is.
// ---------------------------------------------------------------------------

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmGrantGem(
	TEXT("Cataclysm.GrantGem"),
	TEXT("Put gems in the bag: Cataclysm.GrantGem <row, e.g. Gem_Of_The_Viper> [rarity 1 to 8, Everyday to "
		 "Cataclysmic, default 1] [how many, default 1]. A developer's tool: nothing drops a gem until gem drops "
		 "are built."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			using namespace CataclysmEquipConsole;

			ACataclysmPlayerCharacter* Character = Player(World, Ar);
			if (!Character || !Character->GetInventory())
			{
				return;
			}
			if (Args.Num() < 1)
			{
				Ar.Log(TEXT("Cataclysm.GrantGem <row> [rarity 1 to 8] [how many]. The rows are game/Data/Gems.csv's "
							"Name column, Gem_Of_The_Abyss to Gem_Of_The_Scholar."));
				return;
			}
			const FName Gem(*Args[0]);
			if (!UCataclysmGems::RowOf(UCataclysmGems::LoadGeneratedTable(), Gem))
			{
				Ar.Logf(TEXT("%s is no gem in the gem table."), *Args[0]);
				return;
			}
			const int32 RarityStep = Args.Num() > 1 ? FCString::Atoi(*Args[1]) : 1;
			const int32 Count = Args.Num() > 2 ? FCString::Atoi(*Args[2]) : 1;
			if (RarityStep < 1 || RarityStep > 8 || Count < 1)
			{
				Ar.Log(TEXT("The rarity is 1 to 8 and the count at least 1."));
				return;
			}
			const ECataclysmRarity Rarity = static_cast<ECataclysmRarity>(RarityStep - 1);
			// THE GEMS TAB NEVER REFUSES FOR ROOM (#2849): one stack per gem and rarity, no limit.
			if (!Character->GetInventory()->AddGems(Gem, Rarity, Count))
			{
				Ar.Log(TEXT("Nothing was added."));
				return;
			}
			Ar.Logf(TEXT("%d %s (%s) in the gems tab: %d carried."), Count, *UCataclysmGems::NameOf(Gem),
					*UCataclysmGems::RarityName(Rarity), Character->GetInventory()->CountOfGems(Gem, Rarity));
		}));

// ---------------------------------------------------------------------------
// Cataclysm.GrantMaterial. Issue #46, slice G9, ruled by the coordinating
// session on 2026-11-22: a Shattered Core is about 1 material drop in 130 and
// a Focusing Lens 1 in 430, so Add Socket and Change Socket Type cannot be
// tried by playing without a way to have one. A developer's tool, as
// Cataclysm.GrantGem is.
// ---------------------------------------------------------------------------

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmGrantMaterial(
	TEXT("Cataclysm.GrantMaterial"),
	TEXT("Put crafting materials in the bag: Cataclysm.GrantMaterial <row, e.g. Material_Shattered_Core> [how many, "
		 "default 1]. A developer's tool, as Cataclysm.GrantGem is."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			using namespace CataclysmEquipConsole;

			ACataclysmPlayerCharacter* Character = Player(World, Ar);
			if (!Character || !Character->GetInventory())
			{
				return;
			}
			if (Args.Num() < 1)
			{
				Ar.Log(TEXT("Cataclysm.GrantMaterial <row> [how many]. The rows are game/Data/CraftingMaterials.csv's "
							"Name column, e.g. Material_Shattered_Core or Material_Focusing_Lens."));
				return;
			}
			// A CRAFTING MATERIAL'S ROW, AND NOTHING ELSE: a gem, a base or a word that is no row is refused.
			const FName Material(*Args[0]);
			const UDataTable* Materials = UCataclysmDropRoll::LoadCraftingMaterialTable();
			if (Materials == nullptr
				|| Materials->FindRow<FCataclysmCraftingMaterialRow>(Material, TEXT("Cataclysm.GrantMaterial"),
																	 /*bWarnIfMissing=*/false) == nullptr)
			{
				Ar.Logf(TEXT("%s is no crafting material in the crafting material table."), *Args[0]);
				return;
			}
			const int32 Count = Args.Num() > 1 ? FCString::Atoi(*Args[1]) : 1;
			if (Count < 1)
			{
				Ar.Log(TEXT("The count is at least 1."));
				return;
			}
			// THE MATERIALS TAB NEVER REFUSES FOR ROOM (#2849): one stack per material, no limit.
			if (!Character->GetInventory()->AddMaterial(Material, Count))
			{
				Ar.Log(TEXT("Nothing was added."));
				return;
			}
			Ar.Logf(TEXT("%d %s in the materials tab: %d carried."), Count,
					*UCataclysmDropRoll::MaterialNameOf(Materials, Material),
					Character->GetInventory()->CountOfMaterial(Material));
		}));

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmShowEquipment(
	TEXT("Cataclysm.ShowEquipment"),
	TEXT("List what is worn, and what is carried, with the numbers "
		 "Cataclysm.Equip takes."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			using namespace CataclysmEquipConsole;

			ACataclysmPlayerCharacter* Character = Player(World, Ar);
			if (!Character || !Character->GetInventory() || !Character->GetEquipment())
			{
				return;
			}

			Ar.Log(TEXT("--- worn ---"));
			for (const ECataclysmGearSlot Slot : UCataclysmGearSlots::AllSlots())
			{
				const FCataclysmItem* Worn = Character->GetEquipment()->EquippedAt(Slot);
				Ar.Logf(TEXT("  %-12s %s"),
						*UCataclysmGearSlots::DisplayName(Slot),
						Worn ? *Worn->Base.ToString() : TEXT("-"));
			}

			Ar.Log(TEXT("--- carried ---"));
			const TArray<FCataclysmCarriedSlot>& Carried =
				Character->GetInventory()->GetSlots();
			for (int32 Index = 0; Index < Carried.Num(); ++Index)
			{
				const FCataclysmItem* Item = Character->GetInventory()->ItemAt(Index);
				if (Item)
				{
					const FString At = Character->GetInventory()->IsBeside(Index)
						? FString(TEXT("beside the bag"))
						: FString::Printf(TEXT("column %d, row %d"), Carried[Index].Column, Carried[Index].Row);
					Ar.Logf(TEXT("  %2d  %s  (%s)"), Index, *Item->Base.ToString(), *At);
				}
			}

			// AND THE TWO STORES, which have no slot numbers (#2849).
			Ar.Log(TEXT("--- materials ---"));
			for (const FCataclysmCarriedSlot& Stack : Character->GetInventory()->GetMaterialStacks())
			{
				Ar.Logf(TEXT("  %s x%d"), *Stack.Material.ToString(), Stack.Quantity);
			}
			Ar.Log(TEXT("--- gems ---"));
			for (const FCataclysmCarriedSlot& Stack : Character->GetInventory()->GetGemStacks())
			{
				Ar.Logf(TEXT("  %s (%s) x%d"), *Stack.Gem.ToString(), *UCataclysmGems::RarityName(Stack.GemRarity),
						Stack.Quantity);
			}

			Ar.Logf(TEXT("Weapon type in hand: %s"),
					Character->GetEquipment()->EquippedWeaponType().IsEmpty()
						? TEXT("none")
						: *Character->GetEquipment()->EquippedWeaponType());
		}));

// ---------------------------------------------------------------------------
// Which pool skill sits on which key, from the console. Issue #837 layer 3.
//
// A STEPPING STONE TO THE SCREEN OF LAYER 4, as `Cataclysm.Equip` is to the gear
// panel: the choice is a rule on the player state, and these two commands only
// read it and hand it a choice. `Cataclysm.Skills.` is a test prefix, so the
// commands are named for what they do.
// ---------------------------------------------------------------------------

namespace CataclysmSkillConsole
{
	/** The key a command line names, by its tag's leaf ("Heavy"), or None. "Basic" names the basic attack's. */
	ECataclysmAbilitySlot KeyNamed(const FString& Name)
	{
		for (const ECataclysmAbilitySlot Slot : CataclysmAbilitySlots::All())
		{
			if (ACataclysmPlayerState::SkillSlotName(Slot).Equals(Name, ESearchCase::IgnoreCase))
			{
				return Slot;
			}
		}
		return ECataclysmAbilitySlot::None;
	}
}

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmShowSkills(
	TEXT("Cataclysm.ShowSkills"),
	TEXT("List what sits on each skill key, every skill in the pool the worn weapons make, and the saved choices."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			using namespace CataclysmEquipConsole;

			ACataclysmPlayerCharacter* Character = Player(World, Ar);
			const UCataclysmWeaponSlotsComponent* Slots =
				Character ? Character->FindComponentByClass<UCataclysmWeaponSlotsComponent>() : nullptr;
			if (!Slots)
			{
				return;
			}
			const ACataclysmPlayerState* State = Character->GetPlayerState<ACataclysmPlayerState>();
			const TArray<FCataclysmSkillChoice> Choices =
				State ? State->GetSkillAssignment() : TArray<FCataclysmSkillChoice>();
			const TArray<FCataclysmWeaponSkill>& Held = Slots->GetAvailableSkills();
			const TArray<FCataclysmWeaponSkill>& Pool = Slots->GetSkillPool();

			Ar.Log(TEXT("--- keys ---"));
			for (const ECataclysmAbilitySlot Key : CataclysmAbilitySlots::All())
			{
				const FCataclysmWeaponSkill* OnKey = Held.FindByPredicate(
					[Key](const FCataclysmWeaponSkill& Skill) { return Skill.Slot == Key; });
				const FCataclysmSkillChoice* Chosen = Choices.FindByPredicate(
					[Key](const FCataclysmSkillChoice& Choice) { return Choice.Slot == Key; });
				FString Standing = Key == ECataclysmAbilitySlot::BasicAttack ? TEXT("from the weapon") : TEXT("default");
				if (Chosen && OnKey && OnKey->RowName == Chosen->SkillRow)
				{
					Standing = TEXT("chosen");
				}
				else if (Chosen)
				{
					Standing = FString::Printf(TEXT("default; kept: %s is not in your pool"),
											   *Chosen->SkillRow.ToString());
				}
				const FString What = OnKey
					? FString::Printf(TEXT("%s (%s, made for %s) %s"), *OnKey->Name, *OnKey->RowName.ToString(),
									  *ACataclysmPlayerState::SkillSlotName(UCataclysmWeaponSkills::DesignedSlotOf(*OnKey)),
									  *Standing)
					: FString::Printf(TEXT("- %s"), *Standing);
				Ar.Logf(TEXT("  %-9s %s"), *ACataclysmPlayerState::SkillSlotName(Key), *What);
			}

			Ar.Log(TEXT("--- pool ---"));
			for (const FCataclysmWeaponSkill& Skill : Pool)
			{
				Ar.Logf(TEXT("  %s  %s, made for %s, %s, %s"), *Skill.RowName.ToString(), *Skill.Name,
						*ACataclysmPlayerState::SkillSlotName(UCataclysmWeaponSkills::DesignedSlotOf(Skill)),
						*Skill.WeaponType, *Skill.DamageType);
			}

			Ar.Log(TEXT("--- saved choices ---"));
			if (Choices.IsEmpty())
			{
				Ar.Log(TEXT("  none"));
			}
			for (const FCataclysmSkillChoice& Choice : Choices)
			{
				Ar.Logf(TEXT("  %s: %s"), *ACataclysmPlayerState::SkillSlotName(Choice.Slot),
						*Choice.SkillRow.ToString());
			}
		}));

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmAssignSkill(
	TEXT("Cataclysm.AssignSkill"),
	TEXT("Put a skill from the pool on a key: Cataclysm.AssignSkill <slot> <row>. 'default' in place of the row "
		 "clears the slot and forgets the choice."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			using namespace CataclysmEquipConsole;

			ACataclysmPlayerCharacter* Character = Player(World, Ar);
			if (!Character)
			{
				return;
			}
			if (Args.Num() < 2)
			{
				Ar.Log(TEXT("Cataclysm.AssignSkill <slot> <row | default>. Cataclysm.ShowSkills lists the pool."));
				return;
			}
			ACataclysmPlayerState* State = Character->GetPlayerState<ACataclysmPlayerState>();
			if (!State)
			{
				Ar.Log(TEXT("The player character has no Cataclysm player state, so it has nowhere to keep a "
							"skill choice."));
				return;
			}
			const ECataclysmAbilitySlot Slot = CataclysmSkillConsole::KeyNamed(Args[0]);
			if (Slot == ECataclysmAbilitySlot::None)
			{
				Ar.Logf(TEXT("There is no skill slot called %s. The six are: Heavy, Special, Support, Aura, "
							 "Ultimate and Movement."), *Args[0]);
				return;
			}

			// "CLEAR THE SLOT" (Q5) FORGETS THE CHOICE (O5).
			if (Args[1].Equals(TEXT("default"), ESearchCase::IgnoreCase))
			{
				if (Slot == ECataclysmAbilitySlot::BasicAttack)
				{
					Ar.Log(TEXT("The basic attack comes from the weapon and cannot be chosen."));
					return;
				}
				const FString Named = ACataclysmPlayerState::SkillSlotName(Slot);
				if (State->ForgetSkillChoice(Slot)) // The player's act, which saves. Issue #2763.
				{
					Ar.Logf(TEXT("The %s slot is back to its default, and the choice is forgotten."), *Named);
				}
				else
				{
					Ar.Logf(TEXT("Nothing was chosen for the %s slot, so it already shows its default."), *Named);
				}
				return;
			}

			// THE PLAYER'S ACT, which writes the character record; `AssignSkill` is the load's. Issue #2763.
			FString Reason;
			if (!State->ChooseSkill(Slot, FName(*Args[1]), Reason))
			{
				Ar.Log(*Reason);
				return;
			}
			Ar.Logf(TEXT("%s is on the %s key."), *Args[1], *ACataclysmPlayerState::SkillSlotName(Slot));
		}));

// ---------------------------------------------------------------------------
// Attribute points
//
// A STAND-IN, IN THE SAME SHAPE AS Cataclysm.PlayerClass AND PlayerLevel. There
// is no character sheet to spend points on and no levelling to earn them from;
// issue #50 is where both arrive. Until then a character has one point for every
// level and these are how they are spent, so the eight attributes and the eight
// gear affixes that increase them can be exercised at all.
//
// THEY RE-APPLY THE STAT LINE THEMSELVES rather than asking the player to press
// Play again, which is what changing PlayerClass or PlayerLevel needs. Spending
// a point is meant to be something a person does repeatedly while looking at the
// result.
// ---------------------------------------------------------------------------

namespace CataclysmAttributeConsole
{
	/** The player's own state, complaining in the log when there is none. */
	ACataclysmPlayerState* State(UWorld* World, FOutputDevice& Ar)
	{
		using namespace CataclysmEquipConsole;

		ACataclysmPlayerCharacter* Character = Player(World, Ar);
		ACataclysmPlayerState* Found =
			Character ? Character->GetPlayerState<ACataclysmPlayerState>() : nullptr;
		if (Character && !Found)
		{
			Ar.Log(TEXT("The player character has no Cataclysm player state, so "
						"it has nowhere to keep attribute points."));
		}
		return Found;
	}
}

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmSpendAttributePoint(
	TEXT("Cataclysm.SpendAttributePoint"),
	TEXT("Spend attribute points: Cataclysm.SpendAttributePoint <attribute> "
		 "[count]. A character has one point for every level. Refused whole "
		 "when it would spend more than are left."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			using namespace CataclysmAttributeConsole;

			if (Args.Num() < 1)
			{
				Ar.Logf(TEXT("Name an attribute: %s. A count may follow it."),
						*FString::Join(FCataclysmAttributePoints::Names(),
									   TEXT(", ")));
				return;
			}

			ACataclysmPlayerState* PlayerState = State(World, Ar);
			if (!PlayerState)
			{
				return;
			}

			// ONE POINT WHEN NO COUNT IS GIVEN, which is what spending a point
			// means. FCString::Atoi answers zero for anything that is not a
			// number, and zero is refused below with a message that says so.
			const int32 Count = Args.Num() >= 2 ? FCString::Atoi(*Args[1]) : 1;

			FString Reason;
			if (!PlayerState->SpendAttributePoints(Args[0], Count, Reason))
			{
				Ar.Logf(TEXT("Refused: %s"), *Reason);
				return;
			}

			// THE STAT LINE IS WORKED OUT AGAIN BY THE SPEND ITSELF, since 2026-12-21. This command did it here until
			// then, and the character sheet, which spends through the same function, did not.
			Ar.Logf(TEXT("Spent %d into %s. %d of %d points now unspent."),
					Count, *Args[0], PlayerState->AttributePointsUnspent(),
					PlayerState->AttributePointsAvailable());
		}));

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmResetAttributePoints(
	TEXT("Cataclysm.ResetAttributePoints"),
	TEXT("Take back every spent attribute point, for nothing. The character sheet's "
		 "Respec button does it for days of the run."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			using namespace CataclysmAttributeConsole;

			ACataclysmPlayerState* PlayerState = State(World, Ar);
			if (!PlayerState)
			{
				return;
			}

			PlayerState->ResetAttributePoints();

			Ar.Logf(TEXT("Returned every point. %d unspent."),
					PlayerState->AttributePointsUnspent());
		}));

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmShowAttributes(
	TEXT("Cataclysm.ShowAttributes"),
	TEXT("List the eight attributes: points spent, points The Maw has eaten that "
		 "count now, and what each is worth after the gear affixes that increase it."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			using namespace CataclysmAttributeConsole;
			using namespace CataclysmEquipConsole;

			ACataclysmPlayerState* PlayerState = State(World, Ar);
			ACataclysmPlayerCharacter* Character = Player(World, Ar);
			if (!PlayerState || !Character)
			{
				return;
			}

			const UAbilitySystemComponent* ASC = Character->GetAbilitySystemComponent();
			const FCataclysmAttributePoints& Spent =
				PlayerState->GetSpentAttributePoints();
			const FCataclysmAttributePoints Counted = PlayerState->AttributePointsThatCount();

			Ar.Logf(TEXT("%d of %d attribute points spent."),
					Spent.Total(), PlayerState->AttributePointsAvailable());
			Ar.Log(TEXT("  attribute       spent   eaten   after gear"));

			for (const FString& Name : FCataclysmAttributePoints::Names())
			{
				// SPENT, EATEN AND RESOLVED SIDE BY SIDE, because what the
				// last is above the other two together IS what the eight
				// attribute affixes do. Equal means no gear is increasing
				// that attribute.
				const FGameplayAttribute* Attribute =
					UCataclysmPlayerClassStats::StatToAttribute().Find(Name);
				const float Resolved =
					(ASC && Attribute && ASC->HasAttributeSetForAttribute(*Attribute))
						? ASC->GetNumericAttribute(*Attribute)
						: 0.0f;

				Ar.Logf(TEXT("  %-14s %5d   %5d   %10.2f"),
						*Name, Spent.PointsIn(Name), Counted.PointsIn(Name) - Spent.PointsIn(Name), Resolved);
			}
		}));

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmShowFervour(
	TEXT("Cataclysm.ShowFervour"),
	TEXT("What is in the Fervour bar, and the three rates that move it: gained "
		 "per 1% of maximum health lost to damage, gained per 1% spent as an "
		 "ability cost, and removed per 1% restored by healing. All three are "
		 "zero until a passive tree's generator node is bought."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			using namespace CataclysmEquipConsole;

			// WHY THE FIGURES AND NOT ONLY THE BAR. Issue #954. The bar answers
			// "is it filling" and these answer "by how much, and why that much".
			// A rate that is 1.16 rather than 1.00 is eight points in Open
			// Wounds doing their work, and no bar can show that.
			ACataclysmPlayerCharacter* Character = Player(World, Ar);
			const UAbilitySystemComponent* ASC =
				Character ? Character->GetAbilitySystemComponent() : nullptr;
			if (!ASC || !ASC->GetSet<UCataclysmClassResourceAttributeSet>())
			{
				Ar.Log(TEXT("No character with a Fervour pool."));
				return;
			}

			using Resource = UCataclysmClassResourceAttributeSet;

			Ar.Logf(TEXT("Fervour %.1f / %.1f"),
					ASC->GetNumericAttribute(Resource::GetClassResourceAttribute()),
					ASC->GetNumericAttribute(Resource::GetMaxClassResourceAttribute()));

			const TPair<const TCHAR*, FGameplayAttribute> Rates[] = {
				{TEXT("gained per 1% of maximum health lost to damage"),
				 Resource::GetFervourFromDamageAttribute()},
				{TEXT("gained per 1% spent as an ability cost"),
				 Resource::GetFervourFromCostAttribute()},
				{TEXT("removed per 1% restored by healing"),
				 Resource::GetFervourLostToHealingAttribute()},
			};

			for (const TPair<const TCHAR*, FGameplayAttribute>& Rate : Rates)
			{
				Ar.Logf(TEXT("  %6.2f  %s"),
						ASC->GetNumericAttribute(Rate.Value), Rate.Key);
			}

			if (!UCataclysmFervour::HasAGenerator(ASC))
			{
				// SAID PLAINLY RATHER THAN LEFT TO BE INFERRED FROM THREE ZEROS.
				// This is the ordinary state of every character in the game and
				// reads as a broken feature otherwise.
				Ar.Log(TEXT("  No generator. Fervour cannot move. Buy one with "
							"Cataclysm.SpendPassivePoint Masochist_basic_spine_000"));
			}
		}));

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmShowDebt(
	TEXT("Cataclysm.ShowDebt"),
	TEXT("How much health the character owes, whether it is being taken yet, "
		 "and whether the low health rescue that clears it is ready. Nothing in "
		 "the game shows any of this, and it is the number that decides whether "
		 "a Masochist lives."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			using namespace CataclysmEquipConsole;
			using Resource = UCataclysmClassResourceAttributeSet;
			using Vital = UCataclysmVitalAttributeSet;
			using Debt = UCataclysmHealthDebt;

			// WHY THIS COMMAND EXISTS. Issue #1100. Every fault found on
			// 2026-08-31 was invisible for the same reason: a debt is a number
			// that kills the character and nothing anywhere displayed it. The
			// project owner died repeatedly without being able to say why.
			ACataclysmPlayerCharacter* Character = Player(World, Ar);
			UCataclysmAbilitySystemComponent* ASC =
				Character ? Cast<UCataclysmAbilitySystemComponent>(
								Character->GetAbilitySystemComponent())
						  : nullptr;
			if (!ASC || !ASC->GetSet<Resource>())
			{
				Ar.Log(TEXT("No character that can owe health."));
				return;
			}

			const float Owed = ASC->GetNumericAttribute(
				Resource::GetHealthOwedAttribute());
			const float Health =
				ASC->GetNumericAttribute(Vital::GetHealthAttribute());
			const float Maximum =
				ASC->GetNumericAttribute(Vital::GetMaxHealthAttribute());

			Ar.Logf(TEXT("Health debt %.1f. Health %.1f of %.1f."),
					Owed, Health, Maximum);

			if (Owed <= 0.0f)
			{
				// SAID PLAINLY, because zero owed and a character that cannot
				// owe anything at all look identical in a number.
				Ar.Log(TEXT("  Nothing owed."));
			}
			else if (Maximum > 0.0f)
			{
				// AS A SHARE OF MAXIMUM HEALTH, because that is what the two
				// damage bonuses read: The Reckoning gives 1% more damage per 2%
				// owed, and Compound Interest 1% increased per 5%.
				Ar.Logf(TEXT("  which is %.1f%% of maximum health, and that is "
							 "what the damage bonuses read"),
						Owed / Maximum * 100.0f);
				if (ASC->HealthOwedCountsAsMissing())
				{
					Ar.Logf(TEXT("  Deficit: it counts as missing, so every rule on how low health is reads %.1f%%."),
							Debt::HealthCountedPercent(ASC));
				}
			}

			const bool bOnlyAKill = Debt::IsClearedOnlyByAKill(ASC);
			if (bOnlyAKill)
			{
				Ar.Log(TEXT("  The Reckoning: it never falls due, and killing "
							"an enemy is what clears it."));

				if (Owed > Health)
				{
					// THE STATE THAT KILLS, AND THE ONE A PLAYER MOST NEEDS TO
					// SEE. Since issue #1120 this is a drain rather than an
					// instant death, so there are a few seconds in which asking
					// this question is worth something.
					const float Rate = Owed / Debt::DrainSeconds;
					Ar.Logf(TEXT("  BLEEDING OUT at %.1f a second. %.1f seconds "
								 "of health left unless something dies."),
							Rate, Rate > 0.0f ? Health / Rate : 0.0f);
				}
				else
				{
					Ar.Logf(TEXT("  Not bleeding. %.1f more owed would start "
								 "it."), Health - Owed + 1.0f);
				}
			}
			else if (Owed > 0.0f)
			{
				// AN ORDINARY DEFERRED DEBT, which falls due and then drains.
				const float Now = World ? World->GetTimeSeconds() : 0.0f;
				const float DueAt = ASC->HealthDebtDueAt();
				if (DueAt < 0.0f)
				{
					Ar.Log(TEXT("  Owed with no due time recorded."));
				}
				else if (ASC->IsHealthDebtDue())
				{
					Ar.Logf(TEXT("  Draining now, %.1f seconds into a %.1f "
								 "second drain."),
							Now - DueAt, Debt::DrainSeconds);
				}
				else
				{
					Ar.Logf(TEXT("  Falls due in %.1f seconds, then drains over "
								 "%.1f."),
							DueAt - Now, Debt::DrainSeconds);
				}
			}

			// AND WHETHER THE WAY OUT IS AVAILABLE. Rock Bottom is what turns a
			// bleeding character into a living one, and its cooldown is the
			// difference between the two. Issue #1119 recorded how little that
			// option was worth before the debt became a drain.
			const bool bHasRescue = ASC->GetNumericAttribute(
				Resource::GetDebtClearedOnDroppingLowAttribute()) > 0.0f;
			if (!bHasRescue)
			{
				Ar.Log(TEXT("  No low health rescue. Rock Bottom grants one."));
			}
			else if (ASC->MayTakeLowHealthRelief())
			{
				Ar.Logf(TEXT("  Rock Bottom is ready: falling below %.0f%% of "
							 "maximum health clears the whole debt."),
						UCataclysmLowHealthRelief::HealthShare * 100.0f);
			}
			else
			{
				const float Now = World ? World->GetTimeSeconds() : 0.0f;
				Ar.Logf(TEXT("  Rock Bottom used. Ready again in %.1f seconds."),
						ASC->LowHealthReliefAllowedAt() - Now);
			}
		}));

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmShowStacks(
	TEXT("Cataclysm.ShowStacks"),
	TEXT("How many stacks of each kind the character is holding right now, and "
		 "how many it may hold. All are zero until the node that reads them is "
		 "bought and the event that grants them happens."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			using namespace CataclysmEquipConsole;

			// WHY THERE IS A COMMAND FOR THIS AT ALL. Issues #1002 to #1004. A
			// stack count is not a gameplay attribute, so nothing on the
			// character sheet shows it and `Cataclysm.ShowAttributes` cannot.
			// It expires on its own with nothing running, so a player who
			// cannot see it has no way to tell a node that is not working from
			// one whose stacks ran out a second ago.
			ACataclysmPlayerCharacter* Character = Player(World, Ar);
			UCataclysmAbilitySystemComponent* ASC =
				Character
					? Cast<UCataclysmAbilitySystemComponent>(
						  Character->GetAbilitySystemComponent())
					: nullptr;
			if (!ASC)
			{
				Ar.Log(TEXT("No character."));
				return;
			}

			for (int32 Index = 0; Index < UCataclysmStacks::KindCount; ++Index)
			{
				const ECataclysmStackKind Kind =
					static_cast<ECataclysmStackKind>(Index);
				Ar.Logf(TEXT("  %-18s %2d / %2d   lasts %.0fs"),
						UCataclysmStacks::NameOf(Kind),
						UCataclysmStacks::Held(ASC, Kind),
						UCataclysmStacks::CapFor(Kind),
						UCataclysmStacks::WindowSecondsFor(Kind));
			}
		}));

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmShowDebuffs(
	TEXT("Cataclysm.ShowDebuffs"),
	TEXT("Which harmful effects the character is under right now, how many of "
		 "them count as unique debuffs, and whether one of them is Bleeding. "
		 "Five Masochist nodes read one of those two numbers."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			using namespace CataclysmEquipConsole;

			// WHY THERE IS A COMMAND FOR THIS AT ALL. Issue #962, and the same
			// argument `Cataclysm.ShowStacks` above makes. A debuff count is not
			// a gameplay attribute, so nothing on the character sheet shows it
			// and `Cataclysm.ShowAttributes` cannot. It falls back to nothing on
			// its own with nothing running, so a player who cannot see it has no
			// way to tell a node that is not working from one whose debuff ran
			// out a second ago.
			//
			// THE TAGS AS WELL AS THE COUNT, because the count alone cannot say
			// WHICH effects it counted. A character carrying a stun and a bleed
			// reads two and so does one carrying two ailments; only the list says
			// which, and that is the difference between Thirst for Pain applying
			// and not.
			ACataclysmPlayerCharacter* Character = Player(World, Ar);
			UAbilitySystemComponent* ASC =
				Character ? Character->GetAbilitySystemComponent() : nullptr;
			if (!ASC)
			{
				Ar.Log(TEXT("No character."));
				return;
			}

			Ar.Logf(TEXT("Unique debuffs %d.  Bleeding: %s"),
					UCataclysmDebuffs::CountOn(ASC),
					UCataclysmDebuffs::IsBleeding(ASC) ? TEXT("yes")
													   : TEXT("no"));

			const FGameplayTagContainer Roots = UCataclysmDebuffs::DebuffRoots();
			FGameplayTagContainer Owned;
			ASC->GetOwnedGameplayTags(Owned);

			int32 Listed = 0;
			for (const FGameplayTag& Tag : Owned)
			{
				if (Tag.MatchesAny(Roots))
				{
					Ar.Logf(TEXT("  %s"), *Tag.ToString());
					++Listed;
				}
			}

			if (Listed == 0)
			{
				// SAID PLAINLY RATHER THAN LEFT AS AN EMPTY LIST, the way the
				// Fervour command says why its three rates are zero. This is the
				// ordinary state of an unhurt character and reads as a broken
				// feature otherwise.
				Ar.Log(TEXT("  Nothing. Buy Masochist_basic_ll_b1 with "
							"Cataclysm.SpendPassivePoint, then take a hit below "
							"half health to bleed yourself."));
			}
		}));

// ---------------------------------------------------------------------------
// Level and experience
//
// A STAND-IN FOR KILLING THINGS, and it says so because the shape is temporary.
// The design says an enemy's Enemy Score IS the experience it grants, and Enemy
// Score has no port in this project -- issue #926 -- so nothing in the game can
// yet say what a kill is worth. Until it can, this is how the curve, the level
// and everything that reads a level are exercised at all.
//
// THE STAT LINE IS RE-APPLIED WHEN A LEVEL IS GAINED, by
// `ACataclysmPlayerState::GrantExperience` itself since issue #2744. A level
// raises every per-level term in the class table, so a level gained that did
// not change the character would look like a level that did nothing.
// ---------------------------------------------------------------------------

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmGrantExperience(
	TEXT("Cataclysm.GrantExperience"),
	TEXT("Give the character experience: Cataclysm.GrantExperience <amount>. "
		 "Levels are gained as far as it pays for and the remainder is kept "
		 "toward the next one. A developer's tool: killing creatures grants "
		 "experience in play."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			using namespace CataclysmAttributeConsole;
			using namespace CataclysmEquipConsole;

			if (Args.Num() < 1)
			{
				// READ FROM THE CURVE RATHER THAN TYPED, so a retune cannot leave
				// it stale: it said 230000 until issue #2749's opening.
				Ar.Logf(TEXT("Name an amount: Cataclysm.GrantExperience <amount>. "
							 "Level 2 costs %lld."),
						UCataclysmExperience::CostOfLevel(2));
				return;
			}

			ACataclysmPlayerState* PlayerState = State(World, Ar);
			if (!PlayerState)
			{
				return;
			}

			// Atoi64 AND NOT Atoi, because the later levels cost hundreds of
			// millions and the whole climb is past six billion. A 32-bit read
			// of "6858596102" is not that number.
			const int64 Amount = FCString::Atoi64(*Args[0]);
			if (Amount <= 0)
			{
				Ar.Logf(TEXT("%s is not an amount of experience to grant."),
						*Args[0]);
				return;
			}

			const int32 Before = PlayerState->GetCharacterLevel();

			// THE STAT LINE IS REBUILT BY THE GRANT ITSELF when a level is
			// gained, since issue #2744, so a kill gets it too. This command
			// rebuilt it here until then, and a kill did not.
			const int32 Gained = PlayerState->GrantExperience(Amount);

			const int32 Now = PlayerState->GetCharacterLevel();
			const int64 Next = UCataclysmExperience::CostOfLevel(Now + 1);
			if (Gained > 0)
			{
				Ar.Logf(TEXT("Level %d to %d. %lld of %lld toward level %d."),
						Before, Now, PlayerState->GetExperienceIntoLevel(),
						Next, Now + 1);
			}
			else if (UCataclysmExperience::IsMaxLevel(Now))
			{
				Ar.Logf(TEXT("Already at the maximum level, %d. Nothing to earn."),
						Now);
			}
			else
			{
				Ar.Logf(TEXT("Still level %d. %lld of %lld toward level %d."),
						Now, PlayerState->GetExperienceIntoLevel(), Next, Now + 1);
			}
		}));

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmShowLevel(
	TEXT("Cataclysm.ShowLevel"),
	TEXT("What level the character is, how far into it, and what the next level "
		 "and the whole climb cost."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			using namespace CataclysmAttributeConsole;

			ACataclysmPlayerState* PlayerState = State(World, Ar);
			if (!PlayerState)
			{
				return;
			}

			const int32 Level = PlayerState->GetCharacterLevel();
			const int64 Into = PlayerState->GetExperienceIntoLevel();

			Ar.Logf(TEXT("Level %d of %d."), Level,
					UCataclysmExperience::MaxLevel);

			if (UCataclysmExperience::IsMaxLevel(Level))
			{
				Ar.Log(TEXT("At the maximum level. No further experience is kept."));
			}
			else
			{
				const int64 Next = UCataclysmExperience::CostOfLevel(Level + 1);
				Ar.Logf(TEXT("  %lld of %lld toward level %d, which is %.1f%% of it."),
						Into, Next, Level + 1,
						Next > 0 ? 100.0 * static_cast<double>(Into)
								   / static_cast<double>(Next)
								 : 0.0);
			}

			// EARNED AGAINST THE WHOLE CLIMB, because a level number on its own
			// says nothing about how far through the game a character is. Level
			// 50 is 1.9% of the climb to 100, and that is the design working
			// rather than a fault.
			const int64 Earned = UCataclysmExperience::TotalToReach(Level) + Into;
			const int64 Whole =
				UCataclysmExperience::TotalToReach(UCataclysmExperience::MaxLevel);
			Ar.Logf(TEXT("  %lld earned of %lld for the whole climb, which is %.2f%%."),
					Earned, Whole,
					100.0 * static_cast<double>(Earned) / static_cast<double>(Whole));

			Ar.Logf(TEXT("  %d attribute points, %d of them unspent."),
					PlayerState->AttributePointsAvailable(),
					PlayerState->AttributePointsUnspent());
		}));

// ---------------------------------------------------------------------------
// Character creation
//
// THE SCREEN IS THE WAY THIS IS MEANT TO BE DRIVEN. `Cataclysm.CharacterCreation`
// opens it. It has no key since 2026-11-19, when the project owner gave C to the
// character sheet (issue #2770); new characters are made from the front end's
// New character screen, which is a different screen. These two
// commands exist beside it for the reason every other console command in this
// file exists: an automation test and a person checking one thing quickly both
// need a way in that does not involve a mouse, and the screen's own logic is the
// same code either way.
//
// THEY REPLACE `Cataclysm.PlayerClass` FOR NOTHING. That variable still chooses
// which class stat line the character sits on and is unaffected by this. Which
// class a character is has no answer yet; issue #932 is where it gets one.
// ---------------------------------------------------------------------------

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmChooseAtCreation(
	TEXT("Cataclysm.ChooseAtCreation"),
	TEXT("Choose a starting weapon type and damage type: "
		 "Cataclysm.ChooseAtCreation <weapon type> <damage type>. The character "
		 "puts on a weapon of that type and its six skills come from that "
		 "damage type. Run with no arguments to see what is on offer."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			using namespace CataclysmAttributeConsole;
			using namespace CataclysmEquipConsole;

			const UDataTable* Bases = UCataclysmItemModifiers::LoadBaseTable();
			const UDataTable* Skills = UCataclysmWeaponSkills::LoadGeneratedTable();

			// A WEAPON TYPE MAY BE TWO WORDS -- `2H Crossbow` is one of the
			// fourteen -- and the console splits on spaces. So the damage type
			// is the LAST argument and the weapon type is everything before it,
			// rather than the first two arguments being the answer.
			if (Args.Num() < 2)
			{
				Ar.Logf(TEXT("Weapon types: %s"),
						*FString::JoinBy(
							UCataclysmCharacterCreation::StartingWeaponTypes(Bases),
							TEXT(", "),
							[](const FName& Name) { return Name.ToString(); }));
				Ar.Logf(TEXT("Damage types: %s"),
						*FString::JoinBy(
							UCataclysmItemModifiers::DamageTypeNames(), TEXT(", "),
							[](const FName& Name) { return Name.ToString(); }));
				Ar.Log(TEXT("Not every damage type is on every weapon. "
							"Cataclysm.ShowCreation lists what the one in hand "
							"can carry."));
				return;
			}

			TArray<FString> WeaponWords = Args;
			const FString DamageWord = WeaponWords.Pop();
			const FName WeaponType(*FString::Join(WeaponWords, TEXT(" ")));
			const FName DamageType(*DamageWord);

			ACataclysmPlayerState* PlayerState = State(World, Ar);
			if (!PlayerState)
			{
				return;
			}

			FString Reason;
			if (!PlayerState->ChooseAtCreation(Skills, Bases, WeaponType,
											   DamageType, Reason))
			{
				Ar.Logf(TEXT("Refused: %s"), *Reason);
				return;
			}

			ACataclysmPlayerCharacter* Character = Player(World, Ar);
			if (Character && !Character->ApplyCreationChoice())
			{
				Ar.Log(TEXT("The choice was recorded but the character could "
							"not be changed to match it. The log says why."));
				return;
			}

			Ar.Logf(TEXT("%s, %s. %s"), *DamageType.ToString(),
					*WeaponType.ToString(),
					*UCataclysmCharacterCreation::UnlockedClassesFor(
						PlayerState->GetCreationChoice()));
		}));

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmShowCreation(
	TEXT("Cataclysm.ShowCreation"),
	TEXT("What was chosen when the character was created, which damage types "
		 "the chosen weapon can carry, and which class trees they unlock."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			using namespace CataclysmAttributeConsole;

			ACataclysmPlayerState* PlayerState = State(World, Ar);
			if (!PlayerState)
			{
				return;
			}

			const UDataTable* Skills = UCataclysmWeaponSkills::LoadGeneratedTable();
			const FCataclysmCreationChoice Choice = PlayerState->GetCreationChoice();

			// SAID PLAINLY WHEN NOBODY CHOSE, because the pair below is then the
			// stand-in every character has had since long before the creator
			// existed, and reading it as a choice would be wrong.
			Ar.Logf(TEXT("%s"),
					PlayerState->HasChosenAtCreation()
						? TEXT("Chosen at creation:")
						: TEXT("Nothing was chosen. These are the defaults:"));

			Ar.Logf(TEXT("  weapon type   %s"), *Choice.WeaponType.ToString());
			Ar.Logf(TEXT("  damage type   %s"), *Choice.DamageType.ToString());
			Ar.Logf(TEXT("  %s"),
					*UCataclysmCharacterCreation::SummaryFor(Skills, Choice));
			Ar.Logf(TEXT("  %s"),
					*UCataclysmCharacterCreation::UnlockedClassesFor(Choice));

			Ar.Logf(TEXT("A %s can carry: %s"), *Choice.WeaponType.ToString(),
					*FString::JoinBy(
						UCataclysmCharacterCreation::DamageTypesFor(
							Skills, Choice.WeaponType),
						TEXT(", "),
						[](const FName& Name) { return Name.ToString(); }));
		}));

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmCharacterCreation(
	TEXT("Cataclysm.CharacterCreation"),
	TEXT("Open or close the character creation screen. It has no key: C opens "
		 "the character sheet, and new characters are made from the front end's "
		 "New character screen."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			APlayerController* Plain =
				World ? World->GetFirstPlayerController() : nullptr;
			ACataclysmPlayerController* Controller =
				Cast<ACataclysmPlayerController>(Plain);
			if (!Controller)
			{
				Ar.Log(TEXT("There is no Cataclysm player controller, so there "
							"is nothing to open a screen on."));
				return;
			}

			// THE CONTROLLER'S FUNCTION, rather than a second copy of opening a
			// screen. C called it too until issue #2770 gave C to the
			// character sheet; this command is now its only caller.
			Controller->ToggleCharacterCreation();
		}));

// ---------------------------------------------------------------------------
// Passive points
//
// THE SCREEN IS HOW THIS IS MEANT TO BE DRIVEN. `Cataclysm.PassiveTree` opens
// it and the P key does the same. These exist beside it for the reason every
// other console command in this file exists: a node's row name is long, a person
// checking one thing quickly should not have to click twice, and an automation
// test has no mouse.
//
// A NODE IS NAMED BY ITS ROW IN `game/Data/PassiveNodes.csv`, which is the tree
// and the node identifier together -- `Masochist_basic_spine_005`. A node
// identifier alone is unique only within its tree; fourteen are shared by more
// than one of the four.
// ---------------------------------------------------------------------------

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmShowPassives(
	TEXT("Cataclysm.ShowPassives"),
	TEXT("How many passive points the character has earned and spent, which "
		 "trees its weapons' damage types reach, and how much is in each."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			using namespace CataclysmAttributeConsole;

			ACataclysmPlayerState* PlayerState = State(World, Ar);
			if (!PlayerState)
			{
				return;
			}

			const int32 Level = PlayerState->GetCharacterLevel();
			const int32 Bosses = PlayerState->GetDefeatedCataclysmBosses().Num();

			Ar.Logf(TEXT("Passive points: %d earned, %d spent, %d left. The "
						 "budget is %d."),
					PlayerState->PassivePointsAvailable(),
					PlayerState->GetPassiveAllocation().Total(),
					PlayerState->PassivePointsUnspent(),
					UCataclysmPassivePoints::Budget);

			// WHERE THEY CAME FROM, SEPARATELY. The three sources are the whole
			// award rule and a single total hides which of them is short.
			Ar.Logf(TEXT("  %d from level %d, %d from %d first boss kill%s."),
					UCataclysmPassivePoints::FromLevel(Level), Level,
					UCataclysmPassivePoints::FromBossKills(Bosses), Bosses,
					Bosses == 1 ? TEXT("") : TEXT("s"));

			// AND THE TWO FIGURES OF 2026-10-09, each printed only when it is
			// not nought, so the output for a character with no such gear is
			// the two lines it always was. The points worn gear grants are
			// inside the "earned" figure above; the points adding nothing are
			// inside the "spent" one.
			if (const int32 FromGear = PlayerState->PassivePointsFromGear())
			{
				Ar.Logf(TEXT("  %d from the gear being worn."), FromGear);
			}
			if (const int32 Idle = PlayerState->PassivePointsAddingNothing())
			{
				Ar.Logf(TEXT("  %d spent point%s nothing: gear that granted "
							 "points is no longer worn."),
						Idle, Idle == 1 ? TEXT(" adds") : TEXT("s add"));
			}

			// AND THE FIGURE OF 2026-10-10, printed only when it is not nought.
			// It is inside the "earned" figure above, so without this line the
			// sources printed would not add up to it. Nothing in the game calls
			// `SetPassiveAllocation`, so in play it is nought and nothing prints.
			if (const int32 Handed =
					PlayerState->PassivePointsAnAllocationWasHandedWith())
			{
				Ar.Logf(TEXT("  %d counted as earned because an allocation was "
							 "handed over with %d more point%s than the level and "
							 "boss kills had earned."),
						Handed, Handed, Handed == 1 ? TEXT("") : TEXT("s"));
			}

			const UDataTable* NodeTable = UCataclysmPassiveTree::LoadNodeTable();
			if (!NodeTable)
			{
				Ar.Log(TEXT("The passive node table could not be loaded. Run "
							"python tools/run_editor_python.py "
							"tools/generate_datatable_assets.py"));
				return;
			}

			// WHAT THE WORN WEAPONS CARRY, which is what the trees follow since
			// issue #857 layer 1.
			const TArray<FString> Reachable = PlayerState->ReachableTrees();
			Ar.Logf(TEXT("Reachable trees (the weapons carry %s): %s"),
					*FString::JoinBy(PlayerState->CarriedDamageTypes(), TEXT(", "),
									 [](const FName& Type) { return Type.ToString(); }),
					Reachable.Num() > 0
						? *FString::Join(Reachable, TEXT(", "))
						: TEXT("none"));

			for (const FString& Tree :
				 UCataclysmPassiveTree::TreeNames(NodeTable))
			{
				const int32 Spent = UCataclysmPassiveTree::SpentInTree(
					NodeTable, PlayerState->GetPassiveAllocation(), Tree);
				Ar.Logf(TEXT("  %-12s %3d spent%s"), *Tree, Spent,
						Reachable.Contains(Tree)
							? TEXT("")
							: TEXT("   (not reachable, so nothing in it applies)"));
			}
		}));

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmSpendPassivePoint(
	TEXT("Cataclysm.SpendPassivePoint"),
	TEXT("Put passive points into a node: Cataclysm.SpendPassivePoint <node> "
		 "[count]. The node is a row name in game/Data/PassiveNodes.csv, such as "
		 "Masochist_basic_spine_005. One point without a count. It fills as many "
		 "as it can and says where it stopped. Run with no arguments to list "
		 "what is open."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			using namespace CataclysmAttributeConsole;

			ACataclysmPlayerState* PlayerState = State(World, Ar);
			if (!PlayerState)
			{
				return;
			}

			const UDataTable* NodeTable = UCataclysmPassiveTree::LoadNodeTable();
			const UDataTable* EdgeTable = UCataclysmPassiveTree::LoadEdgeTable();
			if (!NodeTable || !EdgeTable)
			{
				Ar.Log(TEXT("The passive tables could not be loaded. Run "
							"python tools/run_editor_python.py "
							"tools/generate_datatable_assets.py"));
				return;
			}

			// NO ARGUMENT LISTS WHAT IS OPEN, which is what a person actually
			// needs: 293 nodes exist and at any moment a handful can take a
			// point. Listing all of them would be a wall to read.
			if (Args.Num() < 1)
			{
				int32 Listed = 0;
				for (const FString& Tree : PlayerState->ReachableTrees())
				{
					for (const FName& Node :
						 UCataclysmPassiveTree::NodesIn(NodeTable, Tree))
					{
						if (UCataclysmPassiveTree::RefusalForSpending(
								NodeTable, EdgeTable,
								PlayerState->GetPassiveAllocation(), Node,
								PlayerState->PassivePointsAvailable()).IsEmpty())
						{
							Ar.Logf(TEXT("  %s"), *Node.ToString());
							++Listed;
						}
					}
				}
				if (Listed == 0)
				{
					Ar.Log(TEXT("Nothing can take a point right now."));
				}

				// AND A CAPSTONE THAT HAS OPENED AND IS WAITING TO BE DECIDED.
				// Issue #1064. It is listed separately and not above, because
				// it cannot take a point until its option is chosen, so the
				// refusal above is never empty for it. The project owner spent
				// thirty points, crossed the first capstone's threshold of
				// twenty-five, and this command -- the one that says what is
				// open -- said nothing about it at all.
				//
				// THE COMMAND TO TYPE IS PRINTED WITH IT, because the node name
				// and the option number are both needed and neither is
				// guessable from a list of node names.
				int32 Waiting = 0;
				for (const FString& Tree : PlayerState->ReachableTrees())
				{
					for (const FName& Node :
						 UCataclysmPassiveTree::NodesIn(NodeTable, Tree))
					{
						if (!UCataclysmPassiveTree::AwaitsAnOptionChoice(
								NodeTable, PlayerState->GetPassiveAllocation(),
								Node))
						{
							continue;
						}

						if (Waiting == 0)
						{
							Ar.Log(TEXT("Waiting on a choice. A capstone takes "
										"no point until one of its three "
										"options is taken, and the choice is "
										"permanent:"));
						}
						++Waiting;

						const FCataclysmPassiveNodeRow* Row =
							UCataclysmPassiveTree::FindNode(NodeTable, Node);
						Ar.Logf(TEXT("  %s (%s)"),
								Row ? *Row->NodeName : *Node.ToString(),
								*Node.ToString());

						// THE THREE NAMES, because the choice is permanent and
						// a player cannot make it from a node name alone.
						if (Row)
						{
							const TArray<FString> Options =
								UCataclysmPassiveTree::OptionNamesOf(*Row);
							for (int32 Index = 0; Index < Options.Num(); ++Index)
							{
								if (!Options[Index].IsEmpty())
								{
									Ar.Logf(TEXT("      %d  %s"), Index + 1,
											*Options[Index]);
								}
							}
						}

						Ar.Logf(TEXT("      Cataclysm.ChoosePassiveOption %s "
									 "<1, 2 or 3>"), *Node.ToString());
					}
				}
				return;
			}

			// ONE POINT WHEN NO COUNT IS GIVEN, the same shape
			// `Cataclysm.SpendAttributePoint` above uses. FCString::Atoi answers
			// zero for anything that is not a number, and zero is refused below.
			//
			// WHY A COUNT AT ALL. A node deep in a tree opens only once its
			// whole chain is filled, and the chains are long: Thirst for Pain
			// sits behind ten nodes and needs 31 points altogether. One point
			// per command made that 31 commands typed by hand, which is enough
			// friction that the node went unchecked by play.
			const int32 Count = Args.Num() >= 2 ? FCString::Atoi(*Args[1]) : 1;
			if (Count < 1)
			{
				Ar.Logf(TEXT("Refused: %d is not a number of points to spend."),
						Count);
				return;
			}

			const FName Node(*Args[0]);

			// STOPS AT THE FIRST REFUSAL AND KEEPS WHAT IT ALREADY SPENT. A
			// count larger than the node's remaining room, or than the points
			// the character holds, fills what it can and says where it stopped.
			// Undoing the earlier ones would be worse: the character would be
			// back where it started with no sign of how far it got.
			int32 Spent = 0;
			FString Reason;
			while (Spent < Count && PlayerState->SpendPassivePoint(Node, Reason))
			{
				++Spent;
			}

			if (Spent == 0)
			{
				Ar.Logf(TEXT("Refused: %s"), *Reason);
				return;
			}

			Ar.Logf(TEXT("%s. %d left."),
					*UCataclysmPassiveTree::DescribeNode(
						NodeTable, EdgeTable,
						PlayerState->GetPassiveAllocation(), Node,
						PlayerState->PassivePointsAvailable()),
					PlayerState->PassivePointsUnspent());

			if (Spent < Count)
			{
				// SAID PLAINLY RATHER THAN LEFT TO BE INFERRED FROM THE COUNT.
				// Asking for eight and getting six is the ordinary case at the
				// edge of a node's maximum, and it reads as a broken command
				// otherwise.
				Ar.Logf(TEXT("Put in %d of the %d asked for. Stopped because: %s"),
						Spent, Count, *Reason);
			}
		}));

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmChoosePassiveOption(
	TEXT("Cataclysm.ChoosePassiveOption"),
	TEXT("Take one of a capstone's three options: "
		 "Cataclysm.ChoosePassiveOption <node> <1, 2 or 3>. The choice is "
		 "permanent until the whole tree is respecced."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			using namespace CataclysmAttributeConsole;

			if (Args.Num() < 2)
			{
				Ar.Log(TEXT("Name a capstone node and an option: 1, 2 or 3."));
				return;
			}

			ACataclysmPlayerState* PlayerState = State(World, Ar);
			if (!PlayerState)
			{
				return;
			}

			const FName Node(*Args[0]);
			FString Reason;
			if (!PlayerState->ChoosePassiveOption(Node, FCString::Atoi(*Args[1]),
												  Reason))
			{
				Ar.Logf(TEXT("Refused: %s"), *Reason);
				return;
			}

			const FCataclysmPassiveNodeRow* Row = UCataclysmPassiveTree::FindNode(
				UCataclysmPassiveTree::LoadNodeTable(), Node);
			const int32 Chosen = PlayerState->GetPassiveAllocation()
									 .ChosenOptionIn(Node);
			Ar.Logf(TEXT("%s: %s"), Row ? *Row->NodeName : *Node.ToString(),
					Row ? *UCataclysmPassiveTree::OptionNamesOf(*Row)[Chosen - 1]
						: TEXT(""));
		}));

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmResetPassivePoints(
	TEXT("Cataclysm.ResetPassivePoints"),
	TEXT("Return every passive point, and every capstone choice with them, for "
		 "nothing. The passive tree's Respec button does it for days of the run."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			using namespace CataclysmAttributeConsole;

			ACataclysmPlayerState* PlayerState = State(World, Ar);
			if (!PlayerState)
			{
				return;
			}

			const int32 Returned = PlayerState->GetPassiveAllocation().Total();
			FString Reason;
			if (!PlayerState->ResetPassivePoints(Reason))
			{
				Ar.Logf(TEXT("Refused: %s"), *Reason);
				return;
			}
			Ar.Logf(TEXT("%d passive point%s returned. %d to spend."), Returned,
					Returned == 1 ? TEXT("") : TEXT("s"),
					PlayerState->PassivePointsUnspent());
		}));

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmDefeatCataclysmBoss(
	TEXT("Cataclysm.DefeatCataclysmBoss"),
	TEXT("Record the first defeat of a unique Cataclysm boss, which is worth 10 "
		 "passive points: Cataclysm.DefeatCataclysmBoss <name>. A stand-in "
		 "until a Cataclysm boss exists in the game."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			using namespace CataclysmAttributeConsole;

			if (Args.Num() < 1)
			{
				Ar.Log(TEXT("Name a boss. Any name will do; there are none in "
							"the game yet, and the design gives eight."));
				return;
			}

			ACataclysmPlayerState* PlayerState = State(World, Ar);
			if (!PlayerState)
			{
				return;
			}

			const FName Boss(*Args[0]);
			if (!PlayerState->RecordCataclysmBossDefeat(Boss))
			{
				Ar.Logf(TEXT("%s was already beaten, so it is worth nothing "
							 "further. Only a first defeat pays."),
						*Boss.ToString());
				return;
			}

			Ar.Logf(TEXT("%s beaten for the first time. %d passive points "
						 "earned, %d left to spend."),
					*Boss.ToString(), UCataclysmPassivePoints::PerFirstBossKill,
					PlayerState->PassivePointsUnspent());
		}));

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmPassiveTreeScreen(
	TEXT("Cataclysm.PassiveTree"),
	TEXT("Open or close the passive tree screen. The P key does the same "
		 "thing, once the input assets have been generated."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			ACataclysmPlayerController* Controller =
				Cast<ACataclysmPlayerController>(
					World ? World->GetFirstPlayerController() : nullptr);
			if (!Controller)
			{
				Ar.Log(TEXT("There is no Cataclysm player controller, so there "
							"is nothing to open a screen on."));
				return;
			}

			Controller->TogglePassiveTree();
		}));

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmPassiveTreeZoom(
	TEXT("Cataclysm.PassiveTreeZoom"),
	TEXT("Scale the passive tree view: Cataclysm.PassiveTreeZoom <notches>. "
		 "Positive scales in, negative out, and no argument fits the whole tree "
		 "in the panel. The mouse wheel does the same, and dragging with the "
		 "right button moves the view."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			ACataclysmPlayerController* Controller =
				Cast<ACataclysmPlayerController>(
					World ? World->GetFirstPlayerController() : nullptr);
			if (!Controller)
			{
				Ar.Log(TEXT("There is no Cataclysm player controller."));
				return;
			}

			// NOTHING MEANS FIT, which is the thing a person wants most often
			// after panning into a limb and losing the rest of the tree.
			const float Notches = Args.Num() >= 1
				? FCString::Atof(*Args[0]) : 0.0f;
			Controller->ZoomPassiveTree(Notches);
		}));

// ---------------------------------------------------------------------------
// The empire, issue #1087
//
// WHY THESE EXIST AT ALL. Nothing in the game advances the day. Walking a
// dungeon and spending days at the forge are what eventually will, and neither
// reaches the empire layer yet, so without a command to move time the empire
// overview shows an empire on day 0 for ever.
// ---------------------------------------------------------------------------

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmEmpireMapScreen(
	TEXT("Cataclysm.EmpireMap"),
	TEXT("Open or close the empire overview, starting an empire run if there is none. M opens it too."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			ACataclysmPlayerController* Controller =
				Cast<ACataclysmPlayerController>(
					World ? World->GetFirstPlayerController() : nullptr);
			if (!Controller)
			{
				Ar.Log(TEXT("There is no Cataclysm player controller, so there "
							"is nothing to open a screen on."));
				return;
			}

			// THE RUN IS STARTED BY `ToggleEmpireMap`, when there is none, and
			// no longer here: the M key calls the same function, and moving the
			// line there on 2026-11-17 is what makes the key and this command
			// one behaviour rather than two copies.
			Controller->ToggleEmpireMap();
		}));

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmEmpireBegin(
	TEXT("Cataclysm.EmpireBegin"),
	TEXT("Start a fresh empire run: Cataclysm.EmpireBegin [seed] [static|"
		 "accelerating|swelling|both] [0 Standard, 1 Hardcore, 2 Heretic] "
		 "[difficulty tier 1-8]. THROWS AWAY THE RUN IN PROGRESS. The same seed "
		 "gives the same empire. The tier decides how many Cataclysms the run "
		 "faces and how many modifiers each dungeon carries; leave it out and "
		 "the run takes the tier the game is being played at, which is "
		 "Cataclysm.DifficultyTier or the game mode's own."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			UCataclysmGameInstance* Instance = World
				? Cast<UCataclysmGameInstance>(World->GetGameInstance())
				: nullptr;
			if (!Instance)
			{
				Ar.Log(TEXT("This world has no Cataclysm game instance, so "
							"there is nowhere for a run to live. Check "
							"GameInstanceClass in Config/DefaultEngine.ini."));
				return;
			}

			const int32 Seed = Args.Num() >= 1 ? FCString::Atoi(*Args[0]) : 1;

			ECataclysmSurgeMode Mode = ECataclysmSurgeMode::Static;
			if (Args.Num() >= 2)
			{
				const FString Named = Args[1].ToLower();
				if (Named == TEXT("accelerating"))
				{
					Mode = ECataclysmSurgeMode::Accelerating;
				}
				else if (Named == TEXT("swelling"))
				{
					Mode = ECataclysmSurgeMode::Swelling;
				}
				else if (Named == TEXT("both"))
				{
					Mode = ECataclysmSurgeMode::Both;
				}
				else if (Named != TEXT("static"))
				{
					Ar.Logf(TEXT("'%s' is not an escalation. Use static, "
								 "accelerating, swelling or both."), *Args[1]);
					return;
				}
			}

			const int32 Rung = Args.Num() >= 3 ? FCString::Atoi(*Args[2]) : 0;

			// THE DIFFICULTY TIER, OR NOTHING AND LET THE GAME SAY. It decides
			// how many Cataclysms the run faces and how many modifiers each
			// dungeon carries. Zero is what `UCataclysmGameInstance::
			// BeginEmpireRun` reads as "ask `ACataclysmGameMode::
			// DifficultyTierIn`", so leaving the argument out now starts a run
			// at the tier the game is actually being played at rather than at a
			// hard 1. That join is issue #1444; this argument stays because
			// naming a tier outright is still the quickest way to look at a
			// deep one.
			//
			// AN ARGUMENT THAT IS GIVEN IS CLAMPED to the eight tiers the design
			// has, so a typo asks for a run that exists. A typed zero is
			// therefore tier 1 and not "ask the game": somebody who names a
			// tier means it, and zero is not one of the eight.
			const int32 Tier = Args.Num() >= 4
				? FMath::Clamp(FCString::Atoi(*Args[3]),
							   ACataclysmGameMode::LowestDifficultyTier,
							   ACataclysmGameMode::HighestDifficultyTier)
				: 0;

			UCataclysmEmpireRun* Run =
				Instance->BeginEmpireRun(Seed, Mode, Rung, Tier);

			Ar.Logf(TEXT("A fresh empire, seed %d. %s"), Seed, *Run->Describe());
		}));

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmEmpireAdvance(
	TEXT("Cataclysm.EmpireAdvance"),
	TEXT("Pass days in the empire: Cataclysm.EmpireAdvance <days>. One day with "
		 "no argument. Surges land, timers run out, cities fall."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			UCataclysmEmpireRun* Run =
				UCataclysmGameInstance::EmpireRunFor(World, /*bStartIfNone*/ true);
			if (!Run)
			{
				Ar.Log(TEXT("This world has no Cataclysm game instance, so "
							"there is no empire to advance."));
				return;
			}

			// NOT IN THE MIDDLE OF A WALK. Since 2026-10-24 nothing resolves
			// while the player is inside a dungeon, by the owner's decision, and
			// days passed by hand here would resolve exactly that. Ruled by the
			// coordinating session that day. Until issue #2733 slice 3 this said
			// `Cataclysm.LeaveDungeon` first; that refuses mid-walk now, so the
			// words name the two ways a walk ends.
			if (Run->IsAWalkUnderWay())
			{
				Ar.Log(TEXT("A dungeon is being walked, and its days pass when "
							"you leave it: clear its last floor, or die in it."));
				return;
			}

			const int32 Days = Args.Num() >= 1
				? FMath::Max(1, FCString::Atoi(*Args[0])) : 1;

			// EVERY DAY REPORTED, NOT A SUMMARY. What a person running this
			// wants to know is which day a city was lost on, and a total loses
			// exactly that.
			for (const FCataclysmDayReport& Report : Run->AdvanceDays(Days))
			{
				// A DAY WHOSE ONLY EVENT IS A MOVE IS NOT SKIPPED. Every move
				// today comes with a timer in `Resolved` or a city in `Fallen`,
				// so this asks `Relocated` for a line that cannot be lost to a
				// later change in either. Since 2026-10-21.
				if (Report.Spawned.IsEmpty() && Report.Resolved.IsEmpty()
					&& Report.Fallen.IsEmpty() && Report.Relocated.IsEmpty())
				{
					continue;
				}

				TArray<FString> Parts;
				// SEVERAL SURGES ON ONE DAY SAY SO: since issue #2865 every city that falls fires its own.
				if (Report.Surges > 1)
				{
					Parts.Add(FString::Printf(TEXT("%d surges brought %d dungeons"),
											  Report.Surges, Report.Spawned.Num()));
				}
				else if (Report.bSurged)
				{
					Parts.Add(FString::Printf(TEXT("a surge brought %d dungeons"),
											  Report.Spawned.Num()));
				}
				if (!Report.Resolved.IsEmpty())
				{
					Parts.Add(FString::Printf(TEXT("%d dungeons resolved"),
											  Report.Resolved.Num()));
				}

				// WHICH CITY EACH HIT LANDED ON, one part a hit. An ordinary
				// dungeon hits once and leaves; a Quest dungeon's timer hits
				// its host and the dungeon stays or moves. Since 2026-10-13.
				for (const int32 HitCityId : Report.HitAndLeft)
				{
					const FCataclysmCity* HitCity = Run->Map
						? Run->Map->Find(HitCityId) : nullptr;
					Parts.Add(FString::Printf(
						TEXT("a dungeon hit %s and left"),
						HitCity ? *HitCity->Name : TEXT("a city")));
				}
				for (const int32 HitCityId : Report.QuestHits)
				{
					const FCataclysmCity* HitCity = Run->Map
						? Run->Map->Find(HitCityId) : nullptr;
					Parts.Add(FString::Printf(
						TEXT("a Quest dungeon's timer hit %s"),
						HitCity ? *HitCity->Name : TEXT("a city")));
				}
				for (const int32 CityId : Report.Fallen)
				{
					const FCataclysmCity* City = Run->Map
						? Run->Map->Find(CityId) : nullptr;
					Parts.Add(FString::Printf(TEXT("%s FELL"),
											  City ? *City->Name : TEXT("a city")));
				}

				// WHERE EACH QUEST DUNGEON A FALL MOVED WENT, one part a move,
				// since 2026-10-21: a fall moves a Quest dungeon rather than
				// absorbing it. Read from the report's own record of the two
				// cities and not off the dungeon, which a later day may have
				// moved again by the time this prints.
				for (int32 Move = 0; Move < Report.MovedByAFall.Num(); ++Move)
				{
					const int32 FromId = Report.MovedByAFallFrom.IsValidIndex(Move)
						? Report.MovedByAFallFrom[Move] : INDEX_NONE;
					const int32 ToId = Report.MovedByAFallTo.IsValidIndex(Move)
						? Report.MovedByAFallTo[Move] : INDEX_NONE;
					const FCataclysmCity* From = Run->Map
						? Run->Map->Find(FromId) : nullptr;
					const FCataclysmCity* To = Run->Map
						? Run->Map->Find(ToId) : nullptr;
					const TCHAR* FromName = From ? *From->Name : TEXT("a city");
					Parts.Add(FString::Printf(
						TEXT("a Quest dungeon moved from %s to %s because %s fell"),
						FromName, To ? *To->Name : TEXT("a city"), FromName));
				}

				Ar.Logf(TEXT("Day %d: %s"), Report.Day,
						*FString::Join(Parts, TEXT(", ")));
			}

			Ar.Log(*Run->Describe());
		}));

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmShowEmpire(
	TEXT("Cataclysm.ShowEmpire"),
	TEXT("Print the empire as it stands: the day, the map, how far the "
		 "Cataclysm is from the Pillar, and what is standing where."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			UCataclysmEmpireRun* Run =
				UCataclysmGameInstance::EmpireRunFor(World, /*bStartIfNone*/ false);
			if (!Run)
			{
				Ar.Log(TEXT("No run has been started. Cataclysm.EmpireBegin "
							"starts one, and Cataclysm.EmpireMap opens the "
							"screen and starts one if there is none."));
				return;
			}

			Ar.Log(*Run->Describe());
		}));

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmCityUpgrades(
	TEXT("Cataclysm.CityUpgrades"),
	TEXT("List a city's upgrades and what it could still buy: "
		 "Cataclysm.CityUpgrades <cityId>. Cataclysm.EmpireMap shows which "
		 "city is which."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			UCataclysmEmpireRun* Run =
				UCataclysmGameInstance::EmpireRunFor(World, /*bStartIfNone*/ false);
			if (!Run || !Run->Map)
			{
				Ar.Log(TEXT("No run has been started. Cataclysm.EmpireBegin "
							"starts one."));
				return;
			}

			const int32 CityId = Args.Num() >= 1 ? FCString::Atoi(*Args[0]) : 0;

			const FCataclysmCity* City = Run->Map->Find(CityId);
			if (!City)
			{
				Ar.Logf(TEXT("There is no city %d. They are numbered 0 to 24."),
						CityId);
				return;
			}

			Ar.Logf(TEXT("%s: %d of %d upgrade slots filled."), *City->Name,
					City->Upgrades.Num() + City->Building.Num(), Run->Map->SlotsPerCity()); // With its build: #2825.

			for (const FCataclysmCityUpgrade& Held : City->Upgrades)
			{
				Ar.Logf(TEXT("  has  %s (%s, %.2f)"), *Held.RowName.ToString(),
						*UCataclysmCityUpgradeRules::EffectName(Held.Effect),
						Held.Value);
			}

			// AND WHAT IT IS BUILDING, since issue #2825.
			const FString Building = UCataclysmCityScreenLayout::BuildLineFor(Run, CityId);
			if (!Building.IsEmpty())
			{
				Ar.Logf(TEXT("  building  %s"), *Building);
			}

			// WHAT IT COULD BUY, AND WHAT IT COULD NOT, because five of the
			// twenty-four upgrades are waiting on a system that does not exist
			// and a person reading this needs to see which.
			for (const FName RowName : UCataclysmCityUpgradeMapping::AllRowNames())
			{
				const FCataclysmCityUpgrade Upgrade =
					UCataclysmCityUpgradeMapping::MakeFromTable(RowName);

				if (City->HasUpgrade(RowName) || City->IsBuilding(RowName))
				{
					continue;
				}

				if (!UCataclysmCityUpgradeRules::IsBuilt(Upgrade.Effect))
				{
					Ar.Logf(TEXT("  --   %s (%s does nothing yet)"),
							*RowName.ToString(),
							*UCataclysmCityUpgradeRules::EffectName(
								Upgrade.Effect));
					continue;
				}

				// WITH ITS PRICE IN THIS RUN, since issue #2742's second slice, AND
				// ITS DAYS TO BUILD, since issue #2825.
				Ar.Logf(TEXT("  buy  %s (%s, %.2f) for %s, %s"), *RowName.ToString(),
						*UCataclysmCityUpgradeRules::EffectName(Upgrade.Effect),
						Upgrade.Value,
						*UCataclysmCityUpgradePurchase::PriceText(
							UCataclysmCityUpgradePurchase::PriceIn(World, Run, RowName, City->CityId)),
						*UCataclysmCityUpgradePurchase::BuildDaysText(
							UCataclysmCityUpgradePurchase::BuildDaysIn(World, Run, RowName, City->CityId)));
			}
		}));

// BRIBERY FROM THE CONSOLE, beside the city screen's Bribe button (issue #2741 slice 9, V14): the same
// `FCataclysmDungeonBribe::Bribe`, so the two cannot disagree.
static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmBribeDungeon(
	TEXT("Cataclysm.BribeDungeon"),
	TEXT("Bribery: reset one dungeon's timer to its start for 20,000 gold at difficulty tier 1, once a surge: "
		 "Cataclysm.BribeDungeon <dungeonId>. Needs Bribery in the empire upgrade tree and the whole fee in the "
		 "balance; says why when it refuses."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			UCataclysmEmpireRun* Run = UCataclysmGameInstance::EmpireRunFor(World, /*bStartIfNone*/ false);
			if (!Run || !Run->Map)
			{
				Ar.Log(TEXT("No run has been started. Cataclysm.EmpireBegin starts one."));
				return;
			}
			if (Args.Num() < 1)
			{
				Ar.Log(TEXT("Cataclysm.BribeDungeon <dungeonId>."));
				return;
			}
			const int32 DungeonId = FCString::Atoi(*Args[0]);
			const FString Refused = FCataclysmDungeonBribe::Bribe(World, Run, DungeonId);
			Ar.Logf(TEXT("%s"), Refused.IsEmpty()
				? *FString::Printf(TEXT("Dungeon %d's timer is reset to its start for %lld gold."), DungeonId,
								   FCataclysmDungeonBribe::FeeIn(Run))
				: *Refused);
		}));

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmBuyCityUpgrade(
	TEXT("Cataclysm.BuyCityUpgrade"),
	TEXT("Spend one of a city's upgrade slots: Cataclysm.BuyCityUpgrade "
		 "<cityId> <rowName> [rush]. Cataclysm.CityUpgrades lists the row names and "
		 "prices. It costs the character playing that much gold now, and the "
		 "upgrade does nothing until its days to build have passed: 6 days at "
		 "upgrade tier 1. A city builds one upgrade at a time. With rush, and "
		 "Rapid Funding held in the empire upgrade tree, it costs 150% for 2 "
		 "days fewer."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			UCataclysmEmpireRun* Run =
				UCataclysmGameInstance::EmpireRunFor(World, /*bStartIfNone*/ false);
			if (!Run || !Run->Map)
			{
				Ar.Log(TEXT("No run has been started. Cataclysm.EmpireBegin "
							"starts one."));
				return;
			}

			if (Args.Num() < 2)
			{
				Ar.Log(TEXT("Cataclysm.BuyCityUpgrade <cityId> <rowName>. "
							"Cataclysm.CityUpgrades <cityId> lists what a city "
							"can buy."));
				return;
			}

			const int32 CityId = FCString::Atoi(*Args[0]);
			const FName RowName(*Args[1]);
			// A RUSH, issue #2832: Rapid Funding's, refused by `Buy` when it is not held.
			const bool bRush = Args.Num() > 2 && Args[2].Equals(TEXT("rush"), ESearchCase::IgnoreCase);

			const FCataclysmCityUpgrade Upgrade =
				UCataclysmCityUpgradeMapping::MakeFromTable(RowName);

			if (!Upgrade.IsValid())
			{
				// TOLD APART FROM A REFUSAL, because "there is no such row" and
				// "that upgrade does nothing yet" are different problems and
				// only one of them is a typing mistake.
				Ar.Logf(TEXT("There is no upgrade called %s in "
							 "game/Data/CityUpgrades.csv, or the mapping does "
							 "not recognise it. Cataclysm.CityUpgrades %d "
							 "lists the names."),
						*RowName.ToString(), CityId);
				return;
			}

			// BOUGHT AS THE CITY SCREEN BUYS, with the character's gold, since
			// issue #2742's second slice.
			const int64 Price = bRush ? UCataclysmCityUpgradePurchase::RushPriceIn(World, Run, RowName, CityId)
									  : UCataclysmCityUpgradePurchase::PriceIn(World, Run, RowName, CityId);
			const int64 Held = UCataclysmCityUpgradePurchase::GoldHeldIn(World);
			const ECataclysmCityUpgradeResult Result =
				UCataclysmCityUpgradePurchase::Buy(World, Run, CityId, RowName, bRush);

			// AND THE DAY IT WILL BE FINISHED, since issue #2825.
			const int32 ReadyDay = Run->BuildReadyDay(CityId);
			const FString Said =
				Result != ECataclysmCityUpgradeResult::Bought
					? UCataclysmCityUpgradePurchase::RefusalTextIn(World, Result, Price, Held)
					: ReadyDay == INDEX_NONE
						  ? FString::Printf(TEXT("Bought for %s."),
											*UCataclysmCityUpgradePurchase::PriceText(Price))
						  : FString::Printf(TEXT("Bought for %s; being built, ready on day %d."),
											*UCataclysmCityUpgradePurchase::PriceText(Price), ReadyDay);
			Ar.Logf(TEXT("%s"), *Said);

			if (Result == ECataclysmCityUpgradeResult::Bought)
			{
				const FCataclysmCity* City = Run->Map->Find(CityId);

				Ar.Logf(TEXT("%s now has %d of %d slots filled. Defence %.0f of "
							 "%.0f, %.0f of %.0f people."),
						*City->Name, City->Upgrades.Num() + City->Building.Num(), // With its build: #2825.
						Run->Map->SlotsPerCity(), Run->Map->DefenceOf(*City), Run->Map->EffectiveMaxDefence(*City),
						Run->Map->PopulationOf(*City), Run->Map->EffectiveMaxPopulation(*City)); // With the tree: #2741 3a.
			}
		}));

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmRaiseCityUpgrade(
	TEXT("Cataclysm.RaiseCityUpgrade"),
	TEXT("Raise an upgrade a city holds by one tier, in the same slot: Cataclysm.RaiseCityUpgrade "
		 "<cityId> <rowName> [rush]. It costs the next tier's gold now and takes its days to build, 12 to "
		 "tier 2 and 24 to tier 3; the upgrade acts at its old tier until then. Tier 3 is the top. A city "
		 "builds one thing at a time. Issue #1265."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			UCataclysmEmpireRun* Run = UCataclysmGameInstance::EmpireRunFor(World, /*bStartIfNone*/ false);
			if (!Run || !Run->Map)
			{
				Ar.Log(TEXT("No run has been started. Cataclysm.EmpireBegin starts one."));
				return;
			}
			if (Args.Num() < 2)
			{
				Ar.Log(TEXT("Cataclysm.RaiseCityUpgrade <cityId> <rowName> [rush]. Cataclysm.CityUpgrades <cityId> "
							"lists what a city holds."));
				return;
			}

			const int32 CityId = FCString::Atoi(*Args[0]);
			const FName RowName(*Args[1]);
			const bool bRush = Args.Num() > 2 && Args[2].Equals(TEXT("rush"), ESearchCase::IgnoreCase);

			// RAISED AS THE CITY SCREEN RAISES, through the one place that charges.
			const int32 Tier = UCataclysmCityUpgradePurchase::RaiseTierIn(Run, CityId, RowName);
			const int64 Price = bRush ? UCataclysmCityUpgradePurchase::RushPriceIn(World, Run, RowName, CityId, Tier)
									  : UCataclysmCityUpgradePurchase::PriceIn(World, Run, RowName, CityId, Tier);
			const int64 Held = UCataclysmCityUpgradePurchase::GoldHeldIn(World);
			const ECataclysmCityUpgradeResult Result =
				UCataclysmCityUpgradePurchase::Raise(World, Run, CityId, RowName, bRush);
			const int32 ReadyDay = Run->BuildReadyDay(CityId);
			const FString Said =
				Result != ECataclysmCityUpgradeResult::Bought
					? UCataclysmCityUpgradePurchase::RefusalTextIn(World, Result, Price, Held)
					: ReadyDay == INDEX_NONE
						  ? FString::Printf(TEXT("Raised to tier %d for %s."), Tier,
											*UCataclysmCityUpgradePurchase::PriceText(Price))
						  : FString::Printf(TEXT("Raising to tier %d for %s; being built, ready on day %d."), Tier,
											*UCataclysmCityUpgradePurchase::PriceText(Price), ReadyDay);
			Ar.Logf(TEXT("%s"), *Said);
		}));

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmEnterDungeon(
	TEXT("Cataclysm.EnterDungeon"),
	TEXT("Walk a dungeon that stands on the empire map: Cataclysm.EnterDungeon "
		 "<id>. With no argument, the shallowest one standing. Its timer stops, "
		 "every other one keeps counting, and each floor you go down costs the "
		 "empire a day. Only works in a dungeon level, and not while a walk is "
		 "under way: there is no leaving a dungeon early."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			ACataclysmDungeonGameMode* Mode = World
				? World->GetAuthGameMode<ACataclysmDungeonGameMode>() : nullptr;
			if (!Mode)
			{
				Ar.Log(TEXT("This level is not a dungeon, so there is no floor "
							"to walk. Open L_Dungeon and press Play."));
				return;
			}

			// NOT MID-WALK: entering another dungeon would leave this one unfinished, and there is no leaving a
			// dungeon early. Issue #2733 slice 3, ruled 2026-11-17 (Q4); until then the walk was left first.
			if (Mode->EmpireDungeonId != INDEX_NONE)
			{
				Ar.Log(FCataclysmWalkFromTheScreen::NoLeavingEarlyText(Mode->EmpireDungeonId));
				return;
			}

			UCataclysmEmpireRun* Run =
				UCataclysmGameInstance::EmpireRunFor(World, /*bStartIfNone*/ true);
			if (!Run)
			{
				Ar.Log(TEXT("This world has no Cataclysm game instance, so there "
							"is no empire to walk a dungeon of."));
				return;
			}

			// THE FIRST SURGE HAS TO HAVE LANDED. Since issue #2733 a run the game
			// begins fires it on day 0, so this does nothing on a new run's first
			// day. It is kept for a board with nothing standing on it for any
			// other reason, which a run begun by `UCataclysmEmpireRun::Begin` alone
			// has on day 0, so a player is not told there are no dungeons and left
			// to think the command broken. ONLY WHEN THE BOARD IS EMPTY, so it
			// never spends a day of a run that has dungeons.
			if (Run->DungeonCount() == 0)
			{
				Run->AdvanceDay();
			}

			int32 DungeonId = INDEX_NONE;

			if (Args.Num() >= 1)
			{
				DungeonId = FCString::Atoi(*Args[0]);
			}
			else
			{
				// THE SHALLOWEST ONE STANDING, because it is the one a player
				// with nothing else to go on would pick: fewest floors is fewest
				// days, and the choice is what the strategy layer is about.
				int32 Fewest = MAX_int32;
				for (const FCataclysmDungeon& Dungeon : Run->Dungeons)
				{
					if (Dungeon.Floors < Fewest)
					{
						Fewest = Dungeon.Floors;
						DungeonId = Dungeon.DungeonId;
					}
				}
			}

			const FCataclysmDungeon* Chosen = Run->FindDungeon(DungeonId);
			if (!Chosen)
			{
				Ar.Logf(TEXT("No dungeon %d is standing on the map. %d are: run "
							 "Cataclysm.ShowEmpire to see them."),
						DungeonId, Run->DungeonCount());
				return;
			}

			const FCataclysmCity* City = Run->Map
				? Run->Map->Find(Chosen->CityId) : nullptr;

			if (!Mode->EnterEmpireDungeon(DungeonId))
			{
				Ar.Logf(TEXT("Dungeon %d could not be entered."), DungeonId);
				return;
			}

			// "NO CITY" IS THE CATACLYSM BOSS DUNGEON'S, which stands on none since
			// 2026-11-02 (issue #1324 slice 6b). It said "nowhere" until then.
			// THE DAYS ARE THE WALK'S AS THE RUN CHARGES THEM, with any city upgrade and the empire upgrade tree, since
			// issue #2741 slice 4; it printed the floors as the days until then. In the screens' own words since
			// 2027-01-01, "walk 4 days".
			Ar.Logf(TEXT("Walking dungeon %d on %s: %d floors, %s if you "
						 "clear it. Day %d."),
					DungeonId,
					City ? *City->Name : TEXT("no city"),
					Chosen->Floors, *UCataclysmEmpireMapLayout::WalkDaysShown(Run->EffectiveWalkDaysFor(*Chosen)), Run->Day());
		}));

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmLeaveDungeon(
	TEXT("Cataclysm.LeaveDungeon"),
	TEXT("Refused while a walk is under way: there is no leaving a dungeon early. "
		 "A walk ends by clearing its last floor or by dying in it. Until issue "
		 "#2733 this stopped the walk without clearing the dungeon."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			ACataclysmDungeonGameMode* Mode = World
				? World->GetAuthGameMode<ACataclysmDungeonGameMode>() : nullptr;
			if (!Mode)
			{
				Ar.Log(TEXT("This level is not a dungeon."));
				return;
			}

			if (Mode->EmpireDungeonId == INDEX_NONE)
			{
				Ar.Log(TEXT("No dungeon of the empire is being walked."));
				return;
			}

			// NO LEAVING A DUNGEON EARLY. The design: "There is no town portal and no way out except clearing the
			// dungeon or dying." Issue #2733 slice 3, ruled by the coordinating session on 2026-11-17 (Q4): the same
			// sentence as a Walk press mid-walk, and no override. Until then this left the walk, its days run and the
			// dungeon still standing.
			Ar.Log(FCataclysmWalkFromTheScreen::NoLeavingEarlyText(Mode->EmpireDungeonId));
		}));

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmPracticeBoss(
	TEXT("Cataclysm.PracticeBoss"),
	TEXT("Fight one Cataclysm's boss in its own arena: Cataclysm.PracticeBoss <Cataclysm> <difficulty tier 1-8>, for "
		 "example Cataclysm.PracticeBoss Void 1. The character and its run are saved first and loaded again when the fight "
		 "ends, won or lost, and nothing of the fight is saved. Cataclysm.PracticeBoss end stops it."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			ACataclysmGameMode* Mode = World ? World->GetAuthGameMode<ACataclysmGameMode>() : nullptr;
			if (!Mode)
			{
				Ar.Log(TEXT("Nobody is playing in this level. Continue a character first."));
				return;
			}

			if (Args.Num() == 1 && Args[0].Equals(TEXT("end"), ESearchCase::IgnoreCase))
			{
				UCataclysmKeptCampaign* Campaign = UCataclysmKeptCampaign::In(World);
				Ar.Log(Campaign && Campaign->GiveBack()
						   ? TEXT("The practice fight is over. The character is loaded again as it was before it.")
						   : TEXT("No practice fight is under way."));
				return;
			}

			ECataclysmType Cataclysm = ECataclysmType::None;
			TArray<FString> Names;
			for (const ECataclysmType Each : UCataclysmRoster::All())
			{
				Names.Add(UCataclysmRoster::NameFor(Each).ToString());
				if (Args.Num() == 2 && Names.Last().Equals(Args[0], ESearchCase::IgnoreCase))
				{
					Cataclysm = Each;
				}
			}
			const int32 Tier = Args.Num() == 2 ? FCString::Atoi(*Args[1]) : 0;
			if (Cataclysm == ECataclysmType::None || Tier < ACataclysmGameMode::LowestDifficultyTier
				|| Tier > ACataclysmGameMode::HighestDifficultyTier)
			{
				Ar.Logf(TEXT("Name a Cataclysm and a difficulty tier from %d to %d, for example Cataclysm.PracticeBoss Void 1. "
							 "The Cataclysms are %s."),
						ACataclysmGameMode::LowestDifficultyTier, ACataclysmGameMode::HighestDifficultyTier,
						*FString::Join(Names, TEXT(", ")));
				return;
			}

			// THE DEVELOPER'S VARIABLE WINS OVER ANY RUN'S TIER (`ACataclysmGameMode::DifficultyTierFor`), so while it is
			// set the fight would not be at the tier asked for.
			const IConsoleVariable* Override = IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.DifficultyTier"));
			if (Override && Override->GetInt() > 0 && Override->GetInt() != Tier)
			{
				Ar.Logf(TEXT("Cataclysm.DifficultyTier is set to %d, which would decide the fight's tier. Set it to 0 first."),
						Override->GetInt());
				return;
			}

			const FString Refusal = Mode->BeginPracticeFight(Cataclysm, Tier);
			if (!Refusal.IsEmpty())
			{
				Ar.Log(Refusal);
				return;
			}
			Ar.Logf(TEXT("The %s Cataclysm's boss at tier %d. Nothing of this fight is saved. Cataclysm.PracticeBoss end stops "
						 "it."),
					*UCataclysmRoster::NameFor(Cataclysm).ToString(), Tier);
		}));

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmShowResistances(
	TEXT("Cataclysm.ShowResistances"),
	TEXT("Each of the eight resistances, the difficulty tier's penalty, and "
		 "what is left after it. Nothing else in the game shows these."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			using namespace CataclysmEquipConsole;

			// WHY THIS EXISTS. Issue #1229 gives a player's resistance a penalty
			// that grows with the difficulty tier, so the number a player is
			// chasing moves. Before this command nothing in the game printed a
			// resistance at all -- no screen shows one and Cataclysm.ShowAttributes
			// lists the eight attributes rather than these -- so the penalty
			// would have been a difficulty lever nobody could read.
			ACataclysmPlayerCharacter* Character = Player(World, Ar);
			const UAbilitySystemComponent* ASC =
				Character ? Character->GetAbilitySystemComponent() : nullptr;
			if (!ASC)
			{
				Ar.Log(TEXT("No player character."));
				return;
			}

			const int32 Tier = ACataclysmGameMode::DifficultyTierIn(Character);
			const float Penalty =
				UCataclysmDamageCalculation::ResistancePenaltyFor(ASC);

			// THE CHARACTER'S OWN CAP, read once and used for every figure below.
			// Issue #1617: this printed the constant 70 while a blow and the
			// character sheet meet ResistanceCapOf (#1833), so "+10 maximum
			// resists" worn read 70 here where a hit meets 80.
			const float Cap = UCataclysmDamageCalculation::ResistanceCapOf(ASC);

			Ar.Logf(TEXT("Difficulty tier %d takes %.0f resistance off every "
						 "type. The cap is %.0f, so %.0f is what it takes to "
						 "sit at it."),
					Tier, Penalty, Cap, Cap + Penalty);

			// THE GENERIC FIGURE APPLIES TO EVERY TYPE BY DEFINITION, so it is
			// shown once rather than folded silently into all eight.
			float Generic = 0.0f;
			if (const UCataclysmAllResistanceAttributeSet* All =
					ASC->GetSet<UCataclysmAllResistanceAttributeSet>())
			{
				Generic = All->GetAllResistance();
			}
			Ar.Logf(TEXT("All resistances %.1f, which every type below "
						 "already includes."), Generic);

			for (const FName& Type : UCataclysmItemModifiers::DamageTypeNames())
			{
				// AS A BLOW READS IT, since 2026-10-12: nought for a resistance a
				// worn row is holding at nought.
				const float Typed =
					UCataclysmDamageCalculation::TypedResistanceOf(ASC, Type);

				// WHAT A HIT WOULD ACTUALLY MEET, worked out the way
				// UCataclysmDamageCalculation::Resolve works it out: the total
				// less the penalty, then bounded. Printing the raw total alone
				// would disagree with what the player takes.
				const float Held = Generic + Typed;
				const float Effective = UCataclysmDamageCalculation::EffectiveResistanceUnderCap(
					Held - Penalty, /*Penetration=*/0.0f, Cap);

				Ar.Logf(TEXT("  %-12s held %6.1f, after the penalty %6.1f, "
							 "and a hit meets %6.1f"),
						*Type.ToString(), Held, Held - Penalty, Effective);
			}
		}));

// ---------------------------------------------------------------------------
// The character sheet, issues #1233 and #50
// ---------------------------------------------------------------------------

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmCityScreen(
	TEXT("Cataclysm.CityScreen"),
	TEXT("Open or close one city's screen: Cataclysm.CityScreen <cityId>. What "
		 "the city is worth, what is standing on it, and what it can build. "
		 "Clicking a city on Cataclysm.EmpireMap opens the same screen. It has "
		 "no key of its own."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			ACataclysmPlayerController* Controller =
				Cast<ACataclysmPlayerController>(
					World ? World->GetFirstPlayerController() : nullptr);
			if (!Controller)
			{
				Ar.Log(TEXT("There is no Cataclysm player controller, so there "
							"is nothing to open a screen on."));
				return;
			}

			const int32 CityId = Args.Num() >= 1 ? FCString::Atoi(*Args[0]) : 0;

			Controller->ToggleCityScreen(CityId);
		}));

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmEmpireTree(
	TEXT("Cataclysm.EmpireTree"),
	TEXT("Open or close the empire upgrade tree screen: the bank, the branches, buying a point, choosing a centre "
		 "capstone's option and respec. The empire map's \"Empire upgrade tree\" button opens the same screen. Issue "
		 "#2741 slice 2."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			ACataclysmPlayerController* Controller =
				Cast<ACataclysmPlayerController>(World ? World->GetFirstPlayerController() : nullptr);
			if (!Controller)
			{
				Ar.Log(TEXT("There is no Cataclysm player controller, so there is nothing to open a screen on."));
				return;
			}

			Controller->ToggleEmpireTree();
		}));

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmCharacterSheet(
	TEXT("Cataclysm.CharacterSheet"),
	TEXT("Open or close the character sheet: every stat the character has, and "
		 "the eight attributes, which points can be spent into from it. C opens "
		 "it too."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			ACataclysmPlayerController* Controller =
				Cast<ACataclysmPlayerController>(
					World ? World->GetFirstPlayerController() : nullptr);
			if (!Controller)
			{
				Ar.Log(TEXT("There is no Cataclysm player controller, so there "
							"is nothing to open a screen on."));
				return;
			}

			Controller->ToggleCharacterSheet();
		}));

// THE SKILL-CHOICE SCREEN, beside its key K. Issue #837 layer 4, ruled Q1: "K plus Cataclysm.ChooseSkills". Not
// named `Cataclysm.SkillAssignment`, which is a test prefix.
static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmChooseSkills(
	TEXT("Cataclysm.ChooseSkills"),
	TEXT("Open or close the skill-choice screen: click a slot, then a skill from your pool to put on it. K opens it "
		 "too."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			ACataclysmPlayerController* Controller =
				Cast<ACataclysmPlayerController>(World ? World->GetFirstPlayerController() : nullptr);
			if (!Controller)
			{
				Ar.Log(TEXT("There is no Cataclysm player controller, so there is nothing to open a screen on."));
				return;
			}

			Controller->ToggleSkillAssignment();
		}));
