// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmBodyLayers.h"
#include "AbilitySystem/CataclysmDeathGraves.h"
#include "AbilitySystem/CataclysmDeathSign.h"
#include "AbilitySystem/CataclysmVoidDaggerLook.h"
#include "AbilitySystem/CataclysmVoidForm.h"
#include "AbilitySystem/CataclysmVoidLooks.h"
#include "AbilitySystem/CataclysmWarPaint.h"
#include "AbilitySystem/CataclysmWarSign.h"
#include "AssetRegistry/AssetData.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "Character/CataclysmBodyBones.h"
#include "Character/CataclysmVoidlingCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/ScopeExit.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "StaticMeshResources.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * THE SIGNS OF WAR, DEATH AND THE VOID ON EVERY BODY OF OUR OWN, 2026-12-24. Those bodies name their bones otherwise than the bought ones do, and the hounds
 * and the Sentinel go on four legs: a sign that asks for a man's names hung on the upright shape a creature collides with, in the air beside it.
 * HERE: that each hangs on a bone and lies on the skin or no farther than 20 cm from it. How it looks is judged in pictures.
 */
namespace CataclysmSignsOnOwnBodiesTest
{
	constexpr double MostCm = 20.0;

	/** A kind of body, with the shape its creature collides with and how far back it is set. */
	struct FKind
	{
		const TCHAR* Begins;
		float RadiusCm;
		float HalfHighCm;
		float BackCm;
		/** How large the game draws it. */
		float Times;
		int32 Many;
		bool bLevel;
		bool bInGit;
	};
	constexpr FKind Kinds[] = {{TEXT("SK_Imp_"), 30.0f, 87.95f, 0.0f, 1.0f, 10, false, true},
							   {TEXT("SK_Sentinel"), 70.0f, 98.1f, 40.0f, 1.0f, 1, true, true},
							   {TEXT("SK_Voidling_"), ACataclysmVoidlingCharacter::VoidlingCapsuleRadius, ACataclysmVoidlingCharacter::VoidlingCapsuleHalfHeight, 0.0f,
								ACataclysmVoidlingCharacter::VoidlingMeshScale, 8, false, true},
							   {TEXT("SK_Hound_"), 48.0f, 106.25f, 40.0f, 1.0f, 4, true, false}};

	/** One such creature that stands still, its feet on the world's nought. */
	struct FWearer
	{
		ACharacter* Body = nullptr;
		/** Its skin, in the world. */
		TArray<FVector> Skin;

		double FromTheSkin(const FVector& Place) const
		{
			double Least = UE_BIG_NUMBER;
			for (const FVector& Corner : Skin)
			{
				Least = FMath::Min(Least, FVector::DistSquared(Corner, Place));
			}
			return FMath::Sqrt(Least);
		}
	};

	FWearer Wearing(UWorld& World, USkeletalMesh& Model, const FKind& Kind)
	{
		FWearer Its;
		FActorSpawnParameters Always;
		Always.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Its.Body = World.SpawnActor<ACharacter>(ACharacter::StaticClass(), FVector(0.0, 0.0, Kind.HalfHighCm), FRotator::ZeroRotator, Always);
		if (!Its.Body)
		{
			return Its;
		}
		Its.Body->GetCapsuleComponent()->SetCapsuleSize(Kind.RadiusCm, Kind.HalfHighCm);
		USkeletalMeshComponent& Mesh = *Its.Body->GetMesh();
		Mesh.SetSkeletalMeshAsset(&Model);
		Mesh.SetRelativeLocationAndRotation(FVector(-Kind.BackCm, 0.0, -Kind.HalfHighCm), FRotator(0.0, -90.0, 0.0));
		Mesh.SetRelativeScale3D(FVector(Kind.Times));
		Mesh.RefreshBoneTransforms();
		const FSkeletalMeshRenderData* const Render = Mesh.GetSkeletalMeshRenderData();
		const FSkinWeightVertexBuffer* const Weights = Render && !Render->LODRenderData.IsEmpty() ? Mesh.GetSkinWeightBuffer(0) : nullptr;
		if (Weights)
		{
			TArray<FMatrix44f> Bones;
			TArray<FVector3f> Corners;
			Mesh.CacheRefToLocalMatrices(Bones);
			USkinnedMeshComponent::ComputeSkinnedPositions(&Mesh, Corners, Bones, Render->LODRenderData[0], *Weights);
			Its.Skin.Reserve(Corners.Num());
			for (const FVector3f& Corner : Corners)
			{
				Its.Skin.Add(Mesh.GetComponentTransform().TransformPosition(FVector(Corner)));
			}
		}
		return Its;
	}

