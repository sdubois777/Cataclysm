// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmEffectPlacement.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillVisualRows.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmVoidLooks.h"
#include "Character/CataclysmBodyBones.h"
#include "Character/CataclysmBodySlide.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"

/**
 * THE LOOKS OF THE VOID'S SKILLS (`docs/Skill_Looks.md`, "Void"; the owner's approved page of 2026-12-23): effects of black slime, and the seven
 * forms. WHAT IS DRAWN IS AS LARGE AS WHAT IS STRUCK: every size below comes from the place's own figures, which a larger area enlarges.
 *
 * NO WARNING IS HIDDEN: what is solid stays below the waist, and what is taller is gone in 0.6 seconds.
 *
 * THE SIZES AND SECONDS ARE FIRST FIGURES (2026-12-23), to be judged in pictures at the game's own camera.
 */
namespace CataclysmSkillVisualsVoidFile
{
	using EMoment = ECataclysmVisualMoment;
	using ESize = ECataclysmVisualSize;
	using EForm = ECataclysmVoidForm;
	using FScene = FCataclysmVoidScene;
	using FParts = TArray<FCataclysmVoidPart>;
	using CataclysmSkillVisualRows::StruckAtOnce;

	// Our own, which `tools/generate_void_effects.py` builds, with how large each is at scale one.
	constexpr const TCHAR* Splash = TEXT("/Game/Effects/Systems/Skills/NS_Void_Splash.NS_Void_Splash");
	constexpr const TCHAR* Holds = TEXT("/Game/Effects/Systems/Skills/NS_Void_Holds.NS_Void_Holds");
	constexpr const TCHAR* Spit = TEXT("/Game/Effects/Systems/Skills/NS_Void_Spit.NS_Void_Spit");
	constexpr const TCHAR* Burst = TEXT("/Game/Effects/Systems/Skills/NS_Void_Burst.NS_Void_Burst");
	constexpr const TCHAR* Stain = TEXT("/Game/Effects/Systems/Skills/NS_Void_Stain.NS_Void_Stain");
	constexpr const TCHAR* Ripple = TEXT("/Game/Effects/Systems/Skills/NS_Void_Ripple.NS_Void_Ripple");
	constexpr const TCHAR* Climb = TEXT("/Game/Effects/Systems/Skills/NS_Void_Climb.NS_Void_Climb");
	constexpr const TCHAR* Thud = TEXT("/Game/Effects/Systems/Skills/NS_Void_Thud.NS_Void_Thud");
	constexpr const TCHAR* Creases = TEXT("/Game/Effects/Systems/Skills/NS_Void_Creases.NS_Void_Creases");
	/** A thud is as large whatever the area is: it is under the fist and not under what the blow strikes. */
	constexpr float ThudBodyCm = 180.0f;
	/** WHERE CRUSH'S BALL FALLS INTO ITSELF: a violet light without a shadow for a tenth of a second as its point shines, and then low dust of the floor and
	 *  crumbs that jump a metre outward with its ripple. As large whatever it struck. */
	constexpr const TCHAR* FallsIn = TEXT("/Game/Effects/Systems/Skills/NS_Void_FallsIn.NS_Void_FallsIn");
	constexpr float FallsInBodyCm = 180.0f;
	/** THE SAME FOR THE BASIC ATTACK'S, which stands higher and nearer to the camera, before the body: its light reaches further and is seen in four pictures of
	 *  thirty a second at the least. */
	constexpr const TCHAR* GoesOut = TEXT("/Game/Effects/Systems/Skills/NS_Void_GoesOut.NS_Void_GoesOut");
	constexpr float CreasesLengthCm = 400.0f;
	/** AND THE DAGGER'S (`tools/generate_void_dagger.py`): slime that shoots from body to body, one that bursts out of a back, one out of a stabbed body's far side, and the
	 *  smear of Slip Out with what makes it longer. */
	constexpr const TCHAR* Slips = TEXT("/Game/Effects/Systems/Skills/NS_Void_Slips.NS_Void_Slips");
	constexpr const TCHAR* BackBursts = TEXT("/Game/Effects/Systems/Skills/NS_Void_BackBursts.NS_Void_BackBursts");
	constexpr const TCHAR* Spurts = TEXT("/Game/Effects/Systems/Skills/NS_Void_Spurts.NS_Void_Spurts");
	constexpr const TCHAR* SmearIt = TEXT("/Game/Effects/Systems/Skills/NS_Void_Smear.NS_Void_Smear");
	constexpr const TCHAR* SmearOn = TEXT("/Game/Effects/Systems/Skills/NS_Void_SmearOn.NS_Void_SmearOn");
	constexpr float SlipsLengthCm = 400.0f;
	constexpr float SplashBodyCm = 180.0f;
	/** For a blow that comes several times a second: the same, smaller. */
	constexpr float QuietSplashBodyCm = 260.0f;
	constexpr float BurstRadiusCm = 100.0f;
	constexpr float StainLengthCm = 400.0f;
	constexpr float RippleRadiusCm = 1500.0f;
	constexpr float HoldsRadiusCm = 800.0f;
	/** THE GREATSWORD'S THREE: a ball that turns inside out, the one streak a falling drop leaves, and the light of four eyes breaking out along the floor. */
	constexpr const TCHAR* TurnsOut = TEXT("/Game/Effects/Systems/Skills/NS_Void_TurnsOut.NS_Void_TurnsOut");
	constexpr const TCHAR* DropTail = TEXT("/Game/Effects/Systems/Skills/NS_Void_DropTail.NS_Void_DropTail");
	constexpr const TCHAR* EyesBreak = TEXT("/Game/Effects/Systems/Skills/NS_Void_EyesBreak.NS_Void_EyesBreak");
	constexpr float TurnsOutRadiusCm = 400.0f;
	constexpr float EyesBreakRadiusCm = 600.0f;
	constexpr float DropTailBodyCm = 180.0f;

	FCataclysmVoidFormAsk Form(EForm Which, const FVector& At, const FVector& Toward, float LengthCm, float SizeCm, float Seconds, float LateSeconds = 0.0f)
	{
		FCataclysmVoidFormAsk Ask;
		Ask.Form = Which;
		Ask.At = At;
		Ask.Toward = Toward;
		Ask.LengthCm = LengthCm;
		Ask.SizeCm = SizeCm;
		Ask.Seconds = Seconds;
		Ask.LateSeconds = LateSeconds;
		return Ask;
	}

	/** A hand of the user and where it is. WHERE THE STRIKE BEGINS INSTEAD, and nothing to hold on to, when that is not at the user: a trap, a
	 *  gadget or a shadow makes it. */
	struct FHand
	{
		FVector At;
		FCataclysmModelHold Holds;
	};
	FHand HandOf(const FScene& Scene, bool bLeft)
	{
		constexpr double AtTheUserCm = 150.0;
		const ACharacter* Body = Cast<ACharacter>(&Scene.User);
		USkeletalMeshComponent* Mesh = Body ? Body->GetMesh() : nullptr;
		const FName Bone(bLeft ? TEXT("hand_l") : TEXT("hand_r"));
		const bool bByTheUser = !Scene.Place.bFromADevice && !Scene.Place.bFromACopy && FVector::DistSquared2D(Scene.Place.At, Scene.User.GetActorLocation()) < FMath::Square(AtTheUserCm);
		if (!bByTheUser || !Mesh || !Mesh->DoesSocketExist(Bone))
		{
			return {Scene.Place.At, {}};
		}
		return {Mesh->GetSocketLocation(Bone), {Mesh, Bone}};
	}

	double RadiusOf(const AActor* Body)
	{
		return Body ? FMath::Max(20.0, static_cast<double>(Body->GetSimpleCollisionRadius())) : 34.0;
	}

	double HeightOf(const AActor* Body)
	{
		return Body ? FMath::Max(80.0, 2.0 * Body->GetSimpleCollisionHalfHeight()) : 180.0;
	}

	/** The enemy a strike at one goes to, or as far as it reaches when it is not told or finds nobody. */
	FVector WhereItGoes(const FScene& Scene)
	{
		return Scene.Place.Body ? Scene.Place.Body->GetActorLocation() : Scene.Place.Toward;
	}

	/** One arm out of the hand. IT IS OUT ALREADY AS THE BLOW LANDS, because a moment is asked for only then; then it draws back. */
	void ArmFromTheHand(const FScene& Scene, FParts& Parts, const FVector& Goes, float ThickCm, float Bend, float TurnedDegrees = 0.0f)
	{
		const FHand Hand = HandOf(Scene, Scene.Place.bMirrored);
		const FVector Way = (Goes - Hand.At).RotateAngleAxis(TurnedDegrees, FVector::UpVector);
		FCataclysmVoidFormAsk Arm = Form(EForm::Arm, Hand.At, Hand.At + Way, static_cast<float>(Way.Size()), ThickCm, 0.75f, -0.2f);
		Arm.Bend = Bend;
		Arm.bOutOfABody = true;
		// THOSE BESIDE EACH OTHER MOVE WITH ONE HAND.
		FCataclysmVoidPart& Part = Parts.IsEmpty() ? Parts.AddDefaulted_GetRef() : Parts[0];
		Part.Asks.Add(Arm);
		Part.Holds = Hand.Holds;
	}

	// ---------------------------------------------------------------- what several skills show

	using EPart = ECataclysmBodyPart;

	/** Its drawn body, when that has all of these parts; else null, for a ghost and for a creature whose model is not here. */
	USkeletalMeshComponent* BodyWith(const AActor* Of, std::initializer_list<EPart> Parts)
	{
		const ACharacter* Character = Cast<ACharacter>(Of);
		USkeletalMeshComponent* Mesh = Character ? Character->GetMesh() : nullptr;
		for (const EPart Part : Parts)
		{
			if (FCataclysmBodyBones::Find(Mesh, Part).IsNone())
			{
				return nullptr;
			}
		}
		return Mesh;
	}
	FVector PlaceOf(const USkeletalMeshComponent& Mesh, EPart Part)
	{
		return Mesh.GetSocketLocation(FCataclysmBodyBones::Find(&Mesh, Part));
	}

