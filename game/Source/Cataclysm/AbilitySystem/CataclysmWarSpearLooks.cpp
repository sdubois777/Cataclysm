// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmWarSpearLooks.h"

#include "AbilitySystem/CataclysmEffectPlacement.h"
#include "AbilitySystem/CataclysmGroundLook.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmMinionBodyComponent.h"
#include "AbilitySystem/CataclysmModelLook.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "AbilitySystem/CataclysmSkillBodies.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmWarSign.h"
#include "AbilitySystem/CataclysmWarWorn.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Algo/Count.h"
#include "Camera/CameraComponent.h"
#include "Cataclysm.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dungeon/CataclysmEnemyStrength.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "TimerManager.h"

#define CATACLYSM_WAR(Name) TEXT("/Game/Models/War/SM_War_" Name ".SM_War_" Name)

namespace CataclysmWarSpearLooksFile
{
	using EMoment = ECataclysmVisualMoment;
	using ESign = ECataclysmWarSign;
	using EPiece = ACataclysmSpearPiece::EDoes;

	constexpr const TCHAR* Thrust = TEXT("War_Spear_Basic");
	constexpr const TCHAR* Phalanx = TEXT("War_Spear_Support");
	constexpr const TCHAR* Impaler = TEXT("War_Spear_Heavy");
	constexpr const TCHAR* Ballista = TEXT("War_Spear_Special");
	constexpr const TCHAR* Fortress = TEXT("War_Spear_Ultimate");
	constexpr const TCHAR* Charge = TEXT("War_Spear_Movement");

	struct FSignRow
	{
		const TCHAR* SkillRow;
		EMoment Moment;
		ESign Sign;
	};
	// WHAT NAILS A FOOT DOWN IS NO SIGN OF IRON ANY MORE: a split stake and the ballista's own bolt, pale and as thick as those that struck
	// (`ACataclysmSpearPiece::NailTheFoot`). The thin iron ones were not seen from the game's camera.
	constexpr FSignRow Signs[] = {
		{Phalanx, EMoment::While, ESign::BannerCloth},
		{Impaler, EMoment::Wound, ESign::OpenCut},
	};

	// HIP HIGH, 57 CM WIDE AND OF PALE OAK (`tools/models/war_spear_round_2.py`). The first ones were knee high, darkened and stood under the ballista's bow:
	// the coordinating session, 2026-12-30, "NO SHIELD EVER APPEARS".
	constexpr const TCHAR* ShieldFoot = CATACLYSM_WAR("TallShield_foot");
	constexpr const TCHAR* ShieldPlanks = CATACLYSM_WAR("TallShield_shield");
	constexpr const TCHAR* ShieldProp = CATACLYSM_WAR("TallShield_prop");
	constexpr const TCHAR* ShieldCloth = CATACLYSM_WAR("TallShield_cloth");
	// THE CLOTH OVER A SHIELD'S UPPER EDGE (`tools/models/war_spear_round_3.py`): 30 cm wide and 45 long, a hand of it behind the planks and the rest down
	// their front. The banner's strip, nailed under the upper band, hung in the shield's own shade and was not seen as blue-grey.
	constexpr const TCHAR* EdgeCloth = CATACLYSM_WAR("EdgeCloth_cloth");
	// THE STAKES OF THE FIVE (`CataclysmMinionBodiesWar.cpp`), which stand straight up as models, and how long each is over the floor.
	constexpr const TCHAR* StakeKinds[] = {CATACLYSM_WAR("SplitStake1_stake"), CATACLYSM_WAR("SplitStake2_stake"), CATACLYSM_WAR("SplitStake3_stake")};
	constexpr double StakeLongCm[] = {142.0, 130.0, 150.0};
	// THE BALLISTA'S BOLT AS IT FLIES, and as it stands in whoever it nailed: 171 cm from its string end, which is its nought, to its point.
	constexpr const TCHAR* PaleBolt = CATACLYSM_WAR("PaleBolt_bolt");
	constexpr double BoltLongCm = 171.0;
	// THE LIFTED PIECES OF FLOOR ROUND A STAKE THAT WAITS: two of the slabs that lean beside War's cracks, small, each drawn many times.
	constexpr const TCHAR* CollarKinds[] = {TEXT("/Game/Effects/Meshes/SM_FX_Stone_Slab_2.SM_FX_Stone_Slab_2"),
											TEXT("/Game/Effects/Meshes/SM_FX_Stone_Slab_5.SM_FX_Stone_Slab_5")};
	constexpr const TCHAR* Earth = TEXT("/Game/Effects/Materials/M_War_Slab.M_War_Slab");

	/** WHERE THE PARTS OF A SHIELD TURN, from the middle of its foot; +x is its front (`AXLE` and `PROP_AT` in that script, Y the other way). */
	const FVector ShieldTurnsAt(0.0, 0.0, 3.0);
	const FVector PropOnTheShield(-5.6, -0.6, 60.0);
	constexpr float PropFoldsDegrees = 28.0f;
	/**
	 * THE PROP WAS MADE FOR A SHIELD THAT LEANS BACK BY TEN DEGREES. At 22 its foot would stand 16 cm in the floor, so it swings out from the planks by
	 * so much as they come up, and its foot is 7 cm in the floor as it was: 71 cm long from an eye that is then 54 cm high.
	 */
	constexpr float PropSwingsOutDegrees = 19.5f;

	/** NOT EVENLY ROUND THE MACHINE, and none as high as another. The one in the middle has the cloth. */
	constexpr float ShieldAt[] = {28.0f, 141.0f, 262.0f};
	constexpr float ShieldSize[] = {1.0f, 0.92f, 0.98f};
	/** CLEAR OF THE BOW OF A BALLISTA, whose arms reach 106 cm as it turns to aim, and nearer to a slimmer machine. */
	constexpr float RoundABallistaCm = 126.0f;
	constexpr float RoundATurretCm = 80.0f;

	/**
	 * WHERE THE IMPALER'S FIVE STAND ROUND WHOEVER STEPPED ON IT (`StakesStand` in `CataclysmMinionBodiesWar.cpp`, and `STAKE_WAY` in
	 * `tools/generate_war_spear.py`, which draws a puff at each): what each breaks loose is thrown outward from there.
	 */
	constexpr float FiveStandAtDegrees[] = {8.0f, 83.0f, 149.0f, 221.0f, 297.0f};
	constexpr double FiveStandOutCm = 40.0;
	/**
	 * THE STONES A STAKE OR A MACHINE BREAKS LOOSE AS IT COMES THROUGH THE FLOOR: models, thrown to one side, that fall and lie for a second. Until
	 * 2026-12-30 they were flat pictures in the effect, "paper cut-outs" from the game's camera.
	 */
	constexpr float StonesFromCm = 8.0f;
	constexpr float StonesToCm = 20.0f;
	constexpr float StonesLieSeconds = 1.0f;
	constexpr int32 StonesOfOneOfFive = 3;
	constexpr int32 StonesOfAMachine = 6;
	/** WHEN EACH USER'S THRUST LAST LANDED ON SOMEBODY, in its world's seconds: one that landed on nobody throws its jet of dust. */
	TMap<TWeakObjectPtr<const AActor>, double> ThrustLandedAt;
	/** A machine that is so far from where it broke the floor has left that place. */
	constexpr double LeftItsPlaceCm = 80.0;
	/** How far before its user's feet the butt of the spear comes down, where the cracks of Iron Fortress begin. */
	constexpr double ButtComesDownCm = 45.0;

