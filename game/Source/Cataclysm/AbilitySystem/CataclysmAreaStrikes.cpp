// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmAreaStrikes.h"

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmEnemyMoves.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmMawPrey.h"
#include "AbilitySystem/CataclysmNeighbours.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmSkillVisualRows.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "AbilitySystem/CataclysmStrikeEffect.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "Character/CataclysmCharacterBase.h"
#include "Engine/World.h"
#include "GameplayTagContainer.h"

const TCHAR* UCataclysmAreaStrikes::CollapseMorePerFervourStat = TEXT("area_skill_more_per_fervour_of_a_full_bar");
const TCHAR* UCataclysmAreaStrikes::KeepsDrawingStat = TEXT("area_skills_keep_drawing_metres_per_second");
const TCHAR* UCataclysmAreaStrikes::SecondCentreMetresStat = TEXT("area_skills_second_centre_within_metres");
const TCHAR* UCataclysmAreaStrikes::HalfAsWideStat = TEXT("area_skills_half_as_wide");
const TCHAR* UCataclysmAreaStrikes::CirclesYouPercentStat = TEXT("aimed_area_skills_circle_you_percent");
const TCHAR* UCataclysmAreaStrikes::StandingDrawsStat = TEXT("standing_still_draws_metres_per_second");

namespace
{
	constexpr float AreaStrikesCmPerMetre = 100.0f;

	/** How long Fixed Star's ground outlasts the step that keeps it, which runs every quarter of a second. */
	constexpr float AreaStrikesStandingSeconds = 0.6f;
}

TArray<AActor*> FCataclysmStrikeReach::EnemiesAt(AActor* Striker, float Times) const
{
	const UWorld* World = Striker ? Striker->GetWorld() : nullptr;
	if (!World || ReachCm <= 0.0f)
	{
		return TArray<AActor*>();
	}
	return Degrees >= 360.0f && !bToTheBodyEdge
		? UCataclysmTargeting::FindEnemiesInSphere(World, Striker, Centre, ReachCm * Times)
		: UCataclysmTargeting::FindEnemiesInCone(World, Striker, Centre, Facing, ReachCm * Times, Degrees, /*MaxTargets=*/0,
												 bToTheBodyEdge);
}

float UCataclysmAreaStrikes::StatOf(const AActor* Striker, const TCHAR* Stat, const FGameplayTagContainer& Tags)
{
	const UCataclysmAbilitySystemComponent* System =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Striker));
	return System ? FMath::Max(0.0f, System->StatForSkill(FName(Stat), Tags, 0.0f)) : 0.0f;
}

FVector UCataclysmAreaStrikes::Gather(AActor* Striker, const FCataclysmStrikeReach& Reach, bool bCollapses, bool bHalfAsWide,
									  FName DamageType)
{
	if (!IsValid(Striker) || (!bCollapses && !bHalfAsWide))
	{
		return Reach.Centre;
	}

	// THE WIDTH THE SKILL HAD BEFORE IT WAS HALVED is what "twice as wide" doubles, by the owner's page.
	const float ItsOwnWidth = bHalfAsWide ? 1.0f / HalfWidth : 1.0f;
	const float Times = bCollapses ? ItsOwnWidth * CollapseWidth : ItsOwnWidth;
	const TArray<AActor*> Found = Reach.EnemiesAt(Striker, Times);
	bool bPulled = bCollapses;

	// "AN AREA SKILL THAT PULLS BEFORE IT STRIKES THEN STRIKES THERE": Heaviest Body, when the pull catches another enemy too.
	const AActor* const Heaviest = UCataclysmEnemyMoves::HeaviestNear(Striker, Reach.Centre);
	const bool bToTheHeaviest = Heaviest
		&& Found.ContainsByPredicate([Heaviest](const AActor* Each) { return IsValid(Each) && Each != Heaviest; });
	const FVector Centre = bToTheHeaviest ? Heaviest->GetActorLocation() : Reach.Centre;

	// "EARLIER PULLS AND PUSHES DO NOT SHORTEN THIS PULL, AND IT DOES NOT SHORTEN LATER ONES", and it is one a skill makes
	// before it strikes, which Inversion leaves a pull. THE NEAREST FIRST, as `Found` is, so none is stopped by one behind it.
	FCataclysmPullRules Rules;
	Rules.bOutsideTheHalving = true;
	Rules.bStaysAPull = true;
	Rules.bCatchesOthers = Found.Num() > 1;
	for (AActor* Each : Found)
	{
		if (!IsValid(Each) || UCataclysmSkillEffects::IsDead(Each))
		{
			continue;
		}
		float DistanceCm = 0.0f;
		if (!bCollapses)
		{
			// ONLY FROM THE PART IT GAVE UP, and only as far as just inside what is left.
			const float BodyCm = Reach.bToTheBodyEdge ? UCataclysmTargeting::BodyRadiusOf(Each) : 0.0f;
			DistanceCm = static_cast<float>(FVector::Dist2D(Each->GetActorLocation(), Centre)) - BodyCm
				- FMath::Max(0.0f, Reach.ReachCm - InsideTheEdgeCm);
			if (DistanceCm <= InsideTheEdgeCm)
			{
				continue;
			}
		}
		UCataclysmSkillEffects::ApplyPullFrom(Striker, Each, Reach.Centre, DistanceCm, Rules);
		bPulled = true;
	}
	// AND THE PULL IS SEEN WHERE IT DRAWS THEM TO, as wide as it draws from (2026-12-23). ALWAYS A WHOLE CIRCLE, a sweep's too
	// (`docs/Skill_Looks.md`). Collapsing Star's always, because it spends a whole bar.
	if (bPulled)
	{
		FCataclysmSkillVisuals::PlayForADevice(Striker, ECataclysmVisualMoment::DevicePulls, Centre, Centre, Reach.ReachCm * Times, 1.0f, nullptr,
											   DamageType);
	}
	return Centre;
}

