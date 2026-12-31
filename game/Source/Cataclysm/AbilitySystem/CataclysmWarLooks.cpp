// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmWarLooks.h"

#include "AbilitySystem/CataclysmEffectPlacement.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "AbilitySystem/CataclysmWarPaint.h"
#include "AbilitySystem/CataclysmWarWorn.h"
#include "Algo/Find.h"
#include "Components/StaticMeshComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"

namespace CataclysmWarLooksFile
{
	using EMoment = ECataclysmVisualMoment;
	using ESign = ECataclysmWarSign;

	/** One sign of one skill at one moment. */
	struct FRow
	{
		const TCHAR* SkillRow;
		EMoment Moment;
		ESign Sign;
		/** How strong. HOW MANY PLATES hang, the enemy's state says (`FCataclysmWarWorn::PlatesSaid`). */
		int32 Steps;
	};

	constexpr FRow Signs[] = {
		{TEXT("War_Sword_Support"), EMoment::While, ESign::RoundShield, 1},
		{TEXT("War_Sword_Heavy"), EMoment::Wound, ESign::Plates, 1},
		{TEXT("War_Sword_Heavy"), EMoment::Wound, ESign::OpenCut, 2},
		{TEXT("War_Sword_Ultimate"), EMoment::Wound, ESign::Plates, 1},
		{TEXT("War_Sword_Ultimate"), EMoment::Wound, ESign::OpenCut, 1},
		{TEXT("War_Sword_Special"), EMoment::Wound, ESign::StuckSword, 1},
		// CRIPPLED BY 30 PERCENT: clods to the knees, as the page says.
		{TEXT("War_Sword_Special"), EMoment::Wound, ESign::Earth, 2},
		// THE USER'S SIDE wears cloth inside the aura, near Fortress and behind Shield Wall.
		{TEXT("War_All_Aura"), EMoment::Sheltered, ESign::BannerCloth, 1},
		{TEXT("War_Shield_Ultimate"), EMoment::Sheltered, ESign::BannerCloth, 1},
		{TEXT("War_Shield_Special"), EMoment::Sheltered, ESign::BannerCloth, 1},
		// AND ON AN ENEMY INSIDE THE AURA.
		{TEXT("War_All_Aura"), EMoment::Cursed, ESign::Plates, 1},
		{TEXT("War_All_Aura"), EMoment::Cursed, ESign::Earth, 1},
	};

	/** One model that is no sign: what flies, and what is pushed along. */
	struct FGear
	{
		const TCHAR* SkillRow;
		EMoment Moment;
		const TCHAR* Model;
		const TCHAR* Material;
		/** From the place it hangs on, ahead. On the floor when it stands there. */
		float AheadCm;
		bool bOnTheFloor;
		/** The material's first number of shape (`tools/war_sign_moves.py`). */
		float First;
		/** As that file's `CLOSING`. */
		float ClosingSeconds;
		bool bStaysWhereItEnds;
		/** What stopped in a wall: it hangs on nothing, points the way it flew, and flies out again at the moment that is not `Stuck`. */
		bool bSticks = false;
		/** Its place goes with the user and the way it faces does not: a user who turns inside the ring must not turn the ring. */
		bool bKeepsItsFacing = false;
	};

