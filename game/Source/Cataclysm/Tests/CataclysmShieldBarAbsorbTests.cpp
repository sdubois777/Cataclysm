// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAllResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmFervour.h"
#include "AbilitySystem/CataclysmRegeneration.h"
#include "AbilitySystem/CataclysmResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Interface/CataclysmCombatOverlay.h"
#include "Interface/CataclysmHUD.h"
#include "Character/CataclysmPassiveTree.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"
#include "GameplayTagContainer.h"
#include "Misc/ScopeExit.h"

/**
 * WHERE THE SHIELD BAR'S ABSORB COMES FROM. Issue #3035, the owner's report of 2026-12-02 on a Berserker at 3802
 * maximum health whose bar read "85 / 85 +1084 absorb": "I have no idea what this +absorbed thing is on my energy shield
 * bar or how i'm getting it." The leech part now reads "overleech", and the cursor on the bar shows a pop-up naming each
 * part, its cap, its decay and the order damage takes it in.
 */
namespace CataclysmShieldBarAbsorbTest
{
	/** An actor with this project's ability system and vitals, at 100,000 health of 100,000. */
	struct FAbsorbHolder
	{
		explicit FAbsorbHolder(UWorld* World)
		{
			Actor = World->SpawnActor<AActor>();
			check(Actor);
			System = NewObject<UCataclysmAbilitySystemComponent>(Actor);
			System->RegisterComponent();
			System->AddAttributeSetSubobject(NewObject<UCataclysmVitalAttributeSet>(Actor));
			System->AddAttributeSetSubobject(NewObject<UCataclysmCombatAttributeSet>(Actor));
			System->AddAttributeSetSubobject(NewObject<UCataclysmResistanceAttributeSet>(Actor));
			System->AddAttributeSetSubobject(NewObject<UCataclysmAllResistanceAttributeSet>(Actor));
			System->InitAbilityActorInfo(Actor, Actor);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 100000.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 100000.0f);
		}

		/** Flat rows on these stats, each stat's rows in the order given, and no other stat. */
		void Grant(const TMap<FName, TArray<float>>& Rows) const
		{
			TMap<FName, FCataclysmStatInputs> Inputs;
			for (const TPair<FName, TArray<float>>& Each : Rows)
			{
				FCataclysmStatInputs& Line = Inputs.FindOrAdd(Each.Key);
				Line.Base = 0.0f;
				for (const float Value : Each.Value)
				{
					FCataclysmStatModifier Flat;
					Flat.Bucket = ECataclysmStatBucket::Flat;
					Flat.Source = ECataclysmModifierSource::PassiveKeystone;
					Flat.Value = Value;
					Line.Modifiers.Add(Flat);
				}
			}
			System->SetStatInputs(MoveTemp(Inputs));
		}

		/** A leech payment of `Amount` to health, through the top-up every leech payment goes through. */
		void Leech(float Amount) const
		{
			FGameplayTagContainer Leeching;
			Leeching.AddTag(UCataclysmFervour::LeechTag());
			UCataclysmRegeneration::TopUp(*System, UCataclysmVitalAttributeSet::GetHealthAttribute(),
										  UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), Amount, Leeching);
		}

		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
	};

	FName CapStat() { return FName(UCataclysmAbilitySystemComponent::LeechOverhealAbsorbCapStat); }
	FName DecayStat() { return FName(UCataclysmAbilitySystemComponent::LeechOverhealAbsorbDecayStat); }

	/** A pop-up's lines as one text, one line to a row, so a whole pop-up is compared at once. */
	FString Joined(const TArray<FString>& Lines) { return FString::Join(Lines, TEXT("\n")); }
}

#define CATACLYSM_SHIELD_BAR_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

