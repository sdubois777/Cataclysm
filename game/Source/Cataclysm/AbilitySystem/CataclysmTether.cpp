// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmTether.h"
#include "Character/CataclysmSeenBody.h"
#include "AbilitySystem/CataclysmDamageCalculation.h"
#include "AbilitySystem/CataclysmMawPrey.h"
#include "AbilitySystem/CataclysmMovement.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
// For the tags of the skill that bound the line, kept for when it has gone. Issue #2683.
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "Character/CataclysmBodySlide.h"
#include "Character/CataclysmEnemyCharacter.h"
// For the binding skill's row, captured when the line is bound. Issue #2764, slice 2a.
#include "Character/CataclysmSkillLevels.h"
#include "Cataclysm.h"
// For the skill that bound it, which every burn the line lays carries. Issue #1585.
#include "Abilities/GameplayAbility.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "TimerManager.h"

ACataclysmTether::ACataclysmTether()
{
	// Nothing to do per frame. It measures itself on a timer four times a
	// second, and a tick would run that fifteen times more often for the same
	// result. The same reason ACataclysmGroundZone gives.
	//
	// EXCEPT TO KEEP WHAT IS DRAWN ON BOTH ENDS, since 2026-12-23: a line whose skill has a look for it turns its tick on. After
	// everything has moved, so that it is not a frame behind.
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	PrimaryActorTick.TickGroup = TG_PostPhysics;
	bReplicates = true;

	Anchor = CreateDefaultSubobject<USceneComponent>(TEXT("Anchor"));
	SetRootComponent(Anchor);
}

