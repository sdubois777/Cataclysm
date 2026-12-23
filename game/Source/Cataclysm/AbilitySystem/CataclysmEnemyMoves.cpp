// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmEnemyMoves.h"

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmDebuffs.h"
#include "AbilitySystem/CataclysmFervour.h"
#include "AbilitySystem/CataclysmGameplayAbility.h"
#include "AbilitySystem/CataclysmNeighbourHits.h"
#include "AbilitySystem/CataclysmNeighbours.h"
#include "AbilitySystem/CataclysmNova.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Engine/World.h"
#include "TimerManager.h"

const TCHAR* UCataclysmEnemyMoves::FervourOnFallingShortStat = TEXT("fervour_on_a_move_falling_short");
const TCHAR* UCataclysmEnemyMoves::DamagePerMetreShortStat = TEXT("weapon_damage_per_metre_a_move_falls_short");
const TCHAR* UCataclysmEnemyMoves::DamagePerNeighbourStat = TEXT("weapon_damage_per_neighbour_of_a_moved_enemy");
const TCHAR* UCataclysmEnemyMoves::LandingKnockdownSecondsStat = TEXT("long_moves_knock_down_seconds");
const TCHAR* UCataclysmEnemyMoves::HitPullsNeighboursMetresStat = TEXT("hit_pulls_neighbours_metres");
const TCHAR* UCataclysmEnemyMoves::HitPullsTheStruckMetresStat = TEXT("hit_pulls_the_struck_metres");
const TCHAR* UCataclysmEnemyMoves::KillPullsWithinMetresStat = TEXT("kill_pulls_enemies_within_metres");
const TCHAR* UCataclysmEnemyMoves::MovedEnemiesSlowedPercentStat = TEXT("moved_enemies_slowed_percent");
const TCHAR* UCataclysmEnemyMoves::CannotBeMovedStat = TEXT("cannot_be_moved");
const TCHAR* UCataclysmEnemyMoves::PullsPushAwayStat = TEXT("pulls_push_away");
const TCHAR* UCataclysmEnemyMoves::DamageOnPushedIntoStat = TEXT("weapon_damage_when_pushed_into_a_wall_or_an_enemy");
const TCHAR* UCataclysmEnemyMoves::PullsGoToTheStrongestStat = TEXT("pulls_go_to_the_strongest");

namespace
{
	constexpr float EnemyMovesCmPerMetre = 100.0f;

	/** How long one payment of a move's damage counts for: "at most once a second". */
	constexpr float EnemyMovesOneSecond = 1.0f;

	/** The key of the damage a Boss takes more of after a pull or push: one stack, whoever's skill moved it. */
	const FName EnemyMovesHeavyLandingKey(TEXT("Singularity_HeavyLanding_DamageTaken"));
}

float UCataclysmEnemyMoves::StatOf(const UCataclysmAbilitySystemComponent* System, const TCHAR* Stat)
{
	return System ? System->StatForSkill(FName(Stat), FGameplayTagContainer(), 0.0f) : 0.0f;
}

bool UCataclysmEnemyMoves::TurnsPullsRound(const AActor* Puller)
{
	return StatOf(Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Puller)), PullsPushAwayStat)
		> 0.0f;
}

