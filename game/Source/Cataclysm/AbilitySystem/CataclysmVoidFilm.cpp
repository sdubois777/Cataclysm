// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmSkillFilm.h"

#if !UE_BUILD_SHIPPING

#include "Character/CataclysmLegionaryCharacter.h"

/** The Void's scenes for the film of the skills, `-CataclysmSkillFilmType=Void`. RIGHT IN THE PICTURE IS +Y. */
namespace CataclysmVoidFilm
{
	using namespace CataclysmSkillFilm;
	using ESlot = ECataclysmAbilitySlot;
	using FAt = FVector2D;
	using FStands = std::initializer_list<FStand>;
	using FActs = std::initializer_list<FAct>;

	/** A dark body beside the Imp's pale one: black slime has to be read on both. */
	UClass* Soldier()
	{
		return ACataclysmLegionaryCharacter::StaticClass();
	}
	FStand Dark(double X, double Y, float Yaw)
	{
		return FStand{FAt(X, Y), Yaw, 0.0f, &Soldier};
	}
	/** One that a blow leaves near its death or kills. */
	FStand Weak(double X, double Y, float Yaw, float Health)
	{
		return FStand{FAt(X, Y), Yaw, Health};
	}

	struct FScenes
	{
		TArray<FTake> All;

		void Add(const TCHAR* Name, float Seconds, FAt PlayerAt, FAt WarningAt, FStands Enemies, FActs Acts, const TCHAR* Wears = nullptr)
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
		}

