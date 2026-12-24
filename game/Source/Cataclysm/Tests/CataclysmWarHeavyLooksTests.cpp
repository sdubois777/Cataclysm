// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAreaStrikes.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmDamageCalculation.h"
#include "AbilitySystem/CataclysmDebuffs.h"
#include "Dungeon/CataclysmEnemyStrength.h"
#include "AbilitySystem/CataclysmEnemyMoves.h"
#include "AbilitySystem/CataclysmGroundLook.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillBodies.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillMovements.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWarHeavyLooks.h"
#include "AbilitySystem/CataclysmWarSign.h"
#include "AbilitySystem/CataclysmWarWorn.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmItem.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * WHAT WAR'S WARHAMMER AND GREATAXE SHOW, AND WHAT EACH OF THEIR THIRTEEN SKILL ENCHANTMENTS CHANGES IN IT, 2026-12-23. How it looks is judged in
 * pictures. HERE: that each skill, used as in the game, asks for its effect at the right moment, place and size, with its enchantment and without.
 */
namespace CataclysmWarHeavyLooksTest
{
	using EMoment = ECataclysmVisualMoment;
	constexpr float M = 100.0f;

	const TCHAR* const Earthquake = TEXT("War_Warhammer_Heavy");
	const TCHAR* const ShockwaveLeap = TEXT("War_Warhammer_Movement");
	const TCHAR* const CatapultStone = TEXT("War_Warhammer_Special");
	const TCHAR* const Warcry = TEXT("War_Warhammer_Support");
	const TCHAR* const Worldbreaker = TEXT("War_Warhammer_Ultimate");
	const TCHAR* const SunderingArc = TEXT("War_Greataxe_Heavy");
	const TCHAR* const SavageLeap = TEXT("War_Greataxe_Movement");
	const TCHAR* const SpinningAxe = TEXT("War_Greataxe_Special");
	const TCHAR* const BloodFrenzy = TEXT("War_Greataxe_Support");
	const TCHAR* const Annihilator = TEXT("War_Greataxe_Ultimate");

	/** A world and a player with one of the two weapons. What is asked for is noted; nothing is made, unless a look is given in place. */
	struct FStage
	{
		explicit FStage(const TCHAR* Weapon) : Answer(true), World(CataclysmTestWorld::MakeWorldThatHasBegunPlay())
		{
			ACataclysmPlayerState* const State = World->SpawnActor<ACataclysmPlayerState>();
			APlayerController* const Controller = World->SpawnActor<APlayerController>();
			Player = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
			UCataclysmEquipmentComponent* const Equipment = Player ? Player->GetEquipment() : nullptr;
			if (!State || !Controller || !Equipment)
			{
				return;
			}
			Controller->SetPlayerState(State);
			Controller->Possess(Player);
			State->SetCreationChoice(FName(Weapon), FName(TEXT("War")));
			State->SetLevelAndExperience(100, 0);
			System = State->GetCataclysmAbilitySystemComponent();
			if (!System)
			{
				return;
			}
			FCataclysmItem Held;
			Held.Base = FName(*(FString(TEXT("Weapon_")) + Weapon));
			Held.DamageTypes = {FName(TEXT("War"))};
			FCataclysmItem Off, AlsoOff;
			Equipment->EquipInto(Held, ECataclysmGearSlot::Weapon1, Off, AlsoOff);
			Equipment->RefreshAttributes(System);
			for (const FGameplayAttribute& Pool : {UCataclysmVitalAttributeSet::GetMaxManaAttribute(), UCataclysmVitalAttributeSet::GetManaAttribute(),
												   UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(),
												   UCataclysmClassResourceAttributeSet::GetClassResourceAttribute()})
			{
				System->SetNumericAttributeBase(Pool, 100000.0f);
			}
		}
		~FStage() { World->DestroyWorld(false); }

		/** The whole of what the player wears: a flat row for each of these stats, for every skill. */
		void Wears(const TArray<TPair<const TCHAR*, float>>& Rows) const
		{
			TMap<FName, FCataclysmStatInputs> Lines;
			for (const TPair<const TCHAR*, float>& Row : Rows)
			{
				FCataclysmStatModifier Worn;
				Worn.Bucket = ECataclysmStatBucket::Flat;
				Worn.Source = ECataclysmModifierSource::Enchantment;
				Worn.Value = Row.Value;
				Lines.FindOrAdd(FName(Row.Key)).Modifiers.Add(Worn);
			}
			System->SetStatInputs(MoveTemp(Lines));
		}

		/** The skill of this row, as a weapon grants it. */
		template <typename T = UCataclysmSkillTemplate>
		T* Learn(const TCHAR* SkillRow) const
		{
			FCataclysmWeaponSkill Row;
			if (!System || !UCataclysmWeaponSkills::SkillOfRow(UCataclysmWeaponSkills::LoadGeneratedTable(), FName(SkillRow), Row))
			{
				return nullptr;
			}
			const FGameplayAbilitySpecHandle Handle = System->GiveAbilityInSlot(UCataclysmWeaponSkills::TemplateFor(Row.Shape),
																			  UCataclysmWeaponSkills::DesignedSlotOf(Row), /*Level=*/100, Player);
			const FGameplayAbilitySpec* const Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
			T* const Skill = Spec ? Cast<T>(Spec->GetPrimaryInstance()) : nullptr;
			if (Skill)
			{
				UCataclysmWeaponSkills::StampOnto(*Skill, Row);
			}
			return Skill;
		}

		bool Uses(UCataclysmSkillTemplate* Skill, const FVector& At) const
		{
			if (!Skill)
			{
				return false;
			}
			Skill->ClickedTarget = World->SpawnActor<ATargetPoint>(At, FRotator::ZeroRotator);
			return System->TryActivateAbility(Skill->GetCurrentAbilitySpecHandle());
		}

		ACataclysmEnemyCharacter* EnemyAt(const FVector& Where) const
		{
			FActorSpawnParameters Spawn;
			Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			ACataclysmEnemyCharacter* const Made = World->SpawnActor<ACataclysmEnemyCharacter>(Where, FRotator::ZeroRotator, Spawn);
			if (Made)
			{
				Made->AutoPossessAI = EAutoPossessAI::Disabled;
				Made->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
				Made->SetHealth(10000000.0f);
				Made->SetAttackDamage(0.0f);
			}
			return Made;
		}

		void Wait(float Seconds) const { CataclysmTestWorld::RunClock(World, Seconds); }

		/** Lets every shot in the air fly for so long: the test world's clock moves timers and no actor. */
		void Fly(float Seconds) const
		{
			for (float Flown = 0.0f; Flown < Seconds; Flown += 0.02f)
			{
				for (TActorIterator<ACataclysmProjectile> It(World); It; ++It)
				{
					It->Step(0.02f);
				}
			}
		}

		ACataclysmProjectile* ShotInTheAir() const
		{
			for (TActorIterator<ACataclysmProjectile> It(World); It; ++It)
			{
				if (IsValid(*It) && !It->bFinished)
				{
					return *It;
				}
			}
			return nullptr;
		}

		/** The effects of one skill at one moment, without the models that are noted beside them. */
		TArray<FCataclysmSkillVisuals::FAsked> At(const TCHAR* SkillRow, EMoment Moment) const
		{
			return Answer.Asked.FilterByPredicate([SkillRow, Moment](const FCataclysmSkillVisuals::FAsked& One)
			{
				return One.Path && One.Moment == Moment && One.SkillRow == FName(SkillRow);
			});
		}

		FCataclysmSkillVisuals::FScopedTestAnswer Answer;
		UWorld* World = nullptr;
		ACataclysmPlayerCharacter* Player = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
	};

	/** What was told to a look that is no effect, in order. */
	struct FTold
	{
		EMoment Moment;
		FCataclysmVisualPlace Place;
	};
	TArray<FTold> Told;

