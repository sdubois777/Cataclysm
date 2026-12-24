// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmBodyPlaces.h"
#include "AbilitySystem/CataclysmCastEffect.h"
#include "AbilitySystem/CataclysmEnemyVisuals.h"
#include "AbilitySystem/CataclysmFear.h"
#include "AbilitySystem/CataclysmImpactEffect.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmProjectileEffect.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Animation/Skeleton.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmImpCharacter.h"
#include "Character/CataclysmSuccubusCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Dungeon/CataclysmFloorContents.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Misc/ScopeExit.h"
#include "Save/CataclysmSaveApply.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * WHAT A CREATURE'S ATTACK SHOWS OF ITS OWN: `FCataclysmEnemyVisuals`, 2026-12-23.
 *
 * NO EFFECT IS EVER MADE HERE, because the harness has no rendering device. `FScopedTestAnswer` says whether an attack's files count as
 * here, and keeps what was asked for. How it looks is judged in pictures.
 */
namespace CataclysmEnemyVisualsTest
{
	using FVisuals = FCataclysmEnemyVisuals;
	using EMoment = ECataclysmEnemyMoment;
	using Succubus_t = ACataclysmSuccubusCharacter;

	constexpr float M = 100.0f;

	template <typename T>
	T* Spawn(UWorld* World, const FVector& Where)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		return World->SpawnActor<T>(T::StaticClass(), Where, FRotator::ZeroRotator, Params);
	}

	/** Something on the players' side with health to lose. Spawned far off and then moved, or the two capsules push each other apart. */
	ACataclysmEnemyCharacter* SpawnTarget(UWorld* World, const FVector& Where)
	{
		ACataclysmEnemyCharacter* Target = Spawn<ACataclysmEnemyCharacter>(World, FVector(30000.0f, 30000.0f, 0.0f));
		if (Target)
		{
			Target->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Players));
			Target->SetHealth(100000.0f);
			Target->SetAttackDamage(0.0f);
			Target->SetActorLocation(Where);
		}
		return Target;
	}

	float HealthOf(const AActor* Actor)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Actor);
		return System ? System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) : -1.0f;
	}

	/** Every moment of Soulfire, and an Imp's swing. The paths name nothing: whether they count as here is told. */
	TArray<FCataclysmEnemyVisual> Rows()
	{
		const auto Row = [](const TCHAR* Owner, const TCHAR* Name, EMoment Moment, const TCHAR* Path, ECataclysmBodyPlace Place)
		{
			FCataclysmEnemyVisual Made{Owner, Name, Moment, Path, Place};
			Made.MostAtOnce = 4;
			return Made;
		};
		TArray<FCataclysmEnemyVisual> All = {
			Row(TEXT("Succubus"), TEXT("Soulfire"), EMoment::WindUp, TEXT("Gathers"), ECataclysmBodyPlace::LeftPalm),
			Row(TEXT("Succubus"), TEXT("Soulfire"), EMoment::LetGo, TEXT("Leaves"), ECataclysmBodyPlace::LeftPalm),
			Row(TEXT("Succubus"), TEXT("Soulfire"), EMoment::Flight, TEXT("Flies"), ECataclysmBodyPlace::LeftPalm),
			Row(TEXT("Succubus"), TEXT("Soulfire"), EMoment::Strike, TEXT("Strikes"), ECataclysmBodyPlace::Middle),
			Row(TEXT("Succubus"), TEXT("Soulfire"), EMoment::Stays, TEXT("Stays"), ECataclysmBodyPlace::Middle),
			Row(TEXT("Imp"), FVisuals::Swing, EMoment::Strike, TEXT("Scratches"), ECataclysmBodyPlace::Middle),
		};
		All[3].Size = ECataclysmEnemyVisualSize::Radius;
		All[3].MadeSizeCm = Succubus_t::SoulfireRadiusCm / 2.0f;
		return All;
	}

	TArray<FVisuals::FAsked> At(const FVisuals::FScopedTestAnswer& Answer, EMoment Moment)
	{
		return Answer.Asked.FilterByPredicate([Moment](const FVisuals::FAsked& One) { return One.Moment == Moment; });
	}

	/** What a creature strikes for here. A creature placed by a test strikes for nothing before it is told. */
	constexpr float StrikesFor = 100.0f;

	/** A Succubus six metres from something to shoot, half way through no attack yet. */
	struct FFight
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		Succubus_t* Succubus = Spawn<Succubus_t>(World, FVector::ZeroVector);
		ACataclysmEnemyCharacter* Target = SpawnTarget(World, FVector(6.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyController* Brain = Succubus ? Cast<ACataclysmEnemyController>(Succubus->GetController()) : nullptr;

		~FFight() { World->DestroyWorld(false); }

		/** The curse comes first and lands at once; the next thought begins Soulfire. */
		bool BeginsSoulfire()
		{
			if (!Succubus || !Target || !Brain)
			{
				return false;
			}
			Succubus->SetAttackDamage(StrikesFor);
			Brain->Think();
			World->TimeSeconds += Succubus_t::DesignedAttackIntervalSeconds + 0.1;
			Brain->Think();
			return Brain->WindingUpAbility == Succubus_t::SoulfireAbility;
		}

		ACataclysmProjectile* LetsGo()
		{
			World->TimeSeconds += Succubus_t::SoulfireWindUpSeconds;
			Succubus->Tick(0.0f);
			return Succubus->LastShotFired.Get();
		}
	};

	void FlyToItsEnd(ACataclysmProjectile& Shot)
	{
		for (int32 Step = 0; Step < 200 && !Shot.bFinished; ++Step)
		{
			Shot.Step(0.02f);
		}
	}
}

