// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmBasicAttack.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmCombatEvents.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmShadowImages.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Data/CataclysmDataRows.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Interface/CataclysmSkillAssignmentWidget.h"
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmItem.h"
#include "Items/CataclysmWeaponSlotsComponent.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * A WORN ENCHANTMENT CAN ADD TAGS TO, AND REMOVE TAGS FROM, THE SKILLS IT REACHES. Ruled by the owner 2026-12-09: "an
 * enchantment can add or remove a skill's tags"; a tag-change row matches the skill's ROW tags only; "modifiers gather
 * against the EFFECTIVE tags". The coordinating session's rulings of 2026-12-10: two columns, a removal wins, `Type.*`
 * and `Keyword.*` only, no condition, and what a skill already made keeps the tags it was made with.
 *
 * HOW IT WORKS. A tag row (`FCataclysmEnchantmentEffectRow::AddsTags`, `RemovesTags`) is gathered by
 * `AccumulateEnchantmentsInto` as an `FCataclysmSkillTagChange` and handed to `SetSkillTagChanges`, which makes every
 * granted skill's `SkillTags` again from the row tags it was stamped with (`StampedSkillTags`). So the hundred or so
 * readers of `SkillTags` read the effective tags without being changed; the few that read a skill's ROW rather than its
 * granted copy ask `EffectiveTagsFor`.
 *
 * THE PLAYER IS A POSSESSED DEMONIC STAFF PLAYER, as `Cataclysm.TooltipCost.` makes one, and the rows in tests 1 to 8
 * are made up. Compel (`Demonic_Staff_Heavy`) carries Type.Spell, Type.Projectile and Type.Ranged; Quarry
 * (`Demonic_Staff_Support`) a 12 second cooldown. Test 9 wears the first real row, Shield Bash's throw, from the shipped
 * tables, on a War shield a possessed player puts on through its equipment. Test 10 does the same with the four rows of
 * issue #3265, on a whip, a dagger and a sword.
 */
namespace CataclysmSkillTagChangeTest
{
	const FName Compel(TEXT("Demonic_Staff_Heavy"));
	const FName Quarry(TEXT("Demonic_Staff_Support"));
	const FName ShieldBash(TEXT("War_Shield_Heavy"));
	const FName ShieldCharge(TEXT("War_Shield_Movement"));
	/** "Your Shield Bash throws your shield up to 8 meters..." (WAR-SHD-H-1): its row name in the shipped tables. */
	const FName ShippedThrow(TEXT("Positive_Your_Shield_Bash_throws_your_shield_up_to_8_mete"));

	FGameplayTag Tag(const TCHAR* Name)
	{
		return FGameplayTag::RequestGameplayTag(FName(Name), /*ErrorIfNotFound=*/false);
	}

	FCataclysmSkillTagChange Change(const TCHAR* Required, const TCHAR* Adds, const TCHAR* Removes)
	{
		FCataclysmSkillTagChange Out;
		Out.RequiredTags = UCataclysmSkillShapes::TagsFromCell(Required);
		Out.Adds = UCataclysmSkillShapes::TagsFromCell(Adds);
		Out.Removes = UCataclysmSkillShapes::TagsFromCell(Removes);
		return Out;
	}

	/** Compel loses Type.Spell and gains Keyword.Stagger: the row the stateful tests wear. */
	FCataclysmSkillTagChange CompelChange()
	{
		return Change(TEXT("Item.Weapon.Staff, Slot.Heavy"), TEXT("Keyword.Stagger"), TEXT("Type.Spell"));
	}

	FCataclysmStatModifier ModifierScopedTo(const TCHAR* Required, float Value = 10.0f)
	{
		FCataclysmStatModifier Out;
		Out.Bucket = ECataclysmStatBucket::Increased;
		Out.Value = Value;
		Out.RequiredTags = UCataclysmSkillShapes::TagsFromCell(Required);
		return Out;
	}

	struct FStaffPlayer
	{
		ACataclysmPlayerState* State = nullptr;
		ACataclysmPlayerCharacter* Character = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
		UCataclysmWeaponSlotsComponent* Slots = nullptr;
		bool IsUsable() const { return State && Character && System && Slots; }
	};

	/** A possessed Demonic Staff player. `Before` is worn before the Staff is equipped, so its skills are granted with it. */
	FStaffPlayer StaffPlayerIn(UWorld* World, const TArray<FCataclysmSkillTagChange>& Before = {})
	{
		FStaffPlayer Out;
		Out.State = World->SpawnActor<ACataclysmPlayerState>();
		APlayerController* Controller = World->SpawnActor<APlayerController>();
		Out.Character = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
		if (!Out.State || !Controller || !Out.Character)
		{
			return Out;
		}
		Controller->SetPlayerState(Out.State);
		Controller->Possess(Out.Character);
		Out.System = Out.State->GetCataclysmAbilitySystemComponent();
		Out.Slots = Out.Character->FindComponentByClass<UCataclysmWeaponSlotsComponent>();
		if (!Out.System || !Out.Slots)
		{
			return Out;
		}
		if (!Before.IsEmpty())
		{
			Out.System->SetSkillTagChanges(TArray<FCataclysmSkillTagChange>(Before));
		}
		Out.Slots->SetDamageType(TEXT("Demonic"));
		Out.Slots->EquipWeaponType(TEXT("Staff"));
		Out.System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
		Out.System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
		Out.State->SetLevelAndExperience(32, 0);
		return Out;
	}

	/** The granted template stamped from `Row`, or null. */
	UCataclysmSkillTemplate* GrantedFrom(UCataclysmAbilitySystemComponent* System, FName Row)
	{
		for (FGameplayAbilitySpec& Spec : System->GetActivatableAbilities())
		{
			UCataclysmSkillTemplate* Template = Cast<UCataclysmSkillTemplate>(Spec.GetPrimaryInstance());
			if (Template && Template->SkillRow == Row)
			{
				return Template;
			}
		}
		return nullptr;
	}

