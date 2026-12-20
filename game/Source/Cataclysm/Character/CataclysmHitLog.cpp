// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmHitLog.h"

#include "AbilitySystem/CataclysmAilments.h"
#include "AbilitySystem/CataclysmCombatEvents.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmEnemyRarity.h"
#include "GameFramework/Actor.h"

const TCHAR* const FCataclysmHitLog::Prefix = TEXT("HIT: ");
const TCHAR* const FCataclysmHitLog::OutgoingPrefix = TEXT("HIT OUT: ");
const TCHAR* const FCataclysmHitLog::CreatureDeathPrefix = TEXT("DIED: ");
const TCHAR* const FCataclysmHitLog::AbilityStartPrefix = TEXT("ABILITY: ");
const TCHAR* const FCataclysmHitLog::MinionStruckPrefix = TEXT("MINION STRUCK: ");

namespace CataclysmHitLog
{
	/** A figure as the line says it: whole numbers from ten up, one decimal below, so a 0.4 tick does not read 0. */
	FString NumberText(float Value)
	{
		return FMath::Abs(Value) >= 10.0f ? FString::Printf(TEXT("%.0f"), Value) : FString::Printf(TEXT("%.1f"), Value);
	}

	/** The ailment one of these tags is, in lower case, or empty. */
	FString AilmentIn(const FGameplayTagContainer* Tags)
	{
		if (Tags == nullptr)
		{
			return FString();
		}
		for (const FGameplayTag& Tag : *Tags)
		{
			if (const FCataclysmAilmentKind* Kind = UCataclysmAilments::KindWithTag(Tag))
			{
				return FString(Kind->Ailment).ToLower();
			}
		}
		return FString();
	}
}

FString FCataclysmHitLog::AttackerText(const AActor* Attacker, const AActor* Target)
{
	if (Attacker == nullptr)
	{
		return TEXT("nobody");
	}
	if (Attacker == Target)
	{
		return TEXT("itself");
	}

	// A CREATURE'S RARITY, by the name the line saying it spawned uses. A step the table does not name is given as a
	// step, so the line still says something a reader can check.
	if (const ACataclysmEnemyCharacter* Creature = Cast<ACataclysmEnemyCharacter>(Attacker))
	{
		const FString Rarity = UCataclysmEnemyRarity::RarityNameForStep(
			UCataclysmEnemyRarity::LoadEnemyRarityTable(), Creature->RarityStep);
		return FString::Printf(TEXT("%s (%s)"), *Creature->GetName(),
							   Rarity.IsEmpty() ? *FString::Printf(TEXT("rarity step %d"), Creature->RarityStep)
												: *Rarity);
	}
	return Attacker->GetName();
}

FString FCataclysmHitLog::WhatText(const FCataclysmHitNotice& Notice)
{
	const FString Skill = Notice.SkillName.IsNone() ? FString() : Notice.SkillName.ToString();

	// A TICK IS NAMED BY ITS AILMENT, which its effect grants rather than carries, and by the skill that applied it
	// when one did: a burn from a player's skill arrives carrying that skill.
	if (Notice.bDamageOverTime)
	{
		FString Ailment = CataclysmHitLog::AilmentIn(Notice.GrantedTags);
		if (Ailment.IsEmpty())
		{
			Ailment = CataclysmHitLog::AilmentIn(Notice.EffectTags);
		}
		if (Ailment.IsEmpty())
		{
			Ailment = TEXT("damage over time");
		}
		return Skill.IsEmpty() ? Ailment : FString::Printf(TEXT("%s of %s"), *Ailment, *Skill);
	}

	if (!Skill.IsEmpty())
	{
		return Skill;
	}

	// A BLOW THAT NAMES ITSELF: an enemy modifier's, "Infernal Brand explosion". Ruled by the coordinating session on 2026-12-05: the
	// owner died to five of them that this line called "attack", and could not tell why.
	if (!Notice.BlowName.IsNone())
	{
		return Notice.BlowName.ToString();
	}

	// NO SKILL: a creature's blow, or one returned for a blow taken. Named by the announcement's own facts. A spell
	// that fires a projectile is both a spell and ranged, and is called a spell.
	if (Notice.bIsSpell)
	{
		return TEXT("spell");
	}
	if (Notice.bIsRanged)
	{
		return TEXT("ranged attack");
	}
	if (Notice.bIsMelee)
	{
		return TEXT("melee attack");
	}
	return TEXT("attack");
}

