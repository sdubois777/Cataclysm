// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmDebuffs.h"
#include "AbilitySystem/CataclysmLodgedWeapon.h"
#include "AbilitySystem/CataclysmModelLook.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmShapeParamRows.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillMovements.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWarCloseLooks.h"
#include "AbilitySystem/CataclysmWarSign.h"
#include "AbilitySystem/CataclysmWarWorn.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Character/CataclysmBodySlide.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/BoxComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmItem.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * WHAT WAR'S AXE AND FIST SHOW, AND WHAT EACH OF THEIR SKILL ENCHANTMENTS CHANGES IN IT, 2026-12-24. How it looks is judged in pictures. HERE: that each
 * skill, used as in the game, asks for its effect at the right moment, place and size, with its enchantment and without.
 */
namespace CataclysmWarCloseLooksTest
{
	using EMoment = ECataclysmVisualMoment;
	using EPart = ECataclysmMovementPart;
	constexpr float M = 100.0f;

	const TCHAR* const BattleRage = TEXT("War_Axe_Support");
	const TCHAR* const CleavingBlow = TEXT("War_Axe_Heavy");
	const TCHAR* const SkullSplitter = TEXT("War_Axe_Ultimate");
	const TCHAR* const HeadlongCharge = TEXT("War_Axe_Movement");
	const TCHAR* const ThrownAxe = TEXT("War_Axe_Special");
	const TCHAR* const IronSkin = TEXT("War_Fist_Support");
	const TCHAR* const Haymaker = TEXT("War_Fist_Heavy");
	const TCHAR* const UnchainedFury = TEXT("War_Fist_Ultimate");
	const TCHAR* const BullRush = TEXT("War_Fist_Movement");
	const TCHAR* const Bolas = TEXT("War_Fist_Special");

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
		TWeakObjectPtr<const AActor> On;
	};
	TArray<FTold> Told;

	/** Hears what is asked of these weapons' models and makes none. */
	const FCataclysmOtherLook Hears = {
		[](FName Row, TOptional<EMoment> Moment) { return FCataclysmWarCloseLooks::Look().Has(Row, Moment); },
		[](FName) { return TArray<FString>{TEXT("/Game/None.Heard")}; },
		[](const AActor&, FName, EMoment Moment, FName, const FCataclysmVisualPlace& Place) { Told.Add({Moment, Place, nullptr}); },
		[](const AActor&, FName, EMoment Moment, FName, const FCataclysmVisualPlace& Place, USceneComponent* On) -> AActor*
		{
			Told.Add({Moment, Place, On ? On->GetOwner() : nullptr});
			return nullptr;
		},
		[](AActor&) { return false; }};

	TArray<FTold> ToldAt(EMoment Moment)
	{
		return Told.FilterByPredicate([Moment](const FTold& One) { return One.Moment == Moment; });
	}

	/** Runs the clock until a use has ended, moving the player by the game's own root motion. */
	void WalkUntilItEnds(const FStage& Scene, const UCataclysmSkillTemplate& Skill, float AtMostSeconds)
	{
		UCharacterMovementComponent* const Moves = Scene.Player->GetCharacterMovement();
		constexpr float Tick = 1.0f / 60.0f;
		for (float Spent = 0.0f; Spent < AtMostSeconds && Skill.IsActive(); Spent += 3.0f * Tick)
		{
			for (int32 Each = 0; Each < 3; ++Each)
			{
				Moves->TickComponent(Tick, LEVELTICK_All, &Moves->PrimaryComponentTick);
			}
			CataclysmTestWorld::RunClock(Scene.World, 3.0f * Tick, 3.0f * Tick);
		}
	}

	/** A wall across X, whose face looks back at the player. */
	AActor* WallAt(const FStage& Scene, float FaceX)
	{
		const FVector Middle(FaceX + 20.0f, 0.0f, 0.0f);
		AActor* const Wall = Scene.World->SpawnActor<AActor>(Middle, FRotator::ZeroRotator);
		if (Wall)
		{
			UBoxComponent* const Solid = NewObject<UBoxComponent>(Wall);
			Solid->InitBoxExtent(FVector(20.0f, 20.0f * M, 5.0f * M));
			Solid->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
			Solid->SetCollisionObjectType(ECC_WorldStatic);
			Solid->SetCollisionResponseToAllChannels(ECR_Block);
			Wall->SetRootComponent(Solid);
			Solid->RegisterComponent();
			Wall->SetActorLocation(Middle);
		}
		return Wall;
	}

	void WaitForAShot(const FStage& Scene)
	{
		for (float Waited = 0.0f; !Scene.ShotInTheAir() && Waited < 3.0f; Waited += 0.05f)
		{
			Scene.Wait(0.05f);
		}
	}
}

