// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmWalkingGraveCharacter.h"

#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmDeathBelow.h"
#include "AbilitySystem/CataclysmDeathSign.h"
#include "AbilitySystem/CataclysmGroundLook.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimSequence.h"
#include "Character/CataclysmCreatureAnimInstance.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmUnburiedCharacter.h"
#include "Character/CataclysmVoidBodies.h"
#include "Components/SkeletalMeshComponent.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameplayTagContainer.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "TimerManager.h"

// ITS OWN WEIGHT ON THE FLOOR BEFORE IT; and hands out of the earth, which strike a lane at once from afar.
const TCHAR* ACataclysmWalkingGraveCharacter::FallTags = TEXT("Type.AOE.PointBlank, Type.Strike, Type.Melee");
const TCHAR* ACataclysmWalkingGraveCharacter::GraveTags = TEXT("Type.AOE.PointBlank, Type.Ranged");
// WAR'S PLAIN ROCK, broken into plates, and its floor torn open along a line.
const TCHAR* ACataclysmWalkingGraveCharacter::StruckGround = TEXT("War_Warhammer_Special");
const TCHAR* ACataclysmWalkingGraveCharacter::TornLane = TEXT("War_Greatsword_Movement");
const TCHAR* ACataclysmWalkingGraveCharacter::EarthPath = TEXT("/Game/Effects/Systems/Skills/NS_Death_Earth.NS_Death_Earth");
const TCHAR* ACataclysmWalkingGraveCharacter::BarrowPath = TEXT("/Game/Effects/Systems/Skills/NS_Death_Barrow.NS_Death_Barrow");
const TCHAR* ACataclysmWalkingGraveCharacter::CrumbsPath = TEXT("/Game/Effects/Systems/Skills/NS_Death_Crumbs.NS_Death_Crumbs");
const TCHAR* ACataclysmWalkingGraveCharacter::ShedsPath = TEXT("/Game/Effects/Systems/Skills/NS_Death_Sheds.NS_Death_Sheds");
const TCHAR* ACataclysmWalkingGraveCharacter::SplintersPath = TEXT("/Game/Effects/Systems/Skills/NS_Death_Nailed.NS_Death_Nailed");

ACataclysmWalkingGraveCharacter::ACataclysmWalkingGraveCharacter()
{
	ArchetypeRow = TEXT("Walking_Grave");
	CreatureLabel = TEXT("WalkingGrave");
	Wear(FCataclysmVoidBodies::WalkingGrave(), {TEXT("Falls Forward"), TEXT("Open Grave")});
	BlowEffects = {EarthPath, BarrowPath, CrumbsPath, ShedsPath, SplintersPath};
	BlowGrounds = {StruckGround, TornLane};
	// WHO CLIMBS OUT OF IT TOO, body and movements: on a floor with no other Unburied the first of them would stop the game.
	const FCataclysmVoidBody& Climber = FCataclysmVoidBodies::Unburied();
	WhoComesOutOfIt = {Climber.MeshPath};
	for (const TCHAR* Name : Climber.EveryClip())
	{
		WhoComesOutOfIt.Add(ClipPathIn(Climber.AnimationFolder, Name));
	}
	BlowThings = {FCataclysmDeathSigns::ModelOf(ECataclysmDeathSign::DeadArm),
				  FCataclysmDeathSigns::MaterialOf(ECataclysmDeathSign::DeadArm)};
	BlowThings.Append(ACataclysmGravesCoffin::ModelPaths, ACataclysmGravesCoffin::Models);
	BlowThings.Append(ACataclysmGravesCoffin::FallsPaths, ACataclysmGravesCoffin::Models);
	BlowThings.Append(ACataclysmGravesCoffin::OpensPaths, ACataclysmGravesCoffin::Models);

	MeleeReachCm = DesignedMeleeReachCm;
	AttackIntervalSeconds = DesignedAttackIntervalSeconds;
	ResistancePercent = DesignedResistancePercent;
	CritChancePercent = DesignedCritChancePercent;
	CritMultiplierPercent = DesignedCritMultiplierPercent;
	EvasionPercent = DesignedEvasionPercent;
	NoticeRadiusCm = WalkingGraveNoticeRadiusCm;
	GetCharacterMovement()->MaxWalkSpeed = DesignedWalkSpeedCmPerSecond;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, DesignedTurnRateDegreesPerSecond, 0.0f);
}

