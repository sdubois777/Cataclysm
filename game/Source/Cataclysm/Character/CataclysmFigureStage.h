// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Character/CataclysmCharacterLook.h"
#include "Character/CataclysmPlayerFigure.h"
#include "GameFramework/Actor.h"
#include "UObject/ObjectKey.h"
#include "CataclysmFigureStage.generated.h"

class ACataclysmPlayerCharacter;
class UCameraComponent;
class UInstancedStaticMeshComponent;
class UProceduralMeshComponent;
class USceneCaptureComponent2D;
class USceneComponent;
class USkeletalMeshComponent;
class USpotLightComponent;
class UStaticMeshComponent;
class UTextureRenderTarget2D;

/**
 * THE STAGE A CHARACTER STANDS ON WHILE ITS LOOK IS CHOSEN: the figure in the player's idle movement on dark stone, a warm light from
 * the picture's upper left as in the game, a weak cold one from behind, a ruined hall at night, and the camera that shows it. The owner,
 * 2026-12-30: "Let's just do the sliders". The new-character screen leaves its middle free, so the player sees the figure itself and
 * not a picture of it.
 *
 * WHY A STAGE IN THE LEVEL AND NOT A SCENE CAPTURE. The front end's level holds nothing else, so its one view can be this stage's
 * camera: the figure is drawn exactly as the game draws it, once, with the game's own shadows. A capture draws the scene a second time
 * into a texture, loses what the view adds afterwards, and its background has to be cut out. IN THE INVENTORY, where the game is
 * drawn behind the screen, this same actor carries a capture (`ForAPicture`): the same camera and lamps, and no hall.
 *
 * THE FIGURE IS MADE BY `CataclysmPlayerFigure::Dress`, the one function that dresses the player in the game too, with this actor as
 * the owner. Without the files of `/Game/PlayerBodies` it is the grey figure, scaled.
 *
 * THE HALL IS SEEN SECOND. Behind the figure stand a broken wall, an opening beside the figure with steps that lead up and a trace of
 * cold light, and a far wall, all of our own stone. IT IS KEPT DARK, so that the eye finds the figure first: measured on the screen at
 * 2560 on 2026-12-31, the far wall is 18 of 255 at the head's height, 27 low over the steps and 51 at its brightest place. All of it costs
 * the graphics card 1.17 ms a frame there. Behind the head is one plain piece of wall and no edge, at every height the slider gives. In the
 * face view it is darker still and out of focus.
 *
 * LENGTHS ARE CENTIMETRES ON THE STAGE: the figure's feet stand on its middle at height 0, and it faces the camera along +X. The
 * picture's left is +Y.
 */
UCLASS()
class CATACLYSM_API ACataclysmFigureStage : public AActor
{
	GENERATED_BODY()

public:
	ACataclysmFigureStage();

	// --- What the picture holds -----------------------------------------------------------------------------------------------

	/** How many degrees of the picture's height the camera sees, at every screen size: the figure is as large at 1920 and at 2560. */
	static constexpr float FieldOfViewDegrees = 24.0f;

	/**
	 * THE WHOLE FIGURE: from under the feet to over the head of the tallest (195 cm) with the tallest hair, so that NOTHING IS CUT AT
	 * THE FEET OR THE HEAD. The same picture for every height, so that the height slider is seen.
	 */
	static constexpr float WholeViewBottomCm = -10.0f;
	static constexpr float WholeViewTopCm = 214.0f;

	/** THE FACE: this much of the figure, about a point at `FaceMiddleShare` of its height: from the collar to over the hair. */
	static constexpr float FaceViewCm = 56.0f;
	static constexpr float FaceMiddleShare = 0.93f;

	/** How much room a hairstyle may take over the top of the head and still be whole in both views. */
	static constexpr float RoomForHairCm = 12.0f;

	/** How many centimetres of the figure the picture's height shows at `Nearness` (0 the whole figure, 1 the face), in equal shares
	 *  to the eye: half way is as much nearer than the whole as the face is nearer than it. */
	static float ViewHeightCm(float Nearness);