	bool Has(FName SkillRow, TOptional<EMoment> Moment)
	{
		const auto Is = [&](const TCHAR* Row, EMoment At) { return SkillRow == FName(Row) && (!Moment || *Moment == At); };
		for (const FSignRow& Row : Signs)
		{
			if (Is(Row.SkillRow, Row.Moment))
			{
				return true;
			}
		}
		return Is(Phalanx, EMoment::Sheltered) || Is(Impaler, EMoment::AtTheDevice) || Is(Impaler, EMoment::Ground) || Is(Fortress, EMoment::Ground)
			|| Is(Ballista, EMoment::Ground) || Is(Charge, EMoment::Hit) || Is(Impaler, EMoment::Pinned) || Is(Ballista, EMoment::Pinned)
			|| Is(Thrust, EMoment::Way) || Is(Thrust, EMoment::Hit);
	}

	TArray<FString> FilesOf(FName SkillRow)
	{
		TArray<ESign> Its;
		for (const FSignRow& Row : Signs)
		{
			if (SkillRow == FName(Row.SkillRow))
			{
				Its.AddUnique(Row.Sign);
			}
		}
		TArray<FString> Files = FCataclysmWarSigns::FilesOf(Its);
		if (SkillRow == FName(Phalanx))
		{
			Files.Append({ShieldFoot, ShieldPlanks, ShieldProp, ShieldCloth, EdgeCloth});
		}
		if (SkillRow == FName(Impaler))
		{
			Files.Append({StakeKinds[0], StakeKinds[1], StakeKinds[2], CollarKinds[0], CollarKinds[1], Earth});
		}
		if (SkillRow == FName(Ballista))
		{
			Files.Add(PaleBolt);
		}
		if (SkillRow == FName(Fortress))
		{
			// A MACHINE OF IT THAT IS DRAGGED tears the furrow of the Cavalry Charge, which its player may not have.
			Files.Append(ACataclysmGroundLook::FilesOf(FName(Charge)));
		}
		return Files;
	}

	/** Where a machine is seen to stand. */
	FVector FootOf(const AActor& Machine)
	{
		const UCataclysmMinionBodyComponent* const Shown = UCataclysmMinionBodyComponent::Of(&Machine);
		return Shown && Shown->GetStand() ? Shown->GetStand()->GetComponentLocation()
										  : Machine.GetActorLocation() - FVector(0.0, 0.0, Machine.GetSimpleCollisionHalfHeight());
	}

	/**
	 * The machine or the trap that stands right under this point, which is the one that has just broken the floor there (`UCataclysmMinionBodyComponent::BreakTheFloor`).
	 * OF SEVERAL ON ONE SPOT THE NEWEST: it is the one that has just come, and with the first that was found the newer one's broken floor hung on the older
	 * and closed with it.
	 */
	const ACataclysmMinion* StandsUnder(const UWorld* World, const FVector& Point)
	{
		constexpr double SamePlaceCm = 5.0;
		const ACataclysmMinion* Newest = nullptr;
		for (TActorIterator<ACataclysmMinion> It(World); It; ++It)
		{
			if (UCataclysmMinionBodyComponent::Of(*It) && FVector::Dist2D(FootOf(**It), Point) < SamePlaceCm
				&& (!Newest || It->GetGameTimeSinceCreation() < Newest->GetGameTimeSinceCreation()))
			{
				Newest = *It;
			}
		}
		return Newest;
	}

	/** The floor under a point, or the point itself where there is none, as in a test's empty world. */
	FVector OnTheFloor(const UWorld* World, FVector Point)
	{
		float FloorZ = 0.0f;
		if (CataclysmEffectPlacement::FloorSurfaceUnder(World, Point, FloorZ))
		{
			Point.Z = FloorZ;
		}
		return Point;
	}

