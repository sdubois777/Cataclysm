// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmRowAreas.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Data/CataclysmDataRows.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "Internationalization/Regex.h"
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmItem.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * WHICH METRES OF AN ENCHANTMENT GROW WITH AREA OF EFFECT. The rule, ruled on 2026-12-23, stands at `FCataclysmRowAreas`:
 * a circle or an arc grows, a line gets wider and never longer, and a distance that says whom a skill picks, what sets a
 * trap off or how far something goes stays as written, as does an area of no single skill.
 *
 * ONE TEST OVER EVERY ROW, and one strike in the world for each kind of area: a circle and a line here, a cone in
 * `CataclysmWarcryGallowsCaromTests.cpp`, an explosion in `CataclysmDeathSkillsTests.cpp`, each beside the tools it needs
 * and in the group `Cataclysm.RowAreas.`.
 */
namespace CataclysmRowAreasTest
{
	constexpr float RowAreasMetre = 100.0f;

	/** A player with its ability system on a player state, at the origin, facing +X, with an attack damage of 100. */
	ACataclysmPlayerCharacter* RowAreasPlayer(UWorld* World)
	{
		ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
		ACataclysmPlayerCharacter* Made =
			World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
		if (!State || !Made)
		{
			return nullptr;
		}
		Made->SetPlayerState(State);
		Made->OnRep_PlayerState();
		if (UCataclysmAbilitySystemComponent* Its = State->GetCataclysmAbilitySystemComponent())
		{
			Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
			return Made;
		}
		return nullptr;
	}

	/** A creature of the monsters' side at (X, Y) metres with 100,000 health. */
	ACataclysmEnemyCharacter* RowAreasCreature(UWorld* World, float X, float Y)
	{
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(
			FVector(X * RowAreasMetre, Y * RowAreasMetre, 0.0f), FRotator::ZeroRotator);
		if (Made)
		{
			Made->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
			Made->SetHealth(100000.0f);
		}
		return Made;
	}

	float RowAreasHealth(const AActor* Of)
	{
		const UAbilitySystemComponent* Its = UCataclysmTargeting::AbilitySystemOf(Of);
		return Its ? Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) : -1.0f;
	}

	/** A strike in the heavy slot with these tags, granted to `Its`, or null. */
	UCataclysmStrikeSkill* RowAreasStrike(UCataclysmAbilitySystemComponent* Its, AActor* Owner, const TCHAR* Tags)
	{
		const FGameplayAbilitySpecHandle Handle =
			Its->GiveAbilityInSlot(UCataclysmStrikeSkill::StaticClass(), ECataclysmAbilitySlot::Heavy, /*Level=*/1, Owner);
		const FGameplayAbilitySpec* Spec = Its->FindAbilitySpecFromHandle(Handle);
		UCataclysmStrikeSkill* Made = Spec ? Cast<UCataclysmStrikeSkill>(Spec->GetPrimaryInstance()) : nullptr;
		if (Made)
		{
			Made->SkillName = TEXT("A blow of the heavy slot");
			Made->Params = UCataclysmSkillShapes::ParseParams(TEXT("Radius=3; Angle=60"));
			Made->SkillTags = UCataclysmSkillShapes::TagsFromCell(Tags);
		}
		return Made;
	}

	constexpr const TCHAR* RowAreasSkillTags = TEXT("Item.Weapon.Sword, Element.War, Type.Melee, Slot.Heavy");

	/** An action on the enemies near the wearer, answering the end of a skill with `Tags`, as an item builds it. */
	FCataclysmPoolAction RowAreasAction(ECataclysmNearbyAction Kind, const TCHAR* Pool, float EventValue, const TCHAR* Tags)
	{
		FCataclysmPoolAction Made;
		Made.Event = FName(UCataclysmAbilitySystemComponent::SkillEndEvent);
		Made.Pool = FName(Pool);
		Made.Nearby = Kind;
		Made.Percent = 100.0f;
		Made.EventValue = EventValue;
		Made.TriggerCooldownSeconds = 0.0f;
		Made.TriggerKey = FName(*FString::Printf(TEXT("Row_areas_test:%s"), Pool));
		Made.RequiredTags = UCataclysmSkillShapes::TagsFromCell(Tags);
		return Made;
	}
}

#define CATACLYSM_ROW_AREAS_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

