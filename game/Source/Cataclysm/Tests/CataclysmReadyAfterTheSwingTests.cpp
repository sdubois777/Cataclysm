// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Dungeon/CataclysmFloorContents.h"
#include "Engine/DataTable.h"
#include "Tests/CataclysmKeyedPlayer.h"
#include "Tests/CataclysmVoidSkillFixture.h"

/**
 * A SKILL CAN BE USED AGAIN WHEN ITS OWN SWING IS OVER. The owner, 2026-12-30, of the Demonic Axe's Carom: "it felt like I
 * wasn't allowed to throw it again until it returned to me. Which kinda defeats the point", and "all of them should be able
 * to be used again, it should just be based on the character animation time for the swing effect I think? Otherwise,
 * increasing attack speed does nothing if it's blocked on the full animation of whatever ability."
 *
 * Until then a player's throw stayed in use until its last shot had finished, and an ability cannot begin again while it is
 * in use, so a held key threw the next axe when the first was back. Now the use is over as the shot leaves the hand
 * (`UCataclysmProjectileSkill::UseEndsAsItsShotsLeave`), and what the shot still does it does as part of the use that fired
 * it (`FCataclysmAsAnEarlierUse`).
 *
 * EVERY TEST HERE PRESSES THE PLAYER'S OWN KEY (`CataclysmKeyedPlayer.h`), since the rule is about a press: a creature's
 * skill and a use started in the player's name are as they were, and the older tests of skills, which a creature uses, say
 * so. A FRAME IS A SIXTIETH OF A SECOND, and the world is told so, because a held key is counted from when its swing was
 * over only when that was within the last frame (`UCataclysmAbilitySystemComponent::NoteSkillUseBegan`).
 */
namespace CataclysmReadyAfterTheSwingTest
{
	using CataclysmKeyedPlayer::FKeyedPlayer;
	using CataclysmKeyedPlayer::KeyedFrameSeconds;
	using CataclysmVoidLastSkillsTest::FLastVoidCreature;

	constexpr float ReadyMetre = 100.0f;

	/** The world's frame and the player's attack speed. */
	void ReadyBegin(const FKeyedPlayer& Keys, float AttackSpeed)
	{
		Keys.World->DeltaTimeSeconds = KeyedFrameSeconds;
		Keys.Set(UCataclysmCombatAttributeSet::GetAttackSpeedAttribute(), AttackSpeed);
	}

	/** The skill of `Row`, as a weapon grants it, on the key of its own slot. With its own cooldown and its own cost. */
	UCataclysmSkillTemplate* ReadyLearn(const FKeyedPlayer& Keys, const FCataclysmWeaponSkill& Row)
	{
		const FGameplayAbilitySpecHandle Handle = Keys.System->GiveAbilityInSlot(
			UCataclysmWeaponSkills::TemplateFor(Row.Shape), UCataclysmWeaponSkills::DesignedSlotOf(Row), /*Level=*/1, Keys.Player);
		FGameplayAbilitySpec* const Spec = Handle.IsValid() ? Keys.System->FindAbilitySpecFromHandle(Handle) : nullptr;
		UCataclysmSkillTemplate* const Skill = Spec ? Cast<UCataclysmSkillTemplate>(Spec->GetPrimaryInstance()) : nullptr;
		if (Skill)
		{
			UCataclysmWeaponSkills::StampOnto(*Skill, Row);
		}
		return Skill;
	}

	UCataclysmSkillTemplate* ReadyLearn(const FKeyedPlayer& Keys, const TCHAR* RowName)
	{
		FCataclysmWeaponSkill Row;
		return UCataclysmWeaponSkills::SkillOfRow(UCataclysmWeaponSkills::LoadGeneratedTable(), FName(RowName), Row)
			? ReadyLearn(Keys, Row)
			: nullptr;
	}

	struct FReadyLine
	{
		const TCHAR* Stat;
		float Value;
	};

	/** Flat lines of stats, and no other line. */
	void ReadyWear(const FKeyedPlayer& Keys, const TArray<FReadyLine>& Lines)
	{
		TMap<FName, FCataclysmStatInputs> Worn;
		for (const FReadyLine& Each : Lines)
		{
			FCataclysmStatModifier Line;
			Line.Bucket = ECataclysmStatBucket::Flat;
			Line.Source = ECataclysmModifierSource::Enchantment;
			Line.Value = Each.Value;
			Worn.FindOrAdd(FName(Each.Stat)).Modifiers.Add(Line);
		}
		Keys.System->SetStatInputs(MoveTemp(Worn));
	}

	/** Frames of the clock and the controller in which NO SHOT MOVES, for a test that flies each shot by hand. */
	void ReadyTick(const FKeyedPlayer& Keys, int32 Count)
	{
		for (int32 Frame = 0; Frame < Count; ++Frame)
		{
			CataclysmTestWorld::RunClock(Keys.World, KeyedFrameSeconds, KeyedFrameSeconds);
			Keys.Controller->TickActor(KeyedFrameSeconds, LEVELTICK_All, Keys.Controller->PrimaryActorTick);
		}
	}

	/** The shots of `Skill` that are in the air. */
	TArray<ACataclysmProjectile*> ReadyShotsOf(const FKeyedPlayer& Keys, const UGameplayAbility* Skill)
	{
		TArray<ACataclysmProjectile*> Out;
		for (TActorIterator<ACataclysmProjectile> Shot(Keys.World); Shot; ++Shot)
		{
			if (IsValid(*Shot) && !Shot->bFinished && !Shot->IsOnlySeen() && Shot->WasFiredBy(Skill))
			{
				Out.Add(*Shot);
			}
		}
		return Out;
	}

	/** The key of `Slot` down until `Skill` begins once more, `Longest` seconds at most, and then up. No shot moves. */
	bool ReadyPress(const FKeyedPlayer& Keys, ECataclysmAbilitySlot Slot, const UGameplayAbility* Skill, float Longest = 3.0f)
	{
		const int32 Before = Keys.StartsOf(Skill);
		Keys.Down(Slot);
		for (int32 Frame = 0; Frame < FMath::CeilToInt(Longest / KeyedFrameSeconds) && Keys.StartsOf(Skill) == Before; ++Frame)
		{
			ReadyTick(Keys, 1);
		}
		Keys.Up(Slot);
		ReadyTick(Keys, 1);
		return Keys.StartsOf(Skill) > Before;
	}

	/** The same, and on until the shot of that use has left the hand; that shot, or null. No shot moves. */
	ACataclysmProjectile* ReadyThrow(const FKeyedPlayer& Keys, ECataclysmAbilitySlot Slot, const UGameplayAbility* Skill,
									 float Longest = 3.0f)
	{
		const TArray<ACataclysmProjectile*> Before = ReadyShotsOf(Keys, Skill);
		if (!ReadyPress(Keys, Slot, Skill, Longest))
		{
			return nullptr;
		}
		for (int32 Frame = 0; Frame < 120; ++Frame)
		{
			for (ACataclysmProjectile* Shot : ReadyShotsOf(Keys, Skill))
			{
				if (!Before.Contains(Shot))
				{
					return Shot;
				}
			}
			ReadyTick(Keys, 1);
		}
		return nullptr;
	}

	/**
	 * The key of `Slot` held until `Skill` has begun `Uses` times or `Longest` seconds have passed, every shot flying: the
	 * frame each use began in, counted from the first of the hold. `EachFrame` is called after every frame.
	 */
	TArray<int32> ReadyHold(const FKeyedPlayer& Keys, ECataclysmAbilitySlot Slot, const UGameplayAbility* Skill, int32 Uses,
							float Longest, TFunctionRef<void(int32)> EachFrame)
	{
		TArray<int32> BeganIn;
		const int32 Before = Keys.StartsOf(Skill);
		Keys.Down(Slot);
		const int32 Frames = FMath::CeilToInt(Longest / KeyedFrameSeconds);
		for (int32 Frame = 0; Frame < Frames && BeganIn.Num() < Uses; ++Frame)
		{
			Keys.Frames(1);
			while (BeganIn.Num() < Keys.StartsOf(Skill) - Before)
			{
				BeganIn.Add(Frame);
			}
			EachFrame(Frame);
		}
		Keys.Up(Slot);
		Keys.Frames(1);
		return BeganIn;
	}

	/**
	 * Empty when each use after the first began in the frame its swing was over in, give or take one; otherwise which did
	 * not. COUNTED FROM THE FIRST, so a frame lost at every use adds up and is seen.
	 */
	FString ReadyLateOrEarly(const TArray<int32>& BeganIn, float SwingSeconds)
	{
		for (int32 Use = 1; Use < BeganIn.Num(); ++Use)
		{
			const int32 Due = FMath::CeilToInt(Use * SwingSeconds / KeyedFrameSeconds - 0.01f);
			const int32 Took = BeganIn[Use] - BeganIn[0];
			if (Took < Due - 1 || Took > Due + 1)
			{
				return FString::Printf(TEXT("use %d began %d frames after the first, and %d swings of %.3f s are %d frames"),
									   Use + 1, Took, Use, SwingSeconds, Due);
			}
		}
		return FString();
	}

