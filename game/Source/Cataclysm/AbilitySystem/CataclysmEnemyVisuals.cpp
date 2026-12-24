// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmEnemyVisuals.h"

#include "AbilitySystem/CataclysmCastEffect.h"
#include "AbilitySystem/CataclysmEffectPlacement.h"
#include "AbilitySystem/CataclysmElementVisuals.h"
#include "AbilitySystem/CataclysmEnemyVisualRows.h"
#include "AbilitySystem/CataclysmFear.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmEnemyController.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "TimerManager.h"

namespace CataclysmEnemyVisualsFile
{
	using EMoment = ECataclysmEnemyMoment;
	using ESize = ECataclysmEnemyVisualSize;

	TAutoConsoleVariable<int32> CVarEnemyEffects(
		TEXT("Cataclysm.EnemyEffects"), 1,
		TEXT("1: a creature's attack with effects of its own draws them. 0: it looks as every attack did before, to compare the two."));

	/** `User.Floor` of every effect: how far below it the floor lies, in centimetres. */
	const FName HeightAboveTheFloor = TEXT("Floor");

	FCataclysmEnemyVisuals::FScopedTestAnswer* TestAnswer = nullptr;
	bool bTestAnswerLoads = false;

	/** The attack landing now. See `FScopedAttack`. */
	TWeakObjectPtr<const AActor> Attacker;
	FName AttackLanding;

	using FKey = TPair<FName, FName>;
	using FRows = TArray<const FCataclysmEnemyVisual*>;

	FRows RowsOf(FName Owner, FName Attack)
	{
		const auto Sorted = []
		{
			TMap<FKey, FRows> By;
			for (const FCataclysmEnemyVisual& Row : FCataclysmEnemyVisuals::Table())
			{
				By.FindOrAdd({FName(Row.Owner), FName(Row.Name)}).Add(&Row);
			}
			return By;
		};
		if (TestAnswer)
		{
			return Sorted().FindRef({Owner, Attack});
		}
		static const TMap<FKey, FRows> All = Sorted();
		return All.FindRef({Owner, Attack});
	}

	/** The effects of each path seen now. */
	TMap<FName, TArray<TWeakObjectPtr<UNiagaraComponent>>>& Seen()
	{
		static TMap<FName, TArray<TWeakObjectPtr<UNiagaraComponent>>> Now;
		return Now;
	}

	bool IsSeenIn(const TWeakObjectPtr<UNiagaraComponent>& One, const UWorld* World)
	{
		return One.IsValid() && One->IsActive() && One->GetWorld() == World;
	}

	/** Makes room for one more of a row's effect at a place. False when those seen are all nearer to the player. */
	bool MakeRoomFor(const FCataclysmEnemyVisual& Row, const TCHAR* Path, const UWorld& World, const FVector& At)
	{
		TArray<TWeakObjectPtr<UNiagaraComponent>>& Now = Seen().FindOrAdd(FName(Path));
		Now.RemoveAllSwap([&World](const TWeakObjectPtr<UNiagaraComponent>& One) { return !IsSeenIn(One, &World); });
		if (Now.Num() < Row.MostAtOnce)
		{
			return true;
		}
		// A SHOT IN THE AIR IS ITS OWN WARNING, so none is taken away.
		const APawn* const Player = UGameplayStatics::GetPlayerPawn(&World, 0);
		if (Row.Moment == EMoment::Flight || !Player)
		{
			return false;
		}
		const FVector From = Player->GetActorLocation();
		TArray<double> Distances;
		for (const TWeakObjectPtr<UNiagaraComponent>& One : Now)
		{
			Distances.Add(FVector::Dist(One->GetComponentLocation(), From));
		}
		const int32 Ends = FCataclysmEnemyVisuals::WhichEnds(Distances, FVector::Dist(At, From), Row.MostAtOnce);
		if (Ends >= 0)
		{
			// AT ONCE AND NOT FADING, or two would be drawn where one may be.
			UNiagaraComponent* const Farthest = Now[Ends].Get();
			Now.RemoveAtSwap(Ends);
			Farthest->DeactivateImmediate();
		}
		return Ends != FCataclysmEnemyVisuals::NotThisOne;
	}