AActor* UCataclysmEnemyMoves::HeaviestNear(AActor* Puller, const FVector& Centre)
{
	UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Puller));
	const UWorld* World = Mine ? Mine->GetWorld() : nullptr;
	if (!World || StatOf(Mine, PullsGoToTheStrongestStat) <= 0.0f)
	{
		return nullptr;
	}
	const float Now = World->GetTimeSeconds();
	TArray<FCataclysmEnemyMoveState::FHeaviest>& Known = Mine->EnemyMoves.Heaviest;
	Known.RemoveAll([Now](const FCataclysmEnemyMoveState::FHeaviest& Each)
	{
		return Now > Each.AtSeconds + EnemyMovesOneSecond || !Each.Enemy.IsValid()
			|| UCataclysmSkillEffects::IsDead(Each.Enemy.Get());
	});
	FCataclysmEnemyMoveState::FHeaviest* Before = Known.FindByPredicate(
		[&Centre](const FCataclysmEnemyMoveState::FHeaviest& Each) { return Each.Centre.Equals(Centre, 1.0); });
	if (Before && Before->AtSeconds == Now)
	{
		return Before->Enemy.Get();
	}
	const TArray<AActor*> Strongest = UCataclysmDebuffs::EnemiesStrongestFirstAt(
		Centre, Puller, HeaviestWithinMetres * EnemyMovesCmPerMetre);
	if (Strongest.IsEmpty())
	{
		return nullptr;
	}
	const auto RankOf = [](const AActor* Enemy)
	{
		const ACataclysmEnemyCharacter* Creature = Cast<ACataclysmEnemyCharacter>(Enemy);
		return Creature ? Creature->RarityStep : -1;
	};
	AActor* Chosen = Strongest[0];
	if (Before && Strongest.Contains(Before->Enemy.Get()) && RankOf(Before->Enemy.Get()) == RankOf(Chosen))
	{
		Chosen = Before->Enemy.Get();
	}
	if (!Before)
	{
		Before = &Known.AddDefaulted_GetRef();
		Before->Centre = Centre;
	}
	Before->Enemy = Chosen;
	Before->AtSeconds = Now;
	return Chosen;
}

void UCataclysmEnemyMoves::SettleNextFrame(UCataclysmAbilitySystemComponent* Mover)
{
	FCataclysmEnemyMoveState& State = Mover->EnemyMoves;
	UWorld* World = Mover->GetWorld();
	// WHAT IS NOTED WHILE THIS FRAME'S MOVES ARE SETTLED IS SEEN BY THAT PASS OR ASKS FOR THE NEXT ITSELF. See `Settle`.
	if (!World || State.bSettleIsDue || State.bSettling)
	{
		return;
	}
	State.bSettleIsDue = true;
	World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(Mover, [Mover]() { Settle(Mover); }));
}

void UCataclysmEnemyMoves::NoteMove(UCataclysmAbilitySystemComponent* Mover, const FCataclysmEnemyMove& Move)
{
	if (!Mover || !Move.Enemy.IsValid())
	{
		return;
	}
	// A STEADY PULL TELLS THIS EVERY FRAME FOR EACH ENEMY, so nothing waits unless a node it pays for is held.
	if (Move.bSteady && StatOf(Mover, DamagePerNeighbourStat) <= 0.0f
		&& !(Move.bAgainstAWallOrAnEnemy && StatOf(Mover, DamageOnPushedIntoStat) > 0.0f))
	{
		return;
	}
	Mover->EnemyMoves.Waiting.Add(Move);
	SettleNextFrame(Mover);
}

void UCataclysmEnemyMoves::SlowAMovedEnemy(const UCataclysmAbilitySystemComponent* Mover, AActor* Enemy)
{
	const float Slower = StatOf(Mover, MovedEnemiesSlowedPercentStat);
	UCataclysmAbilitySystemComponent* Theirs =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Enemy));
	if (Slower <= 0.0f || !Theirs)
	{
		return;
	}
	// COMMON FATE: every other enemy near it is slowed as much, though nothing moved it.
	UCataclysmNeighbourHits::PassTheControlOn(Mover->GetAvatarActor(), Enemy, [Mover](AActor* Near)
	{
		SlowAMovedEnemy(Mover, Near);
	});
	// ITS WALK ALONE, by the reduction an aura lays: "40% reduced Movement Speed" says nothing of its attacks, which a Cripple
	// would slow too. The largest of several counts, and each later move starts the 3 seconds again.
	Theirs->HoldAuraShare(ECataclysmAuraShareKind::MovementReduced, Mover, Slower, LongHorizonSeconds);
	if (ACataclysmEnemyCharacter* Creature = Cast<ACataclysmEnemyCharacter>(Enemy))
	{
		Creature->KeepFromMovingItself(LongHorizonSeconds);
	}
}