	/**
	 * `Axe` flown by itself until it has touched `Most` times more or has finished: what `Enemies` lost in each step in
	 * which they lost anything. The clock stands still, so nothing that burns is counted.
	 */
	void ReadyFly(ACataclysmProjectile* Axe, const TArray<const FLastVoidCreature*>& Enemies, TArray<float>& Touches, int32 Most)
	{
		const auto Held = [&Enemies]()
		{
			float Sum = 0.0f;
			for (const FLastVoidCreature* Each : Enemies)
			{
				Sum += Each->Health();
			}
			return Sum;
		};
		int32 Made = 0;
		for (int32 Step = 0; Step < 900 && Made < Most && IsValid(Axe) && !Axe->bFinished; ++Step)
		{
			const float Before = Held();
			Axe->Step(KeyedFrameSeconds);
			const float Lost = Before - Held();
			if (Lost > 0.01f)
			{
				Touches.Add(Lost);
				++Made;
			}
		}
	}

	int32 ReadyZones(const FKeyedPlayer& Keys)
	{
		int32 Count = 0;
		for (TActorIterator<ACataclysmGroundZone> Zone(Keys.World); Zone; ++Zone)
		{
			Count += IsValid(*Zone) ? 1 : 0;
		}
		return Count;
	}

	float ReadyMana(const FKeyedPlayer& Keys)
	{
		return Keys.System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetManaAttribute());
	}

	/**
	 * Every built skill of the table that has no cooldown and strikes or throws, its key held among enemies in reach at
	 * `AttackSpeed`: it begins four times, each as the swing before it is over. A ROW ADDED LATER IS ASKED TOO. Left out,
	 * and named in the log: a swing that is held and charged, which waits by the rule's second point, and a trap, of which
	 * the player's Fervour allows only so many.
	 */
	void ReadyEveryNoCooldownSkill(FAutomationTestBase& Test, float AttackSpeed)
	{
		TArray<FCataclysmWeaponSkill> Rows;
		if (const UDataTable* const Table = UCataclysmWeaponSkills::LoadGeneratedTable())
		{
			for (const FName& Name : Table->GetRowNames())
			{
				FCataclysmWeaponSkill Row;
				if (UCataclysmWeaponSkills::SkillOfRow(Table, Name, Row) && UCataclysmWeaponSkills::IsBuilt(Row)
					&& (Row.Shape == ECataclysmSkillShape::Strike || Row.Shape == ECataclysmSkillShape::Projectile)
					&& UCataclysmWeaponSkills::DesignedSlotOf(Row) != ECataclysmAbilitySlot::BasicAttack)
				{
					Rows.Add(Row);
				}
			}
		}

		int32 Asked = 0;
		TArray<FString> WaitByTheRule;
		TUniquePtr<FKeyedPlayer> Keys;
		int32 InThisWorld = 0;
		for (const FCataclysmWeaponSkill& Row : Rows)
		{
			// A NEW WORLD EVERY SIXTEEN, so what one skill leaves behind reaches few others.
			if (!Keys || ++InThisWorld >= 16)
			{
				Keys.Reset();
				Keys = MakeUnique<FKeyedPlayer>();
				InThisWorld = 0;
				if (!Test.TestTrue(*FString::Printf(TEXT("set-up: a key pressed here reaches a skill (%s)"), *Keys->Describe()),
								   Keys->IsUsable()))
				{
					return;
				}
				ReadyBegin(*Keys, AttackSpeed);
			}
			Keys->System->ClearAllAbilities();
			UCataclysmFloorContents::ClearTheFloor(*Keys->World);
			Keys->Player->SetActorLocation(FVector::ZeroVector);
			Keys->Fill();
			Keys->System->SetStatInputs(TMap<FName, FCataclysmStatInputs>());

			const FString What = FString::Printf(TEXT("%s (%s)"), *Row.Name, *Row.RowName.ToString());
			UCataclysmSkillTemplate* const Skill = ReadyLearn(*Keys, Row);
			if (!Skill)
			{
				Test.AddError(What + TEXT(": was not granted"));
				continue;
			}
			if (Skill->GetBaseCooldown() > 0.0f)
			{
				continue;
			}
			if (Skill->Params.ChargeTime > 0.0f)
			{
				WaitByTheRule.Add(What + TEXT(": held and charged"));
				continue;
			}
			if (Skill->Params.bPlacesTrap)
			{
				WaitByTheRule.Add(What + TEXT(": places a trap"));
				continue;
			}

			FLastVoidCreature Near(Keys->World, FVector(1.5f * ReadyMetre, 0.0f, 0.0f));
			FLastVoidCreature Beside(Keys->World, FVector(3.5f * ReadyMetre, 1.2f * ReadyMetre, 0.0f));
			FLastVoidCreature Far(Keys->World, FVector(7.0f * ReadyMetre, -1.5f * ReadyMetre, 0.0f));
			Keys->Controller->PointCursorForTest(Near.Actor, Near.Actor->GetActorLocation());

			// WHAT THE SKILL BEFORE THIS ONE LEFT, its last swing, would keep this one waiting.
			const FGameplayAbilitySpecHandle Handle = Skill->GetCurrentAbilitySpecHandle();
			for (int32 Frame = 0; Frame < 600 && Keys->System->ASkillInUseBlocks(Handle); ++Frame)
			{
				Keys->Frames(1);
			}

			const ECataclysmAbilitySlot Slot = UCataclysmWeaponSkills::DesignedSlotOf(Row);
			const float Swing = Skill->SecondsOfTheWholeSwing();
			const TArray<int32> BeganIn = ReadyHold(*Keys, Slot, Skill, 4, 3.0f * Swing + 1.0f, [](int32) {});
			++Asked;
			if (BeganIn.Num() < 4)
			{
				Test.AddError(FString::Printf(TEXT("%s: held for three swings of %.3f s and a second more, it began %d times and not 4: %s %s"),
											  *What, Swing, BeganIn.Num(), *Skill->PressUnansweredLine(),
											  *Skill->PressRefusalLine(Keys->System)));
				continue;
			}
			const FString Wrong = ReadyLateOrEarly(BeganIn, Swing);
			if (!Wrong.IsEmpty())
			{
				Test.AddError(What + TEXT(": ") + Wrong);
			}
		}
		Test.TestTrue(*FString::Printf(TEXT("set-up: the table holds more than thirty such skills (%d asked)"), Asked), Asked > 30);
		Test.AddInfo(FString::Printf(TEXT("At %.0f times attack speed %d skills were held. Not asked, because they wait by the rule: %s"),
									 AttackSpeed, Asked, *FString::Join(WaitByTheRule, TEXT("; "))));
	}
}