void ACataclysmWalkingGraveCharacter::LoadItsOtherClips()
{
	const FCataclysmVoidBody& Body = FCataclysmVoidBodies::WalkingGrave();
	for (const TCHAR* Which : {TEXT("Loses Coffin 0"), TEXT("Loses Coffin 1"), TEXT("Loses Coffin 2")})
	{
		LosesCoffinAnimations.Add(LoadClip(Body.ClipOf(Which)->Clip));
	}
}

TArray<FCataclysmEnemyAbility> ACataclysmWalkingGraveCharacter::EnemyAbilities() const
{
	FCataclysmEnemyAbility Falls;
	Falls.Name = TEXT("Falls Forward");
	Falls.MaxRangeCm = FallsWithinCm;
	Falls.CooldownSeconds = FallCooldownSeconds;
	Falls.WindUpSeconds = FallWindUpSeconds;
	Falls.DamagePercent = FallDamagePercent;
	// ITS BRAIN TURNS IT TO ITS TARGET FIRST, for both. It does not leave its place.
	Falls.Shape = ECataclysmSkillShape::Strike;
	Falls.bTurnsFirst = true;
	Falls.MarkerRadiusCm = FallRadiusCm;
	// IT MARKS THEM ITSELF: the circle lies ahead of it, and a brain marks no lane narrower than two metres.
	Falls.bDrawsNoMarker = true;
	Falls.bIsBasicAttack = true;

	FCataclysmEnemyAbility Grave;
	Grave.Name = TEXT("Open Grave");
	Grave.MaxRangeCm = GraveLaneCm;
	Grave.CooldownSeconds = GraveCooldownSeconds;
	Grave.WindUpSeconds = GraveWindUpSeconds;
	Grave.DamagePercent = GraveDamagePercent;
	Grave.Shape = ECataclysmSkillShape::Strike;
	Grave.bTurnsFirst = true;
	Grave.MarkerRadiusCm = GraveHalfWidthCm;
	Grave.bDrawsNoMarker = true;
	return {Falls, Grave};
}

bool ACataclysmWalkingGraveCharacter::IsChannellingItsOwnAttack() const
{
	const UWorld* World = GetWorld();
	return World && World->GetTimeSeconds() < BusyUntilSeconds;
}

// ---- Its two attacks -------------------------------------------------------------------------------------------------

void ACataclysmWalkingGraveCharacter::FindTheCircle()
{
	const FVector Feet = ACataclysmEnemyController::FloorUnder(this, GetActorLocation());
	const FVector Way = GetActorForwardVector().GetSafeNormal2D();
	FallAt = Feet + Way * ACataclysmDungeonFloor::FloorAlong(GetWorld(), Feet, Way, FallAheadCm);
}

void ACataclysmWalkingGraveCharacter::BeginEnemyAbilityWindUp(int32 Index, AActor* Target)
{
	Super::BeginEnemyAbilityWindUp(Index, Target);
	if (Index == FallAbility)
	{
		FindTheCircle();
		MarkUntilTheStrike(FallAbility, ACataclysmTelegraphMarker::ShowCircle(
			this, FallAt, FallRadiusCm, FallWindUpSeconds + ACataclysmEnemyController::ThinkIntervalSeconds));
	}
	else if (Index == GraveAbility)
	{
		LayALane(Target, GraveLaneCm, LaneFrom, LaneTo);
		MarkUntilTheStrike(GraveAbility, ACataclysmTelegraphMarker::ShowNarrowLine(
			this, LaneFrom, LaneTo, GraveHalfWidthCm, GraveWindUpSeconds + ACataclysmEnemyController::ThinkIntervalSeconds));
	}
}

void ACataclysmWalkingGraveCharacter::UseEnemyAbility(int32 Index, AActor* /*Target*/, const FVector& /*AimedAt*/)
{
	const UWorld* World = GetWorld();
	if (!World || (Index != FallAbility && Index != GraveAbility))
	{
		return;
	}
	const bool bFalls = Index == FallAbility;
	if (OwnMarkersAbility != Index)
	{
		// WITH NO WARNING OF ITS OWN, as an echo of the past makes its one attack.
		bFalls ? FindTheCircle() : LayALane(nullptr, GraveLaneCm, LaneFrom, LaneTo);
	}
	DismissOwnMarkers();
	ThrownUpByItsBlow.Reset();
	bFalls ? ThrowUpWhereItFell() : TearTheLaneOpen();
	BusyUntilSeconds = World->GetTimeSeconds() + (bFalls ? GetsUpSeconds : GraveClosesSeconds);

	const FVector Up(0.0, 0.0, 90.0);
	const TArray<AActor*> Struck = bFalls
		? UCataclysmTargeting::FindEnemiesInSphere(World, this, FallAt + Up, FallRadiusCm)
		: UCataclysmTargeting::FindEnemiesInMarkedLane(World, this, LaneFrom + Up, LaneTo + Up, GraveHalfWidthCm);
	const FGameplayTagContainer HitTags = UCataclysmSkillShapes::TagsFromCell(bFalls ? FallTags : GraveTags);
	LastBlowCaught = Struck.Num();
	for (AActor* One : Struck)
	{
		UCataclysmSkillEffects::ApplyHit(this, One, bFalls ? FallDamagePercent : GraveDamagePercent, HitTags);
	}
}

