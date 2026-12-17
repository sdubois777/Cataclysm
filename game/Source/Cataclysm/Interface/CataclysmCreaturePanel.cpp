// Copyright Stephen Dubois. All Rights Reserved.

#include "Interface/CataclysmCreaturePanel.h"
#include "Cataclysm.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmEnemyModifiers.h"
#include "Data/CataclysmDataRows.h"
#include "Dungeon/CataclysmEnemyStrength.h"
#include "Engine/DataTable.h"
#include "Interface/CataclysmBossBar.h"
#include "Interface/CataclysmCombatOverlay.h"

// ---------------------------------------------------------------------------
// The colours, as six-digit sRGB hex, for the reason
// UCataclysmCombatOverlay.cpp gives: they read straight against section XIII of
// docs/Cataclysm_GDD_v2.md, and FColor::FromHex is what parses them. The
// reasoning for each is on its declaration in the header.
// ---------------------------------------------------------------------------

const TCHAR* UCataclysmCreaturePanel::PanelHex = TEXT("0A0F12");
const TCHAR* UCataclysmCreaturePanel::EdgeHex = TEXT("8F98A6");
const TCHAR* UCataclysmCreaturePanel::InkHex = TEXT("E8E4DE");
const TCHAR* UCataclysmCreaturePanel::UnnamedCreature = TEXT("Creature");
const TCHAR* UCataclysmCreaturePanel::FloorsCommanderLine =
	TEXT("this floor's Commander");

namespace
{
	/**
	 * Whether the panel describing the creature under the cursor is drawn.
	 *
	 * ITS OWN SWITCH RATHER THAN THE OVERLAY'S, and for a sharper reason than
	 * the bars and the rarity words have. This is the only thing in the game
	 * that will ever say what a creature's modifiers are, so folding it into
	 * another switch would mean somebody turning off damage numbers also losing
	 * the only way to find out that the thing in front of them charms on hit.
	 */
	TAutoConsoleVariable<int32> CVarShowCreaturePanel(
		TEXT("Cataclysm.Overlay.CreaturePanel"),
		1,
		TEXT("Whether a panel at the top of the screen describes the creature "
			 "under the cursor. 1 draws it, 0 does not. Nothing is ever drawn "
			 "for a corpse or for the player's own character, whatever this is "
			 "set to."),
		ECVF_Default);
}

bool UCataclysmCreaturePanel::CreaturePanelEnabled()
{
	return CVarShowCreaturePanel.GetValueOnAnyThread() != 0;
}

bool UCataclysmCreaturePanel::SuppressedBy(bool bBossBarShows, const AActor* Creature, const AActor* Boss)
{
	return bBossBarShows && Creature != nullptr
		&& (Creature == Boss || UCataclysmBossBar::RaisedByTheFight(Creature));
}

bool UCataclysmCreaturePanel::LogsAChange(const AActor* Last, bool bLastHidden, const AActor* Now, bool bNowHidden)
{
	return Now != nullptr && (Now != Last || bNowHidden != bLastHidden);
}

FString UCataclysmCreaturePanel::LogLineFor(const FString& Name, float Health, float MaxHealth, bool bIsTheBoss,
											bool bHiddenUnderTheBossStrip)
{
	const float Percent = MaxHealth > 0.0f ? Health / MaxHealth * 100.0f : 0.0f;
	return FString::Printf(TEXT("CREATURE PANEL: %s %s: health %.0f of %.0f, %.1f%%; %s."),
						   bHiddenUnderTheBossStrip ? TEXT("hidden, because the boss strip stands in for")
													: TEXT("now describing"),
						   Name.IsEmpty() ? UnnamedCreature : *Name, Health, MaxHealth, Percent,
						   bIsTheBoss ? TEXT("it is the boss") : TEXT("it is not the boss"));
}

bool UCataclysmCreaturePanel::ShouldShowFor(const AActor* Creature,
											const AActor* LocalPlayerPawn,
											float Health, float MaxHealth)
{
	// THE PLAYER'S OWN PAWN AND ANYTHING MARKED DEAD ARE REFUSED HERE, by the
	// same function the overhead bars use, so there is one answer to "is this a
	// creature worth drawing something over" rather than two that can disagree.
	if (!UCataclysmCombatOverlay::IsOverheadBarCandidate(Creature,
														 LocalPlayerPawn))
	{
		return false;
	}

	// NO HEALTH POOL MEANS THE CREATURE IS NOT READY YET. Its ability system
	// arrives some frames after the actor does on a client.
	if (MaxHealth <= 0.0f)
	{
		return false;
	}

	// A CORPSE GETS NOTHING. See the header: an enemy destroys itself on the
	// tick AFTER it dies, so without this the panel flashes for one frame at the
	// end of every fight.
	if (Health <= 0.0f)
	{
		return false;
	}

	// AND NOTHING ELSE IS ASKED. In particular this does NOT ask the rarity.
	// A Common creature the player pointed at gets a panel, unlike the word over
	// the head, which is refused for a Common on purpose.
	return true;
}

bool UCataclysmCreaturePanel::StillDescribed(float SecondsSincePointedAt)
{
	// A TIME THAT HAS GONE BACKWARDS COUNTS AS NOW rather than as expired.
	// The world's clock is what this is measured against and it restarts with
	// the level, so the comparison has to answer safely on a negative age; a
	// panel held one frame too long is better than one that blinks out.
	return SecondsSincePointedAt < LingerSeconds;
}

