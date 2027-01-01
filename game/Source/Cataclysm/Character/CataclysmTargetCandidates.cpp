// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmTargetCandidates.h"
// For a minion type row's threat of nought, which no creature's search seeks. Issue #2553.
#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmMadness.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystemComponent.h"
#include "Character/CataclysmCharacterBase.h"
#include "Character/CataclysmPlayerCharacter.h"
// For Death's Shadow Step on a wearer that is not a creature, issue #2899.
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmEnemyModifiers.h"
#include "Components/CapsuleComponent.h"
#include "Dungeon/CataclysmSupplyWagon.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "ProfilingDebugging/CsvProfiler.h"

// THE CATEGORY THE THINKING IS RECORDED UNDER, defined in
// CataclysmEnemyController.cpp, so that a capture shows the rebuilds beside the
// thinking passes and the time they took.
CSV_DECLARE_CATEGORY_EXTERN(CataclysmAI);

namespace
{
	/**
	 * Whether a candidate is a minion whose type row states a threat of nought, which no creature's search seeks.
	 * The owner's decision of 2026-11-01, issue #2553: "Nearest; threat 0 untargeted".
	 *
	 * NAMED AT LENGTH ON PURPOSE. Unreal builds this module as a unity build, where an anonymous namespace is shared
	 * by every file in the unit; `CapsuleReachesInto` below records a collision that cost a runner build.
	 */
	bool MinionWhoseRowDrawsNoAttention(const ACataclysmCharacterBase* Candidate)
	{
		const ACataclysmMinion* AsMinion = Cast<ACataclysmMinion>(Candidate);
		return AsMinion && AsMinion->bDrawsNoAttention;
	}

	/**
	 * Whether a candidate is a player Thin Air hides now from a searcher `DistanceSquared` away
	 * (`UCataclysmAbilitySystemComponent::IsHiddenByThinAirFrom`): the Saboteur's Thin Air, as the rework of 2026-12-02
	 * made it, hiding a moving player from a searcher more than 10 metres away. PLAYERS ONLY, AND ASKED LAST: this is
	 * the search every creature runs on its think (#1547), and a stat lookup is dearer than the distance, capsule and
	 * hostility tests before it.
	 */
	bool PlayerCandidateHiddenByThinAir(const ACataclysmCharacterBase* Candidate, double DistanceSquared)
	{
		if (!Cast<ACataclysmPlayerCharacter>(Candidate))
		{
			return false;
		}
		const UCataclysmAbilitySystemComponent* Its =
			Cast<const UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Candidate));
		return Its && Its->IsHiddenByThinAirFrom(DistanceSquared);
	}

	/**
	 * Whether a candidate that is not a creature is one Death's Shadow Step hides from creatures' sight now
	 * (`UCataclysmEnemyModifiers::IsHiddenByShadowStep`): a player wearing it, lent by Wearer of the Dead, who has not
	 * attacked in the last second. Issue #2899 (2026-11-26), on Thin Air's path, which the issue names as the nearest.
	 * NOT A CREATURE: a creature Shadow Step hides is hidden from drawing, and what may target it is as it was.
	 */
	bool CandidateHiddenByShadowStep(const ACataclysmCharacterBase* Candidate)
	{
		return !Cast<ACataclysmEnemyCharacter>(Candidate) && UCataclysmEnemyModifiers::IsHiddenByShadowStep(Candidate);
	}
}

UCataclysmTargetCandidates* UCataclysmTargetCandidates::In(const UWorld* World)
{
	return World ? World->GetSubsystem<UCataclysmTargetCandidates>() : nullptr;
}

void UCataclysmTargetCandidates::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// A SPAWN MARKS THE LISTS OUT OF DATE, AND THAT IS ALL IT DOES. Nothing is
	// added here: the next search rebuilds the lists by asking the world, so there
	// is one way a character gets into them.
	//
	// A DESTRUCTION MARKS NOTHING. See the class comment: the entry of a destroyed
	// character reads as nothing, so removing a body costs no rebuild.
	if (UWorld* World = GetWorld())
	{
		SpawnedHandle = World->AddOnActorSpawnedHandler(
			FOnActorSpawned::FDelegate::CreateUObject(
				this, &UCataclysmTargetCandidates::NoteCharacterSpawned));
	}
}

