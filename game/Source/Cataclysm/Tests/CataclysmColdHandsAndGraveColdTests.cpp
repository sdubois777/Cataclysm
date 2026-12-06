// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAilments.h"
#include "AbilitySystem/CataclysmAllResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmDebuffs.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Character/CataclysmPassiveTree.h"
#include "Engine/World.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * COLD HANDS AND GRAVE COLD LAY NECROSIS THROUGH THE MINION'S OWN CHANCE, 2026-12-06. The owner: "oh, yeah those should
 * be moved to minion chance". Each node was an `apply_status` row on `minion_hit`, with the summoner laying the Necrosis;
 * each is now a `minion_necrosis_chance` row, rolled where the minion's blow lands, with the minion laying it and priced
 * as the summoned imp's burn (issue #3184).
 *
 * EVERY SUMMONER HERE HOLDS THE REAL TABLES' ROWS for its allocation (`UCataclysmPassiveTree::ModifiersFor`), never a
 * stat line written by hand, so a node whose row is missing or wrong fails here.
 *
 * - Cold Hands (`Necromancer_basic_spine_004`): "Your minions' hits have a 4% chance per point to inflict Necrosis", 10
 *   points, so 40 at full.
 * - Grave Cold (`Necromancer_keystone_spine_002`): "Every hit your minions land inflicts Necrosis", a chance of 100.
 * - Both at full: 140. The 40 above 100 becomes magnitude, 1.4, as a player's chance past 100 does.
 *
 * EVERY BLOW HERE ROLLS A CHANCE OF 100 OR MORE, which `RollChancesOn` does not roll (issue #2201), so no case depends on
 * the ailment roll. Cold Hands alone (40) is checked as a figure, not as a roll.
 */
namespace CataclysmColdHandsAndGraveColdTest
{
	using Vital = UCataclysmVitalAttributeSet;

	constexpr float M = 100.0f;

	/** Large enough that no imp blow here kills. */
	constexpr float HealthPool = 10'000.0f;

	const TCHAR* const ColdHands = TEXT("Necromancer_basic_spine_004");
	const TCHAR* const GraveCold = TEXT("Necromancer_keystone_spine_002");

	/** A character carrying the attributes a blow needs at both ends. */
	struct FNecrosisNodesFighter
	{
		FNecrosisNodesFighter(UWorld* World, const FVector& Where)
		{
			Actor = World->SpawnActor<AActor>();
			check(Actor);
			Actor->SetActorLocation(Where);

			AbilitySystem = NewObject<UCataclysmAbilitySystemComponent>(Actor);
			AbilitySystem->RegisterComponent();
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmVitalAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmCombatAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmResistanceAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmAllResistanceAttributeSet>(Actor));
			AbilitySystem->InitAbilityActorInfo(Actor, Actor);
			AbilitySystem->SetNumericAttributeBase(Vital::GetMaxHealthAttribute(), HealthPool);
			AbilitySystem->SetNumericAttributeBase(Vital::GetHealthAttribute(), HealthPool);
		}

		~FNecrosisNodesFighter()
		{
			if (Actor)
			{
				Actor->Destroy();
			}
		}

		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* AbilitySystem = nullptr;
	};

	/** An allocation of these nodes at these points. */
	FCataclysmPassiveAllocation Allocate(const TArray<TPair<const TCHAR*, int32>>& Nodes)
	{
		FCataclysmPassiveAllocation Allocation;
		for (const TPair<const TCHAR*, int32>& Each : Nodes)
		{
			Allocation.Add(FName(Each.Key), Each.Value);
		}
		return Allocation;
	}

	/**
	 * The real tables' rows for an allocation, as stat lines on a base of nought, with a Death weapon, so the Necromancer
	 * tree is not dormant. `DotDamageIncreased` above nought adds a `dot_damage` line on the class base of 100.
	 */
	TMap<FName, FCataclysmStatInputs> RealLinesFor(const FCataclysmPassiveAllocation& Allocation,
												   float DotDamageIncreased = 0.0f)
	{
		TMap<FName, FCataclysmStatInputs> Lines;
		const TMap<FName, TArray<FCataclysmStatModifier>> Rows = UCataclysmPassiveTree::ModifiersFor(
			Allocation, UCataclysmPassiveTree::LoadNodeTable(), UCataclysmPassiveTree::LoadEffectTable(),
			{FName(TEXT("Death"))});
		for (const TPair<FName, TArray<FCataclysmStatModifier>>& Row : Rows)
		{
			Lines.FindOrAdd(Row.Key).Modifiers = Row.Value;
		}
		if (DotDamageIncreased > 0.0f)
		{
			// WITH THE CLASS LINE'S BASE OF 100, as a character's `dot_damage` line carries, so the line reads 200 at 100%
			// increased: twice. With a base of nought it would read nought.
			FCataclysmStatModifier MoreDot;
			MoreDot.Bucket = ECataclysmStatBucket::Increased;
			MoreDot.Source = ECataclysmModifierSource::Enchantment;
			MoreDot.Value = DotDamageIncreased;
			FCataclysmStatInputs& DotLine = Lines.FindOrAdd(FName(TEXT("dot_damage")));
			DotLine.Base = 100.0f;
			DotLine.Modifiers.Add(MoreDot);
		}
		return Lines;
	}

	/** The summoner's minion Necrosis chance, as an imp's blow asks it: nought when it has none. */
	float MinionNecrosisChanceOf(const AActor* Summoner, const FGameplayTagContainer& ImpTags)
	{
		return UCataclysmAilments::MinionChancesFor(Summoner, ImpTags)
			.FindRef(FName(TEXT("Cataclysm.AilmentChance.Necrosis")));
	}

	/** The running effect granting `Tag` on `Who`, or null. */
	const FActiveGameplayEffect* RunningOn(const AActor* Who, const FGameplayTag& Tag)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Who);
		if (!System || !Tag.IsValid())
		{
			return nullptr;
		}
		const TArray<FActiveGameplayEffectHandle> Handles = System->GetActiveEffects(
			FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(Tag)));
		return Handles.Num() > 0 ? System->GetActiveGameplayEffect(Handles[0]) : nullptr;
	}

	/** A running damage over time's figure a tick, before the target's defences: -1 when there is none. */
	float PerTickOf(const FActiveGameplayEffect* Running)
	{
		const UGameplayEffect* Def = Running ? Running->Spec.Def.Get() : nullptr;
		if (!Def)
		{
			return -1.0f;
		}
		for (const FGameplayModifierInfo& Modifier : Def->Modifiers)
		{
			float Figure = 0.0f;
			if (Modifier.Attribute == Vital::GetDamageAttribute()
				&& Modifier.ModifierMagnitude.GetStaticMagnitudeIfPossible(1.0f, Figure))
			{
				return Figure;
			}
		}
		return -1.0f;
	}

	/** An imp of the Imp row, summoned by `Summoner` beside it, that sets nothing alight of its own. */
	ACataclysmMinion* SummonImp(FAutomationTestBase& Test, AActor* Summoner)
	{
		ACataclysmMinion* Imp = ACataclysmMinion::Spawn(
			Summoner, Summoner->GetActorLocation() + FVector(1.0f * M, 0.0f, 0.0f), /*Lifetime=*/20.0f,
			/*bBurns=*/false, TEXT("Imp"));
		Test.TestNotNull(TEXT("set-up: an imp of the Imp row. If missing, DT_MinionTypes may be older than "
							  "game/Data/MinionTypes.csv"),
						 Imp);
		return Imp;
	}

	/** The Necrosis one imp blow lays on `Target`, as a figure a tick: -1 when it lays none, -2 with no imp. */
	float NecrosisTickFromOneBlow(FAutomationTestBase& Test, AActor* Summoner, AActor* Target)
	{
		ACataclysmMinion* Imp = SummonImp(Test, Summoner);
		if (!Imp)
		{
			return -2.0f;
		}
		ON_SCOPE_EXIT { if (IsValid(Imp)) { Imp->Destroy(); } };
		Imp->AttackTarget(Target);
		return PerTickOf(RunningOn(Target, UCataclysmDebuffs::NecrosisTag()));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmColdHandsAndGraveColdFiguresTest,
	"Cataclysm.ColdHandsAndGraveCold.EachNodesRowGivesTheMinionNecrosisChanceItsSentenceStates",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The real rows, read as an imp's blow reads them (`UCataclysmAilments::MinionChancesFor`, with the imp's tags): Cold
 * Hands at 10 points 40, at 1 point 4; Grave Cold 100; both at full 140. THE CONTROL: a summoner with neither node has
 * none.
 */