AActor* UCataclysmAreaStrikes::MostCrowdedNear(const AActor* Striker, const FVector& Centre, float Metres)
{
	const UWorld* World = Striker ? Striker->GetWorld() : nullptr;
	if (!World || Metres <= 0.0f)
	{
		return nullptr;
	}
	// REAL ENEMIES ONLY, A Crowd of One left out: its sentence names Binary among the nodes that count real ones. ONE WITH
	// NOBODY BESIDE IT IS CHOSEN when none has more: "on a Boss alone both strikes reach the same enemies" (the owner's page).
	// The search lists the nearest first, so of equals the nearest is kept.
	AActor* Chosen = nullptr;
	int32 Most = 0;
	for (AActor* Each : UCataclysmTargeting::FindEnemiesInSphere(World, Striker, Centre, Metres * AreaStrikesCmPerMetre))
	{
		const int32 Near = UCataclysmNeighbours::RealCount(Striker, Each);
		if (!Chosen || Near > Most)
		{
			Chosen = Each;
			Most = Near;
		}
	}
	return Chosen;
}

void UCataclysmAreaStrikes::KeepDrawing(AActor* Striker, const FCataclysmStrikeReach& Reach, float MetresPerSecond)
{
	// DRAWN ON THE FLOOR WHEN IT IS ROUND, as a Gravity Well's ground is. A sweep's is a wedge, which has no drawing of its own
	// but the one for ground that hurts the player.
	ACataclysmGroundZone::SpawnPull(Striker, Reach.Centre, Reach.ReachCm, KeepsDrawingSeconds,
									MetresPerSecond * AreaStrikesCmPerMetre, /*bSeen=*/Reach.Degrees >= 360.0f, Reach.Facing,
									Reach.Degrees);
}

void UCataclysmAreaStrikes::StandingStillDraws(ACataclysmCharacterBase* Player)
{
	UCataclysmAbilitySystemComponent* Mine =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Player));
	if (!Mine)
	{
		return;
	}
	ACataclysmGroundZone* const Drawing = Mine->EnemyMoves.StandingPull.Get();
	const float MetresPerSecond = StatOf(Player, StandingDrawsStat, FGameplayTagContainer());
	const bool bStands = MetresPerSecond > 0.0f && !Mine->IsMoving() && Mine->SecondsSinceMoved() >= 0.0f
		&& !UCataclysmSkillEffects::IsDead(Player);
	if (!bStands)
	{
		if (Drawing)
		{
			Drawing->Destroy();
		}
		return;
	}
	// STILL WHERE IT WAS LAID, IT IS KEPT; a player carried elsewhere while standing gets another.
	if (Drawing && FVector::Dist2D(Drawing->GetActorLocation(), Player->GetActorLocation()) <= 1.0)
	{
		Drawing->SetLifeSpan(AreaStrikesStandingSeconds);
		return;
	}
	if (Drawing)
	{
		Drawing->Destroy();
	}
	// NOT DRAWN ON THE FLOOR: it goes wherever its holder stands.
	Mine->EnemyMoves.StandingPull = ACataclysmGroundZone::SpawnPull(
		Player, Player->GetActorLocation(), StandingDrawsWithinMetres * AreaStrikesCmPerMetre, AreaStrikesStandingSeconds,
		MetresPerSecond * AreaStrikesCmPerMetre, /*bSeen=*/false);
}