void UCataclysmTargetCandidates::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->RemoveOnActorSpawnedHandler(SpawnedHandle);
	}

	Sides.Reset();
	WatchedAbilitySystems.Reset();

	Super::Deinitialize();
}

void UCataclysmTargetCandidates::NoteCharacterSpawned(AActor* Actor)
{
	// ONLY A CHARACTER IS LISTED, so only a character's spawn can make the lists
	// wrong. A Horde fight spawns projectiles, burning ground and loot all the
	// time, and none of those should cost a rebuild.
	if (Cast<ACataclysmCharacterBase>(Actor))
	{
		++Changes;
	}
}

void UCataclysmTargetCandidates::NoteMadnessChanged(const FGameplayTag Tag, int32 NewCount)
{
	++Changes;
}

void UCataclysmTargetCandidates::WatchForMadnessOn(ACataclysmCharacterBase* Character,
												   const FGameplayTag& Madness)
{
	UAbilitySystemComponent* AbilitySystem = UCataclysmTargeting::AbilitySystemOf(Character);
	if (!AbilitySystem || !Madness.IsValid())
	{
		return;
	}

	// ONCE PER ABILITY SYSTEM, WHICH IS NOT ONCE PER CHARACTER. A player
	// character's ability system lives on the player state and is found through
	// the character, so the character is listed before the state exists and is
	// watched from the first rebuild after it does.
	bool bAlreadyWatched = false;
	WatchedAbilitySystems.Add(FObjectKey(AbilitySystem), &bAlreadyWatched);
	if (!bAlreadyWatched)
	{
		AbilitySystem->RegisterGameplayTagEvent(Madness, EGameplayTagEventType::NewOrRemoved)
			.AddUObject(this, &UCataclysmTargetCandidates::NoteMadnessChanged);
	}
}

void UCataclysmTargetCandidates::BuildTheListsIfStale()
{
	UWorld* World = GetWorld();
	const double Seconds = World ? World->GetTimeSeconds() : 0.0;
	if (BuiltOnFrame == GFrameCounter && BuiltAtSeconds == Seconds
		&& BuiltAtChanges == Changes)
	{
		return;
	}

	BuiltOnFrame = GFrameCounter;
	BuiltAtSeconds = Seconds;
	BuiltAtChanges = Changes;
	++ListsBuilt;
	CSV_CUSTOM_STAT(CataclysmAI, TargetListRebuilds, 1, ECsvCustomStatOp::Accumulate);

	// EMPTIED RATHER THAN THROWN AWAY, so a side keeps its place and its memory
	// from one frame to the next.
	for (FCataclysmSideCandidates& List : Sides)
	{
		List.Everyone.Reset();
		List.Maddened.Reset();
	}

	if (!World)
	{
		return;
	}

	const FGameplayTag Madness = UCataclysmTeams::MadnessTag();
	for (TActorIterator<ACataclysmCharacterBase> It(World); It; ++It)
	{
		ACataclysmCharacterBase* Character = *It;
		if (!IsValid(Character))
		{
			continue;
		}

		// THE SAME QUESTION `AttitudeBetween` ASKS, owner chain and all, so a
		// minion or a thrall is listed on the side the attitude test will put it.
		const FGenericTeamId Side = UCataclysmTeams::TeamOf(Character);
		FCataclysmSideCandidates* List = Sides.FindByPredicate(
			[Side](const FCataclysmSideCandidates& Each) { return Each.Side == Side; });
		if (!List)
		{
			List = &Sides.AddDefaulted_GetRef();
			List->Side = Side;
		}

		List->Everyone.Add(Character);
		if (UCataclysmTeams::IsMaddened(Character))
		{
			List->Maddened.Add(Character);
		}

		WatchForMadnessOn(Character, Madness);
	}
}