void UCataclysmEnemyMoves::NoteHit(UCataclysmAbilitySystemComponent* Hitter, AActor* Struck,
								   const FGameplayTagContainer& HitTags)
{
	const UWorld* World = Hitter ? Hitter->GetWorld() : nullptr;
	if (!World || !Struck)
	{
		return;
	}

	// "YOUR BASIC ATTACK PULLS EACH ENEMY IT HITS": the row's tag says that only the basic attack does. MADE NEXT FRAME WITH THE
	// OTHER PULLS, once the swing has struck everybody it strikes, or it would carry an enemy out of the swing or into it.
	if (Hitter->StatForSkill(FName(HitPullsTheStruckMetresStat), HitTags, 0.0f) > 0.0f)
	{
		Hitter->EnemyMoves.StruckToPull.AddUnique(Struck);
		SettleNextFrame(Hitter);
	}

	if (StatOf(Hitter, HitPullsNeighboursMetresStat) <= 0.0f)
	{
		return;
	}
	FCataclysmEnemyMoveState& State = Hitter->EnemyMoves;
	if (World->GetTimeSeconds() < State.AttractsAgainAtSeconds)
	{
		return;
	}
	// "WHEN YOU HIT SEVERAL AT ONCE, THE PULL GOES TOWARD THE ONE NEAREST THE CENTRE OF THE STRIKE." A blow that strikes no
	// area has no centre and strikes one enemy, which is then the nearest.
	const FVector At = Struck->GetActorLocation();
	const TOptional<FCataclysmStruckArea>& Area = Hitter->StrikingArea();
	const float FromCentreCm = Area.IsSet() ? Area->ShareOfTheWayToTheEdge(At) * Area->RadiusCm : 0.0f;
	if (State.AttractorFromCentreCm < 0.0f || FromCentreCm < State.AttractorFromCentreCm)
	{
		State.Attractor = Struck;
		State.AttractorAt = At;
		State.AttractorFromCentreCm = FromCentreCm;
	}
	SettleNextFrame(Hitter);
}

void UCataclysmEnemyMoves::NoteKill(UCataclysmAbilitySystemComponent* Killer, const FVector& Where)
{
	if (StatOf(Killer, KillPullsWithinMetresStat) > 0.0f)
	{
		Killer->EnemyMoves.Fallen.Add(Where);
		SettleNextFrame(Killer);
	}
}

float UCataclysmEnemyMoves::ClaimShare(UCataclysmAbilitySystemComponent* Mover, const AActor* Enemy,
									   ECataclysmMoveDamage Kind, float Wanted)
{
	const UWorld* World = Mover ? Mover->GetWorld() : nullptr;
	if (!World || !Enemy)
	{
		return 0.0f;
	}
	const float Now = World->GetTimeSeconds();
	const auto IsOver = [Now](const FCataclysmEnemyMoveState::FSecond& Each)
	{
		return Each.BeganAtSeconds < 0.0f || Now >= Each.BeganAtSeconds + EnemyMovesOneSecond;
	};
	TMap<TWeakObjectPtr<const AActor>, FCataclysmEnemyMoveState::FSeconds>& Paid = Mover->EnemyMoves.PaidSeconds;
	// THE ENEMIES WHOSE SECONDS ARE OVER ARE LET GO, so the record holds one second of moves and not a floor of them.
	for (auto Each = Paid.CreateIterator(); Each; ++Each)
	{
		bool bAllOver = true;
		for (const FCataclysmEnemyMoveState::FSecond& One : Each.Value().Of)
		{
			bAllOver = bAllOver && IsOver(One);
		}
		if (bAllOver)
		{
			Each.RemoveCurrent();
		}
	}
	FCataclysmEnemyMoveState::FSecond& Second = Paid.FindOrAdd(Enemy).Of[static_cast<int32>(Kind)];
	if (IsOver(Second))
	{
		Second.BeganAtSeconds = Now;
		Second.Paid = 0.0f;
	}
	// A STEADY MOVE PAYS UP TO A HALF OF THE SECOND AND NEVER ADDS TO A WHOLE; a single one pays all that is left.
	const float Share = FMath::Max(0.0f, Wanted - Second.Paid);
	Second.Paid += Share;
	return Share;
}