	void Play(const AActor& User, FName SkillRow, EMoment Moment, FName DamageType, const FCataclysmVisualPlace& Place)
	{
		AActor& By = const_cast<AActor&>(User);
		const UWorld* const World = User.GetWorld();
		if (Moment == EMoment::Ground && (SkillRow == FName(Impaler) || SkillRow == FName(Fortress) || SkillRow == FName(Ballista)))
		{
			// THE FLOOR STAYS BROKEN UNTIL WHAT CAME UP THROUGH IT GOES: the slabs round a machine "stay slanted until the machine goes" (the project
			// owner, 2026-12-30), and the earth round the Impaler's plate stays as long as the plate waits.
			const ACataclysmMinion* const Came = StandsUnder(World, Place.At);
			const FVector Floor = Came ? FootOf(*Came) : OnTheFloor(World, Place.At);
			const float Faces = static_cast<float>((Place.Toward - Place.At).Rotation().Yaw);
			ACataclysmSpearPiece* const Holds = Came ? ACataclysmSpearPiece::Show(*Came, SkillRow, EPiece::BrokenFloor) : nullptr;
			if (Holds)
			{
				Holds->KeepOpen(ACataclysmGroundLook::Open(By, SkillRow, Floor, Place.RadiusCm, DamageType, Faces));
			}
			else
			{
				ACataclysmGroundLook::OpenForAWhile(By, SkillRow, Floor, Place.RadiusCm, DamageType, FCataclysmWarSpearLooks::CrackStaysSeconds, Faces);
			}
			const UCataclysmMinionBodyComponent* const ItsBody = Came ? UCataclysmMinionBodyComponent::Of(Came) : nullptr;
			if (SkillRow == FName(Fortress) && !(ItsBody && ItsBody->ArrivesByADrag()))
			{
				// A CRACK RUNS TO IT FROM THE BUTT OF THE SPEAR, which came down before its user's feet. FIVE OF THEM, each to one machine, are a star and
				// no ring. It ends where the machine's own slabs begin. NONE TO A MACHINE THAT A ROPE HAS DRAGGED THERE: no spear came down for it.
				const FVector Feet = OnTheFloor(World, User.GetActorLocation());
				const FVector Butt = Feet + User.GetActorForwardVector().GetSafeNormal2D() * ButtComesDownCm;
				const FVector Way = (Floor - Butt) * FVector(1.0, 1.0, 0.0);
				const double LongCm = Way.Size() - 0.5 * Place.RadiusCm;
				if (LongCm > FCataclysmWarSpearLooks::CrackHalfWidthCm)
				{
					FCataclysmTornLine How;
					How.SlabTimes = 0.6f;
					ACataclysmGroundLook::OpenALine(By, SkillRow, Butt, Butt + Way.GetSafeNormal() * LongCm, FCataclysmWarSpearLooks::CrackHalfWidthCm, DamageType,
													FCataclysmWarSpearLooks::CrackStaysSeconds, How);
				}
			}
			if (SkillRow != FName(Impaler))
			{
				// AND WHAT A MACHINE BREAKS LOOSE AS IT COMES UP flies to one side of it, the way its slabs are turned.
				const FCataclysmThrownFrom Loose{Floor, FRotator(0.0f, Faces, 0.0f).Vector(), StonesOfAMachine, 0.0f};
				ACataclysmGroundLook::ThrowAFew(By, SkillRow, MakeArrayView(&Loose, 1), StonesFromCm, StonesToCm, StonesLieSeconds, DamageType);
			}
		}
		else if (SkillRow == FName(Impaler) && Moment == EMoment::AtTheDevice)
		{
			// THE EARTH BREAKS ROUND WHOEVER STEPPED ON IT, where the stakes come up, and lies broken for as long as that one is pinned.
			ACataclysmGroundLook::OpenForAWhile(By, SkillRow, Place.At, FCataclysmWarSpearLooks::StakesBreakRadiusCm, DamageType,
												FCataclysmWarSpearLooks::StakesBreakSeconds);
			// EACH OF THE FIVE THROWS A FEW STONES OUTWARD, the way it slants. Turned as the effect that draws a puff at each is.
			const FRotator Turned = FCataclysmSkillVisuals::FacingFor(Place, static_cast<float>(User.GetActorRotation().Yaw));
			TArray<FCataclysmThrownFrom, TInlineAllocator<5>> Five;
			for (const float Degrees : FiveStandAtDegrees)
			{
				const FVector Out = FRotator(0.0f, Turned.Yaw + Degrees, 0.0f).Vector();
				Five.Add({Place.At + Out * FiveStandOutCm, Out, StonesOfOneOfFive, 0.0f});
			}
			ACataclysmGroundLook::ThrowAFew(By, SkillRow, Five, StonesFromCm, StonesToCm, StonesLieSeconds, DamageType);
		}
		else if (SkillRow == FName(Thrust) && Moment == EMoment::Hit && Place.Body && World)
		{
			// THE STREAK OF STEEL ENDS AT THE BODY IT STRUCK, and what leaves it leaves on its far side: away from whoever thrust. ON FLESH DARK BLOOD;
			// on heavy armor the spark that the skill's row draws there, and no blood (the coordinating session, 2026-12-30).
			for (auto It = ThrustLandedAt.CreateIterator(); It; ++It)
			{
				if (!It.Key().IsValid())
				{
					It.RemoveCurrent();
				}
			}
			ThrustLandedAt.Add(&User, World->GetTimeSeconds());
			if (!UCataclysmEnemyStrength::IsHeavilyArmoured(Place.Body))
			{
				FCataclysmVisualPlace Into = Place;
				const FVector Past = (Place.At - User.GetActorLocation()).GetSafeNormal2D();
				Into.Toward = Place.At + (Past.IsNearlyZero() ? User.GetActorForwardVector() : Past) * 100.0;
				FCataclysmSkillVisuals::Play(&User, SkillRow, EMoment::IntoFlesh, DamageType, Into);
			}
		}
		else if (SkillRow == FName(Thrust) && Moment == EMoment::Way && World)
		{
			// THE JET OF DUST FROM THE POINT ONLY WHEN NOBODY WAS STRUCK: played along the whole reach it lay behind the back of an enemy that stood
			// nearer. The blows of a use are drawn after its way, in the same frame, so it is asked a frame later whether one landed.
			FCataclysmVisualPlace Along = Place;
			Along.Body = nullptr;
			World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(
				&By, [Thruster = TWeakObjectPtr<const AActor>(&User), SkillRow, DamageType, Along, Asked = World->GetTimeSeconds()]()
				{
					const double* const Landed = ThrustLandedAt.Find(Thruster);
					if (Thruster.IsValid() && (!Landed || *Landed < Asked))
					{
						FCataclysmSkillVisuals::Play(Thruster.Get(), SkillRow, EMoment::StruckNobody, DamageType, Along);
					}
				}));
		}
		else if (SkillRow == FName(Charge) && Moment == EMoment::Hit && Place.Body)
		{
			// SLAMMED DOWN ON ITS BACK: "the stone under it breaks (2 m)".
			ACataclysmGroundLook::OpenForAWhile(By, SkillRow, Place.Body->GetActorLocation(), FCataclysmWarSpearLooks::SlammedRadiusCm, DamageType,
												FCataclysmWarSpearLooks::SlammedStaysSeconds);
		}
	}

	AActor* Begin(const AActor& User, FName SkillRow, EMoment Moment, FName, const FCataclysmVisualPlace& Place, USceneComponent* On)
	{
		AActor* const Body = On ? On->GetOwner() : nullptr;
		if (!Body)
		{
			return nullptr;
		}
		if (SkillRow == FName(Phalanx) && Moment == EMoment::Sheltered)
		{
			return ACataclysmSpearPiece::Show(*Body, SkillRow, EPiece::Shields);
		}
		if (Moment == EMoment::Pinned && (SkillRow == FName(Impaler) || SkillRow == FName(Ballista)))
		{
			ACataclysmSpearPiece* const Nail = ACataclysmSpearPiece::Show(*Body, SkillRow, EPiece::ThroughTheFoot);
			if (Nail)
			{
				// A STAKE CAME FROM BELOW; a bolt from where its machine stands.
				Nail->NailTheFoot(SkillRow == FName(Ballista) ? (Place.Toward - Place.At).GetSafeNormal2D() : FVector::ZeroVector);
			}
			return Nail;
		}
		TArray<ACataclysmModelLook*> Shown;
		for (const FSignRow& Row : Signs)
		{
			if (Row.Moment != Moment || SkillRow != FName(Row.SkillRow))
			{
				continue;
			}
			FCataclysmWarSignAsk Ask;
			Ask.Sign = Row.Sign;
			Ask.Steps = 2;
			if (!Place.Toward.Equals(Place.At))
			{
				Ask.From = Body->GetActorLocation() + (Place.Toward - Place.At).GetSafeNormal() * 300.0;
			}
			if (FCataclysmWarWorn::Follows(Ask.Sign))
			{
				// ITS STATE KEEPS IT AND ENDS IT.
				FCataclysmWarWorn::PutOn(*Body, Ask, Place.LaidSeconds);
				continue;
			}
			Shown.Append(FCataclysmWarSigns::Show(User, *Body, Ask));
		}
		const bool bOnTheSpear = SkillRow == FName(Phalanx) && !Place.bFromADevice && !Place.bFromACopy;
		if (Shown.IsEmpty() && !bOnTheSpear)
		{
			return nullptr;
		}
		ACataclysmSpearPiece* Piece = bOnTheSpear ? ACataclysmSpearPiece::Show(*Body, SkillRow, EPiece::ClothOnTheSpear) : nullptr;
		Piece = Piece ? Piece : ACataclysmSpearPiece::Show(*Body, SkillRow, EPiece::Holds);
		if (Piece)
		{
			Piece->Keep(Shown);
		}
		return Piece;
	}

	bool End(AActor& Shown)
	{
		ACataclysmSpearPiece* const Piece = Cast<ACataclysmSpearPiece>(&Shown);
		if (Piece)
		{
			Piece->Close();
		}
		return Piece != nullptr;
	}

	/** Differs for each number and is the same every time. */
	float Lot(int32 Of, float Salt)
	{
		return static_cast<float>(FMath::Frac(FMath::Abs(FMath::Sin((Of + 1) * 12.9898 + Salt) * 437.585)));
	}
}