/**
 * THE OWNER'S OWN CASE. Carom among three enemies so far apart that the axe is out for longer than a swing: 10 metres to
 * the first, 9 to the second, 8 to the third and 9 back, 36 metres at 20 a second. At one, two and three times attack
 * speed the held key throws as each swing ends, each throw pays, and at three times more than one axe is in the air.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmReadyCaromTest, "Cataclysm.ReadyAfterTheSwing.CaromHeldIsThrownAgainAsEachSwingEndsWhateverStillFlies",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmReadyCaromTest::RunTest(const FString&)
{
	using namespace CataclysmReadyAfterTheSwingTest;
	float SwingAtOne = 0.0f;
	for (const float AttackSpeed : {1.0f, 2.0f, 3.0f})
	{
		FKeyedPlayer Keys;
		if (!TestTrue(*FString::Printf(TEXT("set-up: a key pressed here reaches a skill (%s)"), *Keys.Describe()), Keys.IsUsable()))
		{
			return false;
		}
		ReadyBegin(Keys, AttackSpeed);
		UCataclysmProjectileSkill* const Carom = Cast<UCataclysmProjectileSkill>(ReadyLearn(Keys, TEXT("Demonic_Axe_Heavy")));
		FLastVoidCreature First(Keys.World, FVector(10.0f * ReadyMetre, 0.0f, 0.0f));
		FLastVoidCreature Second(Keys.World, FVector(10.0f * ReadyMetre, 9.0f * ReadyMetre, 0.0f));
		FLastVoidCreature Third(Keys.World, FVector(2.0f * ReadyMetre, 9.0f * ReadyMetre, 0.0f));
		Keys.Controller->PointCursorForTest(First.Actor, First.Actor->GetActorLocation());
		if (!TestNotNull(TEXT("set-up: Carom"), Carom))
		{
			return false;
		}
		const float Swing = Carom->SecondsOfTheWholeSwing();
		const FString At = FString::Printf(TEXT("at %.0f times attack speed, a swing of %.3f s: "), AttackSpeed, Swing);
		if (AttackSpeed == 1.0f)
		{
			SwingAtOne = Swing;
		}
		TestEqual(At + TEXT("CONTROL: attack speed shortens the swing by as much"), Swing, SwingAtOne / AttackSpeed, 0.005f);

		int32 MostInTheAir = 0;
		int32 Seen = 0;
		float Mana = ReadyMana(Keys);
		TArray<float> Paid;
		const TArray<int32> BeganIn = ReadyHold(Keys, ECataclysmAbilitySlot::Heavy, Carom, 5, 5.0f * Swing + 2.0f, [&](int32)
		{
			MostInTheAir = FMath::Max(MostInTheAir, ReadyShotsOf(Keys, Carom).Num());
			const float Now = ReadyMana(Keys);
			if (Keys.StartsOf(Carom) > Seen)
			{
				Seen = Keys.StartsOf(Carom);
				Paid.Add(Mana - Now);
			}
			Mana = Now;
		});
		if (!TestEqual(At + TEXT("**THE HELD KEY THROWS FIVE TIMES IN FOUR SWINGS**"), BeganIn.Num(), 5))
		{
			continue;
		}
		const FString Wrong = ReadyLateOrEarly(BeganIn, Swing);
		TestTrue(At + TEXT("**EACH THROW BEGINS AS THE SWING BEFORE IT IS OVER, WHATEVER IS STILL IN THE AIR** ") + Wrong, Wrong.IsEmpty());
		bool bEachPaid = Paid.Num() == 5 && Paid[0] > 0.0f;
		for (const float One : Paid)
		{
			bEachPaid = bEachPaid && One > 0.5f * Paid[0];
		}
		TestTrue(At + TEXT("**AND EACH THROW PAYS ITS COST**"), bEachPaid);
		if (AttackSpeed == 3.0f)
		{
			TestTrue(*FString::Printf(TEXT("%s**MORE THAN ONE AXE IS IN THE AIR AT ONCE** (%d at most)"), *At, MostInTheAir), MostInTheAir >= 2);
		}

		// THE KEY IS UP, A FRAME AFTER THE LAST THROW BEGAN. Once its axe has left the hand its use is over, and its swing
		// is not.
		for (int32 Frame = 0; Frame < FMath::CeilToInt(0.5f * Swing / KeyedFrameSeconds) && Carom->IsActive(); ++Frame)
		{
			Keys.Frames(1);
		}
		TestFalse(At + TEXT("the last throw's use is over while its axe flies"), Carom->IsActive());
		TestTrue(At + TEXT("set-up: and its axe flies"), ReadyShotsOf(Keys, Carom).Num() > 0);
		TestFalse(At + TEXT("**AN AXE THAT CAME BACK NOW WOULD NOT BE CAUGHT: THE NEXT THROW IS BEING MADE**"),
				  Carom->NoThrowOfItsOwnIsBeingMade());
		Keys.Seconds(Swing + 2.0f * KeyedFrameSeconds);
		TestTrue(At + TEXT("**ONCE THAT SWING IS OVER, ONE THAT COMES BACK MAY BE CAUGHT**"), Carom->NoThrowOfItsOwnIsBeingMade());

		// AND EVERY AXE COMES TO ITS END, having touched all three.
		Keys.Seconds(5.0f);
		TestEqual(At + TEXT("every axe has come back"), ReadyShotsOf(Keys, Carom).Num(), 0);
		TestTrue(At + TEXT("and each of the three was touched"), First.Lost() > 0.0f && Second.Lost() > 0.0f && Third.Lost() > 0.0f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmReadyEveryAtOneTest, "Cataclysm.ReadyAfterTheSwing.EveryNoCooldownSkillHeldBeginsAgainAsItsSwingEndsAtAttackSpeedOne",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmReadyEveryAtTwoTest, "Cataclysm.ReadyAfterTheSwing.EveryNoCooldownSkillHeldBeginsAgainAsItsSwingEndsAtAttackSpeedTwo",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmReadyEveryAtThreeTest, "Cataclysm.ReadyAfterTheSwing.EveryNoCooldownSkillHeldBeginsAgainAsItsSwingEndsAtAttackSpeedThree",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmReadyEveryAtOneTest::RunTest(const FString&)
{
	CataclysmReadyAfterTheSwingTest::ReadyEveryNoCooldownSkill(*this, 1.0f);
	return true;
}

bool FCataclysmReadyEveryAtTwoTest::RunTest(const FString&)
{
	CataclysmReadyAfterTheSwingTest::ReadyEveryNoCooldownSkill(*this, 2.0f);
	return true;
}

bool FCataclysmReadyEveryAtThreeTest::RunTest(const FString&)
{
	CataclysmReadyAfterTheSwingTest::ReadyEveryNoCooldownSkill(*this, 3.0f);
	return true;
}

/**
 * A HELD KEY LOSES NO TIME TO WHOLE FRAMES. A swing that is not a whole number of frames long ends between two frames, the
 * next use begins in the frame after, and counted from that frame every use would be a part of a frame late. Nine uses of
 * a strike with no cooldown: the ninth begins when eight swings are over, give or take a frame.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmReadyNoFrameLostTest, "Cataclysm.ReadyAfterTheSwing.AHeldKeyLosesNoTimeToWholeFrames",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmReadyNoFrameLostTest::RunTest(const FString&)
{
	using namespace CataclysmReadyAfterTheSwingTest;
	FKeyedPlayer Keys;
	if (!TestTrue(*FString::Printf(TEXT("set-up: a key pressed here reaches a skill (%s)"), *Keys.Describe()), Keys.IsUsable()))
	{
		return false;
	}
	UCataclysmStrikeSkill* const Heavy = Keys.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Heavy, TEXT("Range=3; Radius=1"));
	FLastVoidCreature Enemy(Keys.World, FVector(1.5f * ReadyMetre, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("set-up: a strike with no cooldown"), Heavy))
	{
		return false;
	}

	// AN ATTACK SPEED AT WHICH A SWING ENDS WELL BETWEEN TWO FRAMES.
	float Swing = 0.0f;
	float PartOfAFrame = 0.0f;
	for (const float AttackSpeed : {1.9f, 1.7f, 2.3f, 1.3f})
	{
		ReadyBegin(Keys, AttackSpeed);
		Swing = Heavy->SecondsOfTheWholeSwing();
		PartOfAFrame = FMath::Frac(Swing / KeyedFrameSeconds);
		if (PartOfAFrame > 0.25f && PartOfAFrame < 0.75f)
		{
			break;
		}
	}
	if (!TestTrue(*FString::Printf(TEXT("set-up: a swing of %.4f s ends %.2f of a frame after a frame"), Swing, PartOfAFrame),
				  PartOfAFrame > 0.25f && PartOfAFrame < 0.75f))
	{
		return false;
	}

	const TArray<int32> BeganIn = ReadyHold(Keys, ECataclysmAbilitySlot::Heavy, Heavy, 9, 9.0f * Swing + 2.0f, [](int32) {});
	if (!TestEqual(TEXT("set-up: held, it begins nine times"), BeganIn.Num(), 9))
	{
		return false;
	}
	const int32 Due = FMath::CeilToInt(8.0f * Swing / KeyedFrameSeconds - 0.01f);
	const int32 FrameByFrame = 8 * FMath::CeilToInt(Swing / KeyedFrameSeconds - 0.01f);
	const int32 Took = BeganIn[8] - BeganIn[0];
	TestTrue(*FString::Printf(TEXT("CONTROL: counted from each late frame the ninth would begin after %d frames, and eight swings are %d"),
							  FrameByFrame, Due), FrameByFrame > Due + 1);
	TestTrue(*FString::Printf(TEXT("**THE NINTH BEGINS WHEN EIGHT SWINGS ARE OVER: after %d frames, and they are %d**"), Took, Due),
			 Took <= Due + 1);
	TestTrue(TEXT("and never before"), Took >= Due - 1);
	const FString Wrong = ReadyLateOrEarly(BeganIn, Swing);
	TestTrue(TEXT("and so does each one before it ") + Wrong, Wrong.IsEmpty());
	return true;
}

/**
 * WHAT STILL WAITS. A throw whose own text gives the second press a meaning, or says the weapon is out of the hand, waits
 * for what it threw as before (`UCataclysmProjectileSkill::WaitsForWhatItThrew`). CONTROL: with no such row its use is over
 * while its shot flies, and the shot was told so.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmReadyStillWaitsTest, "Cataclysm.ReadyAfterTheSwing.AThrowWhoseOwnTextWaitsStillWaitsForWhatItThrew",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmReadyStillWaitsTest::RunTest(const FString&)
{
	using namespace CataclysmReadyAfterTheSwingTest;
	struct FRow
	{
		const TCHAR* Stat;
		float Value;
		const TCHAR* Cell;
		bool bThrown;
		const TCHAR* What;
	};
	const TCHAR* const Plain = TEXT("Range=30; Speed=1000; Radius=0.5");
	const FRow Each[] = {
		{nullptr, 0.0f, Plain, true, TEXT("CONTROL, no row")},
		{UCataclysmProjectileSkill::ProjectileRecastGoesToItStat, 1.0f, Plain, true, TEXT("a second press goes to the shot (Wraith Knife's row)")},
		{UCataclysmProjectileSkill::ProjectileStaysSecondsStat, 3.0f, Plain, true, TEXT("the lance stays and is called back (Soul Lance's row)")},
		{UCataclysmProjectileSkill::ProjectileCarriesYouStat, 1.0f, Plain, false, TEXT("the throw carries its thrower (Emberhurl's row)")},
		{nullptr, 0.0f, TEXT("Range=30; Speed=1000; Radius=0.5; DisarmsUntilRecalled=1"), false, TEXT("the weapon is out of the hand (Sundering Throw)")},
	};
	for (const FRow& Row : Each)
	{
		const bool bWaits = Row.Stat != nullptr || Row.Cell != Plain;
		FKeyedPlayer Keys;
		if (!TestTrue(*FString::Printf(TEXT("set-up: a key pressed here reaches a skill (%s)"), *Keys.Describe()), Keys.IsUsable()))
		{
			return false;
		}
		ReadyBegin(Keys, 2.0f);
		UCataclysmProjectileSkill* const Throw = Keys.Grant<UCataclysmProjectileSkill>(ECataclysmAbilitySlot::Special, Row.Cell);
		if (!TestNotNull(TEXT("set-up: the skill"), Throw))
		{
			return false;
		}
		if (Row.Stat)
		{
			Keys.Wears(Row.Stat, Row.Value);
		}
		const FString What = FString(Row.What) + TEXT(": ");
		TestEqual(What + TEXT("whether its own text makes it wait"), Throw->WaitsForWhatItThrew(), bWaits);
		TestEqual(What + TEXT("and so whether its use ends as its shot leaves"), Throw->UseEndsAsItsShotsLeave(), !bWaits);
		if (!Row.bThrown)
		{
			continue;
		}
		ACataclysmProjectile* const Shot = ReadyThrow(Keys, ECataclysmAbilitySlot::Special, Throw);
		if (!TestNotNull(What + TEXT("set-up: it is thrown and its shot flies"), Shot))
		{
			continue;
		}
		TestEqual(What + TEXT("**WHETHER ITS USE STILL RUNS WHILE ITS SHOT FLIES**"), Throw->IsActive(), bWaits);
		TestEqual(What + TEXT("whether it names that shot as one it waits for"), Throw->InFlight != nullptr, bWaits);
		TestEqual(What + TEXT("and whether the shot was told its use is over"), Shot->bItsUseIsOver, !bWaits);
	}
	return true;
}

/**
 * EACH USE IS ITS OWN. Two Caroms in the air, the first thrown with a charge that doubles the next attack and the second
 * without. What each axe deals at each touch is what an axe of its kind deals thrown alone, though the skill is on the
 * later use when the first one's later touches land; and while the later use is one that would set nothing alight (the
 * Nth attack of a worn row deals nothing, burn included), what the first axe touches still burns.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmReadyTwoAxesTest, "Cataclysm.ReadyAfterTheSwing.TwoAxesInTheAirAreEachOfTheirOwnUse",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmReadyTwoAxesTest::RunTest(const FString&)
{
	using namespace CataclysmReadyAfterTheSwingTest;
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);
	const FName Charge(TEXT("ReadyAfterTheSwing"));
	const FVector FirstStands(5.0f * ReadyMetre, 0.0f, 0.0f);
	const FVector SecondStands(5.0f * ReadyMetre, 7.0f * ReadyMetre, 0.0f);

	// WHAT ONE AXE DEALS THROWN ALONE, touch by touch: with the charge, and without.
	const auto Alone = [&](bool bCharged, TArray<float>& Touches)
	{
		FKeyedPlayer Keys;
		if (!Keys.IsUsable())
		{
			return false;
		}
		ReadyBegin(Keys, 2.0f);
		UCataclysmSkillTemplate* const Carom = ReadyLearn(Keys, TEXT("Demonic_Axe_Heavy"));
		FLastVoidCreature First(Keys.World, FirstStands);
		FLastVoidCreature Second(Keys.World, SecondStands);
		Keys.Controller->PointCursorForTest(First.Actor, First.Actor->GetActorLocation());
		if (bCharged)
		{
			Keys.System->GrantNextUseCharge(Charge, /*bAttack=*/true, 100.0f, /*Cap=*/1);
		}
		ACataclysmProjectile* const Axe = Carom ? ReadyThrow(Keys, ECataclysmAbilitySlot::Heavy, Carom) : nullptr;
		if (!Axe)
		{
			return false;
		}
		ReadyFly(Axe, {&First, &Second}, Touches, 99);
		return true;
	};
	TArray<float> Charged;
	TArray<float> Uncharged;
	if (!TestTrue(TEXT("set-up: an axe thrown alone with the charge, and one without"), Alone(true, Charged) && Alone(false, Uncharged))
		|| !TestTrue(*FString::Printf(TEXT("set-up: each touches at least twice (%d and %d times)"), Charged.Num(), Uncharged.Num()),
					 Charged.Num() >= 2 && Uncharged.Num() >= 2)
		|| !TestTrue(*FString::Printf(TEXT("CONTROL: the charged axe's first touch (%.2f) is far more than the other's (%.2f)"),
									  Charged[0], Uncharged[0]), Charged[0] > Uncharged[0] * 1.5f))
	{
		return false;
	}

	FKeyedPlayer Keys;
	if (!TestTrue(*FString::Printf(TEXT("set-up: a key pressed here reaches a skill (%s)"), *Keys.Describe()), Keys.IsUsable()))
	{
		return false;
	}
	ReadyBegin(Keys, 2.0f);
	UCataclysmSkillTemplate* const Carom = ReadyLearn(Keys, TEXT("Demonic_Axe_Heavy"));
	FLastVoidCreature First(Keys.World, FirstStands);
	FLastVoidCreature Second(Keys.World, SecondStands);
	const TArray<const FLastVoidCreature*> Both = {&First, &Second};
	Keys.Controller->PointCursorForTest(First.Actor, First.Actor->GetActorLocation());
	Keys.System->GrantNextUseCharge(Charge, /*bAttack=*/true, 100.0f, /*Cap=*/1);
	ACataclysmProjectile* const One = Carom ? ReadyThrow(Keys, ECataclysmAbilitySlot::Heavy, Carom) : nullptr;
	if (!TestNotNull(TEXT("set-up: the first axe is thrown"), One)
		|| !TestEqual(TEXT("set-up: with the charge"), One->SpentIncreasePercent, 100.0f, 0.01f))
	{
		return false;
	}
	TArray<float> OfTheFirst;
	ReadyFly(One, Both, OfTheFirst, 1);
	if (!TestTrue(TEXT("set-up: it has touched the first enemy and is still out"), OfTheFirst.Num() == 1 && !One->bFinished))
	{
		return false;
	}

	// THE SECOND THROW, WHILE THE FIRST AXE HANGS IN THE AIR.
	ACataclysmProjectile* const Two = ReadyThrow(Keys, ECataclysmAbilitySlot::Heavy, Carom);
	if (!TestNotNull(TEXT("**IT IS THROWN AGAIN WHILE THE FIRST AXE IS STILL OUT**"), Two))
	{
		return false;
	}
	TestEqual(TEXT("two axes are in the air"), ReadyShotsOf(Keys, Carom).Num(), 2);
	TestEqual(TEXT("the second spent no charge"), Two->SpentIncreasePercent, 0.0f, 0.01f);
	TestNotEqual(TEXT("and is of another use"), Two->UseNumberItCarries(), One->UseNumberItCarries());
	TestEqual(TEXT("which is the one the skill is on"), Carom->UseNumber, Two->UseNumberItCarries());

	// AS IF THE USE THE SKILL IS ON DEALT NOTHING. The first axe is not of that use.
	TestFalse(TEXT("set-up: the second enemy does not burn yet"), Second.System->HasMatchingGameplayTag(UCataclysmSkillEffects::BurnTag()));
	Carom->bThisUseDealsNoDamage = true;
	ReadyFly(One, Both, OfTheFirst, 1);
	Carom->bThisUseDealsNoDamage = false;
	TestTrue(TEXT("**WHAT THE FIRST AXE TOUCHES NEXT BURNS, THOUGH THE LATER USE WOULD SET NOTHING ALIGHT**"),
			 Second.System->HasMatchingGameplayTag(UCataclysmSkillEffects::BurnTag()));
	TestEqual(TEXT("and the skill is still on the later use"), Carom->UseNumber, Two->UseNumberItCarries());

	ReadyFly(One, Both, OfTheFirst, 99);
	TArray<float> OfTheSecond;
	ReadyFly(Two, Both, OfTheSecond, 99);
	if (TestEqual(TEXT("**THE FIRST AXE TOUCHES AS OFTEN AS ONE THROWN ALONE WITH THE CHARGE**"), OfTheFirst.Num(), Charged.Num()))
	{
		for (int32 Touch = 0; Touch < Charged.Num(); ++Touch)
		{
			TestEqual(*FString::Printf(TEXT("**AND DEALS THE SAME AT TOUCH %d**"), Touch + 1), OfTheFirst[Touch], Charged[Touch], 0.5f);
		}
	}
	if (TestEqual(TEXT("**THE SECOND AS OFTEN AS ONE THROWN ALONE WITHOUT IT**"), OfTheSecond.Num(), Uncharged.Num()))
	{
		for (int32 Touch = 0; Touch < Uncharged.Num(); ++Touch)
		{
			TestEqual(*FString::Printf(TEXT("**AND DEALS THE SAME AT TOUCH %d**"), Touch + 1), OfTheSecond[Touch], Uncharged[Touch], 0.5f);
		}
	}
	return true;
}

