// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmWarBothFilm.h"

#if !UE_BUILD_SHIPPING

/** War's Greatsword for the film of the skills, `-CataclysmSkillFilmType=War`. */
namespace CataclysmWarGreatswordFilm
{
	using namespace CataclysmWarBothFilm;

	TArray<FTake> Greatsword()
	{
		TArray<FTake> All;
		const TArray<FStand> InFront = {Dark(10.0, 40.0, -90.0f), Pale(-190.0, 60.0, -90.0f), Brute(210.0, 90.0, -90.0f), Dark(-60.0, 160.0, -90.0f)};
		const TArray<FStand> Round = {Dark(150.0, 90.0, 180.0f), Pale(-160.0, 200.0, 180.0f), Dark(230.0, -160.0, 180.0f), Pale(-230.0, -230.0, 0.0f),
									  Brute(30.0, 440.0, -90.0f)};
		const TArray<FStand> InALine = {Dark(20.0, -150.0, -90.0f), Pale(-20.0, 120.0, -90.0f), Brute(30.0, 420.0, -90.0f)};

		AddBoth(All, {TEXT("basic"), TEXT("basic_running"), 3.4f, FAt(0.0, -140.0), {Dark(0.0, 40.0, -90.0f), Pale(120.0, 60.0, -90.0f)},
					  {FAct{0.3f, ESlot::BasicAttack}, FAct{1.2f, ESlot::BasicAttack}, FAct{2.2f, ESlot::BasicAttack}}, {}});
		AddBoth(All, {TEXT("war_shout"), TEXT("war_shout_running"), 12.4f, FAt(0.0, 0.0), Round,
					  {FAct{PressSeconds, ESlot::Support, FAt(0.0, 190.0)}, FAct{3.0f, ESlot::BasicAttack}}, {}});
		// ONE OF THEM IS NEARLY DEAD AND LOSES ITS HEAD, and those who are whole reel back. THE BOSS IS NEARLY DEAD TOO, and keeps its head.
		AddBoth(All, {TEXT("executioners_arc"), TEXT("executioners_arc_running"), 4.0f, FAt(0.0, -220.0), InFront,
					  {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 100.0)}}, {FHappens{0.1f, EHappens::HasLeft, 0, 0.03f}}});
		AddBoth(All, {TEXT("executioners_arc_boss"), TEXT("executioners_arc_boss_running"), 4.6f, FAt(0.0, -260.0), {Boss(0.0, 60.0, -90.0f), Pale(-220.0, -60.0, -60.0f)},
					  {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 100.0)}}, {FHappens{0.1f, EHappens::HasLeft, 0, 0.03f}}});
		AddBoth(All, {TEXT("warlords_decree"), TEXT("warlords_decree_running"), 6.0f, FAt(0.0, 0.0), Round, {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 190.0)}}, {}});
		AddBoth(All, {TEXT("leaping_cleave"), TEXT("leaping_cleave_running"), 4.6f, FAt(0.0, -420.0),
					  {Dark(110.0, 90.0, 180.0f), Pale(-160.0, 160.0, 180.0f), Brute(230.0, -160.0, 180.0f)}, {FAct{PressSeconds, ESlot::Movement, FAt(0.0, 0.0)}}, {}});
		AddBoth(All, {TEXT("sundering_throw"), TEXT("sundering_throw_running"), 8.4f, FAt(0.0, -550.0), InALine,
					  {FAct{PressSeconds, ESlot::Special, FAt(0.0, 300.0)}}, {}});

		// WITH A SKILL ENCHANTMENT WORN, each named after what it changes.
		AddBoth(All, {TEXT("worn_echo"), TEXT("worn_echo_running"), 13.0f, FAt(0.0, 0.0), Round, {FAct{PressSeconds, ESlot::Support, FAt(0.0, 190.0)}}, {},
					  TEXT("Positive_When_War_Shout_ends_it_echoes_dealing_150_250")});
		AddBoth(All, {TEXT("worn_banner"), TEXT("worn_banner_running"), 12.4f, FAt(0.0, 0.0), Round,
					  {FAct{PressSeconds, ESlot::Support, FAt(0.0, 190.0)}, FAct{3.0f, ESlot::None, FAt(0.0, -4000.0), 1.6f}, FAct{5.4f, ESlot::None, FAt(0.0, 4000.0), 1.6f}}, {},
					  TEXT("Positive_Your_War_Shout_plants_your_greatsword_s_banner_w")});
		AddBoth(All, {TEXT("worn_neck_bar"), TEXT("worn_neck_bar_running"), 4.0f, FAt(0.0, -420.0), InALine, {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 300.0)}}, {},
					  TEXT("Positive_Your_Executioner_s_Arc_also_sends_a_blade_wave_8")});
		AddBoth(All, {TEXT("worn_far_ring"), TEXT("worn_far_ring_running"), 6.0f, FAt(0.0, -600.0), Round, {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 100.0)}}, {},
					  TEXT("Positive_Your_Warlord_s_Decree_is_driven_into_the_ground")});
		AddBoth(All, {TEXT("worn_split_runs_on"), TEXT("worn_split_runs_on_running"), 4.6f, FAt(0.0, -700.0), InALine,
					  {FAct{PressSeconds, ESlot::Movement, FAt(0.0, -320.0)}}, {}, TEXT("Positive_Your_Leaping_Cleave_s_slam_also_sends_a_blade_wa")});
		AddBoth(All, {TEXT("worn_back_at_once"), TEXT("worn_back_at_once_running"), 6.4f, FAt(0.0, -550.0), InALine,
					  {FAct{PressSeconds, ESlot::Special, FAt(0.0, 300.0)}, FAct{3.0f, ESlot::BasicAttack}}, {},
					  TEXT("Positive_Your_Sundering_Throw_no_longer_disarms_you_the")});
		// AND SET DOWN AS A TRAP: nothing of it may show on the player's body.
		AddBoth(All, {TEXT("any_trap"), TEXT("any_trap_running"), 4.6f, FAt(0.0, -80.0), {Pale(150.0, 90.0, 180.0f), Dark(-60.0, 330.0, -90.0f)},
					  {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 100.0)}}, {}, TEXT("Positive_Your_heavy_attack_is_converted_into_a_placeable")});
		return All;
	}

	TArray<FTake> Takes(const FString& Weapon)
	{
		return Weapon == TEXT("Greatsword") ? Greatsword() : TArray<FTake>();
	}
	const FTakesOf War(TEXT("War"), &Takes);
}

#endif // !UE_BUILD_SHIPPING
