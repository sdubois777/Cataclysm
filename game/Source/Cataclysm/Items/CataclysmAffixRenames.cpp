// Copyright Stephen Dubois. All Rights Reserved.

#include "Items/CataclysmAffixRenames.h"

#include "Items/CataclysmItem.h"
#include "UObject/UnrealType.h"

const TMap<FName, FName>& FCataclysmAffixRenames::Aliases()
{
	// OLD NAME, THEN THE ROW IT MEANS NOW. One line per renamed row.
	//
	// ONE ON 2026-12-18, Fervour slice B: the coordinating session's ruling of 2026-12-17, under the owner's request
	// "let's add an affix for increased fervour and a negative enchantment for reduced fervour", that every
	// player-visible "class resource" says Fervour. "Flat maximum class resource" became "Flat maximum Fervour", beside
	// slice A's "Increased maximum Fervour". Its stat, tiers, slots and range are unchanged.
	static const TMap<FName, FName> Table = {
		{TEXT("Stat_Flat_maximum_class_resource"), TEXT("Stat_Flat_maximum_Fervour")},
	};
	return Table;
}

FName FCataclysmAffixRenames::Current(FName Stored)
{
	const FName* Now = Aliases().Find(Stored);
	return Now ? *Now : Stored;
}

const TArray<FName>& FCataclysmAffixRenames::NameListFields()
{
	static const TArray<FName> Fields = {FName(TEXT("Affixes"))};
	return Fields;
}

const TArray<FName>& FCataclysmAffixRenames::NameMapFields()
{
	static const TArray<FName> Fields = {FName(TEXT("LearnedAffixTiers"))};
	return Fields;
}

namespace CataclysmAffixRenamesWalk
{
	/**
	 * Point every name in one list at its current row, and keep the first of each name, so a rule holding both a row's
	 * old and new name ends with the new name once, where the first of the two was.
	 *
	 * NOT SORTED, unlike the learned enchantments list (`FCataclysmEnchantmentRenames`), which the game itself keeps
	 * sorted when it learns a row, so the walk sorts to write it as the game would. A loot filter rule's affixes are
	 * kept in the order the player added them, and the loot filter screen shows them in that order, so the walk keeps
	 * it. A list with nothing to rename is left exactly as it was.
	 */
	int32 RenameInNameList(TArray<FName>& Names)
	{
		int32 Changed = 0;
		for (FName& Name : Names)
		{
			const FName Now = FCataclysmAffixRenames::Current(Name);
			if (Now != Name)
			{
				Name = Now;
				++Changed;
			}
		}
		if (Changed > 0)
		{
			TArray<FName> Once;
			for (const FName Name : Names)
			{
				Once.AddUnique(Name);
			}
			Names = MoveTemp(Once);
		}
		return Changed;
	}

	/**
	 * Re-key one map from row name to learned tier. When a record holds both a row's old and new name, the higher of
	 * the two tiers is kept, so a player who learned the affix under both names loses nothing. A map with nothing to
	 * rename is left exactly as it was.
	 */
	int32 RenameInTierMap(TMap<FName, int32>& Tiers)
	{
		int32 Changed = 0;
		TMap<FName, int32> Renamed;
		for (const TPair<FName, int32>& Entry : Tiers)
		{
			const FName Now = FCataclysmAffixRenames::Current(Entry.Key);
			if (Now != Entry.Key)
			{
				++Changed;
			}
			if (int32* Held = Renamed.Find(Now))
			{
				if (Entry.Value > *Held)
				{
					*Held = Entry.Value;
				}
			}
			else
			{
				Renamed.Add(Now, Entry.Value);
			}
		}
		if (Changed > 0)
		{
			Tiers = MoveTemp(Renamed);
		}
		return Changed;
	}
}

int32 FCataclysmAffixRenames::RenameInStruct(const UStruct* Struct, void* Memory)
{
	if (!Struct || !Memory)
	{
		return 0;
	}

	// A ROLLED AFFIX ITSELF: its row name, and nothing below it.
	if (Struct == FCataclysmRolledAffix::StaticStruct())
	{
		FName& Affix = static_cast<FCataclysmRolledAffix*>(Memory)->Affix;
		const FName Now = Current(Affix);
		if (Now == Affix)
		{
			return 0;
		}
		Affix = Now;
		return 1;
	}

	// ANY OTHER STRUCT: every struct field, every array of structs, every list of names `NameListFields` names and
	// every map `NameMapFields` names.
	int32 Changed = 0;
	for (TFieldIterator<FProperty> It(Struct); It; ++It)
	{
		if (const FStructProperty* Inner = CastField<FStructProperty>(*It))
		{
			for (int32 Index = 0; Index < Inner->ArrayDim; ++Index)
			{
				Changed += RenameInStruct(Inner->Struct, Inner->ContainerPtrToValuePtr<void>(Memory, Index));
			}
		}
		else if (const FArrayProperty* Array = CastField<FArrayProperty>(*It))
		{
			if (CastField<FNameProperty>(Array->Inner) && NameListFields().Contains(Array->GetFName()))
			{
				Changed += CataclysmAffixRenamesWalk::RenameInNameList(
					*Array->ContainerPtrToValuePtr<TArray<FName>>(Memory));
				continue;
			}
			const FStructProperty* Element = CastField<FStructProperty>(Array->Inner);
			if (!Element)
			{
				continue;
			}
			FScriptArrayHelper Helper(Array, Array->ContainerPtrToValuePtr<void>(Memory));
			for (int32 Index = 0; Index < Helper.Num(); ++Index)
			{
				Changed += RenameInStruct(Element->Struct, Helper.GetRawPtr(Index));
			}
		}
		else if (const FMapProperty* Map = CastField<FMapProperty>(*It))
		{
			if (CastField<FNameProperty>(Map->KeyProp) && CastField<FIntProperty>(Map->ValueProp)
				&& NameMapFields().Contains(Map->GetFName()))
			{
				Changed += CataclysmAffixRenamesWalk::RenameInTierMap(
					*Map->ContainerPtrToValuePtr<TMap<FName, int32>>(Memory));
			}
		}
	}
	return Changed;
}

int32 FCataclysmAffixRenames::RenameIn(UObject* Object)
{
	return Object ? RenameInStruct(Object->GetClass(), Object) : 0;
}