const FCataclysmOtherLook& FCataclysmWarSpearLooks::Look()
{
	using namespace CataclysmWarSpearLooksFile;
	static constexpr FCataclysmOtherLook Its{&Has, &FilesOf, &Play, &Begin, &End, nullptr};
	return Its;
}

void FCataclysmWarSpearLooks::TrapIsArmed(const ACataclysmMinion& Trap)
{
	using namespace CataclysmWarSpearLooksFile;
	FCataclysmWeaponSkill Skill;
	if (!Trap.IsSkillTrap() || Trap.IsWorn() || !Trap.SkillTrapsSkill(Skill) || Skill.RowName != FName(Impaler)
		|| ACataclysmMinion::TrapBlastGrowsCmPerSecondFor(Trap.Summoner.Get(), Skill.Tags) <= 0.0f)
	{
		return;
	}
	for (TActorIterator<ACataclysmSpearPiece> It(Trap.GetWorld()); It; ++It)
	{
		if (It->Does() == EPiece::Tips && It->WhatItIsOn() == &Trap && !It->IsClosing())
		{
			return;
		}
	}
	ACataclysmSpearPiece::Show(Trap, Skill.RowName, EPiece::Tips);
}

void FCataclysmWarSpearLooks::TrapGoesOff(const ACataclysmMinion& Trap, float LaterSeconds)
{
	using namespace CataclysmWarSpearLooksFile;
	for (TActorIterator<ACataclysmSpearPiece> It(Trap.GetWorld()); It; ++It)
	{
		if (It->Does() == EPiece::Tips && It->WhatItIsOn() == &Trap)
		{
			It->GoOff(LaterSeconds);
		}
	}
}

void FCataclysmWarSpearLooks::IsDragged(AActor& User, FName SkillRow, const FVector& From, const FVector& To, float AfterSeconds, float ForSeconds)
{
	const double LongCm = FVector::Dist2D(From, To);
	if (LongCm < 2.0 * FurrowHalfWidthCm || ForSeconds <= 0.0f || !ACataclysmGroundLook::RowFor(SkillRow))
	{
		return;
	}
	FCataclysmTornLine How;
	// ONE PICTURE OF BOTH HEELS' WAYS (`tools/war_ground_pictures.py`, "furrows"): two gouges that run apart and together again, pale scratched stone at
	// their edges, crumbs along one side. NO SLABS: two lines of the trench with chips beside them were "black barbed wire" from the game's camera.
	How.SlabTimes = 0.0f;
	How.LateSeconds = AfterSeconds;
	How.RunsCmASecond = static_cast<float>(LongCm) / ForSeconds;
	ACataclysmGroundLook::OpenALine(User, SkillRow, From, To, FurrowHalfWidthCm, FName(TEXT("War")), AfterSeconds + ForSeconds + FurrowsStaySeconds, How);
}

void FCataclysmWarSpearLooks::IsHauled(const ACataclysmMinion& Machine, FName SkillRow, const FVector& From, const FVector& To, float TautSeconds,
									   float SlidesSeconds)
{
	using namespace CataclysmWarSpearLooksFile;
	// ONE ROPE TO EACH MACHINE: when the key is pressed again within a drag, the rope that is there pulls on.
	ACataclysmSpearPiece* Rope = nullptr;
	for (TActorIterator<ACataclysmSpearPiece> It(Machine.GetWorld()); It && !Rope; ++It)
	{
		Rope = It->Doing == ACataclysmSpearPiece::EDoes::Rope && It->On.Get() == &Machine && !It->bCloses ? *It : nullptr;
	}
	if (!Rope)
	{
		Rope = ACataclysmSpearPiece::Show(Machine, SkillRow, ACataclysmSpearPiece::EDoes::Rope);
	}
	if (Rope)
	{
		Rope->HaulsForSeconds = Rope->Since + TautSeconds + SlidesSeconds;
		Rope->PlaceTheRope();
	}
	AActor* const Puller = Machine.Summoner;
	if (!Puller || SlidesSeconds <= 0.0f)
	{
		return;
	}
	// ITS FEET TEAR A FURROW no faster than it slides, as a body's heels do that hangs on the spear, and dust rises behind it.
	IsDragged(*Puller, FName(Charge), From, To, TautSeconds, SlidesSeconds);
	FCataclysmVisualPlace Way;
	Way.At = From;
	Way.Toward = To;
	Way.Seconds = TautSeconds + SlidesSeconds;
	Way.bFromADevice = true;
	FCataclysmSkillVisuals::Play(Puller, SkillRow, EMoment::MachineDragged, FName(TEXT("War")), Way);
}

// ==========================================================================

ACataclysmSpearPiece::ACataclysmSpearPiece()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Anchor")));
}

UStaticMeshComponent* ACataclysmSpearPiece::Add(const TCHAR* Model, USceneComponent* To)
{
	UStaticMeshComponent* const Made = NewObject<UStaticMeshComponent>(this);
	Made->SetupAttachment(To ? To : GetRootComponent());
	Made->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Made->SetGenerateOverlapEvents(false);
	Made->SetCanEverAffectNavigation(false);
	Made->SetStaticMesh(FCataclysmReadyAssets::Get<UStaticMesh>(Model));
	Made->RegisterComponent();
	Models.Add(Made);
	return Made;
}

ACataclysmSpearPiece* ACataclysmSpearPiece::Show(const AActor& On, FName SkillRow, EDoes What)
{
	using namespace CataclysmWarSpearLooksFile;
	UWorld* const World = On.GetWorld();
	const ACharacter* const Bearer = What == EDoes::ClothOnTheSpear ? Cast<ACharacter>(&On) : nullptr;
	const UStaticMeshComponent* const Spear = Bearer ? FCataclysmSkillBodies::WeaponInTheHand(*Bearer, SkillRow) : nullptr;
	if (!World || (What == EDoes::ClothOnTheSpear && !Spear))
	{
		return nullptr;
	}
	FActorSpawnParameters Asked;
	Asked.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Asked.ObjectFlags |= RF_Transient;
	ACataclysmSpearPiece* const Made = World->SpawnActor<ACataclysmSpearPiece>(StaticClass(), FootOf(On), FRotator::ZeroRotator, Asked);
	if (!Made)
	{
		return nullptr;
	}
	Made->On = &On;
	Made->SkillRow = SkillRow;
	Made->Doing = What;
	switch (What)
	{
	case EDoes::Holds:
		Made->SetActorTickEnabled(false);
		break;
	case EDoes::ClothOnTheSpear:
		Made->TiedTo = Spear->GetStaticMesh();
		Made->Add(ShieldCloth);
		Made->Add(ShieldCloth);
		Made->PlaceTheCloth();
		break;
	case EDoes::Shields:
		Made->MakeShields();
		break;
	case EDoes::Tips:
		Made->MakeTips();
		break;
	case EDoes::Rope:
		break;
	case EDoes::BrokenFloor:
		Made->BrokeAt = Made->GetActorLocation();
		break;
	case EDoes::ThroughTheFoot:
		// IT IS IN THE FLOOR and does not follow the leg: placed once (`NailTheFoot`), and gone when what pinned its enemy ends, or when that enemy is
		// moved off it (`StaysInTheFoot`).
		break;
	}
	return Made;
}

