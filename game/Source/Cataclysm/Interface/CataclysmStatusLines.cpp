// Copyright Stephen Dubois. All Rights Reserved.

#include "Interface/CataclysmStatusLines.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "GameFramework/Actor.h"

uint8 FCataclysmStatusLines::ShownAtOnce(const AActor* Creature)
{
	return static_cast<uint8>((UCataclysmSkillEffects::IsStunned(Creature) ? 1 : 0)
							  | (UCataclysmSkillEffects::IsKnockedDown(Creature) ? 2 : 0)
							  | (UCataclysmSkillEffects::IsDead(Creature) ? 4 : 0));
}

const FString& FCataclysmStatusLines::LineFor(const AActor* Creature, uint8 AtOnce, double NowSeconds,
											  TFunctionRef<FString()> Ask)
{
	const TObjectKey<const AActor> Key(Creature);
	FKept* Line = Kept.Find(Key);
	if (!Line)
	{
		Line = &Kept.Add(Key);
		Line->Line = Ask();
		// THE FIRST INTERVAL IS SHORTENED by a part that differs from creature to creature.
		const double Part = Creature ? static_cast<double>(Creature->GetUniqueID() % Parts) / Parts : 0.0;
		Line->AskedAt = NowSeconds - SecondsBetween * Part;
		Line->AtOnce = AtOnce;
	}
	else if (Line->AtOnce != AtOnce || NowSeconds - Line->AskedAt >= SecondsBetween)
	{
		Line->Line = Ask();
		Line->AskedAt = NowSeconds;
		Line->AtOnce = AtOnce;
	}
	Line->SeenAt = NowSeconds;
	return Line->Line;
}

void FCataclysmStatusLines::KeepOnlyThoseSeenAt(double NowSeconds)
{
	for (auto It = Kept.CreateIterator(); It; ++It)
	{
		if (It->Value.SeenAt != NowSeconds)
		{
			It.RemoveCurrent();
		}
	}
}