	constexpr FGear Gear[] = {
		// SKIRMISH: the sword turns over four times a second. It flies at 24 metres a second, so it turns twice over its whole way.
		{TEXT("War_Sword_Special"), EMoment::Flight, TEXT("/Game/Effects/Meshes/SM_War_ThrownSword.SM_War_ThrownSword"),
		 TEXT("/Game/Effects/Materials/M_War_Blade.M_War_Blade"), 0.0f, false, 4.0f, 0.9f, false},
		// BLADESTORM'S ENCHANTMENT throws the same short swords.
		{TEXT("War_Sword_Ultimate"), EMoment::Flight, TEXT("/Game/Effects/Meshes/SM_War_ThrownSword.SM_War_ThrownSword"),
		 TEXT("/Game/Effects/Materials/M_War_Blade.M_War_Blade"), 0.0f, false, 4.0f, 0.9f, false},
		// FORTRESS: eight shields round the user. At its end they fall over where they stand, or, with the enchantment, fly as far as it strikes.
		{TEXT("War_Shield_Ultimate"), EMoment::While, TEXT("/Game/Effects/Meshes/SM_War_RingOfShields.SM_War_RingOfShields"),
		 TEXT("/Game/Effects/Materials/M_War_Ring.M_War_Ring"), 0.0f, true, 0.0f, 1.1f, true, false, true},
		{TEXT("War_Shield_Ultimate"), EMoment::AllRound, TEXT("/Game/Effects/Meshes/SM_War_RingOfShields.SM_War_RingOfShields"),
		 TEXT("/Game/Effects/Materials/M_War_Ring.M_War_Ring"), 0.0f, true, 600.0f, 1.1f, true, false, true},
		// SHIELD CHARGE: the heap reaches its height in the second the run lasts, and collapses where the run ended.
		{TEXT("War_Shield_Movement"), EMoment::Carried, TEXT("/Game/Effects/Meshes/SM_War_Heap.SM_War_Heap"),
		 TEXT("/Game/Effects/Materials/M_War_Heap.M_War_Heap"), 52.0f, true, 1.0f, 1.9f, true},
		// SHIELD WALL: a bolt for each shot that stopped in the boards. It drops out as they fold; with the enchantment it flies 2 metres.
		{TEXT("War_Shield_Special"), EMoment::Stuck, TEXT("/Game/Effects/Meshes/SM_War_StuckBolt.SM_War_StuckBolt"),
		 TEXT("/Game/Effects/Materials/M_War_Bolt.M_War_Bolt"), 0.0f, false, 0.0f, 1.2f, true, true},
		{TEXT("War_Shield_Special"), EMoment::AllRound, TEXT("/Game/Effects/Meshes/SM_War_StuckBolt.SM_War_StuckBolt"),
		 TEXT("/Game/Effects/Materials/M_War_Bolt.M_War_Bolt"), 0.0f, false, 200.0f, 1.2f, true, true},
	};

	/** WHAT ONE `Begin` HAS PUT ON A BODY. Several looks, one for each limb, and only the first of them is the actor the caller holds. */
	struct FWorn
	{
		TWeakObjectPtr<const AActor> On;
		FName SkillRow;
		EMoment Moment = EMoment::Wound;
		TArray<TWeakObjectPtr<ACataclysmModelLook>> Looks;
		/** The frame in which it was told to end; 0 while it was not. */
		uint64 EndedInFrame = 0;
		/** Where what sticks in a wall stands, `On` is then the one who raised it; and the way a ring faces. */
		FTransform Stands;
	};

	TMap<TWeakObjectPtr<AActor>, FWorn>& AllWorn()
	{
		static TMap<TWeakObjectPtr<AActor>, FWorn> Now;
		return Now;
	}

	/** Long enough ago that nothing of it still moves into its place. */
	constexpr float SettledSeconds = -10.0f;

	/** BRACED GUARD: each blow it takes leaves a dent in the shield. */
	bool Dents(FName SkillRow, TOptional<EMoment> Moment)
	{
		return SkillRow == FName(TEXT("War_Shield_Support")) && (!Moment || *Moment == EMoment::Blocked);
	}

	/** COMBAT STANCE: sparks jump from the rim of the shield it is held with, when it begins, at each attack and at the sweep. */
	const TCHAR* const RimSparks = TEXT("/Game/Effects/Systems/Skills/NS_War_Rim.NS_War_Rim");
	bool SparksFromTheRim(FName SkillRow, TOptional<EMoment> Moment)
	{
		return SkillRow == FName(TEXT("War_Sword_Support"))
			&& (!Moment || *Moment == EMoment::While || *Moment == EMoment::AsItLands || *Moment == EMoment::AllRound);
	}

	/** At another place of the rim each time. Made about its own middle, with +X leading out of the shield. */
	void SparkFromTheRim(const AActor& User)
	{
		++FCataclysmWarLooks::SparksAsked;
		// BEFORE WHAT WARNS OF A BLOW, as every effect of a skill is (`CataclysmSkillVisuals.cpp`).
		constexpr int32 BeforeWarnings = -10;
		UNiagaraSystem* const System = FCataclysmReadyAssets::Get<UNiagaraSystem>(RimSparks);
		const FCataclysmWarSigns::FRim Rim = FCataclysmWarSigns::RimOfTheStance(User, FMath::FRand());
		if (!System || !Rim.On)
		{
			return;
		}
		if (UNiagaraComponent* const Shown = UNiagaraFunctionLibrary::SpawnSystemAttached(System, Rim.On, Rim.Bone, Rim.At, Rim.Out.Rotation(),
																						  EAttachLocation::KeepWorldPosition, /*bAutoDestroy=*/true))
		{
			Shown->SetTranslucentSortPriority(BeforeWarnings);
		}
	}

