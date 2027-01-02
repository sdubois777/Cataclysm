// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmSiegeShot.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "Cataclysm.h"
#include "Character/CataclysmCharacterBase.h"
#include "Character/CataclysmSiegeWeaponCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Dungeon/CataclysmDungeonModifierEffects.h"
#include "Dungeon/CataclysmFloorHazardSource.h"
#include "Dungeon/CataclysmSiegeEffects.h"
#include "Engine/World.h"
#include "NiagaraComponent.h"

ACataclysmSiegeShot::ACataclysmSiegeShot()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

float ACataclysmSiegeShot::SecondsToTheLastLanding(ECataclysmSiegeWeapon Weapon)
{
	const FCataclysmSiegeShotRow& Row = FCataclysmSiege::Shot(Weapon);
	return Row.WarningSeconds + FCataclysmSiege::SecondsBetweenStones * (Row.Pieces - 1);
}

float ACataclysmSiegeShot::LeavesAt(ECataclysmSiegeWeapon Weapon)
{
	const FCataclysmSiegeShotRow& Row = FCataclysmSiege::Shot(Weapon);
	return Row.WarningSeconds - Row.FlightSeconds;
}

float ACataclysmSiegeShot::LandsAt(int32 Piece) const
{
	return FCataclysmSiege::Shot(Weapon).WarningSeconds + FCataclysmSiege::SecondsBetweenStones * Piece;
}

ACataclysmSiegeShot* ACataclysmSiegeShot::Begin(ACataclysmSiegeWeaponCharacter& Weapon, const FVector& At, float EliteHit, FName DamageType)
{
	UWorld* const World = Weapon.GetWorld();
	if (!World)
	{
		return nullptr;
	}
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FVector OnTheFloor(At.X, At.Y, Weapon.FootOnTheFloor().Z);
	ACataclysmSiegeShot* const Made = World->SpawnActor<ACataclysmSiegeShot>(StaticClass(), OnTheFloor, FRotator::ZeroRotator, Spawn);
	if (!Made)
	{
		return nullptr;
	}
	Made->From = &Weapon;
	Made->Weapon = Weapon.Kind();
	Made->Hit = EliteHit;
	Made->Type = DamageType;
	Made->Places = FCataclysmSiege::Circles(Made->Weapon, Weapon.FootOnTheFloor(), OnTheFloor);
	for (int32 Piece = 0; Piece < Made->Places.Num(); ++Piece)
	{
		// ONE WARNING TO HEAR FOR ALL THREE STONES.
		Made->Marks.Add(ACataclysmTelegraphMarker::ShowCircle(Made, Made->Places[Piece], FCataclysmSiege::Shot(Made->Weapon).RadiusCm, Made->LandsAt(Piece), Piece == 0));
	}
	Weapon.FireIn(LeavesAt(Made->Weapon));
	return Made;
}

void ACataclysmSiegeShot::TakeAway()
{
	for (const TWeakObjectPtr<ACataclysmTelegraphMarker>& Mark : Marks)
	{
		if (ACataclysmTelegraphMarker* const Still = Mark.Get())
		{
			Still->Dismiss();
		}
	}
	Marks.Reset();
	// THE FLAMES ARE THE WORLD'S and not this actor's: on the next floor they would go on burning. What they are at the end of their time
	// `Advance` has let go of already.
	if (IsValid(Flames))
	{
		Flames->DestroyComponent();
	}
	Flames = nullptr;
	Destroy();
}

void ACataclysmSiegeShot::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Advance(DeltaSeconds);
}