	/** Hears what is asked of this weapon's models and makes none. */
	const FCataclysmOtherLook Hears = {
		[](FName Row, TOptional<EMoment> Moment) { return FCataclysmWarHeavyLooks::Look().Has(Row, Moment); },
		[](FName) { return TArray<FString>{TEXT("/Game/None.Heard")}; },
		[](const AActor&, FName, EMoment Moment, FName, const FCataclysmVisualPlace& Place) { Told.Add({Moment, Place}); },
		[](const AActor&, FName, EMoment Moment, FName, const FCataclysmVisualPlace& Place, USceneComponent*) -> AActor*
		{
			Told.Add({Moment, Place});
			return nullptr;
		},
		[](AActor&) { return false; }};

	TArray<FTold> ToldAt(EMoment Moment)
	{
		return Told.FilterByPredicate([Moment](const FTold& One) { return One.Moment == Moment; });
	}

	/** Every live patch of ground this one has left that runs along a line, or every round one. */
	TArray<ACataclysmGroundZone*> GroundOf(UWorld* World, const AActor* Owner, bool bLong)
	{
		TArray<ACataclysmGroundZone*> Found;
		for (TActorIterator<ACataclysmGroundZone> It(World); It; ++It)
		{
			if (IsValid(*It) && It->GetOwner() == Owner && It->IsLong() == bLong)
			{
				Found.Add(*It);
			}
		}
		return Found;
	}
}

#define CATACLYSM_WAR_HEAVY_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString&)

CATACLYSM_WAR_HEAVY_TEST(FCataclysmWarHeavyFilesTest, "Cataclysm.WarHeavyLooks.EverythingTheTenSkillsShowIsThereAndReadInAheadOfThem")
{
	using namespace CataclysmWarHeavyLooksTest;
	TestTrue(TEXT("these weapons' models are one of the kinds the game asks"), FCataclysmOtherLook::All().Contains(&FCataclysmWarHeavyLooks::Look()));
	int32 Files = 0;
	for (const TCHAR* const Row : {Earthquake, ShockwaveLeap, CatapultStone, Warcry, Worldbreaker, SunderingArc, SavageLeap, SpinningAxe, BloodFrenzy,
								   Annihilator, TEXT("War_Warhammer_Basic"), TEXT("War_Greataxe_Basic")})
	{
		TestTrue(*FString::Printf(TEXT("%s has a look of its own"), Row), FCataclysmSkillVisuals::HasOwn(FName(Row)));
		const TArray<FString> Ahead = FCataclysmSkillVisuals::FilesOf({FName(Row)});
		TArray<FString> Its = FCataclysmWarHeavyLooks::Look().FilesOf(FName(Row));
		Its.Append(ACataclysmGroundLook::FilesOf(FName(Row)));
		for (const FString& File : Its)
		{
			++Files;
			TestNotNull(*(File + TEXT(" is there")), LoadObject<UObject>(nullptr, *File));
			TestTrue(*(File + TEXT(" is read in ahead")), Ahead.Contains(File));
		}
	}
	TestTrue(*FString::Printf(TEXT("control: files were asked for (%d)"), Files), Files > 40);
	for (const FString& File : ACataclysmGroundLook::FilesOf(FName(Earthquake)))
	{
		TestTrue(*(File + TEXT(": the ground Shockwave Leap leaves is Earthquake's, read in with the leap")),
				 FCataclysmSkillVisuals::FilesOf({FName(ShockwaveLeap)}).Contains(File));
	}
	return true;
}

/** Each plate goes back into the floor by its material's own words, `Fly.z` seconds after it rose: nobody may take it away before that. */
CATACLYSM_WAR_HEAVY_TEST(FCataclysmWarHeavyWaveTest, "Cataclysm.WarHeavyLooks.EveryPlateOfAWaveIsBackInTheFloorBeforeTheWaveIsTakenAway")
{
	using namespace CataclysmWarHeavyLooksTest;
	const FStage Scene(TEXT("Warhammer"));
	const FCataclysmPlateWave First = FCataclysmWarHeavyLooks::WaveOf(FName(Earthquake), 6.0f * M, false);
	const FCataclysmPlateWave Second = FCataclysmWarHeavyLooks::WaveOf(FName(Earthquake), 6.0f * M, true);
	const FCataclysmPlateWave Whole = FCataclysmWarHeavyLooks::WaveOf(FName(Worldbreaker), 8.0f * M, false);
	TestEqual(TEXT("**THE SECOND WAVE IS HALF AS HIGH**"), Second.HighCm, First.HighCm * 0.5f, 0.01f);
	TestEqual(TEXT("and as wide"), Second.RadiusCm, First.RadiusCm, 0.01f);
	TestTrue(TEXT("Worldbreaker's is higher, of larger plates and over sooner"),
			 Whole.HighCm > First.HighCm * 1.5f && Whole.LongCm > First.LongCm && Whole.RunsSeconds < First.RunsSeconds);
	for (const FCataclysmPlateWave& Wave : {First, Second, Whole})
	{
		const ACataclysmGroundLook* const Look =
			ACataclysmGroundLook::RunAWave(*Scene.Player, FName(Wave.HighCm == Whole.HighCm ? Worldbreaker : Earthquake), FVector::ZeroVector, Wave, TEXT("War"));
		if (!TestNotNull(TEXT("the wave is there"), Look))
		{
			return false;
		}
		TestTrue(*FString::Printf(TEXT("of many plates (%d)"), Look->StoneCount()), Look->StoneCount() > 60 && Look->StoneCount() < 260);
		float LastIsBack = 0.0f;
		float FirstRises = 100.0f;
		double Farthest = 0.0;
		TInlineComponentArray<UInstancedStaticMeshComponent*> Shapes(Look);
		for (const UInstancedStaticMeshComponent* Shape : Shapes)
		{
			for (int32 Index = 0; Index < Shape->GetInstanceCount(); ++Index)
			{
				FTransform Stands;
				Shape->GetInstanceTransform(Index, Stands, /*bWorldSpace=*/true);
				Farthest = FMath::Max(Farthest, FVector::Dist2D(Stands.GetLocation(), Look->GetActorLocation()));
				const float* const Its = &Shape->PerInstanceSMCustomData[Index * Shape->NumCustomDataFloats];
				FirstRises = FMath::Min(FirstRises, Its[0]);
				LastIsBack = FMath::Max(LastIsBack, Its[0] + Its[5]);
				TestTrue(TEXT("it stays up as long as something thrown so high does"), FMath::IsNearlyEqual(Its[5], ACataclysmGroundLook::PlateSeconds(Its[1]), 0.001f));
			}
		}
		TestTrue(TEXT("it begins with the blow"), FirstRises < 0.12f);
		TestTrue(*FString::Printf(TEXT("the last ring is where the blow ends (%.0f of %.0f cm)"), Farthest, Wave.RadiusCm),
				 Farthest <= Wave.RadiusCm && Farthest > Wave.RadiusCm - Wave.LongCm);
		TestTrue(*FString::Printf(TEXT("**THE LAST PLATE IS BACK IN THE FLOOR** after %.2f s, and the wave goes after %.2f s"), LastIsBack, Look->GetLifeSpan()),
				 Look->GetLifeSpan() >= LastIsBack && Look->GetLifeSpan() < LastIsBack + 0.2f);
	}
	return true;
}