ACataclysmTether* ACataclysmTether::Bind(AActor* Caster,
										 const TArray<AActor*>& Pair,
										 float MaxSeparationCm,
										 float DurationSeconds,
										 float LineHalfWidthCm,
										 const UGameplayAbility* BoundBy)
{
	if (!IsValid(Caster) || Pair.Num() != 2 || MaxSeparationCm <= 0.0f
		|| DurationSeconds <= 0.0f)
	{
		return nullptr;
	}

	if (!IsValid(Pair[0]) || !IsValid(Pair[1]) || Pair[0] == Pair[1])
	{
		return nullptr;
	}

	UWorld* World = Caster->GetWorld();
	if (!World)
	{
		return nullptr;
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = Caster;
	SpawnParams.SpawnCollisionHandlingOverride =
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	// SPAWNED DEFERRED, AND THIS IS THE WHOLE REASON. `SpawnActor` runs
	// `BeginPlay` before it returns, so anything written onto the actor on the
	// line after it is written too late for `BeginPlay` to see. This actor's
	// `BeginPlay` starts the repeating check, and a check that ran before the
	// two ends were set would measure a line between two null pointers and
	// destroy itself immediately.
	//
	// `ACataclysmGroundZone::SpawnAlong` HAD EXACTLY THIS FAULT AND NO LONGER
	// DOES. It set its radius, its far end and its duration after `SpawnActor`
	// returned, so every patch of burning ground in the game was drawn with a far
	// end at the world origin and no size. That was issue #1153, fixed by giving
	// it the same two-step spawn this actor uses. It was invisible there only
	// because the damage runs on a timer that reads the fields later, and nothing
	// here would have been so lucky.
	ACataclysmTether* Line = World->SpawnActorDeferred<ACataclysmTether>(
		ACataclysmTether::StaticClass(),
		FTransform(FRotator::ZeroRotator, Pair[0]->GetActorLocation()),
		Caster, /*Instigator=*/nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Line)
	{
		return nullptr;
	}

	Line->Caster = Caster;
	Line->SkillThatBoundIt = BoundBy;
	// AND ITS ROW, read now, while the skill is there. Issue #2764, slice 2a.
	Line->SkillRowItWasBoundWith = UCataclysmSkillLevels::RowThatLevels(BoundBy);
	Line->KeepItsLooks(BoundBy);
	// AND ITS TAGS, for when it has gone. Issue #2683.
	if (const UCataclysmSkillTemplate* Binding = Cast<UCataclysmSkillTemplate>(BoundBy))
	{
		Line->SkillTagsItWasBoundWith = Binding->SkillTags;
	}
	Line->First = Pair[0];
	Line->Second = Pair[1];
	Line->MaxSeparationCm = MaxSeparationCm;
	Line->LineHalfWidthCm = LineHalfWidthCm;
	Line->SetLifeSpan(DurationSeconds);

	Line->FinishSpawning(
		FTransform(FRotator::ZeroRotator, Pair[0]->GetActorLocation()));

	UE_LOG(LogCataclysm, Verbose,
		TEXT("A tether bound '%s' to '%s' at %.0fcm for %.1f seconds."),
		*Pair[0]->GetName(), *Pair[1]->GetName(), MaxSeparationCm,
		DurationSeconds);

	return Line;
}

ACataclysmTether* ACataclysmTether::Join(AActor* Caster, AActor* First, AActor* Second, float LineHalfWidthCm,
										 float CripplePercent, float CrippleSeconds, const UGameplayAbility* JoinedBy)
{
	if (!IsValid(Caster) || !IsValid(First) || !IsValid(Second) || First == Second || LineHalfWidthCm <= 0.0f
		|| CripplePercent <= 0.0f || CrippleSeconds <= 0.0f)
	{
		return nullptr;
	}
	UWorld* World = Caster->GetWorld();
	if (!World)
	{
		return nullptr;
	}

	// SPAWNED DEFERRED, AS `Bind` SPAWNS ITS LINE, so every field is set before `BeginPlay` starts the checks.
	ACataclysmTether* Line = World->SpawnActorDeferred<ACataclysmTether>(
		ACataclysmTether::StaticClass(), FTransform(FRotator::ZeroRotator, First->GetActorLocation()), Caster,
		/*Instigator=*/nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Line)
	{
		return nullptr;
	}
	Line->Caster = Caster;
	Line->SkillThatBoundIt = JoinedBy;
	Line->KeepItsLooks(JoinedBy);
	if (const UCataclysmSkillTemplate* Joining = Cast<UCataclysmSkillTemplate>(JoinedBy))
	{
		Line->SkillTagsItWasBoundWith = Joining->SkillTags;
		Line->CrippleDamageType = UCataclysmDamageCalculation::DamageTypeFromTags(Joining->SkillTags);
	}
	Line->First = First;
	Line->Second = Second;
	// NO DISTANCE IS HELD, so nothing is ever dragged: `Check` drags only for a stated one.
	Line->MaxSeparationCm = 0.0f;
	Line->LineHalfWidthCm = LineHalfWidthCm;
	Line->CripplePercent = CripplePercent;
	Line->CrippleSeconds = CrippleSeconds;
	Line->FinishSpawning(FTransform(FRotator::ZeroRotator, First->GetActorLocation()));

	UE_LOG(LogCataclysm, Verbose, TEXT("A line joined '%s' to '%s', Crippling %.0f%% for %.1f seconds."),
		   *First->GetName(), *Second->GetName(), CripplePercent, CrippleSeconds);
	return Line;
}

void ACataclysmTether::BeginPlay()
{
	Super::BeginPlay();

	if (UWorld* World = GetWorld())
	{
		// FIRST CHECK A FULL INTERVAL IN. Nothing can have moved in the instant
		// the line was made, so a check at once would measure the distance the
		// caster deliberately bound and find it acceptable, which is work for
		// nothing.
		World->GetTimerManager().SetTimer(
			CheckTimer, this, &ACataclysmTether::Check,
			SecondsPerCheck, /*bLoop=*/true, /*InFirstDelay=*/SecondsPerCheck);
	}
	if (FCataclysmSkillVisuals::HasFor(LooksAs, ECataclysmVisualMoment::Between))
	{
		DrawItself();
		SetActorTickEnabled(true);
	}
}

void ACataclysmTether::KeepItsLooks(const UGameplayAbility* MadeBy)
{
	if (const UCataclysmSkillTemplate* Skill = Cast<UCataclysmSkillTemplate>(MadeBy))
	{
		LooksAs = Skill->LooksAs();
		LooksDamageType = UCataclysmDamageCalculation::DamageTypeFromTags(Skill->SkillTags);
	}
}

void ACataclysmTether::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	DrawItself();
}

void ACataclysmTether::EndPlay(const EEndPlayReason::Type Reason)
{
	Drawn.End();
	Super::EndPlay(Reason);
}

void ACataclysmTether::DrawItself()
{
	const AActor* const User = Caster.Get();
	if (!User || !IsHolding())
	{
		// `Check` takes the line away within a quarter of a second. What is drawn goes at once.
		Drawn.End();
		SetActorTickEnabled(false);
		return;
	}
	// AT THE CHEST, a little above the middle of the body.
	const auto ChestOf = [](const AActor& End)
	{
		// OF THE BODY THAT IS SEEN: a hound's is at 81 cm and not at 133, which is above its back.
		return FCataclysmSeenBody::MiddleAt(End) + FVector(0.0, 0.0, FCataclysmSeenBody::HeightCm(End) * 0.125);
	};
	const FVector From = ChestOf(*First);
	const FVector To = ChestOf(*Second);
	const float Taut = Tautness();
	if (Drawn.HasBegun())
	{
		Drawn.Follow(From, To, Taut);
	}
	else if (!IsDrawnByAnother())
	{
		// TWO THAT STAND IN ONE PLACE HAVE NO LINE YET, nor has one while as many are seen as may be: asked again in the next frame.
		Drawn.Begin(*User, LooksAs, LooksDamageType, From, To, Taut);
	}
}