	const FCataclysmWeaponSkill* PoolSkill(const UCataclysmWeaponSlotsComponent* Slots, FName Row)
	{
		return Slots->GetSkillPool().FindByPredicate([Row](const FCataclysmWeaponSkill& Skill) { return Skill.RowName == Row; });
	}

	FString TagsOf(const FGameplayTagContainer& Tags)
	{
		return Tags.ToStringSimple();
	}

	/** The delivery marks of one hit, as its notice states them. */
	struct FMarks
	{
		bool bHeard = false;
		bool bIsMelee = false;
		bool bIsRanged = false;
		bool bIsSpell = false;
		bool bIsArea = false;
	};

	/**
	 * The marks of a hit `Player` lands on `Target` with `Skill`'s tags, as a cast of the skill passes them to
	 * `UCataclysmSkillEffects::ApplyHit`. Read from the hit notice, which copies them from the blow.
	 */
	FMarks MarksOfAHit(UWorld* World, AActor* Player, AActor* Target, const UCataclysmSkillTemplate& Skill)
	{
		FMarks Out;
		UCataclysmCombatEvents* Events = UCataclysmCombatEvents::In(World);
		if (!Events)
		{
			return Out;
		}
		const FDelegateHandle Handle = Events->OnHit.AddLambda(
			[&Out, Player](const FCataclysmHitNotice& Notice)
			{
				if (Notice.Attacker == Player && !Out.bHeard)
				{
					Out.bHeard = true;
					Out.bIsMelee = Notice.bIsMelee;
					Out.bIsRanged = Notice.bIsRanged;
					Out.bIsSpell = Notice.bIsSpell;
					Out.bIsArea = Notice.bArea;
				}
			});
		UCataclysmSkillEffects::ApplyHit(Player, Target, 100.0f, Skill.SkillTagsForStats());
		Events->OnHit.Remove(Handle);
		return Out;
	}
}

// ---------------------------------------------------------------------------
// 1. The effective tags: what is added, what is removed, and which wins
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillTagChangeAddsAndRemovesTest,
	"Cataclysm.SkillTagChange.ATagRowAddsAndRemovesTagsAndARemovalWinsOverAnotherRowsAddition",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSkillTagChangeAddsAndRemovesTest::RunTest(const FString&)
{
	using namespace CataclysmSkillTagChangeTest;
	const FGameplayTagContainer Bash = UCataclysmSkillShapes::TagsFromCell(
		TEXT("Item.Weapon.Shield, Element.War, Type.Strike, Type.Melee, Keyword.CC, Slot.Heavy"));
	if (!TestEqual(TEXT("set-up: Shield Bash's six row tags are known"), Bash.Num(), 6))
	{
		return false;
	}
	const FCataclysmSkillTagChange Throw = Change(TEXT("Item.Weapon.Shield, Slot.Heavy"),
												  TEXT("Type.Projectile, Type.Ranged"), TEXT("Type.Melee, Type.Strike"));

	const FGameplayTagContainer Thrown = UCataclysmStatPipeline::EffectiveSkillTags(Bash, {Throw});
	TestTrue(TEXT("the throw adds Type.Projectile"), Thrown.HasTagExact(Tag(TEXT("Type.Projectile"))));
	TestTrue(TEXT("and Type.Ranged"), Thrown.HasTagExact(Tag(TEXT("Type.Ranged"))));
	TestFalse(TEXT("and removes Type.Melee"), Thrown.HasTagExact(Tag(TEXT("Type.Melee"))));
	TestFalse(TEXT("and Type.Strike"), Thrown.HasTagExact(Tag(TEXT("Type.Strike"))));
	TestTrue(TEXT("and keeps what it names nothing about"), Thrown.HasTagExact(Tag(TEXT("Keyword.CC"))));

	// MODIFIERS FOLLOW: what reads the tags reads the new ones.
	TestTrue(TEXT("a row scoped to Type.Projectile now reaches it"),
			 UCataclysmStatPipeline::ModifierApplies(ModifierScopedTo(TEXT("Type.Projectile")), Thrown));
	TestFalse(TEXT("and a row scoped to Type.Melee no longer does"),
			  UCataclysmStatPipeline::ModifierApplies(ModifierScopedTo(TEXT("Type.Melee")), Thrown));

	// A REMOVAL WINS, whichever order the rows are in.
	const FCataclysmSkillTagChange GivesMelee = Change(TEXT("Item.Weapon.Shield"), TEXT("Type.Melee"), TEXT(""));
	TestFalse(TEXT("a second row adding Type.Melee does not put back what the throw removes"),
			  UCataclysmStatPipeline::EffectiveSkillTags(Bash, {Throw, GivesMelee}).HasTagExact(Tag(TEXT("Type.Melee"))));
	TestFalse(TEXT("nor with the rows the other way round"),
			  UCataclysmStatPipeline::EffectiveSkillTags(Bash, {GivesMelee, Throw}).HasTagExact(Tag(TEXT("Type.Melee"))));

	// CONTROLS.
	TestTrue(TEXT("CONTROL: with no row the tags are the row's"), UCataclysmStatPipeline::EffectiveSkillTags(Bash, {}) == Bash);
	const FCataclysmSkillTagChange OnABow = Change(TEXT("Item.Weapon.Bow"), TEXT("Type.Projectile"), TEXT("Type.Melee"));
	TestTrue(TEXT("CONTROL: a row whose required tags the skill lacks changes nothing"),
			 UCataclysmStatPipeline::EffectiveSkillTags(Bash, {OnABow}) == Bash);
	const FCataclysmSkillTagChange NoScope = Change(TEXT(""), TEXT("Type.Projectile"), TEXT(""));
	TestTrue(TEXT("CONTROL: and a row with no required tags reaches no skill"),
			 UCataclysmStatPipeline::EffectiveSkillTags(Bash, {NoScope}) == Bash);
	AddInfo(FString::Printf(TEXT("SKILL TAG CHANGE: Shield Bash %s becomes %s"), *TagsOf(Bash), *TagsOf(Thrown)));
	return true;
}