CATACLYSM_WAR_HEAVY_TEST(FCataclysmWarHeavyTwiceTest, "Cataclysm.WarHeavyLooks.EarthquakesSecondStrikeIsToldToTheWaveAsALaterBlow")
{
	using namespace CataclysmWarHeavyLooksTest;
	for (const bool bTwice : {false, true})
	{
		Told.Reset();
		ON_SCOPE_EXIT { Told.Reset(); };
		FStage Scene(TEXT("Warhammer"));
		Scene.Answer.InPlaceOfTheOtherLooks.Add(&Hears);
		UCataclysmSkillTemplate* const Skill = Scene.Learn(Earthquake);
		if (bTwice && Scene.System)
		{
			FCataclysmPoolAction Again;
			Again.Event = FName(TEXT("skill_use"));
			Again.Percent = 100.0f;
			Again.bRepeatSkill = true;
			Again.RepeatSharePercent = 50.0f;
			Again.TriggerKey = FName(TEXT("Test:Earthquake strikes twice"));
			Again.RequiredTags.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Slot.Heavy"), /*ErrorIfNotFound=*/false));
			Scene.System->SetPoolActions({Again});
		}
		if (!TestTrue(TEXT("set-up: Earthquake is used"), Scene.Uses(Skill, FVector(3.0f * M, 0.0f, 0.0f))))
		{
			return false;
		}
		Scene.Wait(5.0f);
		const TArray<FTold> Waves = ToldAt(EMoment::Way);
		if (!TestEqual(bTwice ? TEXT("**TWO WAVES**") : TEXT("CONTROL: one wave"), Waves.Num(), bTwice ? 2 : 1))
		{
			return false;
		}
		TestEqual(TEXT("as wide as it strikes"), Waves[0].Place.RadiusCm, 6.0f * M, 1.0f);
		TestFalse(TEXT("the first as high as it can be"), Waves[0].Place.bLaterBlow);
		if (bTwice)
		{
			TestTrue(TEXT("**AND THE SECOND KNOWS THAT IT IS ONE**"), Waves[1].Place.bLaterBlow);
		}
	}
	return true;
}

CATACLYSM_WAR_HEAVY_TEST(FCataclysmWarHeavyFissuresTest, "Cataclysm.WarHeavyLooks.EarthquakesThreeFissuresAreTrenchesAsLongAsTheyBurn")
{
	using namespace CataclysmWarHeavyLooksTest;
	const FStage Scene(TEXT("Warhammer"));
	UCataclysmSkillTemplate* const Skill = Scene.Learn(Earthquake);
	if (!TestNotNull(TEXT("set-up: Earthquake"), Skill))
	{
		return false;
	}
	Scene.Wears({{UCataclysmDamageCalculation::GroundStarFissuresStat, 3.0f}, {UCataclysmDamageCalculation::GroundStarLengthMetresStat, 8.0f}});
	if (!TestTrue(TEXT("set-up: it is used"), Scene.Uses(Skill, FVector(3.0f * M, 0.0f, 0.0f))))
	{
		return false;
	}
	Scene.Wait(1.5f);
	const TArray<ACataclysmGroundZone*> Fissures = GroundOf(Scene.World, Scene.Player, /*bLong=*/true);
	if (!TestEqual(TEXT("set-up: three fissures"), Fissures.Num(), 3))
	{
		return false;
	}
	TArray<TWeakObjectPtr<ACataclysmGroundLook>> Trenches;
	for (const ACataclysmGroundZone* const One : Fissures)
	{
		if (!TestEqual(TEXT("**EACH HAS ITS TRENCH**"), One->LooksUnderIt.Num(), 1) || !TestTrue(TEXT("and it is there"), One->LooksUnderIt[0].IsValid()))
		{
			return false;
		}
		const ACataclysmGroundLook* const Look = One->LooksUnderIt[0].Get();
		Trenches.Add(One->LooksUnderIt[0]);
		TestTrue(TEXT("with slabs that lean at its sides"), Look->StoneCount() >= 4);
		TestTrue(TEXT("half way along it"), FVector::Dist2D(Look->GetActorLocation(), (One->GetActorLocation() + One->FarEnd) * 0.5) < 5.0);
		TestFalse(TEXT("and open"), Look->IsClosing());
	}
	Scene.Wait(6.0f);
	for (const TWeakObjectPtr<ACataclysmGroundLook>& One : Trenches)
	{
		TestTrue(TEXT("**IT CLOSES WITH ITS FISSURE**"), !One.IsValid() || One->IsClosing());
	}
	return true;
}

CATACLYSM_WAR_HEAVY_TEST(FCataclysmWarHeavyWarcryTest, "Cataclysm.WarHeavyLooks.WarcrysDustGoesAllRoundOrAsAFanTowardTheAimAndNeverBoth")
{
	using namespace CataclysmWarHeavyLooksTest;
	for (const bool bFan : {false, true})
	{
		const FStage Scene(TEXT("Warhammer"));
		UCataclysmSkillTemplate* const Skill = Scene.Learn(Warcry);
		if (bFan && Scene.System)
		{
			Scene.Wears({{UCataclysmSelfBuffSkill::TauntConeMetresStat, 20.0f}, {UCataclysmSelfBuffSkill::TauntConeDegreesStat, 60.0f}});
		}
		// ALONG Y: along X a fan that was never turned would look right.
		if (!TestTrue(TEXT("set-up: Warcry is used"), Scene.Uses(Skill, FVector(0.0f, 5.0f * M, 0.0f))))
		{
			return false;
		}
		Scene.Wait(1.5f);
		const auto Ring = Scene.At(Warcry, EMoment::Shout);
		const auto Fan = Scene.At(Warcry, EMoment::LineAhead);
		if (!TestEqual(bFan ? TEXT("**NO RING**") : TEXT("a ring"), Ring.Num(), bFan ? 0 : 1)
			|| !TestEqual(bFan ? TEXT("**A FAN**") : TEXT("CONTROL: no fan"), Fan.Num(), bFan ? 1 : 0))
		{
			return false;
		}
		TestEqual(TEXT("as far as it is heard"), bFan ? Fan[0].DrawnCm : Ring[0].DrawnCm, bFan ? 20.0f * M : 10.0f * M, 1.0f);
		if (bFan)
		{
			TestEqual(TEXT("the way the user aims"), Fan[0].Yaw, 90.0f, 1.0f);
		}
	}
	return true;
}

CATACLYSM_WAR_HEAVY_TEST(FCataclysmWarHeavyPloughTest, "Cataclysm.WarHeavyLooks.ALeapThatPloughsTearsTheWholeWayOpenAndRunsOnItsFeet")
{
	using namespace CataclysmWarHeavyLooksTest;
	TestNotNull(TEXT("there is a movement for it"), FCataclysmSkillMovements::Find(FName(ShockwaveLeap), ECataclysmMovementPart::Ploughs, 0));
	for (const bool bPloughs : {false, true})
	{
		Told.Reset();
		ON_SCOPE_EXIT { Told.Reset(); };
		FStage Scene(TEXT("Warhammer"));
		Scene.Answer.InPlaceOfTheOtherLooks.Add(&Hears);
		UCataclysmMovementSkill* const Skill = Scene.Learn<UCataclysmMovementSkill>(ShockwaveLeap);
		if (bPloughs && Scene.System)
		{
			Scene.Wears({{UCataclysmMovementSkill::MovementPloughsStat, 1.0f}});
		}
		if (!TestTrue(TEXT("set-up: Shockwave Leap is used"), Scene.Uses(Skill, FVector(9.0f * M, 0.0f, 0.0f)))
			|| !TestTrue(TEXT("set-up: it is under way"), Skill->bInTheAir))
		{
			return false;
		}
		const TArray<FTold> Torn = ToldAt(EMoment::Ploughed);
		TestEqual(bPloughs ? TEXT("**EARTH FLIES BEFORE THE HEAD**") : TEXT("CONTROL: no earth in the air"), Scene.At(ShockwaveLeap, EMoment::Ploughs).Num(), bPloughs ? 1 : 0);
		if (!TestEqual(bPloughs ? TEXT("**A TRENCH**") : TEXT("CONTROL: no trench"), Torn.Num(), bPloughs ? 1 : 0))
		{
			return false;
		}
		if (bPloughs)
		{
			TestTrue(TEXT("from where it began"), FVector::Dist2D(Torn[0].Place.At, FVector::ZeroVector) < 1.0);
			TestTrue(TEXT("**TO WHERE IT ENDS**"), FVector::Dist2D(Torn[0].Place.Toward, Scene.Player->GetActorLocation()) < 0.6 * M);
			TestTrue(TEXT("as wide as it strikes"), Torn[0].Place.RadiusCm > 0.0f);
		}
		TestEqual(TEXT("nothing has struck yet"), Scene.At(ShockwaveLeap, EMoment::Arrive).Num(), 0);
		Scene.Wait(1.5f);
		TestEqual(TEXT("and at the end the head goes in, once"), Scene.At(ShockwaveLeap, EMoment::Arrive).Num(), 1);
	}
	return true;
}