/**
 * THE SKILL ANSWERS A SHOT OF AN EARLIER USE WITH THAT USE'S FIGURES, and has its own again afterwards
 * (`FCataclysmAsAnEarlierUse`). For the use it is still on, nothing is exchanged.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmReadyFiguresTest, "Cataclysm.ReadyAfterTheSwing.ASkillIsHeldToAnEarlierUsesFiguresOnlyWhileThatUsesShotAsks",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmReadyFiguresTest::RunTest(const FString&)
{
	using namespace CataclysmReadyAfterTheSwingTest;
	FKeyedPlayer Keys;
	if (!TestTrue(*FString::Printf(TEXT("set-up: a key pressed here reaches a skill (%s)"), *Keys.Describe()), Keys.IsUsable()))
	{
		return false;
	}
	UCataclysmProjectileSkill* const Throw = Keys.Grant<UCataclysmProjectileSkill>(ECataclysmAbilitySlot::Heavy, TEXT("Range=30; Speed=1000; Radius=0.5"));
	if (!TestNotNull(TEXT("set-up: the skill"), Throw))
	{
		return false;
	}
	// THE USE THE SKILL IS ON: the seventh, which paid 3% of health, spent 10 Fervour and deals nothing.
	Throw->UseNumber = 7;
	Throw->LastHealthCostPercentOfMaximum = 3.0f;
	Throw->FervourSpentByThisUse = 10.0f;
	Throw->bThisUseDealsNoDamage = true;
	Throw->LastNextUseIncreasePercent = 0.0f;

	// AN EARLIER ONE: the fifth, which paid 8%, spent 30 and a charge of 60%, and deals its damage.
	FCataclysmUseFigures Fifth = Throw->FiguresOfThisUse();
	Fifth.UseNumber = 5;
	Fifth.HealthCostPercent = 8.0f;
	Fifth.FervourSpent = 30.0f;
	Fifth.bDealsNoDamage = false;
	Fifth.IncreasePercent = 60.0f;
	{
		const FCataclysmAsAnEarlierUse AsTheFifth(Throw, Fifth);
		TestEqual(TEXT("**WHILE THE EARLIER SHOT ASKS, THE USE IS ITS OWN**"), Throw->UseNumber, 5);
		TestEqual(TEXT("**THE HEALTH IT PAID**"), Throw->LastHealthCostPercentOfMaximum, 8.0f);
		TestEqual(TEXT("**THE FERVOUR IT SPENT**"), Throw->FervourSpentByThisUse, 30.0f);
		TestEqual(TEXT("**THE CHARGE IT SPENT**"), Throw->LastNextUseIncreasePercent, 60.0f);
		TestFalse(TEXT("**AND THAT IT DEALS ITS DAMAGE**"), Throw->bThisUseDealsNoDamage);
	}
	TestEqual(TEXT("**AFTERWARDS THE SKILL IS ON ITS OWN USE AGAIN**"), Throw->UseNumber, 7);
	TestEqual(TEXT("with what that paid"), Throw->LastHealthCostPercentOfMaximum, 3.0f);
	TestEqual(TEXT("and spent"), Throw->FervourSpentByThisUse, 10.0f);
	TestEqual(TEXT("and no charge"), Throw->LastNextUseIncreasePercent, 0.0f);
	TestTrue(TEXT("and it deals nothing, as it did"), Throw->bThisUseDealsNoDamage);

	// CONTROL: figures that carry the number of the use the skill is on change nothing. That use still holds its own.
	FCataclysmUseFigures TheSame = Fifth;
	TheSame.UseNumber = 7;
	{
		const FCataclysmAsAnEarlierUse AsItself(Throw, TheSame);
		TestEqual(TEXT("CONTROL: for the use it is on, nothing is exchanged"), Throw->LastHealthCostPercentOfMaximum, 3.0f);
	}
	return true;
}

/**
 * A USE THAT BEGINS WHILE AN EARLIER USE'S SHOT ASKS KEEPS ITS OWN FIGURES (`FCataclysmAsAnEarlierUse`): its number, the
 * charge it spent and where it starts. Nothing of the use that ran before is written over it afterwards.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmReadyBegunMeanwhileTest, "Cataclysm.ReadyAfterTheSwing.AUseBegunWhileAnEarlierUsesShotAsksKeepsItsOwnFigures",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmReadyBegunMeanwhileTest::RunTest(const FString&)
{
	using namespace CataclysmReadyAfterTheSwingTest;
	const FName Charge(TEXT("ReadyAfterTheSwingMeanwhile"));
	FKeyedPlayer Keys;
	if (!TestTrue(*FString::Printf(TEXT("set-up: a key pressed here reaches a skill (%s)"), *Keys.Describe()), Keys.IsUsable()))
	{
		return false;
	}
	ReadyBegin(Keys, 2.0f);
	UCataclysmSkillTemplate* const Carom = ReadyLearn(Keys, TEXT("Demonic_Axe_Heavy"));
	FLastVoidCreature Enemy(Keys.World, FVector(5.0f * ReadyMetre, 0.0f, 0.0f));
	Keys.Controller->PointCursorForTest(Enemy.Actor, Enemy.Actor->GetActorLocation());
	if (!TestTrue(TEXT("set-up: Carom is thrown once"), Carom && ReadyThrow(Keys, ECataclysmAbilitySlot::Heavy, Carom)))
	{
		return false;
	}
	// THE USE THE SKILL IS ON, and an earlier one, each with a charge and a start that a new use has not.
	const FVector RanFrom(700.0f, 0.0f, 0.0f);
	Carom->LastNextUseIncreasePercent = 25.0f;
	Carom->StartsFrom.At = RanFrom;
	const int32 Ran = Carom->UseNumber;
	FCataclysmUseFigures Earlier = Carom->FiguresOfThisUse();
	Earlier.UseNumber = Ran + 1000;
	Earlier.IncreasePercent = 60.0f;
	Earlier.Start.At = FVector(900.0f, 0.0f, 0.0f);

	int32 Begun = 0;
	{
		const FCataclysmAsAnEarlierUse AsTheEarlier(Carom, Earlier);
		if (!TestEqual(TEXT("set-up: the skill holds the earlier use"), Carom->UseNumber, Earlier.UseNumber))
		{
			return false;
		}
		Keys.System->GrantNextUseCharge(Charge, /*bAttack=*/true, 100.0f, /*Cap=*/1);
		if (!TestTrue(TEXT("set-up: it is used again meanwhile"), ReadyPress(Keys, ECataclysmAbilitySlot::Heavy, Carom)))
		{
			return false;
		}
		Begun = Carom->UseNumber;
		TestTrue(TEXT("set-up: that is a use of its own"), Begun != Ran && Begun != Earlier.UseNumber);
		TestEqual(TEXT("set-up: which spent the charge"), Carom->LastNextUseIncreasePercent, 100.0f, 0.01f);
		TestFalse(TEXT("set-up: and starts from its user"), Carom->StartsFrom.IsSet());
	}
	TestEqual(TEXT("**AFTERWARDS THE USE BEGUN MEANWHILE HAS ITS OWN NUMBER**"), Carom->UseNumber, Begun);
	TestEqual(TEXT("**THE CHARGE IT SPENT**"), Carom->LastNextUseIncreasePercent, 100.0f, 0.01f);
	TestFalse(TEXT("**AND ITS OWN START**"), Carom->StartsFrom.IsSet());

	// CONTROL: with no use begun meanwhile, the use that ran is given back.
	Carom->StartsFrom.At = RanFrom;
	{
		const FCataclysmAsAnEarlierUse AsTheEarlier(Carom, Earlier);
		TestEqual(TEXT("CONTROL: the skill holds the earlier use's charge"), Carom->LastNextUseIncreasePercent, 60.0f, 0.01f);
	}
	TestEqual(TEXT("CONTROL: with none begun, the number is given back"), Carom->UseNumber, Begun);
	TestEqual(TEXT("CONTROL: and the charge"), Carom->LastNextUseIncreasePercent, 100.0f, 0.01f);
	TestTrue(TEXT("CONTROL: and the start"), Carom->StartsFrom.At.IsSet() && Carom->StartsFrom.At->Equals(RanFrom));
	return true;
}

