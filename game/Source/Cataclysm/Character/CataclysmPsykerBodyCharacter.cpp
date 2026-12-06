// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmPsykerBodyCharacter.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"

ACataclysmPsykerBodyCharacter::ACataclysmPsykerBodyCharacter()
{
	// NO PHASES: a body fights in the one it is raised in, which is the Psyker's ground fight.
	PhaseHealthFractions.Reset();
	// IT SEES THE WHOLE ROOM, as the Psyker in the air does: `SightRadiusCm` returns this reach. The field is set to
	// the same figure so that anything reading it reads what the body uses.
	NoticeRadiusCm = PsykerAirReachCm;
}

void ACataclysmPsykerBodyCharacter::Tick(float DeltaSeconds)
{
	// THE GATEKEEPER'S FRAME, skipping the Psyker's own: a body raises no anchors, never rises and never splits.
	ACataclysmGatekeeperCharacter::Tick(DeltaSeconds);

	const UWorld* World = GetWorld();
	if (!World || UCataclysmSkillEffects::IsDead(this))
	{
		return;
	}
	StepTheJump(static_cast<float>(World->GetTimeSeconds()));
	PlayThePendingClip();
	DropAbandonedMarkers();
}

void ACataclysmPsykerBodyCharacter::HealthChanged()
{
	ACataclysmGatekeeperCharacter::HealthChanged();
}

bool ACataclysmPsykerBodyCharacter::TakesNoHostileAction() const
{
	return bJumping || Super::TakesNoHostileAction();
}

TArray<FCataclysmEnemyAbility> ACataclysmPsykerBodyCharacter::EnemyAbilities() const
{
	TArray<FCataclysmEnemyAbility> Abilities = Super::EnemyAbilities();
	const UWorld* World = GetWorld();
	const float Now = World ? static_cast<float>(World->GetTimeSeconds()) : 0.0f;
	const bool bMayThrow = MayThrowRuinAt(Now);

	// "EACH BODY THROWS HURLED RUIN AND LASHES WITH MIND LASH", and since 2026-12-05 casts Psychic Bolt from across the
	// room; nothing else.
	for (int32 Index = 0; Index < Abilities.Num(); ++Index)
	{
		if (Index == HurledRuinAbility)
		{
			// "BLOCKS FROM ACROSS THE ROOM", from its first throw on; its brain's 8-second cooldown spaces the rest.
			Abilities[Index].MaxRangeCm = PsykerAirReachCm;
			if (!bMayThrow)
			{
				Abilities[Index].Phase = PhaseNeverReached;
			}
		}
		else if (Index == PsychicBoltAbility)
		{
			// FROM ACROSS THE ROOM, 100 m, still only beyond Mind Lash's reach.
			Abilities[Index].MaxRangeCm = PsykerAirReachCm;
		}
		else if (Index != MindLashAbility)
		{
			Abilities[Index].Phase = PhaseNeverReached;
		}
	}
	return Abilities;
}

bool ACataclysmPsykerBodyCharacter::MayThrowRuinAt(float NowSeconds) const
{
	return !bJumping && NowSeconds + UE_KINDA_SMALL_NUMBER >= FirstRuinAtSeconds;
}

void ACataclysmPsykerBodyCharacter::UseEnemyAbility(int32 Index, AActor* Target, const FVector& AimedAt)
{
	RuinsThrown += Index == HurledRuinAbility ? 1 : 0;
	BoltsCast += Index == PsychicBoltAbility ? 1 : 0;
	Super::UseEnemyAbility(Index, Target, AimedAt);
}