bool UCataclysmTargetCandidates::CapsuleReachesInto(const ACataclysmCharacterBase* Character,
													const FVector& Origin, float RadiusCm)
{
	// A CHARACTER WITH ITS COLLISION OFF WAS NEVER FOUND, which is how a creature
	// that has died is kept out of every search even before its body is removed.
	const UCapsuleComponent* Capsule = Character->GetCapsuleComponent();
	if (!Capsule || !Character->GetActorEnableCollision()
		|| !Capsule->IsQueryCollisionEnabled()
		|| Capsule->GetCollisionObjectType() != ECC_Pawn)
	{
		return false;
	}

	// ANY PART OF IT INSIDE, NOT ONLY ITS CENTRE. A capsule is every point within
	// its radius of the line between its two end centres, so it reaches into the
	// sphere when that line comes within the two radii of the sphere's centre.
	//
	// NOT CALLED `CapsuleRadius`, AND IT IS NOT A STYLE CHOICE.
	// `CataclysmPlayerCharacter.cpp` holds a `CapsuleRadius` of 42 in an
	// anonymous namespace. Unreal compiles this module as a UNITY BUILD --
	// several source files concatenated into one translation unit -- and an
	// anonymous namespace is file scope to the compiler but MODULE scope
	// inside that unit. So the constant is visible here, this local hides it,
	// and the build treats that warning as an error.
	//
	// A LOCAL BUILD CANNOT SEE IT WHILE YOU ARE EDITING THIS FILE, and the
	// build log says why: "Using 'git status' to determine working set for
	// adaptive non-unity build". A file you have modified is compiled ON ITS
	// OWN, where nothing else declares the same names. Every local build on
	// the change that hit this passed; the runner, building a clean tree,
	// refused.
	//
	// NO MECHANISM IS OFFERED FOR WHY THESE TWO FILES MET. Both declarations
	// are older than the change that exposed the collision, and issue #1469
	// carries its own correction withdrawing exactly that kind of causal
	// claim: pulling a modified file out of the unity set also repacks the
	// blocks, so a build log cannot tell the two stories apart. That issue
	// records this collision ONCE before, between two constants rather than
	// between a constant and a local.
	//
	// `RadiusCm` BELOW IS THE SPHERE'S AND THIS IS THE BODY'S, which is what
	// the two names are for.
	const float BodyRadiusCm = Capsule->GetScaledCapsuleRadius();
	const float HalfLine =
		FMath::Max(0.0f, Capsule->GetScaledCapsuleHalfHeight() - BodyRadiusCm);
	const FVector Centre = Capsule->GetComponentLocation();
	const FVector Along = Capsule->GetUpVector() * HalfLine;
	const FVector Closest =
		FMath::ClosestPointOnSegment(Origin, Centre - Along, Centre + Along);

	return FVector::DistSquared(Origin, Closest)
		<= FMath::Square(static_cast<double>(RadiusCm) + BodyRadiusCm);
}

void UCataclysmTargetCandidates::HostileDistancesWithinMetres(
	const ACataclysmCharacterBase* Searcher, const FVector& Origin, float Metres,
	TArray<float>& OutMetres)
{
	// THE ONE WALK, ASKED FOR DISTANCES ALONE. Issue #1515 added a second
	// entry point that also wants the actors; both call `WalkHostilesWithin`
	// below so there is one definition of "which characters are near this one".
	WalkHostilesWithin(Searcher, Origin, Metres, OutMetres, nullptr);
}

void UCataclysmTargetCandidates::HostileActorsWithinMetres(
	const ACataclysmCharacterBase* Searcher, const FVector& Origin, float Metres,
	TArray<float>& OutMetres, TArray<ACataclysmCharacterBase*>& OutActors)
{
	WalkHostilesWithin(Searcher, Origin, Metres, OutMetres, &OutActors);
}