bool FCataclysmColdHandsAndGraveColdFiguresTest::RunTest(const FString&)
{
	using namespace CataclysmColdHandsAndGraveColdTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	if (!TestNotNull(TEXT("set-up: the passive node table"), UCataclysmPassiveTree::LoadNodeTable())
		|| !TestNotNull(TEXT("set-up: the passive effect table"), UCataclysmPassiveTree::LoadEffectTable()))
	{
		return false;
	}

	FNecrosisNodesFighter Nobody(World, FVector(0.0f, 0.0f, 0.0f));
	FNecrosisNodesFighter OnePoint(World, FVector(0.0f, 10.0f * M, 0.0f));
	FNecrosisNodesFighter TenPoints(World, FVector(0.0f, 20.0f * M, 0.0f));
	FNecrosisNodesFighter Keystone(World, FVector(0.0f, 30.0f * M, 0.0f));
	FNecrosisNodesFighter Both(World, FVector(0.0f, 40.0f * M, 0.0f));
	Nobody.AbilitySystem->SetStatInputs(RealLinesFor(Allocate({})));
	OnePoint.AbilitySystem->SetStatInputs(RealLinesFor(Allocate({{ColdHands, 1}})));
	TenPoints.AbilitySystem->SetStatInputs(RealLinesFor(Allocate({{ColdHands, 10}})));
	Keystone.AbilitySystem->SetStatInputs(RealLinesFor(Allocate({{GraveCold, 1}})));
	Both.AbilitySystem->SetStatInputs(RealLinesFor(Allocate({{ColdHands, 10}, {GraveCold, 1}})));

	ACataclysmMinion* Imp = SummonImp(*this, Nobody.Actor);
	if (!Imp)
	{
		return false;
	}
	ON_SCOPE_EXIT { if (IsValid(Imp)) { Imp->Destroy(); } };
	const FGameplayTagContainer ImpTags = Imp->TypeTags;

	const float AtNobody = MinionNecrosisChanceOf(Nobody.Actor, ImpTags);
	const float AtOnePoint = MinionNecrosisChanceOf(OnePoint.Actor, ImpTags);
	const float AtTenPoints = MinionNecrosisChanceOf(TenPoints.Actor, ImpTags);
	const float AtKeystone = MinionNecrosisChanceOf(Keystone.Actor, ImpTags);
	const float AtBoth = MinionNecrosisChanceOf(Both.Actor, ImpTags);
	AddInfo(FString::Printf(TEXT("MINION NECROSIS CHANCE: neither %.3f; Cold Hands 1 point %.3f, 10 points %.3f; Grave "
								 "Cold %.3f; both %.3f"),
							AtNobody, AtOnePoint, AtTenPoints, AtKeystone, AtBoth));

	TestEqual(TEXT("CONTROL: A SUMMONER WITH NEITHER NODE GIVES ITS MINIONS NO NECROSIS CHANCE"), AtNobody, 0.0f);
	TestEqual(TEXT("COLD HANDS AT 1 POINT: 4"), AtOnePoint, 4.0f, 1.0e-3f);
	TestEqual(TEXT("COLD HANDS AT 10 POINTS: 40"), AtTenPoints, 40.0f, 1.0e-3f);
	TestEqual(TEXT("GRAVE COLD: 100"), AtKeystone, 100.0f, 1.0e-3f);
	TestEqual(TEXT("BOTH AT FULL: 140"), AtBoth, 140.0f, 1.0e-3f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmColdHandsAndGraveColdLaidTest,
	"Cataclysm.ColdHandsAndGraveCold.GraveColdsNecrosisIsLaidByTheImpNotTheSummoner",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Two summoners, each with an imp striking its own target. The one holding Grave Cold: its imp's blow lays Necrosis,
 * and the imp laid it, not the summoner. THE CONTROL: the one holding no node: its imp's blow lays none.
 */
bool FCataclysmColdHandsAndGraveColdLaidTest::RunTest(const FString&)
{
	using namespace CataclysmColdHandsAndGraveColdTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FGameplayTag Necrosis = UCataclysmDebuffs::NecrosisTag();
	if (!TestTrue(TEXT("set-up: the Necrosis tag"), Necrosis.IsValid()))
	{
		return false;
	}

	FNecrosisNodesFighter Plain(World, FVector(0.0f, 0.0f, 0.0f));
	FNecrosisNodesFighter Holding(World, FVector(0.0f, 10.0f * M, 0.0f));
	FNecrosisNodesFighter PlainsTarget(World, FVector(2.0f * M, 0.0f, 0.0f));
	FNecrosisNodesFighter HoldingsTarget(World, FVector(2.0f * M, 10.0f * M, 0.0f));
	Plain.AbilitySystem->SetStatInputs(RealLinesFor(Allocate({})));
	Holding.AbilitySystem->SetStatInputs(RealLinesFor(Allocate({{GraveCold, 1}})));

	ACataclysmMinion* PlainImp = SummonImp(*this, Plain.Actor);
	ACataclysmMinion* HoldingImp = SummonImp(*this, Holding.Actor);
	if (!PlainImp || !HoldingImp)
	{
		return false;
	}
	ON_SCOPE_EXIT
	{
		if (IsValid(PlainImp)) { PlainImp->Destroy(); }
		if (IsValid(HoldingImp)) { HoldingImp->Destroy(); }
	};

	PlainImp->AttackTarget(PlainsTarget.Actor);
	HoldingImp->AttackTarget(HoldingsTarget.Actor);
	const float PlainTook = HealthPool - PlainsTarget.AbilitySystem->GetNumericAttribute(Vital::GetHealthAttribute());
	const float HoldingTook = HealthPool - HoldingsTarget.AbilitySystem->GetNumericAttribute(Vital::GetHealthAttribute());
	const FActiveGameplayEffect* Laid = RunningOn(HoldingsTarget.Actor, Necrosis);
	AddInfo(FString::Printf(TEXT("GRAVE COLD NECROSIS: blows took %.3f and %.3f; necrosed: %d (no node), %d (Grave Cold)"),
							PlainTook, HoldingTook, RunningOn(PlainsTarget.Actor, Necrosis) != nullptr, Laid != nullptr));

	TestTrue(TEXT("PREMISE: BOTH IMPS' BLOWS LANDED"), PlainTook > 0.0f && HoldingTook > 0.0f);
	TestNull(TEXT("CONTROL: AN IMP WHOSE SUMMONER HOLDS NEITHER NODE LAYS NO NECROSIS"),
			 RunningOn(PlainsTarget.Actor, Necrosis));
	TestNotNull(TEXT("AN IMP WHOSE SUMMONER HOLDS GRAVE COLD LAYS NECROSIS ON WHAT IT STRIKES"), Laid);
	if (Laid)
	{
		const UObject* Instigator = Laid->Spec.GetContext().GetInstigator();
		const UObject* Causer = Laid->Spec.GetContext().GetEffectCauser();
		TestTrue(TEXT("AND THE IMP LAID IT"), Instigator == HoldingImp || Causer == HoldingImp);
		TestTrue(TEXT("AND NOT THE SUMMONER"), Instigator != Holding.Actor && Causer != Holding.Actor);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmColdHandsAndGraveColdPricingTest,
	"Cataclysm.ColdHandsAndGraveCold.BothNodesLayNecrosisAtMagnitudeOnePointFourUnmovedByDotDamage",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The Necrosis an imp lays, as a figure a tick, for three summoners:
 * - Grave Cold alone, a chance of 100: the Necrosis row's own flat figure, magnitude one;
 * - Grave Cold and Cold Hands at 10 points, 140: 1.4 times it, the 40 above 100 becoming magnitude;
 * - Grave Cold, the summoner also holding 100% increased `dot_damage`: unchanged, because neither side's damage over time
 *   stats reach a minion's ailment (priced as the imp's burn, issue #3184). When Grave Cold was an `apply_status` row,
 *   the summoner laid the Necrosis and its `dot_damage` scaled it.
 */
bool FCataclysmColdHandsAndGraveColdPricingTest::RunTest(const FString&)
{
	using namespace CataclysmColdHandsAndGraveColdTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FGameplayTag Necrosis = UCataclysmDebuffs::NecrosisTag();
	const FCataclysmStatusEffectNumbers Row = UCataclysmSkillEffects::NumbersForEffectTag(Necrosis);
	if (!TestTrue(TEXT("set-up: the Necrosis row states a flat figure a tick"),
				  Necrosis.IsValid() && Row.bUsable && Row.FlatDamagePerTick > 0.0f))
	{
		return false;
	}

	FNecrosisNodesFighter Keystone(World, FVector(0.0f, 0.0f, 0.0f));
	FNecrosisNodesFighter Both(World, FVector(0.0f, 10.0f * M, 0.0f));
	FNecrosisNodesFighter WithDotDamage(World, FVector(0.0f, 20.0f * M, 0.0f));
	Keystone.AbilitySystem->SetStatInputs(RealLinesFor(Allocate({{GraveCold, 1}})));
	Both.AbilitySystem->SetStatInputs(RealLinesFor(Allocate({{ColdHands, 10}, {GraveCold, 1}})));
	WithDotDamage.AbilitySystem->SetStatInputs(RealLinesFor(Allocate({{GraveCold, 1}}), /*DotDamageIncreased=*/100.0f));
	TestEqual(TEXT("PREMISE: THE SUMMONER'S dot_damage LINE READS TWICE ITS BASE"),
			  WithDotDamage.AbilitySystem->StatForSkill(FName(TEXT("dot_damage")), FGameplayTagContainer(), 0.0f),
			  200.0f, 1.0e-3f);

	FNecrosisNodesFighter KeystonesTarget(World, FVector(2.0f * M, 0.0f, 0.0f));
	FNecrosisNodesFighter BothsTarget(World, FVector(2.0f * M, 10.0f * M, 0.0f));
	FNecrosisNodesFighter DotDamagesTarget(World, FVector(2.0f * M, 20.0f * M, 0.0f));
	const float TickAtKeystone = NecrosisTickFromOneBlow(*this, Keystone.Actor, KeystonesTarget.Actor);
	const float TickAtBoth = NecrosisTickFromOneBlow(*this, Both.Actor, BothsTarget.Actor);
	const float TickWithDotDamage = NecrosisTickFromOneBlow(*this, WithDotDamage.Actor, DotDamagesTarget.Actor);
	AddInfo(FString::Printf(TEXT("MINION NECROSIS A TICK: row %.4f; Grave Cold %.4f; both %.4f; Grave Cold with "
								 "dot_damage %.4f"),
							Row.FlatDamagePerTick, TickAtKeystone, TickAtBoth, TickWithDotDamage));

	TestTrue(TEXT("SET-UP: EVERY BLOW LAID A NECROSIS WITH A FIGURE"),
			 TickAtKeystone > 0.0f && TickAtBoth > 0.0f && TickWithDotDamage > 0.0f);
	TestEqual(TEXT("GRAVE COLD ALONE LAYS THE ROW'S OWN FIGURE"), TickAtKeystone, Row.FlatDamagePerTick, 1.0e-3f);
	TestEqual(TEXT("BOTH NODES AT FULL, 140: THE NECROSIS IS 1.4 TIMES GRAVE COLD'S"), TickAtBoth, TickAtKeystone * 1.4f,
			  1.0e-3f);
	TestEqual(TEXT("THE SUMMONER'S 100% INCREASED dot_damage DOES NOT REACH ITS IMP'S NECROSIS"), TickWithDotDamage,
			  TickAtKeystone, 1.0e-3f);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
