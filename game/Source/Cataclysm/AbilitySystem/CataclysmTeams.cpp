// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmNamedTag.h"
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmMadness.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "GameFramework/Actor.h"

FGenericTeamId UCataclysmTeams::TeamOf(const AActor* Actor)
{
	// The actor first, then whatever owns it, and so on. A player character
	// answers on the first step; a patch of burning ground answers on the
	// second, through the character whose skill left it.
	for (const AActor* At = Actor; At; At = At->GetOwner())
	{
		const FGenericTeamId Id = FGenericTeamId::GetTeamIdentifier(At);
		if (Id != FGenericTeamId::NoTeam)
		{
			return Id;
		}
	}

	return FGenericTeamId::NoTeam;
}

bool UCataclysmTeams::SharesAnOwnerChain(const AActor* A, const AActor* B)
{
	if (!A || !B)
	{
		return false;
	}

	for (const AActor* Owner = A->GetOwner(); Owner; Owner = Owner->GetOwner())
	{
		if (Owner == B)
		{
			return true;
		}
	}
	for (const AActor* Owner = B->GetOwner(); Owner; Owner = Owner->GetOwner())
	{
		if (Owner == A)
		{
			return true;
		}
	}

	return false;
}

bool UCataclysmTeams::IsOwnedBy(const AActor* Actor, const AActor* Owner)
{
	if (!Actor || !Owner)
	{
		return false;
	}

	// THE ACTOR ITSELF FIRST, so the player's own kill is still the player's; then each commander in turn, at most
	// `MostLinksOfCommand` steps as `TopCommanderOf` climbs. BY COMMANDER AND NOT BY OWNER: a minion's owner is the AI
	// controller that possessed it (see `AttitudeBetween` below), and `CommanderOf` answers its summoner instead. A
	// destroyed link answers to nobody and owns nothing.
	const AActor* Link = Actor;
	for (int32 Step = 0; Step <= UCataclysmCommand::MostLinksOfCommand; ++Step)
	{
		if (!IsValid(Link))
		{
			return false;
		}
		if (Link == Owner)
		{
			return true;
		}
		Link = UCataclysmCommand::CommanderOf(Link);
	}

	return false;
}

bool UCataclysmTeams::ShareSideIgnoringMadness(const AActor* A, const AActor* B)
{
	if (!A || !B)
	{
		return false;
	}
	if (A == B || SharesAnOwnerChain(A, B))
	{
		return true;
	}
	// NO TEAM IS NOBODY'S SIDE, as in `AttitudeBetween`, where it reads hostile.
	const FGenericTeamId Mine = TeamOf(A);
	return Mine != FGenericTeamId::NoTeam && Mine == TeamOf(B);
}

FGameplayTag UCataclysmTeams::MadnessTag()
{
	// Requested by name rather than declared as a native tag, matching
	// UCataclysmSkillEffects::BurnTag and for the same reason: a native
	// declaration would create the tag whether or not the design workbook still
	// lists it, hiding exactly the disagreement that matters. The tag itself is
	// generated into game/Config/Tags/CataclysmTags.ini from the Debuffs sheet.
	static const FCataclysmNamedTag Named(TEXT("Status.Debuff.Madness"));
	return Named.Get();
}

bool UCataclysmTeams::IsMaddened(const AActor* Actor)
{
	return UCataclysmSkillEffects::HasTag(Actor, MadnessTag());
}

ETeamAttitude::Type UCataclysmTeams::AttitudeBetween(const AActor* Actor, const AActor* Other)
{
	if (!Actor || !Other)
	{
		return ETeamAttitude::Neutral;
	}

	if (Actor == Other)
	{
		return ETeamAttitude::Friendly;
	}

	// MADNESS OVERRIDES EVERY OTHER RULE, INCLUDING OWNERSHIP. The design says a
	// maddened enemy "attacks anything nearby, friend or foe", and a thing it
	// owns is a friend, so ownership cannot be allowed to except itself. Read
	// symmetrically -- either side being maddened makes the pair hostile -- so
	// that a maddened enemy's neighbours fight back rather than standing still
	// while it hits them.
	if (IsMaddened(Actor) || IsMaddened(Other))
	{
		return ETeamAttitude::Hostile;
	}

	// OWNERSHIP BEATS THE TEAM NUMBER, and it has to come first: anything a
	// character puts in the world and nobody possesses -- a projectile, burning
	// ground -- is on that character's side even if nothing gave it a team.
	//
	// A MINION DOES NOT REACH ITS SUMMONER THIS WAY. It is possessed by its AI
	// controller as it spawns, and `APawn::PossessedBy` makes that controller
	// its owner, so its owner chain stops there. It is on its summoner's side
	// through the TEAM it is given at spawn (`ACataclysmMinion::Spawn`,
	// CataclysmMinion.cpp), below. A THRALL DOES reach its commander here:
	// `UCataclysmCommand::Subjugate` sets its owner to the commander after
	// possession (CataclysmCommand.cpp), and gives it the commander's team too.
	if (SharesAnOwnerChain(Actor, Other))
	{
		return ETeamAttitude::Friendly;
	}

	const FGenericTeamId Mine = TeamOf(Actor);
	const FGenericTeamId Theirs = TeamOf(Other);

	// See the class comment. Having no team is hostile rather than neutral,
	// because an enemy nobody can hit is a worse bug than one that can be hit
	// by something it should not be.
	if (Mine == FGenericTeamId::NoTeam || Theirs == FGenericTeamId::NoTeam)
	{
		return ETeamAttitude::Hostile;
	}

	if (Mine != Theirs)
	{
		return ETeamAttitude::Hostile;
	}

	// TWO OF ONE SIDE OF WHOM ONE IS SET UPON THE OTHER BY A SKILL (`UCataclysmMadness::SetUpon`, 2026-12-23) are hostile both
	// ways, as the maddened are. That pair alone: each is still on its side toward everybody else. Asked last, because every
	// other pair has its answer already.
	return UCataclysmMadness::VictimOf(Actor) == Other || UCataclysmMadness::VictimOf(Other) == Actor
		? ETeamAttitude::Hostile
		: ETeamAttitude::Friendly;
}