void UCataclysmTargetCandidates::WalkHostilesWithin(
	const ACataclysmCharacterBase* Searcher, const FVector& Origin, float Metres,
	TArray<float>& OutMetres, TArray<ACataclysmCharacterBase*>* OutActors)
{
	OutMetres.Reset();
	if (OutActors)
	{
		OutActors->Reset();
	}
	LookedAt = 0;
	if (!Searcher || Metres <= 0.0f)
	{
		return;
	}

	BuildTheListsIfStale();

	// THE SAME ARITHMETIC AS `UCataclysmTargeting::MetresBetween`, on a location
	// rather than an actor: centimetres apart divided by a hundred. Compared
	// squared so the walk needs no square roots, and converted only for the few
	// that are inside.
	const double LimitSquared = static_cast<double>(Metres) * 100.0
		* static_cast<double>(Metres) * 100.0;

	const auto LookAt = [&](const TArray<TWeakObjectPtr<ACataclysmCharacterBase>>& Entries)
	{
		for (const TWeakObjectPtr<ACataclysmCharacterBase>& Entry : Entries)
		{
			++LookedAt;

			// A DESTROYED CHARACTER READS AS NOTHING, as it does for the search
			// below, which is why removing one needs no rebuild.
			ACataclysmCharacterBase* Candidate = Entry.Get();
			if (!Candidate || Candidate == Searcher)
			{
				continue;
			}

			// CHEAPEST FIRST, for the reason `NearestHostile` gives: the distance
			// is arithmetic, and the hostility test reads ability systems and
			// walks owner chains, so it is asked only of a candidate already
			// known to be inside the radius.
			const double DistanceSquared =
				FVector::DistSquared(Candidate->GetActorLocation(), Origin);
			if (DistanceSquared > LimitSquared
				|| !UCataclysmTargeting::IsHostileTo(Candidate, Searcher))
			{
				continue;
			}

			OutMetres.Add(static_cast<float>(FMath::Sqrt(DistanceSquared) / 100.0));

			// THE ACTOR TOO, WHEN THE CALLER ASKED FOR IT. Issue #1515.
			// `Ravager_keystone_c_kC` Grinding Halt counts only the CRIPPLED
			// enemies near a character, and a distance cannot be tested for a
			// gameplay tag -- the caller needs the body to ask about.
			//
			// THE TWO LISTS RUN IN STEP, entry for entry, so a caller that
			// wants both can pair them by index.
			if (OutActors)
			{
				OutActors->Add(Candidate);
			}
		}
	};

	// READ LIVE, NOT FROM THE LISTS, for the reason the search below gives: the
	// searcher's own Madness and side decide which lists it looks at, and a stale
	// answer here would hide a whole side.
	const bool bMaddened = UCataclysmTeams::IsMaddened(Searcher);
	const FGenericTeamId Mine = UCataclysmTeams::TeamOf(Searcher);

	for (const FCataclysmSideCandidates& List : Sides)
	{
		const bool bWholeList =
			bMaddened || Mine == FGenericTeamId::NoTeam || List.Side != Mine;
		LookAt(bWholeList ? List.Everyone : List.Maddened);
	}
}

namespace
{
	bool IsABossSearching(const ACataclysmCharacterBase* Searcher)
	{
		const ACataclysmEnemyCharacter* Creature = Cast<ACataclysmEnemyCharacter>(Searcher);
		return Creature && Creature->IsBoss();
	}

	/** The enemy Blood Bond has bound to the player. */
	bool IsBloodBondedSearching(const ACataclysmCharacterBase* Searcher)
	{
		const ACataclysmEnemyCharacter* Creature = Cast<ACataclysmEnemyCharacter>(Searcher);
		return Creature && Creature->bBloodBonded;
	}
}