	/**
	 * Of the corners of a model as it stands there: how far the nearest is from the skin, and how far they are on average. A few of them are enough. ONLY OF ITS
	 * FIRST `Pieces`, whose numbers stand in the second set of texture coordinates: the material draws no more of them.
	 */
	FVector2D FarFromTheSkin(const FWearer& Its, const UStaticMesh& Model, const FTransform& Stands, int32 Pieces)
	{
		const FStaticMeshVertexBuffers& Buffers = Model.GetRenderData()->LODResources[0].VertexBuffers;
		TArray<FVector> Drawn;
		const bool bNumbered = Buffers.StaticMeshVertexBuffer.GetNumTexCoords() > 1;
		for (uint32 Index = 0; Index < Buffers.PositionVertexBuffer.GetNumVertices(); ++Index)
		{
			if (bNumbered && FMath::RoundToInt32(Buffers.StaticMeshVertexBuffer.GetVertexUV(Index, 1).X) < Pieces)
			{
				Drawn.Add(FVector(Buffers.PositionVertexBuffer.VertexPosition(Index)));
			}
		}
		const int32 Step = FMath::Max(Drawn.Num() / 60, 1);
		double Nearest = UE_BIG_NUMBER;
		double Sum = 0.0;
		int32 Asked = 0;
		for (int32 Index = 0; Index < Drawn.Num(); Index += Step, ++Asked)
		{
			const double Far = Its.FromTheSkin(Stands.TransformPosition(Drawn[Index]));
			Nearest = FMath::Min(Nearest, Far);
			Sum += Far;
		}
		return FVector2D(Nearest, Sum / FMath::Max(Asked, 1));
	}

	/** The bone it goes with, or none. */
	FName BoneOf(const ACataclysmModelLook& Look, const USceneComponent& Mesh)
	{
		const USceneComponent* const Root = Look.GetRootComponent();
		return Root && Root->GetAttachParent() == &Mesh ? Root->GetAttachSocketName() : NAME_None;
	}

	/** Where the pieces of this model stand in a look. */
	TArray<FTransform> StandsOf(const ACataclysmModelLook& Look, const TCHAR* Model)
	{
		TArray<FTransform> All;
		if (const UInstancedStaticMeshComponent* const Drawn = Look.DrawnWith(Model))
		{
			for (int32 Index = 0; Index < Drawn->GetInstanceCount(); ++Index)
			{
				Drawn->GetInstanceTransform(Index, All.AddDefaulted_GetRef(), /*bWorldSpace=*/true);
			}
		}
		return All;
	}

	struct FBodyInGit
	{
		USkeletalMesh* Model = nullptr;
		const FKind* Kind = nullptr;
	};

	/** Every body of those kinds that is here. Says which kinds are not, and fails for one that has to be. */
	TArray<FBodyInGit> EveryBody(FAutomationTestBase& Test)
	{
		const TArray<FString> Folders = {TEXT("/Game/Models"), TEXT("/Game/Creatures")};
		IAssetRegistry& Registry = IAssetRegistry::GetChecked();
		Registry.ScanPathsSynchronous(Folders);
		FARFilter Filter;
		Filter.bRecursivePaths = true;
		Filter.ClassPaths.Add(USkeletalMesh::StaticClass()->GetClassPathName());
		for (const FString& Folder : Folders)
		{
			Filter.PackagePaths.Add(FName(Folder));
		}
		TArray<FAssetData> Files;
		Registry.GetAssets(Filter, Files);
		TArray<FBodyInGit> All;
		for (const FKind& Kind : Kinds)
		{
			int32 Found = 0;
			for (const FAssetData& File : Files)
			{
				if (!File.AssetName.ToString().StartsWith(Kind.Begins))
				{
					continue;
				}
				if (USkeletalMesh* const Model = Cast<USkeletalMesh>(File.GetAsset()))
				{
					All.Add({Model, &Kind});
					++Found;
				}
			}
			if (Found == 0 && !Kind.bInGit)
			{
				CataclysmTestSkip::ReportSkippedHalf(Test, FString::Printf(TEXT("no signs on %s*: those bodies are not in this checkout"), Kind.Begins));
				continue;
			}
			Test.TestEqual(FString(TEXT("CONTROL: every body is here of ")) + Kind.Begins, Found, Kind.Many);
		}
		return All;
	}

