// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmSkillFilm.h"

#if !UE_BUILD_SHIPPING

#include "Character/CataclysmLegionaryCharacter.h"

/** Death's scenes for the film of the skills, `-CataclysmSkillFilmType=Death`. RIGHT IN THE PICTURE IS +Y. */
namespace CataclysmDeathFilm
{
	using namespace CataclysmSkillFilm;
	using ESlot = ECataclysmAbilitySlot;
	using FAt = FVector2D;
	using FStands = std::initializer_list<FStand>;
	using FActs = std::initializer_list<FAct>;

	/** A dark body beside the Imp's pale one: every sign of Death has to show on both. */
	UClass* Soldier()
	{
		return ACataclysmLegionaryCharacter::StaticClass();
	}
	FStand Dark(double X, double Y, float Yaw)
	{
		return FStand{FAt(X, Y), Yaw, 0.0f, &Soldier};
	}
	/** One that dies of the first blow. */
	FStand Weak(double X, double Y, float Yaw)
	{
		return FStand{FAt(X, Y), Yaw, 1.0f};
	}

	struct FScenes
	{
		TArray<FTake> All;

		FTake& Add(const TCHAR* Name, float Seconds, FAt PlayerAt, FAt WarningAt, FStands Enemies, FActs Acts, const TCHAR* Wears = nullptr)
		{
			FTake& Take = All.AddDefaulted_GetRef();
			Take.Name = Name;
			Take.Seconds = Seconds;
			Take.PlayerAt = PlayerAt;
			Take.WarningAt = WarningAt;
			Take.Enemies = Enemies;
			Take.Acts = Acts;
			Take.Wears = Wears;
			Take.bStartsEmpty = true;
			return Take;
		}

		/** At 100, 150 and 200 percent area of effect, with the skill's reach as a ring round `Ring` and an enemy just inside it. */
		void AddSizes(const TCHAR* What, float Seconds, ESlot Slot, FAt PlayerAt, FAt Ring, FAt Aim)
		{
			FTake Take;
			Take.Seconds = Seconds;
			Take.PlayerAt = PlayerAt;
			Take.RingOf = Slot;
			Take.RingAt = Ring;
			Take.bStartsEmpty = true;
			AddAtThreeSizes(All, What, Take, {FStand{Ring + FAt(0.0, 190.0), -90.0f}}, {FAct{PressSeconds, Slot, Aim}});
		}

		/** Each skill set down as a trap and as a gadget: the player walks away, and it acts from where it stands. */
		void AddDevices()
		{
			const struct
			{
				const TCHAR* Name;
				ESlot Slot;
				const TCHAR* Wears;
			} Devices[] = {
				{TEXT("trap_basic"), ESlot::BasicAttack, TEXT("Positive_Your_basic_attack_is_converted_into_a_placeable")},
				{TEXT("gadget_basic"), ESlot::BasicAttack, TEXT("Positive_Your_basic_attack_is_converted_into_a_deployable")},
				{TEXT("trap_heavy"), ESlot::Heavy, TEXT("Positive_Your_heavy_attack_is_converted_into_a_placeable")},
				{TEXT("gadget_heavy"), ESlot::Heavy, TEXT("Positive_Your_heavy_attack_is_converted_into_a_deployable")},
				{TEXT("trap_special"), ESlot::Special, TEXT("Positive_Your_special_ability_is_converted_into_a_placeab")},
				{TEXT("gadget_special"), ESlot::Special, TEXT("Positive_Your_special_ability_is_converted_into_a_deploya")},
				{TEXT("trap_support"), ESlot::Support, TEXT("Positive_Your_support_ability_is_converted_into_a_placeab")},
				{TEXT("gadget_support"), ESlot::Support, TEXT("Positive_Your_support_ability_is_converted_into_a_deploya")},
				{TEXT("trap_ultimate"), ESlot::Ultimate, TEXT("Positive_Your_ultimate_ability_is_converted_into_a_placea")},
				{TEXT("gadget_ultimate"), ESlot::Ultimate, TEXT("Positive_Your_ultimate_ability_is_converted_into_a_deploy")},
			};
			for (const auto& Device : Devices)
			{
				// WITHIN 1.5 M OF IT, the Dagger's reach: a gadget does not act on one beyond.
				Add(Device.Name, 4.8f, FAt(0.0, 0.0), FAt(0.0, 200.0), {FStand{FAt(90.0, 150.0), 180.0f}, Dark(-80.0, 200.0, 0.0f)},
					{FAct{PressSeconds, Device.Slot, FAt(0.0, 100.0)}, FAct{0.8f, ESlot::None, FAt(0.0, -4000.0), 0.8f}}, Device.Wears);
			}
		}

		/** The aura, which every weapon has. Its key again at the end, so that it does not burn on in the next scene. */
		void AddAura()
		{
			Add(TEXT("pall_of_ending"), 5.0f, FAt(0.0, -200.0), FAt(0.0, 200.0),
				{FStand{FAt(120.0, 40.0), 180.0f}, Dark(-180.0, 130.0, 0.0f), FStand{FAt(60.0, 380.0), -90.0f}, Dark(-60.0, 620.0, -90.0f)},
				{FAct{PressSeconds, ESlot::Aura, FAt(0.0, 100.0)}, FAct{1.6f, ESlot::None, FAt(0.0, 4000.0), 0.6f},
				 FAct{2.6f, ESlot::None, FAt(0.0, -4000.0), 0.6f}, FAct{4.7f, ESlot::Aura, FAt(0.0, 100.0)}});
		}

		/** Sideways along a row of enemies, back the other way and then away from them, striking at the nearest all the time. */
		void AddWalking()
		{
			Add(TEXT("walking"), 3.8f, FAt(-200.0, -60.0), FAt(0.0, 70.0),
				{FStand{FAt(-200.0, 70.0), -90.0f}, Dark(0.0, 70.0, -90.0f), FStand{FAt(200.0, 70.0), -90.0f}, Dark(400.0, 70.0, -90.0f)},
				{FAct{0.1f, ESlot::None, FAt(4000.0, -60.0), 1.2f}, FAct{1.3f, ESlot::None, FAt(-4000.0, -60.0), 1.2f},
				 FAct{2.5f, ESlot::None, FAt(-200.0, -4000.0), 1.2f}, FAct{0.2f, ESlot::BasicAttack}, FAct{0.9f, ESlot::BasicAttack},
				 FAct{1.6f, ESlot::BasicAttack}, FAct{2.3f, ESlot::BasicAttack}, FAct{3.0f, ESlot::Heavy}});
		}
	};