void ACataclysmWalkingGraveCharacter::ThrowUpWhereItFell()
{
	const float Size = static_cast<float>(GetActorScale3D().X);
	const FVector Feet = ACataclysmEnemyController::FloorUnder(this, GetActorLocation());
	const FVector Ahead = GetActorForwardVector().GetSafeNormal2D();
	const FVector Right(-Ahead.Y, Ahead.X, 0.0);
	const auto At = [&](double AheadCm, double RightCm) { return Feet + (Ahead * AheadCm + Right * RightCm) * Size; };
	const double Yaw = Ahead.Rotation().Yaw;

	// THE HILL COMES DOWN: earth and dust from under all of it, as far as its circle.
	ThrowUp(BarrowPath, At(130.0, 0.0), Yaw, 0.8f * Size);
	// AND OUT AT ITS EDGE, no two places as far or as large as another.
	ThrowUp(EarthPath, At(295.0, -80.0), Yaw, 1.7f * Size);
	ThrowUp(EarthPath, At(250.0, 150.0), Yaw, 1.3f * Size);
	ThrowUp(EarthPath, At(110.0, -230.0), Yaw, 1.4f * Size);
	ThrowUp(EarthPath, At(60.0, 215.0), Yaw, 1.0f * Size);
	ThrowUpStones(StruckGround, At(300.0, 60.0), 130.0f * Size, 9, FloorStaysCrackedSeconds);
	ThrowUpStones(StruckGround, At(200.0, -210.0), 100.0f * Size, 7, FloorStaysCrackedSeconds);
	ThrowUpStones(StruckGround, At(90.0, 240.0), 90.0f * Size, 5, FloorStaysCrackedSeconds);
	CrackTheFloor(StruckGround, At(230.0, 20.0), 215.0f * Size, FloorStaysCrackedSeconds);
	CrackTheFloor(StruckGround, At(80.0, -190.0), 130.0f * Size, FloorStaysCrackedSeconds);
	CrackTheFloor(StruckGround, At(40.0, 200.0), 110.0f * Size, FloorStaysCrackedSeconds);
}

void ACataclysmWalkingGraveCharacter::TearTheLaneOpen()
{
	const FVector Along = (LaneTo - LaneFrom).GetSafeNormal2D(UE_SMALL_NUMBER, GetActorForwardVector());
	const FVector Beside(-Along.Y, Along.X, 0.0);
	const double WholeCm = FVector::Dist2D(LaneFrom, LaneTo);
	// FROM ITS HANDS ON; before a near wall from its middle on.
	const FVector From = LaneFrom + Along * FMath::Min(HandsTearAtCm * GetActorScale3D().X, 0.5 * WholeCm);
	const double LongCm = FVector::Dist2D(From, LaneTo);
	if (LongCm < 50.0)
	{
		return;
	}
	FCataclysmTornLine Torn;
	// SLABS OF AT MOST HALF A METRE lean along it, so that nothing that stays is in the player's way.
	Torn.SlabTimes = 0.5f;
	ThrownUpByItsBlow.Add({TornLane, From, Along.Rotation().Yaw, static_cast<float>(LongCm)});
	ACataclysmGroundLook::OpenALine(*this, TornLane, From, LaneTo, 1.3f * GraveHalfWidthCm, TEXT("War"), FloorStaysCrackedSeconds, Torn);
	// THE DEAD REACH OUT OF IT on both sides, all at once, and are gone in less than a second.
	for (const double Side : {-34.0, 34.0})
	{
		FCataclysmDeathBelow::ArmsPassOn(*this, From + Beside * Side, LaneTo + Beside * Side, 0.0f);
	}
	const double Yaw = Along.Rotation().Yaw;
	const struct { double Share; double BesideCm; float Size; } Bursts[] = {{0.04, 20.0, 1.3f}, {0.27, -40.0, 1.5f}, {0.50, 35.0, 1.1f}, {0.70, -15.0, 1.5f}, {0.94, 25.0, 1.2f}};
	for (const auto& Burst : Bursts)
	{
		const FVector At = From + Along * LongCm * Burst.Share + Beside * Burst.BesideCm;
		ThrowUp(EarthPath, At, Yaw, Burst.Size);
	}
	ThrowUpStones(StruckGround, From + Along * LongCm * 0.3 + Beside * 60.0, 70.0f, 5, FloorStaysCrackedSeconds);
	ThrowUpStones(StruckGround, From + Along * LongCm * 0.75 - Beside * 55.0, 80.0f, 6, FloorStaysCrackedSeconds);
}

