// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmDeathLookParts.h"

#include "AbilitySystem/CataclysmDeathGraves.h"
#include "AbilitySystem/CataclysmDeathWorn.h"
#include "AbilitySystem/CataclysmDebuffs.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmMinionBodyRows.h"
#include "AbilitySystem/CataclysmModelLook.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "Character/CataclysmFloorSourceCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "TimerManager.h"

namespace CataclysmDeathLookParts
{
double HeightOf(const AActor* Body)
{
	if (const ACataclysmMinion* Servant = Cast<ACataclysmMinion>(Body))
	{
		// ITS CAPSULE IS SMALLER THAN ITS BODY: `SkeletalSize` is beside a figure of 180 cm for each of Death's.
		for (const FCataclysmMinionBody& Row : CataclysmMinionBodyRows::Death())
		{
			if (Row.Skeletal && Servant->TypeName == Row.TypeName)
			{
				return BodyCm * Row.SkeletalSize * Servant->GetActorScale3D().Z;
			}
		}
	}
	return Body ? FMath::Max(80.0, 2.0 * Body->GetSimpleCollisionHalfHeight()) : 180.0;
}

ACharacter* EnemyOf(const FScene& Scene)
{
	return const_cast<ACharacter*>(Cast<ACharacter>(Scene.Place.Body));
}

/** One sign by itself, held by this look. */
void ShowSign(const FScene& Scene, const FCataclysmDeathSignAsk& Ask, const FCataclysmModelHold& Holds)
{
	Scene.Shown.Add(FCataclysmDeathSigns::Show(Scene.User, MakeArrayView(&Ask, 1), Holds));
}

// RIME, ROT, ASH AND THE SOUL HALF OUT EACH SAY ONE THING OF AN ENEMY, AND STAY FOR AS LONG AS THAT IS TRUE OF IT, whoever made it so
// (ruled 2026-12-23): slowed, healed by nothing, dealing less, resisting less. So none of them ends with the look of the blow that brought it,
// and nothing else that blow left keeps it. What belongs to one skill, as Death Rattle's string of bones does, ends with that skill's own effect.
const FName KeptRime(TEXT("Rime"));
const FName KeptRot(TEXT("Rot"));
const FName KeptSoul(TEXT("Soul"));
const FName KeptAsh(TEXT("Ash"));

/** Grey rot round the wound for as long as this enemy carries Necrosis. A quarter of the body, so that a large one shows it as well as a small one. */
void RotTheWound(const FScene& Scene, float Share)
{
	ACharacter* Enemy = EnemyOf(Scene);
	USkeletalMeshComponent* Body = Enemy ? Enemy->GetMesh() : nullptr;
	ACataclysmDeathWorn* Worn = Body ? ACataclysmDeathWorn::In(&Scene.World) : nullptr;
	if (!Worn)
	{
		return;
	}
	FCataclysmDeathSigns::Rot(*Body, Scene.Place.At, static_cast<float>(HeightOf(Enemy)) * Share, 0.0f);
	Worn->KeepWhile(*Enemy, KeptRot, UCataclysmDebuffs::NecrosisTag(), [Rots = TWeakObjectPtr<USkeletalMeshComponent>(Body)]
	{
		if (Rots.IsValid())
		{
			FCataclysmDeathSigns::EndRot(*Rots);
		}
	});
}

/** Dry ash for as long as this enemy is weakened, by whichever skill. IT IS NO PART OF THIS LOOK: the rot of the same blow lasts longer. */
void AshWhileWeakened(const FScene& Scene)
{
	ACharacter* Enemy = EnemyOf(Scene);
	// A THING IS NO BODY: a rift, an altar or a standard gets nothing, also when its model has a skeleton.
	USkeletalMeshComponent* Body = Enemy && !Enemy->IsA<ACataclysmFloorSourceCharacter>() ? Enemy->GetMesh() : nullptr;
	ACataclysmDeathWorn* Worn = Body ? ACataclysmDeathWorn::In(&Scene.World) : nullptr;
	if (!Worn || !FCataclysmDeathSigns::Ash(*Body, 0.0f))
	{
		return;
	}
	Worn->KeepWhile(*Enemy, KeptAsh, UCataclysmDebuffs::WeakenTag(), [Its = TWeakObjectPtr<USkeletalMeshComponent>(Body)]
	{
		if (Its.IsValid())
		{
			FCataclysmDeathSigns::EndAsh(*Its);
		}
	}, FCataclysmDeathSigns::MostAshen);
}

/** An enemy whose soul was struck: it hangs half out, away from where the knife came from, for as long as it resists less. ONE THAT HANGS OUT
 *  ALREADY stays as it is, also when the knife passes again on its way back. */
void SoulOut(const FScene& Scene)
{
	ACharacter* Enemy = EnemyOf(Scene);
	ACataclysmDeathWorn* Worn = Enemy ? ACataclysmDeathWorn::In(&Scene.World) : nullptr;
	if (!Worn || Worn->IsKept(*Enemy, KeptSoul))
	{
		return;
	}
	if (USkeletalMeshComponent* Soul = FCataclysmDeathSigns::SoulOutOf(*Enemy, Scene.Place.At - Scene.Place.Toward))
	{
		Worn->KeepWhile(*Enemy, KeptSoul, UCataclysmSkillShapes::StatusTagFor(TEXT("Shred")), [Its = TWeakObjectPtr<USkeletalMeshComponent>(Soul)]
		{
			if (Its.IsValid())
			{
				FCataclysmDeathSigns::PutTheSoulBack(*Its);
			}
		});
	}
}

/** Rime at its feet for as long as it is slowed. LAID AGAIN IT STAYS and lasts longer; when the slow ends it cracks off. */
void RimeWhileSlowed(const FScene& Scene, ACharacter& Enemy, float SlowedByPercent)
{
	USkeletalMeshComponent* Body = Enemy.GetMesh();
	ACataclysmDeathWorn* Worn = Body ? ACataclysmDeathWorn::In(&Scene.World) : nullptr;
	if (!Worn)
	{
		return;
	}
	FCataclysmDeathSigns::Rime(*Body, FCataclysmDeathSigns::RimeFor(SlowedByPercent), 0.0f);
	Worn->KeepWhile(Enemy, KeptRime, UCataclysmDebuffs::CrippleTag(),
					[Its = TWeakObjectPtr<USkeletalMeshComponent>(Body), Whose = TWeakObjectPtr<const AActor>(&Scene.User), Row = Scene.SkillRow]
	{
		const AActor* Wearer = Its.IsValid() ? Its->GetOwner() : nullptr;
		if (!Wearer)
		{
			return;
		}
		FCataclysmDeathSigns::EndRime(*Its);
		// CRACKING SAYS THAT THE SLOW IS OVER, so not where it only makes room for a newer one.
		if (Whose.IsValid() && !UCataclysmSkillEffects::IsDead(Wearer) && !UCataclysmSkillEffects::HasTag(Wearer, UCataclysmDebuffs::CrippleTag()))
		{
			FCataclysmVisualPlace Legs;
			Legs.At = Legs.Toward = Wearer->GetActorLocation();
			Legs.Body = Wearer;
			FCataclysmSkillVisuals::Play(Whose.Get(), Row, RimeCracksOff, Death, Legs);
		}
	});
}

void NoPlainBody(ACataclysmMinion& Minion)
{
	if (Minion.PlaceholderBody)
	{
		Minion.PlaceholderBody->SetStaticMesh(nullptr);
	}
}

/** Who dies of it gives its breath to the user: "Every enemy it kills gives you 2 more Fervour". */
void BreathOfTheKilled(const FScene& Scene)
{
	const ACharacter* Enemy = EnemyOf(Scene);
	if (!Enemy)
	{
		return;
	}
	const auto Breathe = [Row = Scene.SkillRow, bDevice = Scene.Place.bFromADevice](const AActor& User, const FVector& From)
	{
		FCataclysmVisualPlace Way;
		Way.At = From;
		Way.Toward = User.GetActorLocation();
		Way.bFromADevice = bDevice;
		FCataclysmSkillVisuals::Play(&User, Row, BreathToTheUser, Death, Way);
	};
	const FVector From = Enemy->GetActorLocation() + FVector(0.0, 0.0, 30.0);
	if (UCataclysmSkillEffects::IsDead(Enemy))
	{
		Breathe(Scene.User, From);
		return;
	}
	// THE DEATH MAY BE COUNTED A MOMENT AFTER THE BLOW IS DRAWN.
	Scene.Shown.Every(0.05f, [Breathe, From, Who = TWeakObjectPtr<const AActor>(Enemy), Whose = TWeakObjectPtr<const AActor>(&Scene.User), bDone = false](
								 ACataclysmDeathShown&) mutable
	{
		if (!bDone && Whose.IsValid() && (!Who.IsValid() || UCataclysmSkillEffects::IsDead(Who.Get())))
		{
			bDone = true;
			Breathe(*Whose, From);
		}
	});
}

/** Where one of the user's own dead climbs out: a grave as long as its body, its foot toward the user. NOT DEEP, like all but three of Death's. */
static void GraveOf(const FScene& Scene, bool bBrokeOpen)
{
	constexpr double LongShare = 1.12;
	constexpr double WideShare = 0.48;
	constexpr float OpenSeconds = 2.8f;
	const double High = HeightOf(Scene.Place.Body);
	const FVector Toward = Scene.User.GetActorLocation();
	Scene.Shown.Add(FCataclysmDeathGraves::Earth(Scene.User, Scene.Place.At, FVector::Dist2D(Toward, Scene.Place.At) > 20.0 ? Toward : Scene.Place.At + FVector::ForwardVector,
												 static_cast<float>(High * LongShare), static_cast<float>(High * WideShare), /*bFrozen=*/false, OpenSeconds, {}, bBrokeOpen));
}

void GraveUnder(const FScene& Scene)
{
	GraveOf(Scene, /*bBrokeOpen=*/false);
}

void BrokenGraveUnder(const FScene& Scene)
{
	GraveOf(Scene, /*bBrokeOpen=*/true);
}

bool IsTheUsersOwnSwing(const FScene& Scene)
{
	return !Scene.Place.bFromADevice && !Scene.Place.bFromACopy;
}

void StandsUntilTheBlow(FStandsForEachUser& Standing, const FScene& Scene, ACataclysmModelLook& Look)
{
	constexpr float WaitsForTheBlowSeconds = 0.15f;
	for (auto It = Standing.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid() || !It.Value().IsValid())
		{
			It.RemoveCurrent();
		}
	}
	const TWeakObjectPtr<const AActor> Whose(&Scene.User);
	const TWeakObjectPtr<ACataclysmModelLook> Its(&Look);
	if (const TWeakObjectPtr<ACataclysmModelLook>* Before = Standing.Find(Whose))
	{
		(*Before)->Close();
	}
	Standing.Add(Whose, Its);
	Scene.Shown.AtTheEnd([All = &Standing, Its, Whose]
	{
		UWorld* World = Its.IsValid() ? Its->GetWorld() : nullptr;
		if (!World)
		{
			return;
		}
		FTimerHandle Then;
		World->GetTimerManager().SetTimer(Then, FTimerDelegate::CreateWeakLambda(Its.Get(), [All, Its, Whose]
		{
			const TWeakObjectPtr<ACataclysmModelLook>* Still = All->Find(Whose);
			if (Still && *Still == Its)
			{
				All->Remove(Whose);
				Its->Close();
			}
		}), WaitsForTheBlowSeconds, /*bLoop=*/false);
	});
}

ACataclysmModelLook* TakenByTheBlow(FStandsForEachUser& Standing, const FScene& Scene)
{
	TWeakObjectPtr<ACataclysmModelLook> Before;
	if (IsTheUsersOwnSwing(Scene))
	{
		Standing.RemoveAndCopyValue(&Scene.User, Before);
	}
	return Before.IsValid() && !Before->IsEnding() ? Before.Get() : nullptr;
}
}