// ---------------------------------------------------------------------------
// 2. A row matches the skill's row tags, never what another row added
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillTagChangeMatchesRowTagsTest,
	"Cataclysm.SkillTagChange.ARowReachesASkillByItsRowTagsAndNotByATagAnotherRowAdded",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSkillTagChangeMatchesRowTagsTest::RunTest(const FString&)
{
	using namespace CataclysmSkillTagChangeTest;
	const FGameplayTagContainer Bash =
		UCataclysmSkillShapes::TagsFromCell(TEXT("Item.Weapon.Shield, Type.Strike, Type.Melee, Slot.Heavy"));
	const FGameplayTagContainer Bolt =
		UCataclysmSkillShapes::TagsFromCell(TEXT("Item.Weapon.Shield, Type.Projectile, Type.Ranged, Slot.Special"));
	const FCataclysmSkillTagChange Throw = Change(TEXT("Item.Weapon.Shield, Slot.Heavy"),
												  TEXT("Type.Projectile, Type.Ranged"), TEXT("Type.Melee, Type.Strike"));
	const FCataclysmSkillTagChange OnProjectiles = Change(TEXT("Type.Projectile"), TEXT("Keyword.Stagger"), TEXT(""));

	const FGameplayTagContainer Thrown = UCataclysmStatPipeline::EffectiveSkillTags(Bash, {Throw, OnProjectiles});
	TestTrue(TEXT("set-up: the throw made Shield Bash a projectile"), Thrown.HasTagExact(Tag(TEXT("Type.Projectile"))));
	TestFalse(TEXT("a row requiring Type.Projectile does not reach it: its ROW tags hold no Type.Projectile"),
			  Thrown.HasTagExact(Tag(TEXT("Keyword.Stagger"))));
	TestFalse(TEXT("nor with the rows the other way round"),
			  UCataclysmStatPipeline::EffectiveSkillTags(Bash, {OnProjectiles, Throw})
				  .HasTagExact(Tag(TEXT("Keyword.Stagger"))));
	TestTrue(TEXT("CONTROL: the same row reaches a skill whose own row holds Type.Projectile"),
			 UCataclysmStatPipeline::EffectiveSkillTags(Bolt, {Throw, OnProjectiles})
				 .HasTagExact(Tag(TEXT("Keyword.Stagger"))));
	return true;
}

// ---------------------------------------------------------------------------
// 3. A tag row is gathered as a change, and grants no stat and no action
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillTagChangeIsGatheredTest,
	"Cataclysm.SkillTagChange.ATagRowIsGatheredAsAChangeAndGrantsNoStatAndNoAction",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSkillTagChangeIsGatheredTest::RunTest(const FString&)
{
	using namespace CataclysmSkillTagChangeTest;
	FCataclysmEnchantmentEffectRow Row;
	Row.Enchantment = TEXT("Positive_A_made_up_throw");
	Row.RequiredTags = TEXT("Item.Weapon.Shield, Slot.Heavy");
	Row.AddsTags = TEXT("Type.Projectile, Type.Ranged");
	Row.RemovesTags = TEXT("Type.Melee, Type.Strike");
	const TArray<FCataclysmEnchantmentEffectRow> Rows = {Row};

	TMap<FName, TArray<FCataclysmStatModifier>> Totals;
	TArray<FCataclysmPoolAction> Actions;
	TArray<FCataclysmSkillTagChange> Changes;
	const int32 Added = UCataclysmItemModifiers::AccumulateEnchantmentsInto(
		Totals, TArray<FCataclysmItem>(), UCataclysmItemModifiers::LoadEnchantmentEffectTable(),
		UCataclysmDropRoll::LoadPositiveEnchantmentTable(), UCataclysmDropRoll::LoadNegativeEnchantmentTable(),
		&Actions, &Rows, &Changes);

	if (!TestEqual(TEXT("one change is gathered"), Changes.Num(), 1))
	{
		return false;
	}
	TestTrue(TEXT("its required tags are the row's"),
			 Changes[0].RequiredTags == UCataclysmSkillShapes::TagsFromCell(TEXT("Item.Weapon.Shield, Slot.Heavy")));
	TestTrue(TEXT("and what it adds"), Changes[0].Adds == UCataclysmSkillShapes::TagsFromCell(TEXT("Type.Projectile, Type.Ranged")));
	TestTrue(TEXT("and what it removes"), Changes[0].Removes == UCataclysmSkillShapes::TagsFromCell(TEXT("Type.Melee, Type.Strike")));
	TestEqual(TEXT("it adds no modifier"), Added, 0);
	TestEqual(TEXT("to no stat"), Totals.Num(), 0);
	TestEqual(TEXT("and no action"), Actions.Num(), 0);

	// CONTROL: a caller that asks for no changes is given none, and still no stat.
	TMap<FName, TArray<FCataclysmStatModifier>> Skipped;
	TestEqual(TEXT("CONTROL: with no list to fill, still no modifier"),
			  UCataclysmItemModifiers::AccumulateEnchantmentsInto(
				  Skipped, TArray<FCataclysmItem>(), UCataclysmItemModifiers::LoadEnchantmentEffectTable(),
				  UCataclysmDropRoll::LoadPositiveEnchantmentTable(), UCataclysmDropRoll::LoadNegativeEnchantmentTable(),
				  nullptr, &Rows),
			  0);
	return true;
}

