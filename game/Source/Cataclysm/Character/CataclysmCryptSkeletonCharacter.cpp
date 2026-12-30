// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmCryptSkeletonCharacter.h"

#include "Character/CataclysmLichCharacter.h"

TArray<FString> ACataclysmCryptSkeletonCharacter::WhatItAppearsWith()
{
	using Lich = ACataclysmLichCharacter;
	TArray<FString> Files = {Lich::BodyMeshPath};
	for (const TCHAR* Name : {Lich::IdleAnimationName, Lich::JogAnimationName, SwingAnimationName})
	{
		Files.Add(ClipPathIn(Lich::AnimationFolder, Name));
	}
	for (const TCHAR* Name : Lich::DeathAnimationNames)
	{
		Files.Add(ClipPathIn(Lich::AnimationFolder, Name));
	}
	Files.Append(GetDefault<ACataclysmCryptSkeletonCharacter>()->HitReactionClipPaths);
	return Files;
}