FCataclysmHitLog::FBlow FCataclysmHitLog::BlowOf(const FCataclysmHitNotice& Notice, float HealthBefore,
												 float MaxHealth)
{
	FBlow Blow;
	Blow.Attacker = AttackerText(Notice.Attacker, Notice.Target);
	Blow.What = WhatText(Notice);
	Blow.Landed = Notice.Landed;
	Blow.ToHealth = Notice.DealtToHealth;
	Blow.ToEnergyShield = Notice.AbsorbedByShield;
	Blow.ToAbsorb = Notice.AbsorbedByTemporary;
	Blow.bCritical = Notice.bCritical;
	Blow.bBlocked = Notice.bBlocked;
	Blow.bRetaliation = Notice.bRetaliation;
	Blow.bDamageOverTime = Notice.bDamageOverTime;
	Blow.HealthBefore = HealthBefore;
	Blow.MaxHealth = MaxHealth;
	return Blow;
}

FString FCataclysmHitLog::Description(const FBlow& Blow)
{
	using CataclysmHitLog::NumberText;

	const FString Ticks = Blow.Ticks > 0
		? FString::Printf(TEXT(", %d tick%s within one second"), Blow.Ticks, Blow.Ticks == 1 ? TEXT("") : TEXT("s"))
		: FString();
	FString Out = FString::Printf(TEXT("%s from %s, %s%s: %s to health"), *NumberText(Blow.Landed), *Blow.Attacker,
								  *Blow.What, *Ticks, *NumberText(Blow.ToHealth));

	// AND WHAT THE ENERGY SHIELD AND THE TEMPORARY ABSORB TOOK, only when either took any, so a blow that met neither
	// reads as it always has. The coordinating session's ruling, 2026-12-05.
	if (Blow.ToEnergyShield > 0.0f)
	{
		Out += FString::Printf(TEXT(", %s to energy shield"), *NumberText(Blow.ToEnergyShield));
	}
	if (Blow.ToAbsorb > 0.0f)
	{
		Out += FString::Printf(TEXT(", %s to absorb"), *NumberText(Blow.ToAbsorb));
	}

	// THE FLAGS B1 NAMES, and blocked, which the announcement also carries. Only those that are true.
	if (Blow.bCritical)
	{
		Out += TEXT("; critical");
	}
	if (Blow.bBlocked)
	{
		Out += TEXT("; blocked");
	}
	if (Blow.bRetaliation)
	{
		Out += TEXT("; reflected or retaliation");
	}
	if (Blow.bDamageOverTime)
	{
		Out += TEXT("; damage over time");
	}
	return Out;
}

FString FCataclysmHitLog::Line(const FBlow& Blow)
{
	using CataclysmHitLog::NumberText;

	return FString::Printf(TEXT("%stook %s; health %s of %s before %s"), Prefix, *Description(Blow),
						   *NumberText(Blow.HealthBefore), *NumberText(Blow.MaxHealth),
						   Blow.Ticks > 0 ? TEXT("the first") : TEXT("it"));
}

FString FCataclysmHitLog::PoolsBefore(const FBlow& Blow)
{
	using CataclysmHitLog::NumberText;

	return FString::Printf(TEXT("before it: health %s of %s, energy shield %s, absorb %s"),
						   *NumberText(Blow.HealthBefore), *NumberText(Blow.MaxHealth),
						   *NumberText(Blow.EnergyShieldBefore), *NumberText(Blow.AbsorbBefore));
}

FString FCataclysmHitLog::AbilityStartLine(const AActor* Creature, FName Ability, const AActor* Target,
										   float WindUpSeconds)
{
	const FString When = WindUpSeconds > 0.0f ? FString::Printf(TEXT("landing in %.2f s"), WindUpSeconds)
											  : FString(TEXT("at once"));
	return FString::Printf(TEXT("%s%s began %s on %s, %s"), AbilityStartPrefix, *AttackerText(Creature, nullptr),
						   *Ability.ToString(), *AttackerText(Target, nullptr), *When);
}

