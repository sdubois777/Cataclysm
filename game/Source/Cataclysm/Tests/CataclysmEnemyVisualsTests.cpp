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
#include "Character/CataclysmAbominationLooks.h"
#include "Character/CataclysmBruteCharacter.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmHellhoundCharacter.h"
#include "Character/CataclysmImpCharacter.h"
#include "Character/CataclysmShieldbearerCharacter.h"
#include "Character/CataclysmSiegeCommanderCharacter.h"
#include "Character/CataclysmSuccubusCharacter.h"
#include "Character/CataclysmVoidNexusLooks.h"
#include "Components/BoxComponent.h"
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

	/** A floor of the level's own kind with its surface at this height. */
	bool LayAFloor(UWorld* World, float SurfaceZ)
	{
		AActor* const Floor = Spawn<AActor>(World, FVector::ZeroVector);
		if (!Floor)
		{
			return false;
		}
		UBoxComponent* const Block = NewObject<UBoxComponent>(Floor);
		Block->InitBoxExtent(FVector(5000.0f, 5000.0f, 20.0f));
		Block->SetCollisionProfileName(FName(TEXT("BlockAll")));
		Block->SetCollisionObjectType(ECC_WorldStatic);
		Floor->SetRootComponent(Block);
		Block->RegisterComponent();
		return Floor->SetActorLocation(FVector(0.0f, 0.0f, SurfaceZ - 20.0f));
	}

	/** One made-up row. */
	FCataclysmEnemyVisual One(const TCHAR* Owner, const TCHAR* Name, EMoment Moment, const TCHAR* Path)
	{
		FCataclysmEnemyVisual Made{Owner, Name, Moment, Path};
		Made.MostAtOnce = 4;
		return Made;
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
		TestTrue(What + TEXT(": at least one may be seen"), Row.MostAtOnce > 0);
		TestTrue(What + TEXT(": what is sized by a figure says how large it was made"),
				 Row.Size == ECataclysmEnemyVisualSize::Made || Row.MadeSizeCm > 0.0f);
		TestEqual(What + TEXT(": it stays for a time exactly when it stays"), Row.StaysSeconds > 0.0f, Row.Moment == EMoment::Stays);
		if (FName(Row.Owner) == FName(FCataclysmAbominationLooks::Owner) || FName(Row.Owner) == FName(FCataclysmVoidNexusLooks::Owner))
		{
			// DEATH'S BOSS AND THE VOID'S HAVE NO ROW OF THIS NAME in the creature table, and their looks say where each is drawn.
			TestTrue(What + TEXT(": its looks draw it where a blow lands, or as it flies"), Row.Moment == EMoment::Strike || Row.Moment == EMoment::Flight);
			continue;
		}
		ACataclysmEnemyCharacter*& Creature = Creatures.FindOrAdd(FName(Row.Owner));
		// NOR HAS THE SIEGE COMMANDER: his floor makes him by his class.
		const bool bTheCommander = FName(Row.Owner) == FName(TEXT("Siege_Commander"));
		const TSubclassOf<ACataclysmEnemyCharacter> Class = bTheCommander
			? TSubclassOf<ACataclysmEnemyCharacter>(ACataclysmSiegeCommanderCharacter::StaticClass())
			: FCataclysmSaveApply::ClassForArchetype(FName(Row.Owner));
		if (!Creature && Class)
		{
			Creature = World->SpawnActor<ACataclysmEnemyCharacter>(Class, FVector(50.0f * M * Creatures.Num(), 0.0f, 0.0f), FRotator::ZeroRotator);
		}
		if (!TestNotNull(What + TEXT(": there is such a creature"), Creature))
		{
			continue;
		}
		// WHAT ONE OF HIS ORDERS DOES is drawn when it comes, and is no attack of his hands.
		const bool bWhatAnOrderDoes = bTheCommander
			&& TSet<FName>{TEXT("Signal"), TEXT("Shell"), TEXT("Line"), TEXT("Weapon"), TEXT("Strip"), TEXT("Cloths"), TEXT("Map")}.Contains(FName(Row.Name));
		TestTrue(What + TEXT(": it has such an attack, or it is a death"),
				 FName(Row.Name) == FName(FVisuals::Swing) || Row.Moment == EMoment::Dies || bWhatAnOrderDoes
					 || Creature->EnemyAbilities().ContainsByPredicate([&Row](const FCataclysmEnemyAbility& A) { return A.Name == FName(Row.Name); }));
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
			const auto Most = [&](EMoment Moment)
			{
				const FCataclysmEnemyVisual* const Row = FVisuals::Table().FindByPredicate([&](const FCataclysmEnemyVisual& Its)
					{ return FName(Its.Owner) == One.Key && FName(Its.Name) == Attack.Name && Its.Moment == Moment; });
				return Row ? Row->MostAtOnce : 0;
			};
			TestTrue(What + TEXT(": **a wind-up that is the only warning is seen as often as its shot**"),
					 !Attack.bDrawsNoMarker || Most(EMoment::WindUp) >= Most(EMoment::Flight));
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

CATACLYSM_ENEMY_VISUALS_TEST(FCataclysmEnemyVisualsLandsTest, "Cataclysm.EnemyVisuals.WhatHasNoShotIsDrawnOnceWhereItsBlowLands")

bool FCataclysmEnemyVisualsLandsTest::RunTest(const FString&)
{
	using namespace CataclysmEnemyVisualsTest;
	FVisuals::FScopedTestAnswer Answer(true);
	Answer.InPlaceOfTheTable = {
		One(TEXT("Brute"), TEXT("Stomp"), EMoment::Strike, TEXT("Shakes")),
		One(TEXT("Brute"), TEXT("Stomp"), EMoment::Stays, TEXT("LiesBroken")),
		One(TEXT("Shieldbearer"), TEXT("Wide Swing"), EMoment::Strike, TEXT("Sweeps")),
		One(TEXT("Hellhound"), TEXT("Hellrush"), EMoment::Strike, TEXT("Burns")),
		One(TEXT("Hellhound"), TEXT("Hellrush"), EMoment::Stays, TEXT("Furrows")),
		One(TEXT("Imp"), FVisuals::Swing, EMoment::LetGo, TEXT("Swipes")),
	};
	Answer.InPlaceOfTheTable[0].Size = ECataclysmEnemyVisualSize::Radius;
	Answer.InPlaceOfTheTable[0].MadeSizeCm = ACataclysmBruteCharacter::StompRadiusCm / 2.0f;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const auto Uses = [](ACataclysmEnemyCharacter* Creature, int32 Ability, const FVector& AimedAt)
	{
		const FVisuals::FScopedAttack Its(Creature, Ability, AimedAt);
		Creature->UseEnemyAbility(Ability, nullptr, AimedAt);
	};

	// A CIRCLE round itself, with two in it.
	ACataclysmBruteCharacter* const Brute = Spawn<ACataclysmBruteCharacter>(World, FVector::ZeroVector);
	ACataclysmEnemyCharacter* const First = SpawnTarget(World, FVector(1.5f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* const Second = SpawnTarget(World, FVector(0.0f, 2.0f * M, 0.0f));
	if (!TestTrue(TEXT("set-up: a Brute between two"), Brute && First && Second))
	{
		return false;
	}
	Brute->SetAttackDamage(StrikesFor);
	int32 BurstsBefore = UCataclysmImpactEffect::TimesAsked;
	Uses(Brute, ACataclysmBruteCharacter::StompAbility, Brute->GetActorLocation());
	TestTrue(TEXT("set-up: it hurts both"), HealthOf(First) < 100000.0f && HealthOf(Second) < 100000.0f);
	TArray<FVisuals::FAsked> Strikes = At(Answer, EMoment::Strike);
	TArray<FVisuals::FAsked> Stay = At(Answer, EMoment::Stays);
	if (!TestEqual(TEXT("**one strike, however many it hurts**"), Strikes.Num(), 1) || !TestEqual(TEXT("**and one that stays**"), Stay.Num(), 1))
	{
		return false;
	}
	TestTrue(TEXT("**both in the middle of the circle**"), FVector::Dist2D(Strikes[0].At, Brute->GetActorLocation()) < 1.0
		&& FVector::Dist2D(Stay[0].At, Brute->GetActorLocation()) < 1.0);
	TestEqual(TEXT("as wide as it strikes"), Strikes[0].Scale, 2.0f, 0.001f);
	TestEqual(TEXT("without the burst every blow draws"), UCataclysmImpactEffect::TimesAsked, BurstsBefore);

	// A CONE is turned to where it was aimed and not as the creature is.
	Answer.Asked.Reset();
	const FVector Far(100.0f * M, 0.0f, 0.0f);
	ACataclysmShieldbearerCharacter* const Bearer = Spawn<ACataclysmShieldbearerCharacter>(World, Far);
	const int32 Wide = Bearer ? Bearer->EnemyAbilities().IndexOfByPredicate([](const FCataclysmEnemyAbility& A) { return A.Name == FName(TEXT("Wide Swing")); }) : INDEX_NONE;
	if (!TestTrue(TEXT("set-up: a Shieldbearer with a cone"), Wide != INDEX_NONE))
	{
		return false;
	}
	{
		const FVisuals::FScopedAttack Its(Bearer, Wide, Far + FVector(0.0f, 2.0f * M, 0.0f));
	}
	Strikes = At(Answer, EMoment::Strike);
	if (TestEqual(TEXT("one strike of the cone"), Strikes.Num(), 1))
	{
		TestTrue(TEXT("from its point"), FVector::Dist2D(Strikes[0].At, Far) < 1.0);
		TestEqual(TEXT("**toward where it was aimed**"), Strikes[0].Yaw, 90.0f, 0.1f);
	}

	// A CHARGE strikes on whom it runs through and stays along its lane.
	Answer.Asked.Reset();
	const FVector There(0.0f, 100.0f * M, 0.0f);
	ACataclysmHellhoundCharacter* const Hound = Spawn<ACataclysmHellhoundCharacter>(World, There);
	ACataclysmEnemyCharacter* const InItsWay = SpawnTarget(World, There + FVector(3.0f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: a Hellhound and someone in its way"), Hound && InItsWay))
	{
		return false;
	}
	Hound->SetAttackDamage(StrikesFor);
	Uses(Hound, ACataclysmHellhoundCharacter::HellrushAbility, There + FVector(9.0f * M, 0.0f, 0.0f));
	TestTrue(TEXT("set-up: it runs"), Hound->IsCharging());
	TestEqual(TEXT("nothing strikes before it is there"), At(Answer, EMoment::Strike).Num(), 0);
	BurstsBefore = UCataclysmImpactEffect::TimesAsked;
	for (int32 Step = 0; Step < 200 && Hound->IsCharging(); ++Step)
	{
		Hound->AdvanceCharge(0.02f);
	}
	Strikes = At(Answer, EMoment::Strike);
	Stay = At(Answer, EMoment::Stays);
	TestEqual(TEXT("**one strike, on the one it ran through**"), Strikes.Num(), 1);
	TestEqual(TEXT("without the burst every blow draws"), UCataclysmImpactEffect::TimesAsked, BurstsBefore);
	if (TestEqual(TEXT("**one that stays, for the whole lane**"), Stay.Num(), 1))
	{
		TestTrue(TEXT("in the middle of it"), FVector::Dist2D(Stay[0].At, There + FVector(4.5f * M, 0.0f, 0.0f)) < 1.0);
	}

	// A SWING lets go as it lands.
	Answer.Asked.Reset();
	const FVector Beyond(0.0f, -100.0f * M, 0.0f);
	ACataclysmImpCharacter* const Imp = Spawn<ACataclysmImpCharacter>(World, Beyond);
	ACataclysmEnemyCharacter* const Clawed = SpawnTarget(World, Beyond + FVector(1.0f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: an Imp and someone to claw"), Imp && Clawed))
	{
		return false;
	}
	Imp->SetAttackDamage(StrikesFor);
	BurstsBefore = UCataclysmImpactEffect::TimesAsked;
	Imp->AttackTarget(Clawed);
	if (Imp->HasPendingBasicAttack())
	{
		TestEqual(TEXT("not before it lands"), At(Answer, EMoment::LetGo).Num(), 0);
		World->TimeSeconds += 2.0f;
		Imp->LandPendingBasicAttack();
	}
	TestEqual(TEXT("**what a swing lets go is drawn, once**"), At(Answer, EMoment::LetGo).Num(), 1);
	TestEqual(TEXT("**and a blow whose strike nobody drew keeps the burst**"), UCataclysmImpactEffect::TimesAsked, BurstsBefore + 1);
	return true;
}

CATACLYSM_ENEMY_VISUALS_TEST(FCataclysmEnemyVisualsModifierTest, "Cataclysm.EnemyVisuals.AModifierDrawsRowsOfItsOwnOnAnyCreature")

bool FCataclysmEnemyVisualsModifierTest::RunTest(const FString&)
{
	using namespace CataclysmEnemyVisualsTest;
	FVisuals::FScopedTestAnswer Answer(true);
	Answer.InPlaceOfTheTable = {One(TEXT("Blazing"), TEXT("Burst"), EMoment::Strike, TEXT("Blazes")),
								One(TEXT("Blazing"), TEXT("Burst"), EMoment::LetGo, TEXT("Flares"))};
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FName Blazing(TEXT("Blazing"));
	const FName Burst(TEXT("Burst"));
	ACataclysmImpCharacter* const Imp = Spawn<ACataclysmImpCharacter>(World, FVector::ZeroVector);
	if (!TestNotNull(TEXT("an Imp"), Imp))
	{
		return false;
	}
	FVisuals::PlayStrike(*Imp, Burst, FVector::ZeroVector, 0.0f, nullptr);
	TestEqual(TEXT("CONTROL: without the modifier's name nothing is drawn"), Answer.Asked.Num(), 0);
	const FVisuals::FScopedAttack Its(Imp, Burst, Blazing);
	TestFalse(TEXT("its blow keeps the burst until its strike is drawn"), FVisuals::DrawsTheBlowLanding(Imp));
	FVisuals::PlayOnTheBody(*Imp, Burst, EMoment::LetGo, Blazing);
	FVisuals::PlayStrike(*Imp, Burst, FVector::ZeroVector, 0.0f, nullptr, Blazing);
	TestEqual(TEXT("**with it both are**"), Answer.Asked.Num(), 2);
	TestTrue(TEXT("and stands in the burst's place"), FVisuals::DrawsTheBlowLanding(Imp));
	return true;
}

CATACLYSM_ENEMY_VISUALS_TEST(FCataclysmEnemyVisualsHeightTest, "Cataclysm.EnemyVisuals.AFlatShotKnowsHowHighItIsUntilItIsOnItsWay")

bool FCataclysmEnemyVisualsHeightTest::RunTest(const FString&)
{
	using namespace CataclysmEnemyVisualsTest;
	FVisuals::FScopedTestAnswer Answer(true);
	Answer.InPlaceOfTheTable = Rows();
	FFight Fight;
	constexpr float FloorZ = -120.0f;
	if (!TestTrue(TEXT("set-up: a floor"), LayAFloor(Fight.World, FloorZ)) || !TestTrue(TEXT("set-up: she begins Soulfire"), Fight.BeginsSoulfire()))
	{
		return false;
	}
	ACataclysmProjectile* const Shot = Fight.LetsGo();
	UCataclysmEnemyShotLook* const Look = Shot ? Shot->FindComponentByClass<UCataclysmEnemyShotLook>() : nullptr;
	if (!TestNotNull(TEXT("set-up: her shot, with its look"), Look))
	{
		return false;
	}
	const FVector From = Shot->GetActorLocation();
	const FVector Along = Shot->GetActorForwardVector();
	const double Off = Look->GetComponentLocation().Z - From.Z;
	TestTrue(FString::Printf(TEXT("set-up: her hand is not as high as its line (%.1f cm off)"), Off), FMath::Abs(Off) > 1.0);

	// ONE THROWN BY A BODY THAT SAYS ITSELF WHERE ITS SHOT IS SEEN TO COME FROM, as the Corrupted Sentinel's own does.
	const FVector InTheHand = Look->GetComponentLocation();
	Shot->IsDrawnFrom(From + FVector(0.0, 0.0, 200.0), 250.0f);
	TestEqual(TEXT("CONTROL: the shot is told to be drawn two metres higher"), Shot->DrawnBesideBy().Z, 200.0, 0.1);
	TestEqual(TEXT("**and its own look, which is there already, is not moved a second time**"), Look->GetComponentLocation(), InTheHand, 0.1f);

	for (const float Flown : {0.0f, 75.0f, 200.0f, 400.0f})
	{
		const FString Which = FString::Printf(TEXT("after %.0f cm: "), Flown);
		Shot->SetActorLocation(From + Along * Flown);
		if (Flown > 0.0f)
		{
			Look->TickComponent(0.01f, LEVELTICK_All, nullptr);
		}
		TestEqual(Which + TEXT("**its effect is told the height it has**"), Look->ToldHeightCm, static_cast<float>(Look->GetComponentLocation().Z) - FloorZ, 0.1f);
	}
	TestEqual(TEXT("which is that of its line in the end"), Look->ToldHeightCm, static_cast<float>(From.Z) - FloorZ, 0.1f);
	TestFalse(TEXT("and from then on nothing is asked every frame"), Look->IsComponentTickEnabled());
	return true;
}

CATACLYSM_ENEMY_VISUALS_TEST(FCataclysmEnemyVisualsSizeTest, "Cataclysm.EnemyVisuals.WhatHangsOnALargerBodyIsNotScaledTwice")

bool FCataclysmEnemyVisualsSizeTest::RunTest(const FString&)
{
	using namespace CataclysmEnemyVisualsTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmEnemyCharacter* const Large = Spawn<ACataclysmEnemyCharacter>(World, FVector::ZeroVector);
	if (!TestNotNull(TEXT("a creature"), Large))
	{
		return false;
	}
	Large->SetActorScale3D(FVector(1.5));
	USceneComponent* const Effect = NewObject<USceneComponent>(Large);
	Effect->SetupAttachment(Large->GetRootComponent());
	Effect->SetRelativeScale3D(FVector(1.5));
	Effect->RegisterComponent();
	TestEqual(TEXT("CONTROL: what hangs on it takes its scale as well"), Effect->GetComponentScale(), FVector(2.25), 0.001f);
	FVisuals::KeepItsSize(*Effect, FVector(1.5));
	TestEqual(TEXT("**and here it does not**"), Effect->GetComponentScale(), FVector(1.5), 0.001f);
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