	/**
	 * Whether this body holds up the stance's own shield, or its cloth on a real one, now or while that still falls. NOT WHEN A TRAP OR A GADGET GAVE
	 * THE STANCE: the user's arm is empty then, and sparks would jump from nothing.
	 */
	bool HoldsTheStance(const AActor& User)
	{
		for (const TPair<TWeakObjectPtr<AActor>, FWorn>& Each : AllWorn())
		{
			if (Each.Value.On == &User && Each.Value.Moment == EMoment::While && SparksFromTheRim(Each.Value.SkillRow, EMoment::While)
				&& Each.Value.Looks.ContainsByPredicate([](const TWeakObjectPtr<ACataclysmModelLook>& One) { return One.IsValid(); }))
			{
				return true;
			}
		}
		return false;
	}

	bool Has(FName SkillRow, TOptional<EMoment> Moment)
	{
		if (Dents(SkillRow, Moment) || SparksFromTheRim(SkillRow, Moment))
		{
			return true;
		}
		const auto Is = [&](const auto& Row) { return SkillRow == FName(Row.SkillRow) && (!Moment || *Moment == Row.Moment); };
		for (const FRow& Row : Signs)
		{
			if (Is(Row))
			{
				return true;
			}
		}
		for (const FGear& Row : Gear)
		{
			if (Is(Row))
			{
				return true;
			}
		}
		return false;
	}

	TArray<FString> FilesOf(FName SkillRow)
	{
		TArray<ESign> Its;
		for (const FRow& Row : Signs)
		{
			if (SkillRow == FName(Row.SkillRow))
			{
				Its.AddUnique(Row.Sign);
			}
		}
		TArray<FString> Files = FCataclysmWarSigns::FilesOf(Its);
		for (const FGear& Row : Gear)
		{
			if (SkillRow == FName(Row.SkillRow))
			{
				Files.AddUnique(Row.Model);
				Files.AddUnique(Row.Material);
			}
		}
		if (Dents(SkillRow, {}))
		{
			Files.Add(FCataclysmWarPaint::DentsFile());
		}
		if (SparksFromTheRim(SkillRow, {}))
		{
			Files.Add(RimSparks);
		}
		return Files;
	}

	void ShowGear(const FGear& Row, const AActor& User, const FCataclysmVisualPlace& Place, USceneComponent& On, FWorn& Worn, float LateSeconds = 0.0f,
				  const TOptional<FQuat>& Faced = {})
	{
		const FRotator Faces = Faced ? Faced->Rotator() : FRotator(0.0, On.GetComponentRotation().Yaw, 0.0);
		FCataclysmModelPiece Piece;
		Piece.Model = Row.Model;
		Piece.Material = Row.Material;
		Piece.Stands = FTransform(Faces, Place.At + Faces.Vector() * Row.AheadCm);
		Piece.LengthCm = Row.First;
		Piece.SizeCm = 0.0f;
		Piece.LateSeconds = LateSeconds;
		if (Row.bOnTheFloor)
		{
			Piece.OverTheFloorCm = 0.0f;
			// WHAT STANDS ON THE FLOOR here is as high as a hip.
			Piece.bCastsShadow = true;
		}
		FCataclysmModelHold Holds;
		Holds.On = &On;
		Holds.ClosingSeconds = Row.ClosingSeconds;
		Holds.bStaysWhereItEnds = Row.bStaysWhereItEnds;
		Holds.bKeepsItsDirection = Row.bKeepsItsFacing;
		if (ACataclysmModelLook* const Look = ACataclysmModelLook::Show(User, MakeArrayView(&Piece, 1), Holds))
		{
			Worn.Looks.Add(Look);
			if (Row.bKeepsItsFacing)
			{
				Worn.Stands = Piece.Stands;
			}
			if (Row.Moment == EMoment::Flight && On.GetOwner())
			{
				// IN PLACE OF THE PLAYER'S OWN SWORD, which the shot is drawn as and which stays in the hand here.
				for (UStaticMeshComponent* const Usual : TInlineComponentArray<UStaticMeshComponent*>(On.GetOwner()))
				{
					if (Usual != &On)
					{
						Usual->SetVisibility(false);
					}
				}
			}
		}
	}

