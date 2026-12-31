// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmEmptyHand.h"

#include "Components/StaticMeshComponent.h"
#include "GameFramework/Actor.h"

namespace CataclysmEmptyHandFile
{
	/** Why one hand's weapon is not seen. */
	struct FWhy
	{
		TArray<TWeakObjectPtr<const AActor>> Fly;
		bool bLetGo = false;
	};

	TMap<TWeakObjectPtr<UStaticMeshComponent>, FWhy>& All()
	{
		static TMap<TWeakObjectPtr<UStaticMeshComponent>, FWhy> Hands;
		return Hands;
	}

	bool Holds(FWhy& Why)
	{
		Why.Fly.RemoveAll([](const TWeakObjectPtr<const AActor>& One) { return !One.IsValid() || One->IsActorBeingDestroyed(); });
		return !Why.Fly.IsEmpty() || Why.bLetGo;
	}

	void Show(UStaticMeshComponent& Held, bool bSeen)
	{
		if (Held.GetVisibleFlag() != bSeen)
		{
			Held.SetVisibility(bSeen, /*bPropagateToChildren=*/true);
		}
	}

	/** Shows each hand as its reasons say, and forgets the ones with none and the ones that are gone. */
	void Settle()
	{
		for (auto It = All().CreateIterator(); It; ++It)
		{
			UStaticMeshComponent* const Held = It.Key().Get();
			const bool bEmpty = Held && Holds(It.Value());
			if (Held)
			{
				Show(*Held, !bEmpty);
			}
			if (!bEmpty)
			{
				It.RemoveCurrent();
			}
		}
	}
} // namespace CataclysmEmptyHandFile

TConstArrayView<FName> FCataclysmEmptyHand::ThrowAnother()
{
	static const FName Rows[] = {TEXT("War_Sword_Special"), TEXT("Demonic_Axe_Ultimate"), TEXT("Death_Dagger_Special")};
	return Rows;
}

bool FCataclysmEmptyHand::ThrowsItsOwn(FName SkillRow)
{
	return !ThrowAnother().Contains(SkillRow);
}

void FCataclysmEmptyHand::While(UStaticMeshComponent& Held, const AActor& Flies)
{
	CataclysmEmptyHandFile::All().FindOrAdd(&Held).Fly.AddUnique(&Flies);
	CataclysmEmptyHandFile::Settle();
}

void FCataclysmEmptyHand::NoLonger(const AActor& Flies)
{
	using namespace CataclysmEmptyHandFile;
	if (All().IsEmpty())
	{
		return;
	}
	for (TPair<TWeakObjectPtr<UStaticMeshComponent>, FWhy>& Each : All())
	{
		Each.Value.Fly.Remove(&Flies);
	}
	Settle();
}

void FCataclysmEmptyHand::LetGoByTheMovement(UStaticMeshComponent& Held, bool bLetGo)
{
	using namespace CataclysmEmptyHandFile;
	if (!bLetGo && !All().Contains(&Held))
	{
		// NOTHING OF THIS PIECE HOLDS IT EMPTY, and the clip says it is held: seen, as before this piece was.
		Show(Held, true);
		return;
	}
	All().FindOrAdd(&Held).bLetGo = bLetGo;
	Settle();
}

void FCataclysmEmptyHand::Fill(const AActor& User)
{
	using namespace CataclysmEmptyHandFile;
	if (All().IsEmpty())
	{
		return;
	}
	for (TPair<TWeakObjectPtr<UStaticMeshComponent>, FWhy>& Each : All())
	{
		if (Each.Key.IsValid() && Each.Key->GetOwner() == &User)
		{
			Each.Value = FWhy();
		}
	}
	Settle();
}

bool FCataclysmEmptyHand::IsEmpty(const UStaticMeshComponent& Held)
{
	using namespace CataclysmEmptyHandFile;
	FWhy* const Why = All().Find(const_cast<UStaticMeshComponent*>(&Held));
	return Why && Holds(*Why);
}

int32 FCataclysmEmptyHand::InTheAirFrom(const UStaticMeshComponent& Held)
{
	using namespace CataclysmEmptyHandFile;
	FWhy* const Why = All().Find(const_cast<UStaticMeshComponent*>(&Held));
	return Why && Holds(*Why) ? Why->Fly.Num() : 0;
}