	/** Does `What` for each of those bodies, with a world and a user of its own. */
	void OnEachBody(FAutomationTestBase& Test, TFunctionRef<void(const FString& Name, const FWearer&, const FKind&, const AActor& User)> What)
	{
		for (const FBodyInGit& One : EveryBody(Test))
		{
			UWorld* const World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
			ON_SCOPE_EXIT { World->DestroyWorld(false); };
			const FString Name = One.Model->GetName();
			const FWearer Its = Wearing(*World, *One.Model, *One.Kind);
			const AActor* const User = World->SpawnActor<ACharacter>(FVector(600.0, 0.0, 90.0), FRotator::ZeroRotator);
			if (Test.TestTrue(Name + TEXT(": set-up: it stands there with a skin, and a user"), Its.Body && Its.Skin.Num() > 500 && User))
			{
				What(Name, Its, *One.Kind, *User);
			}
		}
	}
}

#define CATACLYSM_OWN_BODIES_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString&)

CATACLYSM_OWN_BODIES_TEST(FCataclysmOwnBodiesTrunkTest, "Cataclysm.SignsOnOwnBodies.TheHoundsAndTheSentinelLieLevelAndTheOthersStand")
{
	using namespace CataclysmSignsOnOwnBodiesTest;
	OnEachBody(*this, [this](const FString& Name, const FWearer& Its, const FKind& Kind, const AActor&)
	{
		const TOptional<FCataclysmBodyTrunk> Trunk = FCataclysmBodyTrunk::Of(*Its.Body);
		if (!TestTrue(Name + TEXT(" has shoulders and hips"), Trunk.IsSet()))
		{
			return;
		}
		TestEqual(Name + TEXT(" goes on four legs"), Trunk->bLevel, Kind.bLevel);
		TestTrue(Name + (Kind.bLevel ? TEXT(": its front is its back") : TEXT(": its front is its breast")),
				 (Kind.bLevel ? Trunk->Front.Z : Trunk->Front.X) > 0.75);
		TestTrue(Name + TEXT(": its shoulders are ahead of its hips or over them"), Trunk->Along.X + Trunk->Along.Z > 0.7);
	});
	TestFalse(TEXT("what has no body has no trunk"), FCataclysmBodyTrunk::Of(*GetDefault<AActor>()).IsSet());
	return true;
}