bool ACataclysmTether::IsDrawnByAnother() const
{
	// ONE CHAIN FOR TWO THAT ARE BOUND TWICE. Tether binds those nearest its user, so a user who stands still binds the same ones with each use,
	// and the second chain would lie on the first. When that one ends, this one is drawn in the next frame.
	for (TActorIterator<ACataclysmTether> Other(GetWorld()); Other; ++Other)
	{
		if (*Other != this && Other->LooksAs == LooksAs && Other->IsDrawn()
			&& ((Other->First == First && Other->Second == Second) || (Other->First == Second && Other->Second == First)))
		{
			return true;
		}
	}
	return false;
}

float ACataclysmTether::Tautness() const
{
	return MaxSeparationCm > 0.0f ? FMath::Clamp((SeparationCm() / MaxSeparationCm - SlackUntil) / (1.0f - SlackUntil), 0.0f, 1.0f) : 0.0f;
}

bool ACataclysmTether::IsHolding() const
{
	const AActor* A = First.Get();
	const AActor* B = Second.Get();
	return IsValid(A) && IsValid(B)
		&& !UCataclysmSkillEffects::IsDead(A)
		&& !UCataclysmSkillEffects::IsDead(B);
}

float ACataclysmTether::SeparationCm() const
{
	const AActor* A = First.Get();
	const AActor* B = Second.Get();
	if (!IsValid(A) || !IsValid(B))
	{
		return 0.0f;
	}

	// ALONG THE GROUND, so a creature standing on a ledge above the other is not
	// counted as having broken away. The same flattening every displacement in
	// `UCataclysmSkillEffects` does.
	FVector Apart = B->GetActorLocation() - A->GetActorLocation();
	Apart.Z = 0.0f;
	return static_cast<float>(Apart.Size());
}

