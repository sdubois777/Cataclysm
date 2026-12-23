// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Data/CataclysmDataRows.h"
#include "Engine/DataTable.h"
#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Engine/World.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * Which player skills' first blows are area attacks, read from the shipped weapon skill table.
 *
 * THE OWNER'S RULE, 2026-12-10: "They should follow the evade rules. Of they're direct attacks them yes, if they're
 * aoes then no". `UCataclysmSkillEffects::IsAreaDamage` decides it from a skill's tags: `Type.AOE.PointBlank` or
 * `Type.AOE.Aura` make the blow area damage, which is not evaded. `Type.AOE.Persistent` alone does not, because it is
 * the tag for the ground a skill leaves.
 *
 * Fourteen skills carried only `Type.AOE.Persistent`. Asked about the five whose first blow hits every enemy in a
 * radius, the owner answered "Yes, all four" for Blood Pyre, Bile Flask, Ashwalk and Vesselstep, which now carry
 * `Type.AOE.PointBlank` as well, and that Suppressing Fire stays evadable, "as its text says". The other nine are
 * charges, throws and skills whose blow strikes one target, and keep an evadable first blow.
 *
 * THESE READ `DT_WeaponSkills`, the table the game grants skills from, and parse each row's Tags cell as the game does
 * (`UCataclysmSkillShapes::TagsFromCell`). So the window must regenerate the asset from the CSV before they run.
 */

namespace CataclysmAreaSkillRowsTest
{
	struct FRowCase
	{
		const TCHAR* Row;
		const TCHAR* Skill;
	};

	/** The four the owner ruled areas. */
	static const FRowCase RuledAreas[] = {
		{ TEXT("Demonic_Fist_Special"), TEXT("Blood Pyre") },
		{ TEXT("Pestilence_Fist_Special"), TEXT("Bile Flask") },
		{ TEXT("Demonic_Dagger_Movement"), TEXT("Ashwalk") },
		{ TEXT("Demonic_Staff_Movement"), TEXT("Vesselstep") },
	};

	/** Suppressing Fire, ruled evadable, and the nine others that carry only the ground tag. */
	static const FRowCase StillDirect[] = {
		{ TEXT("War_Crossbow_Support"), TEXT("Suppressing Fire") },
		{ TEXT("Demonic_Axe_Movement"), TEXT("Emberhaul") },
		{ TEXT("Demonic_Greataxe_Special"), TEXT("Emberhurl") },
		{ TEXT("War_Greatsword_Special"), TEXT("Sundering Throw") },
		{ TEXT("Demonic_Fist_Movement"), TEXT("Cinder Rush") },
		{ TEXT("Pestilence_Fist_Movement"), TEXT("Retch Rush") },
		{ TEXT("Demonic_Wand_Movement"), TEXT("Foul Wake") },
		{ TEXT("Demonic_Whip_Special"), TEXT("Tether") },
		{ TEXT("Demonic_Warhammer_Support"), TEXT("Groundbreaker") },
		{ TEXT("Demonic_Warhammer_Special"), TEXT("Upthrust") },
	};

