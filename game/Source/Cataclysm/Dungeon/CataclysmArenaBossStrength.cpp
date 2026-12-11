// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmArenaBossStrength.h"

#include "Character/CataclysmCharacterBase.h"

FCataclysmArenaBossStrength FCataclysmArenaBossStrength::For(const FCataclysmArenaContributions& Held,
															 bool bTheBossCalls)
{
	using ESub = ECataclysmDungeonSubType;
	const float NoSubType = Held.Of(ESub::None);
	const float Horde = Held.Of(ESub::Horde);

	FCataclysmArenaBossStrength Out;
	// COMPOUNDED, a power of the growth per contribution. See the struct's comment.
	Out.HealthMultiplier = FMath::Pow(Growth, Held.Of(ESub::Elite) + (bTheBossCalls ? 0.0f : Horde))
		* FMath::Pow(NoSubTypeGrowth, NoSubType);
	Out.DamageMultiplier = FMath::Pow(Growth, Held.Of(ESub::Sacrificial)) * FMath::Pow(NoSubTypeGrowth, NoSubType);
	Out.AttackSpeedMultiplier = FMath::Pow(Growth, Held.Of(ESub::Timed));
	Out.ArmourMultiplier = FMath::Pow(SiegeArmourGrowth, Held.Of(ESub::Siege));
	Out.ExtraCreaturesPerCall = bTheBossCalls ? WholeStepsOf(Horde, HordePerCreature) : 0;
	Out.ExtraModifiers = WholeStepsOf(Held.Of(ESub::Volatile), VolatilePerModifier);
	// EVERY SUB-TYPE COUNTS towards the ability level, Cow Level and the unrecorded included: "of any sub-type".
	Out.AbilityLevel = FMath::Min(MostAbilityLevel, WholeStepsOf(Held.Total(), ContributionsPerAbilityLevel));
	// COW LEVEL GIVES NO STRENGTH: its item quantity is the hoard's, slice S6. The Void's Hollow and Celestial's
	// Ascendant are Quest dungeons only and are never contributions.
	return Out;
}

int32 FCataclysmArenaBossStrength::WholeStepsOf(float Count, int32 Per)
{
	return Per > 0 ? FMath::Max(0, FMath::FloorToInt((Count + WholeNumberTolerance) / static_cast<float>(Per))) : 0;
}

bool FCataclysmArenaBossStrength::Calls(const TArray<FCataclysmEnemyAbility>& Abilities)
{
	return Abilities.ContainsByPredicate([](const FCataclysmEnemyAbility& Ability)
	{
		return Ability.Shape == ECataclysmSkillShape::Summon;
	});
}