/**
 * WHAT A LATE SHOT LEAVES IS LEFT WHILE THE NEXT USE WINDS UP, and its landing changes nothing about that use. Blood Pyre
 * with half a second before each throw leaves the hand: the first pyre is held in the air until the second throw is
 * winding up, lands then, and its burning ground lies where it landed; the throw that winds up is still being made, and
 * its own pyre leaves the hand afterwards.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmReadyLateGroundTest, "Cataclysm.ReadyAfterTheSwing.WhatALateShotLeavesIsLeftWhileTheNextUseWindsUp",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmReadyLateGroundTest::RunTest(const FString&)
{
	using namespace CataclysmReadyAfterTheSwingTest;
	FKeyedPlayer Keys;
	if (!TestTrue(*FString::Printf(TEXT("set-up: a key pressed here reaches a skill (%s)"), *Keys.Describe()), Keys.IsUsable()))
	{
		return false;
	}
	ReadyBegin(Keys, 2.0f);
	UCataclysmSkillTemplate* const Pyre = ReadyLearn(Keys, TEXT("Demonic_Fist_Special"));
	FLastVoidCreature Enemy(Keys.World, FVector(6.0f * ReadyMetre, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("set-up: Blood Pyre"), Pyre))
	{
		return false;
	}
	ReadyWear(Keys, {{UCataclysmSkillTemplate::BlowDelaySecondsStat, 0.5f}});
	ACataclysmProjectile* const First = ReadyThrow(Keys, ECataclysmAbilitySlot::Special, Pyre);
	if (!TestNotNull(TEXT("set-up: the first pyre is thrown"), First))
	{
		return false;
	}
	TestFalse(TEXT("its use is over as it leaves the hand"), Pyre->IsActive());
	TestEqual(TEXT("set-up: nothing burns on the floor yet"), ReadyZones(Keys), 0);

	// THE NEXT THROW BEGINS AS ITS COOLDOWN ENDS, and winds up for half a second. The first pyre has not moved.
	if (!TestTrue(TEXT("**THE NEXT THROW BEGINS WHILE THE FIRST PYRE IS STILL IN THE AIR**"),
				  ReadyPress(Keys, ECataclysmAbilitySlot::Special, Pyre, 4.0f)))
	{
		return false;
	}
	const int32 UseThatWindsUp = Pyre->UseNumber;
	if (!TestTrue(TEXT("set-up: it winds up, and only the first pyre is out"),
				  Pyre->IsActive() && ReadyShotsOf(Keys, Pyre).Num() == 1 && !First->bFinished))
	{
		return false;
	}
	for (int32 Step = 0; Step < 600 && !First->bFinished; ++Step)
	{
		First->Step(KeyedFrameSeconds);
	}
	TestTrue(TEXT("set-up: the first pyre has landed"), First->bFinished);
	TestEqual(TEXT("**ITS GROUND BURNS WHERE IT LANDED**"), ReadyZones(Keys), 1);
	TestTrue(TEXT("**AND THE THROW THAT WINDS UP IS STILL BEING MADE**"), Pyre->IsActive() && Pyre->UseNumber == UseThatWindsUp);
	TestEqual(TEXT("with nothing of its own in the air yet"), ReadyShotsOf(Keys, Pyre).Num(), 0);

	ACataclysmProjectile* Second = nullptr;
	for (int32 Frame = 0; Frame < 120 && !Second; ++Frame)
	{
		ReadyTick(Keys, 1);
		const TArray<ACataclysmProjectile*> Out = ReadyShotsOf(Keys, Pyre);
		Second = Out.IsEmpty() ? nullptr : Out[0];
	}
	if (TestNotNull(TEXT("**ITS OWN PYRE LEAVES THE HAND WHEN ITS HALF SECOND IS OVER**"), Second))
	{
		for (int32 Step = 0; Step < 600 && !Second->bFinished; ++Step)
		{
			Second->Step(KeyedFrameSeconds);
		}
		// IT LANDS ON THE FIRST PYRE'S GROUND, so the two are one fire, larger and with its time begun again: the owner's
		// "Merge and grow" of 2026-12-06 (`ACataclysmGroundZone::LiveZoneToMergeInto`), for every skill's own ground.
		TestEqual(TEXT("**ITS GROUND AND THE FIRST ONE'S ARE ONE FIRE**"), ReadyZones(Keys), 1);
		for (TActorIterator<ACataclysmGroundZone> Fire(Keys.World); Fire; ++Fire)
		{
			TestEqual(TEXT("**WHICH IS THE SECOND PYRE'S, GROWN OVER THE FIRST'S**"), Fire->MergesTaken, 1);
		}
	}
	return true;
}

/**
 * AN IMPACT GOES ON ERUPTING WHILE ITS SKILL IS THROWN AGAIN. Blood Pyre with the row that makes its impact erupt three
 * times, a second apart (DEM-FST-S-5), and its own cooldown of 1.7 seconds: the second throw begins as the cooldown ends,
 * with two eruptions of the first still to come, and neither waits for them nor stops them.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmReadyEruptionsTest, "Cataclysm.ReadyAfterTheSwing.AnImpactGoesOnEruptingWhileItsSkillIsThrownAgain",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmReadyEruptionsTest::RunTest(const FString&)
{
	using namespace CataclysmReadyAfterTheSwingTest;
	FKeyedPlayer Keys;
	if (!TestTrue(*FString::Printf(TEXT("set-up: a key pressed here reaches a skill (%s)"), *Keys.Describe()), Keys.IsUsable()))
	{
		return false;
	}
	ReadyBegin(Keys, 2.0f);
	UCataclysmProjectileSkill* const Pyre = Cast<UCataclysmProjectileSkill>(ReadyLearn(Keys, TEXT("Demonic_Fist_Special")));
	FLastVoidCreature Enemy(Keys.World, FVector(6.0f * ReadyMetre, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("set-up: Blood Pyre"), Pyre))
	{
		return false;
	}
	Keys.Wears(UCataclysmProjectileSkill::ImpactEruptsAgainPercentStat, 50.0f);
	ACataclysmProjectile* const First = ReadyThrow(Keys, ECataclysmAbilitySlot::Special, Pyre);
	if (!TestNotNull(TEXT("set-up: the first pyre is thrown"), First))
	{
		return false;
	}
	for (int32 Step = 0; Step < 600 && !First->bFinished; ++Step)
	{
		First->Step(KeyedFrameSeconds);
	}
	if (!TestTrue(TEXT("set-up: it has landed, and three eruptions are to come"),
				  First->bFinished && Pyre->EruptionsPending == UCataclysmProjectileSkill::EruptionsAfterImpact))
	{
		return false;
	}
	TestFalse(TEXT("**ITS USE IS OVER, AND WAITS FOR NONE OF THEM**"), Pyre->IsActive());

	// HELD UNTIL THE COOLDOWN OF 1.7 SECONDS IS OVER: one eruption has struck by then, and two are to come.
	ACataclysmProjectile* const Second = ReadyThrow(Keys, ECataclysmAbilitySlot::Special, Pyre, 4.0f);
	if (!TestNotNull(TEXT("**THE NEXT THROW BEGINS AS ITS COOLDOWN ENDS**"), Second))
	{
		return false;
	}
	TestEqual(TEXT("**WITH TWO ERUPTIONS OF THE FIRST STILL TO COME, WHICH IT DID NOT STOP**"), Pyre->EruptionsPending, 2);
	TestFalse(TEXT("and its own use is over as its pyre leaves the hand"), Pyre->IsActive());
	for (int32 Frame = 0; Frame < 180 && Pyre->EruptionsPending > 0; ++Frame)
	{
		ReadyTick(Keys, 1);
	}
	TestEqual(TEXT("**THE FIRST IMPACT ERUPTS THREE TIMES IN ALL**"), Pyre->EruptionsThisUse, UCataclysmProjectileSkill::EruptionsAfterImpact);
	TestEqual(TEXT("and none is left"), Pyre->EruptionsPending, 0);

	// AND THE SECOND PYRE'S IMPACT ERUPTS AS ITS OWN.
	for (int32 Step = 0; Step < 600 && !Second->bFinished; ++Step)
	{
		Second->Step(KeyedFrameSeconds);
	}
	TestEqual(TEXT("the second has landed, and three more are to come"), Pyre->EruptionsPending, UCataclysmProjectileSkill::EruptionsAfterImpact);
	ReadyTick(Keys, FMath::CeilToInt(3.2f / KeyedFrameSeconds));
	TestEqual(TEXT("**AND IT ERUPTS THREE TIMES TOO**"), Pyre->EruptionsThisUse, UCataclysmProjectileSkill::EruptionsAfterImpact);
	TestEqual(TEXT("and none is left"), Pyre->EruptionsPending, 0);
	return true;
}

/**
 * WAR'S THROWN AXE AND ITS RECALL. Spinning Axe thrown twice, the second with the first still out; neither throw's use
 * runs. Sundering Arc with the row that pulls the axe back (WAR-GAX-H-1) takes the one thrown last,
 * the other flies on, and a second Arc takes that one.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmReadyRecallTest, "Cataclysm.ReadyAfterTheSwing.TheThrownAxeLastOutIsTheOneRecalledAndTheOtherFliesOn",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmReadyRecallTest::RunTest(const FString&)
{
	using namespace CataclysmReadyAfterTheSwingTest;
	FKeyedPlayer Keys;
	if (!TestTrue(*FString::Printf(TEXT("set-up: a key pressed here reaches a skill (%s)"), *Keys.Describe()), Keys.IsUsable()))
	{
		return false;
	}
	ReadyBegin(Keys, 2.0f);
	UCataclysmSkillTemplate* const Spinning = ReadyLearn(Keys, TEXT("War_Greataxe_Special"));
	UCataclysmStrikeSkill* const Arc = Cast<UCataclysmStrikeSkill>(ReadyLearn(Keys, TEXT("War_Greataxe_Heavy")));
	if (!TestTrue(TEXT("set-up: Spinning Axe and Sundering Arc"), Spinning && Arc))
	{
		return false;
	}
	// WITHOUT ITS COOLDOWN OF 2.3 SECONDS, in which its axe would be back: two are out only for a player who has cut it.
	Spinning->CooldownOverride = 0.0f;
	Keys.Wears(UCataclysmStrikeSkill::StrikeRecallsTheThrownAxeMetresStat, 12.0f);

	ACataclysmProjectile* const First = ReadyThrow(Keys, ECataclysmAbilitySlot::Special, Spinning);
	if (!TestNotNull(TEXT("set-up: the first axe is thrown"), First))
	{
		return false;
	}
	for (int32 Step = 0; Step < 20; ++Step)
	{
		First->Step(KeyedFrameSeconds);
	}
	TestFalse(TEXT("its throw's use is over while it flies"), Spinning->IsActive());
	TestTrue(TEXT("**AND IT IS STILL THE AXE THE ARC WOULD CALL BACK**"), Arc->ThrownAxeInFlight() == First);

	ACataclysmProjectile* const Second = ReadyThrow(Keys, ECataclysmAbilitySlot::Special, Spinning, 4.0f);
	if (!TestNotNull(TEXT("**THE SECOND AXE IS THROWN AS THE FIRST THROW'S SWING ENDS, THE FIRST STILL OUT**"), Second)
		|| !TestFalse(TEXT("set-up: the first is still out"), First->bFinished))
	{
		return false;
	}
	for (int32 Step = 0; Step < 10; ++Step)
	{
		Second->Step(KeyedFrameSeconds);
	}
	TestTrue(TEXT("with two out, the Arc would call back the one thrown last"), Arc->ThrownAxeInFlight() == Second);

	if (!TestTrue(TEXT("set-up: Sundering Arc is used"), ReadyPress(Keys, ECataclysmAbilitySlot::Heavy, Arc)))
	{
		return false;
	}
	TestTrue(TEXT("**THE AXE THROWN LAST IS BACK IN THE HAND**"), Second->bFinished && Second->HasComeBack());
	TestFalse(TEXT("**AND THE OTHER FLIES ON**"), First->bFinished);
	TestTrue(TEXT("and is the one the next Arc would call back"), Arc->ThrownAxeInFlight() == First);

	if (TestTrue(TEXT("set-up: Sundering Arc is used again"), ReadyPress(Keys, ECataclysmAbilitySlot::Heavy, Arc)))
	{
		TestTrue(TEXT("**WHICH TAKES THAT ONE BACK TOO**"), First->bFinished && First->HasComeBack());
		TestNull(TEXT("and none is out"), Arc->ThrownAxeInFlight());
	}
	return true;
}

/**
 * A WAVE GOES ON WHILE THE NEXT SWING BEGINS. Grim Swath with the row that sends a wave on (DTH-GAX-H-3), here to 30
 * metres, so the wave is out for 1.3 seconds and a swing at three times attack speed is shorter. The second swing begins as
 * the first is over; an enemy 25 metres off is struck once by each wave, the second as long after the first as the second
 * swing began after the first.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmReadyWaveTest, "Cataclysm.ReadyAfterTheSwing.AWaveGoesOnWhileTheNextSwingBegins",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmReadyWaveTest::RunTest(const FString&)
{
	using namespace CataclysmReadyAfterTheSwingTest;
	FKeyedPlayer Keys;
	if (!TestTrue(*FString::Printf(TEXT("set-up: a key pressed here reaches a skill (%s)"), *Keys.Describe()), Keys.IsUsable()))
	{
		return false;
	}
	ReadyBegin(Keys, 3.0f);
	UCataclysmStrikeSkill* const Swath = Cast<UCataclysmStrikeSkill>(ReadyLearn(Keys, TEXT("Death_Greataxe_Heavy")));
	FLastVoidCreature Near(Keys.World, FVector(1.5f * ReadyMetre, 0.0f, 0.0f));
	FLastVoidCreature Far(Keys.World, FVector(25.0f * ReadyMetre, 0.0f, 0.0f));
	Keys.Controller->PointCursorForTest(Near.Actor, Near.Actor->GetActorLocation());
	if (!TestNotNull(TEXT("set-up: Grim Swath"), Swath))
	{
		return false;
	}
	ReadyWear(Keys, {{UCataclysmStrikeSkill::StrikeWaveMetresStat, 30.0f}, {UCataclysmStrikeSkill::StrikeWaveDamagePercentStat, 50.0f}});
	const float Swing = Swath->SecondsOfTheWholeSwing();
	const float UntilItIsThere = (25.0f * ReadyMetre - Swath->ScaledRadiusCm()) / UCataclysmStrikeSkill::WaveSpeedCmPerSecond;
	if (!TestTrue(*FString::Printf(TEXT("set-up: a swing of %.2f s is over before a wave is 25 metres off, %.2f s"), Swing, UntilItIsThere),
				  Swing + 0.2f < UntilItIsThere))
	{
		return false;
	}

	bool bOverWhileItsWaveTravels = false;
	double FirstBeganAt = 0.0;
	double SecondBeganAt = 0.0;
	const TArray<int32> BeganIn = ReadyHold(Keys, ECataclysmAbilitySlot::Heavy, Swath, 2, 2.0f * Swing + 1.0f, [&](int32)
	{
		const int32 Starts = Keys.StartsOf(Swath);
		if (Starts >= 1 && FirstBeganAt == 0.0)
		{
			FirstBeganAt = Keys.World->GetTimeSeconds();
		}
		if (Starts >= 2 && SecondBeganAt == 0.0)
		{
			SecondBeganAt = Keys.World->GetTimeSeconds();
		}
		bOverWhileItsWaveTravels = bOverWhileItsWaveTravels || (Starts == 1 && !Swath->IsActive() && Swath->IsWaveTravelling());
	});
	if (!TestEqual(TEXT("set-up: held, it swings twice"), BeganIn.Num(), 2))
	{
		return false;
	}
	TestTrue(TEXT("**THE FIRST SWING'S USE IS OVER WHILE ITS WAVE TRAVELS**"), bOverWhileItsWaveTravels);
	const FString Wrong = ReadyLateOrEarly(BeganIn, Swing);
	TestTrue(TEXT("**THE SECOND SWING BEGINS AS THE FIRST IS OVER, ITS WAVE STILL ON THE WAY** ") + Wrong, Wrong.IsEmpty());
	TestEqual(TEXT("set-up: neither wave has reached the far enemy yet"), Far.Lost(), 0.0f);

	double FirstStruckAt = 0.0;
	float OfOneWave = 0.0f;
	for (int32 Frame = 0; Frame < 180 && FirstStruckAt == 0.0; ++Frame)
	{
		Keys.Frames(1);
		if (Far.Lost() > 0.0f)
		{
			FirstStruckAt = Keys.World->GetTimeSeconds();
			OfOneWave = Far.Lost();
		}
	}
	if (!TestTrue(TEXT("**THE FIRST WAVE WENT ON AND STRUCK THE FAR ENEMY**"), OfOneWave > 0.0f))
	{
		return false;
	}
	const float FirstTook = static_cast<float>(FirstStruckAt - FirstBeganAt);
	TestTrue(*FString::Printf(TEXT("%.2f s after its swing began: the %.2f s it takes to get there, and the time until the blow fell"),
							  FirstTook, UntilItIsThere),
			 FirstTook > UntilItIsThere - 0.1f && FirstTook < UntilItIsThere + Swing + 0.1f);

	double SecondStruckAt = 0.0;
	for (int32 Frame = 0; Frame < 180 && SecondStruckAt == 0.0; ++Frame)
	{
		Keys.Frames(1);
		if (Far.Lost() > OfOneWave * 1.5f)
		{
			SecondStruckAt = Keys.World->GetTimeSeconds();
		}
	}
	TestTrue(TEXT("**AND SO DID THE SECOND**"), SecondStruckAt > 0.0);
	TestEqual(TEXT("**AS LONG AFTER ITS OWN SWING AS THE FIRST AFTER ITS OWN**"), static_cast<float>(SecondStruckAt - SecondBeganAt), FirstTook,
			  3.0f * KeyedFrameSeconds);
	Keys.Seconds(1.5f);
	TestEqual(TEXT("**EACH WAVE STRUCK IT ONCE**"), Far.Lost(), 2.0f * OfOneWave, OfOneWave * 0.25f);
	TestFalse(TEXT("and both are out"), Swath->IsWaveTravelling());
	return true;
}

/**
 * A WAVE'S TIMER ENDS WITH ITS SKILL. Grim Swath's wave is sent on and the skill is taken away while it travels, as a weapon
 * taken off takes it: the timer, which the user's ability system keeps, is gone a moment later and does not go on for ever.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmReadyWaveOfASkillTakenAwayTest, "Cataclysm.ReadyAfterTheSwing.AWavesTimerIsGoneAfterItsSkillWasTakenAway",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmReadyWaveOfASkillTakenAwayTest::RunTest(const FString&)
{
	using namespace CataclysmReadyAfterTheSwingTest;
	FKeyedPlayer Keys;
	if (!TestTrue(*FString::Printf(TEXT("set-up: a key pressed here reaches a skill (%s)"), *Keys.Describe()), Keys.IsUsable()))
	{
		return false;
	}
	ReadyBegin(Keys, 3.0f);
	UCataclysmStrikeSkill* const Swath = Cast<UCataclysmStrikeSkill>(ReadyLearn(Keys, TEXT("Death_Greataxe_Heavy")));
	FLastVoidCreature Near(Keys.World, FVector(1.5f * ReadyMetre, 0.0f, 0.0f));
	Keys.Controller->PointCursorForTest(Near.Actor, Near.Actor->GetActorLocation());
	if (!TestNotNull(TEXT("set-up: Grim Swath"), Swath))
	{
		return false;
	}
	ReadyWear(Keys, {{UCataclysmStrikeSkill::StrikeWaveMetresStat, 30.0f}, {UCataclysmStrikeSkill::StrikeWaveDamagePercentStat, 50.0f}});
	if (!TestTrue(TEXT("set-up: it is swung"), ReadyPress(Keys, ECataclysmAbilitySlot::Heavy, Swath)))
	{
		return false;
	}
	for (int32 Frame = 0; Frame < 120 && !Swath->IsWaveTravelling(); ++Frame)
	{
		ReadyTick(Keys, 1);
	}
	const FTimerHandle Timer = Swath->TimerOfTheLastWave();
	// THREE LOOKS OF THE WAVE, of the 1.3 seconds it travels: the timer goes on while its skill is there.
	ReadyTick(Keys, 9);
	if (!TestTrue(TEXT("set-up: its wave travels"), Swath->IsWaveTravelling())
		|| !TestTrue(TEXT("CONTROL: with the skill there the wave's timer runs"), Keys.World->GetTimerManager().TimerExists(Timer)))
	{
		return false;
	}
	const TWeakObjectPtr<UCataclysmStrikeSkill> Taken(Swath);
	Keys.System->ClearAllAbilities();
	if (!TestFalse(TEXT("set-up: the skill is taken away"), Taken.IsValid()))
	{
		return false;
	}
	ReadyTick(Keys, 9);
	TestFalse(TEXT("**THE WAVE'S TIMER IS GONE WITH ITS SKILL**"), Keys.World->GetTimerManager().TimerExists(Timer));
	return true;
}

/**
 * A THROW WITH A SHORT COOLDOWN. Thrown Axe, 0.8 seconds, among three enemies so far apart that the axe is out for 1.25
 * seconds: held, it is thrown again as each cooldown ends, the earlier axe still ricocheting, and never before.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmReadyShortCooldownTest, "Cataclysm.ReadyAfterTheSwing.AThrowWithAShortCooldownIsThrownAgainAsItEndsThoughTheFirstStillFlies",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmReadyShortCooldownTest::RunTest(const FString&)
{
	using namespace CataclysmReadyAfterTheSwingTest;
	FKeyedPlayer Keys;
	if (!TestTrue(*FString::Printf(TEXT("set-up: a key pressed here reaches a skill (%s)"), *Keys.Describe()), Keys.IsUsable()))
	{
		return false;
	}
	ReadyBegin(Keys, 2.0f);
	UCataclysmSkillTemplate* const Thrown = ReadyLearn(Keys, TEXT("War_Axe_Special"));
	FLastVoidCreature First(Keys.World, FVector(9.0f * ReadyMetre, 0.0f, 0.0f));
	FLastVoidCreature Second(Keys.World, FVector(9.0f * ReadyMetre, 8.0f * ReadyMetre, 0.0f));
	FLastVoidCreature Third(Keys.World, FVector(1.0f * ReadyMetre, 8.0f * ReadyMetre, 0.0f));
	Keys.Controller->PointCursorForTest(First.Actor, First.Actor->GetActorLocation());
	if (!TestNotNull(TEXT("set-up: Thrown Axe"), Thrown))
	{
		return false;
	}
	const float Cooldown = Thrown->GetBaseCooldown();
	const float Swing = Thrown->SecondsOfTheWholeSwing();
	if (!TestTrue(*FString::Printf(TEXT("set-up: its cooldown of %.2f s is longer than its swing of %.2f s"), Cooldown, Swing),
				  Cooldown > Swing && Cooldown > 0.0f))
	{
		return false;
	}
	int32 MostInTheAir = 0;
	const TArray<int32> BeganIn = ReadyHold(Keys, ECataclysmAbilitySlot::Special, Thrown, 4, 3.0f * Cooldown + 2.0f, [&](int32)
	{
		MostInTheAir = FMath::Max(MostInTheAir, ReadyShotsOf(Keys, Thrown).Num());
	});
	if (!TestEqual(TEXT("set-up: held, it is thrown four times"), BeganIn.Num(), 4))
	{
		return false;
	}
	const int32 Took = BeganIn[3] - BeganIn[0];
	const int32 ThreeCooldowns = FMath::CeilToInt(3.0f * Cooldown / KeyedFrameSeconds - 0.01f);
	TestTrue(*FString::Printf(TEXT("**THE FOURTH IS THROWN WHEN THREE COOLDOWNS ARE OVER: after %d frames, and they are %d**"), Took, ThreeCooldowns),
			 Took <= ThreeCooldowns + 6);
	TestTrue(TEXT("**AND NOT BEFORE: ITS COOLDOWN STILL SPACES IT**"), Took >= ThreeCooldowns - 1);
	TestTrue(*FString::Printf(TEXT("**WITH AN EARLIER AXE STILL OUT** (%d at most)"), MostInTheAir), MostInTheAir >= 2);
	Keys.Seconds(4.0f);
	TestEqual(TEXT("every axe comes to its end"), ReadyShotsOf(Keys, Thrown).Num(), 0);
	TestTrue(TEXT("and each of the three was struck"), First.Lost() > 0.0f && Second.Lost() > 0.0f && Third.Lost() > 0.0f);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