// ---------------------------------------------------------------------------
// 4. Wearing remakes every granted skill; taking it off restores the row tags
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillTagChangeRemakesGrantedSkillsTest,
	"Cataclysm.SkillTagChange.WornRowsRemakeTheGrantedSkillsTagsAndTakingThemOffRestoresTheRows",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSkillTagChangeRemakesGrantedSkillsTest::RunTest(const FString&)
{
	using namespace CataclysmSkillTagChangeTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FStaffPlayer Player = StaffPlayerIn(World);
	UCataclysmSkillTemplate* Heavy = Player.IsUsable() ? GrantedFrom(Player.System, Compel) : nullptr;
	UCataclysmSkillTemplate* Support = Player.IsUsable() ? GrantedFrom(Player.System, Quarry) : nullptr;
	if (!TestTrue(TEXT("set-up: a Staff player granted Compel and Quarry"), Heavy && Support))
	{
		return false;
	}
	const FGameplayTagContainer HeavyRow = Heavy->SkillTags;
	const FGameplayTagContainer SupportRow = Support->SkillTags;
	TestTrue(TEXT("set-up: Compel's row holds Type.Spell"), HeavyRow.HasTagExact(Tag(TEXT("Type.Spell"))));

	// A HIT COMPEL DELIVERS CARRIES THE MARKS OF ITS TAGS: the coordinating session's condition of 2026-12-10, for the
	// owner's point about Shield Bash, whose thrown blow must be a ranged one and not a melee one. Here the mark that
	// changes is the spell mark. The attacker is given attack and spell damage, as a blow that deals nothing is never
	// announced; the target is a monster with health to spare.
	Player.System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
	Player.System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetSpellDamageAttribute(), 100.0f);
	ACataclysmEnemyCharacter* Target =
		World->SpawnActor<ACataclysmEnemyCharacter>(FVector(200.0f, 0.0f, 0.0f), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("set-up: a target"), Target))
	{
		return false;
	}
	Target->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
	Target->SetHealth(1000000.0f);
	const FMarks RowHit = MarksOfAHit(World, Player.Character, Target, *Heavy);
	TestTrue(TEXT("CONTROL: a hit Compel delivers with no row worn is heard"), RowHit.bHeard);
	TestTrue(TEXT("CONTROL: and is a spell"), RowHit.bIsSpell);
	TestTrue(TEXT("CONTROL: and ranged"), RowHit.bIsRanged);

	Player.System->SetSkillTagChanges({CompelChange()});
	const FMarks WornHit = MarksOfAHit(World, Player.Character, Target, *Heavy);
	TestTrue(TEXT("worn: a hit Compel delivers is heard"), WornHit.bHeard);
	TestFalse(TEXT("worn: and is no longer a spell"), WornHit.bIsSpell);
	TestTrue(TEXT("worn: and is still ranged, which the row does not touch"), WornHit.bIsRanged);
	TestFalse(TEXT("worn: and is not melee"), WornHit.bIsMelee);
	TestFalse(TEXT("worn: Compel loses Type.Spell"), Heavy->SkillTags.HasTagExact(Tag(TEXT("Type.Spell"))));
	TestTrue(TEXT("and gains Keyword.Stagger"), Heavy->SkillTags.HasTagExact(Tag(TEXT("Keyword.Stagger"))));
	TestFalse(TEXT("so a row scoped to Type.Spell no longer reaches it"),
			  UCataclysmStatPipeline::ModifierApplies(ModifierScopedTo(TEXT("Type.Spell")), Heavy->SkillTagsForStats()));
	TestTrue(TEXT("and one scoped to Keyword.Stagger does"),
			 UCataclysmStatPipeline::ModifierApplies(ModifierScopedTo(TEXT("Keyword.Stagger")), Heavy->SkillTagsForStats()));
	TestTrue(TEXT("CONTROL: Quarry, which the row does not reach, keeps its row tags"), Support->SkillTags == SupportRow);
	TestTrue(TEXT("the row tags are kept apart"), Heavy->StampedSkillTags == HeavyRow);

	Player.System->SetSkillTagChanges({});
	TestTrue(TEXT("taken off: Compel's tags are its row's again"), Heavy->SkillTags == HeavyRow);
	TestTrue(TEXT("so the row scoped to Type.Spell reaches it again"),
			 UCataclysmStatPipeline::ModifierApplies(ModifierScopedTo(TEXT("Type.Spell")), Heavy->SkillTagsForStats()));
	AddInfo(FString::Printf(TEXT("SKILL TAG CHANGE: Compel %s"), *TagsOf(HeavyRow)));
	return true;
}

// ---------------------------------------------------------------------------
// 5. A remake in the middle of a use keeps that use's Fervour mark
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillTagChangeKeepsSpentFervourTest,
	"Cataclysm.SkillTagChange.ARemakeDuringAUseKeepsTheMarkThatTheUseSpentFervour",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSkillTagChangeKeepsSpentFervourTest::RunTest(const FString&)
{
	using namespace CataclysmSkillTagChangeTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FStaffPlayer Player = StaffPlayerIn(World);
	UCataclysmSkillTemplate* Heavy = Player.IsUsable() ? GrantedFrom(Player.System, Compel) : nullptr;
	const FGameplayTag Spent = UCataclysmSkillTemplate::SpentFervourTag();
	if (!TestTrue(TEXT("set-up: Compel is granted and the Fervour mark is a tag"), Heavy && Spent.IsValid()))
	{
		return false;
	}
	Heavy->SkillTags.AddTag(Spent); // As `MarkTheUseAsSpendingFervour` puts it on for a use that spent Fervour.

	Player.System->SetSkillTagChanges({CompelChange()});
	TestTrue(TEXT("a row worn mid-use keeps the mark"), Heavy->SkillTags.HasTagExact(Spent));
	TestTrue(TEXT("and still changes the tags"), Heavy->SkillTags.HasTagExact(Tag(TEXT("Keyword.Stagger"))));
	Player.System->SetSkillTagChanges({});
	TestTrue(TEXT("and one taken off mid-use keeps it too"), Heavy->SkillTags.HasTagExact(Spent));
	TestFalse(TEXT("CONTROL: the mark is not one of the row tags"), Heavy->StampedSkillTags.HasTagExact(Spent));
	return true;
}