	/** The height over the floor that lies in the picture's middle at `Nearness`, for a figure `HeightCm` tall. */
	static float ViewMiddleCm(float Nearness, float HeightCm);

	/**
	 * Where the camera stands and looks, on the stage, so that the picture shows `ViewHeightCm` about `ViewMiddleCm` and the figure
	 * stands `Across` of the picture's height to the right of its middle (to the left when negative): the screen's free space is
	 * seldom in the middle of the screen.
	 */
	static FTransform CameraFor(float Nearness, float HeightCm, float Across);

	// --- The figure --------------------------------------------------------------------------------------------------------------

	/**
	 * A STAGE THAT IS SEEN ONLY IN A PICTURE, `Dots` large: for the inventory, over a running game. Far below the player, without the
	 * hall, so the floor fades into the dark round the feet, and seen by no other camera. It goes on while the game is paused,
	 * which the inventory does in a dungeon. Null in a world that cannot hold one. WHOEVER ASKED DESTROYS IT.
	 */
	static ACataclysmFigureStage* ForAPicture(ACataclysmPlayerCharacter& Of, FIntPoint Dots);

	/** The picture `ForAPicture` draws, or null for a stage that is the screen's own view. */
	UTextureRenderTarget2D* GetPicture() const;

	/** The figure as `Of` is now: its body, every piece it wears that has a model, and what its hands hold. */
	void StandAs(ACataclysmPlayerCharacter& Of);

	/** `StandAs` again if `Of` is seen in anything else than when it was copied. Asked every frame. */
	void KeepUpWith(ACataclysmPlayerCharacter& Of);

	/** The picture is drawn this often a second; the figure only breathes, and its cost is halved by it at 60. */
	static constexpr float PicturesASecond = 30.0f;

	/** How many dots each way a picture has for one that is shown: the interface makes one of four. At one for one the thin gold lines of
	 *  the iron set were rows of dots, for nothing smooths the edges in a capture of light (2026-12-31). */
	static constexpr int32 DotsToOne = 2;

	/** Makes the figure look like `Look`, brought into its limits. May be called with every move of a slider. */
	void Show(const FCataclysmCharacterLook& Look);

	/** The look the figure wears, as it was allowed. */
	const FCataclysmCharacterLook& Shown() const { return Look; }

	/**
	 * The item bases the figure has on, for a character that exists (`CataclysmPlayerFigure::WornOf`); none for one being made.
	 * Seen from the next `Show` on, and at once on a figure that is shown.
	 */
	void Wears(const TArray<CataclysmPlayerFigure::FWornBase>& Bases);

	/** Turns the figure about itself: by so many degrees its front goes to the picture's right. The light and the camera stay. */
	void TurnBy(float Degrees);

	/** How far the figure is turned, -180 to 180 degrees; 0 faces the camera. */
	float Turned() const { return TurnedDegrees; }

	// --- How near the camera is ----------------------------------------------------------------------------------------------

	/** The whole figure, for a choice about the body. The camera glides there. */
	void ShowTheWholeFigure();

	/** The face, for a choice about face, hair, beard or a colour. */
	void ShowTheFace();

	/** The wheel: each step forward brings the camera `WheelStep` nearer the face, each step back as much nearer the whole figure. */
	void MoveNearerBy(float Steps);

	static constexpr float WheelStep = 0.25f;

	/** Where the camera is going, and where it is: 0 the whole figure, 1 the face. */
	float NearnessWanted() const { return Wanted; }
	float NearnessNow() const { return Now; }

	/** How fast the camera glides: it covers this share of what is left in a second, and arrives. */
	static constexpr float GlideSpeed = 6.0f;

	/** Moves the camera on by `Seconds`. `Tick` calls it; a test calls it with seconds of its own. */
	void Glide(float Seconds);

	/** Where the figure stands in the picture: see `CameraFor`. The screen says where its free space is. */
	void StandAcross(float InAcross);
	float StandsAcross() const { return Across; }