void ACataclysmWalkingGraveCharacter::ShedEarth()
{
	if (!Sheds)
	{
		UNiagaraSystem* const Falls = GetMesh()->GetSkeletalMeshAsset() ? FCataclysmReadyAssets::Get<UNiagaraSystem>(ShedsPath) : nullptr;
		if (!Falls)
		{
			return;
		}
		// MADE FOR A BODY OF A MAN'S SIZE.
		Sheds = UNiagaraFunctionLibrary::SpawnSystemAttached(Falls, GetMesh(), TEXT("top"), FVector::ZeroVector, FRotator::ZeroRotator,
															 EAttachLocation::SnapToTarget, /*bAutoDestroy=*/false, /*bAutoActivate=*/false);
		if (!Sheds)
		{
			return;
		}
		Sheds->SetAbsolute(/*bNewAbsoluteLocation=*/false, /*bNewAbsoluteRotation=*/true, /*bNewAbsoluteScale=*/true);
		Sheds->SetWorldScale3D(FVector(2.4 * GetActorScale3D().X));
	}
	const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController());
	const bool bMoves = GetVelocity().Size2D() > MovingThresholdCmPerSecond || IsPlayingAOneShot() || IsChannellingItsOwnAttack()
		|| (Brain && Brain->WindingUpAbility != INDEX_NONE);
	if (Sheds->IsActive() != bMoves)
	{
		bMoves ? Sheds->Activate() : Sheds->Deactivate();
	}
}

void ACataclysmWalkingGraveCharacter::AttackTarget(AActor* Target)
{
	// ONE THAT DIED BEFORE IT HAD ATTACKED leaves an echo with no attack to repeat: it falls.
	if (bIsAnEchoOfThePast && Target)
	{
		UseEnemyAbility(FallAbility, Target, FeetOf(Target));
	}
}

// ---- What it carries -------------------------------------------------------------------------------------------------

void ACataclysmWalkingGraveCharacter::StepItsOwnRules()
{
	if (!UCataclysmSkillEffects::IsDead(this))
	{
		ShedEarth();
	}
	const UAbilitySystemComponent* System = GetAbilitySystemComponent();
	// ONE THAT FIGHTS FOR SOMEBODY ELSE KEEPS THEM: who climbs out would fight against that one. So does an echo of the past.
	if (!System || UCataclysmSkillEffects::IsDead(this) || bIsAnEchoOfThePast || UCataclysmCommand::CommanderOf(this))
	{
		return;
	}
	const float Most = System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute());
	const float Health = System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute());
	if (Most <= 0.0f)
	{
		return;
	}
	// ONE THAT BEGINS BELOW A MARK IS OUT OF A SAVED GAME, and lost that coffin before it was saved.
	const bool bBegins = MarksPassed == INDEX_NONE;
	MarksPassed = FMath::Max(MarksPassed, 0);
	// EACH ONCE, however often it is healed. A blow that passes two marks throws off two.
	for (; MarksPassed < Coffins && Health <= Most * CoffinFallsAtShare[MarksPassed]; ++MarksPassed)
	{
		HideTheCoffin(MarksPassed);
		if (!bBegins)
		{
			DropACoffin(MarksPassed);
		}
	}
}

void ACataclysmWalkingGraveCharacter::HideTheCoffin(int32 Which)
{
	GetMesh()->HideBoneByName(FName(*FString::Printf(TEXT("coffin_%d"), Which)), PBO_None);
}