	/**
	 * Two arms out of the floor, until they are ended: a thick one round the hips, a thinner one ROUND ONE LEG. No two are alike. With both round
	 * the middle of an enemy that stands with its legs apart, the lower one lay round the air between them (2026-12-24). ONE THAT GOES ON FOUR LEGS
	 * is held by both hind legs: a loop lies level, and no level loop goes round a trunk that does too.
	 */
	void Grip(const FScene& Scene, FParts& Parts, bool bGoesAlong)
	{
		const AActor* Held = Scene.Place.Body;
		if (!Held)
		{
			return;
		}
		const double Round = RadiusOf(Held);
		const double Times = FMath::Clamp(Round / 34.0, 1.0, 2.5);
		const bool bLeft = FMath::RandBool();
		const USkeletalMeshComponent* Mesh = BodyWith(Held, {EPart::LeftThigh, EPart::LeftShin, EPart::RightThigh, EPart::RightShin, EPart::Hips});
		const TOptional<FCataclysmBodyTrunk> Trunk = Mesh ? FCataclysmBodyTrunk::Of(*Held) : TOptional<FCataclysmBodyTrunk>();
		const bool bOnFourLegs = Trunk && Trunk->bLevel;
		const double Floor = Held->GetActorLocation().Z - 0.5 * HeightOf(Held);
		const double Begins = FMath::FRand() * 360.0;
		double HighOfTheFirst = UE_BIG_NUMBER;
		// ON THE DRAWN BODY, which comes along later than the actor when it is pulled (`FCataclysmBodySlide`).
		FCataclysmVoidPart& Part = Parts.AddDefaulted_GetRef();
		Part.Holds.On = FCataclysmBodySlide::HangsOn(*Held);
		Part.Holds.bKeepsItsDirection = true;
		for (int32 Index = 0; Index < 2; ++Index)
		{
			const bool bHips = Index == 0;
			const bool bLeg = Mesh && (!bHips || bOnFourLegs);
			// BELOW ITS WAIST, so that no warning is hidden behind what stays for seconds.
			FVector Middle = FCataclysmBodySlide::SeenAt(*Held);
			double High = HeightOf(Held) * (bHips ? 0.47 : 0.28);
			if (bLeg)
			{
				// A LITTLE OVER THE KNEE, and of four legs the other one higher up.
				const bool bThisLeft = bLeft != bHips;
				Middle = FMath::Lerp(PlaceOf(*Mesh, bThisLeft ? EPart::LeftShin : EPart::RightShin), PlaceOf(*Mesh, bThisLeft ? EPart::LeftThigh : EPart::RightThigh),
									 bHips ? 0.7 : bOnFourLegs ? 0.1 : 0.3);
				High = FMath::Clamp(Middle.Z - Floor, 20.0, 0.38 * HeightOf(Held));
			}
			else if (Mesh)
			{
				// ROUND THE HIPS THEMSELVES: a body leans, and round the middle of the shape it collides with the loop hung before it in the air
				// (2026-12-24).
				Middle = PlaceOf(*Mesh, EPart::Hips);
				// AN IMP'S HIPS ARE LOWER than those of others as high as it.
				High = FMath::Clamp(Middle.Z - Floor, 20.0, 0.49 * HeightOf(Held));
			}
			// THE SECOND CLEARLY LOWER, also on a body with short legs.
			High = FMath::Min(High, 0.8 * HighOfTheFirst);
			HighOfTheFirst = High;
			// A BODY IS THINNER than the shape it collides with, and a leg thinner still.
			const float Thick = static_cast<float>(Round * (bLeg ? (bHips ? 0.30 : 0.22) : 0.42));
			const float SizeCm = static_cast<float>((bHips ? 26.0 : 18.0) * Times);
			const FVector Out = FVector::ForwardVector.RotateAngleAxis(Begins + Index * FMath::FRandRange(110.0, 200.0), FVector::UpVector);
			FCataclysmVoidFormAsk& Arm = Part.Asks.Add_GetRef(
				Form(EForm::Arm, Middle + Out * FCataclysmVoidForms::GripsFromCm(Thick, SizeCm), Middle, static_cast<float>(High), SizeCm,
					 /*Seconds=*/0.0f, Index * 0.07f));
			Arm.GripsCm = Thick;
			Arm.bGoesAlong = bGoesAlong;
		}
	}
	/** With the pin of Pounce and Snatch: the enemy stands still, and the floor is broken where the arms come out. */
	void HoldTheFeet(const FScene& Scene, FParts& Parts)
	{
		Grip(Scene, Parts, /*bGoesAlong=*/false);
	}
	/** With Grasping Dark's cripple: the enemy walks on, slowed, and drags them along. */
	void HoldOnToTheSlowed(const FScene& Scene, FParts& Parts)
	{
		Grip(Scene, Parts, /*bGoesAlong=*/true);
	}

	/** Pounce: strands hang from the hands, the elbows and the chin while the slime covers the body. Only the user's own body has it. */
	void StrandsFromTheBody(const FScene& Scene, FParts& Parts)
	{
		const ACharacter* Body = Cast<ACharacter>(&Scene.User);
		USkeletalMeshComponent* Mesh = Body ? Body->GetMesh() : nullptr;
		if (!Mesh || Scene.Place.bFromADevice || Scene.Place.bFromACopy)
		{
			return;
		}
		constexpr float Seconds = 0.7f;
		for (const TCHAR* Bone : {TEXT("hand_l"), TEXT("hand_r"), TEXT("lowerarm_l"), TEXT("lowerarm_r"), TEXT("head")})
		{
			if (Mesh->DoesSocketExist(Bone))
			{
				const FVector At = Mesh->GetSocketLocation(Bone);
				FCataclysmVoidPart& Part = Parts.AddDefaulted_GetRef();
				Part.Asks.Add(Form(EForm::Drips, At, At, /*LengthCm=*/34.0f, /*SizeCm=*/5.0f, Seconds));
				Part.Holds.On = Mesh;
				Part.Holds.Bone = Bone;
				Part.Holds.bKeepsItsDirection = true;
			}
		}
	}