void ACataclysmSpearPiece::NailTheFoot(const FVector& CameFrom)
{
	using namespace CataclysmWarSpearLooksFile;
	const AActor* const Enemy = On.Get();
	if (!Enemy)
	{
		return;
	}
	NailedWhileItStoodAt = Enemy->GetActorLocation();
	const bool bBolt = !CameFrom.IsNearlyZero();
	// THE FOOT THAT IS NEARER to where it came from; for a stake from below, the one that stepped ahead.
	const FVector Ahead = Enemy->GetActorForwardVector().GetSafeNormal2D();
	const FVector Beside(-Ahead.Y, Ahead.X, 0.0);
	const double Side = bBolt ? ((CameFrom | Beside) < 0.0 ? -1.0 : 1.0) : (Lot(static_cast<int32>(Enemy->GetUniqueID() % 97), 4.3f) < 0.5f ? -1.0 : 1.0);
	FVector Foot = Enemy->GetActorLocation() - FVector(0.0, 0.0, Enemy->GetSimpleCollisionHalfHeight()) + Ahead * FootAheadCm + Beside * (Side * FootBesideCm);
	Foot = OnTheFloor(GetWorld(), Foot + FVector(0.0, 0.0, 40.0));
	if (bBolt)
	{
		// AS IT FLEW: its point in the stone, its feathers up and back toward the machine that shot it.
		const FRotator Stands(-BoltStandsDegrees, static_cast<float>((-CameFrom).Rotation().Yaw), 0.0f);
		UStaticMeshComponent* const Bolt = Add(PaleBolt);
		Bolt->SetWorldTransform(FTransform(Stands, Foot - Stands.Vector() * (BoltLongCm - BoltInTheStoneCm)));
		return;
	}
	// ONE OF THE FIVE, THE SHORT ONE, half as large: it came up through the foot and slants out past the shin.
	UStaticMeshComponent* const Stake = Add(StakeKinds[1]);
	Stake->SetWorldTransform(FTransform(FRotator(-StakeInAFootSlantsDegrees, static_cast<float>((Beside * Side).Rotation().Yaw), 0.0f), Foot, FVector(StakeInAFootTimes)));
}

bool ACataclysmSpearPiece::StaysInTheFoot(float DeltaSeconds)
{
	const AActor* const Enemy = On.Get();
	if (ComesOutSince < 0.0f)
	{
		// THE RULES MAY MOVE A PINNED ENEMY (a push, a pull), and the nail is in the floor: without this it stood alone where the foot had been, for as
		// long as the pin lasted. WHERE THE RULES HAVE THE ENEMY, which is where its body is seen to slide to.
		if (!Enemy || FVector::DistSquared2D(Enemy->GetActorLocation(), NailedWhileItStoodAt) <= FMath::Square(ComesOutWhenTheFootIsCm))
		{
			return true;
		}
		ComesOutSince = 0.0f;
		ComesOutFrom = GetActorLocation();
		ComesOutByCm = FMath::Max(static_cast<float>(GetComponentsBoundingBox(/*bNonColliding=*/true).GetSize().Z), 30.0f);
	}
	// BACK INTO THE FLOOR it stands in, and gone.
	ComesOutSince += DeltaSeconds;
	const float Gone = FMath::Clamp(ComesOutSince / ComesOutSeconds, 0.0f, 1.0f);
	SetActorLocation(ComesOutFrom - FVector(0.0, 0.0, Gone * ComesOutByCm));
	return Gone < 1.0f;
}

int32 ACataclysmSpearPiece::EndWithTheFloor(UWorld& World)
{
	TArray<ACataclysmSpearPiece*> Left;
	for (TActorIterator<ACataclysmSpearPiece> It(&World); It; ++It)
	{
		if (IsValid(*It) && !It->On.IsValid())
		{
			Left.Add(*It);
		}
	}
	for (ACataclysmSpearPiece* const One : Left)
	{
		One->Destroy();
	}
	return Left.Num();
}

void ACataclysmSpearPiece::Keep(TConstArrayView<ACataclysmModelLook*> Signs)
{
	for (ACataclysmModelLook* const One : Signs)
	{
		Its.Add(One);
	}
}

void ACataclysmSpearPiece::Close()
{
	if (bCloses)
	{
		return;
	}
	bCloses = true;
	for (const TWeakObjectPtr<ACataclysmModelLook>& One : Its)
	{
		if (One.IsValid() && !One->IsEnding())
		{
			One->Close();
		}
	}
	if (Doing == EDoes::Holds || Doing == EDoes::ThroughTheFoot)
	{
		Destroy();
	}
}

void ACataclysmSpearPiece::PlaceTheCloth()
{
	const ACharacter* const Bearer = Cast<ACharacter>(On.Get());
	const UStaticMeshComponent* const Spear = Bearer ? FCataclysmSkillBodies::WeaponInTheHand(*Bearer, SkillRow) : nullptr;
	const bool bSeen = Spear && Spear->IsVisible() && Spear->GetStaticMesh() == TiedTo.Get() && !Bearer->IsHidden();
	for (UStaticMeshComponent* const Strip : Models)
	{
		Strip->SetVisibility(bSeen);
	}
	if (!bSeen)
	{
		return;
	}
	const double Grip = Spear->GetRelativeTransform().InverseTransformPosition(FVector::ZeroVector).Z;
	const double End = FCataclysmSkillBodies::StrikingEndCm(*Spear), Way = End < 0.0 ? -1.0 : 1.0;
	// WITH THEIR BROAD SIDE TO WHOEVER LOOKS, as wind turns a cloth round its pole.
	const UCameraComponent* const Eye = Bearer->FindComponentByClass<UCameraComponent>();
	const float Looks = static_cast<float>(Eye ? Eye->GetComponentRotation().Yaw : Bearer->GetActorRotation().Yaw) + 180.0f;
	// THEY DROP OPEN, and are drawn up as they go.
	const float Long = FMath::Clamp(Since / 0.15f, 0.04f, 1.0f) * (bCloses ? FMath::Clamp(1.0f - ClosesSince / 0.2f, 0.04f, 1.0f) : 1.0f);
	constexpr double UnderThePointCm[] = {38.0, 52.0};
	// THE SHIELD'S CLOTH, an arm long, a little smaller: two strips of 54 and 42 cm.
	constexpr double Large[] = {0.96, 0.75};
	for (int32 Index = 0; Index < Models.Num(); ++Index)
	{
		const FVector Top = Spear->GetComponentTransform().TransformPosition(FVector(0.0, 0.0, Grip + End - Way * UnderThePointCm[Index]));
		const float Sways = 7.0f * FMath::Sin(Since * (5.3f + 1.7f * Index) + Index);
		Models[Index]->SetWorldTransform(FTransform(FRotator(Sways, Looks + 18.0f * Index - 9.0f, 0.6f * Sways), Top, FVector(Large[Index], Large[Index], Large[Index] * Long)));
	}
}