	/** Lets one that its owner ends fade and go back to the engine's store. */
	void LetFade(TArray<TWeakObjectPtr<UNiagaraComponent>>& Effects)
	{
		for (const TWeakObjectPtr<UNiagaraComponent>& One : Effects)
		{
			// ONLY WHILE IT IS STILL OURS. One that a world going down has already taken back is not given back twice.
			if (One.IsValid() && One->PoolingMethod == ENCPoolMethod::ManualRelease)
			{
				One->ReleaseToPool();
			}
			else if (One.IsValid() && One->PoolingMethod == ENCPoolMethod::None)
			{
				One->Deactivate();
			}
		}
		Effects.Reset();
	}

	float ScaleFor(const FCataclysmEnemyVisual& Row, float RadiusCm, const AActor* Body)
	{
		const float Cm = Row.Size == ESize::Radius ? RadiusCm
			: Row.Size == ESize::Body && Body	   ? Body->GetSimpleCollisionHalfHeight() * 2.0f
												   : 0.0f;
		return Cm > 0.0f && Row.MadeSizeCm > 0.0f ? Cm / Row.MadeSizeCm : 1.0f;
	}

	/** Where one is drawn. */
	struct FSpot
	{
		/** Null for one that stays where it is. */
		USceneComponent* On = nullptr;
		FName Bone;
		FVector Offset = FVector::ZeroVector;
		FVector At = FVector::ZeroVector;
		float Yaw = 0.0f;
		float Scale = 1.0f;
	};