FString FCataclysmHitLog::MinionStruckLine(const FCataclysmHitNotice& Notice)
{
	using CataclysmHitLog::NumberText;

	// A BLOW RETURNED FOR A BLOW TAKEN IS SAID AS ONE, not as the "attack" its missing flags would make it. 2026-12-20.
	const FString What = Notice.bRetaliation && !Notice.bDamageOverTime ? StruckBackText(Notice.Attacker)
																		 : WhatText(Notice);
	FString Out = FString::Printf(TEXT("%s%s by %s, %s: sent %s"), MinionStruckPrefix,
								  Notice.Target ? *Notice.Target->GetName() : TEXT("nobody"),
								  *AttackerText(Notice.Attacker, Notice.Target), *What,
								  *NumberText(Notice.Sent));
	if (Notice.bEvaded)
	{
		return Out + TEXT(", evaded");
	}
	Out += FString::Printf(TEXT(", landed %s, %s to health"), *NumberText(Notice.Landed),
						   *NumberText(Notice.DealtToHealth));
	if (Notice.bCritical)
	{
		Out += TEXT("; critical");
	}
	if (Notice.bBlocked)
	{
		Out += TEXT("; blocked");
	}
	return Out;
}

FString FCataclysmHitLog::StruckBackText(const AActor* Attacker)
{
	const ACataclysmEnemyCharacter* Creature = Cast<ACataclysmEnemyCharacter>(Attacker);
	return Creature && Creature->StrikesBackWhenHit() ? FString(TEXT("struck back (Thorns of Glass)"))
													  : FString(TEXT("struck back"));
}

FString FCataclysmHitLog::MinionDiedLine(const AActor* Minion, const FString& Kind, float MaxHealth,
										 float SecondsAlive, const FCataclysmLastBlow& Last, double NowSeconds,
										 float DamageOverTimeToHealth)
{
	using CataclysmHitLog::NumberText;

	FString Out = FString::Printf(TEXT("MINION DIED: %s (%s), maximum health %s, alive %.1f s; "),
								  Minion ? *Minion->GetName() : TEXT("nobody"), Kind.IsEmpty() ? TEXT("no type") : *Kind,
								  *NumberText(MaxHealth), SecondsAlive);
	if (!Last.IsOnRecord())
	{
		Out += TEXT("no blow on record");
	}
	else
	{
		// WHAT THE LAST BLOW WAS, from the flags it was recorded with; a strike-back as `StruckBackText` names it.
		const AActor* By = Last.Attacker.Get();
		const FString What = Last.bDamageOverTime ? FString(TEXT("damage over time"))
							 : Last.bRetaliation  ? StruckBackText(By)
							 : Last.bIsSpell	  ? FString(TEXT("spell"))
							 : Last.bIsRanged	  ? FString(TEXT("ranged attack"))
							 : Last.bIsMelee	  ? FString(TEXT("melee attack"))
												  : FString(TEXT("attack"));
		Out += FString::Printf(TEXT("last struck by %s, %s, %s to health, %.1f s before"), *AttackerText(By, Minion),
							   *What, *NumberText(Last.DealtToHealth),
							   static_cast<float>(FMath::Max(0.0, NowSeconds - Last.WorldSeconds)));
	}
	return Out + FString::Printf(TEXT("; damage over time took %s health in all"),
								 *NumberText(DamageOverTimeToHealth));
}

FString FCataclysmHitLog::OutgoingLine(const FCataclysmHitNotice& Notice)
{
	using CataclysmHitLog::NumberText;

	// ON WHOM, named as a blow taken names who struck: a creature with its rarity, "itself" for a blow the character
	// dealt itself (Echo Chamber's copy), "nobody" when no target was named.
	FString Out = FString::Printf(TEXT("%s%s on %s: sent %s"), OutgoingPrefix, *WhatText(Notice),
								  *AttackerText(Notice.Target, Notice.Attacker), *NumberText(Notice.Sent));
	if (Notice.bEvaded)
	{
		return Out + TEXT(", evaded");
	}
	Out += FString::Printf(TEXT(", landed %s, %s to health"), *NumberText(Notice.Landed),
						   *NumberText(Notice.DealtToHealth));

	// THE FLAGS A BLOW TAKEN SAYS, but damage over time, which this line is never said for.
	if (Notice.bCritical)
	{
		Out += TEXT("; critical");
	}
	if (Notice.bBlocked)
	{
		Out += TEXT("; blocked");
	}
	if (Notice.bRetaliation)
	{
		Out += TEXT("; reflected or retaliation");
	}
	return Out;
}