CATACLYSM_OWN_BODIES_TEST(FCataclysmOwnBodiesWarTest, "Cataclysm.SignsOnOwnBodies.WarsSignsHangOnABoneAndLieOnTheSkin")
{
	using namespace CataclysmSignsOnOwnBodiesTest;
	using ESign = ECataclysmWarSign;
	struct FAsked
	{
		ESign Sign;
		int32 Steps;
		const TCHAR* Name;
		/** Its whole model lies on the skin; of the others only the place they begin at, because they hang free or stand in the floor. */
		bool bWhole;
		bool bInTheFloor;
	};
	constexpr FAsked All[] = {{ESign::Plates, 8, TEXT("plates"), true, false}, {ESign::OnePlate, 1, TEXT("one plate"), true, false},
							  {ESign::Earth, 3, TEXT("clay"), true, false}, {ESign::OpenCut, 3, TEXT("a cut"), true, false},
							  {ESign::OpenCut, FCataclysmWarSigns::LevelCut, TEXT("a level cut"), true, false},
							  {ESign::OpenCut, FCataclysmWarSigns::CrossedCuts, TEXT("crossed cuts"), true, false},
							  {ESign::LeatherEnds, 1, TEXT("leather"), false, false}, {ESign::BannerCloth, 1, TEXT("cloth"), false, false},
							  {ESign::StuckSword, 1, TEXT("a sword"), false, false}, {ESign::Bolt, 1, TEXT("a bolt"), false, true},
							  {ESign::Stake, 1, TEXT("a stake"), false, true}, {ESign::Spike, 1, TEXT("a spike"), false, true}};
	OnEachBody(*this, [this, &All](const FString& Name, const FWearer& Its, const FKind& Kind, const AActor&)
	{
		const USkeletalMeshComponent* const Mesh = Its.Body->GetMesh();
		for (const FAsked& One : All)
		{
			FCataclysmWarSignAsk Ask;
			Ask.Sign = One.Sign;
			Ask.Steps = One.Steps;
			const TArray<FCataclysmWarSigns::FPlaced> Placed = FCataclysmWarSigns::PlacesOn(*Its.Body, Ask);
			TestTrue(FString::Printf(TEXT("%s: %s is there"), *Name, One.Name), !Placed.IsEmpty());
			for (const FCataclysmWarSigns::FPlaced& Piece : Placed)
			{
				TestTrue(FString::Printf(TEXT("**%s: %s HANGS ON A BONE**, or for iron on the body"), *Name, One.Name),
						 One.bInTheFloor ? Piece.Holds.Bone.IsNone() : Piece.Holds.On == Mesh && Mesh->GetBoneIndex(Piece.Holds.Bone) != INDEX_NONE);
				const double Begins = Its.FromTheSkin(Piece.Piece.Stands.GetLocation());
				if (!One.bWhole)
				{
					TestTrue(FString::Printf(TEXT("**%s: %s BEGINS AT THE BODY**: %.0f cm from it"), *Name, One.Name, Begins), Begins <= MostCm);
					continue;
				}
				const UStaticMesh* const Model = LoadObject<UStaticMesh>(nullptr, *FString(Piece.Piece.Model));
				if (!TestNotNull(FString::Printf(TEXT("set-up: the model of %s"), One.Name), Model))
				{
					continue;
				}
				const FVector2D Far = FarFromTheSkin(Its, *Model, Piece.Piece.Stands, One.Sign == ESign::OnePlate ? 1 : MAX_int32);
				TestTrue(FString::Printf(TEXT("**%s: %s LIES ON THE BODY**: %.0f cm from it at the nearest, %.0f on average"), *Name, One.Name, Far.X, Far.Y),
						 Far.X < 8.0 && Far.Y <= MostCm);
				if (Kind.bLevel && One.Sign == ESign::OpenCut)
				{
					TestTrue(FString::Printf(TEXT("%s: %s looks up from its back"), *Name, One.Name), Piece.Piece.Stands.GetUnitAxis(EAxis::X).Z > 0.75);
				}
			}
		}
	});
	return true;
}

CATACLYSM_OWN_BODIES_TEST(FCataclysmOwnBodiesStripeTest, "Cataclysm.SignsOnOwnBodies.TheStripeOfChalkIsPaintedOnTheTrunk")
{
	using namespace CataclysmSignsOnOwnBodiesTest;
	OnEachBody(*this, [this](const FString& Name, const FWearer& Its, const FKind& Kind, const AActor&)
	{
		USkeletalMeshComponent* const Mesh = Its.Body->GetMesh();
		const TOptional<FCataclysmWarPaint::FStripe> Stripe = FCataclysmWarPaint::StripeFor(Mesh->GetSkeletalMeshAsset()->GetRefSkeleton());
		if (!TestTrue(FString::Printf(TEXT("**%s HAS A PLACE FOR IT**"), *Name), Stripe.IsSet()))
		{
			return;
		}
		TestTrue(Name + TEXT(": it is put on"), FCataclysmWarPaint::Stripe(*Its.Body, 2.0f));
		// AS THE MATERIAL DRAWS IT (`STRIPE` in `tools/war_sign_moves.py`): how much of the trunk's skin lies in it.
		constexpr double Lean = 0.62;
		const FTransform Stands = Mesh->GetComponentTransform();
		int32 Painted = 0;
		int32 PaintedFromAbove = 0;
		for (const FVector& Corner : Its.Skin)
		{
			const FVector Made = Stands.InverseTransformPosition(Corner);
			const double Across = (Made.Z - Stripe->Middle) * FMath::Cos(Lean) + Made.X * FMath::Sin(Lean);
			if (FMath::Abs(Across) < 0.5 * Stripe->WideCm && FMath::Abs(Made.X) < 0.86 * Stripe->Half)
			{
				++Painted;
				PaintedFromAbove += Made.Z > Stripe->Middle;
			}
		}
		const double Share = static_cast<double>(Painted) / Its.Skin.Num();
		// SAID ALSO WHEN IT PASSES, so that a run shows how near the edge each body lies.
		AddInfo(FString::Printf(TEXT("%s: a stripe of %.1f cm on %.2f%% of its skin"), *Name, Stripe->WideCm, 100.0 * Share));
		TestTrue(FString::Printf(TEXT("**%s: IT IS SEEN AND DOES NOT COVER IT**: %.1f%% of the skin"), *Name, 100.0 * Share), Share > 0.02 && Share < 0.35);
		TestTrue(Name + TEXT(": a good part of it on the upper side"), !Kind.bLevel || PaintedFromAbove > Painted / 5);
	});
	return true;
}

