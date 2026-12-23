// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmSkillMovements.h"

#include "Animation/AnimSequence.h"
#include "HAL/IConsoleManager.h"
#include "Misc/PackageName.h"

namespace CataclysmSkillMovementsFile
{
	using EPart = ECataclysmMovementPart;
	using EGoes = ECataclysmBladeGoes;

// Clips made from a hero pack by `tools/generate_player_movements.py`; `tools/player_movements.json` says what each shows.
#define COUNTESS(Clip) TEXT("/Game/PlayerMovementsFromPacks/PM_Countess_" Clip ".PM_Countess_" Clip)

// Clips made by us from key poses, `tools/own_movements.py`. In git.
#define OURS(Clip) TEXT("/Game/Characters/Mannequins/Anims/Skills/PM_Own_" Clip ".PM_Own_" Clip)

	// THE SECONDS ARE READ OFF THE CLIPS AS FIGURES OF LINES (`tools/draw_player_movements.py`, 2026-12-22), and are to be
	// judged in the game.
	constexpr FCataclysmSkillMovement Rows[] = {
		// THE BASIC ATTACK: three short right-handed cuts in turn, so that a held attack does not repeat itself. Each is
		// fitted to the time between two swings.
		{TEXT("Demonic_Dagger_Basic"), EPart::Start, COUNTESS("Primary_Attack_Fast_V1"), EGoes::FromTheRight},
		{TEXT("Demonic_Dagger_Basic"), EPart::Start, COUNTESS("Primary_Attack_B_Fast_InMotion"), EGoes::FromTheLeft},
		{TEXT("Demonic_Dagger_Basic"), EPart::Start, COUNTESS("Primary_Attack_B_Normal"), EGoes::FromTheLeft, 0.0f, 0.6f},

		// Emberpierce: the dagger drawn back to the hip and driven forward, the foot stepping after it.
		{TEXT("Demonic_Dagger_Heavy"), EPart::Start, OURS("Dagger_Stab"), EGoes::NotAcross},

		// Slipstream: a short gesture above the hips, the dagger turned over before the chest. The attacks after it are the
		// movement of the eight seconds.
		{TEXT("Demonic_Dagger_Support"), EPart::Start, OURS("Dagger_Turn"), EGoes::NotAcross},

		// Everywhere at Once: her right-handed cuts in turn, each from just before it strikes, because the blow lands as the
		// user arrives. At the end the user turns once and comes down on one knee.
		{TEXT("Demonic_Dagger_Ultimate"), EPart::Again, COUNTESS("Primary_Attack_Fast_V1"), EGoes::FromTheRight, 0.10f, 0.42f},
		{TEXT("Demonic_Dagger_Ultimate"), EPart::Again, COUNTESS("Primary_Attack_B_Fast_InMotion"), EGoes::FromTheLeft, 0.07f, 0.37f},
		{TEXT("Demonic_Dagger_Ultimate"), EPart::Again, COUNTESS("Primary_Attack_B_Normal"), EGoes::FromTheLeft, 0.08f, 0.45f},
		{TEXT("Demonic_Dagger_Ultimate"), EPart::End, COUNTESS("Ability_RMB"), EGoes::NotAcross, 0.10f},

		// Ashwalk: comes out of the ash on one knee and stands up.
		{TEXT("Demonic_Dagger_Movement"), EPart::End, COUNTESS("Ability_Q"), EGoes::NotAcross, 0.10f},

		// Echo: both arms back and down, leaving the image, before the clip's own push forward. Back at it, on one knee.
		{TEXT("Demonic_Dagger_Special"), EPart::Start, COUNTESS("Ability_E"), EGoes::NotAcross, 0.0f, 0.45f},
		{TEXT("Demonic_Dagger_Special"), EPart::End, COUNTESS("Ability_Q"), EGoes::NotAcross, 0.10f},
	};

	TAutoConsoleVariable<int32> CVarSkillMovements(
		TEXT("Cataclysm.SkillMovements"), 1,
		TEXT("1: a skill with movements of its own makes them. 0: it moves as every skill moved before, to compare the two."));
#undef COUNTESS
#undef OURS
}

TConstArrayView<FCataclysmSkillMovement> FCataclysmSkillMovements::Table()
{
	return CataclysmSkillMovementsFile::Rows;
}

bool FCataclysmSkillMovements::HasOwn(FName SkillRow)
{
	if (CataclysmSkillMovementsFile::CVarSkillMovements.GetValueOnGameThread() == 0)
	{
		return false;
	}
	bool bAny = false;
	for (const FCataclysmSkillMovement& Row : Table())
	{
		if (SkillRow == Row.SkillRow)
		{
			if (!ClipAt(Row.Path))
			{
				return false;
			}
			bAny = true;
		}
	}
	return bAny;
}

const FCataclysmSkillMovement* FCataclysmSkillMovements::Find(FName SkillRow, ECataclysmMovementPart Part, int32 Turn)
{
	TArray<const FCataclysmSkillMovement*, TInlineAllocator<8>> Found;
	for (const FCataclysmSkillMovement& Row : Table())
	{
		if (Row.Part == Part && SkillRow == Row.SkillRow)
		{
			Found.Add(&Row);
		}
	}
	return Found.IsEmpty() ? nullptr : Found[Turn % Found.Num()];
}

UAnimSequence* FCataclysmSkillMovements::ClipAt(const TCHAR* Path)
{
	static TMap<FName, TWeakObjectPtr<UAnimSequence>> Known;
	if (const TWeakObjectPtr<UAnimSequence>* Before = Known.Find(FName(Path)))
	{
		return Before->Get();
	}
	// ASKED FIRST WHETHER IT IS THERE, so a checkout without the clips logs no warning for each.
	const FString Package = FSoftObjectPath(Path).GetLongPackageName();
	UAnimSequence* Clip =
		FPackageName::DoesPackageExist(Package) ? LoadObject<UAnimSequence>(nullptr, Path) : nullptr;
	if (Clip)
	{
		// KEPT ALIVE, because nothing else refers to it.
		Clip->AddToRoot();
	}
	Known.Add(FName(Path), Clip);
	return Clip;
}