void ACataclysmSiegeShot::Advance(float Seconds)
{
	const float Before = Now;
	Now += Seconds;
	while (Launched < Places.Num() && Now >= LeavesAt(Weapon))
	{
		const ACataclysmSiegeWeaponCharacter* const Firing = From.Get();
		if (!Firing || UCataclysmSkillEffects::IsDead(Firing))
		{
			// NOBODY LEFT TO FIRE IT. What is in the air already still comes.
			for (int32 Piece = Launched; Piece < Marks.Num(); ++Piece)
			{
				if (ACataclysmTelegraphMarker* const Mark = Marks[Piece].Get())
				{
					Mark->Dismiss();
				}
			}
			Places.SetNum(Launched);
			Marks.SetNum(Launched);
			break;
		}
		Launch(Launched++);
	}
	Fly();
	while (Landed < Launched && Now >= LandsAt(Landed))
	{
		Land(Landed++);
	}
	if (BurnLeft > 0.0f)
	{
		// NOT FOR THE TIME BEFORE IT CAME DOWN.
		Burn(FMath::Min(Seconds, Now - FMath::Max(Before, LandsAt(0))));
	}
	if (Flames && BurnLeft <= 0.4f)
	{
		// THE LAST FLAMES DIE as the ground stops hurting, and not after.
		Flames->Deactivate();
		Flames = nullptr;
	}
	if (IsUnderWay() || BurnLeft > 0.0f)
	{
		return;
	}
	// WHAT IT SHOWS DIES AWAY, and a stone that has sat down sinks into the mud at the end.
	Over += Seconds;
	for (UStaticMeshComponent* const Lies : Models)
	{
		if (Lies && Over > LiesSeconds - 0.6f)
		{
			Lies->AddWorldOffset(FVector(0.0, 0.0, -90.0 * Seconds));
		}
	}
	if (Over >= LiesSeconds)
	{
		TakeAway();
	}
}