void ACataclysmTether::Check()
{
	if (!IsHolding())
	{
		// EITHER END DYING ENDS THE LINE. The row binds two creatures to each
		// other and says nothing about what a survivor stays bound to.
		Destroy();
		return;
	}

	AActor* A = First.Get();
	AActor* B = Second.Get();

	LastCheckLit = 0;
	LastCheckCrippled = 0;

	// "IF EITHER TRIES TO BREAK AWAY BOTH ARE DRAGGED BACK TOGETHER", and the
	// row says both, so the correction is split evenly rather than moving
	// whichever one walked. Nothing here knows which of them moved, and finding
	// out would mean remembering both positions from the last check to compare
	// against -- which would still be wrong when both moved at once.
	const float Separation = SeparationCm();
	// A LINE `Join` MADE HOLDS NO DISTANCE, and drags nothing.
	if (MaxSeparationCm > 0.0f && Separation > MaxSeparationCm)
	{
		FVector Apart = B->GetActorLocation() - A->GetActorLocation();
		Apart.Z = 0.0f;

		const FVector Toward = Apart.GetSafeNormal();
		const float Excess = Separation - MaxSeparationCm;
		const FVector Half = Toward * (Excess / 2.0f);

		// SET DIRECTLY RATHER THAN THROUGH `UCataclysmSkillEffects::ApplyPull`,
		// AND THE DIFFERENCE MATTERS. Every displacement in that file goes
		// through the design's diminishing-returns rule, which halves each shove
		// applied to a target already displaced in the last five seconds. That
		// rule exists to stop crowd control chaining; a tether is a constraint
		// rather than a shove, and running it through that rule would mean the
		// line held for about a second and then let go, because it corrects four
		// times a second and every correction after the first would be worth
		// half of the last.
		//
		// SWEPT, so a creature dragged into a wall stops at the wall rather than
		// being put inside it, and not refused for starting on the floor. Issue #2203.
		const FVector AWas = A->GetActorLocation();
		const FVector BWas = B->GetActorLocation();
		UCataclysmMovement::MoveWithoutSticking(A, Half);
		UCataclysmMovement::MoveWithoutSticking(B, -Half);
		FCataclysmBodySlide::From(A, AWas);
		FCataclysmBodySlide::From(B, BWas);

		// A DRAG IS DISPLACEMENT, NOT THE CREATURE'S OWN MOVEMENT, so Nowhere to
		// Run measures from where each end landed. Issue #1515.
		for (AActor* End : {A, B})
		{
			if (ACataclysmEnemyCharacter* Creature = Cast<ACataclysmEnemyCharacter>(End))
			{
				Creature->NoteDisplaced();
			}

			// AND THE CASTER MOVED IT, each end by itself, for the Singularity's tree (2026-12-21). AN END IMMUNE TO
			// DISPLACEMENT COUNTS HERE, because the line asks no end whether it refuses and drags that one too.
			UCataclysmSkillEffects::NoteEnemyMoved(Caster.Get(), End);
			// AND A DRAG IS A PULL, for The Maw's Long Tongue (2026-12-22).
			UCataclysmMawPrey::NotePulled(Caster.Get(), End);
		}

		++TimesDragged;
	}

	// "THE LINE SETS ALIGHT ANYTHING THAT TOUCHES IT." A search along the line
	// between the two ends, at the skill's own radius, every check.
	if (LineHalfWidthCm <= 0.0f)
	{
		return;
	}

	const TArray<TWeakObjectPtr<const AActor>> WereOnTheLine = MoveTemp(OnTheLine);
	OnTheLine.Reset();
	for (AActor* Touching : UCataclysmTargeting::FindEnemiesInLine(
			GetWorld(), Caster.Get(), A->GetActorLocation(),
			B->GetActorLocation(), LineHalfWidthCm))
	{
		// NOT THE TWO ENDS THEMSELVES. They are what the line is tied to rather
		// than something that walked into it, and the bolt that bound them has
		// already set them alight through the skill's own `Burn=1`. Relighting
		// them here would refresh a burn on a timer the row never mentions, so
		// a tethered creature could never burn out while the line held.
		if (Touching == A || Touching == B)
		{
			continue;
		}

		// A LINE `Join` MADE CRIPPLES INSTEAD, AT EVERY CHECK (DTH-STF-U-4, ruled 2026-12-19: "each line Cripples on each
		// crossing"), through the one named-effect path every skill's Cripple takes.
		if (CripplePercent > 0.0f)
		{
			if (UCataclysmSkillEffects::ApplyNamedEffect(Caster.Get(), Touching,
														 UCataclysmSkillShapes::StatusTagFor(TEXT("Cripple")),
														 CrippleSeconds, CripplePercent, CrippleDamageType))
			{
				++LastCheckCrippled;
			}
			// SEEN AS IT STEPS ONTO THE LINE, not at each check while it stands there.
			OnTheLine.Add(Touching);
			if (!WereOnTheLine.Contains(Touching))
			{
				FCataclysmVisualPlace Place;
				Place.At = Touching->GetActorLocation();
				Place.Toward = Place.At + FVector::CrossProduct(B->GetActorLocation() - A->GetActorLocation(), FVector::UpVector).GetSafeNormal2D() * 100.0;
				Place.Body = Touching;
				FCataclysmSkillVisuals::Play(Caster.Get(), LooksAs, ECataclysmVisualMoment::Crossed, LooksDamageType, Place);
			}
			continue;
		}

		// A DESIGNED BURN, because setting alight what touches it is the line's
		// own sentence. Issue #917: the figure passed as the hit is zero and
		// that is the truth -- nothing struck anybody, and burn has been a flat
		// 25 a second since 2026-08-24 -- so without that decision the line
		// would light nobody at all.
		//
		// AND THE SKILL THAT BOUND IT, so every tick names it and a kill is that skill's, and so the burn is priced
		// with it as a projectile's is. Issue #1585, ruled 2026-11-01. See `SkillThatBoundIt` for what the pricing
		// reads.
		//
		// AND, WHEN THAT SKILL HAS GONE, THE TAGS IT BOUND THE LINE WITH, so a kill by the burn still carries them, with
		// no skill name. Issue #2683. Identity only: the burn is then priced with no skill (ruled 2026-11-01, J1).
		const bool bSkillHasGone = !SkillThatBoundIt.IsValid() && !SkillTagsItWasBoundWith.IsEmpty();
		if (UCataclysmSkillEffects::ApplyBurn(Caster.Get(), Touching,
											  /*HitDamage=*/0.0f,
											  /*bScalesWithInstigator=*/true,
											  /*bBurnIsDesigned=*/true,
											  /*DealtBy=*/nullptr,
											  /*Skill=*/SkillThatBoundIt.Get(),
											  /*SkillTagsWithNoSkill=*/bSkillHasGone
												  ? &SkillTagsItWasBoundWith : nullptr,
											  /*SkillRowWithNoSkill=*/SkillRowItWasBoundWith))
		{
			++LastCheckLit;
		}
	}
}
