// Copyright Stephen Dubois. All Rights Reserved.

#include "Interface/CataclysmOffScreenArrow.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmHeadstoneCharacter.h"
#include "Character/CataclysmVoidNexusCharacter.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmNexusSeal.h"
#include "HAL/IConsoleManager.h"

namespace
{
	/** Its own switch, as the boss bar has its own. */
	TAutoConsoleVariable<int32> CVarShowHeadstoneArrows(
		TEXT("Cataclysm.Overlay.HeadstoneArrows"),
		1,
		TEXT("Whether an arrow at the edge of the screen points at each active headstone off screen in the Death arena, "
			 "and at each lit seal off screen in the Void Nexus's room. 1 draws them, 0 does not."),
		ECVF_Default);
}

bool UCataclysmOffScreenArrow::Enabled()
{
	return CVarShowHeadstoneArrows.GetValueOnAnyThread() != 0;
}

FCataclysmEdgeArrow UCataclysmOffScreenArrow::ArrowFor(const FVector& Projected, const FVector2D& ScreenSize, float Scale)
{
	FCataclysmEdgeArrow Arrow;
	const bool bBehind = Projected.Z <= 0.0;
	const bool bOnScreen = Projected.X >= 0.0 && Projected.X <= ScreenSize.X && Projected.Y >= 0.0
		&& Projected.Y <= ScreenSize.Y;
	if (!bBehind && bOnScreen)
	{
		return Arrow;
	}

	const FVector2D Centre = ScreenSize * 0.5;
	FVector2D Out = FVector2D(Projected.X, Projected.Y) - Centre;
	if (bBehind)
	{
		Out = -Out;
	}
	if (Out.IsNearlyZero())
	{
		Out = FVector2D(0.0, 1.0); // Straight behind the camera: towards the bottom of the screen.
	}

	// WHERE THE LINE FROM THE CENTRE CROSSES THE RECTANGLE `InsetPx` INSIDE THE EDGE: the nearer of the two crossings.
	const double HalfX = FMath::Max(ScreenSize.X * 0.5 - InsetPx * Scale, 1.0);
	const double HalfY = FMath::Max(ScreenSize.Y * 0.5 - InsetPx * Scale, 1.0);
	const double ScaleX = FMath::IsNearlyZero(Out.X) ? TNumericLimits<double>::Max() : HalfX / FMath::Abs(Out.X);
	const double ScaleY = FMath::IsNearlyZero(Out.Y) ? TNumericLimits<double>::Max() : HalfY / FMath::Abs(Out.Y);
	Arrow.bShown = true;
	Arrow.Tip = Centre + Out * FMath::Min(ScaleX, ScaleY);
	Arrow.Direction = Out.GetSafeNormal();
	return Arrow;
}

void UCataclysmOffScreenArrow::CornersOf(const FCataclysmEdgeArrow& Arrow, FVector2D& Point, FVector2D& BaseLeft,
										 FVector2D& BaseRight, float Scale)
{
	const FVector2D Across(-Arrow.Direction.Y, Arrow.Direction.X);
	const FVector2D Base = Arrow.Tip - Arrow.Direction * (LengthPx * Scale);
	Point = Arrow.Tip;
	BaseLeft = Base - Across * (WidthPx * Scale * 0.5);
	BaseRight = Base + Across * (WidthPx * Scale * 0.5);
}

TArray<ACataclysmHeadstoneCharacter*> UCataclysmOffScreenArrow::HeadstonesToPointAt(const ACataclysmDungeonGameMode* Mode)
{
	TArray<ACataclysmHeadstoneCharacter*> Out;
	const ACataclysmEnemyCharacter* Boss = Mode ? Mode->CataclysmBossNow() : nullptr;
	if (!Boss || UCataclysmSkillEffects::IsDead(Boss))
	{
		return Out;
	}
	for (ACataclysmHeadstoneCharacter* Stone : Mode->HeadstonesNow())
	{
		if (!IsValid(Stone) || !Stone->IsActive() || UCataclysmSkillEffects::IsDead(Stone))
		{
			continue;
		}
		Out.Add(Stone);
	}
	return Out;
}

TArray<ACataclysmNexusSeal*> UCataclysmOffScreenArrow::SealsToPointAt(const ACataclysmEnemyCharacter* Boss)
{
	if (!Cast<ACataclysmVoidNexusCharacter>(Boss) || UCataclysmSkillEffects::IsDead(Boss))
	{
		return {};
	}
	return ACataclysmNexusSeal::AllIn(Boss->GetWorld()).FilterByPredicate(
		[](const ACataclysmNexusSeal* Seal) { return Seal->IsLit(); });
}

bool UCataclysmOffScreenArrow::LightToPointAt(const ACataclysmDungeonGameMode* Mode, const FVector& From,
											  FVector& OutLight)
{
	if (!Mode || Mode->VoidParasiteStacksHeld() <= 0)
	{
		return false;
	}
	double Nearest = TNumericLimits<double>::Max();
	for (const FVector& Light : Mode->LightsOfThisFloor())
	{
		const double Away = FVector::DistSquared2D(From, Light);
		if (Away < Nearest)
		{
			Nearest = Away;
			OutLight = Light;
		}
	}
	return Nearest < TNumericLimits<double>::Max();
}