void ACataclysmWalkingGraveCharacter::DropACoffin(int32 Which)
{
	UWorld* World = GetWorld();
	const double Size = GetActorScale3D().X;
	const FVector Feet = ACataclysmEnemyController::FloorUnder(this, GetActorLocation());
	const FVector Ahead = GetActorForwardVector().GetSafeNormal2D();
	const FCoffinPlace& Its = CoffinPlaces[Which];
	const FVector ToIts = (Ahead * Its.AheadCm + FVector(-Ahead.Y, Ahead.X, 0.0) * Its.RightCm) * Size;
	const FVector Lies = Ahead.RotateAngleAxis(Its.TurnedDegrees, FVector::UpVector);
	FVector Best = Feet + ToIts;
	if (ACataclysmDungeonFloor::FloorAlong(World, Feet, ToIts.GetSafeNormal2D(), ToIts.Size2D()) < ToIts.Size2D() - 1.0)
	{
		// WHERE ITS OWN PLACE HAS NO FLOOR: another side, away from its other coffins; where none has enough, as far as there is.
		const double Side[] = {-90.0, 90.0, 180.0, -135.0, 135.0, 0.0};
		constexpr int32 Sides = UE_ARRAY_COUNT(Side);
		const float WantsCm = static_cast<float>(CoffinBesideCm * Size);
		float BestFree = -1.0f;
		for (int32 Tried = 0; Tried < Sides && BestFree < WantsCm; ++Tried)
		{
			const FVector Way = Ahead.RotateAngleAxis(Side[(Which + Tried) % Sides], FVector::UpVector);
			const float Free = ACataclysmDungeonFloor::FloorAlong(World, Feet, Way, WantsCm);
			if (Free > BestFree)
			{
				BestFree = Free;
				Best = Feet + Way * Free;
			}
		}
	}
	FallenCoffins.Add(ACataclysmGravesCoffin::Fall(World, Which, Best, Lies, Size));
	// IT STAGGERS, but not out of an attack, nor while it walks: its hands would slide.
	if (LosesCoffinAnimations.IsValidIndex(Which) && !IsPlayingAOneShot() && !Held.IsShown() && GetVelocity().Size2D() <= MovingThresholdCmPerSecond)
	{
		PlayOneShot(LosesCoffinAnimations[Which]);
	}
}

// ---- A coffin --------------------------------------------------------------------------------------------------------

const TCHAR* const ACataclysmGravesCoffin::ModelPaths[Models] = {
	TEXT("/Game/Creatures/WalkingGrave/Coffin0/SK_WalkingGrave_Coffin0.SK_WalkingGrave_Coffin0"),
	TEXT("/Game/Creatures/WalkingGrave/Coffin1/SK_WalkingGrave_Coffin1.SK_WalkingGrave_Coffin1"),
	TEXT("/Game/Creatures/WalkingGrave/Coffin2/SK_WalkingGrave_Coffin2.SK_WalkingGrave_Coffin2")};
const TCHAR* const ACataclysmGravesCoffin::FallsPaths[Models] = {
	TEXT("/Game/Creatures/WalkingGrave/Coffin0/Clips/Falls.Falls"), TEXT("/Game/Creatures/WalkingGrave/Coffin1/Clips/Falls.Falls"),
	TEXT("/Game/Creatures/WalkingGrave/Coffin2/Clips/Falls.Falls")};
const TCHAR* const ACataclysmGravesCoffin::OpensPaths[Models] = {
	TEXT("/Game/Creatures/WalkingGrave/Coffin0/Clips/Opens.Opens"), TEXT("/Game/Creatures/WalkingGrave/Coffin1/Clips/Opens.Opens"),
	TEXT("/Game/Creatures/WalkingGrave/Coffin2/Clips/Opens.Opens")};

ACataclysmGravesCoffin::ACataclysmGravesCoffin()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Floor")));
	Model = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Model"));
	Model->SetupAttachment(RootComponent);
	Model->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	// AS EVERY BODY OF OURS: made looking along plus Y.
	Model->SetRelativeRotation(FRotator(0.0, -90.0, 0.0));
}