FCataclysmAreaStrike::FCataclysmAreaStrike(UCataclysmSkillTemplate& InSkill, const TOptional<FCataclysmStruckArea>& Area,
										   float InPercent, int32 InMostEnemies, TOptional<bool> bAnArea)
	: Skill(InSkill)
	, AreaBefore(InSkill.StrikingArea)
	, Struck(Area)
	, MoreBefore(InSkill.LastNextUseMoreMultiplier)
	, Percent(InPercent)
	, MostEnemies(InMostEnemies)
{
	Skill.StrikingArea = Area;
	bActs = Area.IsSet() && !Area->Centres.IsEmpty() && Area->RadiusCm > 0.0f && !Skill.bStrikesTheSecondCentre
		&& bAnArea.Get(Skill.StrikesAnArea());
	if (!bActs)
	{
		return;
	}
	Shape.Centre = Area->Centres[0];
	Shape.ReachCm = Area->RadiusCm;
	Skill.PlacesKeptForAnotherCentre = 0;
	AActor* const Striker = Skill.Avatar();
	if (UCataclysmAreaStrikes::StatOf(Striker, UCataclysmAreaStrikes::HalfAsWideStat, Skill.SkillTags) > 0.0f)
	{
		Skill.LastNextUseMoreMultiplier *= UCataclysmAreaStrikes::HalfWidthDamage;
	}

	// BINARY. CHOSEN BEFORE THE FIRST BLOW, because with a second strike the first deals less too. FROM THE CENTRE WHERE IT
	// ARRIVES for a move that strikes at both its ends.
	const float WithinMetres =
		UCataclysmAreaStrikes::StatOf(Striker, UCataclysmAreaStrikes::SecondCentreMetresStat, Skill.SkillTags);
	if (WithinMetres > 0.0f)
	{
		if (AActor* const Crowded = UCataclysmAreaStrikes::MostCrowdedNear(Striker, Area->Centres.Last(), WithinMetres))
		{
			bHasSecond = true;
			Second = Crowded;
			SecondStoodAt = Crowded->GetActorLocation();
			Skill.LastNextUseMoreMultiplier *= UCataclysmAreaStrikes::DamageKeptAtTwoCentres;
			// THE TWO STRIKE IN ONE FRAME, SO THEY SHARE THE PLACES ON STRUCK ENEMIES: six each when both need them, or what the
			// other leaves (ruled 2026-12-23). Counted before the first blow, because either may be drawn first.
			const auto PlacesAt = [Striker, this](const FVector& Centre)
			{
				return UCataclysmTargeting::FindEnemiesInSphere(Striker->GetWorld(), Striker, Centre, Struck->RadiusCm).Num();
			};
			int32 AtTheFirst = 0;
			for (const FVector& Centre : Area->Centres)
			{
				AtTheFirst += PlacesAt(Centre);
			}
			PlacesForTheFirst = FMath::Min(AtTheFirst, CataclysmSkillVisualRows::StruckAtOnce / 2);
			PlacesForTheSecond = FMath::Min(PlacesAt(SecondStoodAt), CataclysmSkillVisualRows::StruckAtOnce / 2);
			Skill.PlacesKeptForAnotherCentre = PlacesForTheSecond;
			Skill.PlacesKeptAtSeconds = Striker->GetWorld()->GetTimeSeconds();
		}
	}
}

FCataclysmAreaStrike::~FCataclysmAreaStrike()
{
	if (bHasSecond)
	{
		Skill.PlacesKeptForAnotherCentre = PlacesForTheFirst;
		StrikeTheSecondCentre();
		Skill.PlacesKeptForAnotherCentre = PlacesForTheSecond;
	}
	Skill.LastNextUseMoreMultiplier = MoreBefore;
	Skill.StrikingArea = AreaBefore;
	if (!bActs)
	{
		return;
	}

	AActor* const Striker = Skill.Avatar();
	if (!IsValid(Striker))
	{
		return;
	}
	const float MetresPerSecond =
		UCataclysmAreaStrikes::StatOf(Striker, UCataclysmAreaStrikes::KeepsDrawingStat, Skill.SkillTags);
	if (MetresPerSecond > 0.0f)
	{
		for (const FVector& Centre : Struck->Centres)
		{
			FCataclysmStrikeReach Here = Shape;
			Here.Centre = Centre;
			UCataclysmAreaStrikes::KeepDrawing(Striker, Here, MetresPerSecond);
		}
		if (bHasSecond)
		{
			// ALL ROUND THE ENEMY, whatever the first was.
			FCataclysmStrikeReach There;
			There.Centre = SecondStoodAt;
			There.ReachCm = Shape.ReachCm;
			UCataclysmAreaStrikes::KeepDrawing(Striker, There, MetresPerSecond);
		}
	}
	// AND MOUTH IN THE GROUND OF THE MAW'S TREE, at each place struck (2026-12-22).
	TArray<FVector> Mouths(Struck->Centres);
	if (bHasSecond)
	{
		Mouths.Add(SecondStoodAt);
	}
	UCataclysmMawPrey::OpenMouths(Striker, Mouths, Skill.SkillTags);
	Skill.BeginToCircle(*Struck, Percent, MostEnemies);
}