FString FCataclysmHitLog::CreatureDeathLine(const AActor* Creature, float Health, float MaxHealth,
											const AActor* LastStruckBy)
{
	using CataclysmHitLog::NumberText;

	// THE CREATURE AS A BLOW'S LINE NAMES IT, with its rarity; WHO STRUCK LAST AS A BLOW'S LINE NAMES AN ATTACKER, so
	// "itself" for a creature that dealt its own last blow.
	const FString StruckBy = LastStruckBy != nullptr
		? AttackerText(LastStruckBy, Creature)
		: FString(TEXT("nobody on record"));
	return FString::Printf(TEXT("%s%s at %s of %s health; last struck by %s"), CreatureDeathPrefix,
						   *AttackerText(Creature, nullptr), *NumberText(Health), *NumberText(MaxHealth), *StruckBy);
}

TArray<FString> FCataclysmHitLog::Note(const FCataclysmHitNotice& Notice, float HealthBefore, float MaxHealth,
									   double Now, float EnergyShieldBefore, float AbsorbBefore)
{
	// THE TOTALS THAT HAVE RUN OUT FIRST, so the lines come out in the order the blows were taken.
	TArray<FString> Lines = Due(Now);

	if (Notice.Landed <= 0.0f)
	{
		return Lines;
	}

	FBlow Blow = BlowOf(Notice, HealthBefore, MaxHealth);
	Blow.EnergyShieldBefore = EnergyShieldBefore;
	Blow.AbsorbBefore = AbsorbBefore;
	LastBlow = Blow;
	LastBlowAt = Now;
	bLastBlowTookTheHealthLeft = Blow.ToHealth > 0.0f && Blow.ToHealth >= HealthBefore;

	if (!Blow.bDamageOverTime)
	{
		Lines.Add(Line(Blow));
		return Lines;
	}

	// ONE TOTAL PER ATTACKER AND AILMENT. A tick that reaches a total `Due` has just closed opens a new one.
	const FString Key = Blow.Attacker + TEXT("|") + Blow.What;
	if (FTotal* Open = Totals.FindByPredicate([&Key](const FTotal& Total) { return Total.Key == Key; }))
	{
		Open->Sum.Landed += Blow.Landed;
		Open->Sum.ToHealth += Blow.ToHealth;
		Open->Sum.ToEnergyShield += Blow.ToEnergyShield;
		Open->Sum.ToAbsorb += Blow.ToAbsorb;
		Open->Sum.bCritical |= Blow.bCritical;
		Open->Sum.bBlocked |= Blow.bBlocked;
		Open->Sum.bRetaliation |= Blow.bRetaliation;
		++Open->Sum.Ticks;
	}
	else
	{
		FTotal Opened;
		Opened.Key = Key;
		Opened.Sum = Blow;
		Opened.Sum.Ticks = 1;
		Opened.OpenedAt = Now;
		Totals.Add(MoveTemp(Opened));
	}
	return Lines;
}

TArray<FString> FCataclysmHitLog::Due(double Now)
{
	TArray<FString> Lines;
	for (int32 Index = 0; Index < Totals.Num();)
	{
		if (Now - Totals[Index].OpenedAt >= WindowSeconds)
		{
			Lines.Add(Line(Totals[Index].Sum));
			Totals.RemoveAt(Index);
		}
		else
		{
			++Index;
		}
	}
	return Lines;
}

TArray<FString> FCataclysmHitLog::All()
{
	TArray<FString> Lines;
	for (const FTotal& Total : Totals)
	{
		Lines.Add(Line(Total.Sum));
	}
	Totals.Reset();
	return Lines;
}

FString FCataclysmHitLog::DeathClause(double Now) const
{
	// THE SAME MOMENT: the death is handled inside the write of the blow that killed, which is announced, and so
	// noted here, just before that write. A blow noted at another moment did not kill.
	if (bLastBlowTookTheHealthLeft && LastBlowAt == Now)
	{
		// AND WHAT IT MET: the health, the energy shield and the temporary absorb before it. Issue #3016.
		return TEXT("the killing blow: ") + Description(LastBlow) + TEXT("; ") + PoolsBefore(LastBlow);
	}

	const FString Other = TEXT("no blow killed it: health reached zero another way (a cost, a debt or a direct write)");
	if (LastBlowAt < 0.0)
	{
		return Other + TEXT("; no blow had been taken");
	}
	return FString::Printf(TEXT("%s; the last blow taken was %s, %.1f s earlier"), *Other, *Description(LastBlow),
						   Now - LastBlowAt);
}