void UCataclysmEnemyMoves::PullTheStruck(UCataclysmAbilitySystemComponent* Mover, AActor* MoverActor)
{
	FCataclysmEnemyMoveState& State = Mover->EnemyMoves;
	const TArray<TWeakObjectPtr<AActor>> Struck = MoveTemp(State.StruckToPull);
	State.StruckToPull.Reset();
	TArray<AActor*> Caught;
	for (const TWeakObjectPtr<AActor>& Each : Struck)
	{
		if (Each.IsValid() && !UCataclysmSkillEffects::IsDead(Each.Get()))
		{
			Caught.Add(Each.Get());
		}
	}

	// THOSE WHOSE 2 SECONDS ARE OVER ARE LET GO, and the others are not pulled again yet.
	const float Now = Mover->GetWorld()->GetTimeSeconds();
	for (auto Each = State.PulledAtSeconds.CreateIterator(); Each; ++Each)
	{
		if (Now >= Each.Value() + PullsTheStruckEverySeconds)
		{
			Each.RemoveCurrent();
		}
	}
	Caught.RemoveAll([&State](const AActor* Each) { return State.PulledAtSeconds.Contains(Each); });
	if (Caught.IsEmpty())
	{
		return;
	}

	// THE NEAREST FIRST, so that none is stopped by one that is about to move out of its way.
	const FVector Where = MoverActor->GetActorLocation();
	Caught.Sort([&Where](const AActor& One, const AActor& Other)
	{
		return FVector::DistSquared2D(One.GetActorLocation(), Where) < FVector::DistSquared2D(Other.GetActorLocation(), Where);
	});
	FGameplayTagContainer BasicAttack;
	BasicAttack.AddTag(CataclysmAbilitySlots::Tag(ECataclysmAbilitySlot::BasicAttack));
	const float DistanceCm =
		Mover->StatForSkill(FName(HitPullsTheStruckMetresStat), BasicAttack, 0.0f) * EnemyMovesCmPerMetre;
	if (DistanceCm <= 0.0f)
	{
		return;
	}

	// AS THE TREE'S OTHER PULLS: "earlier pulls do not shorten it and it does not shorten later ones" (2026-12-22).
	FCataclysmPullRules Rules;
	Rules.bOutsideTheHalving = true;
	Rules.bCatchesOthers = Caught.Num() > 1;
	for (AActor* Each : Caught)
	{
		// ONE THAT REFUSED TO BE MOVED was not pulled, so the next hit may try again.
		if (UCataclysmSkillEffects::ApplyPullFrom(MoverActor, Each, Where, DistanceCm, Rules))
		{
			State.PulledAtSeconds.Add(Each, Now);
		}
	}
}

void UCataclysmEnemyMoves::PullAllNear(AActor* Puller, const FVector& Where, float WithinMetres, float DistanceCm,
									   const AActor* EndsAgainst)
{
	FCataclysmPullRules Rules;
	Rules.bOutsideTheHalving = true;
	Rules.EndsAgainst = EndsAgainst;
	TArray<AActor*> Caught = UCataclysmTargeting::FindEnemiesInSphere(Puller->GetWorld(), Puller, Where,
																	  WithinMetres * EnemyMovesCmPerMetre);
	// FROM MIDDLE TO MIDDLE ALONG THE FLOOR, as the tree measures every distance between two enemies (`UCataclysmNeighbours`).
	// The search counts a body whose edge is inside, which would catch one almost half a metre further away.
	Caught.RemoveAll([EndsAgainst, &Where, WithinMetres](const AActor* Each)
	{
		return Each == EndsAgainst || UCataclysmSkillEffects::IsDead(Each)
			|| FVector::Dist2D(Each->GetActorLocation(), Where) > WithinMetres * EnemyMovesCmPerMetre;
	});
	Rules.bCatchesOthers = Caught.Num() > 1;
	for (AActor* Near : Caught)
	{
		UCataclysmSkillEffects::ApplyPullFrom(Puller, Near, Where, DistanceCm, Rules);
	}
}