	/**
	 * The row's tags as the game parses them, or false when the row is missing or is not the skill it should be. A
	 * mismatch means `DT_WeaponSkills` is older than `game/Data/WeaponSkills.csv`, or a row was renamed.
	 */
	static bool TagsOf(FAutomationTestBase& Test, const UDataTable& Table, const FRowCase& Case,
		FGameplayTagContainer& OutTags)
	{
		const FCataclysmWeaponSkillRow* Found =
			Table.FindRow<FCataclysmWeaponSkillRow>(FName(Case.Row), TEXT("area skill rows"), false);
		if (!Test.TestNotNull(FString::Printf(TEXT("set-up: the row %s exists"), Case.Row), Found)
			|| !Test.TestEqual(FString::Printf(TEXT("set-up: the row %s is %s"), Case.Row, Case.Skill),
				Found->SkillName, FString(Case.Skill)))
		{
			return false;
		}
		OutTags = UCataclysmSkillShapes::TagsFromCell(Found->Tags);
		return Test.TestTrue(FString::Printf(TEXT("set-up: %s carries the ground tag. If not, the row changed"),
								 Case.Skill),
			OutTags.HasTagExact(FGameplayTag::RequestGameplayTag(FName(TEXT("Type.AOE.Persistent")), false)));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFourRuledAreaSkillsTest,
	"Cataclysm.AreaSkillRows.TheFourRuledAreasAreAreaDamage",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFourRuledAreaSkillsTest::RunTest(const FString&)
{
	using namespace CataclysmAreaSkillRowsTest;
	const UDataTable* Table = UCataclysmWeaponSkills::LoadGeneratedTable();
	if (!TestNotNull(TEXT("the weapon skill table"), Table))
	{
		return false;
	}
	for (const FRowCase& Case : RuledAreas)
	{
		FGameplayTagContainer Tags;
		if (TagsOf(*this, *Table, Case, Tags))
		{
			TestTrue(FString::Printf(TEXT("%s's first blow is area damage, so it is not evaded. If not, "
										  "DT_WeaponSkills may be older than the CSV"),
						 Case.Skill),
				UCataclysmSkillEffects::IsAreaDamage(Tags));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGroundOnlySkillsStayDirectTest,
	"Cataclysm.AreaSkillRows.SuppressingFireAndTheOtherNineStayEvadable",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmGroundOnlySkillsStayDirectTest::RunTest(const FString&)
{
	using namespace CataclysmAreaSkillRowsTest;
	const UDataTable* Table = UCataclysmWeaponSkills::LoadGeneratedTable();
	if (!TestNotNull(TEXT("the weapon skill table"), Table))
	{
		return false;
	}
	// THE CONTROL: the same check, on rows that carry the same ground tag and no area tag, answers false. So the test
	// above is a statement about the four rows' tags, not about every row with `Type.AOE.Persistent`.
	for (const FRowCase& Case : StillDirect)
	{
		FGameplayTagContainer Tags;
		if (TagsOf(*this, *Table, Case, Tags))
		{
			TestFalse(FString::Printf(TEXT("%s's first blow is not area damage, so it can be evaded"), Case.Skill),
				UCataclysmSkillEffects::IsAreaDamage(Tags));
		}
	}
	return true;
}

/**
 * Twice the area of effect makes every circle of these skills twice as wide. Eleven of them were left out until 2026-12-23,
 * because their rows had no area tag: Impaler's spikes, and the ten the owner decided on that day ("go with your
 * recommendation"). Grapple's row has none still, and only the mine it leaves grows. Siege Bolt's burst and Thrown Axe's
 * landings, which enchantments give, are asked here as well.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAreaGrowsTheseCirclesTest,
	"Cataclysm.AreaSkillRows.TwiceTheAreaOfEffectDoublesElevenCirclesThatNeverGrewAndTheTwoBurstsOfEnchantments",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmAreaGrowsTheseCirclesTest::RunTest(const FString&)
{
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
	ACataclysmPlayerCharacter* Player = World->SpawnActor<ACataclysmPlayerCharacter>();
	UCataclysmAbilitySystemComponent* Mine = State ? State->GetCataclysmAbilitySystemComponent() : nullptr;
	const UDataTable* Table = UCataclysmWeaponSkills::LoadGeneratedTable();
	if (!TestTrue(TEXT("set-up: a player and the weapon skill table"), Player && Mine && Table))
	{
		return false;
	}
	// A SHOT ASKS ITS FIRER FOR THE STAT LINE, and a player character finds its ability system through its player state.
	Player->SetPlayerState(State);
	Mine->InitAbilityActorInfo(State, Player);

	// THE SKILL OF THAT NAME, GRANTED TO THE PLAYER AS THE GAME STAMPS IT, or null.
	FCataclysmWeaponSkill Row;
	const auto Granted = [this, Mine, Table, &Row](const TCHAR* Type, const TCHAR* Name) -> UCataclysmSkillTemplate*
	{
		const TArray<FCataclysmWeaponSkill> All = UCataclysmWeaponSkills::SkillsOfDamageType(Table, Type);
		const FCataclysmWeaponSkill* Found =
			All.FindByPredicate([Name](const FCataclysmWeaponSkill& Each) { return Each.Name == Name; });
		const TSubclassOf<UCataclysmGameplayAbility> Class =
			Found ? UCataclysmWeaponSkills::TemplateFor(Found->Shape) : TSubclassOf<UCataclysmGameplayAbility>();
		if (!TestNotNull(FString::Printf(TEXT("set-up: %s"), Name), Class.Get()))
		{
			return nullptr;
		}
		Row = *Found;
		const FGameplayAbilitySpec* Spec =
			Mine->FindAbilitySpecFromHandle(Mine->GiveAbility(FGameplayAbilitySpec(Class, 1)));
		UCataclysmSkillTemplate* Skill = Spec ? Cast<UCataclysmSkillTemplate>(Spec->GetPrimaryInstance()) : nullptr;
		if (Skill)
		{
			UCataclysmWeaponSkills::StampOnto(*Skill, Row);
		}
		TestNotNull(FString::Printf(TEXT("set-up: %s is granted"), Name), Skill);
		return Skill;
	};
	const auto Area = [Mine](float Percent)
	{
		Mine->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAreaOfEffectAttribute(), Percent);
	};

	struct FCircle { const TCHAR* Type; const TCHAR* Name; float Metres; };
	for (const FCircle& Each : {
			 FCircle{TEXT("War"), TEXT("Impaler"), 2.0f}, FCircle{TEXT("Death"), TEXT("Nightshade"), 2.0f},
			 FCircle{TEXT("Death"), TEXT("Grasping Dead"), 5.0f}, FCircle{TEXT("Death"), TEXT("Veilstep"), 2.0f},
			 FCircle{TEXT("Chaos"), TEXT("Lurch"), 2.0f}, FCircle{TEXT("Death"), TEXT("Death Rattle"), 5.0f},
			 FCircle{TEXT("Death"), TEXT("Soul Snare"), 4.0f}, FCircle{TEXT("Void"), TEXT("Unmaking"), 4.0f},
			 FCircle{TEXT("Void"), TEXT("Dread Whisper"), 4.0f}})
	{
		UCataclysmSkillTemplate* Skill = Granted(Each.Type, Each.Name);
		if (!Skill)
		{
			continue;
		}
		Area(100.0f);
		TestEqual(FString::Printf(TEXT("%s's circle"), Each.Name), Skill->ScaledRadiusCm(), Each.Metres * 100.0f, 0.1f);
		Area(200.0f);
		TestEqual(FString::Printf(TEXT("**%s's circle with twice the area. If not, DT_WeaponSkills may be older than the CSV**"),
								  Each.Name),
				  Skill->ScaledRadiusCm(), Each.Metres * 200.0f, 0.1f);
	}

	// IMPALER'S, GROWN TO 5 M BY THE WAIT (`GrownBlastRadiusCm` writes the grown figure into the row before the cast).
	if (UCataclysmSkillTemplate* Impaler = Granted(TEXT("War"), TEXT("Impaler")))
	{
		Impaler->Params.RadiusCm = 500.0f;
		TestEqual(TEXT("**and Impaler's grown circle**"), Impaler->ScaledRadiusCm(), 1000.0f, 0.1f);
	}

	// GRAPPLE: THE MINE GROWS AND THE CHARGE'S STRIP DOES NOT.
	if (UCataclysmSkillTemplate* Grapple = Granted(TEXT("War"), TEXT("Grapple")))
	{
		TestEqual(TEXT("Grapple's charge strikes as wide as before"), Grapple->ScaledRadiusCm(), 150.0f, 0.1f);
		const FCataclysmWeaponSkill Left = UCataclysmSkillTemplate::LeftTrapRowFrom(Row);
		TestTrue(TEXT("**its mine's blast is an area**"), UCataclysmSkillEffects::IsAreaDamage(Left.Tags));
		const FGameplayAbilitySpec* Spec =
			Mine->FindAbilitySpecFromHandle(Mine->GiveAbility(FGameplayAbilitySpec(UCataclysmStrikeSkill::StaticClass(), 1)));
		UCataclysmStrikeSkill* Blast = Spec ? Cast<UCataclysmStrikeSkill>(Spec->GetPrimaryInstance()) : nullptr;
		if (TestNotNull(TEXT("set-up: a strike for the blast"), Blast))
		{
			UCataclysmWeaponSkills::StampOnto(*Blast, Left);
			TestEqual(TEXT("**and twice as wide: 6 m**"), Blast->ScaledRadiusCm(), 600.0f, 0.1f);
		}
	}
	if (Granted(TEXT("War"), TEXT("Vanishing Trap")))
	{
		TestFalse(TEXT("CONTROL: Vanishing Trap's blade strikes one enemy and stays a direct blow"),
				  UCataclysmSkillEffects::IsAreaDamage(UCataclysmSkillTemplate::LeftTrapRowFrom(Row).Tags));
	}

	// THE TWO BURSTS OF ENCHANTMENTS.
	UCataclysmProjectileSkill* Axe = Cast<UCataclysmProjectileSkill>(Granted(TEXT("War"), TEXT("Thrown Axe")));
	if (TestNotNull(TEXT("set-up: Thrown Axe throws"), Axe))
	{
		TMap<FName, FCataclysmStatInputs> Stats;
		for (const TPair<const TCHAR*, float>& Line : TArray<TPair<const TCHAR*, float>>{
				 {UCataclysmProjectileSkill::ProjectileSkipRadiusMetresStat, 2.0f},
				 {ACataclysmProjectile::EndBurstMetresStat, 3.0f}})
		{
			FCataclysmStatModifier Worn;
			Worn.Bucket = ECataclysmStatBucket::Flat;
			Worn.Source = ECataclysmModifierSource::Enchantment;
			Worn.Value = Line.Value;
			Stats.FindOrAdd(FName(Line.Key)).Modifiers.Add(Worn);
		}
		Mine->SetStatInputs(MoveTemp(Stats));
		Area(200.0f);
		TestEqual(TEXT("**Thrown Axe's landings, 2 m in the enchantment, strike 4 m wide**"), Axe->SkipRadiusCm(), 400.0f, 0.1f);
		const ACataclysmProjectile* Shot =
			ACataclysmProjectile::Fire(Player, FVector::ZeroVector, FVector(1000.0f, 0.0f, 0.0f), 50.0f, 1000.0f,
									   /*InPierce=*/1, /*bInReturns=*/false, 100.0f, Axe->SkillTags, /*bInBurns=*/false,
									   nullptr, 0.0f, -1.0f, 0.0f, Axe);
		if (TestNotNull(TEXT("set-up: a shot is fired"), Shot))
		{
			TestEqual(TEXT("**and a shot's burst where it stops, 3 m in the enchantment, 6 m**"), Shot->EndBurstRadiusCm,
					  600.0f, 0.1f);
		}
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