// ---------------------------------------------------------------------------
// 6. A skill granted while the rows are worn is granted with them
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillTagChangeAtGrantTest,
	"Cataclysm.SkillTagChange.ASkillGrantedWhileARowIsWornIsGrantedWithItsChange",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSkillTagChangeAtGrantTest::RunTest(const FString&)
{
	using namespace CataclysmSkillTagChangeTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FStaffPlayer Player = StaffPlayerIn(World, {CompelChange()});
	UCataclysmSkillTemplate* Heavy = Player.IsUsable() ? GrantedFrom(Player.System, Compel) : nullptr;
	if (!TestNotNull(TEXT("set-up: Compel is granted"), Heavy))
	{
		return false;
	}
	TestEqual(TEXT("set-up: the row is still worn after the Staff is equipped"), Player.System->GetSkillTagChanges().Num(), 1);
	TestFalse(TEXT("Compel is granted without Type.Spell"), Heavy->SkillTags.HasTagExact(Tag(TEXT("Type.Spell"))));
	TestTrue(TEXT("and with Keyword.Stagger"), Heavy->SkillTags.HasTagExact(Tag(TEXT("Keyword.Stagger"))));
	TestTrue(TEXT("CONTROL: its row tags hold Type.Spell"), Heavy->StampedSkillTags.HasTagExact(Tag(TEXT("Type.Spell"))));
	return true;
}

// ---------------------------------------------------------------------------
// The skill-assignment screen shows a Heavy's use time where its cooldown was (2026-12-16)
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHeavyNoCooldownScreenTest,
	"Cataclysm.HeavyNoCooldown.TheAssignmentScreenShowsAHeavysUseTime",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A Heavy has no cooldown since 2026-12-16 ("No cooldown, slower swing (Recommended)"); its use time is what keeps its
 * next use waiting, so the skill-assignment screen's cost line states it: "No cooldown; each use takes X s.", the
 * holder's swing with the skill's tags times the row's use time. A Demonic Staff's Heavy at an attack speed of 2, a
 * swing of 0.5 s. THE CONTROL is the Staff's Special, which has a cooldown, so its line states the cooldown and no use
 * time. (Not the basic attack, as this said first: no weapon skill row is a basic attack, so the pool holds none.)
 */
bool FCataclysmHeavyNoCooldownScreenTest::RunTest(const FString&)
{
	using namespace CataclysmSkillTagChangeTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FStaffPlayer Player = StaffPlayerIn(World);
	const auto InSlot = [&Player](ECataclysmAbilitySlot Slot)
	{
		return Player.Slots->GetSkillPool().FindByPredicate(
			[Slot](const FCataclysmWeaponSkill& Skill) { return Skill.Slot == Slot; });
	};
	const FCataclysmWeaponSkill* Heavy = Player.IsUsable() ? InSlot(ECataclysmAbilitySlot::Heavy) : nullptr;
	const FCataclysmWeaponSkill* Special = Player.IsUsable() ? InSlot(ECataclysmAbilitySlot::Special) : nullptr;
	if (!TestNotNull(TEXT("set-up: the Staff's pool holds a Heavy"), Heavy)
		|| !TestNotNull(TEXT("set-up: and a Special"), Special)
		|| !TestTrue(*FString::Printf(TEXT("set-up: %s states a use time above one swing: %.2f"), *Heavy->Name,
									  Heavy->UseTime), Heavy->UseTime > 1.0f))
	{
		return false;
	}
	Player.System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackSpeedAttribute(), 2.0f);
	const float Swing = UCataclysmBasicAttack::SecondsBetweenSwingsForTags(Player.System, Heavy->Tags);
	TestEqual(TEXT("set-up: a swing at an attack speed of 2 is 0.5 s"), Swing, 0.5f, 0.001f);

	const FString HeavyLine = UCataclysmSkillAssignmentWidget::CostLineFor(*Heavy, Player.State);
	const FString Expected = FString::Printf(TEXT("No cooldown; each use takes %.2f s."), Swing * Heavy->UseTime);
	TestTrue(*FString::Printf(TEXT("**the Heavy's line states its use time, \"%s\": %s**"), *Expected, *HeavyLine),
		HeavyLine.Contains(Expected));
	const FString SpecialLine = UCataclysmSkillAssignmentWidget::CostLineFor(*Special, Player.State);
	TestTrue(*FString::Printf(TEXT("control: the Special's states its cooldown and no use time: %s"), *SpecialLine),
		SpecialLine.Contains(TEXT(" s cooldown")) && !SpecialLine.Contains(TEXT("each use takes")));
	return true;
}

// ---------------------------------------------------------------------------
// 7. The skill-assignment screen prices a skill with the effective tags
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillTagChangePriceTest,
	"Cataclysm.SkillTagChange.TheAssignmentScreenPricesASkillWithTheTagsTheWornRowsGiveIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSkillTagChangePriceTest::RunTest(const FString&)
{
	using namespace CataclysmSkillTagChangeTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FStaffPlayer Player = StaffPlayerIn(World);
	const FCataclysmWeaponSkill* Skill = Player.IsUsable() ? PoolSkill(Player.Slots, Quarry) : nullptr;
	if (!TestNotNull(TEXT("set-up: the Staff's pool holds Quarry"), Skill))
	{
		return false;
	}
	// A FLAT 100 COOLDOWN REDUCTION SCOPED TO A TAG QUARRY'S ROW LACKS: it halves the cooldown only of a skill a row
	// gives the tag. Flat, as the game's cooldown reduction rows are (`CooldownAfterReduction`).
	TMap<FName, FCataclysmStatInputs> Stats;
	FCataclysmStatModifier Reduction = ModifierScopedTo(TEXT("Keyword.Stagger"), 100.0f);
	Reduction.Bucket = ECataclysmStatBucket::Flat;
	Stats.FindOrAdd(FName(TEXT("cooldown_reduction"))).Modifiers.Add(Reduction);
	Player.System->SetStatInputs(MoveTemp(Stats));

	const FString Without = UCataclysmSkillAssignmentWidget::CostLineFor(*Skill, Player.State);
	Player.System->SetSkillTagChanges(
		{Change(TEXT("Item.Weapon.Staff, Slot.Support"), TEXT("Keyword.Stagger"), TEXT(""))});
	const FString With = UCataclysmSkillAssignmentWidget::CostLineFor(*Skill, Player.State);
	TestTrue(TEXT("CONTROL: with no row worn, the 12 second cooldown stands"), Without.Contains(TEXT(" 12 s cooldown")));
	TestTrue(TEXT("with the row worn, the reduction reaches it and the line states 6 seconds"),
			 With.Contains(TEXT(" 6 s cooldown")));
	AddInfo(FString::Printf(TEXT("SKILL TAG CHANGE: without \"%s\"; with \"%s\""), *Without, *With));
	return true;
}

