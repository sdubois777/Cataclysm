// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmSkillFilm.h"

#if !UE_BUILD_SHIPPING

#include "Character/CataclysmLegionaryCharacter.h"

/** The scenes of the Void's Dagger, `-CataclysmSkillFilmType=Void -CataclysmSkillFilmWeapon=Dagger`. RIGHT IN THE PICTURE IS +Y. Each skill, and each of its seven skill
 *  enchantments (`worn_`) followed by the same scene without it (`plain_`). */
namespace CataclysmVoidDaggerFilm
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
	/** One whose own mind walks it and lets it strike, for a skill that steers it or sets it on another. */
	FStand Minded(FStand Made)
	{
		Made.bHasItsMind = true;
		return Made;
	}

	struct FScenes
	{
		TArray<FTake> All;

		/** THE CAMERA GOES WITH THE PLAYER, who is where the enemy is while it is inside of one, and elsewhere after a trade or a run: it looks so far beside it. */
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
		/** Out of a run in a curve round two enemies. */
		void Runs(const TCHAR* Name, ESlot Slot)
		{
			Add(Name, 2.6f, FAt(-420.0, -420.0), 0.0, 0.0f, {Pale(-60.0, 60.0, -90.0f), Dark(110.0, 170.0, -90.0f)},
				{FAct{0.05f, ESlot::None, FAt(4000.0, -420.0), 1.0f}, FAct{1.05f, ESlot::None, FAt(4000.0, 3600.0), 0.8f}, FAct{1.85f, ESlot::None, FAt(380.0, 4000.0), 0.7f},
				 FAct{0.9f, Slot, FAt(0.0, 110.0)}});
		}
	};

	void AddAll(FScenes& To)
	{
		// HOLLOW EDGE: two blows, each of which closes and opens again 1.5 seconds later. On the longest and on the thinnest dagger from near, the user turning once round.
		To.Add(TEXT("hollow_edge"), 5.6f, FAt(0.0, -110.0), 60.0, 620.0f, {Pale(0.0, 20.0, -90.0f), Dark(190.0, 130.0, 180.0f)},
			   {FAct{PressSeconds, ESlot::Support, FAt(0.0, 100.0)}, FAct{1.5f, ESlot::BasicAttack}, FAct{3.4f, ESlot::BasicAttack}});
		const struct
		{
			const TCHAR* Name;
			const TCHAR* Base;
		} Daggers[] = {{TEXT("hollow_edge_longest"), TEXT("Dagger_Athame")}, {TEXT("hollow_edge_thinnest"), TEXT("Dagger_Stiletto")}};
		for (const auto& One : Daggers)
		{
			To.Add(One.Name, 4.0f, FAt(0.0, -110.0), 0.0, 420.0f, {Dark(0.0, 30.0, -90.0f)},
				   {FAct{0.5f, ESlot::Support, FAt(0.0, 100.0)}});
			To.Happens({{0.05f, EHappens::WearsInstead, INDEX_NONE, 0.0f, FAt(0.0, 0.0), 0, One.Base}, {1.6f, EHappens::TurnsOnce, INDEX_NONE, 2.0f},
						{3.9f, EHappens::WearsInstead, INDEX_NONE, 0.0f, FAt(0.0, 0.0), 0, TEXT("Dagger")}});
		}

		// ABSENT CUT: into its breast, then into the back of one that looks away.
		To.Add(TEXT("absent_cut"), 1.9f, FAt(0.0, -110.0), 60.0, 620.0f, {Pale(0.0, 50.0, -90.0f)}, {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 50.0)}});
		To.Add(TEXT("absent_cut_behind"), 1.9f, FAt(0.0, -110.0), 60.0, 620.0f, {Pale(0.0, 50.0, 90.0f)}, {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 50.0)}});
		To.Add(TEXT("absent_cut_giant"), 1.9f, FAt(0.0, -110.0), 100.0, 0.0f, {Giant(Dark(0.0, 50.0, 90.0f))}, {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 50.0)}});

		// UNDER ITS SKIN: in a small one for two seconds with two beside it, in a giant, and let go soon.
		To.Add(TEXT("under_its_skin"), 3.8f, FAt(0.0, -320.0), 0.0, 850.0f, {Pale(0.0, 60.0, -90.0f), Dark(330.0, 200.0, 180.0f), Pale(-260.0, 320.0, -60.0f)},
			   {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 60.0), 0.0f, 2.3f}});
		To.Add(TEXT("under_its_skin_giant"), 3.8f, FAt(0.0, -380.0), 0.0, 0.0f, {Giant(Dark(0.0, 60.0, -90.0f)), Pale(360.0, 200.0, 180.0f)},
			   {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 60.0), 0.0f, 2.3f}});
		To.Add(TEXT("under_its_skin_soon"), 2.4f, FAt(0.0, -320.0), 0.0, 850.0f, {Dark(0.0, 60.0, -90.0f)}, {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 60.0), 0.0f, 0.5f}});

		// SLIP OUT: past three, one of whom looks the other way.
		To.Add(TEXT("slip_out"), 2.2f, FAt(0.0, -420.0), -150.0, 0.0f, {Pale(-60.0, -190.0, -90.0f), Dark(70.0, 20.0, -90.0f), Pale(-60.0, 220.0, 90.0f)},
			   {FAct{PressSeconds, ESlot::Movement, FAt(0.0, 480.0)}});
		// TRADE PLACES: left and right in the picture, so that both doors are seen.
		To.Add(TEXT("trade_places"), 2.2f, FAt(0.0, -200.0), -190.0, 0.0f, {Pale(0.0, 200.0, -90.0f)}, {FAct{PressSeconds, ESlot::Special, FAt(0.0, 200.0)}});
		To.Runs(TEXT("runs_slip_out"), ESlot::Movement);
		To.Runs(TEXT("runs_trade_places"), ESlot::Special);

		// WITH A SKILL ENCHANTMENT WORN, and after each THE SAME WITHOUT, to be laid beside it.
		To.Add(TEXT("worn_wound_moves_on"), 4.0f, FAt(0.0, -110.0), 160.0, 650.0f, {Pale(0.0, 20.0, -90.0f, 1.0f), Dark(190.0, 230.0, -120.0f)},
			   {FAct{PressSeconds, ESlot::Support, FAt(0.0, 100.0)}, FAct{1.3f, ESlot::BasicAttack}}, TEXT("Positive_If_an_enemy_dies_before_Hollow_Edge_s_second_hit"));
		To.AndPlain(TEXT("plain_wound_moves_on"));
		// THREE STABS, one after another along a row: at the second the first one is cut too, at the third both.
		To.Add(TEXT("worn_cuts_the_splintered"), 5.2f, FAt(-220.0, -100.0), 120.0, 750.0f, {Pale(-220.0, 50.0, -90.0f), Dark(0.0, 50.0, -90.0f), Pale(220.0, 50.0, -90.0f)},
			   {FAct{0.2f, ESlot::Heavy, FAt(-220.0, 50.0)}, FAct{1.4f, ESlot::None, FAt(4000.0, -100.0), 0.4f}, FAct{2.0f, ESlot::Heavy, FAt(0.0, 50.0)},
				FAct{3.1f, ESlot::None, FAt(4000.0, -100.0), 0.4f}, FAct{3.6f, ESlot::Heavy, FAt(220.0, 50.0)}},
			   TEXT("Positive_Absent_Cut_also_cuts_up_to_8_splintered_enemies"));
		To.AndPlain(TEXT("plain_cuts_the_splintered"));
		// THE FIRST DIES AS THE USER COMES OUT, the second a moment later, and the third lives.
		To.Add(TEXT("worn_steps_on"), 3.6f, FAt(0.0, -360.0), 0.0, 850.0f, {Pale(0.0, 0.0, -90.0f), Dark(300.0, 140.0, 180.0f), Pale(-120.0, 430.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 0.0), 0.0f, 1.0f}}, TEXT("Positive_If_the_enemy_you_cut_your_way_out_of_dies_you_s"));
		To.Happens({{1.1f, EHappens::Weakened, 0}, {1.4f, EHappens::Weakened, 1}});
		To.AndPlain(TEXT("plain_steps_on"));
		// TO THE RIGHT AND THEN BACK to another, which it strikes. WITH ITS OWN MIND, or nobody walks it.
		To.Add(TEXT("worn_steers"), 5.4f, FAt(0.0, -360.0), 0.0, 850.0f, {Minded(Pale(0.0, 0.0, -90.0f)), Dark(-260.0, 300.0, 0.0f)},
			   {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 0.0), 0.0f, 4.2f}, FAct{0.9f, ESlot::None, FAt(330.0, 260.0)}, FAct{2.4f, ESlot::None, FAt(-260.0, 300.0)}},
			   TEXT("Positive_While_you_are_inside_an_enemy_it_walks_where_yo"));
		To.AndPlain(TEXT("plain_steers"));
		// FOUR THAT DIE, in a line longer than the run alone.
		To.Add(TEXT("worn_run_grows"), 3.0f, FAt(0.0, -700.0), -200.0, 0.0f,
			   {Pale(-50.0, -450.0, -90.0f, 1.0f), Pale(60.0, -180.0, -90.0f, 1.0f), Dark(-50.0, 120.0, -90.0f, 1.0f), Pale(60.0, 460.0, -90.0f, 1.0f)},
			   {FAct{PressSeconds, ESlot::Movement, FAt(0.0, 300.0)}}, TEXT("Positive_Each_enemy_Slip_Out_kills_adds_3_meters_to_the_r"));
		To.AndPlain(TEXT("plain_run_grows"));
		To.Add(TEXT("worn_trades_back"), 4.2f, FAt(0.0, -200.0), 0.0, 0.0f, {Pale(0.0, 200.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Special, FAt(0.0, 200.0)}, FAct{2.4f, ESlot::Special, FAt(0.0, -200.0)}}, TEXT("Positive_Within_4_seconds_you_may_use_Trade_Places_again"));
		To.AndPlain(TEXT("plain_trades_back"));
		// THE OTHERS HAVE THEIR OWN MINDS: with the enchantment they turn on the one that stands where the user stood.
		To.Add(TEXT("worn_others_turn"), 4.8f, FAt(0.0, -230.0), -240.0, 0.0f,
			   {Pale(0.0, 190.0, -90.0f), Minded(Dark(-380.0, -330.0, 0.0f)), Minded(Pale(370.0, -240.0, 180.0f)), Minded(Pale(-330.0, 20.0, -45.0f))},
			   {FAct{PressSeconds, ESlot::Special, FAt(0.0, 190.0)}}, TEXT("Positive_For_3_seconds_after_you_trade_places_every_enem"));
		To.AndPlain(TEXT("plain_others_turn"));

		// AT 100, 150 AND 200 PERCENT AREA OF EFFECT, the reach as a ring round the enemy it comes out of.
		FTake Sized;
		Sized.Seconds = 2.2f;
		Sized.PlayerAt = FAt(0.0, -450.0);
		Sized.RingOf = ESlot::Ultimate;
		Sized.RingAt = FAt(0.0, 60.0);
		Sized.bStartsEmpty = true;
		AddAtThreeSizes(To.All, TEXT("under_its_skin"), Sized, {Pale(0.0, 60.0, -90.0f), Pale(0.0, 610.0, -90.0f)}, {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 60.0), 0.0f, 0.6f}});
	}

	TArray<FTake> Takes(const FString& Weapon)
	{
		FScenes To;
		if (Weapon == TEXT("Dagger"))
		{
			AddAll(To);
		}
		return MoveTemp(To.All);
	}
	const FTakesOf Dagger(TEXT("Void"), &Takes);
}

#endif // !UE_BUILD_SHIPPING