bool ACataclysmSpearPiece::PlaceTheRope()
{
	using namespace CataclysmWarSpearLooksFile;
	const ACataclysmMinion* const Machine = Cast<ACataclysmMinion>(On.Get());
	const ACharacter* const Puller = Machine ? Cast<ACharacter>(Machine->Summoner) : nullptr;
	if (!Puller || Since >= HaulsForSeconds)
	{
		Line.End();
		return false;
	}
	constexpr double TiedAtCm = 45.0;
	const FVector Tied = FootOf(*Machine) + FVector(0.0, 0.0, TiedAtCm);
	const UStaticMeshComponent* const Spear = FCataclysmSkillBodies::WeaponInTheHand(*Puller, SkillRow);
	const FVector Hands = Spear && Spear->GetAttachParent() ? Spear->GetAttachParent()->GetSocketLocation(Spear->GetAttachSocketName()) : Puller->GetActorLocation();
	if (!Line.HasBegun())
	{
		Line.Begin(*Puller, SkillRow, FName(TEXT("War")), Tied, Hands, 1.0f);
	}
	Line.Follow(Tied, Hands, 1.0f);
	return true;
}

void ACataclysmSpearPiece::MakeShields()
{
	using namespace CataclysmWarSpearLooksFile;
	const ACataclysmMinion* const Machine = Cast<ACataclysmMinion>(On.Get());
	const UCataclysmMinionBodyComponent* const Shown = UCataclysmMinionBodyComponent::Of(On.Get());
	Yaw = Shown ? Shown->GetPose().StandYaw : static_cast<float>(On->GetActorRotation().Yaw);
	OutCm = Machine && Machine->TypeName == TEXT("Ballista") ? RoundABallistaCm : RoundATurretCm;
	for (int32 Index = 0; Index < ShieldsEach; ++Index)
	{
		// FOUR MODELS EACH, in this order: foot, planks, prop, and cloth over the upper edge of the middle one alone. The last two hang on the planks,
		// and the cloth was made where it lies on them.
		Add(ShieldFoot);
		UStaticMeshComponent* const Planks = Add(ShieldPlanks);
		Add(ShieldProp, Planks);
		Add(EdgeCloth, Planks)->SetVisibility(Index == 1);
	}
	// SAID IN THE LOG, because in the first films of 2026-12-30 "no shield ever appears" and nothing told whether none was made or none was seen.
	const int32 Drawn = static_cast<int32>(Algo::CountIf(Models, [](const UStaticMeshComponent* One) { return One->GetStaticMesh() != nullptr; }));
	UE_LOG(LogCataclysm, Log, TEXT("LOOKS: %d plank shields round %s at %s, %d of their %d models are here"), ShieldsEach, *GetNameSafe(On.Get()),
		   *GetActorLocation().ToCompactString(), Drawn, Models.Num());
	PlaceTheShields(0.0f);
}

bool ACataclysmSpearPiece::PlaceTheShields(float DeltaSeconds)
{
	using namespace CataclysmWarSpearLooksFile;
	const AActor* const Machine = On.Get();
	const UCataclysmMinionBodyComponent* const Shown = UCataclysmMinionBodyComponent::Of(Machine);
	if (Machine)
	{
		SetActorLocation(FootOf(*Machine));
	}
	if (Shown && Since <= ComesWithAShotWithinSeconds && Shown->Now() - Shown->GetPose().StruckAt <= Since + UE_KINDA_SMALL_NUMBER)
	{
		FlatUntil = Since - static_cast<float>(Shown->Now() - Shown->GetPose().StruckAt) + LiesFlatForAShotSeconds;
	}
	// A MACHINE THAT IS NOT THERE YET has no shields either.
	const bool bIsThere = !Shown || Shown->Now() >= Shown->GetPose().PlacedAt;
	bool bAnyUp = false;
	for (int32 Index = 0; Index < ShieldsEach; ++Index)
	{
		const bool bStands = !bCloses && bIsThere && Since >= FlatUntil + OneAfterAnotherSeconds * Index;
		const float Was = Up[Index];
		Up[Index] = FMath::Clamp(Was + DeltaSeconds * (bStands ? 1.0f / ClapsUpSeconds : -1.0f / FoldsDownSeconds), 0.0f, 1.0f);
		Stood[Index] = Up[Index] < 1.0f ? -1.0f : FMath::Max(Stood[Index], 0.0f) + DeltaSeconds;
		bAnyUp |= Up[Index] > 0.0f;
		const FRotator Faces(0.0f, Yaw + ShieldAt[Index], 0.0f);
		const FVector Foot = GetActorLocation() + Faces.Vector() * OutCm;
		const float Size = ShieldSize[Index];
		// SLOWLY OFF THE FLOOR AND HARD AGAINST ITS STOP, where it shakes; and so it falls too.
		const float Rocks = Stood[Index] >= 0.0f ? 6.0f * FMath::Exp(-13.0f * Stood[Index]) * FMath::Abs(FMath::Sin(34.0f * Stood[Index])) : 0.0f;
		const float Turned = FMath::Lerp(LiesAtDegrees, -LeansBackDegrees, Up[Index] * Up[Index]) + Rocks;
		// IT COMES OUT FROM UNDER THE DUST and goes back there: one that lies is just under the floor.
		const double Under = -8.0 * (1.0 - FMath::Clamp(Up[Index] * 6.0f, 0.0f, 1.0f));
		UStaticMeshComponent* const Iron = Models[Index * 4];
		UStaticMeshComponent* const Planks = Models[Index * 4 + 1];
		Iron->SetWorldTransform(FTransform(Faces, Foot + FVector(0.0, 0.0, Under), FVector(Size)));
		Planks->SetWorldTransform(FTransform((FRotationMatrix(Faces).ToQuat() * FRotator(-Turned, 0.0f, 0.0f).Quaternion()).Rotator(),
											 Foot + ShieldTurnsAt * Size + FVector(0.0, 0.0, Under), FVector(Size)));
		// THE PROP DROPS LAST.
		const float Folded = 1.0f - FMath::Clamp((Up[Index] - 0.6f) / 0.4f, 0.0f, 1.0f);
		Models[Index * 4 + 2]->SetRelativeLocationAndRotation(PropOnTheShield, FRotator(FMath::Lerp(-PropSwingsOutDegrees, PropFoldsDegrees, Folded), 0.0f, 0.0f));
		const bool bSeen = Up[Index] > 0.0f && (!Machine || !Machine->IsHidden());
		Iron->SetVisibility(bSeen);
		Planks->SetVisibility(bSeen);
		Models[Index * 4 + 2]->SetVisibility(bSeen);
		Models[Index * 4 + 3]->SetVisibility(bSeen && Index == 1);
		if (Was < 1.0f && Up[Index] >= 1.0f && Machine)
		{
			// DUST UNDER THE ONE THAT CLAPS, and none of a second machine's in its place.
			FCataclysmVisualPlace Place;
			Place.At = Foot + FVector(0.0, 0.0, 60.0);
			Place.Toward = Place.At + Faces.Vector() * 100.0;
			Place.RadiusCm = 40.0f;
			Place.bFromADevice = true;
			FCataclysmSkillVisuals::Play(Machine, SkillRow, ECataclysmVisualMoment::Rises, FName(TEXT("War")), Place);
		}
	}
	return bAnyUp || !bCloses;
}