bool UCataclysmTargetCandidates::MayChoose(const ACataclysmCharacterBase* Searcher, ACataclysmCharacterBase* Candidate,
										   double DistanceSquared)
{
	// A MINION WHOSE ROW STATES A THREAT OF NOUGHT IS PASSED OVER, as if it were not there: the owner's decision of
	// 2026-11-01, issue #2553, "Nearest; threat 0 untargeted". A cast and a flag, so it is asked before the hostility
	// test. A threat above nought weighs nothing here; only Behind the Veil reads it.
	return !MinionWhoseRowDrawsNoAttention(Candidate)
		&& UCataclysmTargeting::IsHostileTo(Candidate, Searcher)
		// AND A PLAYER THIN AIR HIDES FROM THIS FAR, as if it were not there (2026-11-25; from beyond 10 metres since the
		// Saboteur rework of 2026-12-02): the creature takes the next nearest.
		&& !PlayerCandidateHiddenByThinAir(Candidate, DistanceSquared)
		// AND ONE DEATH'S SHADOW STEP HIDES, the same way (issue #2899).
		&& !CandidateHiddenByShadowStep(Candidate)
		// AND A THRALL ITS OLD PACK STILL COUNTS ONE OF THEIRS, for a monster of that pack (Subjugate's skill enchantment,
		// DEM-STF-U-5, 2026-12-19). A taunt, asked before this search, still outranks it.
		&& !ACataclysmEnemyCharacter::OldPackPassesOver(Searcher, Candidate)
		// AND THE CHARACTER WHOSE DOING ITS MADNESS IS, for an enemy that leaves it alone (Not You, 2026-12-22).
		&& !UCataclysmMadness::PassesOver(Searcher, Candidate)
		// AND SUPPLY LINES' WAGON, FOR A BOSS: a boss fights whoever came to fight it. The coordinating session, 2026-12-23.
		// AND FOR THE ENEMY BLOOD BOND BINDS, which nobody can stop. The owner, 2026-12-27: "the Blood Bonded elite shouldn't
		// target it".
		&& !(Candidate->IsA<ACataclysmSupplyWagonCharacter>()
			 && (IsABossSearching(Searcher) || IsBloodBondedSearching(Searcher)));
}

AActor* UCataclysmTargetCandidates::NearestHostile(const ACataclysmCharacterBase* Searcher,
												   const FVector& Origin, float RadiusCm,
												   const TFunction<bool(const ACataclysmCharacterBase&)>& IsSeen,
												   const FVector* NearestTo)
{
	LookedAt = 0;
	if (!Searcher || RadiusCm <= 0.0f)
	{
		return nullptr;
	}

	BuildTheListsIfStale();

	ACataclysmCharacterBase* Nearest = nullptr;
	double NearestDistanceSquared = TNumericLimits<double>::Max();
	const FVector MeasuredFrom = NearestTo ? *NearestTo : Origin;

	const auto LookAt = [&](const TArray<TWeakObjectPtr<ACataclysmCharacterBase>>& Entries)
	{
		for (const TWeakObjectPtr<ACataclysmCharacterBase>& Entry : Entries)
		{
			++LookedAt;

			// A DESTROYED CHARACTER READS AS NOTHING HERE, which is why removing
			// one needs no rebuild.
			ACataclysmCharacterBase* Candidate = Entry.Get();
			if (!Candidate || Candidate == Searcher)
			{
				continue;
			}

			// CHEAPEST FIRST. A distance is arithmetic and so is a capsule; the
			// hostility test reads ability systems and walks owner chains, so it
			// is asked only of a candidate that would be nearer than the best so
			// far. `MayChoose` is the hostility and everything that hides one.
			const double DistanceSquared =
				FVector::DistSquared(Candidate->GetActorLocation(), MeasuredFrom);
			if (DistanceSquared >= NearestDistanceSquared
				|| !CapsuleReachesInto(Candidate, Origin, RadiusCm)
				|| !MayChoose(Searcher, Candidate, DistanceSquared)
				|| (IsSeen && !IsSeen(*Candidate)))
			{
				continue;
			}

			Nearest = Candidate;
			NearestDistanceSquared = DistanceSquared;
		}
	};

	// READ LIVE, NOT FROM THE LISTS. The searcher's own Madness and side decide
	// which lists it looks at, and a stale answer here would hide a whole side.
	const bool bMaddened = UCataclysmTeams::IsMaddened(Searcher);
	const FGenericTeamId Mine = UCataclysmTeams::TeamOf(Searcher);

	for (const FCataclysmSideCandidates& List : Sides)
	{
		// EVERYONE ON ANOTHER SIDE, AND EVERYONE WHEN EITHER HAS NO SIDE OR THE
		// SEARCHER IS MADDENED. On its own side, only the maddened: Madness makes
		// a pair hostile whichever of the two carries it.
		const bool bWholeList =
			bMaddened || Mine == FGenericTeamId::NoTeam || List.Side != Mine;
		LookAt(bWholeList ? List.Everyone : List.Maddened);
	}

	return Nearest;
}