/** The two that leave ground behind, each with its own. */
CATACLYSM_WAR_HEAVY_TEST(FCataclysmWarHeavyLeftBehindTest, "Cataclysm.WarHeavyLooks.TheGroundALeapAndAStoneLeaveIsSeenAsWideAsItIsAndUntilItEnds")
{
	using namespace CataclysmWarHeavyLooksTest;
	TestTrue(TEXT("slabs for the leap"), FCataclysmWarHeavyLooks::BreaksAt(FName(ShockwaveLeap), EMoment::LeftBehind) == FCataclysmWarHeavyLooks::EBreaks::Slabs);
	TestTrue(TEXT("a heap for the stone"), FCataclysmWarHeavyLooks::BreaksAt(FName(CatapultStone), EMoment::LeftBehind) == FCataclysmWarHeavyLooks::EBreaks::Heap);
	for (const TCHAR* const Row : {ShockwaveLeap, CatapultStone})
	{
		for (const bool bLeaves : {false, true})
		{
			const FStage Scene(TEXT("Warhammer"));
			UCataclysmSkillTemplate* const Skill = Scene.Learn(Row);
			if (bLeaves && Scene.System)
			{
				Scene.Wears({{UCataclysmDamageCalculation::ZoneAtImpactSecondsStat, 4.0f}});
			}
			if (!TestTrue(TEXT("set-up: it is used"), Scene.Uses(Skill, FVector(7.0f * M, 0.0f, 0.0f))))
			{
				return false;
			}
			Scene.Wait(1.5f);
			Scene.Fly(2.0f);
			Scene.Wait(0.1f);
			TestEqual(*FString::Printf(TEXT("%s: set-up: it struck"), Row), Scene.At(Row, EMoment::Arrive).Num(), 1);
			const auto Left = Scene.At(Row, EMoment::LeftBehind);
			if (TestEqual(*FString::Printf(TEXT("%s: %s"), Row, bLeaves ? TEXT("**THE GROUND IT LEAVES IS SEEN**") : TEXT("CONTROL: none is left")), Left.Num(), bLeaves ? 1 : 0)
				&& bLeaves)
			{
				TestEqual(TEXT("three meters across"), Left[0].DrawnCm, 1.5f * M, 1.0f);
				TestTrue(TEXT("where it struck"), FVector::Dist2D(Left[0].At, Scene.At(Row, EMoment::Arrive)[0].At) < 0.6 * M);
			}
		}
	}
	return true;
}

CATACLYSM_WAR_HEAVY_TEST(FCataclysmWarHeavyReadiesTest, "Cataclysm.WarHeavyLooks.TheStoneIsPriedOutAtTheUserAndTheFloorTremblesWhereWorldbreakerWillStrike")
{
	using namespace CataclysmWarHeavyLooksTest;
	{
		Told.Reset();
		ON_SCOPE_EXIT { Told.Reset(); };
		FStage Scene(TEXT("Warhammer"));
		Scene.Answer.InPlaceOfTheOtherLooks.Add(&Hears);
		if (!TestTrue(TEXT("set-up: Catapult Stone is used"), Scene.Uses(Scene.Learn(CatapultStone), FVector(0.0f, 9.0f * M, 0.0f))))
		{
			return false;
		}
		const TArray<FTold> Pried = ToldAt(EMoment::Readies);
		if (TestEqual(TEXT("**A STONE COMES LOOSE**"), Pried.Num(), 1))
		{
			TestTrue(TEXT("at the user"), FVector::Dist2D(Pried[0].Place.At, Scene.Player->GetActorLocation()) < 1.0);
			TestTrue(TEXT("toward where it will fly"), (Pried[0].Place.Toward - Pried[0].Place.At).GetSafeNormal2D().Y > 0.99);
			float Waited = 0.0f;
			while (!Scene.ShotInTheAir() && Waited < 3.0f)
			{
				Scene.Wait(0.05f);
				Waited += 0.05f;
			}
			TestEqual(TEXT("**AND IT KNEW WHEN IT IS STRUCK AWAY**"), Pried[0].Place.Seconds, Waited, 0.11f);
		}
	}
	const FStage Scene(TEXT("Warhammer"));
	const FVector Where(0.0f, 6.0f * M, 0.0f);
	if (!TestTrue(TEXT("set-up: Worldbreaker is used"), Scene.Uses(Scene.Learn(Worldbreaker), Where)))
	{
		return false;
	}
	Scene.Wait(1.0f);
	const auto Trembles = Scene.At(Worldbreaker, EMoment::Readies);
	if (TestEqual(TEXT("**THE FLOOR TREMBLES**"), Trembles.Num(), 1))
	{
		TestTrue(TEXT("**WHERE IT WILL STRIKE** and not at the user"), FVector::Dist2D(Trembles[0].At, Where) < 0.5 * M);
	}
	TestEqual(TEXT("nothing has struck yet"), Scene.At(Worldbreaker, EMoment::Arrive).Num(), 0);
	Scene.Wait(2.0f);
	const auto Struck = Scene.At(Worldbreaker, EMoment::Arrive);
	if (TestEqual(TEXT("then the floor slams up"), Struck.Num(), 1))
	{
		TestEqual(TEXT("as wide as it strikes"), Struck[0].DrawnCm, 8.0f * M, 1.0f);
	}
	TestNotNull(TEXT("the hammer is held up until then"), FCataclysmSkillMovements::Find(FName(Worldbreaker), ECataclysmMovementPart::Held, 0));
	return true;
}

CATACLYSM_WAR_HEAVY_TEST(FCataclysmWarHeavyReadiedOnceTest, "Cataclysm.WarHeavyLooks.WorldbreakerMadeTwiceTremblesOnceBecauseTheSecondBlowHasNoWait")
{
	using namespace CataclysmWarHeavyLooksTest;
	const FStage Scene(TEXT("Warhammer"));
	UCataclysmSkillTemplate* const Skill = Scene.Learn(Worldbreaker);
	if (!TestTrue(TEXT("set-up"), Skill && Scene.System))
	{
		return false;
	}
	FCataclysmPoolAction Again;
	Again.Event = FName(TEXT("skill_use"));
	Again.Percent = 100.0f;
	Again.bRepeatSkill = true;
	Again.RepeatSharePercent = 50.0f;
	Again.TriggerKey = FName(TEXT("Test:Worldbreaker strikes twice"));
	Again.RequiredTags.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Slot.Ultimate"), /*ErrorIfNotFound=*/false));
	Scene.System->SetPoolActions({Again});
	if (!TestTrue(TEXT("set-up: Worldbreaker is used"), Scene.Uses(Skill, FVector(0.0f, 6.0f * M, 0.0f))))
	{
		return false;
	}
	Scene.Wait(6.0f);
	TestEqual(TEXT("set-up: two blows"), Scene.At(Worldbreaker, EMoment::Arrive).Num(), 2);
	TestEqual(TEXT("**THE FLOOR TREMBLES ONCE**: nothing would end a second"), Scene.At(Worldbreaker, EMoment::Readies).Num(), 1);
	return true;
}

