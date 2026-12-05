// Copyright Stephen Dubois. All Rights Reserved.

#include "Interface/CataclysmBossBar.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "HAL/IConsoleManager.h"
#include "Interface/CataclysmCreaturePanel.h"

const float UCataclysmBossBar::WidthShare = UCataclysmCreaturePanel::MinimumWidthShare;
const float UCataclysmBossBar::TopMarginPx = UCataclysmCreaturePanel::TopMarginPx;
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

FBox2D UCataclysmBossBar::BoxFor(const FVector2D& Viewport, float ContentHeight)
{
	const float Width = FMath::Min(static_cast<float>(Viewport.X) * WidthShare, static_cast<float>(Viewport.X));
	const float Left = FMath::Max((static_cast<float>(Viewport.X) - Width) * 0.5f, 0.0f);
	const float Height = ContentHeight + PaddingPx * 2.0f;
	return FBox2D(FVector2D(Left, TopMarginPx), FVector2D(Left + Width, TopMarginPx + Height));
}

float UCataclysmBossBar::MarkXFor(float BarLeft, float BarWidth, float Fraction)
{
	return BarLeft + BarWidth * FMath::Clamp(Fraction, 0.0f, 1.0f);
}

float UCataclysmBossBar::CreaturePanelTopBelow(const FBox2D& BossBox)
{
	return static_cast<float>(BossBox.Max.Y) + GapToCreaturePanelPx;
}
