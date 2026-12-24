// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmElementVisuals.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Engine/DataTable.h"
#include "Interface/CataclysmSkillBar.h"
#include "Tests/CataclysmKeyedPlayer.h"

/**
 * THE BOX OF AN AURA THAT IS ON HAS A BORDER. The owner, 2026-12-24: "Aura should have a border or something that shows when
 * they're active as well." What the bar reads, what it draws, and in which colour; that the display draws it is seen in a picture.
 */
namespace CataclysmAuraBorderTest
{
	using namespace CataclysmKeyedPlayer;

	FCataclysmSkillBarSlot BoxOf(const FKeyedPlayer& P, ECataclysmAbilitySlot Slot)
	{
		for (const FCataclysmSkillBarSlot& Box : UCataclysmSkillBar::Read(P.Player, /*bWithThePopupsFacts=*/false))
		{
			if (Box.Slot == Slot)
			{
				return Box;
			}
		}
		return FCataclysmSkillBarSlot();
	}

	float LightOf(const FLinearColor& Colour) { return 0.2126f * Colour.R + 0.7152f * Colour.G + 0.0722f * Colour.B; }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAuraBorderReadTest,
	"Cataclysm.AuraBorder.TheBarSaysWhichAuraIsOnAndOfNoOtherSkill",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Blood and Iron, by its own row, on its key and on another; a buff held as an aura; and an aura and a buff that run for a time. */
bool FCataclysmAuraBorderReadTest::RunTest(const FString&)
{
	using namespace CataclysmAuraBorderTest;
	const FKeyedPlayer P;
	if (!TestTrue(*(TEXT("set-up: a player with keys: ") + P.Describe()), P.IsUsable()))
	{
		return false;
	}

	FCataclysmWeaponSkill Row;
	if (!TestTrue(TEXT("set-up: Blood and Iron's row"),
				  UCataclysmWeaponSkills::SkillOfRow(UCataclysmWeaponSkills::LoadGeneratedTable(), FName(TEXT("War_All_Aura")), Row)))
	{
		return false;
	}
	for (const ECataclysmAbilitySlot Slot : {ECataclysmAbilitySlot::Aura, ECataclysmAbilitySlot::Heavy})
	{
		UCataclysmAuraSkill* const Aura = P.Grant<UCataclysmAuraSkill>(Slot, TEXT("Radius=10; Interval=1"));
		if (!TestNotNull(TEXT("set-up: the aura"), Aura))
		{
			return false;
		}
		UCataclysmWeaponSkills::StampOnto(*Aura, Row);
		TestFalse(TEXT("off, its box has no border"), BoxOf(P, Slot).bAuraOn);
		P.Press(Slot, 3);
		const FCataclysmSkillBarSlot On = BoxOf(P, Slot);
		TestTrue(TEXT("**on, its box has one, on whichever key it lies**"), On.bAuraOn);
		FLinearColor Primary;
		FLinearColor Secondary;
		TestTrue(TEXT("set-up: War has a colour"), UCataclysmElementVisuals::ColoursFor(FName(TEXT("War")), Primary, Secondary));
		TestEqual(TEXT("in War's colour, made light enough"), On.AuraColour, UCataclysmSkillBar::AuraBorderColour(Primary));
		P.Press(Slot, 3);
		TestFalse(TEXT("and off again, none"), BoxOf(P, Slot).bAuraOn);
	}

	UCataclysmAuraSkill* const Timed = P.Grant<UCataclysmAuraSkill>(ECataclysmAbilitySlot::Special, TEXT("Radius=5; Interval=0.5; Duration=6"));
	P.Press(ECataclysmAbilitySlot::Special, 3);
	TestTrue(TEXT("set-up: an aura of six seconds runs"), Timed && Timed->IsActive());
	TestFalse(TEXT("one that ends by itself has no border"), BoxOf(P, ECataclysmAbilitySlot::Special).bAuraOn);
	P.Seconds(8.0f);

	UCataclysmSelfBuffSkill* const Buff = P.Grant<UCataclysmSelfBuffSkill>(ECataclysmAbilitySlot::Support, TEXT("Duration=10; Radius=15"));
	P.Press(ECataclysmAbilitySlot::Support, 3);
	TestTrue(TEXT("set-up: a buff was used"), Buff && P.StartsOf(Buff) == 1);
	TestFalse(TEXT("a buff that runs for its time has no border"), BoxOf(P, ECataclysmAbilitySlot::Support).bAuraOn);
	P.Seconds(12.0f);
	P.Wears(UCataclysmSelfBuffSkill::BuffHeldAsAuraStat, 1.0f);
	P.Fill();
	P.Press(ECataclysmAbilitySlot::Support, 3);
	TestTrue(TEXT("set-up: the buff is held as an aura"), Buff && Buff->IsHeldAsAura());
	TestTrue(TEXT("held as an aura it has one"), BoxOf(P, ECataclysmAbilitySlot::Support).bAuraOn);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAuraBorderPartsTest,
	"Cataclysm.AuraBorder.ItIsClosedThreePixelsWideAndItsGlowGoesSixInward",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** The strips, at two sizes of the display. */
bool FCataclysmAuraBorderPartsTest::RunTest(const FString&)
{
	using Bar = UCataclysmSkillBar;
	for (const float Scale : {1.0f, 1.5f})
	{
		const FVector2D At(200.0, 300.0);
		const double Size = Bar::BoxSizePx * Scale;
		const TArray<FCataclysmBoxGlowPart> Parts = Bar::AuraBorderFor(At, Scale, /*Seconds=*/0.0);
		if (!TestEqual(TEXT("four strips for the border and four for each pixel of the glow"), Parts.Num(), 28))
		{
			return false;
		}
		// ONE POINT IN THE MIDDLE OF EACH PIXEL, from outside the border to the box's middle, at a side, and along the other diagonal.
		const auto StrengthAt = [&Parts](const FVector2D& Point, int32& Drawn)
		{
			float Strength = 0.0f;
			Drawn = 0;
			for (const FCataclysmBoxGlowPart& Part : Parts)
			{
				if (Part.Where.IsInside(Point))
				{
					Strength = Part.Strength;
					++Drawn;
				}
			}
			return Strength;
		};
		for (const bool bCorner : {false, true})
		{
			for (const bool bFar : {false, true})
			{
				float Before = 1.0f;
				for (int32 Pixel = -4; Pixel < 12; ++Pixel)
				{
					const double In = (Pixel + 0.5) * Scale;
					const double Along = bFar ? Size - In : In;
					const FVector2D Point = At + FVector2D(Along, bCorner ? Along : Size * 0.5);
					int32 Drawn = 0;
					const float Strength = StrengthAt(Point, Drawn);
					const FString Where = FString::Printf(TEXT("at %.1f, %s, pixel %d: "), Scale, bCorner ? TEXT("corner") : TEXT("side"), Pixel);
					TestEqual(*(Where + TEXT("drawn once within the border and the glow, and nowhere else")), Drawn, Pixel >= -3 && Pixel < 6 ? 1 : 0);
					if (Pixel >= -3 && Pixel < 0)
					{
						TestEqual(*(Where + TEXT("the border at its full strength")), Strength, 1.0f);
					}
					else if (Pixel >= 0 && Pixel < 6)
					{
						TestTrue(*(Where + TEXT("the glow, weaker than the pixel outside it")), Strength > 0.0f && Strength < Before);
					}
					Before = Strength;
				}
			}
		}
	}
	TestTrue(TEXT("two boxes side by side with a border each, and its dark edge, do not cover one another"),
			 (Bar::AuraBorderPx + Bar::AuraEdgePx) * 2.0f <= Bar::BoxGapPx);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAuraBorderColourTest,
	"Cataclysm.AuraBorder.EveryDamageTypesColourIsLightEnoughAndItBreathesSlowly",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Every row of ElementVisuals.csv, and the breath over its two seconds. */
bool FCataclysmAuraBorderColourTest::RunTest(const FString&)
{
	using namespace CataclysmAuraBorderTest;
	const UDataTable* const Table = UCataclysmElementVisuals::LoadTable();
	if (!TestTrue(TEXT("set-up: the table of the damage types' colours"), Table && Table->GetRowNames().Num() >= 8))
	{
		return false;
	}
	for (const FName& Type : Table->GetRowNames())
	{
		FLinearColor Primary;
		FLinearColor Secondary;
		if (!TestTrue(*FString::Printf(TEXT("set-up: %s has a colour"), *Type.ToString()),
					  UCataclysmElementVisuals::ColoursFor(Type, Primary, Secondary)))
		{
			continue;
		}
		const FLinearColor Border = UCataclysmSkillBar::AuraBorderColour(Primary);
		const float Light = LightOf(Border);
		// AGAINST BLACK AND AGAINST ITS DARK EDGE it is seen by its light: (light + 0.05) / 0.05 is at least 11 to 1.
		TestTrue(*FString::Printf(TEXT("%s: light %.3f is at least a half"), *Type.ToString(), Light),
				 Light >= UCataclysmSkillBar::AuraColourLeastLight - 0.001f);
		TestTrue(*FString::Printf(TEXT("%s: and it is still a colour, not white"), *Type.ToString()),
				 Border.GetMax() - Border.GetMin() > 0.05f || Primary.GetMax() - Primary.GetMin() < 0.1f);
	}

	using Bar = UCataclysmSkillBar;
	TestEqual(TEXT("strongest at the start"), Bar::AuraBreathAt(0.0), 1.0f, 0.001f);
	TestEqual(TEXT("three quarters after one second"), Bar::AuraBreathAt(1.0), 0.75f, 0.001f);
	TestEqual(TEXT("and strongest again after two, also hours into a session"), Bar::AuraBreathAt(36002.0), 1.0f, 0.001f);
	for (double Seconds = 0.0; Seconds < 4.0; Seconds += 0.05)
	{
		const float Breath = Bar::AuraBreathAt(Seconds);
		TestTrue(TEXT("never weaker than three quarters nor stronger than whole"), Breath >= 0.7499f && Breath <= 1.0001f);
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