CATACLYSM_WAR_HEAVY_TEST(FCataclysmWarHeavyAxeRollsTest, "Cataclysm.WarHeavyLooks.TheAxeRollsOutOnItsEdgeAndComesBackFlatFromWhereItTurned")
{
	using namespace CataclysmWarHeavyLooksTest;
	for (const bool bAtTheCursor : {false, true})
	{
		const FStage Scene(TEXT("Greataxe"));
		UCataclysmSkillTemplate* const Skill = Scene.Learn(SpinningAxe);
		if (bAtTheCursor && Scene.System)
		{
			Scene.Wears({{UCataclysmProjectileSkill::ProjectileLandsAtAimStat, 1.0f}});
		}
		if (!TestTrue(TEXT("set-up: Spinning Axe is thrown"), Scene.Uses(Skill, FVector(5.0f * M, 0.0f, 0.0f))))
		{
			return false;
		}
		for (float Waited = 0.0f; !Scene.ShotInTheAir() && Waited < 3.0f; Waited += 0.05f)
		{
			Scene.Wait(0.05f);
		}
		const ACataclysmProjectile* const Axe = Scene.ShotInTheAir();
		if (!TestNotNull(TEXT("set-up: it flies"), Axe))
		{
			return false;
		}
		Scene.Fly(0.1f);
		TestEqual(TEXT("**ON ITS EDGE AS IT GOES OUT**"), Axe->HowFarOnItsEdge(), 1.0f, 0.001f);
		TestEqual(TEXT("and it saws"), Scene.At(SpinningAxe, EMoment::Flight).Num(), 1);
		TestEqual(TEXT("it has not turned"), Scene.At(SpinningAxe, EMoment::TurnsBack).Num() + Scene.At(SpinningAxe, EMoment::FlightBack).Num(), 0);
		for (int32 Step = 0; Step < 100 && Scene.At(SpinningAxe, EMoment::TurnsBack).IsEmpty(); ++Step)
		{
			Scene.Fly(0.02f);
		}
		const auto Turns = Scene.At(SpinningAxe, EMoment::TurnsBack);
		if (!TestEqual(TEXT("**GRAVEL WHERE IT TURNS**"), Turns.Num(), 1))
		{
			return false;
		}
		const double Out = FVector::Dist2D(Turns[0].At, Scene.Player->GetActorLocation());
		TestTrue(*FString::Printf(TEXT("%s (%.0f cm)"), bAtTheCursor ? TEXT("**AT THE CURSOR**") : TEXT("CONTROL: at the end of its way"), Out),
				 bAtTheCursor ? FMath::Abs(Out - 5.0 * M) < 0.8 * M : Out > 10.0 * M);
		TestEqual(TEXT("and it flies back as something else"), Scene.At(SpinningAxe, EMoment::FlightBack).Num(), 1);
		Scene.Fly(0.24f);
		if (TestTrue(TEXT("set-up: it is still on its way"), IsValid(Axe) && !Axe->bFinished))
		{
			TestEqual(TEXT("**FLAT ON ITS WAY BACK**"), Axe->HowFarOnItsEdge(), 0.0f, 0.001f);
		}
	}
	return true;
}

CATACLYSM_WAR_HEAVY_TEST(FCataclysmWarHeavyRecalledTest, "Cataclysm.WarHeavyLooks.TheAxeCalledBackComesFromWhereItWasAndTheArcIsAsLongAsThat")
{
	using namespace CataclysmWarHeavyLooksTest;
	const FStage Scene(TEXT("Greataxe"));
	UCataclysmSkillTemplate* const Throws = Scene.Learn(SpinningAxe);
	UCataclysmStrikeSkill* const Arc = Scene.Learn<UCataclysmStrikeSkill>(SunderingArc);
	if (!TestTrue(TEXT("set-up: both skills"), Throws && Arc))
	{
		return false;
	}
	Scene.Wears({{UCataclysmStrikeSkill::StrikeRecallsTheThrownAxeMetresStat, 12.0f}});
	if (!TestTrue(TEXT("set-up: the axe is thrown"), Scene.Uses(Throws, FVector(11.0f * M, 0.0f, 0.0f))))
	{
		return false;
	}
	for (float Waited = 0.0f; !Scene.ShotInTheAir() && Waited < 3.0f; Waited += 0.05f)
	{
		Scene.Wait(0.05f);
	}
	Scene.Fly(0.4f);
	const ACataclysmProjectile* const Axe = Scene.ShotInTheAir();
	if (!TestNotNull(TEXT("set-up: it flies"), Axe))
	{
		return false;
	}
	const FVector Was = Axe->GetActorLocation();
	const float AwayCm = static_cast<float>(FVector::Dist2D(Was, Scene.Player->GetActorLocation()));
	if (!TestTrue(TEXT("set-up: farther than the arc reaches by itself"), AwayCm > 5.0f * M)
		|| !TestTrue(TEXT("set-up: Sundering Arc is used"), Scene.Uses(Arc, FVector(3.0f * M, 0.0f, 0.0f))))
	{
		return false;
	}
	const auto Back = Scene.At(SunderingArc, EMoment::Recalled);
	if (TestEqual(TEXT("**IT IS SEEN AS IT COMES BACK**"), Back.Num(), 1))
	{
		TestTrue(TEXT("from where it was"), FVector::Dist2D(Back[0].At, Was) < 1.0);
		TestTrue(TEXT("to the user"), FVector::Dist2D(Back[0].Toward, Scene.Player->GetActorLocation()) < 1.0);
	}
	Scene.Wait(3.0f);
	const auto Ways = Scene.At(SunderingArc, EMoment::Way);
	if (TestEqual(TEXT("one arc"), Ways.Num(), 1))
	{
		TestEqual(TEXT("**AS FAR OUT AS THE AXE WAS**"), Ways[0].DrawnCm, AwayCm, 2.0f);
	}
	// WITHOUT AN AXE IN THE AIR it is as long as it always is.
	Arc->CooldownOverride = 0.01f;
	Scene.Wait(2.0f);
	TestTrue(TEXT("set-up: it is used again"), Scene.Uses(Arc, FVector(3.0f * M, 0.0f, 0.0f)));
	Scene.Wait(3.0f);
	const auto Later = Scene.At(SunderingArc, EMoment::Way);
	if (TestEqual(TEXT("another arc"), Later.Num(), 2))
	{
		TestEqual(TEXT("CONTROL: with no axe in the air, its own four meters"), Later[1].DrawnCm, 4.0f * M, 1.0f);
	}
	TestEqual(TEXT("and nothing comes back"), Scene.At(SunderingArc, EMoment::Recalled).Num(), 1);
	return true;
}