	/** One bolt in a wall, or the same as it leaves: then it is there from the first moment, still, and ends at once. */
	ACataclysmModelLook* ShowStuck(const FGear& Row, const AActor& User, const FTransform& Stands, bool bLeaves)
	{
		FCataclysmModelPiece Piece;
		Piece.Model = Row.Model;
		Piece.Material = Row.Material;
		Piece.Stands = Stands;
		Piece.LengthCm = Row.First;
		// HOW FAR IT FALLS. With no floor under it, as far as from a chest.
		const FVector At = Stands.GetLocation();
		float FloorZ = static_cast<float>(At.Z) - 100.0f;
		CataclysmEffectPlacement::FloorSurfaceUnder(User.GetWorld(), At, FloorZ);
		Piece.SizeCm = static_cast<float>(At.Z) - FloorZ;
		Piece.LateSeconds = bLeaves ? SettledSeconds : 0.0f;
		FCataclysmModelHold Holds;
		Holds.ClosingSeconds = Row.ClosingSeconds;
		Holds.bStaysWhereItEnds = Row.bStaysWhereItEnds;
		ACataclysmModelLook* const Look = ACataclysmModelLook::Show(User, MakeArrayView(&Piece, 1), Holds);
		if (Look && bLeaves)
		{
			Look->Close();
		}
		return Look;
	}

	/** THE BOARDS SLAM SHUT: whatever sticks in this one's walls, or has just begun to drop out of them, goes unseen and flies out instead. */
	void FliesOut(const FGear& Row, const AActor& User)
	{
		TArray<FTransform> Out;
		for (auto It = AllWorn().CreateIterator(); It; ++It)
		{
			const FWorn& Before = It.Value();
			if (Before.On != &User || Before.SkillRow != FName(Row.SkillRow) || Before.Moment != EMoment::Stuck)
			{
				continue;
			}
			if (AActor* const One = It.Key().Get())
			{
				Out.Add(Before.Stands);
				One->Destroy();
			}
			It.RemoveCurrent();
		}
		for (const FTransform& Stands : Out)
		{
			ShowStuck(Row, User, Stands, /*bLeaves=*/true);
		}
	}

	/**
	 * ONE THING IS SHOWN ONCE: what stands round the user flies apart. What stood there goes unseen, and the same is there in its place, settled, and
	 * falls at once.
	 */
	void Play(const AActor& User, FName SkillRow, EMoment Moment, FName, const FCataclysmVisualPlace& Place)
	{
		if (Dents(SkillRow, Moment))
		{
			FCataclysmWarPaint::Dent(User);
			return;
		}
		// NOT AT A BLOW THAT A TRAP, A GADGET OR A COPY STRIKES: the user's own arm does nothing then.
		if (SparksFromTheRim(SkillRow, Moment) && !Place.bFromADevice && !Place.bFromACopy && HoldsTheStance(User))
		{
			SparkFromTheRim(User);
		}
		USceneComponent* const On = User.GetRootComponent();
		for (const FGear& Row : Gear)
		{
			if (!On || SkillRow != FName(Row.SkillRow) || Moment != Row.Moment)
			{
				continue;
			}
			if (Row.bSticks)
			{
				FliesOut(Row, User);
				continue;
			}
			TOptional<FQuat> Stood;
			for (TPair<TWeakObjectPtr<AActor>, FWorn>& Each : AllWorn())
			{
				if (Each.Value.On == &User && Each.Value.SkillRow == SkillRow && Each.Value.Moment == EMoment::While)
				{
					Stood = Each.Value.Stands.GetRotation();
					for (const TWeakObjectPtr<ACataclysmModelLook>& One : Each.Value.Looks)
					{
						if (One.IsValid())
						{
							One->Destroy();
						}
					}
				}
			}
			FWorn Falls;
			ShowGear(Row, User, Place, *On, Falls, SettledSeconds, Stood);
			for (const TWeakObjectPtr<ACataclysmModelLook>& One : Falls.Looks)
			{
				if (One.IsValid())
				{
					One->Close();
				}
			}
		}
	}