CATACLYSM_SHIELD_BAR_TEST(FCataclysmShieldBarOverleechTextTest,
	"Cataclysm.ShieldBar.TheLeechPartOfTheAbsorbReadsAsOverleechAndTheRestAsAbsorb")
{
	// THE BAR'S WORDS, A PURE FUNCTION. The leech part reads "overleech", the rest "absorb", each with its own figure.
	// THE CONTROLS: an absorb with no leech part reads exactly as before, and nothing held reads as the pool alone.
	using FOverlay = UCataclysmCombatOverlay;
	TestEqual(TEXT("**all of it leech: overleech**"), FOverlay::ShieldBarTextFor(85.0f, 85.0f, 1084.0f, 1084.0f),
			  FString(TEXT("85 / 85  +1084 overleech")));
	TestEqual(TEXT("**leech and another source: each named with its own figure**"),
			  FOverlay::ShieldBarTextFor(85.0f, 85.0f, 1284.0f, 1084.0f),
			  FString(TEXT("85 / 85  +1084 overleech  +200 absorb")));
	TestEqual(TEXT("**no energy shield, all of it leech: overleech alone**"),
			  FOverlay::ShieldBarTextFor(0.0f, 0.0f, 1084.0f, 1084.0f), FString(TEXT("1084 overleech")));
	TestEqual(TEXT("**no energy shield and both: the first alone, the second after a plus**"),
			  FOverlay::ShieldBarTextFor(0.0f, 0.0f, 1284.0f, 1084.0f), FString(TEXT("1084 overleech  +200 absorb")));
	TestEqual(TEXT("**a leech part said to be more than the whole is the whole**"),
			  FOverlay::ShieldBarTextFor(85.0f, 85.0f, 100.0f, 150.0f), FString(TEXT("85 / 85  +100 overleech")));
	TestEqual(TEXT("**less than one point of leech reads as one**"), FOverlay::ShieldBarTextFor(0.0f, 0.0f, 0.3f, 0.3f),
			  FString(TEXT("1 overleech")));
	TestEqual(TEXT("CONTROL: no leech part reads as before"), FOverlay::ShieldBarTextFor(85.0f, 85.0f, 200.0f, 0.0f),
			  FString(TEXT("85 / 85  +200 absorb")));
	TestEqual(TEXT("CONTROL: and with the leech part left out, as every caller before issue #3035 did"),
			  FOverlay::ShieldBarTextFor(85.0f, 85.0f, 200.0f), FString(TEXT("85 / 85  +200 absorb")));
	TestEqual(TEXT("CONTROL: nothing held reads as the pool alone"), FOverlay::ShieldBarTextFor(85.0f, 85.0f, 0.0f, 0.0f),
			  FOverlay::PoolTextFor(85.0f, 85.0f));

	// HOW WIDE THE LONGEST TEXT IS AGAINST THE BAR, MEASURED AND REPORTED, NOT ASSERTED (the coordinating session's
	// ruling 3 of 2026-12-03: report whether it fits, and do not shorten the wording to make it fit). Measured in the
	// font and at the size `ACataclysmHUD::MeasureTextCentred` uses: the engine's large font at `TextScale`.
	const UFont* Font = GEngine ? GEngine->GetLargeFont() : nullptr;
	if (TestNotNull(TEXT("set-up: the engine's large font, which the heads-up display draws with"), Font))
	{
		const TCHAR* Texts[] = {TEXT("85 / 85  +1084 absorb"), TEXT("85 / 85  +1140 overleech  +200 absorb")};
		for (const TCHAR* Text : Texts)
		{
			const float Width = Font->GetStringSize(Text) * ACataclysmHUD::TextScale;
			AddInfo(FString::Printf(TEXT("SHIELD BAR TEXT WIDTH: \"%s\" measures %.1f px against the bar's %.1f px: %s"),
									Text, Width, ACataclysmHUD::PlayerBarWidthPx,
									Width <= 0.0f ? TEXT("NOT MEASURED")
												  : (Width <= ACataclysmHUD::PlayerBarWidthPx ? TEXT("fits")
																							  : TEXT("wider than the bar"))));
		}
	}
	return true;
}