CATACLYSM_ROW_AREAS_TEST(FCataclysmRowAreasTableTest,
	"Cataclysm.RowAreas.EveryRowThatStatesMetresIsListedAndGrowsAsItsKindSays")
{
	using namespace CataclysmRowAreasTest;
	const UDataTable* Effects = UCataclysmItemModifiers::LoadEnchantmentEffectTable();
	const UDataTable* Positive = UCataclysmDropRoll::LoadPositiveEnchantmentTable();
	const UDataTable* Negative = UCataclysmDropRoll::LoadNegativeEnchantmentTable();
	if (!TestTrue(TEXT("set-up: the three enchantment tables"), Effects && Positive && Negative))
	{
		return false;
	}

	// THE NAMES OF EACH ENCHANTMENT'S ROWS: what the row moves, what it does and what it asks.
	TMap<FName, TSet<FName>> NamesOf;
	Effects->ForeachRow<FCataclysmEnchantmentEffectRow>(TEXT("row areas"),
		[this, &NamesOf](const FName&, const FCataclysmEnchantmentEffectRow& Row)
	{
		TSet<FName>& Names = NamesOf.FindOrAdd(FName(*Row.Enchantment));
		for (const FString& Name : {Row.Stat, Row.Action, Row.Condition, Row.Condition2, Row.Scale})
		{
			if (Name.IsEmpty())
			{
				continue;
			}
			Names.Add(FName(*Name));
			if (Name.Contains(TEXT("metres")))
			{
				TestTrue(FString::Printf(TEXT("%s states metres and is listed in CataclysmRowAreas.cpp"), *Name),
						 FCataclysmRowAreas::KindOf(FName(*Name)).IsSet());
			}
		}
	});

	// EVERY TEXT WITH A FIGURE IN METRES HAS A LISTED NAME.
	const FRegexPattern Metres(TEXT("[0-9]\\s*-?\\s*(centi)?(meter|metre)"), ERegexPatternFlags::CaseInsensitive);
	TSet<FName> Listed;
	int32 Texts = 0;
	for (const UDataTable* Table : {Positive, Negative})
	{
		Table->ForeachRow<FCataclysmEnchantmentRow>(TEXT("row areas"),
			[this, &NamesOf, &Metres, &Listed, &Texts](const FName& Key, const FCataclysmEnchantmentRow& Row)
		{
			if (!FRegexMatcher(Metres, Row.Effect).FindNext())
			{
				return;
			}
			++Texts;
			const TSet<FName>* Names = NamesOf.Find(Key);
			if (!Names)
			{
				return;
			}
			bool bAny = false;
			for (const FName& Name : *Names)
			{
				if (FCataclysmRowAreas::KindOf(Name).IsSet())
				{
					bAny = true;
					Listed.Add(Name);
				}
			}
			TestTrue(FString::Printf(TEXT("\"%s\" states metres: decide in CataclysmRowAreas.cpp whether its stat or action "
										  "is an area, a line, a distance or of no single skill"), *Row.Effect), bAny);
		});
	}
	// THE CHECK REPORTS ITS OWN SCOPE. 149 texts on 2026-12-23.
	AddInfo(FString::Printf(TEXT("%d texts state metres, by %d listed names"), Texts, Listed.Num()));
	TestTrue(TEXT("set-up: the search finds the texts that state metres"), Texts >= 140 && Listed.Num() >= 100);

	// AND EACH ONE GROWS AS ITS KIND SAYS, for a skill with twice the area of effect.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmPlayerCharacter* Player = RowAreasPlayer(World);
	UCataclysmAbilitySystemComponent* Its =
		Player ? Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Player)) : nullptr;
	UCataclysmStrikeSkill* Skill = Its ? RowAreasStrike(Its, Player, RowAreasSkillTags) : nullptr;
	if (!TestNotNull(TEXT("set-up: a player with a strike"), Skill))
	{
		return false;
	}
	Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAreaOfEffectAttribute(), 200.0f);
	for (const FName& Name : Listed)
	{
		const bool bArea = FCataclysmRowAreas::KindOf(Name).GetValue() == ECataclysmRowMetres::Area;
		TestEqual(FString::Printf(TEXT("%s: 5 m with twice the area of effect"), *Name.ToString()),
				  FCataclysmRowAreas::GrownCm(Name, 500.0f, *Skill), bArea ? 1000.0f : 500.0f, 0.1f);
	}
	const auto Named = [Its](const TCHAR* Tags)
	{
		return FCataclysmRowAreas::OfTheSkillARowNames(Its, UCataclysmSkillShapes::TagsFromCell(Tags));
	};
	TestEqual(TEXT("a row that names the skill's slot takes its area"), Named(TEXT("Element.War, Slot.Heavy")), 2.0f, 0.001f);
	TestEqual(TEXT("a row that names no slot does not"), Named(TEXT("Type.Melee")), 1.0f, 0.001f);
	return true;
}

