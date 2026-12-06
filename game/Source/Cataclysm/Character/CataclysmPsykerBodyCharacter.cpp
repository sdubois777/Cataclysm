// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmPsykerBodyCharacter.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"

ACataclysmPsykerBodyCharacter::ACataclysmPsykerBodyCharacter()
{
	// NO PHASES: a body fights in the one it is raised in, which is the Psyker's ground fight.
	PhaseHealthFractions.Reset();
	// IT SEES THE WHOLE ROOM, as the Psyker in the air does, so a body across the room from the player throws.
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
	const ACataclysmPsykerCharacter* Psyker = Whole.Get();
	const bool bMyTurn = Psyker && Psyker->MayThrowDuringTheSplit(this, Now);

	// "EACH BODY THROWS HURLED RUIN AND LASHES WITH MIND LASH", and nothing else.
	for (int32 Index = 0; Index < Abilities.Num(); ++Index)
	{
		if (Index == HurledRuinAbility)
		{
			// "BLOCKS FROM ACROSS THE ROOM", when it is this body's turn.
			Abilities[Index].MaxRangeCm = PsykerAirReachCm;
			if (!bMyTurn)
			{
				Abilities[Index].Phase = PhaseNeverReached;
			}
		}
		else if (Index != MindLashAbility)
		{
			Abilities[Index].Phase = PhaseNeverReached;
		}
	}
	return Abilities;
}

void ACataclysmPsykerBodyCharacter::UseEnemyAbility(int32 Index, AActor* Target, const FVector& AimedAt)
{
	if (Index == HurledRuinAbility)
	{
		if (const UWorld* World = GetWorld())
		{
			LastThrewAtSeconds = static_cast<float>(World->GetTimeSeconds());
		}
	}
	Super::UseEnemyAbility(Index, Target, AimedAt);
}

void ACataclysmPsykerBodyCharacter::BeginJump(const FVector& To, float WaitSeconds, float JumpSeconds, float NowSeconds)
{
	JumpFrom = GetActorLocation();
	JumpTo = To;
	JumpBeganAtSeconds = NowSeconds;
	JumpWaitSeconds = FMath::Max(0.0f, WaitSeconds);
	JumpLengthSeconds = FMath::Max(UE_KINDA_SMALL_NUMBER, JumpSeconds);
	bJumping = true;
	bJumpClipStarted = false;
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->StopMovementImmediately();
		Movement->DisableMovement();
	}
	if (JumpWaitSeconds > 0.0f)
	{
		PlayOneShotAtRate(MirrorSplitDodgeAnimation.Get(), 1.0f);
	}
	else
	{
		bJumpClipStarted = true;
		PlayOneShotAtRate(MirrorSplitJumpAnimation.Get(), 1.0f);
	}
}

void ACataclysmPsykerBodyCharacter::StepTheJump(float NowSeconds)
{
	if (!bJumping)
	{
		return;
	}
	const float InFlight = NowSeconds - JumpBeganAtSeconds - JumpWaitSeconds;
	if (InFlight < 0.0f)
	{
		return;
	}
	if (!bJumpClipStarted)
	{
		bJumpClipStarted = true;
		PlayOneShotAtRate(MirrorSplitJumpAnimation.Get(), 1.0f);
	}
	if (InFlight + UE_KINDA_SMALL_NUMBER >= JumpLengthSeconds)
	{
		// LANDED, where its marker was.
		SetActorLocation(JumpTo);
		bJumping = false;
		if (UCharacterMovementComponent* Movement = GetCharacterMovement())
		{
			Movement->SetMovementMode(MOVE_Walking);
		}
		return;
	}
	const float Alpha = InFlight / JumpLengthSeconds;
	FVector Where = FMath::Lerp(JumpFrom, JumpTo, Alpha);
	Where.Z += JumpArcHeightCm * FMath::Sin(PI * Alpha);
	SetActorLocation(Where);
}