void ACataclysmSpearPiece::MakeTips()
{
	using namespace CataclysmWarSpearLooksFile;
	UMaterialInterface* const BrokenEarth = FCataclysmReadyAssets::Get<UMaterialInterface>(Earth);
	double CollarIsCm[UE_ARRAY_COUNT(CollarKinds)] = {};
	for (int32 Kind = 0; Kind < UE_ARRAY_COUNT(CollarKinds); ++Kind)
	{
		// ONE MODEL DRAWN MANY TIMES, and no floor of its own: the floor's own stone, lifted.
		UInstancedStaticMeshComponent* const Drawn = NewObject<UInstancedStaticMeshComponent>(this);
		Drawn->SetupAttachment(GetRootComponent());
		Drawn->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Drawn->SetGenerateOverlapEvents(false);
		Drawn->SetCanEverAffectNavigation(false);
		Drawn->SetReceivesDecals(false);
		UStaticMesh* const Slab = FCataclysmReadyAssets::Get<UStaticMesh>(CollarKinds[Kind]);
		Drawn->SetStaticMesh(Slab);
		Drawn->SetMaterial(0, BrokenEarth);
		Drawn->RegisterComponent();
		Collars.Add(Drawn);
		CollarIsCm[Kind] = Slab ? FMath::Max(1.0, Slab->GetBounds().BoxExtent.X * 2.0) : 1.0;
	}
	TipsTurned = 360.0f * FMath::Frac(On->GetUniqueID() * 0.618034f);
	const float Turned = TipsTurned;
	for (int32 Index = 0; Index < MostTips; ++Index)
	{
		FTip& Tip = Tips.AddDefaulted_GetRef();
		// AS MANY ON EACH SQUARE METRE NEAR AS FAR, none in a circle with others.
		const float Share = (Index + 0.15f + 0.7f * Lot(Index, 3.1f)) / MostTips;
		Tip.OutCm = FMath::Sqrt(FMath::Lerp(FMath::Square(TipsFromCm), FMath::Square(TipsToCm), Share));
		const float Round = Turned + 137.5f * Index + 34.0f * (Lot(Index, 7.7f) - 0.5f);
		FVector At = GetActorLocation() + FRotator(0.0f, Round, 0.0f).Vector() * Tip.OutCm;
		float FloorZ = static_cast<float>(At.Z);
		CataclysmEffectPlacement::FloorSurfaceUnder(GetWorld(), At + FVector(0.0, 0.0, 60.0), FloorZ);
		At.Z = FloorZ;
		// EACH SLANTS AWAY FROM THE PLATE, more or less, as the five round the enemy slant away from it.
		Tip.Stands = FTransform(FRotator(-16.0f - 14.0f * Lot(Index, 6.7f), Round + 70.0f * (Lot(Index, 1.9f) - 0.5f), 0.0f), At, FVector(0.82 + 0.26 * Lot(Index, 5.3f)));
		Add(StakeKinds[Index % 3])->SetVisibility(false);
		// A LOW COLLAR OF BROKEN FLOOR AT ITS FOOT, which is what shows that it breaks through: three to five pieces that lean away from it, lifted where
		// they touch it, 35 to 45 cm across together and 8 to 12 cm high. Under the floor so far.
		Tip.FirstPiece = Pieces.Num();
		const int32 Many = 3 + Index % 3;
		const float Begins = 360.0f * Lot(Index, 8.9f);
		for (int32 Piece = 0; Piece < Many; ++Piece)
		{
			const int32 Number = Index * 5 + Piece, Kind = Number % UE_ARRAY_COUNT(CollarKinds);
			const FVector Out = FRotator(0.0f, Begins + (Piece + 0.7f * Lot(Number, 2.3f)) * 360.0f / Many, 0.0f).Vector();
			const double LongCm = FMath::Lerp(CollarPieceFromCm, CollarPieceToCm, Lot(Number, 9.1f));
			const float Lift = FMath::DegreesToRadians(34.0f + 16.0f * Lot(Number, 4.7f));
			// AS A SLAB LEANS BESIDE A CRACK (`ACataclysmGroundLook::LeanASlab`): its long side across the way it faces, its far edge in the floor.
			const FQuat Leans = FQuat(FVector::CrossProduct(FVector::UpVector, Out), Lift)
				* FRotator(0.0f, static_cast<float>(Out.Rotation().Yaw) + 90.0f + 50.0f * (Lot(Number, 6.1f) - 0.5f), 0.0f).Quaternion();
			FPiece& Made = Pieces.AddDefaulted_GetRef();
			Made.Kind = Kind;
			// FROM THIS ACTOR, which stays where its trap was laid.
			Made.Stands = FTransform(Leans, At - GetActorLocation() + Out * (CollarOutCm + 0.2 * LongCm) + FVector(0.0, 0.0, 0.32 * LongCm * FMath::Sin(Lift)),
									 FVector(LongCm / CollarIsCm[Kind]));
			FTransform Under = Made.Stands;
			Under.AddToTranslation(FVector(0.0, 0.0, -CollarComesFromBelowCm));
			Made.Instance = Collars[Kind]->AddInstance(Under, /*bWorldSpace=*/false);
		}
		Tip.Pieces = Many;
	}
}

int32 ACataclysmSpearPiece::TipsSeen() const
{
	int32 Seen = 0;
	for (const FTip& Tip : Tips)
	{
		Seen += Tip.Up > 0.0f ? 1 : 0;
	}
	return Seen;
}

void ACataclysmSpearPiece::BreakOut()
{
	using namespace CataclysmWarSpearLooksFile;
	// EVERY STAKE THAT WAITED COMES OUT WHOLE NOW: at the foot of each a puff of dust as high as a knee and a few stones, thrown the way it slants. As
	// large as at any other trap, however far this one has grown, and nothing in the middle: one burst as wide as the whole field threw chips like plates.
	TArray<FCataclysmThrownFrom> Feet;
	float ReachCm = 0.0f;
	for (int32 Index = 0; Index < Tips.Num(); ++Index)
	{
		if (Tips[Index].Up > 0.0f)
		{
			const FVector Slants = FRotator(0.0f, static_cast<float>(Tips[Index].Stands.Rotator().Yaw), 0.0f).Vector();
			Feet.Add({Tips[Index].Stands.GetLocation(), Slants, 4 + Index % 3, 0.0f});
			ReachCm = FMath::Max(ReachCm, Tips[Index].OutCm);
		}
	}
	if (Feet.IsEmpty())
	{
		return;
	}
	ACataclysmGroundLook::ThrowAFew(*this, SkillRow, Feet, StonesFromCm, StonesToCm, StonesLieSeconds, FName(TEXT("War")));
	FCataclysmVisualPlace Round;
	Round.At = GetActorLocation();
	Round.Toward = Round.At + FRotator(0.0f, TipsTurned, 0.0f).Vector() * 100.0;
	Round.RadiusCm = ReachCm;
	Round.bFromADevice = true;
	FCataclysmSkillVisuals::Play(this, SkillRow, ECataclysmVisualMoment::StakesBreakOut, FName(TEXT("War")), Round);
}

