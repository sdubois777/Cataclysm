// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmDamageCalculation.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillBodies.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmTriggeredSkill.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Items/CataclysmWeaponSlotsComponent.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestWorld.h"
#include "UObject/StrongObjectPtr.h"

/**
 * WHAT A TRAP OR A GADGET CASTS IS DRAWN WHERE THE DEVICE STANDS, and nothing of it on the player's body, blade or hands. The owner asked on
 * 2026-12-23 for skills turned into traps and gadgets to be tried with the new effects. The player stands 6 m from the device, near enough
 * to be given a buff (8 m), and the enemy on the far side of it, so a thing drawn at the player's place is seen to be.
 */
namespace CataclysmDeviceLooksTest
{
	constexpr float M = 100.0f;
	const FVector DeviceAt(0.0f, 6.0f * M, 0.0f);
	// WITHIN A DAGGER'S REACH OF THE DEVICE, 1.5 m: a gadget does not cast at one beyond it.
	const FVector EnemyIsAt(1.2f * M, 6.6f * M, 0.0f);

	struct FCaster
	{
		FCaster(UWorld* World, const TCHAR* Weapon, const TCHAR* DamageType = TEXT("Demonic"))
		{
			ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
			APlayerController* Controller = World->SpawnActor<APlayerController>();
			Player = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
			if (!State || !Controller || !Player)
			{
				return;
			}
			Controller->SetPlayerState(State);
			Controller->Possess(Player);
			System = State->GetCataclysmAbilitySystemComponent();
			Slots = Player->FindComponentByClass<UCataclysmWeaponSlotsComponent>();
			if (!System || !Slots)
			{
				return;
			}
			Slots->SetDamageType(DamageType);
			Slots->EquipWeaponType(Weapon);
			for (const FGameplayAttribute& Pool : {UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), UCataclysmVitalAttributeSet::GetHealthAttribute(),
												   UCataclysmVitalAttributeSet::GetMaxManaAttribute(), UCataclysmVitalAttributeSet::GetManaAttribute()})
			{
				System->SetNumericAttributeBase(Pool, 100000.0f);
			}
		}

		/** The row that makes a slot's skill a gadget's or a trap's, as the item would build it. */
		void Turns(ECataclysmAbilitySlot Slot, const TCHAR* Stat, const TCHAR* Also = nullptr, float Much = 0.0f) const
		{
			FCataclysmStatModifier Row;
			Row.Bucket = ECataclysmStatBucket::Flat;
			Row.Source = ECataclysmModifierSource::Enchantment;
			Row.Value = 1.0f;
			Row.RequiredTags.AddTag(CataclysmAbilitySlots::Tag(Slot));
			TMap<FName, FCataclysmStatInputs> Stats;
			FCataclysmStatInputs& Line = Stats.FindOrAdd(FName(Stat));
			Line.Base = 0.0f;
			Line.Modifiers.Add(Row);
			if (Also)
			{
				Row.Value = Much;
				Stats.FindOrAdd(FName(Also)).Modifiers.Add(Row);
			}
			System->SetStatInputs(MoveTemp(Stats));
		}

