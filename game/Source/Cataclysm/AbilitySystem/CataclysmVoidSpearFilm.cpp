// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmSkillFilm.h"

#if !UE_BUILD_SHIPPING

#include "Character/CataclysmLegionaryCharacter.h"

/** The scenes of the Void's Spear, `-CataclysmSkillFilmType=Void -CataclysmSkillFilmWeapon=Spear`. RIGHT IN THE PICTURE IS +Y and farther away is +X. Each skill, and each of its
 *  seven skill enchantments (`worn_`) followed by the same scene without it (`plain_`). */
namespace CataclysmVoidSpearFilm
{
	using namespace CataclysmSkillFilm;
	using ESlot = ECataclysmAbilitySlot;
	using EHappens = FHappens::EKind;
	using FAt = FVector2D;

	UClass* Soldier()
	{
		return ACataclysmLegionaryCharacter::StaticClass();
	}
	/** A dark body beside the Imp's pale one. In a folder without the bought bodies a hound, which is longer than it is high. */
	FStand Dark(double X, double Y, float Yaw, float Health = 0.0f)
	{
		return FStand{FAt(X, Y), Yaw, Health, &Soldier};
	}
	FStand Pale(double X, double Y, float Yaw, float Health = 0.0f)
	{
		return FStand{FAt(X, Y), Yaw, Health};
	}
	/** As large as a floor's boss. */
	FStand Giant(FStand Made)
	{
		Made.bFloorBoss = true;
		return Made;
	}

	struct FScenes
	{
		TArray<FTake> All;

		/** THE CAMERA GOES WITH THE PLAYER and looks so far beside it. */
		FTake& Add(const TCHAR* Name, float Seconds, FAt PlayerAt, double CameraAhead, float CameraCm, std::initializer_list<FStand> Enemies, std::initializer_list<FAct> Acts,
				   const TCHAR* Wears = nullptr)
		{
			FTake& Take = All.AddDefaulted_GetRef();
			Take.Name = Name;
			Take.Seconds = Seconds;
			Take.PlayerAt = PlayerAt;
			Take.WarningAt = FAt(0.0, 200.0);
			Take.Enemies = Enemies;
			Take.Acts = Acts;
			Take.Wears = Wears;
			Take.bStartsEmpty = true;
			Take.CameraCm = CameraCm;
			Take.CameraBeside = FAt(0.0, CameraAhead);
			return Take;
		}
		void Happens(std::initializer_list<FHappens> These) { All.Last().Happens.Append(These); }
		/** The scene before, without what it wears. */
		void AndPlain(const TCHAR* Name)
		{
			FTake Same = All.Last();
			Same.Name = Name;
			Same.Wears = nullptr;
			All.Add(MoveTemp(Same));
		}
		/** Out of a run in a curve round four enemies, near ones and far ones. */
		void Runs(const TCHAR* Name, ESlot Slot)
		{
			Add(Name, 3.4f, FAt(-420.0, -420.0), 0.0, 0.0f,
				{Pale(-60.0, 60.0, -90.0f), Dark(110.0, 170.0, -90.0f), Pale(500.0, 330.0, 180.0f), Dark(-330.0, 620.0, -90.0f)},
				{FAct{0.05f, ESlot::None, FAt(4000.0, -420.0), 1.0f}, FAct{1.05f, ESlot::None, FAt(4000.0, 3600.0), 0.8f}, FAct{1.85f, ESlot::None, FAt(380.0, 4000.0), 1.2f},
				 FAct{0.9f, Slot, FAt(500.0, 330.0)}});
		}
	};