void ACataclysmSpearPiece::GoOff(float LaterSeconds)
{
	WentOffAt = WentOffAt < 0.0f ? Since + FMath::Max(LaterSeconds, 0.0f) : WentOffAt;
}

void ACataclysmSpearPiece::KeepOpen(ACataclysmGroundLook* Ground)
{
	if (Ground)
	{
		Broken.Add(Ground);
	}
}

bool ACataclysmSpearPiece::HoldTheFloorOpen()
{
	using namespace CataclysmWarSpearLooksFile;
	const AActor* const Machine = On.Get();
	// ONE THAT IS DRAGGED AWAY breaks the floor anew where it arrives, and leaves this.
	if (!bCloses && Machine && !UCataclysmSkillEffects::IsDead(Machine) && FVector::Dist2D(FootOf(*Machine), BrokeAt) < LeftItsPlaceCm)
	{
		return true;
	}
	for (const TWeakObjectPtr<ACataclysmGroundLook>& One : Broken)
	{
		if (One.IsValid() && !One->IsClosing())
		{
			One->Close();
		}
	}
	return false;
}

bool ACataclysmSpearPiece::PlaceTheTips(float DeltaSeconds)
{
	using namespace CataclysmWarSpearLooksFile;
	const ACataclysmMinion* const Trap = Cast<ACataclysmMinion>(On.Get());
	// BELOW NOUGHT UNTIL IT IS SEEN TO GO OFF, which for one a falling body sets off is as that body lands.
	const float Gone = WentOffAt >= 0.0f ? Since - WentOffAt : -1.0f;
	constexpr float SeenLaterAtMostSeconds = 0.25f;
	TrapGoneSeconds += Trap ? 0.0f : DeltaSeconds;
	if (!Trap && WentOffAt < 0.0f && TrapGoneSeconds > SeenLaterAtMostSeconds)
	{
		// IT IS GONE WITHOUT GOING OFF.
		bCloses = true;
	}
	if (Gone > StakesSinkAfterSeconds + StakesSinkSeconds)
	{
		if (!Trap)
		{
			return false;
		}
		// ONE THAT IS KEPT AND ARMED AGAIN begins anew, and so do its tips.
		WentOffAt = -1.0f;
	}
	float ReachCm = 0.0f;
	if (FCataclysmWeaponSkill Skill; Trap && Trap->SkillTrapsSkill(Skill))
	{
		ReachCm = Trap->GrownBlastRadiusCm(Skill.Params.RadiusCm, Skill.Tags);
	}
	if (Gone < 0.0f)
	{
		bBrokeOut = false;
	}
	else if (!bBrokeOut)
	{
		bBrokeOut = true;
		BreakOut();
	}
	bool bAnyUp = false;
	for (int32 Index = 0; Index < Tips.Num(); ++Index)
	{
		FTip& Tip = Tips[Index];
		// ITS TIP, UP TO ONE; THEN ALL OF IT, UP TO TWO.
		const float Was = Tip.Up;
		if (Gone >= 0.0f)
		{
			if (Tip.Up > 0.0f)
			{
				const float Rises = FMath::Clamp(Gone / StakesRiseSeconds, 0.0f, 1.0f);
				const float Sinks = FMath::Clamp((Gone - StakesSinkAfterSeconds) / StakesSinkSeconds, 0.0f, 1.0f);
				Tip.Up = Sinks < 1.0f ? FMath::Max(0.01f, FMath::Lerp(1.0f + Rises, 0.0f, Sinks * Sinks)) : 0.0f;
			}
		}
		else
		{
			const bool bIsOut = !bCloses && (Trap ? ReachCm >= Tip.OutCm : Tip.Up > 0.0f);
			Tip.Up = FMath::Clamp(FMath::Min(Tip.Up, 1.0f) + DeltaSeconds * (bIsOut ? 1.0f : -1.0f) / TipComesSeconds, 0.0f, 1.0f);
		}
		bAnyUp |= Tip.Up > 0.0f;
		if (Tip.Up == Was)
		{
			continue;
		}
		const bool bSeen = Tip.Up > 0.0f && (!Trap || !Trap->IsHidden());
		Models[Index]->SetVisibility(bSeen);
		const double Large = Tip.Stands.GetScale3D().X, Long = StakeLongCm[Index % 3];
		const double Out = (Tip.Up <= 1.0f ? TipShowsCm * Tip.Up : FMath::Lerp(static_cast<double>(TipShowsCm), Long, Tip.Up - 1.0)) * Large;
		// ALONG ITSELF, as the five do.
		FTransform At = Tip.Stands;
		At.AddToTranslation(Tip.Stands.GetRotation().GetUpVector() * (Out - Long * Large));
		Models[Index]->SetWorldTransform(At);
		// ITS COLLAR IS PUSHED UP AS THE TIP COMES, and goes under again with the stake.
		const double Lifted = bSeen ? FMath::Min(Tip.Up, 1.0f) : 0.0;
		for (int32 Piece = Tip.FirstPiece; Piece < Tip.FirstPiece + Tip.Pieces; ++Piece)
		{
			FTransform Lies = Pieces[Piece].Stands;
			Lies.AddToTranslation(FVector(0.0, 0.0, -CollarComesFromBelowCm * (1.0 - Lifted)));
			Collars[Pieces[Piece].Kind]->UpdateInstanceTransform(Pieces[Piece].Instance, Lies, /*bWorldSpace=*/false, /*bMarkRenderStateDirty=*/true);
		}
	}
	return bAnyUp || !bCloses;
}

void ACataclysmSpearPiece::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Since += DeltaSeconds;
	ClosesSince += bCloses ? DeltaSeconds : 0.0f;
	bool bGoesOn = true;
	switch (Doing)
	{
	case EDoes::ClothOnTheSpear:
		PlaceTheCloth();
		bGoesOn = On.IsValid() && ClosesSince < 0.2f;
		break;
	case EDoes::Shields:
		if (!On.IsValid() || UCataclysmSkillEffects::IsDead(On.Get()))
		{
			// NONE STANDS ROUND A MACHINE THAT IS GONE.
			Close();
		}
		bGoesOn = PlaceTheShields(DeltaSeconds);
		break;
	case EDoes::Rope:
		bGoesOn = PlaceTheRope();
		break;
	case EDoes::Tips:
		bGoesOn = PlaceTheTips(DeltaSeconds);
		break;
	case EDoes::BrokenFloor:
		bGoesOn = HoldTheFloorOpen();
		break;
	case EDoes::ThroughTheFoot:
		bGoesOn = StaysInTheFoot(DeltaSeconds);
		break;
	case EDoes::Holds:
		break;
	}
	if (!bGoesOn)
	{
		Close();
		Destroy();
	}
}

#undef CATACLYSM_WAR