	/** Draws a row's effect. `bEnded` for one whose owner ends it, and the owner then gives it to `LetFade`. */
	UNiagaraComponent* Draw(const FCataclysmEnemyVisual& Row, const ACataclysmCharacterBase& Creature, const FSpot& Spot, bool bEnded)
	{
		const bool bForThePlayer = Row.PathForThePlayersSide && UCataclysmTeams::TeamOf(&Creature) == UCataclysmTeams::IdFor(ECataclysmTeam::Players);
		const TCHAR* const Path = bForThePlayer ? Row.PathForThePlayersSide : Row.Path;
		if (TestAnswer)
		{
			TestAnswer->Asked.Add({FName(Row.Owner), FName(Row.Name), Row.Moment, Path, Spot.At, Spot.Scale});
			return nullptr;
		}
		UWorld* const World = Creature.GetWorld();
		UNiagaraSystem* const System = FCataclysmReadyAssets::Get<UNiagaraSystem>(Path);
		if (!World || !System || !MakeRoomFor(Row, Path, *World, Spot.At))
		{
			return nullptr;
		}
		const FRotator Facing(0.0f, Spot.Yaw, 0.0f);
		const FVector Size(Spot.Scale);
		const ENCPoolMethod Store = bEnded ? ENCPoolMethod::ManualRelease : ENCPoolMethod::AutoRelease;
		// NEVER REFUSED FOR BEING OFF THE SCREEN: a shot that comes from there is seen as it arrives. See `UCataclysmProjectileEffect::MayBeCulled`.
		UNiagaraComponent* const Made = Spot.On
			? UNiagaraFunctionLibrary::SpawnSystemAttached(System, Spot.On, Spot.Bone, Spot.Offset, FRotator::ZeroRotator, Size,
														   EAttachLocation::KeepRelativeOffset, /*bAutoDestroy=*/true, Store,
														   /*bAutoActivate=*/false, /*bPreCullCheck=*/false)
			: UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, System, Spot.At, Facing, Size, /*bAutoDestroy=*/true,
															 /*bAutoActivate=*/false, Store, /*bPreCullCheck=*/false);
		if (!Made)
		{
			return nullptr;
		}
		if (Spot.On && !Spot.Bone.IsNone())
		{
			// UPRIGHT AND IN ITS OWN SIZE, however that bone is turned and that body is scaled.
			Made->SetUsingAbsoluteRotation(true);
			Made->SetUsingAbsoluteScale(true);
			Made->SetWorldRotation(Facing);
			Made->SetWorldScale3D(Size);
		}
		Made->SetAllowScalability(false);
		// COLOURED BEFORE IT STARTS, because its first particles take their colours as they are made.
		FLinearColor Primary;
		FLinearColor Secondary;
		if (UCataclysmElementVisuals::ColoursFor(UCataclysmSkillEffects::DamageTypeOf(&Creature), Primary, Secondary))
		{
			Made->SetVariableLinearColor(CataclysmEffectParameterNames::ElementColour, Primary);
			Made->SetVariableLinearColor(CataclysmEffectParameterNames::ElementColourDark, Secondary);
		}
		if (float FloorZ = 0.0f; CataclysmEffectPlacement::FloorSurfaceUnder(World, Spot.At, FloorZ))
		{
			Made->SetVariableFloat(HeightAboveTheFloor, static_cast<float>(Spot.At.Z) - FloorZ);
		}
		Made->SetTranslucentSortPriority(FCataclysmEnemyVisuals::DrawnBeforeWarnings);
		Made->Activate(/*bReset=*/true);
		Seen().FindOrAdd(FName(Path)).AddUnique(Made);
		return Made;
	}

	FSpot OnTheBody(const FCataclysmEnemyVisual& Row, const ACataclysmCharacterBase& Creature)
	{
		const FCataclysmBodyPoint Point = FCataclysmBodyPlaces::On(Creature, Row.Place);
		return {Point.On, Point.Bone, Point.Offset, Point.Location(), static_cast<float>(Creature.GetActorRotation().Yaw),
				ScaleFor(Row, 0.0f, &Creature)};
	}

	/** A place on a body, or short of the wall it reaches through: a shot is never seen on the far side of one it has not passed. */
	FVector InFrontOfAnyWall(const ACataclysmCharacterBase& Creature, const FVector& Place)
	{
		const FVector From = Creature.GetActorLocation();
		FHitResult Wall;
		const UWorld* const World = Creature.GetWorld();
		return World && World->LineTraceSingleByObjectType(Wall, From, Place, FCollisionObjectQueryParams(ECC_WorldStatic),
														   FCollisionQueryParams(SCENE_QUERY_STAT(CataclysmShotFromTheHand), false, &Creature))
			? From + (Wall.ImpactPoint - From) * 0.8
			: Place;
	}

	/** Whether this creature is still winding up the attack a look was begun for. */
	bool StillWindsUp(const ACataclysmEnemyCharacter& Creature, int32 Ability)
	{
		FVector FleeSource;
		if (UCataclysmSkillEffects::IsDead(&Creature) || UCataclysmSkillEffects::CannotAct(&Creature)
			|| UCataclysmFear::FleeSourceOf(&Creature, FleeSource))
		{
			return false;
		}
		if (Ability == INDEX_NONE)
		{
			return Creature.HasPendingBasicAttack();
		}
		const ACataclysmEnemyController* const Brain = Cast<ACataclysmEnemyController>(Creature.GetController());
		return Brain && Brain->WindingUpAbility == Ability;
	}
}

const TCHAR* const FCataclysmEnemyVisuals::Swing = TEXT("Swing");

TConstArrayView<FCataclysmEnemyVisual> FCataclysmEnemyVisuals::Table()
{
	using namespace CataclysmEnemyVisualsFile;
	if (TestAnswer && !TestAnswer->InPlaceOfTheTable.IsEmpty())
	{
		return TestAnswer->InPlaceOfTheTable;
	}
	static const TArray<FCataclysmEnemyVisual> All = []
	{
		TArray<FCataclysmEnemyVisual> Joined;
		for (const TConstArrayView<FCataclysmEnemyVisual>& Cataclysm : {CataclysmEnemyVisualRows::Demonic()})
		{
			Joined.Append(Cataclysm.GetData(), Cataclysm.Num());
		}
		return Joined;
	}();
	return All;
}

