// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmWarBothFilm.h"

#if !UE_BUILD_SHIPPING

/** War's Spear for the film of the skills, `-CataclysmSkillFilmType=War`. Its machines stay where they were put, so each scene starts on an empty floor. */
namespace CataclysmWarSpearFilm
{
	using namespace CataclysmWarBothFilm;

	/** One that walks from this moment on, so that a trap has somebody to go off under. */
	FStand Walking(FStand One, float Cm, float From)
	{
		One.Walks = Cm;
		One.WalksFrom = From;
		return One;
	}

	TArray<FTake> Spear()
	{
		TArray<FTake> All;
		const TArray<FStand> Round = {Dark(150.0, 190.0, 180.0f), Pale(-190.0, 200.0, 180.0f), Dark(260.0, -160.0, 180.0f), Pale(-250.0, -210.0, 0.0f), Brute(30.0, 520.0, -90.0f)};
		const TArray<FStand> InALine = {Dark(20.0, -60.0, -90.0f), Pale(-20.0, 220.0, -90.0f), Brute(30.0, 560.0, -90.0f)};
		// THE PLATE LIES WHERE THE POINT WENT IN, 62 cm ahead of the user and 46 beside it, and goes off under whoever comes within 1.5 m of it. Standing, that is
		// near (-40, 5); running, the user is at the bottom of its circle by then, and the plate lies near (20, -265). SO EACH TAKE HAS ITS OWN WALKERS, who end
		// well inside that: in the first films of 2026-12-30 nobody stepped on it while the user ran.
		const TArray<FStand> OntoTheTrap = {Walking(Pale(40.0, 420.0, -90.0f), 380.0f, 2.2f), Walking(Dark(-110.0, 460.0, -90.0f), 380.0f, 2.2f), Walking(Brute(170.0, 480.0, -90.0f), 380.0f, 2.2f)};
		const TArray<FStand> OntoTheTrapRunning = {Walking(Pale(20.0, 110.0, -90.0f), 300.0f, 2.2f), Walking(Dark(-120.0, 150.0, -90.0f), 300.0f, 2.2f),
												   Walking(Brute(160.0, 170.0, -90.0f), 300.0f, 2.2f)};
		const FHappens Ready{0.05f, EHappens::EverythingIsReady};
		const auto ReadyAt = [](float At) { return FHappens{At, EHappens::EverythingIsReady}; };

		AddBoth(All, {TEXT("basic"), TEXT("basic_running"), 3.4f, FAt(0.0, -170.0), {Dark(0.0, 40.0, -90.0f), Pale(130.0, 70.0, -90.0f)},
					  {FAct{0.3f, ESlot::BasicAttack}, FAct{1.2f, ESlot::BasicAttack}, FAct{2.2f, ESlot::BasicAttack}}, {}});
		// THE SAME THRUST TO THE LEFT AND TOWARD THE CAMERA, which stands on the side of -X: the streak ends on the body and what leaves it leaves on its
		// far side, and that has to hold whichever way the user is turned (the fourth round, 2026-12-30). The one above goes to the right.
		AddBoth(All, {TEXT("basic_to_the_left"), TEXT("basic_to_the_left_running"), 3.4f, FAt(0.0, 170.0), {Dark(0.0, -40.0, 90.0f), Pale(130.0, -70.0, 90.0f)},
					  {FAct{0.3f, ESlot::BasicAttack}, FAct{1.2f, ESlot::BasicAttack}, FAct{2.2f, ESlot::BasicAttack}}, {}});
		AddBoth(All, {TEXT("basic_to_the_camera"), TEXT("basic_to_the_camera_running"), 3.4f, FAt(170.0, 0.0), {Dark(-40.0, 0.0, 0.0f), Pale(-70.0, 130.0, 0.0f)},
					  {FAct{0.3f, ESlot::BasicAttack}, FAct{1.2f, ESlot::BasicAttack}, FAct{2.2f, ESlot::BasicAttack}}, {}});
		// NOBODY IN ITS WAY: only then does the point throw its jet of dust (the third round, 2026-12-30).
		AddBoth(All, {TEXT("basic_in_the_air"), TEXT("basic_in_the_air_running"), 2.4f, FAt(0.0, -170.0), {}, {FAct{0.3f, ESlot::BasicAttack}, FAct{1.2f, ESlot::BasicAttack}}, {}});
		// A MACHINE AND A TRAP FIRST, so that it is seen who gets shields and who does not. THE USER STEPS BACK FROM THE MACHINE, TOWARDS THE CAMERA, so that the
		// machine stands behind it in the picture, near (120, 70): in the first films of 2026-12-30 it stood at the lower edge, half outside, and whether a
		// shield stood round it could not be told.
		AddBoth(All, {TEXT("phalanx_stance"), TEXT("phalanx_stance_running"), 13.4f, FAt(120.0, -60.0), {Brute(30.0, 620.0, -90.0f)},
					  {FAct{PressSeconds, ESlot::Special, FAt(120.0, 400.0)}, FAct{1.6f, ESlot::None, FAt(-4000.0, -60.0), 0.7f}, FAct{2.5f, ESlot::Heavy, FAt(200.0, 60.0)},
					   FAct{4.4f, ESlot::Support, FAt(100.0, 190.0)}},
					  {Ready, ReadyAt(2.3f), ReadyAt(4.2f)}});
		AddBoth(All, {TEXT("impaler"), TEXT("impaler_running"), 7.0f, FAt(0.0, -60.0), OntoTheTrap, {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 120.0)}}, {Ready}, nullptr, OntoTheTrapRunning});
		AddBoth(All, {TEXT("iron_fortress"), TEXT("iron_fortress_running"), 9.0f, FAt(0.0, 0.0), Round, {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 190.0)}}, {Ready}});
		AddBoth(All, {TEXT("cavalry_charge"), TEXT("cavalry_charge_running"), 4.0f, FAt(0.0, -560.0), {Dark(0.0, -200.0, -90.0f), Pale(170.0, 260.0, 180.0f), Brute(-200.0, 330.0, -90.0f)},
					  {FAct{PressSeconds, ESlot::Movement, FAt(0.0, 300.0)}}, {Ready}});
		// A TRAP WAITS WHERE THE LOAD COMES DOWN: its stakes come up with the body's fall and not before.
		AddBoth(All, {TEXT("charge_onto_a_trap"), TEXT("charge_onto_a_trap_running"), 7.4f, FAt(0.0, 160.0), {Dark(0.0, -160.0, -90.0f), Pale(170.0, 330.0, 180.0f)},
					  {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 260.0)}, FAct{2.0f, ESlot::None, FAt(0.0, -4000.0), 1.4f}, FAct{4.2f, ESlot::Movement, FAt(0.0, 300.0)}}, {Ready, ReadyAt(4.0f)}});
		AddBoth(All, {TEXT("ballista"), TEXT("ballista_running"), 7.4f, FAt(0.0, -420.0), InALine, {FAct{PressSeconds, ESlot::Special, FAt(0.0, 300.0)}}, {Ready}});

		// WITH A SKILL ENCHANTMENT WORN, each named after what it changes.
		AddBoth(All, {TEXT("worn_volley"), TEXT("worn_volley_running"), 7.0f, FAt(0.0, -160.0), Round,
					  {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 190.0)}, FAct{3.2f, ESlot::Support, FAt(0.0, 190.0)}}, {Ready, ReadyAt(3.0f)},
					  TEXT("Positive_Your_Phalanx_Stance_makes_every_gadget_within_10")});
		AddBoth(All, {TEXT("worn_barbs"), TEXT("worn_barbs_running"), 8.4f, FAt(0.0, -60.0), OntoTheTrap, {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 120.0)}}, {Ready},
					  TEXT("Positive_Your_Impaler_has_200_bleed_chance_so_its_blee"), OntoTheTrapRunning});
		AddBoth(All, {TEXT("worn_grows"), TEXT("worn_grows_running"), 12.0f, FAt(0.0, 0.0),
					  // THE ONE THAT STANDS is the nearest as it is put down, so the plate lies near (-77, 2); the walkers come by 8 seconds later, when it strikes 5 m.
					  {Walking(Pale(-60.0, 700.0, -90.0f), 640.0f, 8.0f), Walking(Brute(330.0, 700.0, -90.0f), 640.0f, 8.0f), Dark(-330.0, 260.0, 0.0f)},
					  {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 120.0)}}, {Ready}, TEXT("Positive_Your_Impaler_s_spike_circle_grows_by_0_5_meters"),
					  // Running, it lies near (0, -297).
					  {Walking(Pale(-20.0, 380.0, -90.0f), 570.0f, 8.0f), Walking(Brute(330.0, 380.0, -90.0f), 570.0f, 8.0f), Dark(-330.0, 260.0, 0.0f)}});
		AddBoth(All, {TEXT("worn_dragged"), TEXT("worn_dragged_running"), 9.0f, FAt(0.0, 420.0), {Brute(-240.0, 620.0, -90.0f), Pale(330.0, 80.0, 180.0f)},
					  {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 560.0)}, FAct{2.4f, ESlot::None, FAt(0.0, -4000.0), 1.8f}, FAct{5.0f, ESlot::Ultimate, FAt(0.0, 100.0)}}, {Ready, ReadyAt(4.8f)},
					  TEXT("Positive_Pressing_Iron_Fortress_again_while_it_stands_pic")});
		AddBoth(All, {TEXT("worn_three_on_it"), TEXT("worn_three_on_it_running"), 4.4f, FAt(0.0, -620.0),
					  {Dark(0.0, -340.0, -90.0f), Pale(20.0, -190.0, -90.0f), Brute(-10.0, 0.0, -90.0f), Pale(240.0, 260.0, 180.0f)}, {FAct{PressSeconds, ESlot::Movement, FAt(0.0, 300.0)}}, {Ready},
					  TEXT("Positive_Your_Cavalry_Charge_impales_up_to_3_enemies_and")});
		AddBoth(All, {TEXT("worn_fan"), TEXT("worn_fan_running"), 7.4f, FAt(0.0, -420.0), InALine, {FAct{PressSeconds, ESlot::Special, FAt(0.0, 300.0)}}, {Ready},
					  TEXT("Positive_Your_Ballista_fires_2_4_additional_bolts_in_a_fa")});
		return All;
	}

	TArray<FTake> Takes(const FString& Weapon)
	{
		return Weapon == TEXT("Spear") ? Spear() : TArray<FTake>();
	}
	const FTakesOf War(TEXT("War"), &Takes);
}

#endif // !UE_BUILD_SHIPPING