#define CATACLYSM_ENEMY_VISUALS_TEST(Class, Name) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, Name, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

CATACLYSM_ENEMY_VISUALS_TEST(FCataclysmEnemyVisualsRowsTest, "Cataclysm.EnemyVisuals.EveryRowNamesAnAttackItsCreatureHas")

bool FCataclysmEnemyVisualsRowsTest::RunTest(const FString&)
{
	using namespace CataclysmEnemyVisualsTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	TMap<FName, ACataclysmEnemyCharacter*> Creatures;
	for (const FCataclysmEnemyVisual& Row : FVisuals::Table())
	{
		const FString What = FString::Printf(TEXT("%s, %s, %s"), Row.Owner, Row.Name, Row.Path);
		ACataclysmEnemyCharacter*& Creature = Creatures.FindOrAdd(FName(Row.Owner));
		const TSubclassOf<ACataclysmEnemyCharacter> Class = FCataclysmSaveApply::ClassForArchetype(FName(Row.Owner));
		if (!Creature && Class)
		{
			Creature = World->SpawnActor<ACataclysmEnemyCharacter>(Class, FVector(50.0f * M * Creatures.Num(), 0.0f, 0.0f), FRotator::ZeroRotator);
		}
		if (!TestNotNull(What + TEXT(": there is such a creature"), Creature))
		{
			continue;
		}
		TestTrue(What + TEXT(": it has such an attack, or it is a death"),
				 FName(Row.Name) == FName(FVisuals::Swing) || Row.Moment == EMoment::Dies
					 || Creature->EnemyAbilities().ContainsByPredicate([&Row](const FCataclysmEnemyAbility& A) { return A.Name == FName(Row.Name); }));
		TestTrue(What + TEXT(": at least one may be seen"), Row.MostAtOnce > 0);
		TestTrue(What + TEXT(": what is sized by a figure says how large it was made"),
				 Row.Size == ECataclysmEnemyVisualSize::Made || Row.MadeSizeCm > 0.0f);
		TestEqual(What + TEXT(": it stays for a time exactly when it stays"), Row.StaysSeconds > 0.0f, Row.Moment == EMoment::Stays);
	}
	// NONE IS HALF NEW: the old flare, glow and burst are drawn for each moment that has no row, and would stand beside the new ones.
	const auto Has = [](FName Owner, FName Attack, EMoment Moment)
	{
		return FVisuals::Table().ContainsByPredicate([&](const FCataclysmEnemyVisual& Row)
			{ return FName(Row.Owner) == Owner && FName(Row.Name) == Attack && Row.Moment == Moment; });
	};
	int32 Shots = 0;
	for (const TPair<FName, ACataclysmEnemyCharacter*>& One : Creatures)
	{
		for (const FCataclysmEnemyAbility& Attack : One.Value ? One.Value->EnemyAbilities() : TArray<FCataclysmEnemyAbility>())
		{
			if (Attack.Shape != ECataclysmSkillShape::Projectile || !(Has(One.Key, Attack.Name, EMoment::Flight) || Has(One.Key, Attack.Name, EMoment::Strike)
				|| Has(One.Key, Attack.Name, EMoment::LetGo) || Has(One.Key, Attack.Name, EMoment::WindUp)))
			{
				continue;
			}
			++Shots;
			const FString What = One.Key.ToString() + TEXT(", ") + Attack.Name.ToString();
			TestTrue(What + TEXT(": its shot has a look of its own"), Has(One.Key, Attack.Name, EMoment::Flight));
			TestTrue(What + TEXT(": and so has its blow"), Has(One.Key, Attack.Name, EMoment::Strike));
			TestTrue(What + TEXT(": and its wind-up, unless a warning on the floor says it"),
					 !Attack.bDrawsNoMarker || Has(One.Key, Attack.Name, EMoment::WindUp));
		}
	}
	TestTrue(TEXT("the three shots of Demonic's creatures were asked"), Shots >= 3);
	return true;
}