CATACLYSM_SHIELD_BAR_TEST(FCataclysmShieldBarAbsorbPopupLinesTest,
	"Cataclysm.ShieldBar.TheAbsorbPopUpNamesEachPartItsCapItsDecayAndTheOrderDamageTakesIt")
{
	// THE POP-UP'S LINES, A PURE FUNCTION, at the owner's figures: 3802 maximum health, Open Wounds' cap of 30% and
	// decay of 1% a second. The cap is 1140.6, which reads as 1141.
	using namespace CataclysmShieldBarAbsorbTest;
	using FOverlay = UCataclysmCombatOverlay;
	const FString Leech = TEXT("Overleech from your passive tree: 1084 of at most 1141 (30% of maximum health)");
	const FString Decay = TEXT("It loses 1% of maximum health a second once you have not leeched for a second");
	const FString Order = TEXT("Damage takes it first, before energy shield and health");

	TestEqual(TEXT("**all of it leech: the part with its cap, its decay, and the order**"),
			  Joined(FOverlay::AbsorbPopupLinesFor(1084.0f, 1084.0f, 30.0f, 3802.0f, 1.0f)), Joined({Leech, Decay, Order}));
	TestEqual(TEXT("**both: the leech part, its decay, the rest, and the order**"),
			  Joined(FOverlay::AbsorbPopupLinesFor(1284.0f, 1084.0f, 30.0f, 3802.0f, 1.0f)),
			  Joined({Leech, Decay, FString(TEXT("Absorb from your enchantments (overheal or a timed shield): 200")), Order}));
	TestEqual(TEXT("**no leech: the rest alone, and the order**"),
			  Joined(FOverlay::AbsorbPopupLinesFor(200.0f, 0.0f, 0.0f, 3802.0f, 0.0f)),
			  Joined({FString(TEXT("Absorb from your enchantments (overheal or a timed shield): 200")), Order}));
	TestEqual(TEXT("**a leech part with no cap known says its figure alone, and no decay when there is none**"),
			  Joined(FOverlay::AbsorbPopupLinesFor(1084.0f, 1084.0f, 0.0f, 3802.0f, 0.0f)),
			  Joined({FString(TEXT("Overleech from your passive tree: 1084")), Order}));
	TestEqual(TEXT("**a cap that is not whole is written to one decimal**"),
			  FOverlay::AbsorbPopupLinesFor(10.0f, 10.0f, 12.5f, 1000.0f, 0.0f)[0],
			  FString(TEXT("Overleech from your passive tree: 10 of at most 125 (12.5% of maximum health)")));
	TestEqual(TEXT("**a source named by the lookup takes the place of the tree**"),
			  FOverlay::AbsorbPopupLinesFor(1084.0f, 1084.0f, 100.0f, 3802.0f, 1.0f, TEXT("Eternal Hunger"))[0],
			  FString(TEXT("Overleech from Eternal Hunger: 1084 of at most 3802 (100% of maximum health)")));
	TestEqual(TEXT("CONTROL: nothing held, no pop-up"), FOverlay::AbsorbPopupLinesFor(0.0f, 0.0f, 30.0f, 3802.0f, 1.0f).Num(),
			  0);
	return true;
}

