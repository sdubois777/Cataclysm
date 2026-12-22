// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmNamedTag.h"

#include "GameplayTagsManager.h"

/** NAMED RATHER THAN ANONYMOUS, because a unity build puts several files into one. */
namespace CataclysmNamedTags
{
	/** How many times the tag list has been searched for a name on the game thread. Read by the tests only. */
	int32 Searches = 0;
}

FGameplayTag FCataclysmNamedTag::Get() const
{
	// ON THE GAME THREAD ONLY, which is where every caller is today. A call from another thread searches each time, rather
	// than reading a tag the game thread may be writing.
	const bool bKeeps = IsInGameThread();
	if (bKeeps)
	{
		if (Found.IsValid())
		{
			return Found;
		}
		++CataclysmNamedTags::Searches;
	}

	const FGameplayTag Answer = UGameplayTagsManager::Get().RequestGameplayTag(FName(Name), /*ErrorIfNotFound=*/false);
	if (bKeeps)
	{
		Found = Answer;
	}
	return Answer;
}

int32 FCataclysmNamedTag::SearchesForTests()
{
	return CataclysmNamedTags::Searches;
}