bool FCataclysmEnemyVisuals::HasOwn(FName Owner, FName Attack)
{
	using namespace CataclysmEnemyVisualsFile;
	if (Owner.IsNone() || Attack.IsNone() || CVarEnemyEffects.GetValueOnGameThread() == 0)
	{
		return false;
	}
	const FRows Rows = RowsOf(Owner, Attack);
	bool bAll = !Rows.IsEmpty();
	for (const FCataclysmEnemyVisual* Row : Rows)
	{
		// EACH IS ASKED FOR, so that what is not here yet comes for the next attack.
		bAll &= TestAnswer ? bTestAnswerLoads : FCataclysmReadyAssets::Get<UNiagaraSystem>(Row->Path) != nullptr;
		if (Row->PathForThePlayersSide && !TestAnswer)
		{
			bAll &= FCataclysmReadyAssets::Get<UNiagaraSystem>(Row->PathForThePlayersSide) != nullptr;
		}
	}
	return bAll;
}

bool FCataclysmEnemyVisuals::HasOwn(FName Owner, FName Attack, ECataclysmEnemyMoment Moment)
{
	return HasOwn(Owner, Attack)
		&& CataclysmEnemyVisualsFile::RowsOf(Owner, Attack).ContainsByPredicate([Moment](const FCataclysmEnemyVisual* Row) {
			   return Row->Moment == Moment;
		   });
}

TArray<FString> FCataclysmEnemyVisuals::FilesOf(FName Owner)
{
	TArray<FString> Files;
	for (const FCataclysmEnemyVisual& Row : Table())
	{
		if (Owner == FName(Row.Owner))
		{
			Files.AddUnique(Row.Path);
			if (Row.PathForThePlayersSide)
			{
				Files.AddUnique(Row.PathForThePlayersSide);
			}
		}
	}
	return Files;
}

void FCataclysmEnemyVisuals::LoadAhead(FName Owner)
{
	if (const TArray<FString> Files = FilesOf(Owner); !Files.IsEmpty())
	{
		FCataclysmReadyAssets::LoadAhead(Files, /*bWait=*/false);
	}
}

FName FCataclysmEnemyVisuals::OwnerOf(const AActor* Attacker)
{
	const ACataclysmEnemyCharacter* const Creature = Cast<ACataclysmEnemyCharacter>(Attacker);
	return Creature ? Creature->ArchetypeRow : NAME_None;
}

FName FCataclysmEnemyVisuals::AttackNamed(const ACataclysmCharacterBase& Creature, int32 Ability)
{
	const TArray<FCataclysmEnemyAbility> Abilities = Creature.EnemyAbilities();
	return Abilities.IsValidIndex(Ability) ? Abilities[Ability].Name : NAME_None;
}

int32 FCataclysmEnemyVisuals::WhichEnds(TConstArrayView<double> DistancesNow, double Distance, int32 MostAtOnce)
{
	if (DistancesNow.Num() < MostAtOnce)
	{
		return INDEX_NONE;
	}
	int32 Farthest = INDEX_NONE;
	for (int32 Index = 0; Index < DistancesNow.Num(); ++Index)
	{
		if (Farthest == INDEX_NONE || DistancesNow[Index] > DistancesNow[Farthest])
		{
			Farthest = Index;
		}
	}
	return Farthest != INDEX_NONE && Distance < DistancesNow[Farthest] ? Farthest : NotThisOne;
}

void FCataclysmEnemyVisuals::EndAllIn(const UWorld* World)
{
	using namespace CataclysmEnemyVisualsFile;
	for (TPair<FName, TArray<TWeakObjectPtr<UNiagaraComponent>>>& Of : Seen())
	{
		for (const TWeakObjectPtr<UNiagaraComponent>& One : Of.Value)
		{
			if (IsSeenIn(One, World))
			{
				One->DeactivateImmediate();
			}
		}
		Of.Value.RemoveAllSwap([World](const TWeakObjectPtr<UNiagaraComponent>& One) { return !IsSeenIn(One, World); });
	}
}