#define CATACLYSM_WAR_CLOSE_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString&)

CATACLYSM_WAR_CLOSE_TEST(FCataclysmWarCloseFilesTest, "Cataclysm.WarCloseLooks.EverythingTheTenSkillsShowIsThereAndReadInAheadOfThem")
{
	using namespace CataclysmWarCloseLooksTest;
	TestTrue(TEXT("these weapons' models are one of the kinds the game asks"), FCataclysmOtherLook::All().Contains(&FCataclysmWarCloseLooks::Look()));
	int32 Files = 0;
	for (const TCHAR* const Row : {BattleRage, CleavingBlow, SkullSplitter, HeadlongCharge, ThrownAxe, IronSkin, Haymaker, UnchainedFury, BullRush, Bolas,
								   TEXT("War_Axe_Basic"), TEXT("War_Fist_Basic")})
	{
		TestTrue(*FString::Printf(TEXT("%s has a look of its own"), Row), FCataclysmSkillVisuals::HasOwn(FName(Row)));
		const TArray<FString> Ahead = FCataclysmSkillVisuals::FilesOf({FName(Row)});
		for (const FString& File : Ahead)
		{
			++Files;
			TestNotNull(*(File + TEXT(" is there")), LoadObject<UObject>(nullptr, *File));
		}
		for (const FString& File : FCataclysmWarCloseLooks::Look().FilesOf(FName(Row)))
		{
			TestTrue(*(File + TEXT(" is read in ahead")), Ahead.Contains(File));
		}
	}
	TestTrue(*FString::Printf(TEXT("control: files were asked for (%d)"), Files), Files > 40);
	return true;
}

/** THE MODELS THEMSELVES, on a body, with nothing in place of them. */
CATACLYSM_WAR_CLOSE_TEST(FCataclysmWarCloseWornTest, "Cataclysm.WarCloseLooks.WhatIsWornComesUndoneAndFallsAndBandsThatAreStruckRing")
{
	using namespace CataclysmWarCloseLooksTest;
	const FStage Scene(TEXT("Fist"));
	const FCataclysmOtherLook& Look = FCataclysmWarCloseLooks::Look();
	const auto Models = [&]()
	{
		int32 Count = 0;
		for (TActorIterator<ACataclysmModelLook> It(Scene.World); It; ++It)
		{
			Count += IsValid(*It) ? 1 : 0;
		}
		return Count;
	};
	FCataclysmVisualPlace Place;
	Place.At = Place.Toward = Scene.Player->GetActorLocation();
	Place.Seconds = 8.0f;
	const struct
	{
		const TCHAR* Row;
		int32 Pieces;
		float ClosingSeconds;
	} Worn[] = {{BattleRage, 1, 0.7f}, {IronSkin, 1, 1.4f}, {UnchainedFury, 5, 0.7f}};
	for (const auto& Each : Worn)
	{
		TestEqual(TEXT("set-up: nothing hangs on the body"), Models(), 0);
		AActor* const Shown = Look.Begin(*Scene.Player, FName(Each.Row), EMoment::While, TEXT("War"), Place, Scene.Player->GetMesh());
		if (!TestNotNull(*FString::Printf(TEXT("%s: it is worn"), Each.Row), Shown))
		{
			return false;
		}
		TestEqual(*FString::Printf(TEXT("%s: in so many pieces"), Each.Row), Models(), Each.Pieces);
		Scene.Wait(3.0f);
		TestTrue(*FString::Printf(TEXT("**%s: AND STILL THERE THREE SECONDS LATER**"), Each.Row), IsValid(Shown));
		TestTrue(TEXT("it is this kind's to end"), Look.End(*Shown));
		TestTrue(TEXT("it does not vanish"), Models() > 0);
		Scene.Wait(Each.ClosingSeconds + 0.3f);
		TestEqual(*FString::Printf(TEXT("**%s: THEN NOTHING IS LEFT**"), Each.Row), Models(), 0);
	}
	// STRUCK: ended and begun again in one frame, the bands before go unseen and the new ones ring.
	AActor* const Before = Look.Begin(*Scene.Player, FName(IronSkin), EMoment::While, TEXT("War"), Place, Scene.Player->GetMesh());
	TestFalse(TEXT("CONTROL: bands that clap shut do not ring"), FCataclysmWarCloseLooks::BandsWereStruck(*Scene.Player));
	if (TestNotNull(TEXT("set-up"), Before))
	{
		Look.End(*Before);
		AActor* const After = Look.Begin(*Scene.Player, FName(IronSkin), EMoment::While, TEXT("War"), Place, Scene.Player->GetMesh());
		TestTrue(TEXT("**STRUCK, THEY RING**"), FCataclysmWarCloseLooks::BandsWereStruck(*Scene.Player));
		TestEqual(TEXT("**AND ONLY ONE PAIR IS SEEN**"), Models(), 1);
		if (After)
		{
			Look.End(*After);
		}
	}
	TestFalse(TEXT("a stranger's actor is not this kind's"), Look.End(*Scene.Player));
	TestTrue(TEXT("three balls, or one for each when they come from above"),
			 FCataclysmWarCloseLooks::BallsFor(1.0f) == 3 && FCataclysmWarCloseLooks::BallsFor(FCataclysmWarCloseLooks::OneBallsStrength) == 1);
	return true;
}