CATACLYSM_OWN_BODIES_TEST(FCataclysmOwnBodiesDeathTest, "Cataclysm.SignsOnOwnBodies.DeathsLinenAshStringAndHandsAreAtTheBody")
{
	using namespace CataclysmSignsOnOwnBodiesTest;
	using ESign = ECataclysmDeathSign;
	OnEachBody(*this, [this](const FString& Name, const FWearer& Its, const FKind&, const AActor& User)
	{
		const USkeletalMeshComponent& Mesh = *Its.Body->GetMesh();
		const auto At = [this, &Name, &Its](const TCHAR* What, const FVector& Place, double Most)
		{
			const double Far = Its.FromTheSkin(Place);
			TestTrue(FString::Printf(TEXT("**%s: %s IS AT THE BODY**: %.0f cm from it"), *Name, What, Far), Far <= Most);
		};
		// GRAVE SHROUD'S LINEN is wound round five lines of its bones, on the model as it was made.
		const TArray<FCataclysmShroudLine> Lines = FCataclysmDeathSigns::ShroudLines(*Mesh.GetSkeletalMeshAsset());
		TestEqual(Name + TEXT(": a trunk, two arms and two thighs"), Lines.Num(), 5);
		const FBox Whole = Mesh.GetSkeletalMeshAsset()->GetImportedBounds().GetBox();
		for (const FCataclysmShroudLine& Line : Lines)
		{
			TestTrue(FString::Printf(TEXT("**%s: FROM %s TO %s IS A LINE OF ITS OWN BODY**"), *Name, Line.From, Line.To),
					 FVector::Dist(Line.Begins, Line.Ends) > 1.0 && Whole.ExpandBy(2.0).IsInside(Line.Begins) && Whole.ExpandBy(2.0).IsInside(Line.Ends));
		}
		// AND WHAT A WEAKENED ENEMY WEARS: it lies on the body and is no piece of its own.
		USkeletalMeshComponent& Ashen = *Its.Body->GetMesh();
		TestTrue(Name + TEXT(": **ASH LIES ON IT**"), FCataclysmDeathSigns::Ash(Ashen, 5.0f) && UCataclysmBodyLayers::Has(Ashen, FCataclysmDeathSigns::OnTheBody));
		UMaterialInstanceDynamic* const Layer = Cast<UMaterialInstanceDynamic>(Ashen.GetOverlayMaterial());
		if (TestNotNull(Name + TEXT(": and is what is seen over its skin"), Layer))
		{
			const FBox Made = Ashen.GetSkeletalMeshAsset()->GetImportedBounds().GetBox();
			TestEqual(Name + TEXT(": it climbs from the lowest place of the body"), Layer->K2_GetScalarParameterValue(TEXT("Bottom")), static_cast<float>(Made.Min.Z), 0.1f);
			TestEqual(Name + TEXT(": to the highest"), Layer->K2_GetScalarParameterValue(TEXT("Tall")), static_cast<float>(Made.GetSize().Z), 0.1f);
		}
		if (const ACataclysmModelLook* const Bones = FCataclysmDeathGraves::StringRound(User, *Its.Body, 0.0f); TestNotNull(Name + TEXT(": a string of bones"), Bones))
		{
			TestFalse(Name + TEXT(": **THE STRING HANGS ON A BONE**"), BoneOf(*Bones, Mesh).IsNone());
			for (const FTransform& Ring : StandsOf(*Bones, FCataclysmDeathSigns::ModelOf(ESign::String)))
			{
				At(TEXT("the string"), Ring.GetLocation(), MostCm);
			}
		}
		if (const ACataclysmModelLook* const Hands = FCataclysmDeathSigns::HandsAtTheAnkles(User, *Its.Body, FVector::RightVector);
			TestNotNull(Name + TEXT(": hands"), Hands))
		{
			for (const FTransform& Hand : StandsOf(*Hands, FCataclysmDeathSigns::ModelOf(ESign::Arm)))
			{
				At(TEXT("a hand"), Hand.GetLocation(), 10.0);
			}
		}
	});
	return true;
}