	void Dagger(FScenes& To)
	{
		To.Add(TEXT("basic"), 2.8f, FAt(0.0, -110.0), FAt(0.0, 100.0), {Dark(0.0, 40.0, -90.0f)},
			   {FAct{0.2f, ESlot::BasicAttack}, FAct{0.9f, ESlot::BasicAttack}, FAct{1.6f, ESlot::BasicAttack}});
		To.Add(TEXT("wraith_knife"), 2.6f, FAt(0.0, -450.0), FAt(0.0, 200.0),
			   {FStand{FAt(20.0, -150.0), -90.0f}, Dark(-20.0, 130.0, -90.0f), FStand{FAt(10.0, 420.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Special, FAt(0.0, 700.0)}});
		To.Add(TEXT("gravepoint"), 2.6f, FAt(0.0, -80.0), FAt(0.0, 100.0), {Dark(0.0, 100.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 100.0)}});
		// NOT ITS WHOLE REACH, so that both places are in the near picture.
		To.Add(TEXT("veilstep"), 2.2f, FAt(0.0, -260.0), FAt(0.0, 200.0),
			   {FStand{FAt(140.0, -300.0), 180.0f}, Dark(-140.0, 270.0, 0.0f), FStand{FAt(120.0, 330.0), 180.0f}},
			   {FAct{PressSeconds, ESlot::Movement, FAt(0.0, 240.0)}});
		To.Add(TEXT("grave_shroud"), 7.4f, FAt(0.0, -60.0), FAt(0.0, 200.0),
			   {FStand{FAt(170.0, 60.0), 180.0f}, Dark(-200.0, 130.0, 0.0f), FStand{FAt(60.0, -300.0), 90.0f}},
			   {FAct{PressSeconds, ESlot::Support, FAt(0.0, 100.0)}, FAct{1.4f, ESlot::None, FAt(0.0, 4000.0), 0.5f},
				FAct{2.4f, ESlot::BasicAttack}, FAct{3.2f, ESlot::None, FAt(0.0, -4000.0), 0.5f}});
		// ITS LINEN ALONE, for pictures of it: wound, seen from every side as the player turns once, then three seconds of running in a circle, and its fall.
		To.Add(TEXT("grave_shroud_worn"), 7.6f, FAt(0.0, -60.0), FAt(0.0, 200.0), {FStand{FAt(0.0, 900.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Support, FAt(0.0, 100.0)}, FAct{3.1f, ESlot::None, FAt(4000.0, 0.0), 0.5f},
				FAct{3.6f, ESlot::None, FAt(2000.0, 3464.0), 0.5f}, FAct{4.1f, ESlot::None, FAt(-2000.0, 3464.0), 0.5f},
				FAct{4.6f, ESlot::None, FAt(-4000.0, 0.0), 0.5f}, FAct{5.1f, ESlot::None, FAt(-2000.0, -3464.0), 0.5f},
				FAct{5.6f, ESlot::None, FAt(2000.0, -3464.0), 0.5f}});
		To.All.Last().Happens.Add({1.2f, FHappens::EKind::TurnsOnce, INDEX_NONE, 1.8f});
		To.Add(TEXT("reaping_hour"), 3.4f, FAt(0.0, 0.0), FAt(0.0, 250.0),
			   {FStand{FAt(0.0, 190.0), -90.0f}, Dark(170.0, -160.0, 180.0f), FStand{FAt(-220.0, 120.0), 0.0f}, Dark(-120.0, -280.0, 0.0f),
				FStand{FAt(260.0, 300.0), 180.0f}, Dark(40.0, 620.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 190.0)}});
		// WITH A SKILL ENCHANTMENT WORN.
		To.Add(TEXT("worn_two_stabs"), 3.0f, FAt(0.0, -80.0), FAt(0.0, 100.0), {Dark(0.0, 100.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 100.0)}}, TEXT("Positive_Gravepoint_strikes_twice_but_deals_25_less_dam"));
		To.Add(TEXT("worn_thrown"), 5.6f, FAt(0.0, -450.0), FAt(0.0, 200.0), {Dark(0.0, 250.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 250.0)}}, TEXT("Positive_Gravepoint_can_be_thrown_at_an_enemy_up_to_10_me"));
		To.Add(TEXT("worn_to_the_knife"), 2.6f, FAt(0.0, -450.0), FAt(0.0, 200.0),
			   {FStand{FAt(40.0, -100.0), -90.0f}, Dark(-50.0, 200.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Special, FAt(0.0, 700.0)}, FAct{0.95f, ESlot::Special, FAt(0.0, 700.0)}},
			   TEXT("Positive_Casting_Wraith_Knife_again_while_it_is_out_takes"));
		To.Add(TEXT("worn_hour_there"), 3.4f, FAt(0.0, -600.0), FAt(0.0, 200.0),
			   {FStand{FAt(0.0, 200.0), -90.0f}, Dark(200.0, 60.0, 180.0f), FStand{FAt(-200.0, 330.0), 0.0f}},
			   {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 200.0)}}, TEXT("Positive_Reaping_Hour_can_be_cast_on_the_enemy_you_aim_at"));
		To.AddSizes(TEXT("grave_shroud"), 2.6f, ESlot::Support, FAt(0.0, 0.0), FAt(0.0, 0.0), FAt(0.0, 190.0));
		To.AddSizes(TEXT("reaping_hour"), 2.6f, ESlot::Ultimate, FAt(0.0, 0.0), FAt(0.0, 0.0), FAt(0.0, 190.0));
		To.AddSizes(TEXT("veilstep"), 2.0f, ESlot::Movement, FAt(0.0, -420.0), FAt(0.0, 100.0), FAt(0.0, 100.0));
	}

	void Greataxe(FScenes& To)
	{
		To.Add(TEXT("basic"), 3.4f, FAt(0.0, -140.0), FAt(0.0, 100.0), {Dark(0.0, 40.0, -90.0f)},
			   {FAct{0.2f, ESlot::BasicAttack}, FAct{1.2f, ESlot::BasicAttack}, FAct{2.2f, ESlot::BasicAttack}});
		// ONE OF THEM DIES OF IT, so that its breath comes to the player.
		To.Add(TEXT("grim_swath"), 3.4f, FAt(0.0, -220.0), FAt(0.0, 200.0),
			   {Weak(10.0, 0.0, -90.0f), Dark(-190.0, 20.0, -90.0f), FStand{FAt(180.0, 40.0), -90.0f}, Dark(-60.0, 130.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 100.0)}});
		// AND ONE THAT DIES WHILE IT RATTLES RISES.
		To.Add(TEXT("death_rattle"), 5.0f, FAt(0.0, -320.0), FAt(0.0, 100.0),
			   {Weak(0.0, -140.0, -90.0f), Dark(-200.0, 60.0, 0.0f), FStand{FAt(190.0, 90.0), 180.0f}, Dark(40.0, 290.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Support, FAt(0.0, 60.0)}, FAct{1.8f, ESlot::BasicAttack}});
		To.Add(TEXT("shallow_graves"), 4.4f, FAt(0.0, -450.0), FAt(0.0, 100.0),
			   {FStand{FAt(0.0, 420.0), -90.0f}, Dark(-330.0, 120.0, 0.0f), Dark(340.0, 60.0, 180.0f)},
			   {FAct{PressSeconds, ESlot::Special, FAt(0.0, 80.0)}});
		To.Add(TEXT("exhume"), 4.6f, FAt(0.0, -160.0), FAt(0.0, 100.0), {Dark(0.0, 60.0, -90.0f), FStand{FAt(230.0, 260.0), 180.0f}},
			   {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 60.0)}});
		// LONG ENOUGH TO SEE IT FILL: the grave lasts 6 seconds.
		To.Add(TEXT("open_grave"), 8.6f, FAt(0.0, -450.0), FAt(0.0, 100.0),
			   {FStand{FAt(150.0, 90.0), 180.0f}, Dark(-170.0, 160.0, 0.0f), FStand{FAt(210.0, -160.0), 180.0f}, Dark(20.0, 370.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Movement, FAt(0.0, 0.0)}, FAct{3.6f, ESlot::None, FAt(0.0, -4000.0), 1.4f}});
		To.Add(TEXT("open_grave_on_husks"), 5.6f, FAt(0.0, -450.0), FAt(0.0, 100.0), {Dark(-250.0, 180.0, 0.0f), FStand{FAt(240.0, 220.0), 180.0f}},
			   {FAct{PressSeconds, ESlot::Special, FAt(0.0, 60.0)}, FAct{2.6f, ESlot::Movement, FAt(0.0, 60.0)}});
		// WITH A SKILL ENCHANTMENT WORN.
		To.Add(TEXT("worn_dragged"), 3.0f, FAt(0.0, -450.0), FAt(0.0, 100.0),
			   {FStand{FAt(-330.0, 60.0), 0.0f}, Dark(330.0, 90.0, 180.0f), FStand{FAt(20.0, 380.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Support, FAt(0.0, 60.0)}}, TEXT("Positive_Death_Rattle_drags_every_enemy_it_rattles_2_mete"));
		To.Add(TEXT("worn_cold_ground"), 6.0f, FAt(0.0, -160.0), FAt(0.0, 100.0), {FStand{FAt(0.0, 40.0), -90.0f}, Dark(-150.0, 90.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 100.0)}, FAct{2.0f, ESlot::None, FAt(0.0, -4000.0), 0.8f}},
			   TEXT("Positive_Grim_Swath_leaves_grave_cold_ground_3_meters_acr"));
		To.Add(TEXT("worn_wave"), 3.2f, FAt(0.0, -450.0), FAt(0.0, 200.0),
			   {FStand{FAt(0.0, -200.0), -90.0f}, Dark(-60.0, 150.0, -90.0f), FStand{FAt(90.0, 400.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 100.0)}}, TEXT("Positive_Grim_Swath_sends_a_wave_of_grave_cold_on_through"));
		To.Add(TEXT("worn_two_reapers"), 4.6f, FAt(0.0, -160.0), FAt(0.0, 100.0), {Dark(0.0, 60.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 60.0)}}, TEXT("Positive_Exhume_raises_2_Bone_Reapers_for_the_Fervour_of"));
		To.Add(TEXT("worn_silence"), 3.4f, FAt(0.0, -450.0), FAt(0.0, 100.0), {FStand{FAt(150.0, 90.0), 180.0f}, Dark(-170.0, 160.0, 0.0f)},
			   {FAct{PressSeconds, ESlot::Movement, FAt(0.0, 0.0)}}, TEXT("Positive_Open_Grave_s_landing_always_Silences_every_enemy"));
		To.Add(TEXT("worn_leap_back"), 5.0f, FAt(0.0, -450.0), FAt(0.0, 100.0), {FStand{FAt(150.0, 90.0), 180.0f}, Dark(-170.0, 160.0, 0.0f)},
			   {FAct{PressSeconds, ESlot::Movement, FAt(0.0, 0.0)}, FAct{2.8f, ESlot::Movement, FAt(0.0, -450.0)}},
			   TEXT("Positive_Within_6_seconds_you_may_cast_Open_Grave_again_t"));
		To.Add(TEXT("worn_under_their_feet"), 4.4f, FAt(0.0, -450.0), FAt(0.0, 100.0),
			   {FStand{FAt(140.0, 60.0), 180.0f}, Dark(-150.0, 90.0, 0.0f), FStand{FAt(30.0, 300.0), -90.0f}, Dark(-240.0, 330.0, 0.0f)},
			   {FAct{PressSeconds, ESlot::Special, FAt(0.0, 120.0)}}, TEXT("Positive_Shallow_Graves_husks_rise_at_the_feet_of_the_4"));
		To.Add(TEXT("worn_pall_on_a_servant"), 6.0f, FAt(0.0, -160.0), FAt(0.0, 100.0), {Dark(0.0, 60.0, -90.0f), FStand{FAt(230.0, 260.0), 180.0f}},
			   {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 60.0)}, FAct{3.0f, ESlot::Aura, FAt(0.0, 60.0)}, FAct{5.7f, ESlot::Aura, FAt(0.0, 60.0)}},
			   TEXT("Positive_Your_Pall_of_Ending_stands_around_your_nearest_p"));
		To.AddSizes(TEXT("grim_swath"), 2.4f, ESlot::Heavy, FAt(0.0, 0.0), FAt(0.0, 0.0), FAt(0.0, 190.0));
		To.AddSizes(TEXT("death_rattle"), 2.4f, ESlot::Support, FAt(0.0, -450.0), FAt(0.0, 0.0), FAt(0.0, 0.0));
		To.AddSizes(TEXT("open_grave"), 2.6f, ESlot::Movement, FAt(0.0, -450.0), FAt(0.0, 0.0), FAt(0.0, 0.0));
	}

	void Greatsword(FScenes& To)
	{
		To.Add(TEXT("basic"), 3.4f, FAt(0.0, -140.0), FAt(0.0, 100.0), {Dark(0.0, 40.0, -90.0f)},
			   {FAct{0.2f, ESlot::BasicAttack}, FAct{1.2f, ESlot::BasicAttack}, FAct{2.2f, ESlot::BasicAttack}});
		// THE GUARDS FIRST, so that their eyes are seen to flare up; then a walk, for the gravestones that sink behind and rise ahead.
		To.Add(TEXT("grave_muster"), 7.0f, FAt(0.0, -160.0), FAt(0.0, 200.0),
			   {FStand{FAt(230.0, 260.0), 180.0f}, Dark(-240.0, 300.0, 0.0f)},
			   {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 60.0)}, FAct{2.8f, ESlot::Support, FAt(0.0, 200.0)}, FAct{4.6f, ESlot::None, FAt(0.0, 4000.0), 1.2f}});
		To.Add(TEXT("gravebell"), 3.0f, FAt(0.0, -220.0), FAt(0.0, 100.0),
			   {FStand{FAt(10.0, 40.0), -90.0f}, Dark(-230.0, -40.0, -45.0f), FStand{FAt(240.0, -20.0), -120.0f}, Dark(-60.0, 170.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 100.0)}});
		To.Add(TEXT("barrow_guard"), 5.0f, FAt(0.0, -60.0), FAt(0.0, 100.0),
			   {Dark(0.0, 330.0, -90.0f), FStand{FAt(230.0, 200.0), 180.0f}, FStand{FAt(-250.0, 160.0), 0.0f}},
			   {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 100.0)}});
		To.Add(TEXT("barrow_leap"), 3.0f, FAt(0.0, -450.0), FAt(0.0, 200.0),
			   {FStand{FAt(170.0, 180.0), 180.0f}, Dark(-190.0, 230.0, 0.0f), FStand{FAt(30.0, 430.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Movement, FAt(0.0, 130.0)}});
		To.Add(TEXT("wailing_host"), 4.4f, FAt(0.0, -450.0), FAt(0.0, 100.0),
			   {FStand{FAt(0.0, 420.0), -90.0f}, Dark(-330.0, 200.0, 0.0f), Dark(340.0, 120.0, 180.0f), FStand{FAt(-240.0, 460.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Special, FAt(0.0, 0.0)}});
		// WITH A SKILL ENCHANTMENT WORN.
		To.Add(TEXT("worn_one_call"), 6.0f, FAt(0.0, -160.0), FAt(0.0, 200.0),
			   {FStand{FAt(230.0, 260.0), 180.0f}, Dark(-240.0, 300.0, 0.0f)},
			   {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 60.0)}, FAct{2.8f, ESlot::Support, FAt(0.0, 200.0)}},
			   TEXT("Positive_Your_Grave_Muster_becomes_one_call_it_Cripples"));
		To.Add(TEXT("worn_cold_ground"), 6.0f, FAt(0.0, -160.0), FAt(0.0, 100.0), {FStand{FAt(0.0, 40.0), -90.0f}, Dark(-150.0, 90.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 100.0)}, FAct{2.0f, ESlot::None, FAt(0.0, -4000.0), 0.8f}},
			   TEXT("Positive_Your_Gravebell_leaves_a_patch_of_grave_cold_3_me"));
		To.Add(TEXT("worn_thrown"), 3.4f, FAt(0.0, -450.0), FAt(0.0, 100.0),
			   {FStand{FAt(20.0, -150.0), -90.0f}, Dark(-20.0, 130.0, -90.0f), FStand{FAt(10.0, 420.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 500.0)}}, TEXT("Positive_Your_Gravebell_is_thrown_the_greatsword_spins_1"));
		To.Add(TEXT("worn_guards_charge"), 4.0f, FAt(0.0, -450.0), FAt(0.0, 100.0),
			   {Dark(-90.0, 60.0, -90.0f), FStand{FAt(60.0, 560.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 100.0)}}, TEXT("Positive_Your_Barrow_Guards_charge_the_farthest_enemy_wit"));
		FTake& Sinks = To.Add(TEXT("worn_sinks"), 4.0f, FAt(0.0, 0.0), FAt(0.0, 100.0), {FStand{FAt(170.0, 80.0), 180.0f}, Dark(-190.0, 130.0, 0.0f)},
							  {FAct{PressSeconds, ESlot::Movement, FAt(0.0, 100.0)}}, TEXT("Positive_Hold_Barrow_Leap_to_sink_into_the_barrow_where_y"));
		Sinks.Acts[0].KeySeconds = 1.6f;
		To.Add(TEXT("worn_through_them"), 4.4f, FAt(0.0, -450.0), FAt(0.0, 100.0),
			   {FStand{FAt(0.0, 300.0), -90.0f}, Dark(-200.0, 360.0, -90.0f), Dark(200.0, 420.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Special, FAt(0.0, -60.0)}}, TEXT("Positive_Shades_of_your_Wailing_Host_pass_through_enemies"));
		To.AddSizes(TEXT("gravebell"), 2.6f, ESlot::Heavy, FAt(0.0, 0.0), FAt(0.0, 0.0), FAt(0.0, 190.0));
		To.AddSizes(TEXT("barrow_guard"), 3.0f, ESlot::Ultimate, FAt(0.0, 0.0), FAt(0.0, 0.0), FAt(0.0, 190.0));
		To.AddSizes(TEXT("barrow_leap"), 2.4f, ESlot::Movement, FAt(0.0, -450.0), FAt(0.0, 0.0), FAt(0.0, 0.0));
	}

	void Wand(FScenes& To)
	{
		using EKind = FHappens::EKind;
		To.Add(TEXT("basic"), 2.8f, FAt(0.0, -350.0), FAt(0.0, 100.0), {Dark(0.0, 150.0, -90.0f)},
			   {FAct{0.2f, ESlot::BasicAttack}, FAct{0.9f, ESlot::BasicAttack}, FAct{1.6f, ESlot::BasicAttack}});
		// ONE OF THE SNARED DIES, so that its soul tears free.
		To.Add(TEXT("soul_snare"), 5.0f, FAt(0.0, -450.0), FAt(0.0, 150.0),
			   {FStand{FAt(0.0, 0.0), -90.0f}, Dark(-200.0, 160.0, 0.0f), FStand{FAt(210.0, 190.0), 180.0f}, Dark(40.0, 330.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Support, FAt(0.0, 150.0)}, FAct{2.6f, ESlot::BasicAttack}})
			.Happens = {FHappens{2.4f, EKind::Weakened, 0}};
		To.Add(TEXT("hungering_soul"), 5.0f, FAt(0.0, -450.0), FAt(0.0, 100.0),
			   {FStand{FAt(0.0, -40.0), -90.0f}, Dark(160.0, 260.0, 180.0f), FStand{FAt(-260.0, 420.0), -45.0f}},
			   {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, -40.0)}, FAct{2.4f, ESlot::BasicAttack}})
			.Happens = {FHappens{2.2f, EKind::Weakened, 0}};
		To.Add(TEXT("requiem"), 4.0f, FAt(0.0, 0.0), FAt(0.0, 250.0),
			   {FStand{FAt(0.0, 260.0), -90.0f}, Dark(230.0, -160.0, 180.0f), FStand{FAt(-260.0, 160.0), 0.0f}, Dark(-120.0, -360.0, 90.0f), Dark(60.0, 620.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 190.0)}});
		To.Add(TEXT("grave_return"), 5.4f, FAt(0.0, -260.0), FAt(0.0, -160.0),
			   {FStand{FAt(150.0, -320.0), 180.0f}, Dark(-170.0, -190.0, 0.0f)},
			   {FAct{PressSeconds, ESlot::Movement, FAt(0.0, 200.0)}, FAct{1.2f, ESlot::None, FAt(0.0, 4000.0), 1.0f}, FAct{3.2f, ESlot::Movement, FAt(0.0, -260.0)}});
		To.Add(TEXT("restless_spirits"), 4.0f, FAt(0.0, -250.0), FAt(0.0, 150.0),
			   {Weak(0.0, 200.0, -90.0f), Dark(-260.0, 120.0, -45.0f), FStand{FAt(280.0, 160.0), -120.0f}, Dark(60.0, 460.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Special, FAt(0.0, 200.0)}});
		// WITH A SKILL ENCHANTMENT WORN.
		To.Add(TEXT("worn_dragged"), 3.0f, FAt(0.0, -450.0), FAt(0.0, 100.0),
			   {FStand{FAt(-330.0, 60.0), 0.0f}, Dark(330.0, 90.0, 180.0f), FStand{FAt(20.0, 380.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Support, FAt(0.0, 60.0)}}, TEXT("Positive_Your_Soul_Snare_drags_every_snared_enemy_3_meter"));
		To.Add(TEXT("worn_held_lights"), 6.6f, FAt(0.0, -350.0), FAt(0.0, 100.0),
			   {FStand{FAt(0.0, 0.0), -90.0f}, Dark(-200.0, 200.0, 0.0f), FStand{FAt(230.0, 260.0), 180.0f}},
			   {FAct{PressSeconds, ESlot::Support, FAt(0.0, 100.0)}, FAct{2.4f, ESlot::BasicAttack}, FAct{4.6f, ESlot::Support, FAt(0.0, 230.0)}},
			   TEXT("Positive_Your_Soul_Snare_holds_up_to_6_of_the_wisps_it_fr"))
			.Happens = {FHappens{2.2f, EKind::Weakened, 0}};
		To.Add(TEXT("worn_soul_splits"), 5.0f, FAt(0.0, -450.0), FAt(0.0, 100.0),
			   {FStand{FAt(0.0, -40.0), -90.0f}, Dark(220.0, 260.0, 180.0f), FStand{FAt(-240.0, 260.0), -45.0f}},
			   {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, -40.0)}, FAct{2.4f, ESlot::BasicAttack}}, TEXT("Positive_When_its_host_dies_your_Hungering_Soul_splits_a"))
			.Happens = {FHappens{2.2f, EKind::Weakened, 0}};
		To.Add(TEXT("worn_ring"), 3.4f, FAt(0.0, 0.0), FAt(0.0, 250.0),
			   {FStand{FAt(0.0, 260.0), -90.0f}, Dark(230.0, -160.0, 180.0f), Dark(60.0, 620.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 190.0)}}, TEXT("Positive_Your_Requiem_rolls_out_as_a_ring_that_travels_20"));
		To.Add(TEXT("worn_takes_them_along"), 5.4f, FAt(0.0, -260.0), FAt(0.0, -160.0),
			   {FStand{FAt(140.0, 260.0), 180.0f}, Dark(-150.0, 330.0, 0.0f)},
			   {FAct{PressSeconds, ESlot::Movement, FAt(0.0, 200.0)}, FAct{1.2f, ESlot::None, FAt(0.0, 4000.0), 1.0f}, FAct{3.2f, ESlot::Movement, FAt(0.0, -260.0)}},
			   TEXT("Positive_When_you_return_to_your_Grave_Return_s_shade_ev"));
		To.Add(TEXT("worn_all_at_once"), 3.4f, FAt(0.0, 0.0), FAt(0.0, 200.0),
			   {FStand{FAt(0.0, 300.0), -90.0f}, Dark(-280.0, -60.0, 0.0f), FStand{FAt(290.0, 80.0), 180.0f}, Dark(60.0, -330.0, 90.0f)},
			   {FAct{PressSeconds, ESlot::Special, FAt(0.0, 200.0)}}, TEXT("Positive_Your_Restless_Spirits_are_loosed_all_at_once_in"));
		To.AddSizes(TEXT("soul_snare"), 2.4f, ESlot::Support, FAt(0.0, -450.0), FAt(0.0, 0.0), FAt(0.0, 0.0));
		To.AddSizes(TEXT("requiem"), 3.0f, ESlot::Ultimate, FAt(0.0, 0.0), FAt(0.0, 0.0), FAt(0.0, 190.0));
	}

	void Staff(FScenes& To)
	{
		To.Add(TEXT("basic"), 3.4f, FAt(0.0, -350.0), FAt(0.0, 100.0), {Dark(0.0, 150.0, -90.0f)},
			   {FAct{0.2f, ESlot::BasicAttack}, FAct{1.1f, ESlot::BasicAttack}, FAct{2.0f, ESlot::BasicAttack}});
		To.Add(TEXT("grasping_dead"), 3.8f, FAt(0.0, -550.0), FAt(0.0, 100.0),
			   {FStand{FAt(0.0, 20.0), -90.0f}, Dark(-240.0, 160.0, 0.0f), FStand{FAt(250.0, 90.0), 180.0f}, Dark(60.0, 380.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Support, FAt(0.0, 100.0)}});
		To.Add(TEXT("marrow_lance"), 3.0f, FAt(0.0, -450.0), FAt(0.0, 200.0),
			   {FStand{FAt(20.0, -150.0), -90.0f}, Dark(-20.0, 130.0, -90.0f), FStand{FAt(10.0, 420.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 700.0)}});
		To.Add(TEXT("bone_choir"), 5.6f, FAt(0.0, -550.0), FAt(0.0, 100.0),
			   {Dark(0.0, 420.0, -90.0f), FStand{FAt(-300.0, 200.0), 0.0f}, FStand{FAt(310.0, 160.0), 180.0f}},
			   {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 0.0)}});
		// NOT ITS WHOLE WAY, so that the empty coat and the end of the way are in one picture.
		To.Add(TEXT("wraithwalk"), 3.4f, FAt(0.0, -450.0), FAt(0.0, 100.0),
			   {FStand{FAt(20.0, -120.0), -90.0f}, Dark(-20.0, 140.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Movement, FAt(0.0, 420.0)}});
		To.Add(TEXT("grave_mouth"), 6.4f, FAt(0.0, -450.0), FAt(0.0, 100.0),
			   {FStand{FAt(0.0, 420.0), -90.0f}, Dark(-330.0, 200.0, 0.0f), Dark(340.0, 160.0, 180.0f)},
			   {FAct{PressSeconds, ESlot::Special, FAt(0.0, 0.0)}});
		// WITH A SKILL ENCHANTMENT WORN.
		To.Add(TEXT("worn_dragged"), 3.8f, FAt(0.0, -550.0), FAt(0.0, 100.0),
			   {FStand{FAt(-330.0, 60.0), 0.0f}, Dark(330.0, 90.0, 180.0f), FStand{FAt(20.0, 420.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Support, FAt(0.0, 60.0)}}, TEXT("Positive_Your_Grasping_Dead_drags_every_enemy_it_seizes_t"));
		// ITS WHOLE LENGTH LIES IN THE PICTURE only when it begins at the edge: the fan opens fourteen metres on.
		To.Add(TEXT("worn_splinters"), 3.0f, FAt(0.0, -1100.0), FAt(0.0, 100.0), {FStand{FAt(20.0, -150.0), -90.0f}, Dark(60.0, 430.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 300.0)}}, TEXT("Positive_Your_Marrow_Lance_splinters_where_it_ends_into_5"));
		To.Add(TEXT("worn_lances_of_the_dead"), 5.6f, FAt(0.0, -550.0), FAt(0.0, 100.0),
			   {Dark(300.0, 420.0, -120.0f), FStand{FAt(-320.0, 380.0), -45.0f}},
			   {FAct{PressSeconds, ESlot::Special, FAt(0.0, -60.0)}, FAct{1.8f, ESlot::Heavy, FAt(0.0, 300.0)}},
			   TEXT("Positive_Every_minion_your_Marrow_Lance_detonates_drives"));
		To.Add(TEXT("worn_cold_line"), 5.6f, FAt(0.0, -350.0), FAt(0.0, 100.0), {Dark(0.0, 520.0, -90.0f), FStand{FAt(20.0, 0.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 300.0)}}, TEXT("Positive_Your_Bone_Choir_calls_one_mage_at_your_feet_and"));
		To.Add(TEXT("worn_there_and_back"), 4.4f, FAt(0.0, -450.0), FAt(0.0, 100.0), {FStand{FAt(20.0, -120.0), -90.0f}, Dark(-20.0, 140.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Movement, FAt(0.0, 420.0)}}, TEXT("Positive_Your_Wraithwalk_drifts_back_to_where_it_began_on"));
		To.Add(TEXT("worn_in_the_staff"), 5.4f, FAt(0.0, -350.0), FAt(0.0, 100.0), {Dark(0.0, 150.0, -90.0f), FStand{FAt(200.0, 240.0), -120.0f}},
			   {FAct{PressSeconds, ESlot::Special, FAt(0.0, 100.0)}, FAct{1.4f, ESlot::BasicAttack}, FAct{2.3f, ESlot::BasicAttack}, FAct{3.2f, ESlot::BasicAttack}},
			   TEXT("Positive_Your_Grave_Mouth_opens_in_your_staff_instead_of"));
		To.AddSizes(TEXT("grasping_dead"), 3.0f, ESlot::Support, FAt(0.0, -450.0), FAt(0.0, 0.0), FAt(0.0, 0.0));
		To.AddSizes(TEXT("bone_choir"), 3.0f, ESlot::Ultimate, FAt(0.0, -450.0), FAt(0.0, 0.0), FAt(0.0, 0.0));
	}

	void Sword(FScenes& To)
	{
		using EKind = FHappens::EKind;
		To.Add(TEXT("basic"), 2.8f, FAt(0.0, -130.0), FAt(0.0, 100.0), {Dark(0.0, 40.0, -90.0f)},
			   {FAct{0.2f, ESlot::BasicAttack}, FAct{0.9f, ESlot::BasicAttack}, FAct{1.6f, ESlot::BasicAttack}});
		// LONG ENOUGH TO SEE THEM DROP: it lasts 6 seconds.
		To.Add(TEXT("cold_blood"), 7.6f, FAt(0.0, -160.0), FAt(0.0, 100.0), {Dark(0.0, 60.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Support, FAt(0.0, 100.0)}, FAct{1.6f, ESlot::BasicAttack}, FAct{2.4f, ESlot::BasicAttack},
				FAct{3.6f, ESlot::None, FAt(0.0, -4000.0), 0.8f}});
		// ONE THAT DIES OF IT, for the breath.
		To.Add(TEXT("mercy_stroke"), 3.4f, FAt(0.0, -120.0), FAt(0.0, 100.0), {FStand{FAt(0.0, 60.0), -90.0f, 1.0f}, Dark(170.0, 120.0, 180.0f)},
			   {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 60.0)}});
		To.Add(TEXT("danse_macabre"), 5.6f, FAt(0.0, -200.0), FAt(0.0, 100.0),
			   {FStand{FAt(0.0, 160.0), -90.0f}, Dark(240.0, 40.0, 180.0f), FStand{FAt(-260.0, 60.0), 0.0f}, Dark(60.0, 380.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 160.0)}});
		To.Add(TEXT("pale_stride"), 3.0f, FAt(0.0, -450.0), FAt(0.0, 100.0), {Dark(0.0, 200.0, -90.0f)}, {FAct{PressSeconds, ESlot::Movement, FAt(0.0, 200.0)}});
		// AND AFTER A KILL it is ready again at once, which the pale edge says.
		To.Add(TEXT("pale_stride_kills"), 4.0f, FAt(0.0, -450.0), FAt(0.0, 100.0), {Weak(0.0, 0.0, -90.0f), Dark(260.0, 260.0, 180.0f)},
			   {FAct{PressSeconds, ESlot::Movement, FAt(0.0, 0.0)}, FAct{2.2f, ESlot::Movement, FAt(260.0, 260.0)}});
		// THE GRAVE FOLLOWS, SWALLOWS THE FIRST AND GOES ON TO THE NEXT.
		To.Add(TEXT("death_warrant"), 6.0f, FAt(0.0, -160.0), FAt(0.0, 100.0), {FStand{FAt(0.0, 20.0), -90.0f}, Dark(120.0, 330.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Special, FAt(0.0, 20.0)}, FAct{2.8f, ESlot::BasicAttack}})
			.Happens = {FHappens{2.6f, EKind::Weakened, 0}};
		// WITH A SKILL ENCHANTMENT WORN. The husk needs a moment to rise and to choose its enemy.
		To.Add(TEXT("worn_dealt_by_a_husk"), 4.4f, FAt(0.0, -350.0), FAt(0.0, 100.0), {Dark(0.0, 170.0, -90.0f)},
			   {FAct{2.0f, ESlot::Heavy, FAt(0.0, 170.0)}}, TEXT("Positive_Your_Mercy_Stroke_is_dealt_by_your_nearest_minio"))
			.HuskAt = FAt(0.0, 50.0);
		To.Add(TEXT("worn_a_husk_dances"), 6.4f, FAt(0.0, -200.0), FAt(0.0, 100.0),
			   {FStand{FAt(0.0, 160.0), -90.0f}, Dark(240.0, 40.0, 180.0f), FStand{FAt(-260.0, 60.0), 0.0f}},
			   {FAct{1.0f, ESlot::Ultimate, FAt(0.0, 160.0)}}, TEXT("Positive_Your_minions_dance_with_you_at_each_arrival_one"))
			.HuskAt = FAt(130.0, -200.0);
		To.Add(TEXT("worn_longer_blood"), 5.0f, FAt(0.0, -160.0), FAt(0.0, 100.0), {Weak(0.0, 40.0, -90.0f), Dark(180.0, 160.0, -120.0f)},
			   {FAct{PressSeconds, ESlot::Support, FAt(0.0, 100.0)}, FAct{1.6f, ESlot::BasicAttack}}, TEXT("Positive_While_Cold_Blood_lasts_your_kills_give_no_Fervou"));
		To.Add(TEXT("worn_change_places"), 3.0f, FAt(0.0, -350.0), FAt(0.0, 100.0), {Dark(0.0, 200.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Movement, FAt(0.0, 200.0)}}, TEXT("Positive_Your_Pale_Stride_swaps_places_with_its_target_c"));
		To.Add(TEXT("worn_four_warrants"), 4.6f, FAt(0.0, -450.0), FAt(0.0, 100.0),
			   {FStand{FAt(0.0, 60.0), -90.0f}, Dark(-200.0, 160.0, -45.0f), Dark(210.0, 130.0, -120.0f), FStand{FAt(40.0, 320.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Special, FAt(0.0, 60.0)}}, TEXT("Positive_Your_Death_Warrant_is_signed_on_every_enemy_with"));
		To.AddSizes(TEXT("mercy_stroke"), 2.8f, ESlot::Heavy, FAt(0.0, 0.0), FAt(0.0, 0.0), FAt(0.0, 190.0));
	}

	void Fist(FScenes& To)
	{
		using EKind = FHappens::EKind;
		To.Add(TEXT("basic"), 2.8f, FAt(0.0, -90.0), FAt(0.0, 100.0), {Dark(0.0, 30.0, -90.0f)},
			   {FAct{0.2f, ESlot::BasicAttack}, FAct{0.9f, ESlot::BasicAttack}, FAct{1.6f, ESlot::BasicAttack}});
		To.Add(TEXT("hemlock"), 7.4f, FAt(0.0, -90.0), FAt(0.0, 100.0), {Dark(-20.0, 30.0, -90.0f), FStand{FAt(60.0, 40.0), -110.0f}},
			   {FAct{PressSeconds, ESlot::Support, FAt(0.0, 100.0)}, FAct{1.8f, ESlot::BasicAttack}, FAct{2.6f, ESlot::BasicAttack},
				FAct{3.6f, ESlot::None, FAt(0.0, -4000.0), 0.8f}});
		// THE STALKS TURN WITH THE HANDS: it runs a curve with nobody near.
		To.Add(TEXT("hemlock_turning"), 6.0f, FAt(-200.0, -100.0), FAt(0.0, 200.0), {Dark(0.0, 700.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Support, FAt(0.0, 100.0)}, FAct{1.6f, ESlot::None, FAt(4000.0, 0.0), 0.6f}, FAct{2.2f, ESlot::None, FAt(3000.0, 3000.0), 0.5f},
				FAct{2.7f, ESlot::None, FAt(0.0, 4000.0), 0.5f}, FAct{3.2f, ESlot::None, FAt(-4000.0, 0.0), 0.8f}, FAct{4.0f, ESlot::None, FAt(0.0, -4000.0), 0.8f}});
		// ITS ENEMY WALKS FOR THE DROPS, and dies of the second blow while it bleeds.
		To.Add(TEXT("gravetouch"), 5.2f, FAt(0.0, -90.0), FAt(0.0, 100.0),
			   {FStand{FAt(0.0, 40.0), -90.0f}, Dark(170.0, 150.0, 180.0f), Dark(-190.0, 170.0, 0.0f), FStand{FAt(0.0, 330.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 40.0)}, FAct{1.6f, ESlot::None, FAt(0.0, -4000.0), 0.5f}, FAct{3.0f, ESlot::BasicAttack}})
			.Happens = {FHappens{2.8f, EKind::Weakened, 0}};
		To.Add(TEXT("quietus"), 5.0f, FAt(0.0, -90.0), FAt(0.0, 150.0),
			   {FStand{FAt(0.0, 30.0), -90.0f}, Dark(110.0, 40.0, -140.0f), FStand{FAt(-120.0, 90.0), -60.0f}, Dark(60.0, 330.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Support, FAt(0.0, 100.0)}, FAct{1.5f, ESlot::Special, FAt(0.0, 60.0)}, FAct{2.8f, ESlot::Ultimate, FAt(0.0, 30.0)}});
		To.Add(TEXT("severing_rush"), 4.0f, FAt(0.0, -560.0), FAt(0.0, 0.0),
			   {FStand{FAt(60.0, -220.0), -90.0f}, Dark(-70.0, 60.0, -90.0f), FStand{FAt(150.0, 260.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Movement, FAt(0.0, 640.0)}});
		To.Add(TEXT("nightshade"), 4.4f, FAt(0.0, -420.0), FAt(0.0, 100.0),
			   {FStand{FAt(0.0, 60.0), -90.0f}, Dark(130.0, 180.0, 180.0f), Dark(-260.0, 330.0, -45.0f)}, {FAct{PressSeconds, ESlot::Special, FAt(0.0, 130.0)}});
		// WITH A SKILL ENCHANTMENT WORN.
		To.Add(TEXT("worn_hemlock_on_one"), 7.4f, FAt(0.0, -330.0), FAt(0.0, 100.0), {Dark(0.0, 60.0, -90.0f), FStand{FAt(230.0, 160.0), 180.0f}},
			   {FAct{PressSeconds, ESlot::Support, FAt(0.0, 60.0)}, FAct{1.6f, ESlot::BasicAttack}, FAct{3.0f, ESlot::BasicAttack}},
			   TEXT("Positive_Hemlock_can_be_flicked_onto_an_enemy_within_8_me"));
		To.Add(TEXT("worn_same_wound"), 5.6f, FAt(0.0, -90.0), FAt(0.0, 100.0),
			   {FStand{FAt(0.0, 40.0), -90.0f}, Dark(170.0, 150.0, 180.0f), Dark(-190.0, 170.0, 0.0f), FStand{FAt(0.0, 330.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 40.0)}, FAct{2.4f, ESlot::BasicAttack}}, TEXT("Positive_Gravetouch_s_burst_opens_the_same_wound_on_every"))
			.Happens = {FHappens{2.2f, EKind::Weakened, 0}};
		To.Add(TEXT("worn_dust_runs"), 5.0f, FAt(0.0, -90.0), FAt(0.0, 150.0),
			   {FStand{FAt(0.0, 30.0), -90.0f}, Dark(150.0, 160.0, -140.0f), FStand{FAt(-160.0, 190.0), -60.0f}, Dark(30.0, 260.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Special, FAt(0.0, 170.0)}, FAct{2.2f, ESlot::Ultimate, FAt(0.0, 30.0)}}, TEXT("Positive_Quietus_s_strike_also_deals_the_enemy_you_strike"));
		To.Add(TEXT("worn_three_rushes"), 4.6f, FAt(-250.0, -350.0), FAt(0.0, 0.0),
			   {FStand{FAt(0.0, -260.0), -90.0f}, Dark(190.0, 20.0, -90.0f), FStand{FAt(-60.0, 200.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Movement, FAt(300.0, -120.0), 0.0f, 1.6f}}, TEXT("Positive_Hold_Severing_Rush_to_rush_3_times_in_a_row_eac"));
		To.Add(TEXT("worn_vial_hops_on"), 4.8f, FAt(0.0, -420.0), FAt(0.0, 100.0),
			   {FStand{FAt(0.0, -40.0), -90.0f}, Dark(250.0, 230.0, 180.0f), Dark(-60.0, 480.0, -90.0f)}, {FAct{PressSeconds, ESlot::Special, FAt(0.0, -40.0)}},
			   TEXT("Positive_Nightshade_s_vial_bounces_on_from_where_it_break"));
		To.AddSizes(TEXT("nightshade"), 3.0f, ESlot::Special, FAt(0.0, -450.0), FAt(0.0, 0.0), FAt(0.0, 0.0));
	}

	void Whip(FScenes& To)
	{
		using EKind = FHappens::EKind;
		To.Add(TEXT("basic"), 3.2f, FAt(0.0, -230.0), FAt(0.0, 100.0), {Dark(0.0, 40.0, -90.0f)},
			   {FAct{0.2f, ESlot::BasicAttack}, FAct{1.0f, ESlot::BasicAttack}, FAct{1.8f, ESlot::BasicAttack}});
		// IT TURNS AWAY BETWEEN THE BLOWS, so that the hand of bone in the left hand and the lash in the right are both seen from every side.
		To.Add(TEXT("death_grip"), 6.0f, FAt(0.0, -260.0), FAt(0.0, 100.0), {Dark(-10.0, 30.0, -90.0f), FStand{FAt(130.0, 60.0), -110.0f}},
			   {FAct{PressSeconds, ESlot::Support, FAt(0.0, 100.0)}, FAct{1.8f, ESlot::BasicAttack}, FAct{2.25f, ESlot::None, FAt(4000.0, -260.0), 0.35f},
				FAct{2.8f, ESlot::BasicAttack}, FAct{3.25f, ESlot::None, FAt(-4000.0, -260.0), 0.35f}, FAct{3.8f, ESlot::BasicAttack}});
		// WHAT HANGS FROM THE HAND TURNS WITH IT: it runs a curve with nobody near.
		To.Add(TEXT("death_grip_turning"), 6.0f, FAt(-200.0, -100.0), FAt(0.0, 200.0), {Dark(0.0, 700.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Support, FAt(0.0, 100.0)}, FAct{1.6f, ESlot::None, FAt(4000.0, 0.0), 0.6f}, FAct{2.2f, ESlot::None, FAt(3000.0, 3000.0), 0.5f},
				FAct{2.7f, ESlot::None, FAt(0.0, 4000.0), 0.5f}, FAct{3.2f, ESlot::None, FAt(-4000.0, 0.0), 0.8f}, FAct{4.0f, ESlot::None, FAt(0.0, -4000.0), 0.8f}});
		To.Add(TEXT("soul_lash"), 3.8f, FAt(0.0, -350.0), FAt(0.0, 100.0), {FStand{FAt(-60.0, -20.0), -90.0f}, Dark(70.0, 80.0, -90.0f), FStand{FAt(290.0, 60.0), 180.0f}},
			   {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 60.0)}});
		// THE USER TURNS AND RUNS as the noose shuts, which lies still.
		To.Add(TEXT("last_toll"), 5.0f, FAt(0.0, 0.0), FAt(0.0, 260.0),
			   {FStand{FAt(0.0, 420.0), -90.0f}, Dark(380.0, -160.0, 180.0f), FStand{FAt(-420.0, 160.0), 0.0f}, Dark(-220.0, -460.0, 90.0f), Weak(260.0, 330.0, -120.0f), Dark(80.0, 760.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 190.0)}, FAct{2.4f, ESlot::None, FAt(4000.0, 0.0), 0.6f}});
		To.Add(TEXT("soul_herd"), 4.0f, FAt(0.0, -560.0), FAt(0.0, 0.0),
			   {FStand{FAt(0.0, 420.0), -90.0f}, Dark(390.0, -40.0, 180.0f), FStand{FAt(-400.0, 130.0), 0.0f}, Dark(-230.0, -380.0, 60.0f)},
			   {FAct{PressSeconds, ESlot::Movement, FAt(0.0, 0.0)}});
		To.Add(TEXT("gallows_chain"), 4.2f, FAt(0.0, -520.0), FAt(0.0, 0.0), {Dark(0.0, 330.0, -90.0f), FStand{FAt(240.0, 200.0), 180.0f}},
			   {FAct{PressSeconds, ESlot::Special, FAt(0.0, 330.0)}});
		// WITH A SKILL ENCHANTMENT WORN. The wall is the arena's own.
		To.Add(TEXT("worn_grip_throws"), 5.0f, FAt(0.0, -200.0), FAt(0.0, 100.0), {Dark(0.0, 40.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Support, FAt(0.0, 100.0)}, FAct{1.8f, ESlot::BasicAttack}, FAct{2.8f, ESlot::BasicAttack}}, TEXT("Positive_While_Death_Grip_lasts_your_blows_throw_what_th"));
		To.Add(TEXT("worn_slides_there"), 3.6f, FAt(0.0, -400.0), FAt(0.0, 100.0), {FStand{FAt(-60.0, -160.0), -90.0f}, Dark(50.0, 60.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 60.0)}}, TEXT("Positive_Your_Soul_Lash_drags_you_to_the_farthest_enemy_i"));
		To.Add(TEXT("worn_rot_slaps_on"), 6.4f, FAt(0.0, -350.0), FAt(0.0, 100.0), {FStand{FAt(0.0, -140.0), -90.0f}, Dark(330.0, 60.0, 180.0f), FStand{FAt(-320.0, 80.0), 0.0f}},
			   {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 60.0)}, FAct{4.4f, ESlot::Heavy, FAt(0.0, 60.0)}}, TEXT("Positive_Your_Soul_Lash_tears_your_Necrosis_out_of_the_fi"));
		To.Add(TEXT("worn_grave_cold"), 6.0f, FAt(0.0, 0.0), FAt(0.0, 260.0),
			   {FStand{FAt(0.0, 420.0), -90.0f}, Dark(380.0, -160.0, 180.0f), FStand{FAt(-420.0, 160.0), 0.0f}},
			   {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 190.0)}, FAct{2.2f, ESlot::None, FAt(4000.0, 0.0), 0.8f}}, TEXT("Positive_Your_Last_Toll_leaves_a_patch_of_grave_cold_3_me"));
		To.Add(TEXT("worn_one_at_a_time"), 5.6f, FAt(0.0, 0.0), FAt(0.0, 260.0),
			   {FStand{FAt(0.0, 260.0), -90.0f}, Dark(380.0, -160.0, 180.0f), FStand{FAt(-480.0, 160.0), 0.0f}, Dark(-220.0, -560.0, 90.0f)},
			   {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 190.0)}}, TEXT("Positive_Your_Last_Toll_drags_the_enemies_it_catches_one"));
		To.Add(TEXT("worn_herd_from_the_start"), 4.0f, FAt(0.0, -460.0), FAt(0.0, 100.0),
			   {FStand{FAt(200.0, -560.0), 160.0f}, Dark(-220.0, -330.0, -45.0f), FStand{FAt(0.0, 480.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Movement, FAt(0.0, 160.0)}}, TEXT("Positive_Your_Soul_Herd_drags_every_enemy_within_6_meters"));
		To.Add(TEXT("worn_over_all_heads"), 4.2f, FAt(0.0, -520.0), FAt(0.0, 0.0), {Dark(-20.0, -160.0, -90.0f), FStand{FAt(20.0, 60.0), -90.0f}, Dark(0.0, 420.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Special, FAt(0.0, 420.0)}}, TEXT("Positive_Your_Gallows_Chain_hooks_the_farthest_enemy_with"));
		To.Add(TEXT("worn_swung_round"), 4.0f, FAt(0.0, 0.0), FAt(0.0, 260.0),
			   {FStand{FAt(0.0, 420.0), -90.0f}, Dark(380.0, -160.0, 180.0f), FStand{FAt(-420.0, 160.0), 0.0f}, Dark(-120.0, -430.0, 90.0f)},
			   {FAct{PressSeconds, ESlot::Special, FAt(0.0, 190.0)}}, TEXT("Positive_Your_Gallows_Chain_is_swung_once_around_you_inst"));
		// WHAT THE TWO DEAREST COST: as many as are ever drawn with a rope or a hook of their own.
		To.Add(TEXT("last_toll_twelve"), 3.0f, FAt(0.0, 0.0), FAt(0.0, 260.0),
			   {FStand{FAt(0.0, 420.0), -90.0f}, Dark(210.0, 364.0, -120.0f), FStand{FAt(364.0, 210.0), -150.0f}, Dark(420.0, 0.0, 180.0f),
				FStand{FAt(364.0, -210.0), 150.0f}, Dark(210.0, -364.0, 120.0f), FStand{FAt(0.0, -420.0), 90.0f}, Dark(-210.0, -364.0, 60.0f),
				FStand{FAt(-364.0, -210.0), 30.0f}, Dark(-420.0, 0.0, 0.0f), FStand{FAt(-364.0, 210.0), -30.0f}, Dark(-210.0, 364.0, -60.0f)},
			   {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 190.0)}}, TEXT("Positive_Your_Last_Toll_drags_the_enemies_it_catches_one"));
		To.Add(TEXT("last_toll_shuts_on_twelve"), 3.0f, FAt(0.0, 0.0), FAt(0.0, 260.0),
			   {FStand{FAt(0.0, 420.0), -90.0f}, Dark(210.0, 364.0, -120.0f), FStand{FAt(364.0, 210.0), -150.0f}, Dark(420.0, 0.0, 180.0f),
				FStand{FAt(364.0, -210.0), 150.0f}, Dark(210.0, -364.0, 120.0f), FStand{FAt(0.0, -420.0), 90.0f}, Dark(-210.0, -364.0, 60.0f),
				FStand{FAt(-364.0, -210.0), 30.0f}, Dark(-420.0, 0.0, 0.0f), FStand{FAt(-364.0, 210.0), -30.0f}, Dark(-210.0, 364.0, -60.0f)},
			   {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 190.0)}});
		To.Add(TEXT("soul_herd_twelve"), 3.0f, FAt(0.0, -560.0), FAt(0.0, 0.0),
			   {FStand{FAt(0.0, 420.0), -90.0f}, Dark(210.0, 364.0, -120.0f), FStand{FAt(364.0, 210.0), -150.0f}, Dark(420.0, 0.0, 180.0f),
				FStand{FAt(364.0, -210.0), 150.0f}, Dark(210.0, -364.0, 120.0f), FStand{FAt(0.0, -420.0), 90.0f}, Dark(-210.0, -364.0, 60.0f),
				FStand{FAt(-364.0, -210.0), 30.0f}, Dark(-420.0, 0.0, 0.0f), FStand{FAt(-364.0, 210.0), -30.0f}, Dark(-210.0, 364.0, -60.0f)},
			   {FAct{PressSeconds, ESlot::Movement, FAt(0.0, 0.0)}});
		To.AddSizes(TEXT("soul_lash"), 2.8f, ESlot::Heavy, FAt(0.0, 0.0), FAt(0.0, 0.0), FAt(0.0, 190.0));
		To.AddSizes(TEXT("last_toll"), 3.0f, ESlot::Ultimate, FAt(0.0, 0.0), FAt(0.0, 0.0), FAt(0.0, 190.0));
	}

	void Spear(FScenes& To)
	{
		To.Add(TEXT("basic"), 2.8f, FAt(0.0, -160.0), FAt(0.0, 100.0), {Dark(0.0, 60.0, -90.0f)},
			   {FAct{0.2f, ESlot::BasicAttack}, FAct{0.9f, ESlot::BasicAttack}, FAct{1.6f, ESlot::BasicAttack}});
		// THREE METRES FARTHER THAN IT STANDS, and it turns with the spear between the blows.
		To.Add(TEXT("grim_reach"), 7.0f, FAt(0.0, -400.0), FAt(0.0, 100.0), {Dark(-10.0, 60.0, -90.0f), FStand{FAt(90.0, 90.0), -110.0f}},
			   {FAct{PressSeconds, ESlot::Support, FAt(0.0, 100.0)}, FAct{1.6f, ESlot::BasicAttack}, FAct{2.4f, ESlot::BasicAttack},
				FAct{3.2f, ESlot::None, FAt(4000.0, -400.0), 0.6f}, FAct{3.8f, ESlot::None, FAt(0.0, 4000.0), 0.5f}, FAct{4.3f, ESlot::None, FAt(-4000.0, 0.0), 0.8f}});
		To.Add(TEXT("reaping_arc"), 4.2f, FAt(0.0, -420.0), FAt(0.0, 100.0),
			   {FStand{FAt(-420.0, -160.0), 30.0f}, Dark(-150.0, 60.0, -90.0f), FStand{FAt(60.0, 220.0), -90.0f}, Dark(330.0, 60.0, -140.0f)},
			   {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 200.0)}});
		To.Add(TEXT("pale_rider"), 4.6f, FAt(0.0, -700.0), FAt(0.0, 0.0),
			   {FStand{FAt(60.0, -300.0), -90.0f}, Dark(-90.0, 20.0, -90.0f), Weak(30.0, 260.0, -90.0f), Dark(300.0, 420.0, 180.0f)},
			   {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 700.0)}});
		To.Add(TEXT("pale_vault"), 4.6f, FAt(0.0, -560.0), FAt(0.0, 100.0),
			   {FStand{FAt(0.0, 260.0), -90.0f}, Dark(220.0, 60.0, 180.0f), FStand{FAt(-230.0, 40.0), 0.0f}}, {FAct{PressSeconds, ESlot::Movement, FAt(0.0, 80.0)}});
		To.Add(TEXT("soul_lance"), 3.6f, FAt(0.0, -560.0), FAt(0.0, 0.0),
			   {FStand{FAt(20.0, -200.0), -90.0f}, Dark(-30.0, 30.0, -90.0f), FStand{FAt(40.0, 260.0), -90.0f}, Dark(-10.0, 480.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Special, FAt(0.0, 500.0)}});
		// WITH A SKILL ENCHANTMENT WORN. THE FIRST LASTS TEN SECONDS before its enchantment begins.
		To.Add(TEXT("worn_grip_slides_back"), 14.0f, FAt(0.0, -160.0), FAt(0.0, 100.0), {Dark(0.0, 40.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Support, FAt(0.0, 100.0)}, FAct{11.0f, ESlot::BasicAttack}, FAct{11.5f, ESlot::BasicAttack}, FAct{12.0f, ESlot::BasicAttack},
				FAct{12.6f, ESlot::None, FAt(4000.0, 0.0), 0.8f}},
			   TEXT("Positive_When_Grim_Reach_ends_your_grip_slides_back_for"));
		// THE WHOLE 17 METERS ARE SEEN: the camera stands as far away as the wheel allows, and looks at the middle of the line.
		FTake& Line = To.Add(TEXT("worn_cleaves_a_line"), 4.4f, FAt(0.0, -700.0), FAt(0.0, 100.0),
			   {FStand{FAt(-60.0, -300.0), -90.0f}, Dark(40.0, 200.0, -90.0f), FStand{FAt(-20.0, 600.0), -90.0f}}, {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 200.0)}},
			   TEXT("Positive_Your_Reaping_Arc_also_cleaves_a_line_17_meters_s"));
		Line.CameraCm = 1200.0f;
		Line.CameraBeside = FAt(0.0, 650.0);
		To.Add(TEXT("worn_full_circle"), 5.0f, FAt(0.0, -700.0), FAt(0.0, 100.0),
			   {FStand{FAt(0.0, 420.0), -90.0f}, Dark(430.0, 60.0, 180.0f), FStand{FAt(-420.0, 160.0), 0.0f}, Dark(-120.0, -400.0, 90.0f)},
			   {FAct{PressSeconds, ESlot::Movement, FAt(0.0, 100.0)}, FAct{1.1f, ESlot::Heavy, FAt(0.0, 300.0)}}, TEXT("Positive_Your_Reaping_Arc_sweeps_a_full_circle_when_you_u"));
		To.Add(TEXT("worn_butt"), 4.0f, FAt(0.0, -200.0), FAt(0.0, 100.0), {FStand{FAt(0.0, 160.0), -90.0f}, Dark(20.0, -340.0, 90.0f)},
			   {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 200.0)}}, TEXT("Positive_Your_Reaping_Arc_also_drives_the_spear_s_butt_be"));
		To.Add(TEXT("worn_vaults_over"), 4.0f, FAt(0.0, -460.0), FAt(0.0, 100.0), {FStand{FAt(0.0, 40.0), -90.0f}, Dark(230.0, 160.0, 180.0f)},
			   {FAct{PressSeconds, ESlot::Movement, FAt(0.0, 40.0)}}, TEXT("Positive_Aim_your_Pale_Vault_at_an_enemy_within_10_meters"));
		To.Add(TEXT("worn_fissure"), 4.4f, FAt(0.0, -760.0), FAt(0.0, 100.0), {FStand{FAt(0.0, -40.0), -90.0f}, Dark(-30.0, 300.0, -90.0f), FStand{FAt(40.0, 560.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Movement, FAt(0.0, -220.0)}}, TEXT("Positive_Your_Pale_Vault_drives_a_fissure_8_meters_on_in"));
		To.Add(TEXT("worn_lance_stands"), 6.0f, FAt(0.0, -700.0), FAt(0.0, 100.0), {FStand{FAt(20.0, -200.0), -90.0f}, Dark(-20.0, 260.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Special, FAt(0.0, 500.0)}, FAct{3.4f, ESlot::Special, FAt(0.0, 500.0)}}, TEXT("Positive_Your_Soul_Lance_stays_in_the_ground_where_it_sto"));
		To.Add(TEXT("worn_longer_ride"), 5.4f, FAt(0.0, -900.0), FAt(0.0, 0.0), {Weak(0.0, -500.0, -90.0f), Weak(60.0, -150.0, -90.0f), Weak(-50.0, 200.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 900.0)}}, TEXT("Positive_Each_enemy_your_Pale_Rider_kills_adds_2_meters_t"));
		To.AddSizes(TEXT("pale_vault"), 3.0f, ESlot::Movement, FAt(0.0, -560.0), FAt(0.0, 0.0), FAt(0.0, 0.0));
		To.AddSizes(TEXT("reaping_arc"), 3.0f, ESlot::Heavy, FAt(0.0, 0.0), FAt(0.0, 0.0), FAt(0.0, 190.0));
	}

	void Crossbow(FScenes& To)
	{
		To.Add(TEXT("basic"), 2.8f, FAt(0.0, -460.0), FAt(0.0, 100.0), {Dark(0.0, 160.0, -90.0f)},
			   {FAct{0.2f, ESlot::BasicAttack}, FAct{0.9f, ESlot::BasicAttack}, FAct{1.6f, ESlot::BasicAttack}});
		To.Add(TEXT("carrion_crows"), 9.6f, FAt(0.0, -200.0), FAt(0.0, 100.0), {Dark(0.0, 260.0, -90.0f), FStand{FAt(300.0, 60.0), 180.0f}},
			   {FAct{PressSeconds, ESlot::Support, FAt(0.0, 100.0)}, FAct{1.4f, ESlot::BasicAttack}, FAct{2.0f, ESlot::BasicAttack}, FAct{2.6f, ESlot::BasicAttack},
				FAct{3.2f, ESlot::BasicAttack}, FAct{4.0f, ESlot::None, FAt(4000.0, 0.0), 0.8f}, FAct{4.9f, ESlot::None, FAt(-4000.0, 0.0), 0.8f}});
		// FOUR NAILS IN ONE, and long enough to see them fall: they last four seconds.
		To.Add(TEXT("coffin_nail"), 11.0f, FAt(0.0, -460.0), FAt(0.0, 100.0), {FStand{FAt(0.0, 60.0), -90.0f}, Dark(220.0, 200.0, 180.0f)},
			   {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 60.0)}, FAct{2.2f, ESlot::Heavy, FAt(0.0, 60.0)}, FAct{4.1f, ESlot::Heavy, FAt(0.0, 60.0)}, FAct{6.0f, ESlot::Heavy, FAt(0.0, 60.0)}});
		// THE USER TURNS AND RUNS AS THE LAST GO OUT: the candles stay.
		To.Add(TEXT("none_spared"), 5.0f, FAt(0.0, -100.0), FAt(0.0, 200.0),
			   {FStand{FAt(0.0, 420.0), -90.0f}, Dark(420.0, 160.0, 180.0f), FStand{FAt(-420.0, 160.0), 0.0f}, Dark(200.0, 560.0, -110.0f), FStand{FAt(-230.0, 480.0), -70.0f}},
			   {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 300.0)}, FAct{2.6f, ESlot::None, FAt(4000.0, 0.0), 0.7f}});
		// ALL THREE LEAPS GO AWAY FROM THE WALLS that would hide the player.
		To.Add(TEXT("parting_shot"), 4.6f, FAt(-100.0, -200.0), FAt(0.0, 100.0), {FStand{FAt(0.0, 330.0), -90.0f}, Dark(360.0, 500.0, 180.0f)},
			   {FAct{PressSeconds, ESlot::Movement, FAt(420.0, 0.0)}});
		// IT STANDS FIVE SECONDS and then crumbles.
		To.Add(TEXT("effigy"), 8.4f, FAt(0.0, -460.0), FAt(0.0, 100.0), {FStand{FAt(0.0, 420.0), -90.0f}, Dark(360.0, 160.0, 180.0f)}, {FAct{PressSeconds, ESlot::Special, FAt(0.0, 0.0)}});
		// WITH A SKILL ENCHANTMENT WORN.
		To.Add(TEXT("worn_flock_strikes"), 10.4f, FAt(0.0, 0.0), FAt(0.0, 200.0), {FStand{FAt(0.0, 400.0), -90.0f}, Dark(380.0, -120.0, 180.0f), FStand{FAt(-400.0, 60.0), 0.0f}},
			   {FAct{PressSeconds, ESlot::Support, FAt(0.0, 100.0)}}, TEXT("Positive_When_Carrion_Crows_ends_the_flock_strikes_every"));
		To.Add(TEXT("worn_nails_a_line"), 6.4f, FAt(0.0, -560.0), FAt(0.0, 100.0), {FStand{FAt(0.0, -160.0), -90.0f}, Dark(20.0, 120.0, -90.0f), FStand{FAt(-10.0, 400.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 400.0)}}, TEXT("Positive_Your_Coffin_Nail_passes_through_every_enemy_in_i"));
		To.Add(TEXT("worn_bolts_pass_through"), 4.2f, FAt(0.0, -400.0), FAt(0.0, 100.0),
			   {FStand{FAt(0.0, -60.0), -90.0f}, Dark(40.0, 220.0, -90.0f), FStand{FAt(-60.0, 480.0), -90.0f}, Dark(340.0, 240.0, 180.0f)}, {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 300.0)}},
			   TEXT("Positive_None_Spared_s_bolts_pass_through_every_enemy_bet"));
		To.Add(TEXT("worn_one_more_each"), 5.0f, FAt(0.0, -300.0), FAt(0.0, 100.0),
			   {Weak(0.0, 200.0, -90.0f), Weak(260.0, 160.0, 180.0f), Weak(-260.0, 160.0, 0.0f), Dark(60.0, 460.0, -90.0f)}, {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 300.0)}},
			   TEXT("Positive_Every_enemy_None_Spared_kills_adds_1_bolt_to_the"));
		To.Add(TEXT("worn_more_bolts"), 4.6f, FAt(-100.0, -200.0), FAt(0.0, 100.0),
			   {FStand{FAt(0.0, 330.0), -90.0f}, Dark(300.0, 420.0, 180.0f), FStand{FAt(-420.0, 420.0), 0.0f}, Dark(-560.0, 330.0, -45.0f)}, {FAct{PressSeconds, ESlot::Movement, FAt(380.0, -200.0)}},
			   TEXT("Positive_Parting_Shot_looses_a_bolt_at_2_4_more_of_the_ne"));
		To.Add(TEXT("worn_backward"), 4.2f, FAt(0.0, 320.0), FAt(0.0, 500.0), {FStand{FAt(0.0, 580.0), -90.0f}, Dark(280.0, 650.0, 180.0f)},
			   {FAct{PressSeconds, ESlot::Movement, FAt(0.0, 620.0)}}, TEXT("Positive_Parting_Shot_leaps_backward_away_from_where_you"));
		To.Add(TEXT("worn_effigy_shoots"), 7.4f, FAt(0.0, -460.0), FAt(0.0, 100.0), {FStand{FAt(0.0, 460.0), -90.0f}, Dark(400.0, 260.0, 180.0f)},
			   {FAct{PressSeconds, ESlot::Special, FAt(0.0, 0.0)}}, TEXT("Positive_Your_Effigy_looses_a_bolt_at_the_nearest_enemy_w"));
	}

	TArray<FTake> Takes(const FString& Weapon)
	{
		FScenes Scenes;
		if (Weapon == TEXT("Dagger"))
		{
			Dagger(Scenes);
		}
		else if (Weapon == TEXT("Greataxe"))
		{
			Greataxe(Scenes);
		}
		else if (Weapon == TEXT("Greatsword"))
		{
			Greatsword(Scenes);
		}
		else if (Weapon == TEXT("Wand"))
		{
			Wand(Scenes);
		}
		else if (Weapon == TEXT("Staff"))
		{
			Staff(Scenes);
		}
		else if (Weapon == TEXT("Sword"))
		{
			Sword(Scenes);
		}
		else if (Weapon == TEXT("Fist"))
		{
			Fist(Scenes);
		}
		else if (Weapon == TEXT("Whip"))
		{
			Whip(Scenes);
		}
		else if (Weapon == TEXT("Spear"))
		{
			Spear(Scenes);
		}
		else if (Weapon == TEXT("Crossbow"))
		{
			Crossbow(Scenes);
		}
		else
		{
			return Scenes.All;
		}
		Scenes.AddDevices();
		Scenes.AddAura();
		Scenes.AddWalking();
		return MoveTemp(Scenes.All);
	}
	const FTakesOf Death(TEXT("Death"), &Takes);
}

#endif // !UE_BUILD_SHIPPING