void FCataclysmAreaStrike::Sweeps(const FVector& Facing, float Degrees)
{
	Shape.Facing = Facing;
	Shape.Degrees = Degrees;
}

void FCataclysmAreaStrike::StrikeTheSecondCentre()
{
	AActor* const Striker = Skill.Avatar();
	UWorld* const World = Skill.GetWorld();
	if (!IsValid(Striker) || !World)
	{
		return;
	}
	// WHERE THAT ENEMY STANDS NOW, which the first strike may have moved, or where it stood when that strike killed it.
	if (AActor* const There = Second.Get(); There && !UCataclysmSkillEffects::IsDead(There))
	{
		SecondStoodAt = There->GetActorLocation();
	}
	const TOptional<FCataclysmStruckArea> Area(FCataclysmStruckArea(SecondStoodAt, Struck->RadiusCm));
	TGuardValue<bool> OnlyOnce(Skill.bStrikesTheSecondCentre, true);
	Skill.StrikeRoundAPoint(*Area, Percent, MostEnemies, MayNotStrike);
}

FCataclysmShotsBurst::FCataclysmShotsBurst(ACataclysmProjectile& InShot, AActor* Firer, float RadiusCm)
	: Where(InShot.GetActorLocation())
	, More(InShot.SpentMoreMultiplier)
{
	if (!InShot.bStrikesAnArea)
	{
		return;
	}
	FCataclysmStrikeReach Reach;
	Reach.Centre = Where;
	Reach.ReachCm = RadiusCm;
	const UCataclysmSkillTemplate* const FiredBy = Cast<const UCataclysmSkillTemplate>(InShot.FiringSkill.Get());
	Where = UCataclysmAreaStrikes::Gather(Firer, Reach, InShot.bMakesTheCollapse, InShot.bHalfAsWide,
										  FiredBy ? FiredBy->TypeItsEffectsAreDrawnAs() : NAME_None);
	InShot.bMakesTheCollapse = false;

	// THE SHOT HOLDS THE SKILL IT WAS FIRED BY AS ONE NOBODY CHANGES; a strike of that skill is made here in its name.
	Skill = const_cast<UCataclysmSkillTemplate*>(Cast<const UCataclysmSkillTemplate>(InShot.FiringSkill.Get()));
	if (!Skill)
	{
		More *= InShot.bHalfAsWide ? UCataclysmAreaStrikes::HalfWidthDamage : 1.0f;
		return;
	}
	// ALL OF WHAT ITS USE HELD FIRST, when the skill is on a later use by now. See the header.
	AsItsOwnUse = MakeUnique<FCataclysmAsAnEarlierUse>(Skill, InShot.FiguresItCarries());
	UseBefore = Skill->UseNumber;
	IncreaseBefore = Skill->LastNextUseIncreasePercent;
	MoreBefore = Skill->LastNextUseMoreMultiplier;
	Skill->UseNumber = InShot.UseNumberItCarries();
	Skill->LastNextUseIncreasePercent = InShot.SpentIncreasePercent;
	Skill->LastNextUseMoreMultiplier = InShot.SpentMoreMultiplier;
	Strike.Emplace(*Skill, TOptional<FCataclysmStruckArea>(FCataclysmStruckArea(Where, RadiusCm)), InShot.DamagePercent,
				   /*InMostEnemies=*/0, TOptional<bool>(true));
	// WHOM THE BURST ITSELF MAY NOT STRIKE, asked as it stood before the burst; and whom it does is kept in the use's record.
	const TSet<TWeakObjectPtr<AActor>> StruckBefore = InShot.StruckWhereItStopped;
	Strike->MayNotStrike = [&InShot, StruckBefore](AActor* Each)
	{
		if (StruckBefore.Contains(Each) || InShot.StruckOnAGlance.Contains(Each) || InShot.NeverStrikes.Contains(Each)
			|| InShot.PassesOver(Each) || InShot.WasLandedOnByAnotherOfItsUse(Each))
		{
			return true;
		}
		InShot.StruckWhereItStopped.Add(Each);
		if (InShot.LandedOnInItsUse.IsValid() && !InShot.LandedOnInItsUse->Contains(Each))
		{
			InShot.LandedOnInItsUse->Add(Each, InShot.NumberInItsUse);
		}
		return false;
	};
	More = Skill->LastNextUseMoreMultiplier;
}

FCataclysmShotsBurst::~FCataclysmShotsBurst()
{
	Strike.Reset();
	if (Skill)
	{
		Skill->UseNumber = UseBefore;
		Skill->LastNextUseIncreasePercent = IncreaseBefore;
		Skill->LastNextUseMoreMultiplier = MoreBefore;
	}
}