void ACataclysmSiegeShot::Launch(int32 Piece)
{
	const ACataclysmSiegeWeaponCharacter* const Firing = From.Get();
	if (!Firing)
	{
		return;
	}
	const FVector Foot = Firing->FootOnTheFloor();
	const bool bCatapult = Weapon == ECataclysmSiegeWeapon::Catapult;
	if (Piece == 0)
	{
		// THE CATAPULT'S SHOW IS AT ITS BEAM, which the arm strikes, and not where the stones leave it.
		const double Yaw = Firing->GetActorRotation().Yaw;
		const FVector At = bCatapult ? Foot + Firing->GetActorRotation().RotateVector(FVector(74.0, 0.0, 258.0)) : Firing->Mouth();
		FCataclysmSiegeEffects::Play(*Firing, Weapon, ECataclysmSiegeMoment::Fires, At, Yaw, Foot.Z);
	}
	Left.Add(Firing->Mouth());
	USceneComponent* const Carrier = NewObject<USceneComponent>(this);
	Carrier->SetMobility(EComponentMobility::Movable);
	Carrier->SetupAttachment(GetRootComponent());
	Carrier->SetUsingAbsoluteLocation(true);
	Carrier->SetUsingAbsoluteRotation(true);
	AddInstanceComponent(Carrier);
	Carrier->RegisterComponent();
	Carrier->SetWorldLocation(Left.Last());
	Carriers.Add(Carrier);
	UStaticMeshComponent* const Model = FCataclysmSiegeBody::Hang(*this, Weapon == ECataclysmSiegeWeapon::Bombard ? TEXT("siege_ball") : bCatapult ? TEXT("siege_stone") : TEXT("siege_bale"), FVector::ZeroVector);
	if (Model)
	{
		Model->AttachToComponent(Carrier, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
		Model->SetRelativeScale3D(FVector(FCataclysmSiege::DrawnAt(Weapon)));
	}
	Models.Add(Model);
	Trails.Add(FCataclysmSiegeEffects::Play(*Firing, Weapon, ECataclysmSiegeMoment::Flight, Left.Last(), 0.0, Places[Piece].Z, 1.0, Carrier));
}

void ACataclysmSiegeShot::Fly()
{
	const float Leaves = LeavesAt(Weapon);
	const double Flight = FCataclysmSiege::Shot(Weapon).FlightSeconds;
	for (int32 Piece = Landed; Piece < FMath::Min(Launched, Carriers.Num()); ++Piece)
	{
		const double Long = LandsAt(Piece) - Leaves;
		const float Share = static_cast<float>(FMath::Clamp((Now - Leaves) / Long, 0.0, 1.0));
		const auto On = [&](float At) { return FCataclysmSiege::OnItsWay(Weapon, Left[Piece], Places[Piece], At, Long / Flight); };
		const FVector Where = On(Share);
		const FVector Way = On(FMath::Min(Share + 0.02f, 1.0f)) - On(FMath::Min(Share + 0.02f, 1.0f) - 0.02f);
		Carriers[Piece]->SetWorldLocationAndRotation(Where, Way.Rotation());
		if (UStaticMeshComponent* const Model = Models[Piece])
		{
			const double Turns = Weapon == ECataclysmSiegeWeapon::Bombard ? 260.0 : Weapon == ECataclysmSiegeWeapon::Catapult ? 420.0 : 330.0;
			Model->SetRelativeRotation(FRotator(-Turns * (Now - Leaves), 50.0 * Piece, 0.0));
			if (Weapon == ECataclysmSiegeWeapon::Catapult)
			{
				Model->SetRelativeScale3D(FVector(FMath::Lerp(FCataclysmSiegeEffects::StoneInTheBowl, 1.0, FMath::Min(4.0 * Share, 1.0))));
			}
		}
		if (UNiagaraComponent* const Trail = Trails[Piece])
		{
			FCataclysmSiegeEffects::TellItsHeight(*Trail, Where.Z - Places[Piece].Z);
		}
	}
}

void ACataclysmSiegeShot::Land(int32 Piece)
{
	const FCataclysmSiegeShotRow& Row = FCataclysmSiege::Shot(Weapon);
	Strike(Places[Piece], Row.Damage * Hit, /*bOverTime=*/false);
	BurnLeft = Row.BurnSeconds;
	if (Carriers.IsValidIndex(Piece))
	{
		const FVector& At = Places[Piece];
		const double Yaw = (At - Left[Piece]).Rotation().Yaw;
		FCataclysmSiegeEffects::Play(*this, Weapon, ECataclysmSiegeMoment::Strikes, At, Yaw, At.Z);
		if (Trails[Piece])
		{
			Trails[Piece]->Deactivate();
		}
		if (UStaticMeshComponent* const Model = Models[Piece])
		{
			// A STONE SITS where it came down. The ball has gone into the ground and the bale has broken.
			const bool bSits = Weapon == ECataclysmSiegeWeapon::Catapult;
			Model->SetVisibility(bSits);
			Model->SetWorldLocation(At + FVector(0.0, 0.0, 9.0));
		}
		if (BurnLeft > 0.0f)
		{
			Flames = FCataclysmSiegeEffects::Play(*this, Weapon, ECataclysmSiegeMoment::Burns, At, Yaw, At.Z);
		}
	}
}

void ACataclysmSiegeShot::Burn(float Seconds)
{
	const float Here = FMath::Min(Seconds, BurnLeft);
	BurnLeft -= Here;
	BurnOwed += Here;
	while (BurnOwed >= BurnsEverySeconds - KINDA_SMALL_NUMBER)
	{
		BurnOwed -= BurnsEverySeconds;
		Strike(Places[0], FCataclysmSiege::Shot(Weapon).BurnASecond * BurnsEverySeconds * Hit, /*bOverTime=*/true);
	}
}

void ACataclysmSiegeShot::Strike(const FVector& Where, float Damage, bool bOverTime)
{
	// THE WEAPON DEALS IT, so that the player's minions turn on what has struck him. ONLY OF ONE THAT IS DESTROYED, whose shot was still in
	// the air, is it the floor's hazard source, which has no body and which no minion goes after.
	ACataclysmSiegeWeaponCharacter* const Firing = From.Get();
	const bool bStands = Firing && !UCataclysmSkillEffects::IsDead(Firing);
	AActor* const Source = bStands ? static_cast<AActor*>(Firing) : ACataclysmFloorHazardSource::ForFloor(GetWorld());
	if (!Source || Damage <= 0.0f)
	{
		return;
	}
	// AND WHAT A RULE OF THE FLOOR MAKES OF A CREATURE'S DAMAGE it makes of this one's too, as Golden Spires of whoever stands near one.
	const float Dealt = Damage * (bStands ? Firing->DamageMultiplierProduct() : 1.0f);
	FCataclysmHitDelivery Delivery = UCataclysmDungeonModifierEffects::ARulesBlow();
	Delivery.bIsArea = true;
	Delivery.bIsDamageOverTime = bOverTime;
	Delivery.DamageType = Type;
	for (AActor* const Struck : UCataclysmTargeting::FindEveryoneInLine(GetWorld(), Source, Where, Where, FCataclysmSiege::Shot(Weapon).RadiusCm))
	{
		const ACataclysmCharacterBase* const Body = Cast<ACataclysmCharacterBase>(Struck);
		if (Body && Body->GetGenericTeamId() != UCataclysmTeams::IdFor(ECataclysmTeam::Monsters))
		{
			UCataclysmSkillEffects::ApplyDirectDamage(Source, Struck, Dealt, Delivery);
		}
	}
}