void FCataclysmEnemyVisuals::PlayOnTheBody(const ACataclysmCharacterBase& Creature, FName Attack, ECataclysmEnemyMoment Moment)
{
	using namespace CataclysmEnemyVisualsFile;
	const FName Owner = OwnerOf(&Creature);
	if (!HasOwn(Owner, Attack))
	{
		return;
	}
	for (const FCataclysmEnemyVisual* Row : RowsOf(Owner, Attack))
	{
		if (Row->Moment == Moment)
		{
			Draw(*Row, Creature, OnTheBody(*Row, Creature), /*bEnded=*/false);
		}
	}
}

void FCataclysmEnemyVisuals::PlayDeath(const ACataclysmCharacterBase& Creature, const FString& Movement)
{
	const FName Owner = OwnerOf(&Creature);
	for (const FCataclysmEnemyVisual& Row : Table())
	{
		// BY ITS END, because a movement's file is named after its body first: `Imp_Run`.
		if (Row.Moment == ECataclysmEnemyMoment::Dies && Owner == FName(Row.Owner) && Movement.EndsWith(Row.Name))
		{
			PlayOnTheBody(Creature, FName(Row.Name), ECataclysmEnemyMoment::Dies);
			return;
		}
	}
}

void FCataclysmEnemyVisuals::PlayStrike(const ACataclysmCharacterBase& Creature, FName Attack, const FVector& At, float RadiusCm,
										const AActor* Struck)
{
	using namespace CataclysmEnemyVisualsFile;
	UWorld* const World = Creature.GetWorld();
	const FName Owner = OwnerOf(&Creature);
	if (!World || !HasOwn(Owner, Attack))
	{
		return;
	}
	for (const FCataclysmEnemyVisual* Row : RowsOf(Owner, Attack))
	{
		if (Row->Moment != EMoment::Strike && Row->Moment != EMoment::Stays)
		{
			continue;
		}
		FSpot Spot;
		Spot.At = Row->Moment == EMoment::Stays ? CataclysmEffectPlacement::OnTheFloor(World, At) : At;
		Spot.Yaw = static_cast<float>((At - Creature.GetActorLocation()).Rotation().Yaw);
		Spot.Scale = ScaleFor(*Row, RadiusCm, Struck);
		UNiagaraComponent* const Made = Draw(*Row, Creature, Spot, /*bEnded=*/Row->Moment == EMoment::Stays);
		if (Made && Row->Moment == EMoment::Stays)
		{
			FTimerHandle Ends;
			World->GetTimerManager().SetTimer(
				Ends, FTimerDelegate::CreateWeakLambda(Made, [Effect = TWeakObjectPtr<UNiagaraComponent>(Made)]()
				{
					TArray<TWeakObjectPtr<UNiagaraComponent>> One = {Effect};
					LetFade(One);
				}),
				FMath::Max(Row->StaysSeconds, 0.05f), /*bLoop=*/false);
		}
	}
}

bool FCataclysmEnemyVisuals::DrawsTheBlowLanding(const AActor* Of)
{
	using namespace CataclysmEnemyVisualsFile;
	return Of && Attacker.Get() == Of && HasOwn(OwnerOf(Of), AttackLanding, EMoment::Strike);
}

bool FCataclysmEnemyVisuals::BeginShot(ACataclysmProjectile& Shot)
{
	using namespace CataclysmEnemyVisualsFile;
	const ACataclysmCharacterBase* const Creature = Cast<ACataclysmCharacterBase>(Shot.GetOwner());
	if (!Creature || Attacker.Get() != Creature || !HasOwn(OwnerOf(Creature), AttackLanding, EMoment::Flight))
	{
		return false;
	}
	UCataclysmEnemyShotLook* const Look = NewObject<UCataclysmEnemyShotLook>(&Shot);
	Look->SetupAttachment(Shot.GetRootComponent());
	Look->RegisterComponent();
	return Look->Begin(Shot, *Creature, AttackLanding);
}