// ---------------------------------------------------------------------------
// 8. A reader of the skill's row asks for the holder's effective tags
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillTagChangeRowReaderTest,
	"Cataclysm.SkillTagChange.AReaderOfTheSkillsRowAsksForTheHoldersEffectiveTags",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSkillTagChangeRowReaderTest::RunTest(const FString&)
{
	using namespace CataclysmSkillTagChangeTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FStaffPlayer Player = StaffPlayerIn(World);
	const FCataclysmWeaponSkill* Skill = Player.IsUsable() ? PoolSkill(Player.Slots, Compel) : nullptr;
	if (!TestNotNull(TEXT("set-up: the Staff's pool holds Compel"), Skill))
	{
		return false;
	}
	// AN AFTERIMAGE REPEATS AN ATTACK AND NEVER A SPELL (`UCataclysmShadowImages::IsAnAttack`), reading the skill's row.
	TestFalse(TEXT("CONTROL: Compel's row is a spell, so it is no attack"), UCataclysmShadowImages::IsAnAttack(*Skill));
	TestFalse(TEXT("CONTROL: nor for its holder, with no row worn"),
			  UCataclysmShadowImages::IsAnAttack(*Skill, Player.Character));
	Player.System->SetSkillTagChanges({CompelChange()});
	TestTrue(TEXT("with a row worn that removes Type.Spell, it is an attack for its holder"),
			 UCataclysmShadowImages::IsAnAttack(*Skill, Player.Character));
	TestFalse(TEXT("and still not for a reader that names no holder"), UCataclysmShadowImages::IsAnAttack(*Skill));
	return true;
}