CATACLYSM_SHIELD_BAR_TEST(FCataclysmShieldBarLeechWorldTest,
	"Cataclysm.ShieldBar.ACharacterThatLeechesPastFullHealthReadsOverleechAndItsPopUpGivesTheLargestCap")
{
	// A CHARACTER AT FULL HEALTH, 100,000, HOLDING OPEN WOUNDS' ROWS (a cap of 30% and a decay of 1%). A leech payment
	// of 3,000 at full health is all overheal, so the bar reads "3000 overleech" and the pop-up gives the cap of 30,000.
	// THEN ANOTHER SOURCE raises the whole to 5,000: "3000 overleech  +2000 absorb". THE CONTROL: a second character with
	// no leech rows, given a shield of 5,000 by another source, reads "5000 absorb". AND THE LARGEST ROW: a third with
	// Open Wounds' 30 and Eternal Hunger's 100 shows the cap of 100%, which is what `NoteLeechHealed` uses.
	using namespace CataclysmShieldBarAbsorbTest;
	using FOverlay = UCataclysmCombatOverlay;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	const FAbsorbHolder Leecher(World);
	Leecher.Grant({{CapStat(), {30.0f}}, {DecayStat(), {1.0f}}});
	Leecher.Leech(3000.0f);
	if (!TestEqual(TEXT("set-up: the leech payment is all held as the leech part"), Leecher.System->LeechAbsorbHeld(),
				   3000.0f, 0.5f))
	{
		return false;
	}
	TestEqual(TEXT("**the bar reads overleech**"),
			  FOverlay::ShieldBarTextFor(0.0f, 0.0f, FOverlay::TemporaryAbsorbOf(Leecher.Actor),
										 FOverlay::LeechAbsorbOf(Leecher.Actor)),
			  FString(TEXT("3000 overleech")));
	const TArray<FString> Lines = FOverlay::AbsorbPopupLinesOf(Leecher.Actor);
	// AN ACTOR WITH NO PLAYER STATE HAS NO ALLOCATION TO NAME A NODE FROM, so it reads "your passive tree".
	TestEqual(TEXT("**the pop-up's first line gives the part and its cap, 30% of 100,000**"),
			  Lines.IsEmpty() ? FString() : Lines[0],
			  FString(TEXT("Overleech from your passive tree: 3000 of at most 30000 (30% of maximum health)")));

	Leecher.System->GrantTemporaryAbsorb(5000.0f);
	TestEqual(TEXT("**another source raising the whole to 5,000: both parts named**"),
			  FOverlay::ShieldBarTextFor(0.0f, 0.0f, FOverlay::TemporaryAbsorbOf(Leecher.Actor),
										 FOverlay::LeechAbsorbOf(Leecher.Actor)),
			  FString(TEXT("3000 overleech  +2000 absorb")));
	TestTrue(TEXT("**and the pop-up names the rest**"),
			 FOverlay::AbsorbPopupLinesOf(Leecher.Actor).Contains(FString(TEXT("Absorb from your enchantments (overheal or a timed shield): 2000"))));

	const FAbsorbHolder Shielded(World);
	Shielded.System->GrantTemporaryAbsorb(5000.0f);
	TestEqual(TEXT("CONTROL: a shield from another source alone reads absorb"),
			  FOverlay::ShieldBarTextFor(0.0f, 0.0f, FOverlay::TemporaryAbsorbOf(Shielded.Actor),
										 FOverlay::LeechAbsorbOf(Shielded.Actor)),
			  FString(TEXT("5000 absorb")));

	const FAbsorbHolder Both(World);
	Both.Grant({{CapStat(), {30.0f, 100.0f}}, {DecayStat(), {1.0f, 1.0f}}});
	Both.Leech(3000.0f);
	const TArray<FString> BothLines = FOverlay::AbsorbPopupLinesOf(Both.Actor);
	TestEqual(TEXT("**two leech rows: the largest cap, 100%, and the largest decay, 1%, not their sums**"),
			  Joined(BothLines),
			  Joined({FString(TEXT("Overleech from your passive tree: 3000 of at most 100000 (100% of maximum health)")),
							   FString(TEXT("It loses 1% of maximum health a second once you have not leeched for a second")),
							   FString(TEXT("Damage takes it first, before energy shield and health"))}));
	return true;
}

namespace CataclysmShieldBarAbsorbTest
{
	/** Open Wounds' point, and the War capstone with `Option` chosen when it is above nought (no point at all at -1). */
	FCataclysmPassiveAllocation OpenWoundsAnd(int32 Option)
	{
		FCataclysmPassiveAllocation Allocation;
		Allocation.Add(FName(TEXT("Berserker_trunk_006")), 1);
		if (Option >= 0)
		{
			Allocation.Add(FName(TEXT("Berserker_capstone_200")), 1);
			if (Option > 0)
			{
				Allocation.SetChosenOption(FName(TEXT("Berserker_capstone_200")), Option);
			}
		}
		return Allocation;
	}

	/** `LargestRowSourceFor` the overleech cap, on the tables the game loads, as "name = value". */
	FString CapSourceOf(const FCataclysmPassiveAllocation& Allocation, const TArray<FName>& DamageTypes)
	{
		float Value = 0.0f;
		const FString Name = UCataclysmPassiveTree::LargestRowSourceFor(
			Allocation, UCataclysmPassiveTree::LoadNodeTable(), UCataclysmPassiveTree::LoadEffectTable(), DamageTypes,
			FString(UCataclysmAbilitySystemComponent::LeechOverhealAbsorbCapStat), Value);
		return FString::Printf(TEXT("%s = %g"), *Name, Value);
	}