void FCataclysmEnemyVisuals::FScopedAttack::Set(const AActor* Of, FName Attack)
{
	using namespace CataclysmEnemyVisualsFile;
	AttackerBefore = Attacker;
	AttackBefore = AttackLanding;
	Attacker = Of;
	AttackLanding = Attack;
}

FCataclysmEnemyVisuals::FScopedAttack::FScopedAttack(const AActor* Of, FName Attack)
{
	Set(Of, Attack);
}

FCataclysmEnemyVisuals::FScopedAttack::FScopedAttack(AActor* Of, int32 Ability)
{
	const ACataclysmCharacterBase* const Body = Cast<ACataclysmCharacterBase>(Of);
	const FName Attack = Body ? AttackNamed(*Body, Ability) : NAME_None;
	Set(Of, Attack);
	if (ACataclysmEnemyCharacter* const Creature = Cast<ACataclysmEnemyCharacter>(Of))
	{
		Creature->WindUpLook.End();
	}
	if (Body)
	{
		PlayOnTheBody(*Body, Attack, ECataclysmEnemyMoment::LetGo);
	}
}

FCataclysmEnemyVisuals::FScopedAttack::FScopedAttack(const ACataclysmProjectile& Shot)
{
	const UCataclysmEnemyShotLook* const Look = Shot.FindComponentByClass<UCataclysmEnemyShotLook>();
	Set(Shot.GetOwner(), Look ? Look->Attack : NAME_None);
}

FCataclysmEnemyVisuals::FScopedAttack::~FScopedAttack()
{
	CataclysmEnemyVisualsFile::Attacker = AttackerBefore;
	CataclysmEnemyVisualsFile::AttackLanding = AttackBefore;
}

FCataclysmEnemyVisuals::FScopedTestAnswer::FScopedTestAnswer(bool bEveryEffectLoads)
{
	CataclysmEnemyVisualsFile::TestAnswer = this;
	CataclysmEnemyVisualsFile::bTestAnswerLoads = bEveryEffectLoads;
}

FCataclysmEnemyVisuals::FScopedTestAnswer::~FScopedTestAnswer()
{
	CataclysmEnemyVisualsFile::TestAnswer = nullptr;
}

void FCataclysmWindUpLook::Begin(ACataclysmEnemyCharacter& Creature, FName Attack, int32 Of)
{
	using namespace CataclysmEnemyVisualsFile;
	End();
	if (!FCataclysmEnemyVisuals::HasOwn(Creature.ArchetypeRow, Attack, EMoment::WindUp))
	{
		return;
	}
	bSeen = true;
	Ability = Of;
	for (const FCataclysmEnemyVisual* Row : RowsOf(Creature.ArchetypeRow, Attack))
	{
		if (Row->Moment != EMoment::WindUp)
		{
			continue;
		}
		if (UNiagaraComponent* const Made = Draw(*Row, Creature, OnTheBody(*Row, Creature), /*bEnded=*/true))
		{
			Effects.Add(Made);
		}
	}
}

void FCataclysmWindUpLook::EndIfBrokenOff(const ACataclysmEnemyCharacter& Creature)
{
	if (bSeen && !CataclysmEnemyVisualsFile::StillWindsUp(Creature, Ability))
	{
		End();
	}
}

void FCataclysmWindUpLook::End()
{
	using namespace CataclysmEnemyVisualsFile;
	if (bSeen && TestAnswer)
	{
		++TestAnswer->WindUpsEnded;
	}
	bSeen = false;
	LetFade(Effects);
}

UCataclysmEnemyShotLook::UCataclysmEnemyShotLook()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
}