void UCataclysmEnemyMoves::Settle(UCataclysmAbilitySystemComponent* Mover)
{
	FCataclysmEnemyMoveState& State = Mover->EnemyMoves;
	State.bSettleIsDue = false;
	const UWorld* World = Mover->GetWorld();
	AActor* MoverActor = Mover->GetAvatarActor();
	if (!World || !MoverActor || UCataclysmSkillEffects::IsDead(MoverActor))
	{
		State = FCataclysmEnemyMoveState();
		return;
	}

	// THE PULLS NODES MAKE FIRST, so that what they moved is settled with the rest: "once all the enemies of that pull or push
	// have stopped". THE FLAG KEEPS WHAT THEY NOTE IN THIS PASS.
	TGuardValue<bool> Settling(State.bSettling, true);
	// THE BASIC ATTACK'S FIRST: Mutual Attraction pulls toward where the enemy hit then stands.
	PullTheStruck(Mover, MoverActor);
	const TArray<FVector> Fallen = MoveTemp(State.Fallen);
	State.Fallen.Reset();
	const float KillPullsWithin = StatOf(Mover, KillPullsWithinMetresStat);
	for (const FVector& Where : Fallen)
	{
		PullAllNear(MoverActor, Where, KillPullsWithin, /*DistanceCm=*/0.0f, /*EndsAgainst=*/nullptr);
	}
	if (State.AttractorFromCentreCm >= 0.0f)
	{
		// TOWARD WHERE IT STANDS NOW, after what the strike itself moved, or toward where it stood if it is gone.
		AActor* Attractor = State.Attractor.Get();
		const FVector Where = Attractor ? Attractor->GetActorLocation() : State.AttractorAt;
		State.AttractorFromCentreCm = -1.0f;
		State.Attractor.Reset();
		State.AttractsAgainAtSeconds = World->GetTimeSeconds() + AttractionEverySeconds;
		PullAllNear(MoverActor, Where, AttractionReachMetres,
					StatOf(Mover, HitPullsNeighboursMetresStat) * EnemyMovesCmPerMetre, Attractor);
	}

	const TArray<FCataclysmEnemyMove> Moves = MoveTemp(State.Waiting);
	State.Waiting.Reset();
	for (const FCataclysmEnemyMove& Move : Moves)
	{
		SettleOne(Mover, MoverActor, Move);
	}

	// AND WHAT THE SETTLING ITSELF BROUGHT, a kill by its damage above all, waits for the next frame.
	State.bSettling = false;
	if (!State.Waiting.IsEmpty() || !State.Fallen.IsEmpty() || !State.StruckToPull.IsEmpty()
		|| State.AttractorFromCentreCm >= 0.0f)
	{
		SettleNextFrame(Mover);
	}
}