	/** A War player at level 100 holding `Allocation`, refreshed, at full health. */
	struct FLeechingPlayer
	{
		FLeechingPlayer(UWorld* World, const FCataclysmPassiveAllocation& Allocation)
		{
			State = World->SpawnActor<ACataclysmPlayerState>();
			APlayerController* Controller = World->SpawnActor<APlayerController>();
			Character = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
			if (!State || !Controller || !Character)
			{
				return;
			}
			Controller->SetPlayerState(State);
			Controller->Possess(Character);
			State->SetCreationChoice(FName(TEXT("Greataxe")), FName(TEXT("War")));
			State->SetLevelAndExperience(100, 0);
			System = State->GetCataclysmAbilitySystemComponent();
			UCataclysmEquipmentComponent* Equipment = Character->GetEquipment();
			if (!System || !Equipment)
			{
				return;
			}
			State->SetPassiveAllocation(Allocation, TArray<FName>());
			Equipment->RefreshAttributes(System);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(),
											System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()));
		}
		bool IsUsable() const { return State && Character && System; }

		ACataclysmPlayerState* State = nullptr;
		ACataclysmPlayerCharacter* Character = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
	};
}

CATACLYSM_SHIELD_BAR_TEST(FCataclysmShieldBarCapSourceTest,
	"Cataclysm.ShieldBar.TheOverleechCapIsNamedByTheNodeOrOptionGrantingItsLargestRow")
{
	// THE LOOKUP ON THE RUNTIME TABLES. Open Wounds' row gives 30; Final Oath's third option, Eternal Hunger, gives 100
	// and is named by its option. THE CONTROLS: the capstone with another option chosen, or none, counts only Open
	// Wounds, and the tree a carried damage type does not reach counts nothing.
	using namespace CataclysmShieldBarAbsorbTest;
	if (!TestNotNull(TEXT("set-up: the node table loads"), UCataclysmPassiveTree::LoadNodeTable())
		|| !TestNotNull(TEXT("set-up: the effect table loads"), UCataclysmPassiveTree::LoadEffectTable()))
	{
		return false;
	}
	const TArray<FName> War = {FName(TEXT("War"))};
	TestEqual(TEXT("**Open Wounds alone: its node's name and 30**"), CapSourceOf(OpenWoundsAnd(-1), War),
			  FString(TEXT("Open Wounds = 30")));
	TestEqual(TEXT("**and Eternal Hunger chosen: the option's name and the larger 100**"),
			  CapSourceOf(OpenWoundsAnd(3), War), FString(TEXT("Eternal Hunger = 100")));
	TestEqual(TEXT("CONTROL: the capstone with Ragnarok chosen counts only Open Wounds"),
			  CapSourceOf(OpenWoundsAnd(1), War), FString(TEXT("Open Wounds = 30")));
	TestEqual(TEXT("CONTROL: the capstone with no option chosen counts only Open Wounds"),
			  CapSourceOf(OpenWoundsAnd(0), War), FString(TEXT("Open Wounds = 30")));
	TestEqual(TEXT("CONTROL: carrying only Demonic, the Berserker tree counts nothing"),
			  CapSourceOf(OpenWoundsAnd(3), {FName(TEXT("Demonic"))}), FString(TEXT(" = 0")));
	return true;
}