CATACLYSM_WAR_HEAVY_TEST(FCataclysmWarHeavySheafTest, "Cataclysm.WarHeavyLooks.SparksFlyFromHeavyArmorAloneAndThickerTheMoreItTakesForOthers")
{
	using namespace CataclysmWarHeavyLooksTest;
	const CataclysmTestWorld::FScopedEvasionRoll NeverEvaded(99.9f);
	TArray<float> Strengths;
	for (const int32 Others : {0, 1, 3})
	{
		const FStage Scene(TEXT("Greataxe"));
		UCataclysmSkillTemplate* const Arc = Scene.Learn(SunderingArc);
		ACataclysmEnemyCharacter* const Armored = Scene.EnemyAt(FVector(2.4f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up"), Arc && Armored))
		{
			return false;
		}
		Armored->ArchetypeRow = FName(TEXT("Brute"));
		const FVector Places[] = {FVector(1.5f, 1.2f, 0.0f), FVector(1.5f, -1.2f, 0.0f), FVector(2.2f, 1.9f, 0.0f)};
		for (int32 Index = 0; Index < Others; ++Index)
		{
			if (ACataclysmEnemyCharacter* const Light = Scene.EnemyAt(Places[Index] * M))
			{
				Light->ArchetypeRow = FName(TEXT("Hellhound"));
			}
		}
		if (!TestTrue(TEXT("set-up: one is in heavy armor"), UCataclysmEnemyStrength::IsHeavilyArmoured(Armored)))
		{
			return false;
		}
		// THE FIRST TIME WITHOUT THE ENCHANTMENT, beside the others.
		if (Others == 3)
		{
			TestTrue(TEXT("set-up: used without it"), Scene.Uses(Arc, Armored->GetActorLocation()));
			Scene.Wait(3.0f);
			TestEqual(TEXT("CONTROL: all four are struck"), Scene.At(SunderingArc, EMoment::Hit).Num(), 4);
			TestEqual(TEXT("**SPARKS FROM THE ONE IN HEAVY ARMOR ALONE**"), Scene.At(SunderingArc, EMoment::OnHeavyArmour).Num(), 1);
			continue;
		}
		Scene.Wears({{UCataclysmStrikeSkill::StrikeOntoOneArmouredPercentPerOtherStat, 25.0f}});
		TestTrue(TEXT("set-up: it is used"), Scene.Uses(Arc, Armored->GetActorLocation()));
		Scene.Wait(3.0f);
		TestEqual(TEXT("**ONLY THAT ONE IS STRUCK**"), Scene.At(SunderingArc, EMoment::Hit).Num(), 1);
		const auto Sparks = Scene.At(SunderingArc, EMoment::OnHeavyArmour);
		if (!TestEqual(TEXT("and sparks fly from it"), Sparks.Num(), 1))
		{
			return false;
		}
		TestTrue(TEXT("away from the user"), Sparks[0].Toward.X > Sparks[0].At.X + 50.0);
		Strengths.Add(Sparks[0].Strength);
	}
	if (TestEqual(TEXT("set-up: two were compared"), Strengths.Num(), 2))
	{
		TestTrue(*FString::Printf(TEXT("**THICKER WITH ONE BESIDE IT** (%.2f, %.2f)"), Strengths[0], Strengths[1]), Strengths[1] > Strengths[0] + 0.05f);
	}
	return true;
}

/** Savage Leap to an enemy, with a second one 7 m on and a third as far again: it leaps on twice. */
CATACLYSM_WAR_HEAVY_TEST(FCataclysmWarHeavyLeapsOnTest, "Cataclysm.WarHeavyLooks.EachFurtherLeapFliesThereAndThrowsUpLess")
{
	using namespace CataclysmWarHeavyLooksTest;
	const FStage Scene(TEXT("Greataxe"));
	UCataclysmMovementSkill* const Leap = Scene.Learn<UCataclysmMovementSkill>(SavageLeap);
	const FVector Landing(6.0f * M, 0.0f, 0.0f);
	TArray<const ACataclysmEnemyCharacter*> Enemies;
	for (const float Beside : {0.0f, 7.0f, 14.0f})
	{
		Enemies.Add(Scene.EnemyAt(Landing + FVector(0.0f, Beside * M, 0.0f)));
	}
	if (!TestTrue(TEXT("set-up"), Leap && !Enemies.Contains(nullptr)))
	{
		return false;
	}
	Scene.Wears({{UCataclysmMovementSkill::MovementLeapChainReachMetresStat, 8.0f}, {UCataclysmMovementSkill::MovementLeapChainLeapsStat, 2.0f}});
	if (!TestTrue(TEXT("set-up: Savage Leap is used"), Scene.Uses(Leap, Landing)))
	{
		return false;
	}
	bool bSeenOnItsWay = false;
	const float BodyAtHome = static_cast<float>(FVector::Dist2D(Scene.Player->GetMesh()->GetComponentLocation(), Scene.Player->GetActorLocation()));
	TestTrue(TEXT("set-up: the body flies the first leap"), BodyAtHome > M);
	// BETWEEN THE FIRST LANDING AND THE SLAM AFTER IT: how long its body stands where it landed, and how long it flies.
	constexpr float Step = 0.01f;
	float Stood = 0.0f;
	float Flew = 0.0f;
	bool bCouldWalk = false;
	for (float Waited = 0.0f; Leap->IsActive() && Waited < 4.0f; Waited += Step)
	{
		CataclysmTestWorld::RunClock(Scene.World, Step, Step);
		const bool bFlies = FVector::Dist2D(Scene.Player->GetMesh()->GetComponentLocation(), Scene.Player->GetActorLocation()) > M;
		bSeenOnItsWay |= Leap->LeapsChained == 1 && bFlies;
		if (Leap->IsActive() && !UCataclysmMovementSkill::IsInTheAir(Scene.Player))
		{
			bCouldWalk |= !UCataclysmMovementSkill::IsLeapingOn(Scene.Player);
			(bFlies ? Flew : Stood) += Leap->LeapsChained == 0 ? Step : 0.0f;
		}
	}
	TestEqual(TEXT("set-up: two leaps more"), Leap->LeapsChained, 2);
	TestEqual(TEXT("the time between two slams is what it was"), Stood + Flew, Leap->SecondsBetweenArrivals, 3.0f * Step);
	TestEqual(TEXT("**ITS FIRST THIRD THE BODY STANDS IN THE SLAM**"), Stood, Leap->SecondsBetweenArrivals / 3.0f, 3.0f * Step);
	TestFalse(TEXT("**AND THE PLAYER TAKES NO STEP FROM THE FIRST LANDING TO THE LAST**"), bCouldWalk);
	TestFalse(TEXT("but does afterwards"), UCataclysmMovementSkill::IsLeapingOn(Scene.Player));
	TestTrue(TEXT("**THE BODY FLIES TO THE NEXT ONE** and is not simply there"), bSeenOnItsWay);
	const auto Lands = Scene.At(SavageLeap, EMoment::Arrive);
	if (!TestEqual(TEXT("**THREE LANDINGS ARE SEEN**"), Lands.Num(), 3))
	{
		return false;
	}
	for (int32 Index = 0; Index < 3; ++Index)
	{
		TestTrue(*FString::Printf(TEXT("landing %d is beside its enemy"), Index + 1), FVector::Dist2D(Lands[Index].At, Enemies[Index]->GetActorLocation()) < 2.0 * M);
	}
	TestTrue(*FString::Printf(TEXT("**FEWER SPLINTERS EACH TIME** (%.2f, %.2f, %.2f)"), Lands[0].Strength, Lands[1].Strength, Lands[2].Strength),
			 Lands[0].Strength > Lands[1].Strength + 0.2f && Lands[1].Strength > Lands[2].Strength + 0.2f && Lands[2].Strength > 0.1f);
	const auto Hits = Scene.At(SavageLeap, EMoment::Hit);
	if (TestEqual(TEXT("**AND EACH OF THE THREE SHOWS THE BLOW**"), Hits.Num(), 3))
	{
		for (int32 Index = 0; Index < 3; ++Index)
		{
			TestTrue(*FString::Printf(TEXT("the blow of slam %d is on its enemy"), Index + 1), FVector::Dist2D(Hits[Index].At, Enemies[Index]->GetActorLocation()) < M);
		}
	}

	// THE NEXT USE BEGINS ANEW.
	Scene.Wait(60.0f);
	Scene.Player->SetActorLocation(FVector::ZeroVector);
	if (TestTrue(TEXT("set-up: it is used a second time"), Scene.Uses(Leap, Landing)))
	{
		Scene.Wait(3.0f);
		const auto Again = Scene.At(SavageLeap, EMoment::Arrive);
		if (TestTrue(TEXT("set-up: and lands"), Again.Num() > 3))
		{
			TestEqual(TEXT("**THE SECOND USE'S FIRST LANDING IS AS STRONG AS THE FIRST ONE'S**"), Again[3].Strength, Lands[0].Strength, 0.01f);
		}
	}
	return true;
}

/** Savage Leap leaps on to an enemy with a stronger one 4 m past it, and the blow is moved to that one, as Heaviest Body moves it. */
CATACLYSM_WAR_HEAVY_TEST(FCataclysmWarHeavyMovedSlamTest, "Cataclysm.WarHeavyLooks.AFurtherLandingIsDrawnWhereItsBlowFalls")
{
	using namespace CataclysmWarHeavyLooksTest;
	const FStage Scene(TEXT("Greataxe"));
	UCataclysmMovementSkill* const Leap = Scene.Learn<UCataclysmMovementSkill>(SavageLeap);
	const FVector Landing(6.0f * M, 0.0f, 0.0f);
	const ACataclysmEnemyCharacter* const First = Scene.EnemyAt(Landing);
	const ACataclysmEnemyCharacter* const Second = Scene.EnemyAt(Landing + FVector(0.0f, 7.0f * M, 0.0f));
	ACataclysmEnemyCharacter* const Strongest = Scene.EnemyAt(Landing + FVector(0.0f, 11.0f * M, 0.0f));
	if (!TestTrue(TEXT("set-up"), Leap && First && Second && Strongest))
	{
		return false;
	}
	Strongest->RarityStep = 1;
	Scene.Wears({{UCataclysmMovementSkill::MovementLeapChainReachMetresStat, 8.0f}, {UCataclysmMovementSkill::MovementLeapChainLeapsStat, 1.0f},
				 {UCataclysmAreaStrikes::HalfAsWideStat, 1.0f}, {UCataclysmEnemyMoves::PullsGoToTheStrongestStat, 1.0f}});
	if (!TestTrue(TEXT("set-up: Savage Leap is used"), Scene.Uses(Leap, Landing)))
	{
		return false;
	}
	Scene.Wait(3.0f);
	const auto Lands = Scene.At(SavageLeap, EMoment::Arrive);
	if (TestTrue(TEXT("set-up: it leaps on"), Leap->LeapsChained == 1 && Lands.Num() >= 2))
	{
		TestTrue(TEXT("set-up: the player lands beside the nearer one"), FVector::Dist2D(Scene.Player->GetActorLocation(), Strongest->GetActorLocation()) > 2.0 * M);
		TestTrue(TEXT("**THE LANDING IS DRAWN AT THE STRONGEST, where the blow falls**"), FVector::Dist2D(Lands.Last().At, Strongest->GetActorLocation()) < 0.5 * M);
	}
	return true;
}

/** Annihilator, and one it struck is thrown out of its reach before the last blow. */
CATACLYSM_WAR_HEAVY_TEST(FCataclysmWarHeavyThroughTheFloorTest, "Cataclysm.WarHeavyLooks.TheLastBlowRunsThroughTheFloorToEveryoneItStruck")
{
	using namespace CataclysmWarHeavyLooksTest;
	const CataclysmTestWorld::FScopedEvasionRoll NeverEvaded(99.9f);
	for (const bool bReaches : {false, true})
	{
		const FStage Scene(TEXT("Greataxe"));
		UCataclysmSkillTemplate* const Skill = Scene.Learn(Annihilator);
		const ACataclysmEnemyCharacter* const Stays = Scene.EnemyAt(FVector(2.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* const Goes = Scene.EnemyAt(FVector(0.0f, 2.0f * M, 0.0f));
		const ACataclysmEnemyCharacter* const NeverStruck = Scene.EnemyAt(FVector(-7.0f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up"), Skill && Stays && Goes && NeverStruck))
		{
			return false;
		}
		if (bReaches)
		{
			Scene.Wears({{UCataclysmStrikeSkill::StrikeFinalHitReachesStruckMetresStat, 10.0f}});
		}
		if (!TestTrue(TEXT("set-up: Annihilator is used"), Scene.Uses(Skill, Stays->GetActorLocation())))
		{
			return false;
		}
		for (float Waited = 0.0f; Scene.At(Annihilator, EMoment::Hit).Num() < 4 && Waited < 3.0f; Waited += 0.05f)
		{
			Scene.Wait(0.05f);
		}
		Goes->SetActorLocation(FVector(0.0f, 7.0f * M, Goes->GetActorLocation().Z));
		for (float Waited = 0.0f; Skill->IsActive() && Waited < 6.0f; Waited += 0.1f)
		{
			Scene.Wait(0.1f);
		}
		TestEqual(TEXT("the last blow throws the floor up"), Scene.At(Annihilator, EMoment::Finish).Num(), 1);
		const auto Lines = Scene.At(Annihilator, EMoment::LineAhead);
		const auto Under = Scene.At(Annihilator, EMoment::FromBelow);
		TestEqual(bReaches ? TEXT("**A LINE THROUGH THE FLOOR TO EACH OF THE TWO IT STRUCK**") : TEXT("CONTROL: no line"), Lines.Num(), bReaches ? 2 : 0);
		if (TestEqual(bReaches ? TEXT("**AND THE FLOOR JUMPS UNDER BOTH**") : TEXT("CONTROL: and no floor jumps"), Under.Num(), bReaches ? 2 : 0) && bReaches && Lines.Num() == 2)
		{
			TestTrue(TEXT("the one inside its circle"), FVector::Dist2D(Under[0].At, Stays->GetActorLocation()) < 1.0
														   && FVector::Dist2D(Lines[0].Toward, Stays->GetActorLocation()) < 1.0);
			TestTrue(TEXT("and the one that was struck and is far now"), FVector::Dist2D(Under[1].At, Goes->GetActorLocation()) < 1.0
																			&& FVector::Dist2D(Lines[1].Toward, Goes->GetActorLocation()) < 1.0);
		}
	}
	return true;
}

CATACLYSM_WAR_HEAVY_TEST(FCataclysmWarHeavyFrenzyCutsTest, "Cataclysm.WarHeavyLooks.BloodFrenzyThatMakesThemBleedOpensACutOnEachThatBleeds")
{
	using namespace CataclysmWarHeavyLooksTest;
	for (const bool bCuts : {false, true})
	{
		const FStage Scene(TEXT("Greataxe"));
		UCataclysmSkillTemplate* const Skill = Scene.Learn(BloodFrenzy);
		ACataclysmEnemyCharacter* const Near = Scene.EnemyAt(FVector(3.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* const Farther = Scene.EnemyAt(FVector(0.0f, 12.0f * M, 0.0f));
		ACataclysmEnemyCharacter* const TooFar = Scene.EnemyAt(FVector(-20.0f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up"), Skill && Near && Farther && TooFar))
		{
			return false;
		}
		if (bCuts)
		{
			FCataclysmPoolAction Rolls;
			Rolls.Event = FName(TEXT("skill_use"));
			Rolls.Pool = FName(UCataclysmAbilitySystemComponent::RollSkillAilmentsAction);
			Rolls.bRollSkillAilments = true;
			Rolls.Percent = 100.0f;
			Rolls.EventValue = 15.0f;
			Rolls.Ailment = UCataclysmDebuffs::BleedTag();
			Rolls.RequiredTags.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Slot.Support"), /*ErrorIfNotFound=*/false));
			Rolls.TriggerKey = FName(TEXT("Test:Blood Frenzy makes them bleed"));
			Scene.System->SetPoolActions({Rolls});
		}
		if (!TestTrue(TEXT("set-up: Blood Frenzy is used"), Scene.Uses(Skill, Near->GetActorLocation())))
		{
			return false;
		}
		Scene.Wait(1.5f);
		const auto Bleeds = [](const AActor* Who) { return UCataclysmSkillEffects::HasTag(Who, UCataclysmDebuffs::BleedTag()); };
		TestTrue(TEXT("set-up: who bleeds"), Bleeds(Near) == bCuts && Bleeds(Farther) == bCuts && !Bleeds(TooFar));
		const auto Cuts = Scene.At(BloodFrenzy, EMoment::Wound);
		if (TestEqual(bCuts ? TEXT("**A CUT ON EACH OF THE TWO**") : TEXT("CONTROL: no cut"), Cuts.Num(), bCuts ? 2 : 0) && bCuts)
		{
			TestTrue(TEXT("the nearest first"), FVector::Dist2D(Cuts[0].At, Near->GetActorLocation()) < 1.0);
			TestTrue(TEXT("and the farther one"), FVector::Dist2D(Cuts[1].At, Farther->GetActorLocation()) < 1.0);
		}
	}
	return true;
}

CATACLYSM_WAR_HEAVY_TEST(FCataclysmWarHeavyStripsTest, "Cataclysm.WarHeavyLooks.AsManyStripsHangOnTheAxeAsEnemiesBledAndEndWithIt")
{
	using namespace CataclysmWarHeavyLooksTest;
	FStage Scene(TEXT("Greataxe"));
	const FCataclysmOtherLook& Look = FCataclysmWarHeavyLooks::Look();
	UStaticMeshComponent* Hand = nullptr;
	for (UStaticMeshComponent* One : TInlineComponentArray<UStaticMeshComponent*>(Scene.Player))
	{
		Hand = One->GetName() == TEXT("RightHandWeapon") ? One : Hand;
	}
	// ANY MODEL IN PLACE OF THE BOUGHT AXE, which a checkout without the pack does not have.
	UStaticMesh* const Shaft = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (!TestTrue(TEXT("set-up: a hand and something in it"), Hand && Shaft))
	{
		return false;
	}
	Hand->SetVisibility(true);
	Hand->SetStaticMesh(Shaft);
	FCataclysmVisualPlace Place;
	Place.At = Place.Toward = Scene.Player->GetActorLocation();
	AActor* const Shown = Look.Begin(*Scene.Player, FName(BloodFrenzy), EMoment::While, TEXT("War"), Place, Scene.Player->GetMesh());
	if (!TestNotNull(TEXT("the dry cloth that says it is up"), Shown))
	{
		return false;
	}
	TestEqual(TEXT("with nobody bleeding there is no other"), FCataclysmWarHeavyLooks::StripsOn(*Scene.Player), 0);
	Look.SetStrength(*Shown, 3.0f / FCataclysmWarHeavyLooks::MostStrips);
	TestEqual(TEXT("**THREE THAT BLEED, THREE STRIPS**"), FCataclysmWarHeavyLooks::StripsOn(*Scene.Player), 3);
	Look.SetStrength(*Shown, 1.0f);
	TestEqual(TEXT("eight, and that is the most"), FCataclysmWarHeavyLooks::StripsOn(*Scene.Player), 8);
	Look.SetStrength(*Shown, 1.0f / FCataclysmWarHeavyLooks::MostStrips);
	TestEqual(TEXT("and down to one"), FCataclysmWarHeavyLooks::StripsOn(*Scene.Player), 1);
	TestTrue(TEXT("it is this kind's to end"), Look.End(*Shown));
	Scene.Wait(1.5f);
	TestEqual(TEXT("**AND THEN NONE IS LEFT**"), FCataclysmWarHeavyLooks::StripsOn(*Scene.Player), 0);
	TestFalse(TEXT("a stranger's actor is not"), Look.End(*Scene.Player));
	return true;
}

CATACLYSM_WAR_HEAVY_TEST(FCataclysmWarHeavyCutsTest, "Cataclysm.WarHeavyLooks.TheArcsCutRunsLevelAndTheAxesTwoCross")
{
	using namespace CataclysmWarHeavyLooksTest;
	const FStage Scene(TEXT("Greataxe"));
	FCataclysmWarSignAsk Ask;
	Ask.Sign = ECataclysmWarSign::OpenCut;
	Ask.From = Scene.Player->GetActorLocation() + Scene.Player->GetActorForwardVector() * 200.0;
	const auto Runs = [&](int32 Steps)
	{
		Ask.Steps = Steps;
		TArray<FVector> Ways;
		for (const FCataclysmWarSigns::FPlaced& One : FCataclysmWarSigns::PlacesOn(*Scene.Player, Ask))
		{
			Ways.Add(One.Piece.Stands.GetUnitAxis(EAxis::Z));
		}
		return Ways;
	};
	const TArray<FVector> Along = Runs(3);
	const TArray<FVector> Level = Runs(FCataclysmWarSigns::LevelCut);
	const TArray<FVector> Two = Runs(FCataclysmWarSigns::CrossedCuts);
	if (!TestEqual(TEXT("one along the chest"), Along.Num(), 1) || !TestEqual(TEXT("one level"), Level.Num(), 1) || !TestEqual(TEXT("**TWO THAT CROSS**"), Two.Num(), 2))
	{
		return false;
	}
	TestTrue(TEXT("control: the ordinary cut runs up the chest"), FMath::Abs(Along[0].Z) > 0.8);
	TestTrue(TEXT("**THE ARC'S RUNS LEVEL**"), FMath::Abs(Level[0].Z) < 0.25);
	TestTrue(TEXT("the two lean opposite ways, at a right angle"), FMath::Abs(Two[0] | Two[1]) < 0.05);
	return true;
}

/** By the game, so that the name each skill's reduced armor is stored under is the one the plates are counted from. */
CATACLYSM_WAR_HEAVY_TEST(FCataclysmWarHeavyPlatesTest, "Cataclysm.WarHeavyLooks.PlatesHangFromWhomeverEarthquakeAndCatapultStoneStruck")
{
	using namespace CataclysmWarHeavyLooksTest;
	const CataclysmTestWorld::FScopedEvasionRoll NeverEvaded(99.9f);
	const struct
	{
		const TCHAR* Weapon;
		const TCHAR* Row;
		int32 Plates;
	} Skills[] = {{TEXT("Warhammer"), Earthquake, FCataclysmWarWorn::PlatesOfEarthquake}, {TEXT("Warhammer"), CatapultStone, FCataclysmWarWorn::PlatesOfCatapultStone}};
	for (const auto& Each : Skills)
	{
		const FStage Scene(Each.Weapon);
		UCataclysmSkillTemplate* const Skill = Scene.Learn(Each.Row);
		ACataclysmEnemyCharacter* const Enemy = Scene.EnemyAt(FVector(4.0f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up"), Skill && Enemy))
		{
			return false;
		}
		TestEqual(TEXT("none before"), FCataclysmWarWorn::PlatesSaid(*Enemy), 0);
		TestTrue(TEXT("set-up: it is used"), Scene.Uses(Skill, Enemy->GetActorLocation()));
		Scene.Wait(1.5f);
		Scene.Fly(2.0f);
		TestEqual(*FString::Printf(TEXT("**%s: HOW MANY HANG**"), Each.Row), FCataclysmWarWorn::PlatesSaid(*Enemy), Each.Plates);
	}

	const FStage Scene(TEXT("Greataxe"));
	UCataclysmSkillTemplate* const Spin = Scene.Learn(Annihilator);
	ACataclysmEnemyCharacter* const Enemy = Scene.EnemyAt(FVector(2.0f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: Annihilator is used"), Spin && Enemy && Scene.Uses(Spin, Enemy->GetActorLocation())))
	{
		return false;
	}
	TArray<int32> Seen;
	for (float Waited = 0.0f; Waited < 2.5f; Waited += 0.1f)
	{
		Scene.Wait(0.1f);
		const int32 Now = FCataclysmWarWorn::PlatesSaid(*Enemy);
		if (Seen.IsEmpty() || Seen.Last() != Now)
		{
			Seen.Add(Now);
		}
	}
	TestTrue(TEXT("**ANNIHILATOR LOOSENS ONE MORE WITH EACH TURN**"), Seen.Num() >= 3 && Seen[Seen.Num() - 1] == Seen[Seen.Num() - 2] + 1);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