void UCataclysmEnemyMoves::SettleOne(UCataclysmAbilitySystemComponent* Mover, AActor* MoverActor,
									 const FCataclysmEnemyMove& Move)
{
	AActor* Enemy = Move.Enemy.Get();
	const float ShortCm = Move.bSteady ? 0.0f : Move.FullCm - Move.WentCm;
	const bool bFellShort = ShortCm > UCataclysmSkillEffects::StoppedShortToleranceCm;

	// PULLED SHORT, which speaks of the pull and not of the enemy: a dead one's pays too. One clock for the character.
	if (bFellShort)
	{
		const float Fervour = StatOf(Mover, FervourOnFallingShortStat);
		const float Now = Mover->GetWorld()->GetTimeSeconds();
		if (Fervour > 0.0f && Now >= Mover->EnemyMoves.FallingShortPaysAgainAtSeconds)
		{
			Mover->EnemyMoves.FallingShortPaysAgainAtSeconds = Now + EnemyMovesOneSecond;
			UCataclysmFervour::GainOnAMoveFallingShort(Mover, Fervour);
		}
	}

	const auto IsGone = [&Move]()
	{
		return !Move.Enemy.IsValid() || UCataclysmSkillEffects::IsDead(Move.Enemy.Get());
	};
	const auto Deal = [Mover, MoverActor, Enemy](float WeaponDamagePercent, const TCHAR* Name)
	{
		const float Amount = UCataclysmNova::AmountFromWeaponDamage(WeaponDamagePercent,
																	UCataclysmSkillEffects::WeaponDamageOf(Mover))
			* UCataclysmSkillEffects::KeptUnderWitheredTouch(MoverActor);
		if (Amount > 0.0f)
		{
			UCataclysmSkillEffects::ApplyDirectDamage(MoverActor, Enemy, Amount, FCataclysmHitDelivery::NotAHit(FName(Name)));
		}
	};

	// SPENT DISTANCE.
	const float PerMetreShort = bFellShort && !IsGone() ? StatOf(Mover, DamagePerMetreShortStat) : 0.0f;
	if (PerMetreShort > 0.0f)
	{
		Deal(PerMetreShort * ShortCm / EnemyMovesCmPerMetre * ClaimShare(Mover, Enemy, ECataclysmMoveDamage::FellShort, 1.0f),
			 TEXT("Spent Distance"));
	}

	// CRUSHED TOGETHER, by the count that A Crowd of One raises. NOTHING IS TAKEN FROM THE SECOND BY A MOVE THAT PAYS NOTHING.
	const float PerNeighbour = IsGone() ? 0.0f : StatOf(Mover, DamagePerNeighbourStat);
	const int32 Neighbours =
		PerNeighbour > 0.0f ? FMath::Min(UCataclysmNeighbours::Count(Mover, Enemy), MostNeighboursCounted) : 0;
	if (Neighbours > 0)
	{
		Deal(PerNeighbour * Neighbours
				 * ClaimShare(Mover, Enemy, ECataclysmMoveDamage::Crushed, Move.bSteady ? SteadyShare : 1.0f),
			 TEXT("Crushed Together"));
	}

	// INVERSION: "an enemy you push into a wall or another enemy". ANY PUSH OF ITS HOLDER'S, a pull turned round or not. The
	// stun asks what every stated stun asks, so a Boss and the five seconds shared by the holds refuse it.
	const float PushedInto =
		Move.bPush && Move.bAgainstAWallOrAnEnemy && !IsGone() ? StatOf(Mover, DamageOnPushedIntoStat) : 0.0f;
	if (PushedInto > 0.0f)
	{
		Deal(PushedInto * ClaimShare(Mover, Enemy, ECataclysmMoveDamage::PushedInto, Move.bSteady ? SteadyShare : 1.0f),
			 TEXT("Inversion"));
		if (!Move.bSteady && !IsGone())
		{
			UCataclysmSkillEffects::ApplyStun(MoverActor, Enemy, PushedIntoStunSeconds, /*DamageDealt=*/0.0f,
											  /*bStunIsDesigned=*/true);
		}
	}

	// HEAVY LANDING. "A steady pull does neither." A MOVE OF UNDER A CENTIMETRE IS NONE, for a Boss's "any distance".
	const float KnockdownSeconds = Move.bSteady || IsGone() ? 0.0f : StatOf(Mover, LandingKnockdownSecondsStat);
	if (KnockdownSeconds > 0.0f)
	{
		const ACataclysmEnemyCharacter* Creature = Cast<ACataclysmEnemyCharacter>(Enemy);
		const float Tolerance = UCataclysmSkillEffects::StoppedShortToleranceCm;
		if (Creature && Creature->IsBoss())
		{
			UCataclysmAbilitySystemComponent* Theirs =
				Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Enemy));
			if (Theirs && (Move.WentCm > Tolerance || Move.bStoodAsTheHeaviest))
			{
				Theirs->ReceivePlacedStack(EnemyMovesHeavyLandingKey, HeavyLandingOnABossPercent, HeavyLandingOnABossSeconds,
										   /*Cap=*/1, UCataclysmAbilitySystemComponent::EPlacedStackKind::DamageTaken);
			}
		}
		else if (Move.WentCm >= HeavyLandingMetres * EnemyMovesCmPerMetre - Tolerance)
		{
			// DESIGNED, AS A SKILL'S STATED KNOCKDOWN IS: the damage threshold is not asked, and the five seconds that a stun,
			// a knockdown, a fear and Madness share is.
			UCataclysmSkillEffects::ApplyKnockdown(MoverActor, Enemy, KnockdownSeconds, /*DamageDealt=*/0.0f,
												   /*bKnockdownIsDesigned=*/true);
		}
	}
}