CATACLYSM_SHIELD_BAR_TEST(FCataclysmShieldBarEternalHungerTest,
	"Cataclysm.ShieldBar.APlayerHoldingEternalHungerSeesItNamedWithItsCapInThePopUp")
{
	// A WAR PLAYER WITH OPEN WOUNDS AND ETERNAL HUNGER, leeching 100 at full health: the pop-up names Eternal Hunger
	// and its 100% cap. THE CONTROL: the same points with Ragnarok chosen name Open Wounds and 30%.
	using namespace CataclysmShieldBarAbsorbTest;
	using FOverlay = UCataclysmCombatOverlay;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	const auto FirstLineAfterLeeching = [this](const FLeechingPlayer& Player) -> FString
	{
		FGameplayTagContainer Leeching;
		Leeching.AddTag(UCataclysmFervour::LeechTag());
		UCataclysmRegeneration::TopUp(*Player.System, UCataclysmVitalAttributeSet::GetHealthAttribute(),
									  UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 100.0f, Leeching);
		const TArray<FString> Lines = FOverlay::AbsorbPopupLinesOf(Player.Character);
		AddInfo(FString::Printf(TEXT("POP-UP: %s"), *Joined(Lines)));
		return Lines.IsEmpty() ? FString() : Lines[0];
	};
	const auto Expected = [](const FLeechingPlayer& Player, const TCHAR* Name, float Percent) -> FString
	{
		const float MaxHealth = Player.System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute());
		return FString::Printf(TEXT("Overleech from %s: 100 of at most %d (%d%% of maximum health)"), Name,
							   FMath::RoundToInt(MaxHealth * Percent / 100.0f), FMath::RoundToInt(Percent));
	};

	const FLeechingPlayer Hungry(World, OpenWoundsAnd(3));
	if (!TestTrue(TEXT("set-up: a War player"), Hungry.IsUsable()))
	{
		return false;
	}
	TestEqual(TEXT("**the source is Eternal Hunger**"), FOverlay::LeechAbsorbSourceOf(Hungry.Character),
			  FString(TEXT("Eternal Hunger")));
	TestEqual(TEXT("**the pop-up names it, with its 100% cap**"), FirstLineAfterLeeching(Hungry),
			  Expected(Hungry, TEXT("Eternal Hunger"), 100.0f));

	const FLeechingPlayer Ragnarok(World, OpenWoundsAnd(1));
	if (!TestTrue(TEXT("set-up: a second War player"), Ragnarok.IsUsable()))
	{
		return false;
	}
	TestEqual(TEXT("CONTROL: with Ragnarok chosen the source is Open Wounds"),
			  FOverlay::LeechAbsorbSourceOf(Ragnarok.Character), FString(TEXT("Open Wounds")));
	TestEqual(TEXT("CONTROL: and the pop-up names it, with its 30% cap"), FirstLineAfterLeeching(Ragnarok),
			  Expected(Ragnarok, TEXT("Open Wounds"), 30.0f));
	return true;
}

CATACLYSM_SHIELD_BAR_TEST(FCataclysmShieldBarHoverTest,
	"Cataclysm.ShieldBar.TheCursorIsOnTheBarOnlyWithinItsEdges")
{
	// THE BAR AT (20, 500), 280 BY 20. Inside and on each edge is on it; a pixel past any edge is not.
	using FOverlay = UCataclysmCombatOverlay;
	TestTrue(TEXT("**the middle is on the bar**"), FOverlay::IsOverBar(FVector2D(160.0f, 510.0f), 20.0f, 500.0f, 280.0f, 20.0f));
	TestTrue(TEXT("**the top left corner is on it**"), FOverlay::IsOverBar(FVector2D(20.0f, 500.0f), 20.0f, 500.0f, 280.0f, 20.0f));
	TestTrue(TEXT("**the bottom right corner is on it**"),
			 FOverlay::IsOverBar(FVector2D(300.0f, 520.0f), 20.0f, 500.0f, 280.0f, 20.0f));
	TestFalse(TEXT("CONTROL: a pixel left of it is not"), FOverlay::IsOverBar(FVector2D(19.0f, 510.0f), 20.0f, 500.0f, 280.0f, 20.0f));
	TestFalse(TEXT("CONTROL: a pixel right of it is not"), FOverlay::IsOverBar(FVector2D(301.0f, 510.0f), 20.0f, 500.0f, 280.0f, 20.0f));
	TestFalse(TEXT("CONTROL: a pixel above it is not"), FOverlay::IsOverBar(FVector2D(160.0f, 499.0f), 20.0f, 500.0f, 280.0f, 20.0f));
	TestFalse(TEXT("CONTROL: a pixel below it is not"), FOverlay::IsOverBar(FVector2D(160.0f, 521.0f), 20.0f, 500.0f, 280.0f, 20.0f));
	return true;
}

#undef CATACLYSM_SHIELD_BAR_TEST

#endif // WITH_AUTOMATION_TESTS