CATACLYSM_OWN_BODIES_TEST(FCataclysmOwnBodiesVoidTest, "Cataclysm.SignsOnOwnBodies.TheVoidsArmsAndSplintersAreAtTheBody")
{
	using namespace CataclysmSignsOnOwnBodiesTest;
	OnEachBody(*this, [this](const FString& Name, const FWearer& Its, const FKind& Kind, const AActor& User)
	{
		int32 Arms = 0;
		int32 Splinters = 0;
		for (const FCataclysmVoidLook& Row : FCataclysmVoidLooks::Rows())
		{
			const bool bArms = Row.Form == ECataclysmVoidForm::Arm && (Row.Moment == ECataclysmVisualMoment::Pinned || Row.Moment == ECataclysmVisualMoment::Cursed);
			const bool bSplinters = Row.Form == ECataclysmVoidForm::Shards && Row.Moment == ECataclysmVisualMoment::Wound;
			if (!bArms && !bSplinters)
			{
				continue;
			}
			FCataclysmVisualPlace Place;
			Place.At = User.GetActorLocation();
			Place.Toward = Its.Body->GetActorLocation();
			Place.Body = Its.Body;
			TArray<FCataclysmVoidPart> Parts;
			Row.Compose({User, *User.GetWorld(), Place, Its.Body->GetRootComponent()}, Parts);
			for (const FCataclysmVoidPart& Part : Parts)
			{
				if (bSplinters)
				{
					TestTrue(Name + TEXT(": **SPLINTERS HANG ON A BONE**"), Part.Holds.On == Its.Body->GetMesh() && Its.Body->GetMesh()->GetBoneIndex(Part.Holds.Bone) != INDEX_NONE);
				}
				for (const FCataclysmVoidFormAsk& Ask : Part.Asks)
				{
					// AN ARM LIES ROUND `Toward`, so high over the floor.
					const FVector Where = bArms ? FVector(Ask.Toward.X, Ask.Toward.Y, Ask.LengthCm) : Ask.At;
					const double Far = Its.FromTheSkin(Where);
					TestTrue(FString::Printf(TEXT("**%s: %s OF %s IS AT THE BODY**: %.0f cm from it"), *Name, bArms ? TEXT("AN ARM") : TEXT("A SPLINTER"), Row.SkillRow, Far),
							 Far <= MostCm);
					++(bArms ? Arms : Splinters);
				}
				if (bArms && Kind.bLevel && Part.Asks.Num() == 2)
				{
					TestTrue(Name + TEXT(": **ONE THAT GOES ON FOUR LEGS IS HELD BY TWO OF THEM**"), (Part.Asks[0].Toward.Y > 0.0) != (Part.Asks[1].Toward.Y > 0.0));
				}
			}
		}
		TestTrue(Name + TEXT(": CONTROL: arms and splinters were asked for"), Arms >= 2 && Splinters >= 3);
	});
	return true;
}

CATACLYSM_OWN_BODIES_TEST(FCataclysmOwnBodiesEyesTest, "Cataclysm.SignsOnOwnBodies.TheEyesOfTheEnemyYouAreInsideOfSitInItsSkin")
{
	using namespace CataclysmSignsOnOwnBodiesTest;
	/** An eye is about 20 cm wide on a body of human size: farther off than this it hangs in the air or is lost in the body. */
	constexpr double MostForAnEyeCm = 12.0;
	/** And on a body whose trunk is longer than a human's, this share of it: the Sentinel's is 122 cm long, and its eyes are as much larger. */
	constexpr double MostOfTheTrunk = 0.14;
	OnEachBody(*this, [this](const FString& Name, const FWearer& Its, const FKind&, const AActor&)
	{
		const TOptional<FCataclysmBodyTrunk> Trunk = FCataclysmBodyTrunk::Of(*Its.Body);
		const double Most = FMath::Max(MostForAnEyeCm, Trunk ? MostOfTheTrunk * Trunk->LongCm : 0.0);
		const TArray<FVector> Places = FCataclysmVoidDaggerLook::EyePlaces(*Its.Body);
		TestEqual(Name + TEXT(": a place for every eye"), Places.Num(), FCataclysmVoidDaggerLook::MostEyes);
		for (int32 Index = 0; Index < Places.Num(); ++Index)
		{
			const double Far = Its.FromTheSkin(Places[Index]);
			TestTrue(FString::Printf(TEXT("**%s: EYE %d SITS IN THE SKIN**: %.0f cm from it"), *Name, Index, Far), Far <= Most);
		}
	});
	return true;
}

#endif // WITH_AUTOMATION_TESTS