const UDataTable* UCataclysmCreaturePanel::LoadEnemyArchetypeTable()
{
	// ONE LOADER, AND IT LIVES WITH THE CODE THAT BUILDS CREATURES FROM THESE ROWS since issue #1569. This panel only
	// prints a row's name.
	return UCataclysmEnemyStrength::LoadEnemyArchetypeTable();
}

const UDataTable* UCataclysmCreaturePanel::LoadEnemyModifierTable()
{
	// ONE LOADER, AND IT LIVES WITH THE RULES ABOUT THESE ROWS RATHER THAN WITH
	// THE SCREEN THAT PRINTS THEM. `UCataclysmEnemyModifiers` decides which
	// modifiers a creature may draw and how many, so loading the table it draws
	// from belongs beside that. This name stays because `CataclysmHUD.cpp` calls
	// it, and because a second copy of the same LoadObject and the same error
	// message is how the two would come to name different assets.
	return UCataclysmEnemyModifiers::LoadEnemyModifierTable();
}

FString UCataclysmCreaturePanel::ArchetypeNameForRow(
	const UDataTable* EnemyArchetypeTable, FName Row)
{
	if (!EnemyArchetypeTable || Row.IsNone())
	{
		return FString();
	}

	// FindRow RATHER THAN A WALK, because unlike a rarity step the key IS the
	// row name, so there is nothing to search for.
	const FCataclysmEnemyArchetypeRow* Found =
		EnemyArchetypeTable->FindRow<FCataclysmEnemyArchetypeRow>(
			Row, TEXT("UCataclysmCreaturePanel::ArchetypeNameForRow"),
			/*bWarnIfRowMissing=*/false);

	return Found ? Found->ArchetypeName : FString();
}

FString UCataclysmCreaturePanel::NameOf(const ACataclysmEnemyCharacter* Creature,
									   const UDataTable* EnemyArchetypeTable)
{
	if (!Creature)
	{
		return FString();
	}
	const FString Own = Creature->NameInsteadOfItsRow();
	return Own.IsEmpty() ? ArchetypeNameForRow(EnemyArchetypeTable, Creature->ArchetypeRow) : Own;
}

FString UCataclysmCreaturePanel::ModifierNameForRow(
	const UDataTable* EnemyModifierTable, FName Row)
{
	if (!EnemyModifierTable || Row.IsNone())
	{
		return FString();
	}

	const FCataclysmEnemyModifierRow* Found =
		EnemyModifierTable->FindRow<FCataclysmEnemyModifierRow>(
			Row, TEXT("UCataclysmCreaturePanel::ModifierNameForRow"),
			/*bWarnIfRowMissing=*/false);

	return Found ? Found->ModifierName : FString();
}

void UCataclysmCreaturePanel::ModifierNamesFor(
	const UDataTable* EnemyModifierTable, const TArray<FName>& Rows,
	TArray<FString>& OutNames)
{
	OutNames.Reset();

	for (const FName& Row : Rows)
	{
		const FString Name = ModifierNameForRow(EnemyModifierTable, Row);
		if (!Name.IsEmpty())
		{
			// A ROW THE TABLE DOES NOT HOLD IS DROPPED, not drawn blank. See
			// the header for why a missing line beats an empty one.
			OutNames.Add(Name);
		}
	}
}

void UCataclysmCreaturePanel::LinesUnderTheHealthBar(bool bIsTheFloorsCommander,
													 const TArray<FString>& ModifierNames,
													 TArray<FString>& OutLines)
{
	OutLines.Reset();

	// THE FLOOR'S ROLE BEFORE THE CREATURE'S OWN MODIFIERS. See the header.
	if (bIsTheFloorsCommander)
	{
		OutLines.Add(FloorsCommanderLine);
	}
	OutLines.Append(ModifierNames);
}

FString UCataclysmCreaturePanel::TitleFor(const FString& ArchetypeName,
										  const FString& RarityName)
{
	// A CREATURE WITH NO ARCHETYPE IS STILL NAMED. The sandbox's training
	// dummies are the base enemy class and carry no archetype row.
	const FString Name =
		ArchetypeName.IsEmpty() ? FString(UnnamedCreature) : ArchetypeName;

	if (RarityName.IsEmpty())
	{
		// A RUNG THE TABLE DOES NOT NAME LEAVES THE CREATURE'S NAME ALONE,
		// rather than putting a stray space in front of it.
		return Name;
	}

	return RarityName + TEXT(" ") + Name;
}

FBox2D UCataclysmCreaturePanel::PanelBoxFor(const FVector2D& Viewport,
											float ContentWidth,
											float ContentHeight, float TopPx, float Scale)
{
	const float Floor = static_cast<float>(Viewport.X) * MinimumWidthShare;
	float Width = FMath::Max(ContentWidth + PaddingPx * 2.0f * Scale, Floor);

	// NEVER WIDER THAN THE SCREEN. A modifier name long enough to overflow would
	// otherwise put the panel's left edge off the left of the viewport, and the
	// title is centred on the panel rather than on the screen, so it would go
	// with it.
	Width = FMath::Min(Width, static_cast<float>(Viewport.X));

	const float Height = ContentHeight + PaddingPx * 2.0f * Scale;
	const float Left = FMath::Max((static_cast<float>(Viewport.X) - Width) * 0.5f,
								  0.0f);

	return FBox2D(FVector2D(Left, TopPx),
				  FVector2D(Left + Width, TopPx + Height));
}
