// Copyright Stephen Dubois. All Rights Reserved.

#include "Items/CataclysmHoard.h"

#include "Data/CataclysmDataRows.h"
#include "Engine/DataTable.h"
#include "Player/CataclysmPowerScore.h"

int32 FCataclysmHoard::BaseItemsAt(int32 DifficultyTier)
{
	return ItemsByTier[FMath::Clamp(DifficultyTier, 1, 8) - 1];
}

int32 FCataclysmHoard::UpgradesAt(int32 DifficultyTier)
{
	return UpgradesByTier[FMath::Clamp(DifficultyTier, 1, 8) - 1];
}

int32 FCataclysmHoard::ItemsAt(int32 DifficultyTier, const FCataclysmArenaContributions& Held)
{
	// R1: ADDED, NOT COMPOUNDED, and rounded down once after adding. A count below nought counts as nought.
	const float Raised = 1.0f
		+ QuantityPerContribution * FMath::Max(0.0f, Held.Total())
		+ QuantityPerCowLevelContribution * FMath::Max(0.0f, Held.Of(ECataclysmDungeonSubType::CowLevel));
	return FMath::Max(0, FMath::FloorToInt(static_cast<float>(BaseItemsAt(DifficultyTier)) * Raised
										   + WholeNumberTolerance));
}

float FCataclysmHoard::GearTermAt(int32 RarityNumber, int32 GearLevel)
{
	// THE POWER SCORE'S OWN ARITHMETIC AND CLAMPS (`UCataclysmPowerScore::Breakdown`), without the weight, which
	// multiplies every piece alike and so cannot change which of two is higher.
	const int32 Rarity = FMath::Clamp(RarityNumber, 1, UCataclysmPowerScore::MaxRarity);
	const int32 Upgrade = FMath::Clamp(GearLevel, 0, UCataclysmPowerScore::MaxUpgrade);
	return static_cast<float>(Rarity) * (1.0f + UCataclysmPowerScore::UpgradeFactor() * static_cast<float>(Upgrade));
}

float FCataclysmHoard::GearTermOf(const FCataclysmItem& Item)
{
	// AS THE SCORE READS A WORN PIECE (`UCataclysmPowerScore::ScoredCharacterFrom`): no base, or no rarity, is nothing.
	ECataclysmRarity Rarity = ECataclysmRarity::Everyday;
	if (Item.Base.IsNone() || !UCataclysmItemModifiers::RarityOfItem(Item, Rarity))
	{
		return 0.0f;
	}
	return GearTermAt(static_cast<int32>(Rarity) + 1, Item.GearLevel);
}

int32 FCataclysmHoard::LevelThatBeats(int32 RarityNumber, int32 Gate, float WornTerm)
{
	// STRICTLY HIGHER (R2). The terms are whole numbers times a factor of 1, so the tolerance only keeps an equal pair
	// from reading as higher through rounding.
	for (int32 Level = FMath::Max(0, Gate); Level <= UCataclysmPowerScore::MaxUpgrade; ++Level)
	{
		if (GearTermAt(RarityNumber, Level) > WornTerm + WholeNumberTolerance)
		{
			return Level;
		}
	}
	return -1;
}

const FCataclysmItemBaseRow* FCataclysmHoard::BaseRowOf(const FCataclysmItem& Item, const UDataTable* BaseTable)
{
	return BaseTable && !Item.Base.IsNone()
		? BaseTable->FindRow<FCataclysmItemBaseRow>(Item.Base, TEXT("FCataclysmHoard"), /*bWarnIfMissing=*/false)
		: nullptr;
}

TArray<FCataclysmHoardUpgrade> FCataclysmHoard::UpgradePlanFor(const TArray<FCataclysmItem>& Worn,
																ECataclysmRarity Rarity, int32 Gate, int32 Upgrades,
																const UDataTable* BaseTable)
{
	const FCataclysmItem Empty;
	const auto WornAt = [&Worn, &Empty](ECataclysmGearSlot Slot) -> const FCataclysmItem&
	{
		const int32 Index = static_cast<int32>(Slot);
		return Worn.IsValidIndex(Index) ? Worn[Index] : Empty;
	};
	const auto IsTwoHanded = [BaseTable](const FCataclysmItem& Item)
	{
		const FCataclysmItemBaseRow* Row = BaseRowOf(Item, BaseTable);
		return Row != nullptr && Row->Hands >= 2;
	};

	struct FCandidate
	{
		FCataclysmHoardUpgrade Upgrade;
		float WornTerm = 0.0f;
	};
	TArray<FCandidate> Candidates;
	const int32 RarityNumber = static_cast<int32>(Rarity) + 1;
	for (int32 Index = 0; Index < static_cast<int32>(ECataclysmGearSlot::Count); ++Index)
	{
		const ECataclysmGearSlot Slot = static_cast<ECataclysmGearSlot>(Index);
		const FCataclysmItem& Item = WornAt(Slot);

		// A WEAPON SLOT LEFT EMPTY BECAUSE THE OTHER HOLDS A TWO-HANDED WEAPON is no candidate: nothing can be worn
		// there beside it. The writing session's judgement, listed for the owner.
		if (UCataclysmGearSlots::IsWeaponSlot(Slot) && Item.Base.IsNone())
		{
			const ECataclysmGearSlot Other =
				Slot == ECataclysmGearSlot::Weapon1 ? ECataclysmGearSlot::Weapon2 : ECataclysmGearSlot::Weapon1;
			if (IsTwoHanded(WornAt(Other)))
			{
				continue;
			}
		}

		FCandidate Candidate;
		Candidate.WornTerm = GearTermOf(Item);
		Candidate.Upgrade.GearLevel = LevelThatBeats(RarityNumber, Gate, Candidate.WornTerm);
		if (Candidate.Upgrade.GearLevel < 0)
		{
			continue;
		}
		Candidate.Upgrade.Slot = Slot;
		Candidate.Upgrade.BaseSlot = UCataclysmGearSlots::BaseSlotFor(Slot);
		if (UCataclysmGearSlots::IsWeaponSlot(Slot))
		{
			// R3: THE WORN WEAPON'S OWN TYPE, and any weapon for an empty slot.
			if (const FCataclysmItemBaseRow* Row = BaseRowOf(Item, BaseTable))
			{
				Candidate.Upgrade.WeaponType = Row->WeaponType;
			}
		}
		Candidates.Add(MoveTemp(Candidate));
	}

	// WEAKEST FIRST, and the slot's order among equals, so the same gear always gives the same plan.
	Candidates.StableSort([](const FCandidate& A, const FCandidate& B) { return A.WornTerm < B.WornTerm; });

	TArray<FCataclysmHoardUpgrade> Plan;
	for (int32 Index = 0; Index < Candidates.Num() && Plan.Num() < FMath::Max(0, Upgrades); ++Index)
	{
		Plan.Add(Candidates[Index].Upgrade);
	}
	return Plan;
}