		/** At 100, 150 and 200 percent area of effect, with the skill's reach as a ring round `Ring` and an enemy just inside it. */
		void AddSizes(const TCHAR* What, float Seconds, ESlot Slot, FAt PlayerAt, FAt Ring, FAt Aim, double Inside)
		{
			FTake Take;
			Take.Seconds = Seconds;
			Take.PlayerAt = PlayerAt;
			Take.RingOf = Slot;
			Take.RingAt = Ring;
			Take.bStartsEmpty = true;
			AddAtThreeSizes(All, What, Take, {FStand{Ring + FAt(0.0, Inside), -90.0f}}, {FAct{PressSeconds, Slot, Aim}});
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
				// WITHIN 1.5 M OF IT, the Fist's reach: a gadget does not act on one beyond.
				Add(Device.Name, 4.8f, FAt(0.0, 0.0), FAt(0.0, 200.0), {FStand{FAt(90.0, 150.0), 180.0f}, Dark(-80.0, 200.0, 0.0f)},
					{FAct{PressSeconds, Device.Slot, FAt(0.0, 100.0)}, FAct{0.8f, ESlot::None, FAt(0.0, -4000.0), 0.8f}}, Device.Wears);
			}
		}

		/** The aura, which every weapon has, with two that die in it. Its key again at the end, so that it does not burn on in the next scene. */
		void AddAura()
		{
			Add(TEXT("feeding_dark"), 5.6f, FAt(0.0, -160.0), FAt(0.0, 200.0),
				{Weak(20.0, -40.0, -90.0f, 1.0f), Dark(-220.0, 160.0, 0.0f), Weak(60.0, 330.0, -90.0f, 1.0f), Dark(240.0, 260.0, 180.0f)},
				{FAct{PressSeconds, ESlot::Aura, FAt(0.0, 100.0)}, FAct{1.5f, ESlot::BasicAttack}, FAct{2.2f, ESlot::None, FAt(0.0, 4000.0), 0.7f},
				 FAct{3.2f, ESlot::BasicAttack}, FAct{5.3f, ESlot::Aura, FAt(0.0, 100.0)}});
		}

		/** WHAT FEEDING DARK IS SEEN AS, in under eight seconds: the bare floor, standing and turning once, running a curve, one kill, then five in one blow of Crack
		 * Together; and more dying at once under Many Arms than the jaws can take. For the Whip. */
		void AddAuraSwims()
		{
			// THE KEY AGAIN AT THE END: each scene is played more than once, and the aura would still be on.
			Add(TEXT("feeding_dark_swims"), 9.0f, FAt(-50.0, -450.0), FAt(350.0, 100.0),
				{Weak(450.0, 60.0, -90.0f, 1.0f), FStand{FAt(310.0, 160.0), -90.0f}, FStand{FAt(420.0, 230.0), -90.0f}, FStand{FAt(260.0, 340.0), -90.0f},
				 FStand{FAt(380.0, 390.0), -90.0f}, FStand{FAt(500.0, 420.0), -90.0f}},
				{FAct{0.45f, ESlot::Aura, FAt(-50.0, 0.0)}, FAct{2.8f, ESlot::None, FAt(4000.0, -450.0), 0.6f}, FAct{3.4f, ESlot::None, FAt(4000.0, 3510.0), 0.6f},
				 FAct{4.0f, ESlot::None, FAt(360.0, 4000.0), 0.6f}, FAct{5.0f, ESlot::BasicAttack}, FAct{6.3f, ESlot::Heavy, FAt(360.0, 390.0)},
				 FAct{8.7f, ESlot::Aura, FAt(360.0, 390.0)}});
			All.Last().Happens.Add({0.75f, FHappens::EKind::TurnsOnce, INDEX_NONE, 2.0f});
			// NOT BEFORE, or the blow that kills the first would take some of them with it.
			for (int32 Index = 1; Index < 6; ++Index)
			{
				All.Last().Happens.Add({5.8f, FHappens::EKind::Weakened, Index});
			}
			const FStands Six = {Weak(0.0, 330.0, -90.0f, 1.0f), Weak(300.0, 130.0, 180.0f, 1.0f), Weak(250.0, -260.0, 135.0f, 1.0f),
										Weak(-60.0, -380.0, 90.0f, 1.0f), Weak(-300.0, -60.0, 0.0f, 1.0f), Weak(-250.0, 270.0, -45.0f, 1.0f)};
			Add(TEXT("feeding_dark_many"), 6.2f, FAt(0.0, 0.0), FAt(0.0, 200.0), Six,
				{FAct{PressSeconds, ESlot::Aura, FAt(0.0, 330.0)}, FAct{1.2f, ESlot::Ultimate, FAt(0.0, 330.0)}, FAct{5.4f, ESlot::Aura, FAt(0.0, 330.0)}});
			// FOR ITS TIMES (`-CataclysmSkillFilmCost`): the body alone, and the same six killed without the aura.
			Add(TEXT("feeding_dark_quiet"), 4.0f, FAt(0.0, 0.0), FAt(0.0, 200.0), {}, {FAct{PressSeconds, ESlot::Aura, FAt(0.0, 330.0)}});
			Add(TEXT("feeding_dark_without"), 6.2f, FAt(0.0, 0.0), FAt(0.0, 200.0), Six, {FAct{1.2f, ESlot::Ultimate, FAt(0.0, 330.0)}});
		}

		/** And with each of its two skill enchantments: a first bite at half health, and a Support skill that lasts longer for each death. */
		void AddAuraWorn()
		{
			Add(TEXT("worn_feeding_half"), 4.0f, FAt(0.0, -160.0), FAt(0.0, 200.0), {Weak(20.0, -40.0, -90.0f, 2000.0f), Dark(-220.0, 160.0, 0.0f)},
				{FAct{PressSeconds, ESlot::Aura, FAt(0.0, 100.0)}, FAct{1.5f, ESlot::BasicAttack}, FAct{3.7f, ESlot::Aura, FAt(0.0, 100.0)}},
				TEXT("Positive_The_first_time_an_enemy_within_Feeding_Dark_fall"));
			All.Last().Happens.Add({1.4f, FHappens::EKind::HasLeft, 0, 0.51f});
			Add(TEXT("worn_feeding_support"), 5.0f, FAt(0.0, -160.0), FAt(0.0, 200.0), {Weak(20.0, -40.0, -90.0f, 1.0f), Dark(-220.0, 160.0, 0.0f)},
				{FAct{PressSeconds, ESlot::Aura, FAt(0.0, 100.0)}, FAct{1.0f, ESlot::Support, FAt(0.0, 100.0)}, FAct{2.4f, ESlot::BasicAttack},
				 FAct{4.7f, ESlot::Aura, FAt(0.0, 100.0)}},
				TEXT("Positive_Each_death_within_Feeding_Dark_also_makes_your_r"));
		}

		/** The user runs a curve round two enemies and uses one skill on them, or strikes again every so many seconds. */
		void AddRun(const TCHAR* Name, float Seconds, ESlot Slot, float AgainSeconds = 0.0f)
		{
			Add(Name, Seconds, FAt(-420.0, -420.0), FAt(0.0, 100.0), {FStand{FAt(-60.0, 60.0), -90.0f}, Dark(110.0, 170.0, -90.0f)},
				{FAct{0.05f, ESlot::None, FAt(4000.0, -420.0), 1.0f}, FAct{1.05f, ESlot::None, FAt(4000.0, 3600.0), 0.8f}, FAct{1.85f, ESlot::None, FAt(380.0, 4000.0), 0.9f},
				 FAct{0.6f, Slot, FAt(0.0, 110.0)}});
			for (float At = 0.6f + AgainSeconds; AgainSeconds > 0.0f && At < Seconds - 0.8f; At += AgainSeconds)
			{
				All.Last().Acts.Add(FAct{At, Slot, FAt(0.0, 110.0)});
			}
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

	void Fist(FScenes& To)
	{
		To.Add(TEXT("basic"), 2.8f, FAt(0.0, -110.0), FAt(0.0, 100.0), {Dark(0.0, 20.0, -90.0f)},
			   {FAct{0.2f, ESlot::BasicAttack}, FAct{0.9f, ESlot::BasicAttack}, FAct{1.6f, ESlot::BasicAttack}});
		// FROM NEARLY ITS WHOLE REACH, so that the way it is dragged is seen.
		To.Add(TEXT("beckon"), 3.4f, FAt(0.0, -220.0), FAt(0.0, 150.0), {Dark(0.0, 240.0, -90.0f), FStand{FAt(200.0, 260.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 240.0)}});
		To.Add(TEXT("rip_away"), 2.6f, FAt(0.0, -80.0), FAt(0.0, 100.0), {FStand{FAt(0.0, 80.0), -90.0f}, Dark(180.0, 160.0, 180.0f)},
			   {FAct{PressSeconds, ESlot::Special, FAt(0.0, 80.0)}});
		// ONE OF THEM IS LEFT NEARLY DEAD BY THE BLOW, and what is in the hands takes it.
		To.Add(TEXT("appetite"), 5.0f, FAt(0.0, -110.0), FAt(0.0, 100.0), {Weak(0.0, 20.0, -90.0f, 60.0f), Dark(150.0, 150.0, 180.0f)},
			   {FAct{PressSeconds, ESlot::Support, FAt(0.0, 100.0)}, FAct{1.4f, ESlot::BasicAttack}, FAct{2.0f, ESlot::BasicAttack},
				FAct{2.6f, ESlot::BasicAttack}, FAct{3.2f, ESlot::BasicAttack}, FAct{3.8f, ESlot::BasicAttack}});
		To.Add(TEXT("pounce"), 3.6f, FAt(0.0, -450.0), FAt(0.0, 100.0),
			   {FStand{FAt(150.0, 90.0), 180.0f}, Dark(-150.0, 140.0, 0.0f), FStand{FAt(60.0, 230.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Movement, FAt(0.0, 60.0)}});
		To.Add(TEXT("swallow"), 3.0f, FAt(0.0, -80.0), FAt(0.0, 100.0), {Weak(0.0, 90.0, -90.0f, 1.0f), Dark(200.0, 180.0, 180.0f)},
			   {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 90.0)}});
		To.Add(TEXT("swallow_lives"), 3.0f, FAt(0.0, -80.0), FAt(0.0, 100.0), {Dark(0.0, 90.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 90.0)}});
		// WITH A SKILL ENCHANTMENT WORN.
		To.Add(TEXT("worn_beckon_drags"), 4.6f, FAt(0.0, -220.0), FAt(0.0, 150.0), {Dark(0.0, 160.0, -90.0f), FStand{FAt(230.0, 200.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Heavy, FAt(230.0, 200.0)}, FAct{2.2f, ESlot::Heavy, FAt(0.0, 160.0)}},
			   TEXT("Positive_Beckon_also_drags_every_splintered_enemy_within"));
		To.Add(TEXT("worn_beckon_throws"), 3.4f, FAt(0.0, -200.0), FAt(0.0, 150.0), {Dark(0.0, -70.0, -90.0f), FStand{FAt(20.0, 280.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 260.0)}}, TEXT("Positive_Used_on_an_enemy_within_2_meters_of_you_Beckon"));
		To.Add(TEXT("worn_rip_away"), 5.0f, FAt(0.0, -80.0), FAt(0.0, 100.0), {FStand{FAt(0.0, 80.0), -90.0f}, Dark(180.0, 160.0, 180.0f)},
			   {FAct{PressSeconds, ESlot::Special, FAt(0.0, 80.0)}}, TEXT("Positive_Rip_Away_tears_out_an_eye_the_enemy_goes_mad_fo"));
		To.Add(TEXT("worn_appetite"), 4.0f, FAt(0.0, -110.0), FAt(0.0, 100.0), {Weak(0.0, 20.0, -90.0f, 60.0f), Dark(220.0, 130.0, 180.0f)},
			   {FAct{PressSeconds, ESlot::Support, FAt(0.0, 100.0)}, FAct{1.4f, ESlot::BasicAttack}, FAct{2.0f, ESlot::BasicAttack}, FAct{2.6f, ESlot::BasicAttack}},
			   TEXT("Positive_When_Appetite_kills_an_enemy_the_health_it_stil"));
		To.Add(TEXT("worn_pounce"), 5.0f, FAt(0.0, -450.0), FAt(0.0, 100.0),
			   {FStand{FAt(0.0, -60.0), -90.0f}, Dark(330.0, 230.0, 180.0f), FStand{FAt(-120.0, 560.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Movement, FAt(0.0, -80.0)}}, TEXT("Positive_After_landing_Pounce_leaps_on_to_the_nearest_en"));
		To.Add(TEXT("worn_swallow_reaches"), 3.4f, FAt(0.0, -420.0), FAt(0.0, 100.0), {Dark(0.0, 260.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 260.0)}}, TEXT("Positive_Swallow_reaches_up_to_8_meters_the_enemy_is_dra"));
		To.Add(TEXT("worn_swallow_frightens"), 4.0f, FAt(0.0, -80.0), FAt(0.0, 100.0),
			   {Weak(0.0, 90.0, -90.0f, 1.0f), Dark(220.0, 200.0, 180.0f), FStand{FAt(-240.0, 180.0), 0.0f}},
			   {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 90.0)}}, TEXT("Positive_When_Swallow_kills_every_other_enemy_within_8_m"));
		To.AddSizes(TEXT("pounce"), 2.4f, ESlot::Movement, FAt(0.0, -450.0), FAt(0.0, 60.0), FAt(0.0, 60.0), 190.0);
	}

	void Whip(FScenes& To)
	{
		To.Add(TEXT("basic"), 2.8f, FAt(0.0, -200.0), FAt(0.0, 100.0), {Dark(0.0, 50.0, -90.0f)},
			   {FAct{0.2f, ESlot::BasicAttack}, FAct{0.9f, ESlot::BasicAttack}, FAct{1.6f, ESlot::BasicAttack}});
		To.Add(TEXT("crack_together"), 3.4f, FAt(0.0, -240.0), FAt(0.0, 150.0),
			   {FStand{FAt(-50.0, -20.0), -90.0f}, Dark(70.0, 80.0, -90.0f), FStand{FAt(-20.0, 230.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 200.0)}});
		To.Add(TEXT("snatch"), 3.8f, FAt(0.0, -520.0), FAt(0.0, 100.0),
			   {FStand{FAt(230.0, 80.0), 180.0f}, Dark(-220.0, 130.0, 0.0f), FStand{FAt(40.0, 330.0), -90.0f}, Dark(-60.0, -130.0, 90.0f)},
			   {FAct{PressSeconds, ESlot::Special, FAt(0.0, 100.0)}});
		To.Add(TEXT("dragged_under"), 3.4f, FAt(0.0, -330.0), FAt(0.0, 200.0),
			   {FStand{FAt(140.0, -330.0), 180.0f}, Dark(-130.0, -250.0, 0.0f), FStand{FAt(130.0, 330.0), 180.0f}},
			   {FAct{PressSeconds, ESlot::Movement, FAt(0.0, 270.0)}});
		To.Add(TEXT("grasping_dark"), 6.4f, FAt(0.0, -200.0), FAt(0.0, 200.0),
			   {FStand{FAt(200.0, 60.0), 180.0f}, Dark(-230.0, 110.0, 0.0f), FStand{FAt(60.0, 330.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Support, FAt(0.0, 100.0)}, FAct{2.2f, ESlot::None, FAt(0.0, 4000.0), 0.8f}});
		To.Add(TEXT("many_arms"), 5.6f, FAt(0.0, 0.0), FAt(0.0, 300.0),
			   {FStand{FAt(0.0, 260.0), -90.0f}, Dark(280.0, -180.0, 180.0f), FStand{FAt(-320.0, 160.0), 0.0f}, Dark(-180.0, -380.0, 90.0f),
				FStand{FAt(360.0, 420.0), 180.0f}, Dark(60.0, 640.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 260.0)}});
		// WITH A SKILL ENCHANTMENT WORN.
		To.Add(TEXT("worn_crack_together"), 5.0f, FAt(0.0, -240.0), FAt(0.0, 150.0),
			   {FStand{FAt(-50.0, -20.0), -90.0f}, Dark(70.0, 80.0, -90.0f), FStand{FAt(-20.0, 230.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 200.0)}, FAct{1.6f, ESlot::BasicAttack}, FAct{2.3f, ESlot::BasicAttack}, FAct{3.0f, ESlot::BasicAttack}},
			   TEXT("Positive_The_enemies_Crack_Together_drags_to_one_place_ar"));
		To.Add(TEXT("worn_snatch_to_you"), 3.8f, FAt(0.0, -520.0), FAt(0.0, 100.0), {FStand{FAt(180.0, 80.0), 180.0f}, Dark(-180.0, 130.0, 0.0f)},
			   {FAct{PressSeconds, ESlot::Special, FAt(0.0, 100.0)}}, TEXT("Positive_The_arms_of_Snatch_bring_what_they_seize_to_your"));
		// THE SECOND ENEMY IS PULLED INTO THE WAITING ARMS by Crack Together, because nobody walks in these scenes.
		To.Add(TEXT("worn_snatch_waits"), 6.4f, FAt(0.0, -320.0), FAt(0.0, 100.0), {FStand{FAt(60.0, 60.0), 180.0f}, Dark(-60.0, 440.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Special, FAt(0.0, 20.0)}, FAct{3.0f, ESlot::None, FAt(0.0, 4000.0), 0.35f}, FAct{3.6f, ESlot::Heavy, FAt(0.0, 440.0)}},
			   TEXT("Positive_The_arms_of_Snatch_stay_at_the_point_for_5_secon"));
		To.Add(TEXT("worn_dragged_under"), 4.6f, FAt(0.0, -330.0), FAt(0.0, 200.0), {FStand{FAt(140.0, -330.0), 180.0f}, Dark(130.0, 330.0, 180.0f)},
			   {FAct{PressSeconds, ESlot::Movement, FAt(-250.0, 100.0), 0.0f, 1.7f}, FAct{0.8f, ESlot::None, FAt(0.0, 270.0)}},
			   TEXT("Positive_Hold_Dragged_Under_to_stay_under_the_floor_for_u"));
		To.Add(TEXT("worn_grasping_dark"), 6.4f, FAt(0.0, -200.0), FAt(0.0, 200.0),
			   {Weak(60.0, 60.0, -90.0f, 1.0f), Dark(200.0, 160.0, 180.0f), Weak(-60.0, 20.0, -90.0f, 1.0f)},
			   {FAct{PressSeconds, ESlot::Support, FAt(0.0, 100.0)}, FAct{1.6f, ESlot::BasicAttack}, FAct{2.4f, ESlot::BasicAttack}},
			   TEXT("Positive_Where_an_enemy_dies_in_Grasping_Dark_more_arms"));
		To.Add(TEXT("worn_many_arms"), 5.6f, FAt(0.0, -560.0), FAt(0.0, 300.0),
			   {FStand{FAt(0.0, 260.0), -90.0f}, Dark(280.0, -40.0, 180.0f), FStand{FAt(-320.0, 160.0), 0.0f}, Dark(60.0, 520.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 200.0)}}, TEXT("Positive_Many_Arms_comes_out_of_a_point_up_to_10_meters_a"));
		To.Add(TEXT("worn_many_arms_kills"), 6.4f, FAt(0.0, 0.0), FAt(0.0, 300.0),
			   {Weak(0.0, 260.0, -90.0f, 1.0f), Dark(280.0, -180.0, 180.0f), Weak(-320.0, 160.0, 0.0f, 1.0f)},
			   {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 260.0)}}, TEXT("Positive_Each_enemy_that_dies_in_Many_Arms_adds_one_lash"));
		To.AddSizes(TEXT("grasping_dark"), 2.8f, ESlot::Support, FAt(0.0, 0.0), FAt(0.0, 0.0), FAt(0.0, 190.0), 420.0);
		To.AddSizes(TEXT("many_arms"), 2.6f, ESlot::Ultimate, FAt(0.0, 0.0), FAt(0.0, 0.0), FAt(0.0, 190.0), 700.0);
		To.AddSizes(TEXT("dragged_under"), 2.4f, ESlot::Movement, FAt(0.0, -450.0), FAt(0.0, 100.0), FAt(0.0, 100.0), 230.0);
		To.AddSizes(TEXT("snatch"), 2.6f, ESlot::Special, FAt(0.0, -450.0), FAt(0.0, 100.0), FAt(0.0, 100.0), 230.0);
	}

	/** THE STAFF: each skill standing, and each again while the user runs a curve. THE CAMERA LOOKS BETWEEN THE USER AND WHAT IT STRIKES, so that no enemy stands at the edge of the picture. */
	void Staff(FScenes& To)
	{
		const auto LooksBeside = [&To](double Ahead) { To.All.Last().CameraBeside = FAt(0.0, Ahead); };
		To.Add(TEXT("basic"), 3.4f, FAt(0.0, -400.0), FAt(0.0, 100.0), {Dark(0.0, 150.0, -90.0f)},
			   {FAct{0.2f, ESlot::BasicAttack}, FAct{1.1f, ESlot::BasicAttack}, FAct{2.0f, ESlot::BasicAttack}});
		LooksBeside(280.0);
		To.Add(TEXT("gravity_well"), 8.4f, FAt(0.0, -550.0), FAt(0.0, 100.0),
			   {FStand{FAt(-330.0, 120.0), 0.0f}, Dark(300.0, 260.0, 180.0f), FStand{FAt(40.0, 460.0), -90.0f}, Dark(150.0, -190.0, 90.0f)},
			   {FAct{PressSeconds, ESlot::Support, FAt(0.0, 100.0)}});
		LooksBeside(420.0);
		To.Add(TEXT("crush"), 3.8f, FAt(0.0, -550.0), FAt(0.0, 100.0),
			   {FStand{FAt(-120.0, 80.0), 0.0f}, Dark(110.0, 160.0, 180.0f), FStand{FAt(10.0, 260.0), -90.0f}, Dark(420.0, 140.0, 180.0f)},
			   {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 120.0)}});
		LooksBeside(400.0);
		To.Add(TEXT("no_way_out"), 4.2f, FAt(0.0, -550.0), FAt(0.0, 100.0),
			   {FStand{FAt(-520.0, 180.0), 0.0f}, Dark(480.0, 60.0, 180.0f), FStand{FAt(160.0, 640.0), -90.0f}, Dark(-200.0, -160.0, 45.0f), FStand{FAt(620.0, 420.0), 180.0f},
				Dark(-420.0, 560.0, -45.0f)},
			   {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 120.0)}});
		LooksBeside(400.0);
		To.Add(TEXT("fold_space"), 3.4f, FAt(0.0, -550.0), FAt(0.0, 100.0),
			   {FStand{FAt(240.0, -480.0), 180.0f}, Dark(-330.0, -400.0, 0.0f), FStand{FAt(330.0, 420.0), 180.0f}, Dark(-260.0, 620.0, -45.0f)},
			   {FAct{PressSeconds, ESlot::Movement, FAt(0.0, 450.0)}});
		// THE LAST METRES BEFORE THE USER, where the floor stands in creases.
		LooksBeside(-200.0);
		// SHARD RAIN: at one, then at a crowd, which it chooses from by itself, with the key pressed again as soon as it may be.
		To.Add(TEXT("shard_rain"), 6.0f, FAt(0.0, -450.0), FAt(0.0, 100.0), {Dark(0.0, 250.0, -90.0f)}, {FAct{PressSeconds, ESlot::Special, FAt(0.0, 250.0)}});
		LooksBeside(380.0);
		// FROM NEAR, at the one that is struck: the glass in it, the splinters and the flash.
		To.Add(TEXT("shard_rain_near"), 6.0f, FAt(0.0, -250.0), FAt(0.0, 100.0), {FStand{FAt(0.0, 250.0), -90.0f}}, {FAct{PressSeconds, ESlot::Special, FAt(0.0, 250.0)}});
		LooksBeside(500.0);
		To.All.Last().CameraCm = 500.0f;
		To.Add(TEXT("shard_rain_crowd"), 7.6f, FAt(0.0, -200.0), FAt(0.0, 200.0),
			   {FStand{FAt(-120.0, 220.0), -90.0f}, Dark(40.0, 260.0, -90.0f), FStand{FAt(190.0, 200.0), -90.0f}, Dark(-260.0, 330.0, -60.0f), FStand{FAt(320.0, 330.0), -120.0f},
				Dark(-40.0, 420.0, -90.0f), FStand{FAt(130.0, 480.0), -90.0f}, Dark(-420.0, 160.0, -20.0f)},
			   {FAct{PressSeconds, ESlot::Special, FAt(0.0, 250.0)}, FAct{2.9f, ESlot::Special, FAt(0.0, 250.0)}, FAct{5.1f, ESlot::Special, FAt(0.0, 250.0)}});
		LooksBeside(300.0);

		// RUNNING IN A CURVE round what it strikes.
		To.AddRun(TEXT("runs_basic"), 3.6f, ESlot::BasicAttack, 0.9f);
		To.AddRun(TEXT("runs_gravity_well"), 4.4f, ESlot::Support);
		To.AddRun(TEXT("runs_crush"), 4.0f, ESlot::Heavy);
		To.AddRun(TEXT("runs_no_way_out"), 4.2f, ESlot::Ultimate);
		To.AddRun(TEXT("runs_fold_space"), 3.6f, ESlot::Movement);
		To.AddRun(TEXT("runs_shard_rain"), 5.4f, ESlot::Special);
		// THE GLASS IN THE BACK, and none of it goes round with the user on the floor: the turn on the spot.
		To.Add(TEXT("turns_shard_rain"), 5.0f, FAt(0.0, -200.0), FAt(0.0, 200.0), {FStand{FAt(-60.0, 260.0), -90.0f}, Dark(150.0, 220.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Special, FAt(0.0, 250.0)}});
		To.All.Last().Happens.Add({0.75f, FHappens::EKind::TurnsOnce, INDEX_NONE, 2.0f});
		To.AddSizes(TEXT("crush"), 2.6f, ESlot::Heavy, FAt(0.0, -450.0), FAt(0.0, 100.0), FAt(0.0, 100.0), 220.0);
		To.AddSizes(TEXT("gravity_well"), 3.0f, ESlot::Support, FAt(0.0, -450.0), FAt(0.0, 100.0), FAt(0.0, 100.0), 420.0);
		To.AddSizes(TEXT("no_way_out"), 2.6f, ESlot::Ultimate, FAt(0.0, -450.0), FAt(0.0, 100.0), FAt(0.0, 100.0), 850.0);
	}

	TArray<FTake> Takes(const FString& Weapon)
	{
		FScenes Scenes;
		if (Weapon == TEXT("Fist"))
		{
			Fist(Scenes);
		}
		else if (Weapon == TEXT("Whip"))
		{
			Whip(Scenes);
		}
		else if (Weapon == TEXT("Staff"))
		{
			Staff(Scenes);
		}
		else
		{
			return Scenes.All;
		}
		Scenes.AddDevices();
		Scenes.AddAura();
		if (Weapon == TEXT("Whip"))
		{
			Scenes.AddAuraSwims();
		}
		Scenes.AddAuraWorn();
		Scenes.AddWalking();
		return MoveTemp(Scenes.All);
	}
	const FTakesOf Void(TEXT("Void"), &Takes);
}

#endif // !UE_BUILD_SHIPPING