	// --- The light -------------------------------------------------------------------------------------------------------------
	// IN CANDELAS, and the project has no automatic exposure (`r.DefaultFeature.AutoExposure=False`), so these are what is seen.
	// A light of I candelas lays I / d^2 lux on a thing d metres away. First 105, 52 and 12, by arithmetic against the game's sun (3.5 lux
	// and a sky over it). SET FROM PICTURES ON 2026-12-31: at those a fair skin was nearly white and hair two steps lighter than the colour
	// picked. Of the same two faces at 1.0, 0.6 and 0.4 of them (`Cataclysm.StageLight`) the coordinator chose 0.55.

	/** The warm light from the picture's upper left, in front: about 3.3 lux on the figure from 4.2 m. It casts the shadows. */
	static constexpr float KeyCandelas = 58.0f;

	/** The weak cold light from behind and above, on the other side: a thin edge on the head and the shoulders, so that a dark skin and
	 *  dark hair stand out from the hall. About 2 lux from 3.7 m. */
	static constexpr float RimCandelas = 28.5f;

	/** A faint cold light from the front, so that the side away from the warm light is dark and not black: about a tenth of it. */
	static constexpr float FillCandelas = 6.6f;

	// THE LAMPS OF A PICTURE (`ForAPicture`), over those three. What it shows wears gear, and metal shows the lamp that stands before it, not
	// the light that falls on it: from three small lamps on a black stage an iron set was a row of gold lines. SET FROM PICTURES.

	/** A panel 2 m by 2.4 m before the figure, seen in every plate that faces the camera. */
	static constexpr float GearFrontCandelas = 20.0f;

	/** A narrow panel behind it to the picture's left: an edge on arms and legs, as the rim lamp gives on the right. */
	static constexpr float GearSideCandelas = 8.0f;

	/** The front panel goes on below, weaker, down to what greaves and boots show: a shin shows what lies before it at the height of the floor. */
	static constexpr float GearLowCandelas = 8.0f;

	/** THE BRIGHT ROOM POLISHED STEEL NEEDS: a faint panel on every side of the figure, which cloth and skin take no light from. Each face of
	 *  a plate shows what stands where the view goes on from it, and with the panels above alone most faces showed nothing: greaves and
	 *  boots of the finest quality were nearly black (the packaged game's pictures, 2027-01-02). This is the strongest of the six, over the
	 *  figure. CHOSEN BY THE COORDINATOR from pictures of one iron set at its qualities, each with none of it, this, half more, three and six
	 *  times as much: from three times on the steel was white and flat, and its dark bands, which make it read as polished, were gone. */
	static constexpr float RoomCandelas = 13.7f;

	/** What lights the stone wall behind it, so that dark gear stands out from it; it dies away towards the picture's edges. */
	static constexpr float BackdropCandelas = 2.6f;

	// THE HALL'S OWN LIGHT: chosen on a drawing of this stage with the same lengths, lamps and pictures of stone, whose floor was about a
	// third brighter than the game's photograph of it, and set a sixth higher than there for that. None of the three reaches the figure.

	/** Over the broken wall's face, from its upper right: the stones are guessed. */
	static constexpr float HallCandelas = 14.0f;
	/** The trace of cold light behind the opening, on the hall's far wall, from low behind the steps: brightest there, and less at the
	 *  head's height. The far wall is twice as bright in the game as on the drawing (measured 2026-12-31), and this is set by the game. */
	static constexpr float NightCandelas = 7.8f;
	/** What falls through the opening, on the steps and the floor. */
	static constexpr float SpillCandelas = 52.0f;

	/** How much of the hall's light is left when the camera is at the face. */
	static constexpr float HallLightAtTheFace = 0.45f;

	/** THE CAMERA'S OPENING. The figure is sharp and the hall is not: at the face 30 of 1920 points soft, at the whole figure 4. The hair,
	 *  10 cm behind the face, stays within 3. By the engine's sensor of 24.6 mm width. */
	static constexpr float ApertureFStop = 2.0f;
	/** The face is this much nearer the camera than the figure's middle: what is sharp. */
	static constexpr float FaceBeforeTheMiddleCm = 6.0f;