// ---------------------------------------------------------------------------
// 9. The shipped Shield Bash throw, worn: Shield Bash becomes a ranged projectile, and comes back when it is taken off
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillTagChangeShippedThrowTest,
	"Cataclysm.SkillTagChange.TheShippedShieldBashThrowWornMakesShieldBashARangedProjectileAndTakingItOffRestoresIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * THE OWNER'S RULING ITSELF, WORN AS A PLAYER WEARS IT: a War shield carrying "Your Shield Bash throws your shield up to 8
 * meters" (WAR-SHD-H-1), whose three rows are read from the shipped DT_EnchantmentEffects, put on through the player's
 * equipment component, so `ACataclysmPlayerCharacter::OnEquipmentChanged` refreshes the attributes and refills the
 * skills. Worn, Shield Bash holds Type.Projectile and Type.Ranged and neither Type.Melee nor Type.Strike. Taken off, by
 * putting a plain War shield back in that hand, its tags are its row's again.
 *
 * THE SAME SHIELD BASH THROUGHOUT. A plain War shield goes on first and grants the Shield's skills. Swapping it for the
 * enchanted shield, and back, changes no worn weapon type and no skill, so the refill keeps those grants
 * (`UCataclysmWeaponSlotsComponent::FillSlotsFromWeaponTypes`, issue #3215), and only `SetSkillTagChanges`'s remake of
 * the granted skills changes their tags. The test checks the grant is the same object, so it says which path it took.
 * A player who takes the shield off and wears none has no Shield Bash to read.
 *
 * CONTROL: Shield Charge (`War_Shield_Movement`), which the rows' "Item.Weapon.Shield, Element.War, Slot.Heavy" does not
 * reach, keeps its row tags while the throw is worn.
 */
bool FCataclysmSkillTagChangeShippedThrowTest::RunTest(const FString&)
{
	using namespace CataclysmSkillTagChangeTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
	APlayerController* Controller = World->SpawnActor<APlayerController>();
	ACataclysmPlayerCharacter* Character =
		World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
	if (!TestTrue(TEXT("set-up: a player state, a controller and a character"), State && Controller && Character))
	{
		return false;
	}
	Controller->SetPlayerState(State);
	Controller->Possess(Character);
	State->SetLevelAndExperience(32, 0);
	UCataclysmAbilitySystemComponent* System = State->GetCataclysmAbilitySystemComponent();
	UCataclysmEquipmentComponent* Equipment = Character->GetEquipment();
	if (!TestTrue(TEXT("set-up: its ability system and equipment"), System && Equipment))
	{
		return false;
	}

	// A WAR SHIELD, plain or carrying the shipped benefit beside a drawback that has no effect row.
	const auto WarShield = [](bool bThrow)
	{
		FCataclysmItem Shield;
		Shield.Base = FName(TEXT("Weapon_Shield"));
		Shield.GearLevel = 0;
		Shield.DamageTypes = {FName(TEXT("War"))};
		if (bThrow)
		{
			FCataclysmRolledEnchantment Rolled;
			Rolled.Positive = ShippedThrow;
			Rolled.Negative = FName(TEXT("Negative_Can_t_use_a_basic_attack"));
			Shield.Enchantments.Add(Rolled);
			Shield.EnchantmentCount = 1;
		}
		return Shield;
	};
	const auto Wear = [this, Equipment](const FCataclysmItem& Shield, const TCHAR* What)
	{
		FCataclysmItem Removed;
		FCataclysmItem AlsoRemoved;
		const ECataclysmEquipResult Result =
			Equipment->EquipInto(Shield, ECataclysmGearSlot::Weapon1, Removed, AlsoRemoved);
		return TestTrue(*FString::Printf(TEXT("set-up: %s goes on"), What),
						Result == ECataclysmEquipResult::Equipped || Result == ECataclysmEquipResult::Swapped);
	};

	Equipment->UnequipEverything();
	if (!Wear(WarShield(false), TEXT("a plain War shield")))
	{
		return false;
	}
	UCataclysmSkillTemplate* Bash = GrantedFrom(System, ShieldBash);
	UCataclysmSkillTemplate* Charge = GrantedFrom(System, ShieldCharge);
	if (!TestTrue(TEXT("set-up: the plain shield grants Shield Bash and Shield Charge"), Bash && Charge))
	{
		return false;
	}
	const FGameplayTagContainer BashRow = Bash->SkillTags;
	const FGameplayTagContainer ChargeRow = Charge->SkillTags;
	if (!TestTrue(TEXT("set-up: Shield Bash's row holds Type.Melee and Type.Strike and no Type.Projectile"),
				  BashRow.HasTagExact(Tag(TEXT("Type.Melee"))) && BashRow.HasTagExact(Tag(TEXT("Type.Strike")))
					  && !BashRow.HasTagExact(Tag(TEXT("Type.Projectile")))))
	{
		return false;
	}

	// WORN.
	if (!Wear(WarShield(true), TEXT("the War shield carrying the throw")))
	{
		return false;
	}
	TestEqual(TEXT("worn: the equipment refresh handed over one tag change, from the shipped rows"),
			  System->GetSkillTagChanges().Num(), 1);
	TestTrue(TEXT("worn: the swap kept the same Shield Bash granted"), GrantedFrom(System, ShieldBash) == Bash);
	TestTrue(TEXT("worn: Shield Bash holds Type.Projectile"), Bash->SkillTags.HasTagExact(Tag(TEXT("Type.Projectile"))));
	TestTrue(TEXT("worn: and Type.Ranged"), Bash->SkillTags.HasTagExact(Tag(TEXT("Type.Ranged"))));
	TestFalse(TEXT("worn: and not Type.Melee"), Bash->SkillTags.HasTagExact(Tag(TEXT("Type.Melee"))));
	TestFalse(TEXT("worn: and not Type.Strike"), Bash->SkillTags.HasTagExact(Tag(TEXT("Type.Strike"))));
	TestTrue(TEXT("worn: a reader of its row is given the same tags"),
			 UCataclysmAbilitySystemComponent::EffectiveTagsIn(BashRow, System) == Bash->SkillTags);
	TestTrue(TEXT("CONTROL: Shield Charge, which the rows do not reach, keeps its row tags"),
			 GrantedFrom(System, ShieldCharge) == Charge && Charge->SkillTags == ChargeRow);
	AddInfo(FString::Printf(TEXT("SKILL TAG CHANGE: shipped throw worn, Shield Bash %s becomes %s"), *TagsOf(BashRow),
							*TagsOf(Bash->SkillTags)));

	// TAKEN OFF: the plain shield goes back in that hand.
	if (!Wear(WarShield(false), TEXT("the plain War shield, back in place of the throw")))
	{
		return false;
	}
	TestEqual(TEXT("taken off: the refresh hands over no tag change"), System->GetSkillTagChanges().Num(), 0);
	TestTrue(TEXT("taken off: the same Shield Bash is still granted"), GrantedFrom(System, ShieldBash) == Bash);
	TestTrue(TEXT("taken off: Shield Bash's tags are its row's again"), Bash->SkillTags == BashRow);
	return true;
}

// ---------------------------------------------------------------------------
// 10. The four rows that turn a skill for one enemy into one for an area: the skill is tagged so while they are worn
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillTagChangeAreaRowsTest,
	"Cataclysm.SkillTagChange.TheFourRowsThatMakeASkillStrikeAnAreaTagItPointBlankWhileWornAndNotAfter",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * ISSUE #3265. The owner's rule of 2026-12-09 is that tags tie systems together: a row scoped to a tag must reach every
 * skill that does what the tag says. Snare Line, Gut Wire, Quench and Flaying Lash each strike one enemy or a narrow arc by
 * their rows, and each has a shipped enchantment that makes it strike an area. Each of those enchantments has a tag row
 * adding `Type.AOE.PointBlank` since 2026-12-21; Flaying Lash's 60 degree fan takes it too, ruled that day, "as it starts
 * at the player".
 *
 * EACH IS WORN AS A PLAYER WEARS IT, from the shipped tables on a weapon of the skill's own element, as test 9 does. WORN:
 * the skill holds the tag and every tag its row gives it, a row scoped to the tag reaches it, and a hit of it is area
 * damage. CONTROLS: with a plain weapon of the same kind first, and with one put back after, none of the three is so and
 * the tags are the row's.
 */
bool FCataclysmSkillTagChangeAreaRowsTest::RunTest(const FString&)
{
	using namespace CataclysmSkillTagChangeTest;
	struct FCase
	{
		const TCHAR* Skill;
		const TCHAR* Row;
		const TCHAR* Base;
		const TCHAR* Element;
		const TCHAR* Enchantment;
	};
	const FCase Cases[] = {
		{TEXT("Snare Line"), TEXT("War_Whip_Special"), TEXT("Weapon_Whip"), TEXT("War"),
		 TEXT("Positive_Your_Snare_Line_seizes_every_enemy_within_4_mete")},
		{TEXT("Gut Wire"), TEXT("War_Dagger_Heavy"), TEXT("Weapon_Dagger"), TEXT("War"),
		 TEXT("Positive_Your_Gut_Wire_cuts_every_enemy_within_1_meter_of")},
		{TEXT("Quench"), TEXT("Demonic_Sword_Heavy"), TEXT("Weapon_Sword"), TEXT("Demonic"),
		 TEXT("Positive_Quench_cuts_a_full_circle_around_you_but_deals")},
		{TEXT("Flaying Lash"), TEXT("War_Whip_Heavy"), TEXT("Weapon_Whip"), TEXT("War"),
		 TEXT("Positive_Your_Flaying_Lash_cracks_through_every_enemy_in")},
	};

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
	APlayerController* Controller = World->SpawnActor<APlayerController>();
	ACataclysmPlayerCharacter* Character =
		World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
	ACataclysmEnemyCharacter* Target =
		World->SpawnActor<ACataclysmEnemyCharacter>(FVector(200.0f, 0.0f, 0.0f), FRotator::ZeroRotator);
	if (!TestTrue(TEXT("set-up: a player state, a controller, a character and an enemy"),
				  State && Controller && Character && Target))
	{
		return false;
	}
	Target->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
	Target->SetHealth(1000000.0f);
	Controller->SetPlayerState(State);
	Controller->Possess(Character);
	State->SetLevelAndExperience(32, 0);
	UCataclysmAbilitySystemComponent* System = State->GetCataclysmAbilitySystemComponent();
	UCataclysmEquipmentComponent* Equipment = Character->GetEquipment();
	if (!TestTrue(TEXT("set-up: its ability system and equipment"), System && Equipment))
	{
		return false;
	}

	const FGameplayTag Area = Tag(UCataclysmSkillEffects::PointBlankAreaTagName);
	const FCataclysmStatModifier OnAreas = ModifierScopedTo(UCataclysmSkillEffects::PointBlankAreaTagName);
	for (const FCase& Each : Cases)
	{
		const auto Wear = [this, Equipment, &Each](bool bEnchanted)
		{
			FCataclysmItem Weapon;
			Weapon.Base = FName(Each.Base);
			Weapon.GearLevel = 0;
			Weapon.DamageTypes = {FName(Each.Element)};
			if (bEnchanted)
			{
				FCataclysmRolledEnchantment Rolled;
				Rolled.Positive = FName(Each.Enchantment);
				Rolled.Negative = FName(TEXT("Negative_Can_t_use_a_basic_attack"));
				Weapon.Enchantments.Add(Rolled);
				Weapon.EnchantmentCount = 1;
			}
			FCataclysmItem Removed;
			FCataclysmItem AlsoRemoved;
			const ECataclysmEquipResult Result =
				Equipment->EquipInto(Weapon, ECataclysmGearSlot::Weapon1, Removed, AlsoRemoved);
			return TestTrue(*FString::Printf(TEXT("set-up: %s's weapon goes on"), Each.Skill),
							Result == ECataclysmEquipResult::Equipped || Result == ECataclysmEquipResult::Swapped);
		};
		Equipment->UnequipEverything();
		if (!Wear(false))
		{
			return false;
		}
		const UCataclysmSkillTemplate* Plain = GrantedFrom(System, FName(Each.Row));
		if (!TestNotNull(*FString::Printf(TEXT("set-up: a plain weapon grants %s"), Each.Skill), Plain))
		{
			return false;
		}
		const FGameplayTagContainer RowTags = Plain->SkillTags;
		TestFalse(*FString::Printf(TEXT("CONTROL: %s's own row holds no point-blank tag"), Each.Skill),
				  RowTags.HasTagExact(Area));
		TestFalse(*FString::Printf(TEXT("CONTROL: a row scoped to it does not reach %s"), Each.Skill),
				  UCataclysmStatPipeline::ModifierApplies(OnAreas, Plain->SkillTagsForStats()));
		const FMarks PlainHit = MarksOfAHit(World, Character, Target, *Plain);
		TestTrue(*FString::Printf(TEXT("CONTROL: a hit of %s is heard and is not area damage"), Each.Skill),
				 PlainHit.bHeard && !PlainHit.bIsArea);

		// WORN.
		if (!Wear(true))
		{
			return false;
		}
		const UCataclysmSkillTemplate* Worn = GrantedFrom(System, FName(Each.Row));
		if (!TestNotNull(*FString::Printf(TEXT("worn: %s is still granted"), Each.Skill), Worn))
		{
			return false;
		}
		TestTrue(*FString::Printf(TEXT("WORN: %s HOLDS THE POINT-BLANK TAG. If not, DT_EnchantmentEffects is older than "
									   "the CSV"), Each.Skill), Worn->SkillTags.HasTagExact(Area));
		TestTrue(*FString::Printf(TEXT("worn: and %s keeps every tag of its row, with that one more"), Each.Skill),
				 Worn->SkillTags.HasAllExact(RowTags) && Worn->SkillTags.Num() == RowTags.Num() + 1);
		TestTrue(*FString::Printf(TEXT("worn: a row scoped to the tag reaches %s"), Each.Skill),
				 UCataclysmStatPipeline::ModifierApplies(OnAreas, Worn->SkillTagsForStats()));
		const FMarks WornHit = MarksOfAHit(World, Character, Target, *Worn);
		TestTrue(*FString::Printf(TEXT("worn: and a hit of %s is heard and is area damage"), Each.Skill),
				 WornHit.bHeard && WornHit.bIsArea);
		AddInfo(FString::Printf(TEXT("SKILL TAG CHANGE: %s %s becomes %s"), Each.Skill, *TagsOf(RowTags),
								*TagsOf(Worn->SkillTags)));

		// TAKEN OFF: a plain weapon of the same kind goes back in that hand.
		if (!Wear(false))
		{
			return false;
		}
		const UCataclysmSkillTemplate* After = GrantedFrom(System, FName(Each.Row));
		TestTrue(*FString::Printf(TEXT("TAKEN OFF: %s's tags are its row's again"), Each.Skill),
				 After && After->SkillTags == RowTags);
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