ACataclysmGravesCoffin* ACataclysmGravesCoffin::Fall(UWorld* World, int32 WhichOne, const FVector& Feet, const FVector& Way, double Size)
{
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACataclysmGravesCoffin* Coffin = World && WhichOne >= 0 && WhichOne < Models
		? World->SpawnActor<ACataclysmGravesCoffin>(ACataclysmGravesCoffin::StaticClass(), FTransform(Way.ToOrientationRotator(), Feet, FVector(Size)), Spawn)
		: nullptr;
	if (Coffin)
	{
		Coffin->Which = WhichOne;
		if (USkeletalMesh* Its = FCataclysmReadyAssets::Get<USkeletalMesh>(ModelPaths[WhichOne]))
		{
			Coffin->Model->SetSkeletalMesh(Its);
			UCataclysmCreatureAnimInstance::UseOn(Coffin->Model);
		}
		Coffin->Play(FallsPaths);
		FTimerHandle Opens;
		World->GetTimerManager().SetTimer(Opens, Coffin, &ACataclysmGravesCoffin::Open, FallsSeconds, /*bLoop=*/false);
	}
	return Coffin;
}

void ACataclysmGravesCoffin::Play(const TCHAR* const Clips[])
{
	// ONCE, and its last picture stays.
	UCataclysmCreatureAnimInstance::PlayLoop(Model, FCataclysmReadyAssets::Get<UAnimSequence>(Clips[Which]), /*bLooping=*/false);
	UCataclysmCreatureAnimInstance::ShowTheFirstMoment(Model);
}

void ACataclysmGravesCoffin::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	FellForSeconds += DeltaSeconds;
	if (!bStruckTheFloor && FellForSeconds >= StrikesTheFloorSeconds)
	{
		bStruckTheFloor = true;
		StrikeTheFloor();
	}
}

void ACataclysmGravesCoffin::StrikeTheFloor()
{
	using FGrave = ACataclysmWalkingGraveCharacter;
	const FVector At = GetActorLocation();
	const FVector Long = GetActorForwardVector();
	const FVector Side = GetActorRightVector();
	const double Yaw = GetActorRotation().Yaw;
	const double Size = GetActorScale3D().X;
	const float Large = static_cast<float>(Size);
	// DUST FROM UNDER IT, most at the end that came down last, and splinters off its sides.
	ACataclysmDressedCreatureCharacter::DrawAnEffect(GetWorld(), FGrave::CrumbsPath, At + (Long * 75.0 + Side * 15.0) * Size, Yaw, 1.7f * Large);
	ACataclysmDressedCreatureCharacter::DrawAnEffect(GetWorld(), FGrave::CrumbsPath, At - (Long * 60.0 + Side * 25.0) * Size, Yaw, 1.3f * Large);
	const FVector High(0.0, 0.0, 30.0 * Size);
	ACataclysmDressedCreatureCharacter::DrawAnEffect(GetWorld(), FGrave::SplintersPath, At + (Side * 36.0 + Long * 40.0) * Size + High, Yaw + 90.0, Large);
	ACataclysmDressedCreatureCharacter::DrawAnEffect(GetWorld(), FGrave::SplintersPath, At - (Side * 36.0 - Long * 10.0) * Size + High, Yaw - 90.0, 0.8f * Large);
	ACataclysmGroundLook::ThrowUpChips(*this, FGrave::StruckGround, At, 100.0f * Large, 5, 3.0f, TEXT("War"));
}

void ACataclysmGravesCoffin::Open()
{
	bOpen = true;
	SetLifeSpan(LiesSeconds);
	Play(OpensPaths);
	ACataclysmDungeonGameMode* Mode = ACataclysmDungeonGameMode::InWorld(GetWorld());
	for (int32 Who = 0; Mode && Who < Holds; ++Who)
	{
		ACataclysmUnburiedCharacter* One = Cast<ACataclysmUnburiedCharacter>(
			Mode->RaiseACommon(ECataclysmDungeonCreature::Unburied, GetActorLocation()));
		if (!One)
		{
			continue;
		}
		const FVector Way = GetActorRightVector() * (Who == 0 ? 1.0 : -1.0);
		const FVector Place = GetActorLocation() + Way * ACataclysmDungeonFloor::FloorAlong(GetWorld(), GetActorLocation(), Way, ApartCm * GetActorScale3D().X);
		// BESIDE ITS COFFIN: a floor places a creature in the middle of a cell, which is up to 2.8 m from it.
		const double Stands = One->GetActorLocation().Z;
		// AND LOOKING AWAY FROM IT, over the side it comes out of.
		One->SetActorLocationAndRotation(FVector(Place.X, Place.Y, Stands), Way.ToOrientationRotator(), /*bSweep=*/false, nullptr, ETeleportType::TeleportPhysics);
		One->ClimbOut(Stands, ClimbSeconds, GetActorLocation());
		Released.Add(One);
	}
}