FVector UCataclysmEnemyShotLook::LeftOf(const FVector& FromTheHand, float FlownCm)
{
	const float Waits = FMath::Max(static_cast<float>(FromTheHand.X), 0.0f);
	const float Joined = FMath::SmoothStep(0.0f, 1.0f, FMath::Clamp((FlownCm - Waits) / JoinsWithinCm, 0.0f, 1.0f));
	FVector Left = FromTheHand * (1.0f - Joined);
	Left.X = Waits > 0.0f ? FMath::Max(Waits - FlownCm, 0.0f) : Left.X;
	return Left;
}

bool UCataclysmEnemyShotLook::Begin(ACataclysmProjectile& Shot, const ACataclysmCharacterBase& Creature, FName Of)
{
	using namespace CataclysmEnemyVisualsFile;
	Attack = Of;
	Shot.OnFinished.AddUObject(this, &UCataclysmEnemyShotLook::Stopped);
	bool bSeen = false;
	for (const FCataclysmEnemyVisual* Row : RowsOf(FCataclysmEnemyVisuals::OwnerOf(&Creature), Attack))
	{
		if (Row->Moment != EMoment::Flight)
		{
			continue;
		}
		FromTheHand = Shot.GetActorTransform().InverseTransformPosition(
			InFrontOfAnyWall(Creature, FCataclysmBodyPlaces::On(Creature, Row->Place).Location()));
		SetRelativeLocation(FromTheHand);
		FSpot Spot;
		Spot.On = this;
		Spot.At = GetComponentLocation();
		Spot.Scale = ScaleFor(*Row, Shot.RadiusCm, nullptr);
		UNiagaraComponent* const Made = Draw(*Row, Creature, Spot, /*bEnded=*/true);
		if (Made)
		{
			Effects.Add(Made);
		}
		bSeen |= Made || TestAnswer;
	}
	return bSeen;
}

void UCataclysmEnemyShotLook::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	const ACataclysmProjectile* const Shot = Cast<ACataclysmProjectile>(GetOwner());
	if (!Shot)
	{
		return;
	}
	const FVector Left = LeftOf(FromTheHand, static_cast<float>(FVector::Dist2D(Shot->StartedAt, Shot->GetActorLocation())));
	SetRelativeLocation(Left);
	if (Shot->FlightSeconds > 0.0f)
	{
		// ONE THAT CLIMBS AND FALLS has its shadow under it, so its effects are told how high it is.
		const FVector Here = GetComponentLocation();
		if (float FloorZ = 0.0f; CataclysmEffectPlacement::FloorSurfaceUnder(GetWorld(), Here, FloorZ))
		{
			for (const TWeakObjectPtr<UNiagaraComponent>& One : Effects)
			{
				if (One.IsValid())
				{
					One->SetVariableFloat(CataclysmEnemyVisualsFile::HeightAboveTheFloor, static_cast<float>(Here.Z) - FloorZ);
				}
			}
		}
	}
	else if (Left.IsNearlyZero())
	{
		SetComponentTickEnabled(false);
	}
}

void UCataclysmEnemyShotLook::Stopped(ACataclysmProjectile* Shot)
{
	CataclysmEnemyVisualsFile::LetFade(Effects);
	const ACataclysmCharacterBase* const Creature = Shot ? Cast<ACataclysmCharacterBase>(Shot->GetOwner()) : nullptr;
	// NOTHING BURSTS WHERE A SHOT WAS TAKEN OUT OF THE AIR OR SENT BACK.
	if (Creature && !Shot->bConsumedByAVoidAura && !Shot->bCaughtByCoils && !Shot->SentBackBy.IsValid())
	{
		FCataclysmEnemyVisuals::PlayStrike(*Creature, Attack, Shot->GetActorLocation(), Shot->RadiusCm, nullptr);
	}
}

void UCataclysmEnemyShotLook::EndPlay(const EEndPlayReason::Type Reason)
{
	CataclysmEnemyVisualsFile::LetFade(Effects);
	Super::EndPlay(Reason);
}