	AActor* Begin(const AActor& User, FName SkillRow, EMoment Moment, FName, const FCataclysmVisualPlace& Place, USceneComponent* On)
	{
		if (Moment == EMoment::Stuck)
		{
			const FGear* const Row = Algo::FindByPredicate(Gear, [&](const FGear& One) { return SkillRow == FName(One.SkillRow) && One.Moment == Moment; });
			FWorn Sticks;
			Sticks.On = &User;
			Sticks.SkillRow = SkillRow;
			Sticks.Moment = Moment;
			// THE WAY IT FLEW, and no two alike: a few degrees up, down or aside.
			const FRotator Flew = (Place.At - Place.Toward).Rotation() + FRotator(FMath::FRandRange(-9.0f, 5.0f), FMath::FRandRange(-6.0f, 6.0f), 0.0f);
			Sticks.Stands = FTransform(Flew, Place.At);
			ACataclysmModelLook* const Bolt = Row ? ShowStuck(*Row, User, Sticks.Stands, /*bLeaves=*/false) : nullptr;
			if (Bolt)
			{
				Sticks.Looks.Add(Bolt);
				AllWorn().Add(Bolt, MoveTemp(Sticks));
			}
			return Bolt;
		}
		if (!On || !On->GetOwner())
		{
			// NOTHING ELSE OF WAR'S STANDS AT A MERE PLACE. The ring of an aura whose enemy died is only its dust.
			return nullptr;
		}
		AActor& Body = *On->GetOwner();
		FWorn Worn;
		Worn.On = &Body;
		Worn.SkillRow = SkillRow;
		Worn.Moment = Moment;
		// BEGUN AGAIN BY THE SAME SKILL, the caller has just ended the one before, in this same frame: that goes unseen, and does not fall beside the new one.
		for (auto It = AllWorn().CreateIterator(); It; ++It)
		{
			if (!It.Key().IsValid())
			{
				It.RemoveCurrent();
				continue;
			}
			const FWorn& Before = It.Value();
			if (Before.On == &Body && Before.SkillRow == SkillRow && Before.Moment == Moment && Before.EndedInFrame == GFrameCounter)
			{
				for (const TWeakObjectPtr<ACataclysmModelLook>& One : Before.Looks)
				{
					if (One.IsValid())
					{
						One->Destroy();
					}
				}
				It.RemoveCurrent();
			}
		}
		for (FCataclysmWarSignAsk& Ask : FCataclysmWarLooks::SignsFor(SkillRow, Moment))
		{
			if (!Place.Toward.Equals(Place.At))
			{
				Ask.From = Body.GetActorLocation() + (Place.Toward - Place.At).GetSafeNormal() * 300.0;
			}
			if (FCataclysmWarWorn::Follows(Ask.Sign))
			{
				// ITS STATE KEEPS IT AND ENDS IT, and the caller has nothing to end.
				FCataclysmWarWorn::PutOn(Body, Ask, Place.LaidSeconds);
				continue;
			}
			for (ACataclysmModelLook* const Look : FCataclysmWarSigns::Show(User, Body, Ask))
			{
				Worn.Looks.Add(Look);
			}
		}
		if (SparksFromTheRim(SkillRow, Moment) && !Worn.Looks.IsEmpty())
		{
			SparkFromTheRim(Body);
		}
		for (const FGear& Row : Gear)
		{
			if (SkillRow == FName(Row.SkillRow) && Moment == Row.Moment)
			{
				ShowGear(Row, User, Place, *On, Worn);
			}
		}
		if (Worn.Looks.IsEmpty())
		{
			return nullptr;
		}
		AActor* const First = Worn.Looks[0].Get();
		AllWorn().Add(First, MoveTemp(Worn));
		return First;
	}

	bool End(AActor& Shown)
	{
		FWorn* const Worn = AllWorn().Find(&Shown);
		if (!Worn)
		{
			return false;
		}
		if (Worn->EndedInFrame == 0)
		{
			Worn->EndedInFrame = GFrameCounter;
			for (const TWeakObjectPtr<ACataclysmModelLook>& One : Worn->Looks)
			{
				if (One.IsValid())
				{
					One->Close();
				}
			}
		}
		return true;
	}
}

int32 FCataclysmWarLooks::SparksAsked = 0;

const FCataclysmOtherLook& FCataclysmWarLooks::Look()
{
	using namespace CataclysmWarLooksFile;
	static constexpr FCataclysmOtherLook Its{&Has, &FilesOf, &Play, &Begin, &End};
	return Its;
}

TArray<FCataclysmWarSignAsk> FCataclysmWarLooks::SignsFor(FName SkillRow, ECataclysmVisualMoment Moment)
{
	using namespace CataclysmWarLooksFile;
	TArray<FCataclysmWarSignAsk> Asks;
	for (const FRow& Row : Signs)
	{
		if (SkillRow == FName(Row.SkillRow) && Moment == Row.Moment)
		{
			FCataclysmWarSignAsk& Ask = Asks.AddDefaulted_GetRef();
			Ask.Sign = Row.Sign;
			Ask.Steps = Row.Steps;
		}
	}
	return Asks;
}