	/** THE MIST BEHIND THE FEET: the low fog of `ACataclysmLowFog` in three sheets below the knee, none before the figure. Each hides this
	 *  much at the most, the three together 34 of 100. */
	static constexpr int32 MistSheets = 3;
	static constexpr float MistMostEach = 0.13f;

	USkeletalMeshComponent* GetFigure() const { return Figure; }
	/** Everything behind the figure hangs on it, its lamps and its mist too. */
	USceneComponent* GetHall() const { return Hall; }
	/** The hall's blocks of stone, and what else stands and lies there. */
	UInstancedStaticMeshComponent* GetHallStones() const { return HallStones; }
	TConstArrayView<TObjectPtr<UStaticMeshComponent>> GetHallThings() const { return HallThings; }
	UProceduralMeshComponent* GetMist() const { return Mist; }
	USpotLightComponent* GetHallLight() const { return HallLight; }
	USpotLightComponent* GetNightLight() const { return NightLight; }
	USpotLightComponent* GetSpillLight() const { return SpillLight; }
	UCameraComponent* GetCamera() const { return Camera; }
	UStaticMeshComponent* GetFloor() const { return Floor; }
	USpotLightComponent* GetKeyLight() const { return KeyLight; }
	USpotLightComponent* GetRimLight() const { return RimLight; }
	USpotLightComponent* GetFillLight() const { return FillLight; }

	/** The clip the figure stands in. */
	static const TCHAR* IdleClipPath;

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	/** The camera where `CameraFor` says, for how near it is now, sharp at the figure, and the hall's light for that view. */
	void PlaceTheCamera();

	/** Gives the hall its models and its mist. */
	void RaiseTheHall();

	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Stage")
	TObjectPtr<USceneComponent> Root;

	/** What turns when the figure is dragged; the figure hangs on it. */
	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Stage")
	TObjectPtr<USceneComponent> Turntable;

	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Stage")
	TObjectPtr<USkeletalMeshComponent> Figure;

	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Stage")
	TObjectPtr<UStaticMeshComponent> Floor;

	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Stage")
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Stage")
	TObjectPtr<USpotLightComponent> KeyLight;

	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Stage")
	TObjectPtr<USpotLightComponent> RimLight;

	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Stage")
	TObjectPtr<USpotLightComponent> FillLight;

	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Stage")
	TObjectPtr<USceneComponent> Hall;

	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Stage")
	TObjectPtr<UInstancedStaticMeshComponent> HallStones;

	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Stage")
	TArray<TObjectPtr<UStaticMeshComponent>> HallThings;

	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Stage")
	TObjectPtr<UProceduralMeshComponent> Mist;

	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Stage")
	TObjectPtr<USpotLightComponent> HallLight;

	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Stage")
	TObjectPtr<USpotLightComponent> NightLight;

	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Stage")
	TObjectPtr<USpotLightComponent> SpillLight;

	/** What draws the picture; none on a stage that is the screen's own view. */
	UPROPERTY(Transient)
	TObjectPtr<USceneCaptureComponent2D> Capture;

	/** The copy of the player that stands here in the figure's place (`StandAs`); none for the grey figure. */
	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> Copy;

	/** What the player was seen as when `Copy` was made. */
	TArray<FObjectKey> CopiedFrom;

	/** Whether this stage was made by `ForAPicture`. */
	bool bForAPicture = false;

	/** The lamps and the wall a picture has and the screen's own view has not. */
	void LightTheGear();

	/** What every mesh here must be when only the picture may see it. */
	void HideFromTheGame();

	FCataclysmCharacterLook Look;
	TArray<CataclysmPlayerFigure::FWornBase> WornBases;
	float TurnedDegrees = 0.0f;
	float Wanted = 0.0f;
	float Now = 0.0f;
	float Across = 0.0f;
};
