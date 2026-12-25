// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Tests/CataclysmAvatarTestPlayer.h"

/**
 * What each stat of the Avatar of Madness that has no attribute does in play, measured with its node and without it. One table
 * for two readers: `CataclysmAvatarNodeTests.cpp`, which holds the nodes to their sentences, and
 * `CataclysmStatExemptionTests.cpp`, which asks of every such stat whether the game reads it.
 */
namespace CataclysmAvatarStatTest
{
	using namespace CataclysmAvatarTest;

	/** One stat, the points that grant it, what is measured, and the figure without the node and with it. */
	struct FStatCase
	{
		const TCHAR* Stat;
		const TCHAR* Says;
		TArray<FSingularityPick> Picks;
		TFunction<float(const FSingularityPlayer&, UWorld*)> Measure;
		float Without;
		float With;
		float Tolerance;
	};

	/** What a mad creature's blow takes from a sane one beside it, over what the same blow took before it was mad. */
	inline float BlowOfAMadOneOverASaneOnes(const FSingularityPlayer& Player, UWorld* World, int32 StruckRarity)
	{
		ACataclysmEnemyCharacter* Striker = StrikerAt(World, 5.0f, 0.0f);
		ACataclysmEnemyCharacter* Struck = SingularityCreatureAt(World, 5.0f, 2.0f, StruckRarity);
		const float Sane = Strikes(Striker, Struck).DealtToHealth;
		Madden(Player, Striker);
		return Sane > 0.0f ? Strikes(Striker, Struck).DealtToHealth / Sane : -1.0f;
	}

	/** The Fervour a player gains when a mad creature's blow kills another. */
	inline float FervourForADeathByAMadOne(const FSingularityPlayer& Player, UWorld* World)
	{
		ACataclysmEnemyCharacter* Striker = StrikerAt(World, 5.0f, 0.0f);
		Madden(Player, Striker);
		ACataclysmEnemyCharacter* Weak = SingularityCreatureAt(World, 5.0f, 2.0f, 0, /*Health=*/1.0f);
		return Gained(Player, [&] { Strikes(Striker, Weak); });
	}