CATACLYSM_ENEMY_VISUALS_TEST(FCataclysmEnemyVisualsShotTest, "Cataclysm.EnemyVisuals.AShotGathersInTheHandFliesAndStrikes")

bool FCataclysmEnemyVisualsShotTest::RunTest(const FString&)
{
	using namespace CataclysmEnemyVisualsTest;
	FVisuals::FScopedTestAnswer Answer(true);
	Answer.InPlaceOfTheTable = Rows();
	FFight Fight;
	const int32 FlaresBefore = UCataclysmCastEffect::TimesAsked;
	if (!TestTrue(TEXT("set-up: she begins Soulfire"), Fight.BeginsSoulfire()))
	{
		return false;
	}
	TestEqual(TEXT("without the flare every quick cast has"), UCataclysmCastEffect::TimesAsked, FlaresBefore);
	const TArray<FVisuals::FAsked> Gathers = At(Answer, EMoment::WindUp);
	if (!TestEqual(TEXT("one gathers as it begins"), Gathers.Num(), 1))
	{
		return false;
	}
	const FVector Palm = FCataclysmBodyPlaces::On(*Fight.Succubus, ECataclysmBodyPlace::LeftPalm).Location();
	TestEqual(TEXT("in her palm"), Gathers[0].At, Palm, 1.0f);
	TestTrue(TEXT("and is seen"), Fight.Succubus->WindUpLook.IsSeen());
	TestEqual(TEXT("and nothing else is drawn yet"), Answer.Asked.Num(), 1);

	const int32 GlowsBefore = UCataclysmProjectileEffect::TimesAsked;
	const int32 BurstsBefore = UCataclysmImpactEffect::TimesAsked;
	const float HealthBefore = HealthOf(Fight.Target);
	ACataclysmProjectile* const Shot = Fight.LetsGo();
	if (!TestNotNull(TEXT("half a second later it is fired"), Shot))
	{
		return false;
	}
	TestFalse(TEXT("what gathered is over"), Fight.Succubus->WindUpLook.IsSeen());
	TestEqual(TEXT("something leaves the hand"), At(Answer, EMoment::LetGo).Num(), 1);
	const TArray<FVisuals::FAsked> Flies = At(Answer, EMoment::Flight);
	if (!TestEqual(TEXT("and one flies"), Flies.Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("seen to come from her palm"), Flies[0].At, FCataclysmBodyPlaces::On(*Fight.Succubus, ECataclysmBodyPlace::LeftPalm).Location(), 1.0f);
	TestEqual(TEXT("**the shot itself leaves from where its rules say**"), Shot->StartedAt, Fight.Succubus->GetActorLocation(), 1.0f);
	TestEqual(TEXT("without the glow every shot has"), UCataclysmProjectileEffect::TimesAsked, GlowsBefore);

	FlyToItsEnd(*Shot);
	TestTrue(TEXT("it hurts what it strikes"), HealthOf(Fight.Target) < HealthBefore);
	const TArray<FVisuals::FAsked> Strikes = At(Answer, EMoment::Strike);
	if (!TestEqual(TEXT("one strike"), Strikes.Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("where the shot stopped"), Strikes[0].At, Shot->GetActorLocation(), 1.0f);
	TestEqual(TEXT("as wide as it strikes"), Strikes[0].Scale, 2.0f, 0.001f);
	TestEqual(TEXT("one stays on the floor"), At(Answer, EMoment::Stays).Num(), 1);
	TestEqual(TEXT("without the burst every blow draws"), UCataclysmImpactEffect::TimesAsked, BurstsBefore);
	return true;
}

CATACLYSM_ENEMY_VISUALS_TEST(FCataclysmEnemyVisualsAsBeforeTest, "Cataclysm.EnemyVisuals.AnAttackWithNoRowOrNoFilesLooksAsItDid")

bool FCataclysmEnemyVisualsAsBeforeTest::RunTest(const FString&)
{
	using namespace CataclysmEnemyVisualsTest;
	for (const bool bNoRow : {false, true})
	{
		FVisuals::FScopedTestAnswer Answer(/*bEveryEffectLoads=*/bNoRow);
		Answer.InPlaceOfTheTable = Rows();
		if (bNoRow)
		{
			Answer.InPlaceOfTheTable.RemoveAll([](const FCataclysmEnemyVisual& Row) { return FName(Row.Owner) == FName(TEXT("Succubus")); });
		}
		const FString Which = bNoRow ? TEXT("with no row: ") : TEXT("with a file missing: ");
		FFight Fight;
		const int32 GlowsBefore = UCataclysmProjectileEffect::TimesAsked;
		const int32 BurstsBefore = UCataclysmImpactEffect::TimesAsked;
		const int32 FlaresBefore = UCataclysmCastEffect::TimesAsked;
		if (!TestTrue(Which + TEXT("set-up: she begins Soulfire"), Fight.BeginsSoulfire()))
		{
			return false;
		}
		TestFalse(Which + TEXT("nothing gathers"), Fight.Succubus->WindUpLook.IsSeen());
		TestEqual(Which + TEXT("she has the flare every quick cast has"), UCataclysmCastEffect::TimesAsked - FlaresBefore, 1);
		ACataclysmProjectile* const Shot = Fight.LetsGo();
		if (!TestNotNull(Which + TEXT("it is fired"), Shot))
		{
			return false;
		}
		FlyToItsEnd(*Shot);
		TestEqual(Which + TEXT("nothing of its own is drawn"), Answer.Asked.Num(), 0);
		TestEqual(Which + TEXT("the shot has the glow every shot has"), UCataclysmProjectileEffect::TimesAsked - GlowsBefore, 1);
		TestEqual(Which + TEXT("and its blow the burst every blow has"), UCataclysmImpactEffect::TimesAsked - BurstsBefore, 1);
	}
	return true;
}

CATACLYSM_ENEMY_VISUALS_TEST(FCataclysmEnemyVisualsBrokenOffTest, "Cataclysm.EnemyVisuals.AnAttackBrokenOffLeavesNothingOnTheBody")

bool FCataclysmEnemyVisualsBrokenOffTest::RunTest(const FString&)
{
	using namespace CataclysmEnemyVisualsTest;
	enum class EHow { NotAtAll, Dragged, Stunned, Killed, Frightened, CalledOff, NoBrain, FloorChanged, GameLoaded };
	for (const EHow How : {EHow::NotAtAll, EHow::Dragged, EHow::Stunned, EHow::Killed, EHow::Frightened, EHow::CalledOff, EHow::NoBrain,
						   EHow::FloorChanged, EHow::GameLoaded})
	{
		const FString Which = FString::Printf(TEXT("way %d: "), static_cast<int32>(How));
		FVisuals::FScopedTestAnswer Answer(true);
		Answer.InPlaceOfTheTable = Rows();
		FFight Fight;
		if (!TestTrue(Which + TEXT("set-up: she begins Soulfire"), Fight.BeginsSoulfire())
			|| !TestTrue(Which + TEXT("set-up: it is seen to gather"), Fight.Succubus->WindUpLook.IsSeen()))
		{
			return false;
		}
		Fight.World->TimeSeconds += Succubus_t::SoulfireWindUpSeconds / 2.0f;
		bool bGoesOn = false;
		bool bGone = false;
		switch (How)
		{
		case EHow::NotAtAll:
			bGoesOn = true;
			break;
		case EHow::Dragged:
			// SHE GOES ON WITH THE ATTACK WHEREVER SHE IS DRAGGED, so what gathers in her hand goes with her.
			Fight.Succubus->SetActorLocation(FVector(0.0f, 3.0f * M, 0.0f));
			bGoesOn = true;
			break;
		case EHow::Stunned:
			TestTrue(TEXT("set-up: she is stunned"), UCataclysmSkillEffects::ApplyStun(Fight.Target, Fight.Succubus, 1.0f, 0.0f, true));
			break;
		case EHow::Killed:
			Fight.Succubus->HandleDeath();
			bGone = true;
			break;
		case EHow::Frightened:
			TestTrue(TEXT("set-up: she is afraid"), UCataclysmFear::ApplyFear(Fight.Target, Fight.Succubus, 2.0f, Fight.Target->GetActorLocation()));
			break;
		case EHow::CalledOff:
			Fight.Brain->CancelWindUp();
			break;
		case EHow::NoBrain:
			Fight.Succubus->DetachFromControllerPendingDestroy();
			break;
		case EHow::FloorChanged:
			UCataclysmFloorContents::ClearTheFloor(*Fight.World, /*bCarryFollowers=*/true);
			bGone = true;
			break;
		case EHow::GameLoaded:
			UCataclysmFloorContents::ClearTheFloor(*Fight.World, /*bCarryFollowers=*/false, /*bKeepTheRulesCreatures=*/true);
			bGone = true;
			break;
		}
		if (!bGone)
		{
			// ITS NEXT FRAME, before its brain has thought again. A dead one has none.
			Fight.Succubus->Tick(0.0f);
			TestEqual(Which + TEXT("it is seen exactly while the attack goes on"), Fight.Succubus->WindUpLook.IsSeen(), bGoesOn);
		}
		TestEqual(Which + TEXT("what gathered has ended, once, unless the attack goes on"), Answer.WindUpsEnded, bGoesOn ? 0 : 1);
		TestEqual(Which + TEXT("and nothing more is drawn"), Answer.Asked.Num(), 1);
	}
	return true;
}

CATACLYSM_ENEMY_VISUALS_TEST(FCataclysmEnemyVisualsWarningTest, "Cataclysm.EnemyVisuals.AWarningOnTheFloorIsDrawnOverEveryEffect")

bool FCataclysmEnemyVisualsWarningTest::RunTest(const FString&)
{
	using namespace CataclysmEnemyVisualsTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmEnemyCharacter* const Caster = Spawn<ACataclysmEnemyCharacter>(World, FVector::ZeroVector);
	const ACataclysmTelegraphMarker* const Warning = ACataclysmTelegraphMarker::ShowCircle(Caster, FVector::ZeroVector, 3.0f * M, 1.0f);
	if (!TestNotNull(TEXT("a warning"), Warning))
	{
		return false;
	}
	TInlineComponentArray<UPrimitiveComponent*> Drawn(Warning);
	TestTrue(TEXT("set-up: it draws something"), !Drawn.IsEmpty());
	for (const UPrimitiveComponent* Part : Drawn)
	{
		TestTrue(Part->GetName() + TEXT(" is drawn after every effect of an attack, and so over it"),
				 Part->TranslucencySortPriority > FVisuals::DrawnBeforeWarnings);
	}
	return true;
}

CATACLYSM_ENEMY_VISUALS_TEST(FCataclysmEnemyVisualsSideTest, "Cataclysm.EnemyVisuals.OneThatFightsForThePlayerMayShowAnotherEffect")

bool FCataclysmEnemyVisualsSideTest::RunTest(const FString&)
{
	using namespace CataclysmEnemyVisualsTest;
	const TCHAR* const Pale = TEXT("ScratchesInAsh");
	for (const bool bForThePlayer : {false, true})
	{
		FVisuals::FScopedTestAnswer Answer(true);
		Answer.InPlaceOfTheTable = Rows();
		Answer.InPlaceOfTheTable.Last().PathForThePlayersSide = Pale;
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		ACataclysmImpCharacter* const Imp = Spawn<ACataclysmImpCharacter>(World, FVector::ZeroVector);
		if (!TestNotNull(TEXT("an Imp"), Imp))
		{
			return false;
		}
		Imp->SetGenericTeamId(UCataclysmTeams::IdFor(bForThePlayer ? ECataclysmTeam::Players : ECataclysmTeam::Monsters));
		FVisuals::PlayStrike(*Imp, FName(FVisuals::Swing), FVector(M, 0.0f, 0.0f), 0.0f, nullptr);
		if (!TestEqual(TEXT("one strike"), Answer.Asked.Num(), 1))
		{
			return false;
		}
		TestEqual(TEXT("with the file of its side"), FString(Answer.Asked[0].Path), FString(bForThePlayer ? Pale : TEXT("Scratches")));
	}
	TestEqual(TEXT("and both files are asked for early"), [Pale]
	{
		FVisuals::FScopedTestAnswer Answer(true);
		Answer.InPlaceOfTheTable = Rows();
		Answer.InPlaceOfTheTable.Last().PathForThePlayersSide = Pale;
		return FVisuals::FilesOf(TEXT("Imp")).Num();
	}(), 2);
	return true;
}

CATACLYSM_ENEMY_VISUALS_TEST(FCataclysmEnemyVisualsSwingTest, "Cataclysm.EnemyVisuals.ASwingShowsItsStrikeAsItsBlowLands")

bool FCataclysmEnemyVisualsSwingTest::RunTest(const FString&)
{
	using namespace CataclysmEnemyVisualsTest;
	FVisuals::FScopedTestAnswer Answer(true);
	Answer.InPlaceOfTheTable = Rows();
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmImpCharacter* const Imp = Spawn<ACataclysmImpCharacter>(World, FVector::ZeroVector);
	ACataclysmEnemyCharacter* const Target = SpawnTarget(World, FVector(1.0f * M, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("an Imp"), Imp) || !TestNotNull(TEXT("something to strike"), Target))
	{
		return false;
	}
	const int32 BurstsBefore = UCataclysmImpactEffect::TimesAsked;
	const float HealthBefore = HealthOf(Target);
	Imp->SetAttackDamage(StrikesFor);
	Imp->AttackTarget(Target);
	if (Imp->HasPendingBasicAttack())
	{
		TestEqual(TEXT("while the claw is on its way nothing strikes"), Answer.Asked.Num(), 0);
		World->TimeSeconds += 2.0f;
		Imp->LandPendingBasicAttack();
	}
	TestTrue(TEXT("set-up: the blow lands"), HealthOf(Target) < HealthBefore);
	const TArray<FVisuals::FAsked> Strikes = At(Answer, EMoment::Strike);
	if (!TestEqual(TEXT("one strike"), Strikes.Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("on what it struck"), Strikes[0].At, Target->GetActorLocation(), 1.0f);
	TestEqual(TEXT("without the burst every blow draws"), UCataclysmImpactEffect::TimesAsked, BurstsBefore);
	return true;
}

CATACLYSM_ENEMY_VISUALS_TEST(FCataclysmEnemyVisualsDeathTest, "Cataclysm.EnemyVisuals.ADeathShowsWhatBelongsToItsMovement")

bool FCataclysmEnemyVisualsDeathTest::RunTest(const FString&)
{
	using namespace CataclysmEnemyVisualsTest;
	FVisuals::FScopedTestAnswer Answer(true);
	FCataclysmEnemyVisual Bursts{TEXT("Imp"), TEXT("Death_Bursts"), EMoment::Dies, TEXT("BurstsApart"), ECataclysmBodyPlace::Mouth};
	Answer.InPlaceOfTheTable = Rows();
	Answer.InPlaceOfTheTable.Add(Bursts);
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmImpCharacter* const Imp = Spawn<ACataclysmImpCharacter>(World, FVector::ZeroVector);
	if (!TestNotNull(TEXT("an Imp"), Imp))
	{
		return false;
	}
	FVisuals::PlayDeath(*Imp, TEXT("Imp_Death_Falls"));
	TestEqual(TEXT("another death shows nothing"), Answer.Asked.Num(), 0);
	FVisuals::PlayDeath(*Imp, TEXT("Imp_Death_Bursts"));
	if (!TestEqual(TEXT("this one shows its own, once"), Answer.Asked.Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("with its file"), FString(Answer.Asked[0].Path), FString(Bursts.Path));
	TestEqual(TEXT("at its place"), Answer.Asked[0].At, FCataclysmBodyPlaces::On(*Imp, ECataclysmBodyPlace::Mouth).Location(), 1.0f);
	return true;
}

CATACLYSM_ENEMY_VISUALS_TEST(FCataclysmEnemyVisualsNearestTest, "Cataclysm.EnemyVisuals.TheNearestToThePlayerAreSeen")

bool FCataclysmEnemyVisualsNearestTest::RunTest(const FString&)
{
	using namespace CataclysmEnemyVisualsTest;
	const TArray<double> Seen = {300.0, 900.0, 500.0};
	TestEqual(TEXT("with room, none ends"), FVisuals::WhichEnds(Seen, 5000.0, 4), static_cast<int32>(INDEX_NONE));
	TestEqual(TEXT("without, the farthest ends for a nearer one"), FVisuals::WhichEnds(Seen, 400.0, 3), 1);
	TestEqual(TEXT("and one farther than all is not drawn"), FVisuals::WhichEnds(Seen, 1000.0, 3), FVisuals::NotThisOne);
	return true;
}

CATACLYSM_ENEMY_VISUALS_TEST(FCataclysmEnemyVisualsJoinsTest, "Cataclysm.EnemyVisuals.AShotIsSeenToLeaveTheHandAndJoinsItsTrueWay")

bool FCataclysmEnemyVisualsJoinsTest::RunTest(const FString&)
{
	const float Joins = UCataclysmEnemyShotLook::JoinsWithinCm;
	for (const FVector& Hand : {FVector(40.0, -30.0, 60.0), FVector(-20.0, 30.0, 40.0), FVector(170.0, 60.0, -10.0)})
	{
		const FString Which = Hand.ToString() + TEXT(": ");
		const float Waits = FMath::Max(static_cast<float>(Hand.X), 0.0f);
		TestEqual(Which + TEXT("at the hand as it leaves"), UCataclysmEnemyShotLook::LeftOf(Hand, 0.0f), Hand, 0.01f);
		double Before = Hand.X;
		bool bBackwards = false;
		for (float Flown = 0.0f; Flown <= Waits + Joins; Flown += 5.0f)
		{
			const double Along = Flown + UCataclysmEnemyShotLook::LeftOf(Hand, Flown).X;
			bBackwards |= Along < Before - 0.01;
			Before = Along;
		}
		TestFalse(Which + TEXT("**never seen to move back**"), bBackwards);
		TestEqual(Which + TEXT("on its true way once it has joined it"), UCataclysmEnemyShotLook::LeftOf(Hand, Waits + Joins), FVector::ZeroVector, 0.01f);
		TestEqual(Which + TEXT("and it stays there"), UCataclysmEnemyShotLook::LeftOf(Hand, 2000.0f), FVector::ZeroVector, 0.01f);
	}
	return true;
}

CATACLYSM_ENEMY_VISUALS_TEST(FCataclysmBodyPlacesTest, "Cataclysm.EnemyVisuals.EveryBodyPlaceNamesABoneItsModelHas")

bool FCataclysmBodyPlacesTest::RunTest(const FString&)
{
	using namespace CataclysmEnemyVisualsTest;
	for (const FCataclysmBodyPlace& Row : FCataclysmBodyPlaces::Table())
	{
		const FString Path = FString::Printf(TEXT("%s.%s"), Row.Model, *FPaths::GetBaseFilename(Row.Model));
		if (!FPackageName::DoesPackageExist(Row.Model))
		{
			CataclysmTestSkip::ReportSkippedHalf(*this, FString::Printf(TEXT("%s is not here, so its bone %s is not looked for"), *Path, Row.Bone));
			continue;
		}
		const USkeletalMesh* const Model = LoadObject<USkeletalMesh>(nullptr, *Path);
		if (TestNotNull(Path, Model))
		{
			TestTrue(Path + TEXT(" has ") + Row.Bone, Model->GetRefSkeleton().FindBoneIndex(FName(Row.Bone)) != INDEX_NONE);
		}
	}

	// AND A BODY WITH NO ROW, a plain creature here, has every place on or just beside itself.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FVector Stands(200.0f, 100.0f, 0.0f);
	const ACataclysmEnemyCharacter* const Plain = Spawn<ACataclysmEnemyCharacter>(World, Stands);
	if (!TestNotNull(TEXT("a plain creature"), Plain))
	{
		return false;
	}
	const double Wide = Plain->GetCapsuleComponent()->GetScaledCapsuleRadius();
	const double Half = Plain->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const auto Of = [Plain](ECataclysmBodyPlace Place) { return FCataclysmBodyPlaces::On(*Plain, Place).Location() - Plain->GetActorLocation(); };
	for (const ECataclysmBodyPlace Place : {ECataclysmBodyPlace::Middle, ECataclysmBodyPlace::LeftPalm, ECataclysmBodyPlace::RightPalm,
											ECataclysmBodyPlace::Mouth, ECataclysmBodyPlace::Muzzle, ECataclysmBodyPlace::Back, ECataclysmBodyPlace::Feet})
	{
		const FVector Away = Of(Place);
		TestTrue(FString::Printf(TEXT("place %d is at the body"), static_cast<int32>(Place)), Away.Size2D() <= 2.0 * Wide && FMath::Abs(Away.Z) <= Half + 1.0);
	}
	TestTrue(TEXT("the left palm is on its left and the right one on its right"), Of(ECataclysmBodyPlace::LeftPalm).Y < 0.0 && Of(ECataclysmBodyPlace::RightPalm).Y > 0.0);
	TestTrue(TEXT("the mouth is ahead and the back behind"), Of(ECataclysmBodyPlace::Mouth).X > 0.0 && Of(ECataclysmBodyPlace::Back).X < 0.0);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
