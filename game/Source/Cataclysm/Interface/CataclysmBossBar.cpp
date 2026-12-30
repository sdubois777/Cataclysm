// Copyright Stephen Dubois. All Rights Reserved.

#include "Interface/CataclysmBossBar.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmDroppedEyeCharacter.h"
#include "Character/CataclysmCryptSkeletonCharacter.h"
#include "Character/CataclysmGraveRisenCharacter.h"
#include "Character/CataclysmHeadstoneCharacter.h"
#include "Character/CataclysmPsychicConduitCharacter.h"
#include "Character/CataclysmPsykerBodyCharacter.h"
#include "Character/CataclysmSoulAnchorCharacter.h"
#include "HAL/IConsoleManager.h"
#include "Interface/CataclysmCreaturePanel.h"

const float UCataclysmBossBar::WidthShare = UCataclysmCreaturePanel::MinimumWidthShare;
const TCHAR* UCataclysmBossBar::Separator = TEXT(" - ");
const TCHAR* UCataclysmBossBar::MarkHex = TEXT("E8E4DE");

namespace
{
	/** Its own switch, as the creature panel has its own: turning off one bar must not take away the other. */
	TAutoConsoleVariable<int32> CVarShowBossBar(
		TEXT("Cataclysm.Overlay.BossBar"),
		1,
		TEXT("Whether a bar at the top of the screen shows the Cataclysm Boss's name, health and phase marks while it "
			 "stands. 1 draws it, 0 does not."),
		ECVF_Default);
}

bool UCataclysmBossBar::Enabled()
{
	return CVarShowBossBar.GetValueOnAnyThread() != 0;
}

bool UCataclysmBossBar::ShouldShowFor(const ACataclysmEnemyCharacter* Boss, float Health, float MaxHealth)
{
	return IsValid(Boss) && !UCataclysmSkillEffects::IsDead(Boss) && MaxHealth > 0.0f && Health > 0.0f;
}

float UCataclysmBossBar::FillFor(float Health, float MaxHealth)
{
	return MaxHealth > 0.0f ? FMath::Clamp(Health / MaxHealth, 0.0f, 1.0f) : 0.0f;
}

TArray<float> UCataclysmBossBar::MarksFor(const TArray<float>& PhaseHealthFractions)
{
	TArray<float> Marks;
	for (const float Fraction : PhaseHealthFractions)
	{
		if (Fraction > 0.0f && Fraction < 1.0f)
		{
			Marks.AddUnique(Fraction);
		}
	}
	Marks.Sort(TGreater<float>());
	return Marks;
}

FBox2D UCataclysmBossBar::BoxFor(const FVector2D& Viewport, float ContentHeight, float Scale)
{
	const float Width = FMath::Min(static_cast<float>(Viewport.X) * WidthShare, static_cast<float>(Viewport.X));
	const float Left = FMath::Max((static_cast<float>(Viewport.X) - Width) * 0.5f, 0.0f);
	const float Height = ContentHeight + PaddingPx * 2.0f * Scale;
	const float Top = TopMarginPx * Scale;
	return FBox2D(FVector2D(Left, Top), FVector2D(Left + Width, Top + Height));
}

float UCataclysmBossBar::MarkXFor(float BarLeft, float BarWidth, float Fraction)
{
	return BarLeft + BarWidth * FMath::Clamp(Fraction, 0.0f, 1.0f);
}

float UCataclysmBossBar::CreaturePanelTopBelow(const FBox2D& BossBox)
{
	return static_cast<float>(BossBox.Max.Y) + GapToCreaturePanelPx;
}

float UCataclysmBossBar::ContentHeightFor(float TextHeight, float Scale)
{
	return FMath::Max(TextHeight, 0.0f) + (LineGapPx + BarHeightPx) * Scale;
}

bool UCataclysmBossBar::RaisedByTheFight(const AActor* Creature)
{
	return Creature != nullptr
		&& (Creature->IsA<ACataclysmSoulAnchorCharacter>() || Creature->IsA<ACataclysmPsychicConduitCharacter>()
			|| Creature->IsA<ACataclysmDroppedEyeCharacter>() || Creature->IsA<ACataclysmPsykerBodyCharacter>()
			// NOT A SKELETON OF CRYPTQUAKE, which has the Risen's body and is one of the floor's creatures.
			|| (Creature->IsA<ACataclysmGraveRisenCharacter>() && !Creature->IsA<ACataclysmCryptSkeletonCharacter>())
			|| IsAnActiveHeadstone(Creature));
}

bool UCataclysmBossBar::IsAnActiveHeadstone(const AActor* Creature)
{
	// AN ACTIVE ONE ONLY: an inactive headstone cannot be hurt and draws no health bar.
	const ACataclysmHeadstoneCharacter* Stone = Cast<ACataclysmHeadstoneCharacter>(Creature);
	return Stone != nullptr && Stone->IsActive();
}

FString UCataclysmBossBar::StandingCountText(int32 SoulAnchors, int32 PsychicConduits, int32 SplitBodies,
											int32 ActiveHeadstones, int32 GraveRisen, int32 Souls, int32 Guard)
{
	TArray<FString> Parts;
	const auto Add = [&Parts](int32 Count, const TCHAR* One, const TCHAR* Many)
	{
		if (Count > 0)
		{
			Parts.Add(FString::Printf(TEXT("%d %s"), Count, Count == 1 ? One : Many));
		}
	};
	Add(SoulAnchors, TEXT("anchor"), TEXT("anchors"));
	Add(PsychicConduits, TEXT("conduit"), TEXT("conduits"));
	Add(SplitBodies, TEXT("body"), TEXT("bodies"));
	Add(Souls, TEXT("Soul"), TEXT("Souls"));
	Add(ActiveHeadstones, TEXT("active headstone"), TEXT("active headstones"));
	Add(GraveRisen, TEXT("Risen"), TEXT("Risen"));
	if (Guard > 0)
	{
		Parts.Add(FString::Printf(TEXT("Guard %d"), Guard));
	}
	return FString::Join(Parts, TEXT(", "));
}

FString UCataclysmBossBar::DevourCountText(float Seconds)
{
	return Seconds < 0.0f ? FString() : FString::Printf(TEXT("Devour in %d"), FMath::CeilToInt(Seconds));
}

FString UCataclysmBossBar::NameLineFor(const FString& Name, const FString& StandingCount)
{
	return StandingCount.IsEmpty() ? Name : Name + Separator + StandingCount;
}

int32 UCataclysmBossBar::ModifiersThatFit(const TArray<float>& ModifierWidths, float SeparatorWidth, float Room)
{
	float Used = 0.0f;
	int32 Fitting = 0;
	for (const float Width : ModifierWidths)
	{
		Used += SeparatorWidth + Width;
		if (Used > Room)
		{
			break;
		}
		++Fitting;
	}
	return Fitting;
}