	inline const TArray<FStatCase>& StatCases()
	{
		static const TArray<FStatCase> Cases = {
			{TEXT("fervour_per_enemy_maddened"),
			 TEXT("Great Minds at 8 points: an Elite you madden generates 4 more Fervour"),
			 {{TEXT("AvatarofMadness_basic_spine_008"), 8, 0}},
			 [](const FSingularityPlayer& Player, UWorld* World)
			 {
				 ACataclysmEnemyCharacter* Elite = SingularityCreatureAt(World, 5.0f, 0.0f, 1);
				 return Gained(Player, [&] { Madden(Player, Elite); });
			 },
			 0.0f, 4.0f, 0.001f},
			{TEXT("fervour_per_blow_between_enemies"),
			 TEXT("Fervour: a blow between enemies generates 1"),
			 {{TEXT("AvatarofMadness_basic_spine_000"), 1, 0}},
			 [](const FSingularityPlayer& Player, UWorld* World)
			 {
				 ACataclysmEnemyCharacter* Striker = StrikerAt(World, 5.0f, 0.0f);
				 ACataclysmEnemyCharacter* Struck = SingularityCreatureAt(World, 5.0f, 2.0f);
				 Madden(Player, Striker);
				 return Gained(Player, [&] { Strikes(Striker, Struck); });
			 },
			 0.0f, 1.0f, 0.001f},
			{TEXT("fervour_lost_per_enemy_hit"),
			 TEXT("Keep the Thought at 6 points: an enemy's hit removes 2 of the 5 Fervour"),
			 {{TEXT("AvatarofMadness_basic_spine_000"), 1, 0}, {TEXT("AvatarofMadness_basic_spine_009"), 6, 0}},
			 [](const FSingularityPlayer& Player, UWorld* World)
			 {
				 ACataclysmEnemyCharacter* Striker = StrikerAt(World, 2.0f, 0.0f);
				 return Gained(Player, [&] { Strikes(Striker, Player.Character); });
			 },
			 0.0f, -2.0f, 0.001f},
			{TEXT("killing_hit_maddens_nearest_within_metres"),
			 TEXT("Fervour: a killing hit maddens the nearest enemy instead"),
			 {{TEXT("AvatarofMadness_basic_spine_000"), 1, 0}},
			 [](const FSingularityPlayer& Player, UWorld* World)
			 {
				 const CataclysmTestWorld::FScopedAilmentRoll Certain(0.0f);
				 ACataclysmEnemyCharacter* Weak = SingularityCreatureAt(World, 3.0f, 0.0f, 0, /*Health=*/1.0f);
				 ACataclysmEnemyCharacter* Near = SingularityCreatureAt(World, 3.0f, 5.0f);
				 Player.Hit(Weak, SingularityMelee);
				 return UCataclysmTeams::IsMaddened(Near) ? 1.0f : 0.0f;
			 },
			 0.0f, 1.0f, 0.0f},
			{TEXT("madness_chance_on_critical_strikes"),
			 TEXT("Straight to the Head at 8 points: a critical strike maddens on a roll of 15.5, no other hit does"),
			 {{TEXT("AvatarofMadness_basic_b_a0"), 8, 0}},
			 [](const FSingularityPlayer& Player, UWorld* World)
			 {
				 const CataclysmTestWorld::FScopedAilmentRoll Pinned(15.5f);
				 const auto Maddens = [&](float Y, float CritRoll)
				 {
					 const CataclysmTestWorld::FScopedCritRoll Critical(CritRoll);
					 ACataclysmEnemyCharacter* Enemy = SingularityCreatureAt(World, 3.0f, Y);
					 Player.Hit(Enemy, SingularityMelee);
					 return UCataclysmTeams::IsMaddened(Enemy) ? 1.0f : 0.0f;
				 };
				 return Maddens(0.0f, 0.0f) - Maddens(9.0f, 100.0f);
			 },
			 0.0f, 1.0f, 0.0f},
			{TEXT("mana_restored_per_enemy_maddened_percent"),
			 TEXT("Borrowed Calm at 6 points: an enemy you frighten restores 1.8% of maximum mana"),
			 {{TEXT("AvatarofMadness_basic_a_c1"), 6, 0}},
			 [](const FSingularityPlayer& Player, UWorld* World)
			 {
				 const float Most = Player.Get(NodeVital::GetMaxManaAttribute());
				 Player.Set(NodeVital::GetManaAttribute(), Most * 0.5f);
				 Frighten(Player, SingularityCreatureAt(World, 5.0f, 0.0f));
				 return (Player.Get(NodeVital::GetManaAttribute()) / Most - 0.5f) * 100.0f;
			 },
			 0.0f, 1.8f, 0.01f},
			{TEXT("health_restored_per_blow_between_enemies_percent"),
			 TEXT("Good to Watch at 8 points: a blow between enemies near you restores 0.4% of maximum health, one far away "
				  "nothing, once a second"),
			 {{TEXT("AvatarofMadness_basic_a_b1"), 8, 0}},
			 [](const FSingularityPlayer& Player, UWorld* World)
			 {
				 Player.SetHealthShare(0.5f);
				 ACataclysmEnemyCharacter* Far = StrikerAt(World, 20.0f, 0.0f);
				 Madden(Player, Far);
				 Strikes(Far, SingularityCreatureAt(World, 20.0f, 2.0f));
				 ACataclysmEnemyCharacter* Striker = StrikerAt(World, 5.0f, 0.0f);
				 ACataclysmEnemyCharacter* Struck = SingularityCreatureAt(World, 5.0f, 2.0f);
				 Madden(Player, Striker);
				 Strikes(Striker, Struck);
				 Strikes(Striker, Struck);
				 return (Player.Health() / Player.MaxHealth() - 0.5f) * 100.0f;
			 },
			 0.0f, 0.4f, 0.01f},
			{TEXT("fervour_per_death_by_an_enemys_blow"),
			 TEXT("One Fewer at 8 points: an enemy that dies from a blow between enemies generates 4 Fervour"),
			 {{TEXT("AvatarofMadness_basic_a_b2"), 8, 0}},
			 [](const FSingularityPlayer& Player, UWorld* World) { return FervourForADeathByAMadOne(Player, World); },
			 0.0f, 4.0f, 0.001f},
			{TEXT("enemy_blow_damage"),
			 TEXT("Bad Blood at 8 points and Drag Them Down at 6: a blow between enemies deals 48% more to an Elite"),
			 {{TEXT("AvatarofMadness_basic_a_stem0"), 8, 0}, {TEXT("AvatarofMadness_basic_a_c0"), 6, 0}},
			 [](const FSingularityPlayer& Player, UWorld* World) { return BlowOfAMadOneOverASaneOnes(Player, World, 1); },
			 1.0f, 1.48f, 0.002f},
			{TEXT("enemy_blow_weapon_percent"),
			 TEXT("Lent Strength at 12 points: a blow between enemies also deals 12% of your weapon damage"),
			 {{TEXT("AvatarofMadness_basic_a_a0"), 12, 0}},
			 [](const FSingularityPlayer& Player, UWorld* World)
			 {
				 ACataclysmEnemyCharacter* Striker = StrikerAt(World, 5.0f, 0.0f);
				 ACataclysmEnemyCharacter* Struck = SingularityCreatureAt(World, 5.0f, 2.0f);
				 Madden(Player, Striker);
				 const float Before = SingularityHealthOf(Struck);
				 const float Blow = Strikes(Striker, Struck).DealtToHealth;
				 const float Weapon = UCataclysmSkillEffects::WeaponDamageOf(Player.System);
				 return Weapon > 0.0f ? (Before - SingularityHealthOf(Struck) - Blow) / Weapon * 100.0f : -1.0f;
			 },
			 0.0f, 12.0f, 0.1f},
			{TEXT("mad_enemy_attack_speed"),
			 TEXT("Short Tempers at 8 points: an enemy you maddened attacks 24% faster"),
			 {{TEXT("AvatarofMadness_basic_a_b0"), 8, 0}},
			 [](const FSingularityPlayer& Player, UWorld* World)
			 {
				 ACataclysmEnemyCharacter* Enemy = StrikerAt(World, 5.0f, 0.0f);
				 const float Sane = Enemy->SecondsBetweenAttacks();
				 Madden(Player, Enemy);
				 return Sane / Enemy->SecondsBetweenAttacks();
			 },
			 1.0f, 1.24f, 0.001f},
			{TEXT("mad_enemy_damage_taken"),
			 TEXT("Empty Stare at 8 points: an enemy you frightened takes 8% more damage from another enemy's blow"),
			 {{TEXT("AvatarofMadness_basic_b_a1"), 8, 0}},
			 [](const FSingularityPlayer& Player, UWorld* World)
			 {
				 ACataclysmEnemyCharacter* Striker = StrikerAt(World, 5.0f, 0.0f);
				 ACataclysmEnemyCharacter* Struck = SingularityCreatureAt(World, 5.0f, 2.0f);
				 const float Before = Strikes(Striker, Struck).DealtToHealth;
				 Frighten(Player, Struck);
				 return Before > 0.0f ? Strikes(Striker, Struck).DealtToHealth / Before : -1.0f;
			 },
			 1.0f, 1.08f, 0.002f},
			{TEXT("boss_gains_madness_stacks"),
			 TEXT("Broken Mind: a Boss gains a stack where another enemy would go mad"),
			 {{TEXT("AvatarofMadness_keystone_spine_001"), 1, 0}},
			 [](const FSingularityPlayer& Player, UWorld* World)
			 {
				 ACataclysmEnemyCharacter* Boss =
					 SingularityCreatureAt(World, 5.0f, 0.0f, ACataclysmEnemyCharacter::FirstBossRarityStep);
				 Madden(Player, Boss);
				 return static_cast<float>(UCataclysmMadness::ReadingOf(Boss).Stacks);
			 },
			 0.0f, 1.0f, 0.0f},
			{TEXT("blows_between_enemies_are_your_kills"),
			 TEXT("Whose Kill: a death by a blow between enemies pays What They Weighed's 4 Fervour for a kill"),
			 {{TEXT("AvatarofMadness_keystone_spine_002"), 1, 0}, {TEXT("Singularity_basic_b_b0"), 8, 0}},
			 [](const FSingularityPlayer& Player, UWorld* World) { return FervourForADeathByAMadOne(Player, World); },
			 0.0f, 4.0f, 0.001f},
			{TEXT("madness_end_returns_damage_percent"),
			 TEXT("Sweet Relief: when its madness ends, an enemy takes half of what its blow dealt to another, in percent"),
			 {{TEXT("AvatarofMadness_keystone_a_kB"), 1, 0}},
			 [](const FSingularityPlayer& Player, UWorld* World)
			 {
				 ACataclysmEnemyCharacter* Striker = StrikerAt(World, 5.0f, 0.0f);
				 Madden(Player, Striker);
				 const float Dealt = Strikes(Striker, SingularityCreatureAt(World, 5.0f, 2.0f)).DealtToHealth;
				 const float Took = TakenFrom(Striker, [&]
											  {
												  Calm(Striker);
												  CataclysmTestWorld::RunClock(World, 0.1f);
											  });
				 return Dealt > 0.0f ? Took / Dealt * 100.0f : -1.0f;
			 },
			 0.0f, 50.0f, 0.1f},
			{TEXT("mad_blow_draws_enemies_within_metres"),
			 TEXT("Mob Rule: the enemy a mad one strikes attacks it, though you stand nearer"),
			 {{TEXT("AvatarofMadness_keystone_a_kC"), 1, 0}},
			 [](const FSingularityPlayer& Player, UWorld* World)
			 {
				 ACataclysmEnemyCharacter* Striker = StrikerAt(World, 3.0f, 7.0f);
				 ACataclysmEnemyCharacter* Struck = SingularityCreatureAt(World, 3.0f, 0.0f);
				 Madden(Player, Striker);
				 Strikes(Striker, Struck);
				 return ChoiceOf(Struck) == Striker ? 1.0f : 0.0f;
			 },
			 0.0f, 1.0f, 0.0f},
			{TEXT("mad_enemies_do_not_attack_you"),
			 TEXT("Not You: a mad enemy passes over you and attacks another, though you stand nearer"),
			 {{TEXT("AvatarofMadness_keystone_d_kA"), 1, 0}},
			 [](const FSingularityPlayer& Player, UWorld* World)
			 {
				 ACataclysmEnemyCharacter* Mad = StrikerAt(World, 3.0f, 0.0f);
				 ACataclysmEnemyCharacter* Other = SingularityCreatureAt(World, 3.0f, 7.0f);
				 Madden(Player, Mad);
				 return ChoiceOf(Mad) == Other ? 1.0f : 0.0f;
			 },
			 0.0f, 1.0f, 0.0f},
			{TEXT("mad_blow_madness_chance"),
			 TEXT("Catching: a mad enemy's blow maddens the enemy it strikes on a roll of 19.5"),
			 {{TEXT("AvatarofMadness_capstone_25"), 1, 3}},
			 [](const FSingularityPlayer& Player, UWorld* World)
			 {
				 const CataclysmTestWorld::FScopedAilmentRoll Pinned(19.5f);
				 ACataclysmEnemyCharacter* Striker = StrikerAt(World, 5.0f, 0.0f);
				 ACataclysmEnemyCharacter* Struck = SingularityCreatureAt(World, 5.0f, 2.0f);
				 Madden(Player, Striker);
				 Strikes(Striker, Struck);
				 return UCataclysmTeams::IsMaddened(Struck) ? 1.0f : 0.0f;
			 },
			 0.0f, 1.0f, 0.0f},
			{TEXT("mad_enemies_attack_your_last_hit_within_metres"),
			 TEXT("Point the Finger: a mad enemy attacks the last enemy you hit, though you stand nearer"),
			 {{TEXT("AvatarofMadness_capstone_50"), 1, 2}},
			 [](const FSingularityPlayer& Player, UWorld* World)
			 {
				 ACataclysmEnemyCharacter* Mad = StrikerAt(World, 3.0f, 0.0f);
				 ACataclysmEnemyCharacter* Hit = SingularityCreatureAt(World, 3.0f, 7.0f);
				 Madden(Player, Mad);
				 Player.Hit(Hit, SingularityMelee);
				 return ChoiceOf(Mad) == Hit ? 1.0f : 0.0f;
			 },
			 0.0f, 1.0f, 0.0f},
			{TEXT("mad_blow_also_strikes_near_percent"),
			 TEXT("Flailing: an enemy near a mad one takes 60% of what its blow on another deals"),
			 {{TEXT("AvatarofMadness_capstone_50"), 1, 3}},
			 [](const FSingularityPlayer& Player, UWorld* World)
			 {
				 const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);
				 ACataclysmEnemyCharacter* Striker = StrikerAt(World, 9.0f, 0.0f);
				 ACataclysmEnemyCharacter* Struck = SingularityCreatureAt(World, 9.0f, 2.0f);
				 ACataclysmEnemyCharacter* Near = SingularityCreatureAt(World, 9.0f, -2.0f);
				 Madden(Player, Striker);
				 float Blow = 0.0f;
				 const float Also = TakenFrom(Near, [&] { Blow = Strikes(Striker, Struck).DealtToHealth; });
				 return Blow > 0.0f ? Also / Blow * 100.0f : -1.0f;
			 },
			 0.0f, 60.0f, 0.2f},
			{TEXT("mad_enemies_strike_themselves"),
			 TEXT("Turned Inward: what a mad enemy does in its own attack takes health from itself"),
			 {{TEXT("AvatarofMadness_capstone_100"), 1, 3}},
			 [](const FSingularityPlayer& Player, UWorld* World)
			 {
				 ACataclysmEnemyCharacter* Mad = StrikerAt(World, 1.5f, 0.0f);
				 Madden(Player, Mad);
				 return TakenFrom(Mad, [&] { BrainOf(Mad)->Think(); }) > 0.0f ? 1.0f : 0.0f;
			 },
			 0.0f, 1.0f, 0.0f},
			{TEXT("madness_at_full_fervour_also_maddens_nearest"),
			 TEXT("Delirium: at full Fervour a madness reaches two of the three enemies near"),
			 {{TEXT("AvatarofMadness_keystone_spine_003"), 1, 0}},
			 [](const FSingularityPlayer& Player, UWorld* World)
			 {
				 ACataclysmEnemyCharacter* First = SingularityCreatureAt(World, 5.0f, 0.0f);
				 int32 Mad = 0;
				 TArray<ACataclysmEnemyCharacter*> Near;
				 for (const float Metres : {1.0f, 2.0f, 3.0f})
				 {
					 Near.Add(SingularityCreatureAt(World, 5.0f, Metres));
				 }
				 Player.SetFervour(Player.Get(NodeResource::GetMaxClassResourceAttribute()));
				 Madden(Player, First);
				 for (const ACataclysmEnemyCharacter* Each : Near)
				 {
					 Mad += UCataclysmTeams::IsMaddened(Each) ? 1 : 0;
				 }
				 return static_cast<float>(Mad);
			 },
			 0.0f, 2.0f, 0.0f},
			{TEXT("mad_enemy_death_maddens_nearest_within_metres"),
			 TEXT("Contagious: when a mad enemy dies one 3 metres off goes mad"),
			 {{TEXT("AvatarofMadness_keystone_b_kA"), 1, 0}},
			 [](const FSingularityPlayer& Player, UWorld* World)
			 {
				 ACataclysmEnemyCharacter* Dies = SingularityCreatureAt(World, 5.0f, 0.0f, 0, /*Health=*/1.0f);
				 ACataclysmEnemyCharacter* Near = SingularityCreatureAt(World, 5.0f, 3.0f);
				 Madden(Player, Dies);
				 Player.Hit(Dies, SingularityMelee);
				 return UCataclysmTeams::IsMaddened(Near) ? 1.0f : 0.0f;
			 },
			 0.0f, 1.0f, 0.0f},
			{TEXT("hit_on_a_mad_enemy_hurts_the_others_percent"),
			 TEXT("Shared Nightmare: a second mad enemy takes 50% of the hit on the first"),
			 {{TEXT("AvatarofMadness_keystone_b_kB"), 1, 0}},
			 [](const FSingularityPlayer& Player, UWorld* World)
			 {
				 const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);
				 ACataclysmEnemyCharacter* Struck = SingularityCreatureAt(World, 5.0f, 0.0f);
				 ACataclysmEnemyCharacter* Other = SingularityCreatureAt(World, 5.0f, 3.0f);
				 Madden(Player, Struck);
				 Madden(Player, Other);
				 float Hit = 0.0f;
				 const float Also = TakenFrom(Other, [&]
											  {
												  Hit = Player.Hit(Struck, SingularityMelee).DealtToHealth;
												  CataclysmTestWorld::RunClock(World, 0.1f);
											  });
				 return Hit > 0.0f ? Also / Hit * 100.0f : -1.0f;
			 },
			 0.0f, 50.0f, 0.2f},
			{TEXT("strongest_enemy_goes_mad_every_seconds"),
			 TEXT("The Voices: the stronger of two enemies goes mad though nobody hit it"),
			 {{TEXT("AvatarofMadness_keystone_c_kB"), 1, 0}},
			 [](const FSingularityPlayer& Player, UWorld* World)
			 {
				 ACataclysmEnemyCharacter* Common = SingularityCreatureAt(World, 3.0f, 0.0f);
				 ACataclysmEnemyCharacter* Elite = SingularityCreatureAt(World, 6.0f, 0.0f, 1);
				 UCataclysmRegeneration::ApplyStep(Player.Character, 0.1f, 100.0f);
				 return UCataclysmTeams::IsMaddened(Elite) && !UCataclysmTeams::IsMaddened(Common) ? 1.0f : 0.0f;
			 },
			 0.0f, 1.0f, 0.0f},
			{TEXT("enemy_that_hits_you_goes_mad_every_seconds"),
			 TEXT("Look Too Long: an enemy that hits you goes mad"),
			 {{TEXT("AvatarofMadness_keystone_d_kB"), 1, 0}},
			 [](const FSingularityPlayer& Player, UWorld* World)
			 {
				 const CataclysmTestWorld::FScopedEvasionRoll NeverEvaded(100.0f);
				 ACataclysmEnemyCharacter* Striker = StrikerAt(World, 1.5f, 0.0f);
				 Strikes(Striker, Player.Character);
				 return UCataclysmTeams::IsMaddened(Striker) ? 1.0f : 0.0f;
			 },
			 0.0f, 1.0f, 0.0f},
			{TEXT("first_hit_maddens_the_strongest"),
			 TEXT("First Glance: the stronger of two enemies hit for the first time goes mad"),
			 {{TEXT("AvatarofMadness_capstone_25"), 1, 1}},
			 [](const FSingularityPlayer& Player, UWorld* World)
			 {
				 ACataclysmEnemyCharacter* Common = SingularityCreatureAt(World, 3.0f, 0.0f);
				 ACataclysmEnemyCharacter* Elite = SingularityCreatureAt(World, 4.0f, 0.0f, 1);
				 Player.Hit(Common, SingularityMelee);
				 Player.Hit(Elite, SingularityMelee);
				 CataclysmTestWorld::RunClock(World, 0.1f);
				 return UCataclysmTeams::IsMaddened(Elite) && !UCataclysmTeams::IsMaddened(Common) ? 1.0f : 0.0f;
			 },
			 0.0f, 1.0f, 0.0f},
			{TEXT("hit_maddens_the_strongest_every_seconds"),
			 TEXT("Steady Voice: a hit maddens with no chance to"),
			 {{TEXT("AvatarofMadness_capstone_25"), 1, 2}},
			 [](const FSingularityPlayer& Player, UWorld* World)
			 {
				 ACataclysmEnemyCharacter* Struck = SingularityCreatureAt(World, 3.0f, 0.0f);
				 Player.Hit(Struck, SingularityMelee);
				 CataclysmTestWorld::RunClock(World, 0.1f);
				 return UCataclysmTeams::IsMaddened(Struck) ? 1.0f : 0.0f;
			 },
			 0.0f, 1.0f, 0.0f},
			{TEXT("madness_takes_a_second_enemy_within_metres"),
			 TEXT("Folie à Deux: an enemy 5 metres off goes mad with the first, and the first attacks it, though you stand nearer"),
			 {{TEXT("AvatarofMadness_capstone_50"), 1, 1}},
			 [](const FSingularityPlayer& Player, UWorld* World)
			 {
				 ACataclysmEnemyCharacter* First = SingularityCreatureAt(World, 3.0f, 0.0f);
				 ACataclysmEnemyCharacter* Other = SingularityCreatureAt(World, 3.0f, 5.0f);
				 Madden(Player, First);
				 return UCataclysmTeams::IsMaddened(Other) && ChoiceOf(First) == Other ? 1.0f : 0.0f;
			 },
			 0.0f, 1.0f, 0.0f},
			{TEXT("madness_passes_on_within_metres"),
			 TEXT("Nobody Spared: a second after a madness one 3 metres off goes mad"),
			 {{TEXT("AvatarofMadness_capstone_200"), 1, 1}},
			 [](const FSingularityPlayer& Player, UWorld* World)
			 {
				 ACataclysmEnemyCharacter* First = SingularityCreatureAt(World, 5.0f, 0.0f);
				 ACataclysmEnemyCharacter* Near = SingularityCreatureAt(World, 5.0f, 3.0f);
				 Madden(Player, First);
				 CataclysmTestWorld::RunClock(World, 1.2f);
				 return UCataclysmTeams::IsMaddened(Near) ? 1.0f : 0.0f;
			 },
			 0.0f, 1.0f, 0.0f},
			{TEXT("madness_stacks_for_every_enemy_needed"),
			 TEXT("Laughing Last: a Common enemy that is mad already gains a stack"),
			 {{TEXT("AvatarofMadness_capstone_200"), 1, 2}},
			 [](const FSingularityPlayer& Player, UWorld* World)
			 {
				 ACataclysmEnemyCharacter* Mad = SingularityCreatureAt(World, 5.0f, 0.0f);
				 Madden(Player, Mad);
				 Madden(Player, Mad);
				 return static_cast<float>(UCataclysmMadness::ReadingOf(Mad).Stacks);
			 },
			 0.0f, 1.0f, 0.0f},
			// STEP 4: fear, and how madness shows.
			{TEXT("frightened_enemy_frightens_others_within_metres"),
			 TEXT("Paranoia: an enemy 1.4 metres from a frightened one is frightened"),
			 {{TEXT("AvatarofMadness_keystone_b_kC"), 1, 0}},
			 [](const FSingularityPlayer& Player, UWorld* World)
			 {
				 ACataclysmEnemyCharacter* First = SingularityCreatureAt(World, 5.0f, 0.0f);
				 ACataclysmEnemyCharacter* Near = SingularityCreatureAt(World, 5.0f, 1.4f);
				 Frighten(Player, First);
				 StepOf(Player);
				 return UCataclysmFear::IsFeared(Near) ? 1.0f : 0.0f;
			 },
			 0.0f, 1.0f, 0.0f},
			{TEXT("critical_strike_on_a_mad_enemy_frightens_for_seconds"),
			 TEXT("Terror: a critical strike on a mad enemy frightens one 2.9 metres off"),
			 {{TEXT("AvatarofMadness_keystone_c_kA"), 1, 0}},
			 [](const FSingularityPlayer& Player, UWorld* World)
			 {
				 const CataclysmTestWorld::FScopedCritRoll AlwaysCritical(0.0f);
				 ACataclysmEnemyCharacter* Mad = SingularityCreatureAt(World, 5.0f, 0.0f);
				 ACataclysmEnemyCharacter* Near = SingularityCreatureAt(World, 5.0f, 2.9f);
				 Madden(Player, Mad);
				 Player.Hit(Mad, SingularityMelee);
				 CataclysmTestWorld::RunClock(World, 0.1f);
				 return UCataclysmFear::IsFeared(Near) ? 1.0f : 0.0f;
			 },
			 0.0f, 1.0f, 0.0f},
			{TEXT("hit_turns_fear_into_madness"),
			 TEXT("Fight, Not Flight: a frightened enemy that is hit goes mad"),
			 {{TEXT("AvatarofMadness_keystone_c_kC"), 1, 0}},
			 [](const FSingularityPlayer& Player, UWorld* World)
			 {
				 ACataclysmEnemyCharacter* Enemy = SingularityCreatureAt(World, 5.0f, 0.0f);
				 Frighten(Player, Enemy);
				 Player.Hit(Enemy, SingularityMelee);
				 CataclysmTestWorld::RunClock(World, 0.1f);
				 return UCataclysmTeams::IsMaddened(Enemy) ? 1.0f : 0.0f;
			 },
			 0.0f, 1.0f, 0.0f},
			{TEXT("movement_skill_frightens_for_seconds"),
			 TEXT("Slip Away: the Movement skill frightens an enemy 3.9 metres off"),
			 {{TEXT("AvatarofMadness_keystone_d_kC"), 1, 0}},
			 [](const FSingularityPlayer& Player, UWorld* World)
			 {
				 ACataclysmEnemyCharacter* Enemy = SingularityCreatureAt(World, 3.9f, 0.0f);
				 Player.System->NoteMovementSkillUsed();
				 return UCataclysmFear::IsFeared(Enemy) ? 1.0f : 0.0f;
			 },
			 0.0f, 1.0f, 0.0f},
			{TEXT("full_fervour_falls_per_second"),
			 TEXT("Falling Further In: a second after it became full the bar has lost 10"),
			 {{TEXT("AvatarofMadness_capstone_100"), 1, 1}},
			 [](const FSingularityPlayer& Player, UWorld* World)
			 {
				 const float Full = Player.Get(NodeResource::GetMaxClassResourceAttribute());
				 Player.SetFervour(Full);
				 StepOf(Player);
				 World->TimeSeconds += 1.0f;
				 StepOf(Player);
				 return Full - Player.Fervour();
			 },
			 0.0f, 10.0f, 0.01f},
			{TEXT("frightens_instead_of_maddening_weapon_percent"),
			 TEXT("Run: an enemy you would madden is frightened"),
			 {{TEXT("AvatarofMadness_capstone_100"), 1, 2}},
			 [](const FSingularityPlayer& Player, UWorld* World)
			 {
				 ACataclysmEnemyCharacter* Enemy = SingularityCreatureAt(World, 5.0f, 0.0f);
				 Madden(Player, Enemy);
				 return UCataclysmFear::IsFeared(Enemy) && !UCataclysmTeams::IsMaddened(Enemy) ? 1.0f : 0.0f;
			 },
			 0.0f, 1.0f, 0.0f},
			{TEXT("unnoticed_near_a_mad_enemy_after_seconds"),
			 TEXT("One of Them: with a mad enemy near, one you have not hit attacks you: 1 for yes"),
			 {{TEXT("AvatarofMadness_capstone_200"), 1, 3}},
			 [](const FSingularityPlayer& Player, UWorld* World)
			 {
				 ACataclysmEnemyCharacter* Sane = StrikerAt(World, 5.0f, 0.0f);
				 LooksAt(Player, Sane);
				 Madden(Player, SingularityCreatureAt(World, -9.0f, 0.0f));
				 return ChoiceOf(Sane) == Player.Character ? 1.0f : 0.0f;
			 },
			 1.0f, 0.0f, 0.0f},
		};
		return Cases;
	}

	/** Measure one case without its node and with it, each in a world of its own. */
	inline void ProbeStat(FAutomationTestBase& Test, const TCHAR* Stat)
	{
		const FStatCase* const Case =
			StatCases().FindByPredicate([Stat](const FStatCase& Each) { return FCString::Strcmp(Each.Stat, Stat) == 0; });
		if (!Test.TestNotNull(*FString::Printf(TEXT("%s has a case"), Stat), Case))
		{
			return;
		}
		const CataclysmTestWorld::FScopedEvasionRoll NeverEvaded(100.0f);
		for (const bool bHeld : {false, true})
		{
			UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
			if (!Test.TestNotNull(TEXT("a world"), World))
			{
				return;
			}
			ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
			World->TimeSeconds += 10.0f;
			const FSingularityPlayer Player(World);
			if (!Player.IsReady(Test))
			{
				return;
			}
			Player.Take(bHeld ? Case->Picks : TArray<FSingularityPick>());
			Test.TestEqual(*FString::Printf(TEXT("%s, %s. %s"), Stat, bHeld ? TEXT("**with it**") : TEXT("without it"), Case->Says),
						   Case->Measure(Player, World), bHeld ? Case->With : Case->Without, Case->Tolerance);
		}
	}
}

#endif // WITH_AUTOMATION_TESTS