	void AddAll(FScenes& To)
	{
		// LONG DARK: two inside its five meters, three outside. One of those walks in and its outline goes.
		To.Add(TEXT("long_dark"), 5.2f, FAt(0.0, 0.0), 0.0, 0.0f,
			   {Pale(130.0, 240.0, -120.0f), Dark(-190.0, -260.0, 40.0f), Pale(470.0, 520.0, -130.0f), Dark(60.0, 780.0, -90.0f), Pale(300.0, -640.0, 60.0f)},
			   {FAct{PressSeconds, ESlot::Support, FAt(0.0, 100.0)}});
		To.Happens({{2.6f, EHappens::WalksTo, 3, 0.9f, FAt(40.0, 330.0)}});
		// WHAT MUST BE SEEN IN THE DARK: a red warning and a burning floor, both out there.
		To.Add(TEXT("long_dark_marks"), 4.4f, FAt(-150.0, 0.0), 0.0, 0.0f, {Pale(330.0, 560.0, -130.0f), Dark(150.0, -660.0, 60.0f), Pale(60.0, 190.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Support, FAt(0.0, 100.0)}});
		To.Happens({{1.1f, EHappens::IsAnnounced, 0, 2.6f}, {0.9f, EHappens::ThePlayersFloorBurns, 1, 3.2f}});
		// AND ON A FLOOR THAT IS NOT LEVEL: what lies higher takes the dark, the upright side of the step does not.
		To.Add(TEXT("long_dark_step"), 2.6f, FAt(-420.0, 0.0), 0.0, 0.0f, {Pale(330.0, 260.0, -130.0f), Dark(300.0, -300.0, 60.0f)}, {FAct{PressSeconds, ESlot::Support, FAt(0.0, 100.0)}});
		To.All.Last().FloorStepCm = 120.0f;
		// WHAT THE DARK COSTS: nobody stands there, and only the switch differs (`Cataclysm.LongDarkLeftOut`).
		To.Add(TEXT("long_dark_quiet"), 3.0f, FAt(0.0, 0.0), 0.0, 0.0f, {}, {FAct{1.0f, ESlot::Support, FAt(0.0, 100.0)}});

		// THIRTY OF THEM, no two at the same distance, from three meters to ten: twelve are outlined, and what all of it costs is measured here.
		FTake& Crowd = To.Add(TEXT("long_dark_crowd"), 3.4f, FAt(0.0, 0.0), 0.0, 0.0f, {}, {FAct{1.0f, ESlot::Support, FAt(0.0, 100.0)}});
		for (int32 Index = 0; Index < 30; ++Index)
		{
			const double Degrees = Index * 137.5, Away = 300.0 + Index * 24.0;
			const FAt At(Away * FMath::Cos(FMath::DegreesToRadians(Degrees)), Away * FMath::Sin(FMath::DegreesToRadians(Degrees)));
			const float Looks = static_cast<float>(FRotator::NormalizeAxis(Degrees + 180.0));
			Crowd.Enemies.Add(Index % 2 == 0 ? Pale(At.X, At.Y, Looks) : Dark(At.X, At.Y, Looks));
		}

		// LANCE OF NOTHING: through four in a row, across the picture; and through one as large as a floor's boss.
		To.Add(TEXT("lance"), 2.0f, FAt(0.0, -650.0), 620.0, 0.0f,
			   {Pale(0.0, -330.0, -90.0f), Dark(30.0, -80.0, -90.0f), Pale(-40.0, 190.0, -60.0f), Dark(20.0, 460.0, -90.0f)}, {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 500.0)}});
		To.Add(TEXT("lance_giant"), 2.0f, FAt(0.0, -450.0), 420.0, 0.0f, {Giant(Dark(0.0, 50.0, -90.0f)), Pale(20.0, 480.0, -90.0f)}, {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 500.0)}});

		// AXIS: five of them, one at its back, which shows through the flesh.
		To.Add(TEXT("axis"), 6.9f, FAt(0.0, -700.0), 700.0, 0.0f,
			   {Pale(-250.0, 330.0, 130.0f), Dark(420.0, -210.0, 160.0f), Pale(150.0, 30.0, 180.0f), Dark(-330.0, -380.0, 45.0f), Pale(330.0, 560.0, -150.0f)},
			   {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 0.0)}});
		To.Add(TEXT("axis_giant"), 4.0f, FAt(0.0, -700.0), 700.0, 0.0f, {Giant(Dark(-120.0, 560.0, -90.0f)), Pale(-330.0, -200.0, 45.0f)}, {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 0.0)}});

		// OVER A STEP: what is beyond two meters from the spear lies 35 cm higher.
		To.Add(TEXT("axis_step"), 3.0f, FAt(0.0, -700.0), 700.0, 0.0f, {Pale(-250.0, 330.0, 130.0f), Dark(480.0, 120.0, 180.0f)}, {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 0.0)}});
		To.All.Last().FloorStepCm = 35.0f;

		// VANISHING POINT: from left to right, three round where it began and one where it ends.
		To.Add(TEXT("vanishing_point"), 1.9f, FAt(0.0, -450.0), 300.0, 0.0f,
			   {Pale(230.0, -280.0, -120.0f), Dark(-220.0, -640.0, 60.0f), Pale(-150.0, -150.0, 180.0f), Dark(250.0, 600.0, -140.0f)},
			   {FAct{PressSeconds, ESlot::Movement, FAt(0.0, 420.0)}});

		// AND WITH THREE ROUND WHERE IT ENDS, without an enchantment: their threads run back to where it began, and no point opens beside them.
		To.Add(TEXT("vanishing_point_near"), 1.9f, FAt(0.0, -450.0), 100.0, 0.0f, {Pale(220.0, 540.0, -140.0f), Dark(-230.0, 480.0, 60.0f), Pale(60.0, 760.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Movement, FAt(0.0, 420.0)}});

		// ANCHOR: the first is held, three are dragged to it; on one as large as a floor's boss, and near, on a small one.
		To.Add(TEXT("anchor"), 3.2f, FAt(0.0, -560.0), 480.0, 0.0f, {Dark(0.0, 120.0, -90.0f), Pale(270.0, 290.0, -120.0f), Pale(-240.0, 200.0, 120.0f), Dark(80.0, 460.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Special, FAt(0.0, 120.0)}});
		To.Add(TEXT("anchor_giant"), 3.0f, FAt(0.0, -560.0), 480.0, 0.0f, {Giant(Dark(0.0, 120.0, -90.0f)), Pale(-310.0, 260.0, 120.0f)}, {FAct{PressSeconds, ESlot::Special, FAt(0.0, 120.0)}});
		To.Add(TEXT("anchor_near"), 3.0f, FAt(0.0, -330.0), 300.0, 620.0f, {Pale(0.0, 30.0, -90.0f)}, {FAct{PressSeconds, ESlot::Special, FAt(0.0, 30.0)}});

		To.Runs(TEXT("runs_long_dark"), ESlot::Support);
		To.Runs(TEXT("runs_lance"), ESlot::Heavy);

		// WITH A SKILL ENCHANTMENT WORN, and after each THE SAME WITHOUT, to be laid beside it.
		To.Add(TEXT("worn_dark_throws"), 3.4f, FAt(0.0, -110.0), 150.0, 0.0f, {Pale(0.0, 40.0, -90.0f), Dark(560.0, 330.0, -130.0f)},
			   {FAct{PressSeconds, ESlot::Support, FAt(0.0, 100.0)}, FAct{1.7f, ESlot::BasicAttack}}, TEXT("Positive_While_Long_Dark_lasts_each_hit_on_an_enemy_with"));
		To.AndPlain(TEXT("plain_dark_throws"));
		To.Add(TEXT("worn_lance_returns"), 2.6f, FAt(0.0, -650.0), 620.0, 0.0f, {Pale(0.0, -330.0, -90.0f), Dark(30.0, 0.0, -90.0f), Pale(-40.0, 330.0, -60.0f)},
			   {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 500.0)}}, TEXT("Positive_Lance_of_Nothing_turns_at_its_end_and_comes_back"));
		To.AndPlain(TEXT("plain_lance_returns"));
		To.Add(TEXT("worn_lance_from_axis"), 3.9f, FAt(-250.0, -600.0), 560.0, 0.0f, {Dark(-250.0, -130.0, -90.0f), Pale(330.0, 240.0, -150.0f), Dark(200.0, 600.0, -120.0f)},
			   {FAct{PressSeconds, ESlot::Ultimate, FAt(330.0, -250.0)}, FAct{2.2f, ESlot::Heavy, FAt(-250.0, 700.0)}}, TEXT("Positive_While_your_Axis_stands_each_Lance_of_Nothing_al"));
		To.AndPlain(TEXT("plain_lance_from_axis"));
		To.Add(TEXT("worn_axis_back"), 4.4f, FAt(0.0, -700.0), 650.0, 0.0f, {Pale(-250.0, 330.0, 130.0f), Dark(300.0, 60.0, 160.0f), Pale(-330.0, -60.0, 45.0f)},
			   {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 200.0)}, FAct{2.4f, ESlot::Ultimate, FAt(0.0, 200.0)}}, TEXT("Positive_Use_Axis_again_while_the_spear_stands_to_pull_it"));
		To.AndPlain(TEXT("plain_axis_back"));
		To.Add(TEXT("worn_to_the_arrival"), 1.9f, FAt(0.0, -450.0), 300.0, 0.0f, {Pale(230.0, -280.0, -120.0f), Dark(-220.0, -640.0, 60.0f), Dark(250.0, 600.0, -140.0f)},
			   {FAct{PressSeconds, ESlot::Movement, FAt(0.0, 420.0)}}, TEXT("Positive_Vanishing_Point_drags_the_enemies_it_strikes_to"));
		To.AndPlain(TEXT("plain_to_the_arrival"));
		// THE HELD ONE BURNS with a point of health left, a good half second after it was struck, and dies of it while it is held.
		To.Add(TEXT("worn_anchor_flies_on"), 4.6f, FAt(0.0, -560.0), 480.0, 0.0f, {Dark(0.0, 0.0, -90.0f), Pale(330.0, 440.0, -120.0f), Dark(-260.0, 600.0, 180.0f)},
			   {FAct{PressSeconds, ESlot::Special, FAt(0.0, 0.0)}}, TEXT("Positive_When_the_enemy_Anchor_holds_dies_the_spear_flie"));
		To.Happens({{1.3f, EHappens::Weakened, 0}, {1.3f, EHappens::Burns, 0}});
		To.AndPlain(TEXT("plain_anchor_flies_on"));
		To.Add(TEXT("worn_anchor_farthest"), 3.2f, FAt(0.0, -650.0), 620.0, 0.0f, {Pale(0.0, -280.0, -90.0f), Dark(20.0, 40.0, -90.0f), Pale(-20.0, 500.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Special, FAt(0.0, 500.0)}}, TEXT("Positive_Anchor_takes_hold_of_the_farthest_enemy_within_1"));
		To.AndPlain(TEXT("plain_anchor_farthest"));

		// AT 100, 150 AND 200 PERCENT AREA OF EFFECT, the reach as a ring round the spear: the floor that turns is as wide.
		FTake Sized;
		Sized.Seconds = 2.4f;
		Sized.PlayerAt = FAt(0.0, -700.0);
		Sized.RingOf = ESlot::Ultimate;
		Sized.RingAt = FAt(0.0, 0.0);
		Sized.bStartsEmpty = true;
		AddAtThreeSizes(To.All, TEXT("axis"), Sized, {Pale(-250.0, 330.0, 130.0f)}, {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 0.0)}});
	}

	TArray<FTake> Takes(const FString& Weapon)
	{
		FScenes To;
		if (Weapon == TEXT("Spear"))
		{
			AddAll(To);
		}
		return MoveTemp(To.All);
	}
	const FTakesOf Spear(TEXT("Void"), &Takes);
}

#endif // !UE_BUILD_SHIPPING