		ACataclysmPlayerCharacter* Player = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
		UCataclysmWeaponSlotsComponent* Slots = nullptr;
	};

	ACataclysmEnemyCharacter* EnemyAt(UWorld* World, const FVector& Where)
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(Where, FRotator::ZeroRotator, Spawn);
		if (Made)
		{
			Made->AutoPossessAI = EAutoPossessAI::Disabled;
			Made->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
			Made->SetHealth(10000000.0f);
			Made->SetAttackDamage(0.0f);
		}
		return Made;
	}

	/** Which way the player's body is turned, how many movements it has made, and what glows on it and on the weapon in its hand. */
	struct FBody
	{
		explicit FBody(const ACataclysmPlayerCharacter& Of)
			: Yaw(Of.GetActorRotation().Yaw)
			, Moved(Of.SkillMovementsMade())
			, OnTheBody(Of.GetMesh() ? Of.GetMesh()->GetOverlayMaterial() : nullptr)
			, OnTheWeapon(Hand(Of) ? Hand(Of)->GetOverlayMaterial() : nullptr)
		{
		}
		static UStaticMeshComponent* Hand(const ACataclysmPlayerCharacter& Of)
		{
			TInlineComponentArray<UStaticMeshComponent*> All(&Of);
			UStaticMeshComponent** Found =
				All.FindByPredicate([](const UStaticMeshComponent* One) { return One->GetFName() == TEXT("RightHandWeapon"); });
			return Found ? *Found : nullptr;
		}
		double Yaw;
		int32 Moved;
		const UMaterialInterface* OnTheBody;
		const UMaterialInterface* OnTheWeapon;
	};

	/** ANY MODEL in the hand: the weapons' own are a bought pack's. */
	void GiveItAModel(const ACataclysmPlayerCharacter& Player)
	{
		if (UStaticMeshComponent* const Weapon = FBody::Hand(Player); Weapon && !Weapon->GetStaticMesh())
		{
			Weapon->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
		}
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDeviceLooksTest,
								 "Cataclysm.SkillLooksDevice.WhatATrapOrAGadgetCastsIsDrawnWhereItStandsAndNotOnThePlayer",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmDeviceLooksTest::RunTest(const FString&)
{
	using namespace CataclysmDeviceLooksTest;
	int32 Casts = 0, Wounds = 0, Buffs = 0;
	for (const TCHAR* Weapon : {TEXT("Dagger"), TEXT("Warhammer"), TEXT("Greataxe"), TEXT("Wand"), TEXT("Whip")})
	{
		for (const ECataclysmAbilitySlot Slot : {ECataclysmAbilitySlot::BasicAttack, ECataclysmAbilitySlot::Heavy, ECataclysmAbilitySlot::Special,
												 ECataclysmAbilitySlot::Support, ECataclysmAbilitySlot::Ultimate})
		{
			for (const bool bTrap : {false, true})
			{
				UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
				ON_SCOPE_EXIT { World->DestroyWorld(false); };
				FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
				FCaster User(World, Weapon);
				if (!TestNotNull(TEXT("set-up: the player's weapon slots"), User.Slots))
				{
					return false;
				}
				const FCataclysmWeaponSkill* Skill = User.Slots->GetAvailableSkills().FindByPredicate(
					[Slot](const FCataclysmWeaponSkill& One) { return One.Slot == Slot; });
				if (!Skill || !ACataclysmMinion::SkillGadgetMayCast(*Skill))
				{
					continue;
				}
				const FName Looks = Skill->RowName.IsNone() ? Skill->LooksName : Skill->RowName;
				const FString What = FString::Printf(TEXT("%s from a %s"), *Looks.ToString(), bTrap ? TEXT("trap") : TEXT("gadget"));
				if (!FCataclysmSkillVisuals::HasOwn(Looks))
				{
					continue;
				}
				const bool bBuff = Skill->Shape == ECataclysmSkillShape::SelfBuff;
				User.Turns(Slot, bTrap ? UCataclysmAbilitySystemComponent::SkillSlotIsATrapStat : UCataclysmAbilitySystemComponent::SkillSlotIsAGadgetStat);
				ACataclysmMinion* Device = bTrap ? ACataclysmMinion::PlaceSkillTrap(User.Player, Slot, DeviceAt)
												 : ACataclysmMinion::PlaceSkillGadget(User.Player, Slot, DeviceAt);
				ACataclysmEnemyCharacter* Enemy = EnemyAt(World, EnemyIsAt);
				if (!TestTrue(*(What + TEXT(": set-up: it stands, and an enemy beside it")), Device && Enemy))
				{
					continue;
				}
				GiveItAModel(*User.Player);
				const FBody Before(*User.Player);
				const FVector Stands = Device->GetActorLocation();
				Answer.Asked.Reset();
				TestTrue(*(What + TEXT(": it casts")), bTrap ? Device->TriggerSkillTrap(Enemy, /*bEvenForADeadPlayer=*/false, /*bEvenWhileItWaits=*/true)
															 : Device->CastPlayersSkillFromHere(/*bEvenForADeadPlayer=*/false, bBuff ? nullptr : Enemy));
				CataclysmTestWorld::RunClock(World, 1.5f);
				++Casts;
				const FBody After(*User.Player);
				TestEqual(*(What + TEXT(": THE PLAYER'S BODY MAKES NO MOVEMENT")), After.Moved, Before.Moved);
				TestEqual(*(What + TEXT(": IT DOES NOT TURN")), After.Yaw, Before.Yaw, 0.1);
				TestTrue(*(What + TEXT(": AND NOTHING GLOWS ON IT OR ITS WEAPON")),
						 After.OnTheBody == Before.OnTheBody && After.OnTheWeapon == Before.OnTheWeapon);

				bool bAtTheDevice = false;
				for (const FCataclysmSkillVisuals::FAsked& One : Answer.Asked)
				{
					const FString Each = FString::Printf(TEXT("%s: %s"), *What, One.Path);
					const float FromPlayer = FVector::Dist2D(One.At, User.Player->GetActorLocation());
					const float FromDevice = FVector::Dist2D(One.At, Stands);
					// OR AT THE ENEMY THAT SET IT OFF, for a trap whose slot casts round that enemy.
					bAtTheDevice |= FromDevice < 0.8f * M
						|| (bTrap && ACataclysmMinion::SkillTrapCastsAroundItsEnemy(Slot) && FVector::Dist2D(One.At, EnemyIsAt) < 0.8f * M);
					switch (One.Moment)
					{
					case ECataclysmVisualMoment::DeviceGiven:
						++Buffs;
						TestTrue(*(Each + TEXT(": A BUFF ARRIVES ON THE PLAYER")), bBuff && FromPlayer < 1.0f);
						break;
					case ECataclysmVisualMoment::DeviceGives:
						TestTrue(*(Each + TEXT(": IT RUNS FROM THE DEVICE TO THE PLAYER")),
								 bBuff && FromDevice < 1.0f && FVector::Dist2D(One.Toward, User.Player->GetActorLocation()) < 1.0f);
						break;
					case ECataclysmVisualMoment::Weapon:
					case ECataclysmVisualMoment::Shoulders:
					case ECataclysmVisualMoment::While:
						AddError(Each + TEXT(": DRAWN ON THE PLAYER'S BODY OR WEAPON"));
						break;
					default:
						TestTrue(*(Each + TEXT(": NOT DRAWN AT THE PLAYER")), FromPlayer > FromDevice);
						break;
					}
					if (One.Moment == ECataclysmVisualMoment::Wound)
					{
						++Wounds;
						// ON THE SIDE THE DEVICE STANDS. The player stands on another side of the enemy than the device.
						const FVector Side = (One.At - Enemy->GetActorLocation()).GetSafeNormal2D();
						const FVector ToDevice = (Stands - EnemyIsAt).GetSafeNormal2D();
						TestTrue(*(Each + TEXT(": THE WOUND IS ON THE SIDE OF THE DEVICE")), FVector::DotProduct(Side, ToDevice) > 0.95f);
					}
				}
				TestTrue(*(What + TEXT(": SOMETHING IS DRAWN WHERE THE DEVICE CASTS IT")), bAtTheDevice);
			}
		}
	}
	TestTrue(TEXT("control: casts were made"), Casts >= 18);
	TestTrue(TEXT("control: a wound was left"), Wounds >= 2);
	TestTrue(TEXT("control: a buff was given"), Buffs >= 4);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDevicesShotLooksTest, "Cataclysm.SkillLooksDevice.AShotOutOfATrapOrAGadgetShowsWhereItComesDown",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * BLOOD PYRE'S SPLASH IS NOT AMONG THEM: it costs health, and no device casts a skill that does. The look as wide as its skill strikes is
 * therefore Catapult Stone's, given here because its own is not made yet, and Malefice has one of a single spot.
 */
bool FCataclysmDevicesShotLooksTest::RunTest(const FString&)
{
	using namespace CataclysmDeviceLooksTest;
	struct FShot
	{
		const TCHAR* DamageType;
		const TCHAR* Weapon;
		ECataclysmAbilitySlot Slot;
		const TCHAR* Row;
		bool bADeviceMayCastIt;
		bool bGiveItALook;
	};
	int32 Wide = 0, Spots = 0;
	for (const FShot& Shot : {FShot{TEXT("Demonic"), TEXT("Fist"), ECataclysmAbilitySlot::Special, TEXT("Demonic_Fist_Special"), false, false},
							  FShot{TEXT("Demonic"), TEXT("Wand"), ECataclysmAbilitySlot::Heavy, TEXT("Demonic_Wand_Heavy"), true, false},
							  FShot{TEXT("War"), TEXT("Warhammer"), ECataclysmAbilitySlot::Special, TEXT("War_Warhammer_Special"), true, true}})
	{
		const ECataclysmAbilitySlot Slot = Shot.Slot;
		for (const bool bTrap : {false, true})
		{
			UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
			ON_SCOPE_EXIT { World->DestroyWorld(false); };
			FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
			if (Shot.bGiveItALook)
			{
				Answer.InPlaceOfTheTable.Add({Shot.Row, ECataclysmVisualMoment::Arrive, TEXT("/Game/None.None"), ECataclysmVisualSize::Radius, 100.0f, 12});
				Answer.InPlaceOfTheTable.Add({Shot.Row, ECataclysmVisualMoment::Hit, TEXT("/Game/None.None"), ECataclysmVisualSize::Body, 100.0f, 12});
			}
			FCaster User(World, Shot.Weapon, Shot.DamageType);
			if (!TestNotNull(TEXT("set-up: the player's weapon slots"), User.Slots))
			{
				return false;
			}
			const FCataclysmWeaponSkill* Skill = User.Slots->GetAvailableSkills().FindByPredicate(
				[Slot](const FCataclysmWeaponSkill& One) { return One.Slot == Slot; });
			if (!TestTrue(*FString::Printf(TEXT("set-up: %s is held, flies, and has a look for its end"), Shot.Row),
						  Skill && Skill->RowName == FName(Shot.Row) && Skill->Shape == ECataclysmSkillShape::Projectile
							  && Skill->Params.SpeedCmPerSecond > 0.0f && FCataclysmSkillVisuals::HasFor(Skill->RowName, ECataclysmVisualMoment::Arrive)))
			{
				continue;
			}
			TestEqual(*FString::Printf(TEXT("whether a device may cast %s"), Shot.Row), ACataclysmMinion::SkillGadgetMayCast(*Skill), Shot.bADeviceMayCastIt);
			if (!Shot.bADeviceMayCastIt)
			{
				continue;
			}
			const FName Row = Skill->RowName;
			const FString What = FString::Printf(TEXT("%s from a %s"), *Row.ToString(), bTrap ? TEXT("trap") : TEXT("gadget"));
			User.Turns(Slot, bTrap ? UCataclysmAbilitySystemComponent::SkillSlotIsATrapStat : UCataclysmAbilitySystemComponent::SkillSlotIsAGadgetStat);
			ACataclysmMinion* Device = bTrap ? ACataclysmMinion::PlaceSkillTrap(User.Player, Slot, DeviceAt)
											 : ACataclysmMinion::PlaceSkillGadget(User.Player, Slot, DeviceAt);
			ACataclysmEnemyCharacter* Enemy = EnemyAt(World, EnemyIsAt);
			if (!TestTrue(*(What + TEXT(": set-up: it stands, and an enemy beside it")), Device && Enemy))
			{
				continue;
			}
			Answer.Asked.Reset();
			TestTrue(*(What + TEXT(": set-up: it casts")), bTrap ? Device->TriggerSkillTrap(Enemy, /*bEvenForADeadPlayer=*/false, /*bEvenWhileItWaits=*/true)
																  : Device->CastPlayersSkillFromHere(/*bEvenForADeadPlayer=*/false, Enemy));
			CataclysmTestWorld::RunClock(World, 1.5f);
			int32 Shots = 0;
			for (TActorIterator<ACataclysmProjectile> It(World); It; ++It)
			{
				++Shots;
				for (float Flown = 0.0f; Flown < 5.0f && !It->bFinished; Flown += 0.02f)
				{
					It->Step(0.02f);
				}
			}
			TestTrue(*(What + TEXT(": set-up: a shot flew")), Shots > 0);
			const auto At = [&Answer, Row](ECataclysmVisualMoment Moment)
			{
				return Answer.Asked.FilterByPredicate([Row, Moment](const FCataclysmSkillVisuals::FAsked& One) { return One.SkillRow == Row && One.Moment == Moment; });
			};
			TestTrue(*(What + TEXT(": set-up: it struck")), !At(ECataclysmVisualMoment::Hit).IsEmpty());
			const bool bWide = FCataclysmSkillVisuals::IsAsWideAsItStrikes(Row, ECataclysmVisualMoment::Arrive);
			++(bWide ? Wide : Spots);
			TArray<FCataclysmSkillVisuals::FAsked> Ends = At(ECataclysmVisualMoment::Arrive);
			// ONE LOOK OF AN EFFECT AND OF MODELS is one end (Catapult Stone's boulder).
			if (Ends.ContainsByPredicate([](const FCataclysmSkillVisuals::FAsked& One) { return One.Path != nullptr; }))
			{
				Ends.RemoveAll([](const FCataclysmSkillVisuals::FAsked& One) { return One.Path == nullptr; });
			}
			TestEqual(*(What + TEXT(": **ITS END IS SEEN ONCE FOR EACH SHOT, UNLESS ITS BLOW SHOWS THAT SPOT**")), Ends.Num(), bWide ? Shots : 0);
			for (const FCataclysmSkillVisuals::FAsked& One : Ends)
			{
				TestTrue(*(What + TEXT(": **AT THE ENEMY AND NOT AT THE PLAYER**")), FVector::Dist2D(One.At, EnemyIsAt) < 1.5f * M);
			}
		}
	}
	TestEqual(TEXT("control: a splash out of a gadget and one out of a trap"), Wide, 2);
	TestEqual(TEXT("control: and a skill with a look for a single spot out of each"), Spots, 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTrapsSpearLooksTest,
								 "Cataclysm.SkillLooksDevice.ATrapsSkewerLeavesItsSpearLeaningAwayFromTheTrap",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Skewer with its patch of fire, out of a trap 6 m beside the player. */
bool FCataclysmTrapsSpearLooksTest::RunTest(const FString&)
{
	using namespace CataclysmDeviceLooksTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	FCaster User(World, TEXT("Spear"));
	if (!TestNotNull(TEXT("set-up: the player's weapon slots"), User.Slots))
	{
		return false;
	}
	User.Turns(ECataclysmAbilitySlot::Special, UCataclysmAbilitySystemComponent::SkillSlotIsATrapStat,
			   UCataclysmDamageCalculation::ZoneAtImpactSecondsStat, 4.0f);
	ACataclysmMinion* const Trap = ACataclysmMinion::PlaceSkillTrap(User.Player, ECataclysmAbilitySlot::Special, DeviceAt);
	ACataclysmEnemyCharacter* const Enemy = EnemyAt(World, EnemyIsAt);
	if (!TestTrue(TEXT("set-up: a trap and an enemy"), Trap && Enemy))
	{
		return false;
	}
	const FBody Before(*User.Player);
	const FVector Stands = Trap->GetActorLocation();
	TestTrue(TEXT("set-up: it casts"), Trap->TriggerSkillTrap(Enemy, /*bEvenForADeadPlayer=*/false, /*bEvenWhileItWaits=*/true));
	CataclysmTestWorld::RunClock(World, 0.5f);
	for (int32 Step = 0; Step < 200; ++Step)
	{
		for (TActorIterator<ACataclysmProjectile> It(World); It; ++It)
		{
			It->Step(0.02f);
		}
	}
	TestEqual(TEXT("the player's body makes no movement"), FBody(*User.Player).Moved, Before.Moved);
	const FCataclysmSkillVisuals::FAsked* const Left = Answer.Asked.FindByPredicate(
		[](const FCataclysmSkillVisuals::FAsked& One) { return One.Moment == ECataclysmVisualMoment::LeftBehind; });
	if (TestNotNull(TEXT("**ITS PATCH IS SEEN**"), Left))
	{
		const FVector Leans = (Left->Toward - Left->At).GetSafeNormal2D();
		TestTrue(TEXT("**THE SPEAR LEANS THE WAY FROM THE TRAP**"), FVector::DotProduct(Leans, (Left->At - Stands).GetSafeNormal2D()) > 0.98);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFigureLooksTest,
								 "Cataclysm.SkillLooksDevice.ACopyAFigureMakesLeavesThePlayersBodyAndWeaponAlone",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** The Echo Chamber's copy. THE SAME SKILL STARTED WITHOUT THE FIGURE IS THE CONTROL: that one turns the body, moves it and heats the weapon. */
bool FCataclysmFigureLooksTest::RunTest(const FString&)
{
	using namespace CataclysmDeviceLooksTest;
	for (const TCHAR* Weapon : {TEXT("Warhammer"), TEXT("Greataxe")})
	{
		for (const bool bFigure : {false, true})
		{
			UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
			ON_SCOPE_EXIT { World->DestroyWorld(false); };
			FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
			FCaster User(World, Weapon);
			const FCataclysmWeaponSkill* Heavy = User.Slots ? User.Slots->GetAvailableSkills().FindByPredicate(
				[](const FCataclysmWeaponSkill& One) { return One.Slot == ECataclysmAbilitySlot::Heavy; }) : nullptr;
			const FString What = FString::Printf(TEXT("%s, %s"), Weapon, bFigure ? TEXT("made by a figure") : TEXT("made by the player"));
			ACataclysmEnemyCharacter* const Enemy = EnemyAt(World, FVector(0.0f, 2.0f * M, 0.0f));
			if (!TestTrue(*(What + TEXT(": set-up")), User.Player && Heavy && Enemy))
			{
				continue;
			}
			GiveItAModel(*User.Player);
			const FCataclysmWeaponSkill Skill = *Heavy;
			const FBody Before(*User.Player);
			const auto Struck = [&Answer]()
			{
				return Answer.Asked.ContainsByPredicate([](const FCataclysmSkillVisuals::FAsked& One) { return One.Moment == ECataclysmVisualMoment::Hit; });
			};
			if (bFigure)
			{
				// AS THE DUNGEON ASKS FOR IT: behind the use, without the body.
				UCataclysmAbilitySystemComponent::FFollowsTheUse Copy;
				Copy.Skill = Skill;
				Copy.Aim = Enemy->GetActorLocation() - User.Player->GetActorLocation();
				Copy.bWithoutTheBody = true;
				TestTrue(*(What + TEXT(": it starts")), User.System->CastAfterTheUse(MoveTemp(Copy)));
			}
			else
			{
				TestTrue(*(What + TEXT(": it starts")), UCataclysmTriggeredSkill::Trigger(User.Player, Skill, Enemy->GetActorLocation(), 1.0f, false));
			}
			const FBody Begun(*User.Player);
			if (const float StrikesIn = bFigure ? FCataclysmSkillBodies::GhostStrikesInSeconds(*User.Player, Skill.RowName) : 0.0f; StrikesIn > 0.1f)
			{
				CataclysmTestWorld::RunClock(World, StrikesIn - 0.05f);
				TestFalse(*(What + TEXT(": NOBODY IS STRUCK BEFORE THE FIGURE STRIKES")), Struck());
			}
			else if (bFigure)
			{
				CataclysmTestSkip::ReportSkippedHalf(*this, What + TEXT(": the figure has no clip or no body here, so its blow waits for nothing"));
			}
			TestEqual(*(What + TEXT(": THE BODY TURNS ONLY FOR THE PLAYER'S OWN")), !FMath::IsNearlyEqual(Begun.Yaw, Before.Yaw, 1.0), !bFigure);
			TestEqual(*(What + TEXT(": AND ONLY THEN ITS WEAPON GLOWS")), Begun.OnTheWeapon != Before.OnTheWeapon, !bFigure);
			if (!bFigure && Begun.Moved == Before.Moved)
			{
				CataclysmTestSkip::ReportSkippedHalf(*this, What + TEXT(": the skill's own clip is not here, so its movement is not looked at"));
			}
			CataclysmTestWorld::RunClock(World, 1.6f);
			const FBody After(*User.Player);
			TestTrue(*(What + TEXT(": the enemy is struck all the same")),
					 Struck());
			if (bFigure)
			{
				TestEqual(*(What + TEXT(": THE BODY MADE NO MOVEMENT")), After.Moved, Before.Moved);
				TestEqual(*(What + TEXT(": AND HAS NOT TURNED WHEN THE BLOW LANDED")), After.Yaw, Before.Yaw, 0.1);
			}
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTwoGlowsTest, "Cataclysm.SkillLooksDevice.AGlowThatLastsComesBackAfterAShorterOneOverIt",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Burning Wrath heats the axe for ten seconds; Molten Cleave heats it for its own blow on top. And only whoever laid a glow cools it. */
bool FCataclysmTwoGlowsTest::RunTest(const FString&)
{
	using namespace CataclysmDeviceLooksTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCaster User(World, TEXT("Greataxe"));
	if (User.Player)
	{
		GiveItAModel(*User.Player);
	}
	UStaticMeshComponent* const Axe = User.Player ? FBody::Hand(*User.Player) : nullptr;
	if (!TestNotNull(TEXT("set-up: an axe in the hand"), Axe))
	{
		return false;
	}
	const FName Demonic(TEXT("Demonic"));
	const TStrongObjectPtr<UMaterialInstanceDynamic> Lasting(
		FCataclysmSkillBodies::HeatWeapon(*User.Player, TEXT("Demonic_Greataxe_Support"), Demonic, 0.2f));
	UMaterialInstanceDynamic* const Short = FCataclysmSkillBodies::HeatWeapon(*User.Player, TEXT("Demonic_Greataxe_Heavy"), Demonic, 0.3f);
	TestTrue(TEXT("set-up: two glows, the shorter one seen"), Lasting.IsValid() && Short && Axe->GetOverlayMaterial() == Short);
	CataclysmTestWorld::RunClock(World, 1.2f);
	TestTrue(TEXT("THE LASTING GLOW IS BACK"), Lasting.IsValid() && Axe->GetOverlayMaterial() == Lasting.Get());
	FCataclysmSkillBodies::CoolWeapon(*User.Player, Short);
	CataclysmTestWorld::RunClock(World, 0.6f);
	TestTrue(TEXT("AND A USE THAT DID NOT LAY IT DOES NOT COOL IT"), Axe->GetOverlayMaterial() == Lasting.Get());
	FCataclysmSkillBodies::CoolWeapon(*User.Player, Lasting.Get());
	CataclysmTestWorld::RunClock(World, 0.6f);
	TestNull(TEXT("the one that laid it does"), Axe->GetOverlayMaterial());
	return true;
}

#endif // WITH_AUTOMATION_TESTS
