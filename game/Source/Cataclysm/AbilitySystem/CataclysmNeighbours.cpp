// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmNeighbours.h"

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "Character/CataclysmCharacterBase.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmTargetCandidates.h"

const TCHAR* UCataclysmNeighbours::CrowdOfOneStat = TEXT("lone_enemy_counts_as_a_crowd");

namespace
{
	/**
	 * How much further than asked the walk looks, in metres. It measures through the air and the count along the floor, so
	 * a neighbour of another height can be this much further through the air than along the floor.
	 */
	constexpr float NeighbourHeightAllowanceMetres = 3.0f;
}

TArray<AActor*> UCataclysmNeighbours::Around(const AActor* Asker, const AActor* Enemy, float Metres,
											 TArray<float>* OutMetres)
{
	TArray<AActor*> Near;
	if (OutMetres)
	{
		OutMetres->Reset();
	}
	const ACataclysmCharacterBase* Searcher = Cast<ACataclysmCharacterBase>(Asker);
	UCataclysmTargetCandidates* Candidates = Enemy ? UCataclysmTargetCandidates::In(Enemy->GetWorld()) : nullptr;
	if (!Searcher || !Candidates || Metres <= 0.0f)
	{
		return Near;
	}

	const FVector Middle = Enemy->GetActorLocation();
	TArray<float> ThroughTheAir;
	TArray<ACataclysmCharacterBase*> Bodies;
	Candidates->HostileActorsWithinMetres(Searcher, Middle, Metres + NeighbourHeightAllowanceMetres, ThroughTheAir, Bodies);

	TArray<TPair<float, AActor*>> Found;
	for (ACataclysmCharacterBase* Body : Bodies)
	{
		if (!Body || Body == Enemy)
		{
			continue;
		}
		const float Apart = static_cast<float>(FVector::Dist2D(Body->GetActorLocation(), Middle) / 100.0);
		if (Apart <= Metres)
		{
			Found.Emplace(Apart, Body);
		}
	}
	Found.StableSort([](const TPair<float, AActor*>& A, const TPair<float, AActor*>& B) { return A.Key < B.Key; });
	for (const TPair<float, AActor*>& Each : Found)
	{
		Near.Add(Each.Value);
		if (OutMetres)
		{
			OutMetres->Add(Each.Key);
		}
	}
	return Near;
}

int32 UCataclysmNeighbours::RealCount(const AActor* Asker, const AActor* Enemy, float Metres)
{
	return Around(Asker, Enemy, Metres).Num();
}

bool UCataclysmNeighbours::CountsAsACrowd(const UAbilitySystemComponent* AskerSystem, const AActor* Enemy)
{
	const UCataclysmAbilitySystemComponent* Mine = Cast<UCataclysmAbilitySystemComponent>(AskerSystem);
	if (!Mine || !Enemy || Mine->StatForSkill(FName(CrowdOfOneStat), FGameplayTagContainer(), 0.0f) <= 0.0f)
	{
		return false;
	}
	const ACataclysmEnemyCharacter* Creature = Cast<ACataclysmEnemyCharacter>(Enemy);
	return (Creature && Creature->IsBoss()) || RealCount(Mine->GetAvatarActor(), Enemy, AloneMetres) == 0;
}

int32 UCataclysmNeighbours::Count(const UAbilitySystemComponent* AskerSystem, const AActor* Enemy)
{
	const int32 Real = AskerSystem ? RealCount(AskerSystem->GetAvatarActor(), Enemy) : 0;
	return Real < CrowdOfOneNeighbours && CountsAsACrowd(AskerSystem, Enemy) ? CrowdOfOneNeighbours : Real;
}