CATACLYSM_WAR_CLOSE_TEST(FCataclysmWarCloseRageTest, "Cataclysm.WarCloseLooks.AKillJerksBattleRagesStripTightAgainAndAPressRipsItOff")
{
	using namespace CataclysmWarCloseLooksTest;
	Told.Reset();
	ON_SCOPE_EXIT { Told.Reset(); };
	FStage Scene(TEXT("Axe"));
	Scene.Answer.InPlaceOfTheOtherLooks.Add(&Hears);
	UCataclysmSelfBuffSkill* const Rage = Scene.Learn<UCataclysmSelfBuffSkill>(BattleRage);
	Scene.Wears({{UCataclysmSelfBuffSkill::BuffPressAgainBlowPercentPerSecondStat, 25.0f}});
	if (!TestTrue(TEXT("set-up: Battle Rage is used"), Scene.Uses(Rage, FVector(3.0f * M, 0.0f, 0.0f))))
	{
		return false;
	}
	TestEqual(TEXT("one stamp"), Scene.At(BattleRage, EMoment::Cast).Num(), 1);
	const TArray<FTold> First = ToldAt(EMoment::While);
	if (!TestEqual(TEXT("**THE STRIP IS ON**"), First.Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("**AND KNOWS HOW LONG IT HAS TO COME UNDONE**"), First[0].Place.Seconds, 8.0f, 0.01f);
	Scene.Wait(4.0f);
	Rage->NoteKill();
	const TArray<FTold> Second = ToldAt(EMoment::While);
	if (TestEqual(TEXT("**A KILL JERKS IT TIGHT AGAIN**"), Second.Num(), 2))
	{
		TestEqual(TEXT("for the whole time"), Second[1].Place.Seconds, 8.0f, 0.01f);
	}
	Scene.Wait(6.0f);
	TestTrue(TEXT("set-up: it runs on"), Rage->IsActive());
	const ACataclysmEnemyCharacter* const Enemy = Scene.EnemyAt(FVector(1.5f * M, 0.0f, 0.0f));
	const FGameplayAbilitySpecHandle Handle = Rage->GetCurrentAbilitySpecHandle();
	Rage->InputReleased(Handle, Rage->GetCurrentActorInfo(), Rage->GetCurrentActivationInfo());
	Rage->InputPressed(Handle, Rage->GetCurrentActorInfo(), Rage->GetCurrentActivationInfo());
	TestFalse(TEXT("set-up: the second press ends it"), Rage->IsActive());
	TestEqual(TEXT("**ONE CHOP**"), Scene.At(BattleRage, EMoment::Way).Num(), 1);
	const auto Sparks = Scene.At(BattleRage, EMoment::Spent);
	if (TestEqual(TEXT("**AND SPARKS**"), Sparks.Num(), 1) && Enemy)
	{
		TestEqual(TEXT("**FOR AS MUCH AS WAS STILL WOUND**"), Sparks[0].Strength, 0.25f, 0.03f);
	}
	return true;
}

CATACLYSM_WAR_CLOSE_TEST(FCataclysmWarCloseCleavingTest, "Cataclysm.WarCloseLooks.CleavingBlowLoosensOnePlateAndThrownItTurnsOverAndFlies")
{
	using namespace CataclysmWarCloseLooksTest;
	const CataclysmTestWorld::FScopedEvasionRoll NeverEvaded(99.9f);
	for (const bool bThrown : {false, true})
	{
		const FStage Scene(TEXT("Axe"));
		UCataclysmSkillTemplate* const Skill = Scene.Learn(CleavingBlow);
		ACataclysmEnemyCharacter* const Enemy = Scene.EnemyAt(FVector(bThrown ? 6.0f * M : 1.8f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up"), Skill && Enemy))
		{
			return false;
		}
		if (bThrown)
		{
			Scene.Wears({{UCataclysmStrikeSkill::StrikeThrownMetresStat, 8.0f}});
		}
		if (!TestTrue(TEXT("set-up: Cleaving Blow is used"), Scene.Uses(Skill, Enemy->GetActorLocation())))
		{
			return false;
		}
		if (bThrown)
		{
			WaitForAShot(Scene);
			const ACataclysmProjectile* const Axe = Scene.ShotInTheAir();
			if (!TestNotNull(TEXT("set-up: it flies"), Axe))
			{
				return false;
			}
			TestTrue(TEXT("**BLADE OVER HANDLE**"), Axe->DoesTurnOverInTheAir());
			TestEqual(TEXT("**ONCE** in its whole reach"), Axe->ThrownTurnsPerSecond() * 8.0f * M / UCataclysmStrikeSkill::ThrownSpeedCmPerSecond, 1.0f, 0.01f);
			Scene.Fly(1.0f);
		}
		Scene.Wait(1.5f);
		TestEqual(bThrown ? TEXT("**IT IS SEEN AS IT FLIES**") : TEXT("CONTROL: nothing flies"), Scene.At(CleavingBlow, EMoment::Flight).Num(), bThrown ? 1 : 0);
		TestEqual(TEXT("a plate is torn"), Scene.At(CleavingBlow, EMoment::Hit).Num(), 1);
		FCataclysmWarSignAsk Ask;
		Ask.Sign = ECataclysmWarSign::OnePlate;
		Ask.Steps = 1;
		TestEqual(TEXT("**ONE PLATE** and not two"), FCataclysmWarSigns::PlacesOn(*Enemy, Ask).Num(), 1);
		TestTrue(TEXT("which is kept by the enemy's state"), FCataclysmWarWorn::Follows(ECataclysmWarSign::OnePlate));
	}
	return true;
}

CATACLYSM_WAR_CLOSE_TEST(FCataclysmWarCloseSplitterTest, "Cataclysm.WarCloseLooks.WhomSkullSplitterKillsBurstsAsFarAsItCutsAndASurvivorDoesNot")
{
	using namespace CataclysmWarCloseLooksTest;
	const CataclysmTestWorld::FScopedEvasionRoll NeverEvaded(99.9f);
	for (const bool bDies : {false, true})
	{
		for (const bool bWide : {false, true})
		{
			const FStage Scene(TEXT("Axe"));
			UCataclysmStrikeSkill* const Skill = Scene.Learn<UCataclysmStrikeSkill>(SkullSplitter);
			ACataclysmEnemyCharacter* const Enemy = Scene.EnemyAt(FVector(1.8f * M, 0.0f, 0.0f));
			const ACataclysmEnemyCharacter* const Beside = Scene.EnemyAt(FVector(1.8f * M, 4.0f * M, 0.0f));
			if (!TestTrue(TEXT("set-up"), Skill && Enemy && Beside))
			{
				return false;
			}
			if (bWide)
			{
				Scene.Wears({{UCataclysmStrikeSkill::StrikeArcAtLeastDegreesStat, 90.0f}});
			}
			TestEqual(TEXT("it always begins by drawing back"), static_cast<int32>(Skill->BeginsWithMovement()), static_cast<int32>(EPart::Start));
			TestEqual(bWide ? TEXT("**WIDENED IT COMES DOWN SLANTING**") : TEXT("CONTROL: else straight down"), static_cast<int32>(Skill->EndsWithMovement()),
					  static_cast<int32>(bWide ? EPart::Wide : EPart::End));
			if (bDies)
			{
				Enemy->SetHealth(1.0f);
			}
			const FVector Stood = Enemy->GetActorLocation();
			if (!TestTrue(TEXT("set-up: Skull Splitter is used"), Scene.Uses(Skill, Stood)))
			{
				return false;
			}
			Scene.Wait(3.0f);
			TestEqual(TEXT("set-up: it struck"), Scene.At(SkullSplitter, EMoment::Hit).Num(), 1);
			const auto Bursts = Scene.At(SkullSplitter, EMoment::Gore);
			if (TestEqual(bDies ? TEXT("**IT BURSTS**") : TEXT("CONTROL: a survivor does not burst"), Bursts.Num(), bDies ? 1 : 0) && bDies)
			{
				TestEqual(TEXT("**AS FAR AS IT CUTS**"), Bursts[0].DrawnCm, 5.0f * M, 1.0f);
				TestTrue(TEXT("where it died"), FVector::Dist2D(Bursts[0].At, Stood) < M);
			}
		}
	}
	return true;
}

/** Headlong Charge past two, and Bull Rush: the walk itself, its steps, and its wall. */
CATACLYSM_WAR_CLOSE_TEST(FCataclysmWarCloseChargesTest, "Cataclysm.WarCloseLooks.TheAxePloughsAsItRunsAndTheFistsStepsAreFeltAndAWallCracks")
{
	using namespace CataclysmWarCloseLooksTest;
	const CataclysmTestWorld::FScopedEvasionRoll NeverEvaded(99.9f);
	{
		const FStage Scene(TEXT("Axe"));
		UCataclysmMovementSkill* const Charge = Scene.Learn<UCataclysmMovementSkill>(HeadlongCharge);
		const ACataclysmEnemyCharacter* const Enemy = Scene.EnemyAt(FVector(4.0f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: Headlong Charge is used"), Enemy && Scene.Uses(Charge, FVector(9.0f * M, 0.0f, 0.0f))))
		{
			return false;
		}
		WalkUntilItEnds(Scene, *Charge, 4.0f);
		TestEqual(TEXT("**ONE FURROW BESIDE THE USER**"), Scene.At(HeadlongCharge, EMoment::Carried).Num(), 1);
		TestEqual(TEXT("and a cut on the one it met"), Scene.At(HeadlongCharge, EMoment::Hit).Num(), 1);
		TestEqual(TEXT("no steps are felt"), Scene.At(HeadlongCharge, EMoment::Stride).Num(), 0);
	}
	for (const bool bRebounds : {false, true})
	{
		const FStage Scene(TEXT("Fist"));
		UCataclysmMovementSkill* const Rush = Scene.Learn<UCataclysmMovementSkill>(BullRush);
		if (bRebounds)
		{
			Scene.Wears({{UCataclysmMovementSkill::ChargeReboundsMetresStat, 5.0f}});
			WallAt(Scene, 4.0f * M);
		}
		if (!TestTrue(TEXT("set-up: Bull Rush is used"), Scene.Uses(Rush, FVector(9.0f * M, 0.0f, 0.0f))))
		{
			return false;
		}
		WalkUntilItEnds(Scene, *Rush, 4.0f);
		const auto Steps = Scene.At(BullRush, EMoment::Stride);
		if (!bRebounds)
		{
			TestTrue(*FString::Printf(TEXT("**A STAMP FOR EACH STEP** of ten meters (%d)"), Steps.Num()), Steps.Num() == 5 || Steps.Num() == 6);
			for (int32 Index = 1; Index < Steps.Num(); ++Index)
			{
				TestTrue(TEXT("**LEFT AND RIGHT BY TURNS**"), Steps[Index].At.Y * Steps[Index - 1].At.Y < 0.0);
			}
		}
		const auto Cracks = Scene.At(BullRush, EMoment::AtTheWall);
		if (TestEqual(bRebounds ? TEXT("**THE WALL CRACKS**") : TEXT("CONTROL: there is no wall"), Cracks.Num(), bRebounds ? 1 : 0) && bRebounds)
		{
			TestTrue(TEXT("set-up: it rebounded"), Rush->bRebounded);
			TestTrue(TEXT("at the wall"), Cracks[0].At.X > 2.5 * M && Cracks[0].At.X < 4.0 * M);
			TestTrue(TEXT("and its stones fall away from it"), Cracks[0].Toward.X < Cracks[0].At.X - 50.0);
		}
	}
	TestNotNull(TEXT("there is a roll for it"), FCataclysmSkillMovements::Find(FName(BullRush), EPart::Again, 0));
	return true;
}

CATACLYSM_WAR_CLOSE_TEST(FCataclysmWarCloseThrownTest, "Cataclysm.WarCloseLooks.TheThrownAxeSticksInTheLastBodyUnlessItFliesBackOrSkips")
{
	using namespace CataclysmWarCloseLooksTest;
	const CataclysmTestWorld::FScopedEvasionRoll NeverEvaded(99.9f);
	TestTrue(TEXT("it turns as it flies"), UCataclysmProjectileSkill::SpinningThrowRows().Contains(FName(ThrownAxe)));
	enum class EWears { Nothing, Returns, Skips };
	for (const EWears Wears : {EWears::Nothing, EWears::Returns, EWears::Skips})
	{
		const FStage Scene(TEXT("Axe"));
		UCataclysmSkillTemplate* const Skill = Scene.Learn(ThrownAxe);
		const ACataclysmEnemyCharacter* const Enemy = Scene.EnemyAt(FVector(4.0f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up"), Skill && Enemy))
		{
			return false;
		}
		if (Wears == EWears::Returns)
		{
			Scene.Wears({{TEXT("shape_returns"), 1.0f}, {TEXT("projectile_return_damage_percent"), 50.0f}});
		}
		else if (Wears == EWears::Skips)
		{
			Scene.Wears({{UCataclysmProjectileSkill::ProjectileSkipsStat, 3.0f}, {UCataclysmProjectileSkill::ProjectileSkipMetresStat, 4.0f},
						 {UCataclysmProjectileSkill::ProjectileSkipRadiusMetresStat, 2.0f}});
		}
		if (!TestTrue(TEXT("set-up: Thrown Axe is thrown"), Scene.Uses(Skill, FVector(9.0f * M, 0.0f, 0.0f))))
		{
			return false;
		}
		WaitForAShot(Scene);
		Scene.Fly(3.0f);
		TestTrue(TEXT("set-up: it struck"), Scene.At(ThrownAxe, EMoment::Hit).Num() >= 1);
		TestEqual(Wears == EWears::Nothing ? TEXT("**IT STICKS IN THE LAST BODY**") : TEXT("**IT DOES NOT STICK**"),
				  UCataclysmLodgedWeapon::In(Enemy) != nullptr, Wears == EWears::Nothing);
		TestEqual(TEXT("it flies back only with the enchantment"), Scene.At(ThrownAxe, EMoment::FlightBack).Num(), Wears == EWears::Returns ? 1 : 0);
		const auto Landings = Scene.At(ThrownAxe, EMoment::Skips);
		if (TestEqual(TEXT("**THREE LANDINGS**, or none without the enchantment"), Landings.Num(), Wears == EWears::Skips ? 3 : 0))
		{
			for (int32 Index = 0; Index < Landings.Num(); ++Index)
			{
				TestEqual(TEXT("**GRAVEL AS FAR AS IT STRIKES**"), Landings[Index].DrawnCm, 2.0f * M, 1.0f);
				TestEqual(TEXT("four meters apart"), static_cast<float>(Landings[Index].At.X), 4.0f * M * (Index + 1), 0.6f * M);
			}
		}
		Scene.Wait(1.3f);
		TestTrue(TEXT("and after a second it is out again"), UCataclysmLodgedWeapon::In(Enemy) == nullptr);
	}
	return true;
}

CATACLYSM_WAR_CLOSE_TEST(FCataclysmWarCloseSkinTest, "Cataclysm.WarCloseLooks.AStaggerTurnedAsideStrikesSparksAndTheBandsAreStruck")
{
	using namespace CataclysmWarCloseLooksTest;
	for (const bool bJumps : {false, true})
	{
		Told.Reset();
		ON_SCOPE_EXIT { Told.Reset(); };
		FStage Scene(TEXT("Fist"));
		Scene.Answer.InPlaceOfTheOtherLooks.Add(&Hears);
		UCataclysmSelfBuffSkill* const Skin = Scene.Learn<UCataclysmSelfBuffSkill>(IronSkin);
		ACataclysmEnemyCharacter* const Enemy = Scene.EnemyAt(FVector(2.0f * M, 0.0f, 0.0f));
		if (bJumps)
		{
			Scene.Wears({{UCataclysmSelfBuffSkill::BuffStaggerShockwaveMetresStat, 4.0f}});
		}
		if (!TestTrue(TEXT("set-up: Iron Skin is used"), Enemy && Scene.Uses(Skin, Enemy->GetActorLocation())))
		{
			return false;
		}
		TestEqual(TEXT("the bands are on"), ToldAt(EMoment::While).Num(), 1);
		Scene.Wait(2.0f);
		UCataclysmSkillEffects::ApplyStagger(Enemy, Scene.Player, 1.0f);
		if (!TestEqual(TEXT("set-up: it is turned aside"), Skin->StaggersTurnedIntoDamage, 1))
		{
			return false;
		}
		TestEqual(TEXT("**SPARKS**"), Scene.At(IronSkin, EMoment::TurnedAside).Num(), 1);
		const TArray<FTold> Bands = ToldAt(EMoment::While);
		if (TestEqual(TEXT("**AND THE BANDS ARE STRUCK**"), Bands.Num(), 2))
		{
			TestEqual(TEXT("for as long as the skill still runs"), Bands[1].Place.Seconds, 8.0f, 0.2f);
		}
		const auto Dust = Scene.At(IronSkin, EMoment::AllRound);
		if (TestEqual(bJumps ? TEXT("**DUST JUMPS ALL ROUND**") : TEXT("CONTROL: no dust"), Dust.Num(), bJumps ? 1 : 0) && bJumps)
		{
			TestEqual(TEXT("as far as it staggers"), Dust[0].DrawnCm, 4.0f * M, 1.0f);
		}
	}
	return true;
}

CATACLYSM_WAR_CLOSE_TEST(FCataclysmWarCloseHaymakerTest, "Cataclysm.WarCloseLooks.WhoeverHaymakerStrikesIsSeenToSlideAndCrashesWhenItsBodyArrives")
{
	using namespace CataclysmWarCloseLooksTest;
	const CataclysmTestWorld::FScopedEvasionRoll NeverEvaded(99.9f);
	for (const bool bWall : {false, true})
	{
		const FStage Scene(TEXT("Fist"));
		UCataclysmSkillTemplate* const Skill = Scene.Learn(Haymaker);
		ACataclysmEnemyCharacter* const Enemy = Scene.EnemyAt(FVector(1.5f * M, 0.0f, 0.0f));
		if (bWall)
		{
			WallAt(Scene, 4.0f * M);
		}
		if (!TestTrue(TEXT("set-up: Haymaker is used"), Enemy && Scene.Uses(Skill, Enemy->GetActorLocation())))
		{
			return false;
		}
		const FVector Stood = Enemy->GetActorLocation();
		for (float Waited = 0.0f; Scene.At(Haymaker, EMoment::Pushed).IsEmpty() && Waited < 3.0f; Waited += 0.01f)
		{
			CataclysmTestWorld::RunClock(Scene.World, 0.01f, 0.01f);
		}
		const auto Ruts = Scene.At(Haymaker, EMoment::Pushed);
		if (!TestEqual(TEXT("**TWO RUTS**"), Ruts.Num(), 1))
		{
			return false;
		}
		const FVector Stands = Enemy->GetActorLocation();
		TestTrue(TEXT("from where it stood"), FVector::Dist2D(Ruts[0].At, Stood) < 5.0);
		const auto Blows = Scene.At(Haymaker, EMoment::Hit);
		if (TestTrue(TEXT("its blow is seen"), Blows.Num() >= 1))
		{
			TestTrue(TEXT("**WHERE THE BODY STILL IS AND NOT WHERE IT GOES**"), FVector::Dist2D(Blows[0].At, Stood) < 10.0);
		}
		TestTrue(TEXT("the way it was thrown"), (Ruts[0].Toward - Ruts[0].At).GetSafeNormal2D().X > 0.99);
		TestTrue(*FString::Printf(TEXT("set-up: it went %.0f cm"), FVector::Dist2D(Stood, Stands)), FVector::Dist2D(Stood, Stands) > (bWall ? 0.5 * M : 3.8 * M));
		TestEqual(TEXT("**NO CRACK BEFORE ITS BODY IS THERE**"), Scene.At(Haymaker, EMoment::AtTheWall).Num(), 0);
		Scene.Wait(FCataclysmBodySlide::SecondsFor(FVector::Dist2D(Stood, Stands)) + 0.1f);
		TestEqual(bWall ? TEXT("**THEN THE WALL CRACKS**") : TEXT("CONTROL: there is no wall"), Scene.At(Haymaker, EMoment::AtTheWall).Num(), bWall ? 1 : 0);
	}
	return true;
}

CATACLYSM_WAR_CLOSE_TEST(FCataclysmWarCloseFuryTest, "Cataclysm.WarCloseLooks.WhileUnchainedFuryRunsEveryPunchIsAWideSwingAndAfterItIsNot")
{
	using namespace CataclysmWarCloseLooksTest;
	const FStage Scene(TEXT("Fist"));
	UCataclysmSelfBuffSkill* const Fury = Scene.Learn<UCataclysmSelfBuffSkill>(UnchainedFury);
	const FName Basic(TEXT("War_Fist_Basic"));
	TestTrue(TEXT("CONTROL: no fury, no swing"), Scene.Player->BasicOfWhatLasts(Basic) == nullptr);
	if (!TestTrue(TEXT("set-up: Unchained Fury is used"), Scene.Uses(Fury, FVector(2.0f * M, 0.0f, 0.0f))))
	{
		return false;
	}
	const FCataclysmSkillMovement* const Wild = Scene.Player->BasicOfWhatLasts(Basic);
	if (TestNotNull(TEXT("**A WIDE SWING IN PLACE OF THE PUNCH**"), Wild))
	{
		TestTrue(TEXT("this skill's"), Wild->SkillRow == FName(UnchainedFury) && Wild->Part == EPart::ForTheBasic);
	}
	TestTrue(TEXT("another weapon's basic attack is its own"), Scene.Player->BasicOfWhatLasts(FName(TEXT("War_Sword_Basic"))) == nullptr);
	TestTrue(TEXT("and so is this weapon's heavy one"), Scene.Player->BasicOfWhatLasts(FName(Haymaker)) == nullptr);
	if (TestTrue(TEXT("set-up: a punch"), Scene.Player->PlaySkillMovement(Basic, EPart::Start)))
	{
		TestTrue(TEXT("**THE BODY SWINGS**"), Scene.Player->LastMovementBegun() && Scene.Player->LastMovementBegun()->Part == EPart::ForTheBasic);
		TestTrue(TEXT("and the blow waits for it"), Scene.Player->SecondsUntilTheSwingConnects() > 0.0f);
	}
	Scene.Wait(7.0f);
	TestFalse(TEXT("set-up: the fury is over"), Fury->IsActive());
	TestTrue(TEXT("**AND THE PUNCH IS ITSELF AGAIN**"), Scene.Player->BasicOfWhatLasts(Basic) == nullptr);
	return true;
}

CATACLYSM_WAR_CLOSE_TEST(FCataclysmWarCloseBolasTest, "Cataclysm.WarCloseLooks.ThreeBallsWindRoundOnePairOfLegsOrOneDropsRoundEach")
{
	using namespace CataclysmWarCloseLooksTest;
	const CataclysmTestWorld::FScopedEvasionRoll NeverEvaded(99.9f);
	for (const bool bHigh : {false, true})
	{
		Told.Reset();
		ON_SCOPE_EXIT { Told.Reset(); };
		FStage Scene(TEXT("Fist"));
		Scene.Answer.InPlaceOfTheOtherLooks.Add(&Hears);
		UCataclysmSkillTemplate* const Skill = Scene.Learn(Bolas);
		const FVector Where(6.0f * M, 0.0f, 0.0f);
		const ACataclysmEnemyCharacter* const One = Scene.EnemyAt(Where);
		const ACataclysmEnemyCharacter* const Other = Scene.EnemyAt(Where + FVector(1.0f * M, 1.5f * M, 0.0f));
		if (bHigh)
		{
			Scene.Wears({{UCataclysmShapeParamRows::ProjectileLobbedRadiusMetresStat, 2.5f}});
		}
		if (!TestTrue(TEXT("set-up: Bolas are thrown"), One && Other && Scene.Uses(Skill, Where)))
		{
			return false;
		}
		WaitForAShot(Scene);
		TestEqual(TEXT("they are seen as they fly"), ToldAt(EMoment::Flight).Num(), 1);
		Scene.Fly(3.0f);
		Scene.Wait(0.1f);
		const TArray<FTold> Bound = ToldAt(EMoment::Pinned);
		if (!TestEqual(bHigh ? TEXT("**ROUND THE LEGS OF BOTH**") : TEXT("round the legs of the first"), Bound.Num(), bHigh ? 2 : 1))
		{
			return false;
		}
		for (const FTold& Each : Bound)
		{
			TestEqual(bHigh ? TEXT("**ONE BALL EACH**") : TEXT("**ALL THREE**"), FCataclysmWarCloseLooks::BallsFor(Each.Place.Strength), bHigh ? 1 : 3);
			TestTrue(TEXT("on the enemy"), Each.On == One || Each.On == Other);
		}
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