	/** Splinters in the body for as long as it carries the Void Splinter: a bundle out of one shoulder, one out of the back and one out of the other
	 *  hip, on its bones. One without them has all three round its middle. */
	void ShardsInTheBody(const FScene& Scene, FParts& Parts)
	{
		const AActor* Struck = Scene.Place.Body;
		if (!Struck)
		{
			return;
		}
		const float HighCm = static_cast<float>(HeightOf(Struck) * 0.72);
		const float WideCm = static_cast<float>(RadiusOf(Struck) * 1.8);
		FCataclysmVoidPart& Part = Parts.AddDefaulted_GetRef();
		Part.Holds.On = Scene.On;
		const bool bLeft = FMath::RandBool();
		const EPart Shoulder = bLeft ? EPart::LeftUpperArm : EPart::RightUpperArm;
		const EPart Hip = bLeft ? EPart::RightThigh : EPart::LeftThigh;
		constexpr EPart Chest = EPart::Chest;
		USkeletalMeshComponent* Mesh = BodyWith(Struck, {Shoulder, Hip, Chest});
		if (!Mesh)
		{
			Part.Asks.Add(Form(EForm::Shards, Struck->GetActorLocation(), Struck->GetActorLocation(), HighCm, WideCm, /*Seconds=*/0.0f));
			return;
		}
		if (Scene.On)
		{
			// WITH THE CHEST: it leans, turns and falls with the body.
			Part.Holds.On = Mesh;
			Part.Holds.Bone = FCataclysmBodyBones::Find(Mesh, Chest);
		}
		const FVector Ahead = Struck->GetActorForwardVector();
		const FVector Side = Struck->GetActorRightVector() * (bLeft ? -1.0 : 1.0);
		const double Radius = RadiusOf(Struck);
		const TOptional<FCataclysmBodyTrunk> Trunk = FCataclysmBodyTrunk::Of(*Struck);
		const bool bOnFourLegs = Trunk && Trunk->bLevel;
		const struct
		{
			EPart Bone;
			FVector Way;
			/** How far the skin is from the bone. */
			double SkinCm;
		} Bundles[] = {{Shoulder, Side * 0.55 + FVector::UpVector - Ahead * 0.15, 0.20 * Radius},
					   // OUT OF THE BACK, which is on top of one that goes on four legs.
					   {Chest, FVector::UpVector * (bOnFourLegs ? 1.0 : 0.45) - Ahead * (bOnFourLegs ? 0.3 : 1.0), bOnFourLegs ? 0.24 * Trunk->LongCm : 0.32 * Radius},
					   {Hip, Ahead * 0.55 - Side + FVector::UpVector * 0.15, 0.24 * Radius}};
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(Bundles); ++Index)
		{
			const FVector Way = Bundles[Index].Way.GetSafeNormal();
			const FVector At = PlaceOf(*Mesh, Bundles[Index].Bone) + Way * Bundles[Index].SkinCm;
			FCataclysmVoidFormAsk& Bundle = Part.Asks.Add_GetRef(Form(EForm::Shards, At, At + Way * 100.0, HighCm, WideCm, /*Seconds=*/0.0f));
			Bundle.OnlyBundle = Index + 1;
		}
	}

	/** Threads over the way an enemy is dragged, from where it stood to where it stands. */
	void ThreadsOverTheWay(const FScene& Scene, FParts& Parts)
	{
		Parts.AddDefaulted_GetRef().Asks.Add(Form(EForm::Threads, Scene.Place.At, Scene.Place.Toward, 0.0f, 9.0f, 0.4f));
	}

	// ---------------------------------------------------------------- the Fist: it eats

	/** Appetite: a small mouth in each palm. */
	void MouthsInThePalms(const FScene& Scene, FParts& Parts)
	{
		const ACharacter* Body = Cast<ACharacter>(&Scene.User);
		USkeletalMeshComponent* Mesh = Body ? Body->GetMesh() : nullptr;
		if (!Mesh)
		{
			return;
		}
		for (const bool bLeft : {false, true})
		{
			const TCHAR* const Side = bLeft ? TEXT("l") : TEXT("r");
			const auto Bone = [Mesh, Side](const TCHAR* Name) { return Mesh->GetSocketLocation(FName(*FString::Printf(TEXT("%s_%s"), Name, Side))); };
			const FName Hand(*FString::Printf(TEXT("hand_%s"), Side));
			if (!Mesh->DoesSocketExist(Hand))
			{
				continue;
			}
			// WHICH WAY A PALM LOOKS, worked out from the fingers, so that it does not depend on how the bones are turned.
			const FVector Fingers = Bone(TEXT("middle_01")) - Bone(TEXT("hand"));
			const FVector Across = Bone(TEXT("pinky_01")) - Bone(TEXT("index_01"));
			const FVector Palm = (bLeft ? Fingers ^ Across : Across ^ Fingers).GetSafeNormal(UE_SMALL_NUMBER, FVector::DownVector);
			const FVector Middle = Bone(TEXT("hand")) + Fingers * 0.6 + Palm * 2.0;
			FCataclysmVoidPart& Part = Parts.AddDefaulted_GetRef();
			Part.Holds = {Mesh, Hand};
			FCataclysmVoidFormAsk& Mouth = Part.Asks.Add_GetRef(Form(EForm::Mouth, Middle, Middle + Palm * 10.0, 9.0f, 13.0f, /*Seconds=*/0.0f));
			Mouth.bOutOfABody = true;
		}
	}

	/** Beckon: the forearm becomes an arm that has hold of the enemy, and draws back with the elbow. IT IS BENT ALREADY AS THE BLOW LANDS, winds then as little as it can
	 *  and does not turn with the hand: begun as late as the other arms, it stood a fifth of its length higher than its way and its tip was at another enemy (2027-01-01). */
	void OneThickArm(const FScene& Scene, FParts& Parts)
	{
		// TO WHERE IT STOOD, because the enemy has been pulled near by now.
		ArmFromTheHand(Scene, Parts, Scene.Place.Toward, /*ThickCm=*/24.0f, /*Bend=*/0.6f);
		FCataclysmVoidFormAsk& Arm = Parts.Last().Asks.Last();
		constexpr float BentAfterSeconds = 0.5f;
		Arm.Seconds += BentAfterSeconds + Arm.LateSeconds;
		Arm.LateSeconds = -BentAfterSeconds;
		Arm.bHitsTrue = true;
		Parts.Last().Holds.bKeepsItsDirection = true;
	}

	/** Swallow: a mouth as high as the enemy, out of the fist and over it. It is wide open as the hands meet and shut a tenth of a second after. */
	void MouthOverTheEnemy(const FScene& Scene, FParts& Parts)
	{
		const FHand Hand = HandOf(Scene, Scene.Place.bMirrored);
		const FVector There = WhereItGoes(Scene);
		const float WideCm = static_cast<float>(FMath::Max(HeightOf(Scene.Place.Body), RadiusOf(Scene.Place.Body) * 3.0) * 1.05);
		// ITS TEETH ARE AT THE FAR END OF ITS DEPTH, so it reaches as far past the enemy as that is thick.
		const float DeepCm = static_cast<float>(FMath::Clamp(FVector::Dist2D(Hand.At, There) + RadiusOf(Scene.Place.Body), 120.0, 340.0));
		Parts.AddDefaulted_GetRef().Asks.Add(Form(EForm::Mouth, Hand.At, There, DeepCm, WideCm, 0.6f, -0.2f));
	}

	/** Appetite: one bite. A mouth as high as the enemy comes at it from the user and is shut in half a second. */
	void OneBite(const FScene& Scene, FParts& Parts)
	{
		const AActor* Eaten = Scene.Place.Body;
		const double Round = RadiusOf(Eaten);
		const FVector ToTheUser = (Scene.Place.Toward - Scene.Place.At).GetSafeNormal2D(UE_SMALL_NUMBER, -Scene.User.GetActorForwardVector());
		Parts.AddDefaulted_GetRef().Asks.Add(Form(EForm::Mouth, Scene.Place.At + ToTheUser * Round * 1.5, Scene.Place.At, static_cast<float>(Round * 2.5),
												  static_cast<float>(FMath::Max(HeightOf(Eaten), Round * 3.0)), 0.5f, -0.1f));
	}

	/** Where the eye of a body is, and what goes along with it. */
	struct FFace
	{
		FVector At;
		FCataclysmModelHold Holds;
	};
	FFace FaceOf(const AActor& Whose, USceneComponent* Else)
	{
		const ACharacter* Body = Cast<ACharacter>(&Whose);
		USkeletalMeshComponent* Mesh = Body ? Body->GetMesh() : nullptr;
		const FName Head(TEXT("head"));
		const double High = HeightOf(&Whose);
		const FVector ToTheEye = Whose.GetActorForwardVector() * High * 0.08 + FVector(0.0, 0.0, High * 0.03);
		if (Mesh && Mesh->DoesSocketExist(Head))
		{
			return {Mesh->GetSocketLocation(Head) + ToTheEye, {Mesh, Head}};
		}
		// ONE WITHOUT SUCH A BONE has its head where its height says.
		return {Whose.GetActorLocation() + FVector(0.0, 0.0, High * 0.38) + ToTheEye, {Else}};
	}

	/** Rip Away: one long strip out of the enemy, over the way to the hand, and into the arm. */
	void StripToTheHand(const FScene& Scene, FParts& Parts)
	{
		if (!Scene.Place.Body)
		{
			return;
		}
		// TO THE USER'S OWN HAND ALSO FROM A TRAP OR A SHADOW, because it is the user it heals.
		FCataclysmVisualPlace AtTheUser = Scene.Place;
		AtTheUser.At = Scene.User.GetActorLocation();
		AtTheUser.bFromADevice = AtTheUser.bFromACopy = false;
		const FHand Hand = HandOf({Scene.User, Scene.World, AtTheUser}, false);
		FCataclysmVoidPart& Part = Parts.AddDefaulted_GetRef();
		if (!Scene.Place.bTearsSomethingOut)
		{
			Part.Asks.Add(Form(EForm::Threads, Scene.Place.Body->GetActorLocation() + FVector(0.0, 0.0, 15.0), Hand.At, 0.0f, 10.0f, 0.55f));
		}
		else
		{
			// OUT OF THE FACE, AND THE STRIP ENDS IN THE EYE, open and turned to the camera, which hangs from it all the way to the hand and shuts there. TWICE AS SLOW AS WITHOUT,
			// because an eye needs a third of a second to open: at the hand for half a second it was a small dark ball (2027-01-01).
			constexpr float StripSeconds = 1.1f;
			constexpr float WideCm = 32.0f;
			const FVector Hangs(0.0, 0.0, -8.0);
			const FVector Torn = FaceOf(*Scene.Place.Body, nullptr).At;
			Part.Asks.Add(Form(EForm::Threads, Torn, Hand.At, 0.0f, 10.0f, StripSeconds));
			FCataclysmVoidPart& Eye = Parts.AddDefaulted_GetRef();
			Eye.Asks.Add(Form(EForm::Eye, Torn + Hangs, FCataclysmVoidForms::SeenByTheCamera(Scene.World, Torn + Hangs), WideCm, WideCm, StripSeconds + 0.1f));
			Eye.DrawnTo = Hand.At + Hangs;
			Eye.DrawnAfterSeconds = FCataclysmVoidForms::ThreadsHoldSeconds;
			Eye.DrawnWithinSeconds = StripSeconds - FCataclysmVoidForms::ThreadsHoldSeconds - FCataclysmVoidForms::ThreadsInBeforeEndSeconds;
		}
	}

	// ---------------------------------------------------------------- the Fist's skill enchantments (the owner's approved page of 2026-12-23)

	/** Appetite: what is left of the health goes on. A strip runs from the dead to the next, and a mouth half as large bites it. */
	void TheBiteGoesOn(const FScene& Scene, FParts& Parts)
	{
		const FVector& Next = Scene.Place.Toward;
		const double Round = RadiusOf(Scene.Place.Body);
		const FVector ToTheDead = (Scene.Place.At - Next).GetSafeNormal2D(UE_SMALL_NUMBER, -Scene.User.GetActorForwardVector());
		FCataclysmVoidPart& Part = Parts.AddDefaulted_GetRef();
		Part.Asks.Add(Form(EForm::Threads, Scene.Place.At, Next, 0.0f, 8.0f, 0.35f));
		Part.Asks.Add(Form(EForm::Mouth, Next + ToTheDead * Round * 1.2, Next, static_cast<float>(Round * 1.8),
						   static_cast<float>(FMath::Max(HeightOf(Scene.Place.Body) * 0.5, Round * 1.8)), 0.45f, 0.1f));
	}

	/** Beckon: the arm has hold of a near enemy, lifts it and hurls it away. */
	void TheArmHurls(const FScene& Scene, FParts& Parts)
	{
		ArmFromTheHand(Scene, Parts, Scene.Place.Toward, /*ThickCm=*/24.0f, /*Bend=*/1.6f);
	}

	/** Swallow: an arm shoots out of the mouth to where the enemy stood, and draws back with it. */
	void AnArmOutOfTheMouth(const FScene& Scene, FParts& Parts)
	{
		FCataclysmVisualPlace FromTheUser = Scene.Place;
		FromTheUser.At = Scene.User.GetActorLocation();
		FromTheUser.Toward = Scene.Place.At;
		ArmFromTheHand({Scene.User, Scene.World, FromTheUser}, Parts, Scene.Place.At, /*ThickCm=*/18.0f, /*Bend=*/0.4f);
	}

	/** Swallow: over the dead the mouth turns to those who run, and gapes once. */
	void TheMouthGapes(const FScene& Scene, FParts& Parts)
	{
		const FVector Up(0.0, 0.0, 20.0);
		Parts.AddDefaulted_GetRef().Asks.Add(Form(EForm::Mouth, Scene.Place.At + Up, Scene.Place.Toward + Up, 110.0f, 170.0f, 0.6f));
	}

	/** Rip Away: a black hole in the face with a thin violet rim, where the eye was, and dark drops that fall out of it, for as long as the enemy is mad. */
	void HoleInTheFace(const FScene& Scene, FParts& Parts)
	{
		const AActor* Mad = Scene.Place.Body;
		if (!Mad)
		{
			return;
		}
		const FFace Face = FaceOf(*Mad, Scene.On);
		FCataclysmVoidPart& Part = Parts.AddDefaulted_GetRef();
		Part.Holds = Face.Holds;
		// AS WIDE AS MOST OF THE FACE: at nine hundredths of its height nobody saw it from the game's camera (2027-01-01).
		const float WideCm = static_cast<float>(FMath::Clamp(HeightOf(Mad) * 0.14, 20.0, 52.0));
		FCataclysmVoidFormAsk& Hole = Part.Asks.Add_GetRef(Form(EForm::Tear, Face.At, Face.At + (FVector::UpVector ^ Mad->GetActorForwardVector()).GetSafeNormal() * WideCm, WideCm, WideCm,
																/*Seconds=*/0.0f));
		Hole.bOfAnEye = true;
		// DOWN TO THE FLOOR IT STANDS ON.
		const double FallsCm = FMath::Max(30.0, Face.At.Z - Mad->GetActorLocation().Z + HeightOf(Mad) * 0.5);
		FCataclysmVoidFormAsk& Drops = Part.Asks.Add_GetRef(Form(EForm::Drips, Face.At - FVector(0.0, 0.0, WideCm * 0.3), Face.At, static_cast<float>(FallsCm), /*SizeCm=*/7.0f, /*Seconds=*/0.0f));
		Drops.bFalls = true;
	}

	// ---------------------------------------------------------------- the Whip: the lash is an arm

	/** The basic attack: one thin arm for the lash. */
	void OneLash(const FScene& Scene, FParts& Parts)
	{
		ArmFromTheHand(Scene, Parts, WhereItGoes(Scene), /*ThickCm=*/9.0f, /*Bend=*/0.7f);
	}

	/** Crack Together: the lash splits into three, spread over the cone. */
	void ThreeLashes(const FScene& Scene, FParts& Parts)
	{
		for (const float Degrees : {-15.0f, 0.0f, 15.0f})
		{
			ArmFromTheHand(Scene, Parts, Scene.Place.Toward, /*ThickCm=*/11.0f, /*Bend=*/0.8f, Degrees);
		}
	}

	/** Grasping Dark: waist-high arms anywhere in the circle, five more every half second, each where it came up. */
	void ArmsFeelingAround(const FScene& Scene, FParts& Parts)
	{
		constexpr int32 Each = 5;
		FCataclysmVoidPart& Part = Parts.AddDefaulted_GetRef();
		const double Begins = FMath::FRand() * 360.0;
		for (int32 Index = 0; Index < Each; ++Index)
		{
			// SPREAD OVER THE AREA, and none under the user's feet.
			const FVector Out = FVector::ForwardVector.RotateAngleAxis(Begins + (Index + FMath::FRand() * 0.7) * 360.0 / Each, FVector::UpVector);
			const FVector At = Scene.Place.At + Out * Scene.Place.RadiusCm * FMath::Sqrt(FMath::FRandRange(0.08, 0.88));
			FCataclysmVoidFormAsk& Arm = Part.Asks.Add_GetRef(Form(EForm::Arm, At, At + FMath::VRand() * 100.0, FMath::FRandRange(115.0f, 150.0f),
																   FMath::FRandRange(17.0f, 23.0f), 1.3f, FMath::FRand() * 0.3f));
			Arm.Bend = FMath::FRandRange(1.3f, 2.2f);
		}
	}

	/** Many Arms: at each lash eight arms twice as tall as the user, in a ring, that beat outward. Another place each time. */
	void RingBeatingOutward(const FScene& Scene, FParts& Parts)
	{
		constexpr int32 Arms = 8;
		const double Reach = Scene.Place.RadiusCm;
		const FVector Camera = FCataclysmVoidForms::TowardTheCamera(Scene.World);
		FCataclysmVoidPart& Part = Parts.AddDefaulted_GetRef();
		const double Begins = FMath::FRand() * 360.0;
		for (int32 Index = 0; Index < Arms; ++Index)
		{
			const FVector Out = FVector::ForwardVector.RotateAngleAxis(Begins + Index * 360.0 / Arms, FVector::UpVector);
			const FVector At = Scene.Place.At + Out * Reach * 0.4;
			FCataclysmVoidFormAsk& Arm = Part.Asks.Add_GetRef(Form(EForm::Arm, At, At + Out * 100.0, static_cast<float>(Reach * 0.45),
																   static_cast<float>(FMath::Clamp(Reach * 0.05, 24.0, 60.0)), 0.75f, -0.15f));
			Arm.Bend = 1.9f;
			// BETWEEN THE CAMERA AND THE FIGHT one is dissolved in fine dots.
			Arm.SeeThrough = (Out | Camera) > 0.4 ? 0.55f : 0.0f;
		}
	}

	/** Dragged Under: a flat dark hole and one thick arm beside it that bends over it. */
	void HoleAndArm(const FScene& Scene, FParts& Parts, bool bComesUp)
	{
		const FVector& At = Scene.Place.At;
		const FVector Camera = FCataclysmVoidForms::TowardTheCamera(Scene.World);
		FCataclysmVoidPart& Part = Parts.AddDefaulted_GetRef();
		Part.Asks.Add(Form(EForm::Hole, At, At, /*flat*/ 0.0f, 160.0f, 0.6f, bComesUp ? -0.15f : 0.0f));
		// BEHIND THE BODY AS THE CAMERA SEES IT, so that the body is not hidden.
		FCataclysmVoidFormAsk& Arm = Part.Asks.Add_GetRef(Form(EForm::Arm, At - Camera * 55.0, At, 250.0f, 32.0f, bComesUp ? 0.8f : 0.7f, bComesUp ? -0.3f : -0.12f));
		Arm.Bend = 2.7f;
	}
	void PulledUnder(const FScene& Scene, FParts& Parts)
	{
		HoleAndArm(Scene, Parts, /*bComesUp=*/false);
	}
	void SetDown(const FScene& Scene, FParts& Parts)
	{
		HoleAndArm(Scene, Parts, /*bComesUp=*/true);
	}

	/** Snatch: a ring of arms round the point that closes like the fingers of a hand. */
	void RingClosing(const FScene& Scene, FParts& Parts)
	{
		constexpr int32 Arms = 9;
		const double Reach = Scene.Place.RadiusCm;
		FCataclysmVoidPart& Part = Parts.AddDefaulted_GetRef();
		const double Begins = FMath::FRand() * 40.0;
		for (int32 Index = 0; Index < Arms; ++Index)
		{
			const FVector Out = FVector::ForwardVector.RotateAngleAxis(Begins + Index * 360.0 / Arms, FVector::UpVector);
			FCataclysmVoidFormAsk& Arm = Part.Asks.Add_GetRef(Form(EForm::Arm, Scene.Place.At + Out * Reach, Scene.Place.At, static_cast<float>(Reach * 0.8),
																   static_cast<float>(FMath::Clamp(Reach * 0.08, 18.0, 45.0)), 0.7f, -0.1f));
			Arm.Bend = 2.1f;
		}
	}

	// ---------------------------------------------------------------- the Whip's skill enchantments

	/** Crack Together: the dark that ties the enemies together runs from the one that is struck to another. */
	void ThreadsBetweenTheBound(const FScene& Scene, FParts& Parts)
	{
		Parts.AddDefaulted_GetRef().Asks.Add(Form(EForm::Threads, Scene.Place.At, Scene.Place.Toward, 0.0f, 7.0f, 0.4f));
	}

	/** Dragged Under: a flat dark stain where the user will come up, with bubbles in it. */
	void StainWithBubbles(const FScene& Scene, FParts& Parts)
	{
		const FVector& At = Scene.Place.At;
		FCataclysmVoidPart& Part = Parts.AddDefaulted_GetRef();
		Part.Asks.Add(Form(EForm::Hole, At, At, /*flat*/ 0.0f, 120.0f, /*Seconds=*/0.0f));
		constexpr int32 Bubbles = 5;
		for (int32 Index = 0; Index < Bubbles; ++Index)
		{
			const FVector Its = At + FVector::ForwardVector.RotateAngleAxis(Index * 137.5, FVector::UpVector) * (8.0 + 8.0 * Index);
			FCataclysmVoidFormAsk& Bubble = Part.Asks.Add_GetRef(
				Form(EForm::Mouth, Its, Its + FVector::UpVector * 100.0, 9.0f, 15.0f + 4.0f * (Index % 3), /*Seconds=*/0.0f, Index * 0.09f));
			Bubble.bOutOfABody = Bubble.bInTheFloor = true;
			Bubble.Shut = 0.97f;
		}
	}

	/** Snatch: the arms wait in a low ring and feel around. They stand until they seize somebody, so they stay under the waist. */
	void LowRingWaiting(const FScene& Scene, FParts& Parts)
	{
		constexpr int32 Arms = 9;
		FCataclysmVoidPart& Part = Parts.AddDefaulted_GetRef();
		for (int32 Index = 0; Index < Arms; ++Index)
		{
			const FVector Out = FVector::ForwardVector.RotateAngleAxis((Index + 0.4 * FMath::FRand()) * 360.0 / Arms, FVector::UpVector);
			const FVector At = Scene.Place.At + Out * Scene.Place.RadiusCm * 0.95;
			FCataclysmVoidFormAsk& Arm = Part.Asks.Add_GetRef(Form(EForm::Arm, At, At + FMath::VRand() * 100.0, FMath::FRandRange(80.0f, 110.0f),
																   FMath::FRandRange(15.0f, 20.0f), /*Seconds=*/0.0f, FMath::FRand() * 0.3f));
			Arm.Bend = FMath::FRandRange(1.2f, 2.0f);
		}
	}

	/** Many Arms, out of one point: a deep hole that stays as long as the arms strike out of it. */
	void DeepHoleAtThePoint(const FScene& Scene, FParts& Parts)
	{
		const FVector& At = Scene.Place.At;
		Parts.AddDefaulted_GetRef().Asks.Add(Form(EForm::Hole, At, At, 420.0f, static_cast<float>(FMath::Clamp(Scene.Place.RadiusCm * 0.3, 140.0, 320.0)),
												  /*Seconds=*/0.0f));
	}

	// ---------------------------------------------------------------- what a trap or a gadget shows, and a widened strike

	/** An eye on the device that looks at what it strikes. */
	void EyeOnTheDevice(const FScene& Scene, FParts& Parts, float WideCm)
	{
		const FVector At = Scene.Place.At + FVector(0.0, 0.0, 40.0);
		Parts.AddDefaulted_GetRef().Asks.Add(Form(EForm::Eye, At, Scene.Place.Toward.Equals(Scene.Place.At) ? At : Scene.Place.Toward, WideCm, WideCm, 0.75f, -0.1f));
	}
	void DeviceStrikes(const FScene& Scene, FParts& Parts)
	{
		EyeOnTheDevice(Scene, Parts, 45.0f);
	}
	/** At the gadget and at each trap that a shockwave arms, and not on the enemy an overcharged shot struck: that has the splash. */
	void DeviceFlares(const FScene& Scene, FParts& Parts)
	{
		const bool bArmed = Scene.Place.TimesAsLarge < 1.0f;
		if (bArmed || !Scene.Place.Toward.Equals(Scene.Place.At))
		{
			EyeOnTheDevice(Scene, Parts, bArmed ? 45.0f : 80.0f);
		}
	}
	/** Threads from every enemy that is caught to where it is pulled. Asked for before they are moved. */
	void DevicePulls(const FScene& Scene, FParts& Parts)
	{
		FCataclysmVoidPart& Part = Parts.AddDefaulted_GetRef();
		for (const AActor* Caught : UCataclysmTargeting::FindEnemiesInSphere(&Scene.World, &Scene.User, Scene.Place.At, Scene.Place.RadiusCm, StruckAtOnce))
		{
			Part.Asks.Add(Form(EForm::Threads, Caught->GetActorLocation(), Scene.Place.At, 0.0f, 8.0f, 0.5f));
		}
	}

	// ---------------------------------------------------------------- the Staff: it bends the place itself

	/** Whether nobody was seen winding up for it, so that what the wind-up would have shown is shown as the blow falls. A COPY MAY HAVE BEEN: then its seconds say so.
	 *  AND WHAT DRAGS EVERYBODY THERE FIRST closes only when they are there. */
	bool ComesAtOnce(const FScene& Scene)
	{
		return Scene.Place.bDragsFirst || ((Scene.Place.bFromADevice || Scene.Place.bFromACopy) && Scene.Place.Seconds <= 0.0f);
	}

	/** The Staff's shot: a black ball in a tilted disc of dust, which the lens round it draws with the floor it bends, the ring of bent light over the ball and
	 *  the dust it trails (`LENS_LIGHT` in `tools/void_staff_texts.py`). It stays until it is ended. `Flies` is the way it goes. */
	void BallInItsDisc(FCataclysmVoidPart& Part, const FVector& At, const FVector& Flies, float WideCm)
	{
		/** Wide enough for the dust behind it, 1.2 m long. */
		constexpr float LensCm = 250.0f;
		Part.Asks.Add(Form(EForm::Ball, At, At + Flies, 0.0f, WideCm, /*Seconds=*/0.0f));
		Part.Asks.Add(Form(EForm::Lens, At, At + Flies, WideCm, LensCm, /*Seconds=*/0.0f));
	}
	/** THE SAME BALL ENDS: it swells to `WideCm` and its disc opens, all of it is pulled in and glows as it falls, and where it was there is a point of light
	 *  and then one ripple of bent floor as far as `RippleCm` from it. `WIDE` and `LENS` in `tools/void_staff_texts.py` have the times; the light it throws
	 *  and the dust that jumps out are an effect, at the same moment. */
	void BallEnds(FCataclysmVoidPart& Part, const FVector& At, float WideCm, float RippleCm, TOptional<float> OverTheFloorCm = {}, float LateSeconds = 0.0f, bool bHollow = false)
	{
		/** The ball: 0.08 to swell and 0.10 to be pulled in. As wide at first as `LENS` says of its lens. */
		constexpr float BallSeconds = 0.18f;
		constexpr float FirstShare = 0.57f;
		for (const bool bLens : {false, true})
		{
			// ONE AS WIDE AS A WELL'S HOLE IS DRAWN BY ITS LENS ALONE, whose middle one sees through (`LENS_LIGHT`): the ball itself is black and covers all.
			if (bHollow && !bLens)
			{
				continue;
			}
			FCataclysmVoidFormAsk& Ball = Part.Asks.Add_GetRef(bLens
				? Form(EForm::Lens, At, At, WideCm, RippleCm * 2.0f, BallSeconds + FCataclysmVoidFormAsk::EndsLongerSeconds, LateSeconds)
				: Form(EForm::Ball, At, At, WideCm * FirstShare, WideCm, BallSeconds, LateSeconds));
			Ball.bEnds = true;
			Ball.OverTheFloorCm = OverTheFloorCm;
		}
	}

	/** The basic attack: how wide its ball is, as wide as it strikes but small, and never so small that it is not seen. */
	float ShotCm(const FScene& Scene)
	{
		return FMath::Clamp(Scene.Place.RadiusCm, 35.0f, 40.0f);
	}
	void BallThatFlies(const FScene& Scene, FParts& Parts)
	{
		FCataclysmVoidPart& Part = Parts.AddDefaulted_GetRef();
		// THE SHOT POINTS THE WAY IT FLIES, and what hangs on it turns with it from then on.
		const FVector Flies = Scene.On ? Scene.On->GetForwardVector() : (Scene.Place.Toward - Scene.Place.At).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
		BallInItsDisc(Part, Scene.Place.At, Flies, ShotCm(Scene));
		Part.Holds.On = Scene.On;
	}
	/** BETWEEN THE BODY IT STRUCK AND THE CAMERA, on the line from the one to the other, and not inside the body, where nobody would see it. It swells to 70 cm,
	 *  its disc to 1.6 m, and its ripple runs 1.35 m, all as seen at the struck place: nearer to the camera it is made smaller by as much as it came nearer. */
	void BallFallsIntoItself(const FScene& Scene, FParts& Parts)
	{
		const FCataclysmSkillVisuals::FBeforeABody Before = FCataclysmSkillVisuals::BeforeTheBody(Scene.World, Scene.Place.At, Scene.Place.Body);
		FCataclysmVoidPart& Part = Parts.AddDefaulted_GetRef();
		BallEnds(Part, Before.At, /*WideCm=*/70.0f * Before.Share, FCataclysmVoidFormAsk::RippleMadeCm * Before.Share);
		for (FCataclysmVoidFormAsk& One : Part.Asks)
		{
			One.bBeforeABody = true;
		}
	}

	/** How wide the hole in the middle of a Gravity Well is. */
	float WellHoleCm(float WellRadiusCm)
	{
		const float HoleCm = FMath::Clamp(WellRadiusCm * 0.44f, 150.0f, 320.0f);
		return HoleCm;
	}

	/** Gravity Well: a deep hole, and stones and dust that begin at the well's edge and creep into it. The streams of slime that run to it are the floor itself
	 *  (`ECataclysmFloorKind::Streams`): they end at its rim, and what pours over it runs down the hole's own wall. */
	void HoleThatDrawsIn(const FScene& Scene, FParts& Parts)
	{
		const FVector& At = Scene.Place.At;
		const float HoleCm = WellHoleCm(Scene.Place.RadiusCm);
		FCataclysmVoidPart& Part = Parts.AddDefaulted_GetRef();
		Part.Asks.Add_GetRef(Form(EForm::Hole, At, At, /*deep*/ 420.0f, HoleCm, /*Seconds=*/0.0f)).bSlimePoursIn = true;
		Part.Asks.Add(Form(EForm::Stones, At, At, Scene.Place.RadiusCm, HoleCm, /*Seconds=*/0.0f));
	}

	/** GRAVITY WELL CLOSES (its enchantment): a mouth as wide as it strikes comes out of the floor round the hole, all teeth, and has snapped shut as the blow falls.
	 *  `JAWS` in `tools/generate_void_forms.py` shuts it from 0.40 to 0.26 s before its end. WHERE THE WELL ENDED BEFORE ITS TIME it shuts just after. */
	void TheHoleBites(const FScene& Scene, FParts& Parts)
	{
		constexpr float ShutBeforeItsEndSeconds = 0.26f, AtOnceSeconds = 0.34f, LipsStandCm = 62.0f;
		FCataclysmVoidFormAsk& Mouth = Parts.AddDefaulted_GetRef().Asks.Add_GetRef(
			Form(EForm::Mouth, Scene.Place.At, Scene.Place.At, LipsStandCm, Scene.Place.RadiusCm * 2.0f, FMath::Max(Scene.Place.Seconds, AtOnceSeconds) + ShutBeforeItsEndSeconds));
		Mouth.bLooksUp = true;
		Mouth.OverTheFloorCm = 0.0f;
	}

	/** Crush: the space round all it will strike is pressed together, darker and bent toward its middle, and crumbs of the floor run into it. It is a black core
	 *  when the blow falls and hangs there a moment longer. */
	void BallShutsOnThem(const FScene& Scene, FParts& Parts, float Seconds)
	{
		// THE BALL THAT FILLS A WELL is no fist in the end but as wide as the hole it is pressed into.
		const float FistCm = Scene.Place.bInOwnGround ? WellHoleCm(Scene.Place.RadiusCm) : 62.0f;
		constexpr float Hangs = FCataclysmVoidFormAsk::HangsSeconds;
		FCataclysmVoidPart& Part = Parts.AddDefaulted_GetRef();
		// THE CRUMBS FIRST, so that they are under it.
		FCataclysmVoidFormAsk& Crumbs = Part.Asks.Add_GetRef(Form(EForm::Stones, Scene.Place.At, Scene.Place.At, Scene.Place.RadiusCm, FistCm, Seconds + Hangs));
		Crumbs.bShrinks = true;
		FCataclysmVoidFormAsk& Ball = Part.Asks.Add_GetRef(Form(EForm::Lens, Scene.Place.At, Scene.Place.At, FistCm, Scene.Place.RadiusCm * 2.0f, Seconds + Hangs));
		Ball.bDark = true;
		Ball.bInTheFloor = true;
	}
	/** CRUSH DRAGS FIRST (its enchantment): threads creep in over the floor from as far as it drags, none as long as the next and none at the same time, and crumbs run
	 *  with them. The ball does not close yet. */
	void ThreadsCreepIn(const FScene& Scene, FParts& Parts)
	{
		constexpr int32 Threads = 9;
		const FVector& At = Scene.Place.At;
		FCataclysmVoidPart& Part = Parts.AddDefaulted_GetRef();
		Part.Asks.Add_GetRef(Form(EForm::Stones, At, At, Scene.Place.RadiusCm, 90.0f, Scene.Place.Seconds + FCataclysmVoidFormAsk::HangsSeconds)).bShrinks = true;
		for (int32 Index = 0; Index < Threads; ++Index)
		{
			const FVector Out = FVector::ForwardVector.RotateAngleAxis((Index + 0.75 * FMath::FRand()) * 360.0 / Threads, FVector::UpVector);
			const float Late = Scene.Place.Seconds * FMath::FRandRange(0.0f, 0.35f);
			FCataclysmVoidFormAsk& Thread = Part.Asks.Add_GetRef(Form(EForm::Threads, At + Out * Scene.Place.RadiusCm * FMath::FRandRange(0.72f, 1.0f),
																	   At + Out * FMath::FRandRange(40.0f, 130.0f), 0.0f, FMath::FRandRange(5.0f, 9.0f), Scene.Place.Seconds - Late, Late));
			Thread.OverTheFloorCm = FMath::FRandRange(10.0f, 24.0f);
		}
	}
	void BallCloses(const FScene& Scene, FParts& Parts)
	{
		if (Scene.Place.bDragsFirst)
		{
			ThreadsCreepIn(Scene, Parts);
			return;
		}
		BallShutsOnThem(Scene, Parts, Scene.Place.Seconds);
	}
	/** How long it closes where nobody was seen winding up for it. */
	constexpr float ClosesAtOnceSeconds = 0.42f;
	void BallClosesAtOnce(const FScene& Scene, FParts& Parts)
	{
		if (ComesAtOnce(Scene))
		{
			BallShutsOnThem(Scene, Parts, ClosesAtOnceSeconds);
		}
	}
	/** CRUSH'S END, as the blow falls: where its fist hung over the middle, the same ball in its disc as the Staff's shot, 45 cm wide, which ends as that does.
	 *  Its ripple runs 2.5 m. The lens round it is that much nearer the camera, so nobody it presses down hides it. */
	void BallEndsOverThem(const FScene& Scene, FParts& Parts)
	{
		/** As high as the fist rose: `LENS` in `tools/void_staff_texts.py`. */
		constexpr float FistHangsCm = 95.0f;
		if (Scene.Place.bInOwnGround)
		{
			// PRESSED DOWN INTO THE HOLE: while the fist still hangs over it the ball swells at the floor, where only what stands over it is seen, and is gone. Its
			// ripple runs as far as the well. WHOEVER STANDS IN IT IS SEEN THROUGH IT: a second ball, black and over two meters wide, hid them (2027-01-01).
			constexpr float LowerSeconds = 0.09f;
			BallEnds(Parts.AddDefaulted_GetRef(), Scene.Place.At, WellHoleCm(Scene.Place.RadiusCm) * 1.25f, Scene.Place.RadiusCm, /*OverTheFloorCm=*/8.0f,
					 (ComesAtOnce(Scene) ? ClosesAtOnceSeconds : 0.0f) + LowerSeconds, /*bHollow=*/true);
			return;
		}
		BallEnds(Parts.AddDefaulted_GetRef(), Scene.Place.At, /*WideCm=*/45.0f, /*RippleCm=*/250.0f, FistHangsCm, ComesAtOnce(Scene) ? ClosesAtOnceSeconds : 0.0f);
	}

	/** No Way Out: the skin rises at the edge, no higher than a hip, until the blow falls. Then it runs inward as everybody is dragged there, and shuts over them. */
	void Walls(const FScene& Scene, FParts& Parts, int32 Half, float Seconds)
	{
		FCataclysmVoidFormAsk& Sack = Parts.AddDefaulted_GetRef().Asks.Add_GetRef(
			Form(EForm::Sack, Scene.Place.At, Scene.Place.At, /*high*/ 92.0f, Scene.Place.RadiusCm * 2.0f, Seconds));
		Sack.SackHalf = Half;
	}
	void WallsRise(const FScene& Scene, FParts& Parts)
	{
		Walls(Scene, Parts, 0, Scene.Place.Seconds);
	}
	void WallsClose(const FScene& Scene, FParts& Parts)
	{
		const bool bBoth = ComesAtOnce(Scene);
		Walls(Scene, Parts, bBoth ? 2 : 1, bBoth ? 1.5f : 1.2f);
	}

	/** NO WAY OUT HOLDS THEM (its enchantment): a low fold of the same skin stays as far from the point as they may go. IT DOES NOT MOVE: a sack that shuts in so many
	 *  seconds has not begun to in the four it stands (`SACK` in `tools/void_staff_texts.py`), and as it is ended it melts away. */
	void AFoldStays(const FScene& Scene, FParts& Parts)
	{
		constexpr float ShutsInSeconds = 600.0f, LowCm = 30.0f;
		FCataclysmVoidFormAsk& Sack = Parts.AddDefaulted_GetRef().Asks.Add_GetRef(
			Form(EForm::Sack, Scene.Place.At, Scene.Place.At, LowCm, Scene.Place.RadiusCm * 2.0f, ShutsInSeconds));
		Sack.SackHalf = 1;
	}

	/** FOLD SPACE CHANGES THE TWO PLACES (its enchantment): a round piece of the floor turns over toward the other place, and the place it lay in is dark meanwhile. */
	void TheFloorTurnsOver(const FScene& Scene, FParts& Parts)
	{
		constexpr float Seconds = 0.75f;
		const FVector Way = (Scene.Place.Toward - Scene.Place.At).GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);
		FCataclysmVoidPart& Part = Parts.AddDefaulted_GetRef();
		for (const bool bBed : {true, false})
		{
			Part.Asks.Add_GetRef(Form(EForm::Page, Scene.Place.At, Scene.Place.At + Way * 100.0, Scene.Place.RadiusCm * 2.0f, Scene.Place.RadiusCm * 2.0f, Seconds)).bBed = bBed;
		}
	}

	/** Fold Space: THE LAST OF THE FLOOR BEFORE THE PLACE IT ENDS AT, where the player looks. It stands in creases as the body comes out, and lies flat again. */
	void TheFloorFolds(const FScene& Scene, FParts& Parts)
	{
		constexpr double CreasedCm = 560.0;
		const FVector Back = Scene.Place.At - Scene.Place.Toward;
		if (Back.Size2D() > FCataclysmSkillVisuals::ShortestLineCm * 3.0)
		{
			Parts.AddDefaulted_GetRef().Asks.Add(Form(EForm::Fold, Scene.Place.Toward + Back.GetClampedToMaxSize(CreasedCm), Scene.Place.Toward, 0.0f, 190.0f, 0.62f));
		}
	}

	/** A low tear in the air at the end of the reach, before the user from right to left or all round. */
	void TearRound(const FScene& Scene, FParts& Parts, float Degrees)
	{
		const double Reach = FMath::Max(60.0, static_cast<double>(Scene.Place.RadiusCm)) * 0.93;
		const FVector Middle = Scene.Place.At - FVector(0.0, 0.0, 35.0);
		const FVector Ahead = (Scene.Place.Toward - Scene.Place.At).GetSafeNormal2D(UE_SMALL_NUMBER, Scene.User.GetActorForwardVector());
		FCataclysmVoidFormAsk& Tear = Parts.AddDefaulted_GetRef().Asks.Add_GetRef(
			Form(EForm::Tear, Middle + Ahead * Reach, Middle, static_cast<float>(Reach * FMath::DegreesToRadians(Degrees)),
				 static_cast<float>(FMath::Clamp(Reach * 0.16, 24.0, 60.0)), 0.55f));
		Tear.RoundDegrees = Degrees;
	}
	void HalfRound(const FScene& Scene, FParts& Parts)
	{
		TearRound(Scene, Parts, 180.0f);
	}
	void AllRound(const FScene& Scene, FParts& Parts)
	{
		TearRound(Scene, Parts, 360.0f);
	}

	// ---------------------------------------------------------------- the Greatsword: it cuts and crushes what is there

	/** A tear as long as the blade's way, low and near the end of its reach. It closes from both ends. */
	void LongTear(const FScene& Scene, FParts& Parts, float Degrees, float Seconds)
	{
		TearRound(Scene, Parts, Degrees);
		Parts.Last().Asks.Last().Seconds = Seconds;
	}
	/** Erasure: as far round as it strikes (`Angle=140` in its row; `tools/tests/test_void_greatsword_look.py` holds the two together). */
	constexpr float ErasureDegrees = 140.0f;
	/** WHAT IS LARGE IN THE AIR IS GONE IN 0.6 SECONDS, as every tear of the Void, so that it hides no warning. */
	constexpr float ErasureSeconds = 0.6f;
	void ErasureCuts(const FScene& Scene, FParts& Parts)
	{
		LongTear(Scene, Parts, ErasureDegrees, ErasureSeconds);
	}
	void ErasureCutsHalfRound(const FScene& Scene, FParts& Parts)
	{
		LongTear(Scene, Parts, 180.0f, ErasureSeconds);
	}
	void ErasureCutsAllRound(const FScene& Scene, FParts& Parts)
	{
		LongTear(Scene, Parts, 360.0f, ErasureSeconds);
	}

	/** ERASURE'S CUT STAYS (its enchantment): a slit where the tear was, exactly as far round as it goes on cutting, until it does no more. */
	void TheSlitStays(const FScene& Scene, FParts& Parts)
	{
		constexpr float HighCm = 6.0f;
		TearRound(Scene, Parts, Scene.Place.Degrees > 0.0f ? Scene.Place.Degrees : ErasureDegrees);
		Parts.Last().Asks.Last().SizeCm = HighCm;
		Parts.Last().Asks.Last().Seconds = 0.0f;
	}
	/** And it opens wide at each enemy it cuts: level, along the slit, on the side of the body the camera sees. */
	void TheSlitOpens(const FScene& Scene, FParts& Parts)
	{
		const FVector Out = (Scene.Place.At - Scene.Place.Toward).GetSafeNormal2D(UE_SMALL_NUMBER, Scene.User.GetActorForwardVector());
		const double Half = FMath::Clamp(RadiusOf(Scene.Place.Body) * 2.2, 70.0, 150.0);
		const FVector Middle = Scene.Place.At + FCataclysmVoidForms::TowardTheCamera(Scene.World) * RadiusOf(Scene.Place.Body) * 0.9;
		const FVector Along = (FVector::UpVector ^ Out) * Half;
		Parts.AddDefaulted_GetRef().Asks.Add(Form(EForm::Tear, Middle, Middle + Along, static_cast<float>(Half * 2.0), static_cast<float>(Half * 0.62), 0.45f));
	}

	/** Collapse: the floor itself is drawn into folds toward the sword, from as far as it strikes. IT MOVES THE PICTURE OF THE FLOOR ALONE (`CLOTH_TAKES` in
	 *  `tools/void_staff_texts.py`). */
	void TheFloorIsDrawnIn(const FScene& Scene, FParts& Parts)
	{
		Parts.AddDefaulted_GetRef().Asks.Add(Form(EForm::Cloth, Scene.Place.At, Scene.Place.At, 0.0f, Scene.Place.RadiusCm * 2.0f, 0.9f));
	}
	/** COLLAPSE LEAVES A HOLE (its enchantment): deep, as narrow as it may be for one to stand beside it, and crumbs that creep in from as far as it draws. */
	void AHoleStaysOpen(const FScene& Scene, FParts& Parts)
	{
		constexpr float HoleCm = 180.0f;
		FCataclysmVoidPart& Part = Parts.AddDefaulted_GetRef();
		Part.Asks.Add(Form(EForm::Hole, Scene.Place.At, Scene.Place.At, /*deep*/ 420.0f, HoleCm, /*Seconds=*/0.0f));
		Part.Asks.Add(Form(EForm::Stones, Scene.Place.At, Scene.Place.At, Scene.Place.RadiusCm, HoleCm, /*Seconds=*/0.0f));
	}
	/** What is drawn by a place has threads to it, EVERYBODY WHO IS, out of the body as it is seen. Made anew twice a second. */
	constexpr float ThreadsAgainEverySeconds = 0.5f;
	void ThreadsFromTheDrawn(const FScene& Scene, FParts& Parts)
	{
		FCataclysmVoidPart& Part = Parts.AddDefaulted_GetRef();
		for (const AActor* const One : UCataclysmTargeting::FindEnemiesInSphere(&Scene.World, &Scene.User, Scene.Place.At, Scene.Place.RadiusCm))
		{
			const FVector From = FCataclysmBodySlide::SeenAt(*One);
			// NOT FROM ONE THAT IS THERE ALREADY.
			if (FVector::DistSquared2D(From, Scene.Place.At) > FMath::Square(60.0))
			{
				Part.Asks.Add(Form(EForm::Threads, From, Scene.Place.At, 0.0f, 8.0f, ThreadsAgainEverySeconds + 0.12f));
			}
		}
	}

	/** FALL INWARD: its user is a black drop while it falls. WITH THE HIPS, WHEREVER THE MOVEMENT TAKES THEM: held by the body's own middle, the head stood out of it as the body curled up
	 *  (2027-01-01). A third higher than it is wide (`CLOT`), its middle a little over the hips, so that head and feet are in it. Only the user's own body is one. */
	void TheDropRoundTheBody(const FScene& Scene, FParts& Parts)
	{
		const ACharacter* const Body = Cast<ACharacter>(&Scene.User);
		USkeletalMeshComponent* const Mesh = Body ? Body->GetMesh() : nullptr;
		if (!Mesh || Scene.Place.bFromADevice || Scene.Place.bFromACopy)
		{
			return;
		}
		constexpr float DropCm = 150.0f;
		constexpr double OverTheHipsCm = 12.0;
		const FName Middle(TEXT("pelvis"));
		const bool bHasHips = Mesh->DoesSocketExist(Middle);
		const FVector At = (bHasHips ? Mesh->GetSocketLocation(Middle) : Body->GetActorLocation()) + FVector(0.0, 0.0, OverTheHipsCm);
		FCataclysmVoidPart& Part = Parts.AddDefaulted_GetRef();
		FCataclysmVoidFormAsk& Drop = Part.Asks.Add_GetRef(Form(EForm::Clot, At, At + Body->GetActorForwardVector() * 100.0, 0.0f, DropCm, /*Seconds=*/0.0f));
		Drop.Clot = ECataclysmVoidClot::Drops;
		Part.Holds.On = Mesh;
		Part.Holds.Bone = bHasHips ? Middle : NAME_None;
		Part.Holds.bKeepsItsDirection = true;
	}
	/** And the floor dips where it comes down, as far as it drags. */
	void TheFloorDips(const FScene& Scene, FParts& Parts)
	{
		Parts.AddDefaulted_GetRef().Asks.Add_GetRef(Form(EForm::Cloth, Scene.Place.At, Scene.Place.At, 0.0f, Scene.Place.RadiusCm * 2.0f, 0.6f)).bDips = true;
	}

	/** DARK STAR: a heavy, lumpy ball that rolls and drips, and the floor round it is bent. Not the Staff's ball, which is smooth, small and stands in a disc of dust. */
	constexpr float StarCm = 80.0f;
	void StarIn(FCataclysmVoidPart& Part, const FVector& At, const FVector& Flies, ECataclysmVoidClot Does)
	{
		Part.Asks.Add_GetRef(Form(EForm::Clot, At, At + Flies * 100.0, 0.0f, StarCm, /*Seconds=*/0.0f)).Clot = Does;
		Part.Asks.Add_GetRef(Form(EForm::Lens, At, At + Flies * 100.0, StarCm, StarCm * 2.9f, /*Seconds=*/0.0f)).bBendsAlone = true;
	}
	void TheStarFlies(const FScene& Scene, FParts& Parts)
	{
		const FVector Flies = Scene.On ? Scene.On->GetForwardVector() : (Scene.Place.Toward - Scene.Place.At).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
		FCataclysmVoidPart& Star = Parts.AddDefaulted_GetRef();
		StarIn(Star, Scene.Place.At, Flies, ECataclysmVoidClot::Stays);
		Star.Holds.On = Scene.On;
		// WHAT DRIPS OFF IT FALLS DOWN and not the way it flies.
		FCataclysmVoidPart& Drops = Parts.AddDefaulted_GetRef();
		const FVector Under = Scene.Place.At - FVector(0.0, 0.0, StarCm * 0.42);
		Drops.Asks.Add_GetRef(Form(EForm::Drips, Under, Under, /*LengthCm=*/70.0f, /*SizeCm=*/9.0f, /*Seconds=*/0.0f)).bFalls = true;
		Drops.Holds.On = Scene.On;
		Drops.Holds.bKeepsItsDirection = true;
	}
	/** DARK STAR HANGS (its enchantment): the same ball, which was there already, sinks to knee height and turns there. Knee height over the floor under it. */
	void TheStarHangs(const FScene& Scene, FParts& Parts)
	{
		FCataclysmVoidPart& Star = Parts.AddDefaulted_GetRef();
		StarIn(Star, Scene.Place.At, FVector::ForwardVector, ECataclysmVoidClot::IsThere);
		Star.DrawnTo = CataclysmEffectPlacement::OnTheFloor(&Scene.World, Scene.Place.At) + FVector(0.0, 0.0, ACataclysmProjectile::HangsSeenOverTheFloorCm);
		Star.DrawnWithinSeconds = 0.45f;
	}
	/** It bursts: it swells, its violet inside comes through the skin, and the rest is the effect's (`TurnsOut`). WITH THE ENCHANTMENT THAT DRAGS TO ITS OWN MIDDLE a core
	 *  is left there, so that it is seen where everybody goes. */
	void TheStarTurnsOut(const FScene& Scene, FParts& Parts)
	{
		FCataclysmVoidPart& Part = Parts.AddDefaulted_GetRef();
		Part.Asks.Add_GetRef(Form(EForm::Clot, Scene.Place.At, Scene.Place.At + FVector::ForwardVector * 100.0, StarCm, StarCm * 1.55f, 0.28f)).Clot = ECataclysmVoidClot::Bursts;
		if (Scene.Place.bDragsToItself)
		{
			constexpr float CoreCm = 42.0f, LongerSeconds = 0.35f;
			Part.Asks.Add_GetRef(Form(EForm::Clot, Scene.Place.At, Scene.Place.At + FVector::ForwardVector * 100.0, 0.0f, CoreCm, 0.28f + LongerSeconds + 0.33f)).Clot =
				ECataclysmVoidClot::IsThere;
		}
	}

	/** The ghost of a blade: a small slanting tear opens in the enemy and shuts, across the way from the user. NO VOID SKILL'S OWN: any blow may have it. */
	void CutInTheBody(const FScene& Scene, FParts& Parts)
	{
		const FVector ToTheUser = (Scene.Place.Toward - Scene.Place.At).GetSafeNormal2D(UE_SMALL_NUMBER, -Scene.User.GetActorForwardVector());
		const double Half = FMath::Clamp(HeightOf(Scene.Place.Body) * 0.35, 45.0, 140.0);
		const FVector Along = ((ToTheUser ^ FVector::UpVector) * 0.8 + FVector::UpVector * 0.6) * Half;
		const FVector Middle = Scene.Place.At + ToTheUser * RadiusOf(Scene.Place.Body) * 0.6;
		Parts.AddDefaulted_GetRef().Asks.Add(Form(EForm::Tear, Middle, Middle + Along, static_cast<float>(Half * 2.0),
												  static_cast<float>(Half * 0.4), 0.45f));
	}

	/** THE EFFECTS OF SLIME. */
	constexpr FCataclysmSkillVisual Effects[] = {
		// WHAT ANY TRAP OR GADGET SHOWS ITSELF, whatever Void skill it holds.
		{TEXT("Void_Device"), EMoment::DeviceStrikes, Spit, ESize::Body, SplashBodyCm, StruckAtOnce},
		{TEXT("Void_Device"), EMoment::DeviceFlares, Burst, ESize::Body, 150.0f, 6},
		{TEXT("Void_Device"), EMoment::DeviceWave, Ripple, ESize::Radius, RippleRadiusCm, 4},
		{TEXT("Void_Device"), EMoment::DeviceBursts, Burst, ESize::Radius, BurstRadiusCm, 6},
		{TEXT("Void_Device"), EMoment::DeviceGives, Stain, ESize::Length, StainLengthCm, 4},
		{TEXT("Void_Device"), EMoment::DeviceGiven, Climb, ESize::Body, SplashBodyCm, 3},
		{TEXT("Void_Device"), EMoment::DeviceHolds, Holds, ESize::Radius, HoldsRadiusCm, 12},

		// AND WHAT FOLLOWS ANY VOID BLOW: small, because a splash of the skill's own is there already, and a burst as wide as it strikes.
		{TEXT("Void_AnyStrike"), EMoment::StruckAgain, Splash, ESize::Body, QuietSplashBodyCm, StruckAtOnce},
		{TEXT("Void_AnyStrike"), EMoment::Blast, Burst, ESize::Radius, BurstRadiusCm, 6},

		// THE FIST. A splash on the side of the fist, and no arc.
		{TEXT("Void_Fist_Basic"), EMoment::Hit, Splash, ESize::Body, QuietSplashBodyCm, StruckAtOnce},
		{TEXT("Void_Fist_Heavy"), EMoment::Hit, Splash, ESize::Body, SplashBodyCm, StruckAtOnce},
		{TEXT("Void_Fist_Ultimate"), EMoment::Hit, Splash, ESize::Body, SplashBodyCm, StruckAtOnce},
		{TEXT("Void_Fist_Ultimate"), EMoment::Eaten, Burst, ESize::Body, 150.0f, 3},
		{TEXT("Void_Fist_Movement"), EMoment::Arrive, Burst, ESize::Radius, BurstRadiusCm, 3},
		{TEXT("Void_Fist_Special"), EMoment::Hit, Splash, ESize::Body, SplashBodyCm, StruckAtOnce},

		// THE WHIP.
		{TEXT("Void_Whip_Basic"), EMoment::Hit, Splash, ESize::Body, QuietSplashBodyCm, StruckAtOnce},
		{TEXT("Void_Whip_Heavy"), EMoment::Hit, Splash, ESize::Body, SplashBodyCm, StruckAtOnce},
		{TEXT("Void_Whip_Ultimate"), EMoment::Hit, Splash, ESize::Body, QuietSplashBodyCm, StruckAtOnce},
		{TEXT("Void_Whip_Movement"), EMoment::Leave, Burst, ESize::Radius, BurstRadiusCm, 3},
		{TEXT("Void_Whip_Movement"), EMoment::Arrive, Burst, ESize::Radius, BurstRadiusCm, 3},
		{TEXT("Void_Whip_Special"), EMoment::Hit, Splash, ESize::Body, SplashBodyCm, StruckAtOnce},

		// THE STAFF. Shard Rain's glass is a kind of look of its own (`CataclysmShardRainLook.h`).
		{TEXT("Void_Staff_Basic"), EMoment::Hit, Splash, ESize::Body, QuietSplashBodyCm, StruckAtOnce},
		// THE BALL'S END, ONCE FOR EVERY BALL where its way ends, on whom it struck there or on nobody (`UCataclysmProjectileSkill::DrawWhereAShotBurst`).
		{TEXT("Void_Staff_Basic"), EMoment::Arrive, GoesOut, ESize::Body, FallsInBodyCm, StruckAtOnce, /*KeptByTag=*/nullptr, /*bOnTheFloor=*/false, /*bBeforeTheBody=*/true},
		{TEXT("Void_Staff_Support"), EMoment::Arrive, Thud, ESize::Body, ThudBodyCm, 3},
		// ITS ENCHANTMENT: slime runs after a well that follows the aim.
		{TEXT("Void_Staff_Support"), EMoment::Follows, Stain, ESize::Length, StainLengthCm, 14},
		{TEXT("Void_Staff_Heavy"), EMoment::Hit, Splash, ESize::Body, SplashBodyCm, StruckAtOnce},
		{TEXT("Void_Staff_Heavy"), EMoment::Arrive, FallsIn, ESize::Body, FallsInBodyCm, 6},
		{TEXT("Void_Staff_Ultimate"), EMoment::Hit, Splash, ESize::Body, SplashBodyCm, StruckAtOnce},
		{TEXT("Void_Staff_Movement"), EMoment::Hit, Splash, ESize::Body, QuietSplashBodyCm, StruckAtOnce},
		{TEXT("Void_Staff_Movement"), EMoment::Way, Creases, ESize::Length, CreasesLengthCm, 4},

		// THE GREATSWORD. The eyes on its blade are a kind of look of their own (`CataclysmBladeEyes.h`).
		{TEXT("Void_Greatsword_Support"), EMoment::StoreBursts, EyesBreak, ESize::Radius, EyesBreakRadiusCm, 2},
		{TEXT("Void_Greatsword_Heavy"), EMoment::Hit, Splash, ESize::Body, SplashBodyCm, StruckAtOnce},
		{TEXT("Void_Greatsword_Ultimate"), EMoment::Way, Thud, ESize::Body, ThudBodyCm, 2, /*KeptByTag=*/nullptr, /*bOnTheFloor=*/true},
		{TEXT("Void_Greatsword_Ultimate"), EMoment::Hit, Splash, ESize::Body, QuietSplashBodyCm, StruckAtOnce},
		{TEXT("Void_Greatsword_Movement"), EMoment::InTheAir, DropTail, ESize::Body, DropTailBodyCm, 2},
		{TEXT("Void_Greatsword_Movement"), EMoment::Arrive, Thud, ESize::Body, ThudBodyCm, 2, /*KeptByTag=*/nullptr, /*bOnTheFloor=*/true},
		{TEXT("Void_Greatsword_Special"), EMoment::Arrive, TurnsOut, ESize::Radius, TurnsOutRadiusCm, 4},
		{TEXT("Void_Greatsword_Special"), EMoment::Hit, Splash, ESize::Body, SplashBodyCm, StruckAtOnce},
		// THE DAGGER. What else it shows is a kind of look of its own (`CataclysmVoidDaggerLook.h`).
		{TEXT("Void_Dagger_Support"), EMoment::OpensAgain, Splash, ESize::Body, QuietSplashBodyCm, StruckAtOnce},
		{TEXT("Void_Dagger_Heavy"), EMoment::Hit, Splash, ESize::Body, QuietSplashBodyCm, StruckAtOnce},
		{TEXT("Void_Dagger_Heavy"), EMoment::Hit, Spurts, ESize::Body, SplashBodyCm, StruckAtOnce},
		{TEXT("Void_Dagger_Heavy"), EMoment::AlsoCut, Splash, ESize::Body, QuietSplashBodyCm, StruckAtOnce},
		{TEXT("Void_Dagger_Ultimate"), EMoment::GoesInside, Slips, ESize::Length, SlipsLengthCm, 4},
		{TEXT("Void_Dagger_Ultimate"), EMoment::ComesOutside, BackBursts, ESize::Radius, BurstRadiusCm, 4},
		{TEXT("Void_Dagger_Ultimate"), EMoment::Hit, Splash, ESize::Body, SplashBodyCm, StruckAtOnce},
		{TEXT("Void_Dagger_Movement"), EMoment::Carried, SmearIt, ESize::Body, SplashBodyCm, 3},
		{TEXT("Void_Dagger_Movement"), EMoment::Fed, SmearOn, ESize::Body, SplashBodyCm, 3},
		{TEXT("Void_Dagger_Movement"), EMoment::Hit, Splash, ESize::Body, QuietSplashBodyCm, StruckAtOnce},
		{TEXT("Void_Dagger_Movement"), EMoment::Eaten, Slips, ESize::Length, SlipsLengthCm, 6},
		{TEXT("Void_Dagger_Special"), EMoment::Hit, Splash, ESize::Body, SplashBodyCm, StruckAtOnce},
		// THE SPEAR. What else it shows is a kind of look of its own (`CataclysmVoidSpearLook.h`).
		{TEXT("Void_Spear_Heavy"), EMoment::Hit, Splash, ESize::Body, QuietSplashBodyCm, StruckAtOnce},
		{TEXT("Void_Spear_Ultimate"), EMoment::Arrive, Thud, ESize::Body, ThudBodyCm, 2, /*KeptByTag=*/nullptr, /*bOnTheFloor=*/true},
		{TEXT("Void_Spear_Ultimate"), EMoment::Hit, Splash, ESize::Body, QuietSplashBodyCm, StruckAtOnce},
		{TEXT("Void_Spear_Movement"), EMoment::Hit, Splash, ESize::Body, QuietSplashBodyCm, StruckAtOnce},
		{TEXT("Void_Spear_Special"), EMoment::Hit, Splash, ESize::Body, SplashBodyCm, StruckAtOnce},

		// THE AURA, with any weapon.
		// ALL ELSE OF FEEDING DARK IS SEEN BY ITS OWN KIND OF LOOK (`CataclysmFeedingDarkLook.h`).
		{TEXT("Void_All_Aura"), EMoment::Fed, Climb, ESize::Body, SplashBodyCm, 3},
	};

	/** AND THE FORMS. */
	constexpr FCataclysmVoidLook Forms[] = {
		{TEXT("Void_Device"), EMoment::DeviceStrikes, &DeviceStrikes, EForm::Eye},
		{TEXT("Void_Device"), EMoment::DeviceFlares, &DeviceFlares, EForm::Eye},
		{TEXT("Void_Device"), EMoment::DevicePulls, &DevicePulls, EForm::Threads},
		{TEXT("Void_AnyStrike"), EMoment::HalfRound, &HalfRound, EForm::Tear},
		{TEXT("Void_AnyStrike"), EMoment::AllRound, &AllRound, EForm::Tear},
		{TEXT("Void_AnyStrike"), EMoment::Phantom, &CutInTheBody, EForm::Tear},
		{TEXT("Void_AnyStrike"), EMoment::Mad, &HoleInTheFace, EForm::Tear, EForm::Drips},

		{TEXT("Void_Fist_Support"), EMoment::While, &MouthsInThePalms, EForm::Mouth},
		{TEXT("Void_Fist_Support"), EMoment::Eaten, &OneBite, EForm::Mouth},
		{TEXT("Void_Fist_Support"), EMoment::HandedOn, &TheBiteGoesOn, EForm::Mouth, EForm::Threads},
		{TEXT("Void_Fist_Heavy"), EMoment::Way, &OneThickArm, EForm::Arm},
		{TEXT("Void_Fist_Heavy"), EMoment::Dragged, &ThreadsOverTheWay, EForm::Threads},
		{TEXT("Void_Fist_Heavy"), EMoment::ThrownOut, &TheArmHurls, EForm::Arm},
		{TEXT("Void_Fist_Heavy"), EMoment::Wound, &ShardsInTheBody, EForm::Shards},
		{TEXT("Void_Fist_Ultimate"), EMoment::Way, &MouthOverTheEnemy, EForm::Mouth},
		{TEXT("Void_Fist_Ultimate"), EMoment::Dragged, &AnArmOutOfTheMouth, EForm::Arm},
		{TEXT("Void_Fist_Ultimate"), EMoment::Frightens, &TheMouthGapes, EForm::Mouth},
		{TEXT("Void_Fist_Movement"), EMoment::Leave, &StrandsFromTheBody, EForm::Drips},
		{TEXT("Void_Fist_Movement"), EMoment::Pinned, &HoldTheFeet, EForm::Arm},
		{TEXT("Void_Fist_Special"), EMoment::Hit, &StripToTheHand, EForm::Threads, EForm::Eye},

		{TEXT("Void_Whip_Basic"), EMoment::Way, &OneLash, EForm::Arm},
		{TEXT("Void_Whip_Support"), EMoment::While, &ArmsFeelingAround, EForm::Arm, EForm::Count, 0.5f},
		{TEXT("Void_Whip_Support"), EMoment::HoldsAPlace, &ArmsFeelingAround, EForm::Arm, EForm::Count, 0.5f},
		{TEXT("Void_Whip_Support"), EMoment::Cursed, &HoldOnToTheSlowed, EForm::Arm},
		{TEXT("Void_Whip_Support"), EMoment::Wound, &ShardsInTheBody, EForm::Shards},
		{TEXT("Void_Whip_Heavy"), EMoment::Way, &ThreeLashes, EForm::Arm},
		{TEXT("Void_Whip_Heavy"), EMoment::Dragged, &ThreadsOverTheWay, EForm::Threads},
		{TEXT("Void_Whip_Heavy"), EMoment::Cursed, &HoldOnToTheSlowed, EForm::Arm},
		{TEXT("Void_Whip_Heavy"), EMoment::HandedOn, &ThreadsBetweenTheBound, EForm::Threads},
		{TEXT("Void_Whip_Heavy"), EMoment::Wound, &ShardsInTheBody, EForm::Shards},
		{TEXT("Void_Whip_Ultimate"), EMoment::Way, &RingBeatingOutward, EForm::Arm},
		{TEXT("Void_Whip_Ultimate"), EMoment::Dragged, &ThreadsOverTheWay, EForm::Threads},
		{TEXT("Void_Whip_Ultimate"), EMoment::HoldsAPlace, &DeepHoleAtThePoint, EForm::Hole},
		{TEXT("Void_Whip_Movement"), EMoment::Under, &StainWithBubbles, EForm::Hole, EForm::Mouth},
		{TEXT("Void_Whip_Movement"), EMoment::Leave, &PulledUnder, EForm::Hole, EForm::Arm},
		{TEXT("Void_Whip_Movement"), EMoment::Arrive, &SetDown, EForm::Hole, EForm::Arm},
		{TEXT("Void_Whip_Special"), EMoment::Arrive, &RingClosing, EForm::Arm},
		{TEXT("Void_Whip_Special"), EMoment::HoldsAPlace, &LowRingWaiting, EForm::Arm},
		{TEXT("Void_Whip_Special"), EMoment::Dragged, &ThreadsOverTheWay, EForm::Threads},
		{TEXT("Void_Whip_Special"), EMoment::Pinned, &HoldTheFeet, EForm::Arm},
		{TEXT("Void_Whip_Special"), EMoment::Wound, &ShardsInTheBody, EForm::Shards},

		{TEXT("Void_Staff_Basic"), EMoment::Flight, &BallThatFlies, EForm::Ball, EForm::Lens},
		{TEXT("Void_Staff_Basic"), EMoment::Arrive, &BallFallsIntoItself, EForm::Ball, EForm::Lens},
		{TEXT("Void_Staff_Support"), EMoment::LeftBehind, &HoleThatDrawsIn, EForm::Hole, EForm::Stones},
		{TEXT("Void_Staff_Support"), EMoment::Cursed, &HoldOnToTheSlowed, EForm::Arm},
		{TEXT("Void_Staff_Support"), EMoment::Finish, &TheHoleBites, EForm::Mouth},
		{TEXT("Void_Staff_Heavy"), EMoment::Readies, &BallCloses, EForm::Lens, EForm::Stones},
		{TEXT("Void_Staff_Heavy"), EMoment::Dragged, &ThreadsOverTheWay, EForm::Threads},
		{TEXT("Void_Staff_Heavy"), EMoment::Arrive, &BallClosesAtOnce, EForm::Lens, EForm::Stones},
		{TEXT("Void_Staff_Heavy"), EMoment::Arrive, &BallEndsOverThem, EForm::Ball, EForm::Lens},
		{TEXT("Void_Staff_Ultimate"), EMoment::Readies, &WallsRise, EForm::Sack},
		{TEXT("Void_Staff_Ultimate"), EMoment::Arrive, &WallsClose, EForm::Sack},
		{TEXT("Void_Staff_Ultimate"), EMoment::Dragged, &ThreadsOverTheWay, EForm::Threads},
		{TEXT("Void_Staff_Ultimate"), EMoment::HoldsAPlace, &AFoldStays, EForm::Sack},
		{TEXT("Void_Staff_Movement"), EMoment::Way, &TheFloorFolds, EForm::Fold},
		{TEXT("Void_Staff_Movement"), EMoment::Dragged, &ThreadsOverTheWay, EForm::Threads},
		{TEXT("Void_Staff_Movement"), EMoment::ChangesPlaces, &TheFloorTurnsOver, EForm::Page},

		{TEXT("Void_Greatsword_Heavy"), EMoment::Way, &ErasureCuts, EForm::Tear},
		{TEXT("Void_Greatsword_Heavy"), EMoment::HalfRound, &ErasureCutsHalfRound, EForm::Tear},
		{TEXT("Void_Greatsword_Heavy"), EMoment::AllRound, &ErasureCutsAllRound, EForm::Tear},
		{TEXT("Void_Greatsword_Heavy"), EMoment::HoldsAPlace, &TheSlitStays, EForm::Tear},
		{TEXT("Void_Greatsword_Heavy"), EMoment::Phantom, &TheSlitOpens, EForm::Tear},
		{TEXT("Void_Greatsword_Heavy"), EMoment::Wound, &ShardsInTheBody, EForm::Shards},
		{TEXT("Void_Greatsword_Ultimate"), EMoment::Way, &TheFloorIsDrawnIn, EForm::Cloth},
		{TEXT("Void_Greatsword_Ultimate"), EMoment::Dragged, &ThreadsOverTheWay, EForm::Threads},
		{TEXT("Void_Greatsword_Ultimate"), EMoment::LeftBehind, &AHoleStaysOpen, EForm::Hole, EForm::Stones},
		{TEXT("Void_Greatsword_Ultimate"), EMoment::HoldsAPlace, &ThreadsFromTheDrawn, EForm::Threads, EForm::Count, ThreadsAgainEverySeconds},
		{TEXT("Void_Greatsword_Ultimate"), EMoment::Wound, &ShardsInTheBody, EForm::Shards},
		{TEXT("Void_Greatsword_Movement"), EMoment::Leave, &StrandsFromTheBody, EForm::Drips},
		{TEXT("Void_Greatsword_Movement"), EMoment::InTheAir, &TheDropRoundTheBody, EForm::Clot},
		{TEXT("Void_Greatsword_Movement"), EMoment::Arrive, &TheFloorDips, EForm::Cloth},
		{TEXT("Void_Greatsword_Movement"), EMoment::Dragged, &ThreadsOverTheWay, EForm::Threads},
		{TEXT("Void_Greatsword_Special"), EMoment::Flight, &TheStarFlies, EForm::Clot, EForm::Lens, /*AgainEverySeconds=*/0.0f, EForm::Drips},
		{TEXT("Void_Greatsword_Special"), EMoment::Hangs, &TheStarHangs, EForm::Clot, EForm::Lens},
		{TEXT("Void_Greatsword_Special"), EMoment::HoldsAPlace, &ThreadsFromTheDrawn, EForm::Threads, EForm::Count, ThreadsAgainEverySeconds},
		{TEXT("Void_Greatsword_Special"), EMoment::Arrive, &TheStarTurnsOut, EForm::Clot},
		{TEXT("Void_Greatsword_Special"), EMoment::Dragged, &ThreadsOverTheWay, EForm::Threads},
		{TEXT("Void_Greatsword_Special"), EMoment::Wound, &ShardsInTheBody, EForm::Shards},
		{TEXT("Void_Dagger_Heavy"), EMoment::Wound, &ShardsInTheBody, EForm::Shards},
		{TEXT("Void_Dagger_Special"), EMoment::Wound, &ShardsInTheBody, EForm::Shards},
		{TEXT("Void_Spear_Ultimate"), EMoment::Cursed, &HoldOnToTheSlowed, EForm::Arm},
		{TEXT("Void_Spear_Ultimate"), EMoment::Dragged, &ThreadsOverTheWay, EForm::Threads},
		{TEXT("Void_Spear_Special"), EMoment::Dragged, &ThreadsOverTheWay, EForm::Threads},
	};
}

TConstArrayView<FCataclysmSkillVisual> CataclysmSkillVisualRows::Void()
{
	return CataclysmSkillVisualsVoidFile::Effects;
}

TConstArrayView<FCataclysmVoidLook> CataclysmSkillVisualRows::VoidForms()
{
	return CataclysmSkillVisualsVoidFile::Forms;
}