CATACLYSM_ROW_AREAS_TEST(FCataclysmRowAreasCircleTest,
	"Cataclysm.RowAreas.ACircleARowAddsToOneSkillReachesTwiceAsFarAndOneOfNoSingleSkillDoesNot")
{
	using namespace CataclysmRowAreasTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmPlayerCharacter* Player = RowAreasPlayer(World);
	UCataclysmAbilitySystemComponent* Its =
		Player ? Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Player)) : nullptr;
	UCataclysmStrikeSkill* Skill = Its ? RowAreasStrike(Its, Player, RowAreasSkillTags) : nullptr;
	ACataclysmEnemyCharacter* Near = RowAreasCreature(World, -3.0f, 0.0f);
	ACataclysmEnemyCharacter* Far = RowAreasCreature(World, -8.0f, 0.0f);
	if (!TestTrue(TEXT("set-up: a player with a strike and two creatures"), Skill && Near && Far))
	{
		return false;
	}

	// EACH ENDING OF THE SKILL, with the health the two creatures lost by it.
	const auto End = [&](const TCHAR* RowTags, float AreaPercent, float& LostNear, float& LostFar)
	{
		Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAreaOfEffectAttribute(), AreaPercent);
		Its->SetPoolActions({RowAreasAction(ECataclysmNearbyAction::Smite,
											UCataclysmAbilitySystemComponent::SmiteNearbyAction, 0.0f, RowTags)});
		const float NearHad = RowAreasHealth(Near);
		const float FarHad = RowAreasHealth(Far);
		Its->ActOnEvent(FName(UCataclysmAbilitySystemComponent::SkillEndEvent), &Skill->SkillTags);
		LostNear = NearHad - RowAreasHealth(Near);
		LostFar = FarHad - RowAreasHealth(Far);
	};
	float LostNear = 0.0f;
	float LostFar = 0.0f;
	End(TEXT("Element.War, Slot.Heavy"), 100.0f, LostNear, LostFar);
	TestTrue(TEXT("the circle of 5 m strikes the creature 3 m away"), LostNear > 0.0f);
	TestEqual(TEXT("and not the one 8 m away"), LostFar, 0.0f, 0.01f);
	End(TEXT("Element.War, Slot.Heavy"), 200.0f, LostNear, LostFar);
	TestTrue(TEXT("**with twice the area of effect it strikes the one 8 m away too**"), LostNear > 0.0f && LostFar > 0.0f);
	End(TEXT("Type.Melee"), 200.0f, LostNear, LostFar);
	TestTrue(TEXT("a row of every melee skill strikes the near one"), LostNear > 0.0f);
	TestEqual(TEXT("and still not the one 8 m away: its circle belongs to no single skill"), LostFar, 0.0f, 0.01f);
	return true;
}

CATACLYSM_ROW_AREAS_TEST(FCataclysmRowAreasLineTest,
	"Cataclysm.RowAreas.ALineARowAddsToOneSkillGetsTwiceAsWideAndNoLonger")
{
	using namespace CataclysmRowAreasTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmPlayerCharacter* Player = RowAreasPlayer(World);
	UCataclysmAbilitySystemComponent* Its =
		Player ? Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Player)) : nullptr;
	UCataclysmStrikeSkill* Skill = Its ? RowAreasStrike(Its, Player, RowAreasSkillTags) : nullptr;
	// THE LINE IS 8 M LONG AND 2 M WIDE: a creature on it, one 1.6 m to its side, and one 2 m past its end.
	ACataclysmEnemyCharacter* OnIt = RowAreasCreature(World, 4.0f, 0.0f);
	ACataclysmEnemyCharacter* Beside = RowAreasCreature(World, 6.0f, 1.6f);
	ACataclysmEnemyCharacter* Past = RowAreasCreature(World, 10.0f, 0.0f);
	if (!TestTrue(TEXT("set-up: a player with a strike and three creatures"), Skill && OnIt && Beside && Past))
	{
		return false;
	}
	Its->SetPoolActions({RowAreasAction(ECataclysmNearbyAction::SmiteLineByHit,
										UCataclysmAbilitySystemComponent::SmiteLineByHitAction, 8.0f,
										TEXT("Element.War, Slot.Heavy"))});
	struct FCase { float AreaPercent; bool bStrikesBeside; };
	for (const FCase& Case : {FCase{100.0f, false}, FCase{200.0f, true}})
	{
		Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAreaOfEffectAttribute(), Case.AreaPercent);
		const float OnItHad = RowAreasHealth(OnIt);
		const float BesideHad = RowAreasHealth(Beside);
		const float PastHad = RowAreasHealth(Past);
		Its->ActOnEvent(FName(UCataclysmAbilitySystemComponent::SkillEndEvent), &Skill->SkillTags, /*EventAmount=*/100.0f);
		TestTrue(FString::Printf(TEXT("area %.0f%%: the creature on the line is struck"), Case.AreaPercent),
				 RowAreasHealth(OnIt) < OnItHad);
		TestEqual(FString::Printf(TEXT("**area %.0f%%: the creature 1.6 m beside the line is struck: %s**"), Case.AreaPercent,
								  Case.bStrikesBeside ? TEXT("yes") : TEXT("no")),
				  RowAreasHealth(Beside) < BesideHad, Case.bStrikesBeside);
		TestEqual(FString::Printf(TEXT("area %.0f%%: the creature 2 m past its end is not"), Case.AreaPercent),
				  RowAreasHealth(Past), PastHad, 0.01f);
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
