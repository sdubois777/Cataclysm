// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"

class AActor;
class ACataclysmEnemyCharacter;
class UFXSystemAsset;
class UFXSystemComponent;
class USceneComponent;

/** When in a skill's use an effect of its own is drawn. */
enum class ECataclysmVisualMoment : uint8
{
	/** Where the user stood as the skill took it away. */
	Leave,
	/** Along the line from where it began to where it went. */
	Way,
	/** Where the user came out. */
	Arrive,
	/** On what a blow or a shot of it struck: on the body that is SEEN, on the side the blow came from. NEVER ON THE USER, which is `AsItLands`. */
	Hit,
	/** On the user's body for as long as the skill lasts. */
	While,
	/** At the mark a skill leaves to return to, for as long as it stands. */
	Mark,
	/** On what a blow of it struck, on the side the blow came from, for as long as that burns. */
	Wound,
	/** Where the skill breaks the ground, once, as it opens: `ACataclysmTerrain::WearTheLookOf`. */
	Ground,
	/** On the weapon in the user's hand, at its striking end, for as long as the skill lasts. */
	Weapon,
	/** On both of the user's shoulders, for as long as the skill lasts. */
	Shoulders,
	/** On what the skill throws, for as long as that flies, in place of the shot every skill draws. */
	Flight,
	/** The last blow of a skill that ends with a greater one. */
	Finish,
	// THE REST ARE ASKED FOR ONLY BY A SKILL ENCHANTMENT (`docs/Skill_Looks.md` lists what each looks like).
	/** On the user's body for as long as a blink flies, when that body is not drawn, or a charge runs. */
	Carried,
	/** On what a blink that flies crosses. */
	Crossed,
	/** Along the line of a step the user takes in no time, or of what flies from the user to a place it puts something. */
	Step,
	/** On what a blow left a wound in that will burst, for the two seconds before it does. */
	Fester,
	/** Where such a wound bursts. */
	Rupture,
	/** Round the user where the ground rises as a ring. */
	Round,
	// AND THOSE OF A TRAP OR A GADGET THAT CASTS THE SKILL, 2026-12-23: the user makes no movement then, so the device has to show it. All
	// but the first are rows of `Device`, whatever the skill is.
	/** Where a device gives the user a buff that the user would have stamped out of the ground. */
	Stamp,
	/** At a device that strikes with a skill whose own look is only on what it struck, toward that. */
	DeviceStrikes,
	/** At a gadget whose shot is a greater one, and on what that struck. */
	DeviceFlares,
	/** Round a trap that draws enemies in, and round every place a skill of the user's pulls them to before or as it strikes. */
	DevicePulls,
	/** Round a trap whose shockwave arms others, as far as it goes. */
	DeviceWave,
	/** Where an enemy that a trap killed bursts, as far as that strikes. */
	DeviceBursts,
	/** Along the line from a device to the user it gives a buff. */
	DeviceGives,
	/** On the user as that arrives. */
	DeviceGiven,
	/** Round a gadget that holds one of the user's skills as an aura, as far as that reaches, for as long as it does. */
	DeviceHolds,
	// AND WHAT A STRIKE DRAWS THAT AN ENCHANTMENT OR A NODE HAS WIDENED, 2026-12-23: rows of `AnyStrike`, or of the skill itself when it has
	// a look of its own for it.
	/** Half a circle before the user, as far as it reaches. */
	HalfRound,
	/** A whole circle round where it is made. */
	AllRound,
	// AND THOSE OF THE SHAPES THAT STRIKE NOBODY THEMSELVES, 2026-12-23: a summon, an aura, a curse and what places a trap or a gadget.
	// An aura's ring is `While`, as wide as it reaches, round whoever carries it; a summon that strikes as it rises draws `Arrive`.
	/**
	 * On the user as its body does it, toward the place it is done to: a summon, a curse, a trap put down, an aura switched on.
	 * FOR A STRIKE, where the strike will be, from the beginning of its swing until its blow falls or is given up (`Place.Seconds`). Not for one that is thrown.
	 * FOR SHOTS LOOSED AT ONCE IN A RING, as long, once for each of them.
	 */
	Cast,
	/** Where a minion, a trap or a gadget arrives, on its body. */
	Rises,
	/** On its body for as long as it stands. */
	Stands,
	/** At a place the skill holds open, for as long as it does: a rift. As it closes, `Finish`. */
	Open,
	/**
	 * On an enemy for as long as it carries what a curse laid, whoever that passed it on from. And on an enemy inside an aura, for as long as it
	 * carries what that lays, or for as long as it is inside one that lays nothing.
	 */
	Cursed,
	// AND TWO THINGS A SKILL DOES TO AN ENEMY.
	/** From where an enemy stood to where the skill has pulled it, on its body. */
	Dragged,
	/** On an enemy the skill killed because its blow left it below a share of its health, or whose death gave the skill back, toward the user. */
	Eaten,
	// AND WHAT WAR'S SKILLS NEEDED FIRST, 2026-12-23.
	/** On the user, toward the attacker, as a blow is blocked during a buff that stores or returns what is blocked. */
	Blocked,
	/** On an enemy that the user's store is spent on, away from the user. Larger for a fuller store, when it is sized by a body. */
	Spent,
	/** On whoever of the user's side its aura, its buff or its wall helps, the user included, for as long as it does. */
	Sheltered,
	/** Along a line from the user, as far as a strike reaches that an enchantment adds to a skill. A row of `AnyStrike`, or the skill's own. AND FOR
	 *  BURSTS THAT AN ENCHANTMENT THROWS AWAY FROM THE USER, from the enemy each comes from. */
	LineAhead,
	// AND WHAT DEATH'S GREATAXE NEEDED, 2026-12-23: three things an enchantment adds.
	/**
	 * From where a strike was made, as its blow goes on beyond its reach as a wave: `RadiusCm` is how far it comes and `Seconds` how long that
	 * takes. A row of `AnyStrike`, or the skill's own; with neither, the sweep of a widened strike.
	 */
	Wave,
	/** Where the user is again when a press brings it back to where its leap began. IT STRIKES NOBODY THERE, so this is not `Arrive`. */
	Back,
	/** On ground the skill leaves because an enchantment says so, as wide as that is and for as long as it lies, in place of its flames. */
	LeftBehind,
	// AND WHAT FOLLOWS A BLOW WITHOUT A SKILL OF ITS OWN, 2026-12-23: rows of `AnyStrike`.
	/** On an enemy that is struck again by the same hit, once for each time that is shown. */
	StruckAgain,
	/** On an enemy that the ghost of a blade strikes some time after the blow it repeats. */
	Phantom,
	/** Where something bursts because of a row: a slain enemy, one whose ailment ends, both ends of a movement. As far as that strikes. */
	Blast,
	// AND A WEAPON LEFT IN AN ENEMY, 2026-12-23 (`UCataclysmBuriedWeapon`).
	/** On the weapon that stays in an enemy, or on that enemy where no weapon is drawn, until it is out of it. */
	Buried,
	/** Along the line from the body a buried weapon tears free of to the next it strikes, on that next one. And from a marked enemy that died to
	 *  the next one its mark goes to. */
	TornFree,
	// AND THREE THAT AN ENCHANTMENT OF THE AXE, THE WARHAMMER AND THE GREATAXE ADDS, 2026-12-23.
	/** Where a charge that needs an enemy went to the aimed place in its stead, because a row lets it. */
	AtAPlace,
	/** From where a thrown enemy met another one to that one, on it. A skill without a look for it draws `StruckAgain`. */
	ThrownInto,
	/** On the user beside `While`, for as long as a buff that runs out for others is held as an aura. */
	HeldOn,
	/** On a wall the skill raised, where a shot stopped in it, for as long as the wall stands. */
	Stuck,
	// AND WHAT THE GREATSWORD AND THE SPEAR NEEDED, 2026-12-23.
	/** On an enemy for as long as it is pinned, by whatever pinned it: what holds it there. */
	Pinned,
	/** Along the line from the first to the last of the enemies a shot pinned together, until that line is freed. */
	HeldLine,
	/** From the user to whoever struck it in melee and is cut for it while a swing is held. */
	Answers,
	/** At the head of an enemy for as long as it is mad, whatever skill made it so: one look for each damage type (`BeginOnTheMad`). */
	Mad,
	// AND WHAT THE SWORD AND THE STAFF NEEDED, 2026-12-23.
	/** On an enemy whose fire the skill puts out, toward whoever takes it. */
	FireTaken,
	/** From where the skill's fire was to an enemy it leaps on to, on that one. The skill's own look, or the one of `AnyStrike`. */
	FireLeaps,
	/** From a creature the user commands to the enemy it strikes by the user's order, on that enemy. */
	Ordered,
	/** On a creature taken from the enemy's side for as long as it is the user's (`BeginOnTheCommanded`): dark, at no strength, while its old
	 *  pack still counts it as one of theirs. */
	Commanded,
	/** A line between two creatures for as long as it holds (`FCataclysmLineBetween`). `Strength` is how taut it is: 0 slack, 1 as it pulls. */
	Between,
	/** From an enemy that carries the skill's curse to one the curse goes on to, on that one. */
	HandedOn,
	/** From a cursed enemy to one that a tick of its burn splashes on to, on that one. */
	Splashes,
	/** From the user to an enemy that its buff throws away from it, on that one. */
	ThrownOut,
	/** Where a buff catches a shot, toward whom it throws it back, or toward nobody. */
	Caught,
	// AND WHAT THE SKILL ENCHANTMENTS OF THE VOID'S FIST AND WHIP NEED, 2026-12-23.
	/** Where the skill killed, once for that blow, toward the nearest of those who run from it because a row says so. Not when nobody runs. */
	Frightens,
	/**
	 * At a place for as long as the skill holds or waits there, as wide as it reaches there: the point a strike comes out of, arms that wait
	 * for the next enemy or grow where one died. Begun and ended by whoever begins it (`BeginStanding`). GROUND THAT LIES BY ITSELF is `LeftBehind`.
	 */
	HoldsAPlace,
	/** Where the user will come up again, for as long as it is held under the floor. It is moved with the aim. */
	Under,
	// AND WHAT WAR'S WARHAMMER AND GREATAXE NEEDED, 2026-12-23.
	/** Round the user as far as a shout reaches that makes enemies come, or that helps allies. One that goes out as a cone is `LineAhead`, as long as that. */
	Shout,
	/** While a shot is made ready, from the press until it leaves (`Place.Seconds`): at the user, toward where it goes. FOR ONE THAT DOES NOT FLY and
	 *  strikes after a delay, where it will strike. */
	Readies,
	/** On the body of a leap that ploughs through the floor, until it lands. */
	Ploughs,
	/** Along the whole way of such a leap, once, as it sets off: `Seconds` is how long it takes. */
	Ploughed,
	/** On an enemy in heavy armor that a blow struck, away from the user. `Strength` is how much of the blow it took for others. */
	OnHeavyArmour,
	/** From where a thrown weapon was in the air to the user, as a skill calls it back into the hand. */
	Recalled,
	/** Where a shot turns to come back. */
	TurnsBack,
	/** On that shot until it is back, in place of `Flight`. */
	FlightBack,
	/** Under an enemy that a blow reached through the floor, beyond its own reach. The way there is `LineAhead`. */
	FromBelow,
	// AND WHAT WAR'S AXE AND FIST NEEDED, 2026-12-24.
	/** Where an enemy bursts that the skill's own blow killed, as far as that reaches others (`UCataclysmWoundBurst::GoreFromDying`). */
	Gore,
	/** Where something the skill sent into a wall struck it, back the way it came: an enemy it knocked away, or the user who charged. */
	AtTheWall,
	/** On the user, as its buff turns a stagger aside. */
	TurnedAside,
	/** Where a shot that skips along the ground comes down, as far as it strikes there. */
	Skips,
	/** At the feet of an enemy the skill knocked away, from where it stood toward where it stands now, for as long as it is seen to slide there. */
	Pushed,
	/** Under the foot that a running charge has just set down. */
	Stride,
	// AND WHAT WAR'S DAGGER AND WHIP NEEDED, 2026-12-24.
	/** Where a trap or a gadget strikes for a skill that shows that itself, in place of the sign all devices share: a wire that whips in, a pot of knives. One
	 *  drawn as long as its way goes from the device to EACH enemy struck; any other stands at the device, turned as that is. */
	AtTheDevice,
	/** From where the user stood to what the weapon hooked, for a blink in which the body is seen to swing round that (`UCataclysmMovementSkill::SwingRound`). */
	Swung,
	/** From where a blade broke off a spinning weapon to an enemy the skill struck beyond its own reach. */
	ReachesOut,
	/** At the hole a trap's pot leaves as it hops over to the enemy it strikes round, facing that one. How full: 1 when there is one, 0 when it goes straight up. */
	HopsOut,
	/** On the user, as what its aura ate where an enemy died has run under the floor to it (Feeding Dark). */
	Fed,
	// AND WHAT DEATH'S SPEAR AND CROSSBOW NEEDED, 2026-12-25.
	/** Behind the user, as far as the back of a swing reaches that a row adds (`StrikeRearMetresStat`). */
	Behind,
	/** On the user's body for the seconds after a buff in which a row has it hold its weapon short (`UCataclysmSelfBuffSkill::SlideTheGripBack`). */
	ShortGrip,
	/** From an enemy that a shot struck to the user, as the row pays Fervour for that one: not for those beyond its cap. */
	PaysFervour,
	/** As a volley looses one of its shots, from where it is cast: `HowMany` it began with, and `Strength` is the share of those still to come. */
	Loosed,
	/** On an enemy as a coffin nail is driven into it, toward where that came from. HOW MANY IT CARRIES is asked of `UCataclysmCoffinNails`. */
	Nailed,
	// AND WHAT A BUFF SHOWS ON ITS USER, 2026-12-30.
	/**
	 * On the user of a buff, as an attack of its lands while the buff lasts: at each blow the buff asks for (Slipstream: from behind), or once for each
	 * attack when it asks for none (Combat Stance). ONLY FOR A SKILL WHOSE APPROVED LINE SAYS SO. Until 2026-12-30 this was `Hit`, so a buff whose `Hit`
	 * is meant for the enemies its traps, its echo or its crows strike drew that at its user's head with every attack (Death by a Thousand Cuts, War
	 * Shout, Carrion Crows).
	 */
	AsItLands,
	// AND WHAT THE SECOND ROUND OF WAR'S SPEAR NEEDED, 2026-12-30.
	/** On an enemy in the moment a charge's spear catches it and runs on with it, away from the runner (Cavalry Charge). */
	Speared,
	/**
	 * Along the way of a bolt that one of the skill's machines shoots, from where it lay to where it is aimed, as it leaves. `Seconds` is how long the
	 * bolt needs for that way. Asked by `UCataclysmMinionBodyComponent::Throws`.
	 */
	BoltFlies,
	// AND WHAT ITS THIRD ROUND NEEDED, 2026-12-30. All four are asked by the skill's own looks (`CataclysmWarSpearLooks.cpp`) and by nothing else.
	/** Along the way of a blow that struck nobody, the frame after its `Way`: what is seen only when no enemy is in it (a thrust's jet of dust). */
	StruckNobody,
	/** On an enemy without heavy armor as a blow goes into it, away from whoever struck: what armor would have stopped (a thrust's blood). */
	IntoFlesh,
	/** Round a trap whose waiting stakes all come out whole as it goes off: as far as they stand, turned as they stand (an Impaler that grew). */
	StakesBreakOut,
	/** Along the way a machine is dragged over the floor to its player, from where it stood, as its rope goes taut (Iron Fortress). `Dragged` is an enemy's. */
	MachineDragged,
	// AND WHAT THE SKILL ENCHANTMENTS OF THE VOID'S STAFF NEEDED, 2027-01-01.
	/** Behind ground that follows its user's aim, from where its middle was to where it is by now, each time it has come `DrawnEveryCm` farther
	 *  (`ACataclysmGroundZone::FollowTheAimAt`). */
	Follows,
	/** At each of two places whose enemies change places, toward the other one, as far as it takes them from there (Fold Space). */
	ChangesPlaces,
	/** On the user, each time one more throw is held back until the key comes up, and once more as none is: `HowMany` are held now (Shard Rain). */
	Gathers,
	// AND WHAT THE VOID'S GREATSWORD NEEDED, 2027-01-01.
	/** On the user's body for as long as a leap is in the air that is no ordinary one: it flies as something else (Fall Inward). */
	InTheAir,
	/** Where a shot has stopped that hangs there before it bursts, for `Seconds`: `RadiusCm` is as far as it draws (Dark Star). */
	Hangs,
	/** On the user as what is left in a buff's store strikes everybody within `RadiusCm`, at its end (Swallowed Light). */
	StoreBursts,
	/** Where an enemy's shot is as a buff swallows it (Swallowed Light). */
	Swallows,
	/** On the user while a skill is ready again that would not be by now, for `Seconds`: as long as it would have waited (Fall Inward). */
	ReadyAgain,
	// AND WHAT THE VOID'S DAGGER NEEDED, 2027-01-01 (`CataclysmVoidDaggerLook.h`).
	/** On an enemy hit while every hit lands a second time later, from the user: `Seconds` until it does (Hollow Edge). */
	WoundShuts,
	/** On the enemy that second hit strikes, as it does, from the user. `bByItself` when it went over to this one from a dead one, whose place is `StruckFrom`. */
	OpensAgain,
	/** On each enemy a stab also cuts from afar, from the user (Absent Cut). */
	AlsoCut,
	/** From where the user stood into the enemy it steps inside of, which is `Body`, for `Seconds` at most. `bByItself` for a step on from a dead one (Under Its Skin). */
	GoesInside,
	/** On the enemy it comes out of, as far as that strikes round it. `bByItself` for one it had stepped on into, which strikes nobody else. */
	ComesOutside,
	/** On the enemy it is inside of, toward where the user makes that go, for as long as it does. */
	Steers,
	/** On the enemy the user has changed places with, for as long as they may change back (Trade Places). */
	StillTrades,
	/** On the one that others were made to attack, for `Seconds`. */
	SetsOnIt,
};

/** Which of the skill's own figures an effect is drawn as large as. */
enum class ECataclysmVisualSize : uint8
{
	/** The radius the skill strikes in, from the middle to the edge. */
	Radius,
	/** The length of the line it is drawn along. */
	Length,
	/** The height of the body it is drawn on. */
	Body,
};

/** One effect of one skill. The rows are in `CataclysmSkillVisuals<type>.cpp`, one file for each damage type. */
struct FCataclysmSkillVisual
{
	/** The row of `game/Data/WeaponSkills.csv`. */
	const TCHAR* SkillRow;
	ECataclysmVisualMoment Moment;
	/** The effect's asset path. */
	const TCHAR* Path;
	ECataclysmVisualSize Size;
	/** How large the effect is at scale one, measured as `Size` says, in centimetres. */
	float MadeSizeCm;
	/** How many of it may play at once, over every user. The oldest ends when one more begins. */
	int32 MostAtOnce;
	/**
	 * FOR ONE THAT STAYS ON A STRUCK ENEMY AS THE SIGN OF ONE CONDITION: that condition's tag, and it ends as soon as the enemy carries that no
	 * more, whatever else the skill has left on it. Null for one that stays as long as anything the skill leaves.
	 */
	const TCHAR* KeptByTag = nullptr;
	/** FOR ONE SIZED BY A BODY that lies or stands on the floor round it: a ring of flame at its feet. */
	bool bOnTheFloor = false;
	/** IT STANDS BETWEEN THE BODY AND THE CAMERA (`FCataclysmSkillVisuals::BeforeTheBody`) and stays there, as large on the screen whatever it struck. What it
	 *  lays on the floor lies under that place. FOR `Play` ALONE. */
	bool bBeforeTheBody = false;

	/**
	 * WHAT LIES OR STANDS ON THE FLOOR ROUND A BODY KEEPS ITS DIRECTION WHEN THE BODY TURNS. Only what is fastened to the body itself turns with it:
	 * a glow, coils round the arms, a wedge before a charge. The owner on Conflagration's ring, 2026-12-24: "it spins with you when you turn which
	 * is super annoying". What is sized by a radius always lies on the floor.
	 */
	bool KeepsItsDirection() const { return bOnTheFloor || Size == ECataclysmVisualSize::Radius; }
};

/** Where one moment of a use happens, and the figures its effects are sized by. All in centimetres. */
struct FCataclysmVisualPlace
{
	/** Where it is drawn, or where the line begins. */
	FVector At = FVector::ZeroVector;
	/** What it faces, and where the line ends. The same as `At` when it faces nothing. */
	FVector Toward = FVector::ZeroVector;
	float RadiusCm = 0.0f;
	/** The body it is drawn on, or null. For the `Way` of a strike at one enemy, that enemy. */
	const AActor* Body = nullptr;
	/** Whether the weapon came from the user's left. An effect that crosses the front is made for one that comes from the right. */
	bool bFromTheLeft = false;
	/** Whether the left hand struck: left and right change places, and what rose still rises. */
	bool bMirrored = false;
	/** For what is sized by a body: a blow that does several times its damage is drawn larger. */
	float TimesAsLarge = 1.0f;
	/** Whether a trap or a gadget cast it. Many of those may strike in one frame, each with a line of its own. */
	bool bFromADevice = false;
	/** Whether a clone, a shadow or a figure makes this use, from a place of its own: the user's own body does nothing, so nothing is drawn on it. */
	bool bFromACopy = false;
	/** Whether it is the second blow of ONE use that a row made twice, and not the blow of the next press (`UCataclysmSkillTemplate::bRepeatsTheUse`). */
	bool bLaterBlow = false;
	/** For what `Rises`: whether nobody pressed for it, such as a minion that comes back after its death. The user's hands do nothing then. */
	bool bByItself = false;
	/** For a `Hit`: whether a row makes the blow tear something out of the enemy (Rip Away: an eye). For `Eaten`: whether it was nearly dead before the blow. */
	bool bTearsSomethingOut = false;
	/** For the `Cast` of a strike, and for `Readies`: how long until its blow falls or its shot leaves. For a `Wave`: how long it travels. For what belongs to one skill's curse
	 *  (`BeginWound`): how long that curse lasts. */
	float Seconds = 0.0f;
	/** For a `Wound`: how long this use's own named effects last, nought for none. IT ENDS NOTHING BY ITSELF, unlike the seconds above. */
	float LaidSeconds = 0.0f;
	/**
	 * HOW FULL WHAT THE EFFECT SHOWS IS, from 0 to 1: a store, a count of kills or of blows taken, how often a shot has glanced. An effect
	 * that asks for it reads `User.Strength`; every other is drawn the same. 1 where nobody counts anything.
	 */
	float Strength = 1.0f;
	/** For a `Loosed`: how many shots its volley began with. For a `Gathers`: how many are held back now. */
	int32 HowMany = 0;
	/** For a `Gathers`: whether those that are held are let go NOW, and every shot that begins until the next `Gathers` is one of them. A copy of the same skill
	 *  that is loosed while they are held is not. */
	bool bLetsGo = false;
	/** FOR A `Readies` AND AN `Arrive` WHOSE ROW DRAGS EVERYBODY THERE FIRST (Crush): while it is made ready `RadiusCm` is as far as it drags, and what closes over
	 *  them closes only once they are there, after the blow. */
	bool bDragsFirst = false;
	/** FOR THOSE TWO, WHERE IT STRIKES ALL OF THE USER'S OWN GROUND IT LANDS IN (Crush in Gravity Well): `At` is that ground's middle and `RadiusCm` as wide as it is. */
	bool bInOwnGround = false;
	/**
	 * FOR WHAT IS DRAWN ON A STRUCK BODY: where the blow came from, when whoever draws it knows: the user, the trap or the gadget, the copy, or where the
	 * shot flew from. A `Hit` is then put on the skin of that side (`FCataclysmSeenBody::SkinToward`), and one on a body that slides TOWARD there goes
	 * with it (`FCataclysmSkillVisuals::WhatItGoesAlongWith`). Without it the hit is in the body's middle, as every hit was until 2026-12-30.
	 */
	TOptional<FVector> StruckFrom;
	/** FOR WHAT HOLDS A PLACE AFTER A SWING: how many degrees of the circle round `At` it is (Erasure's cut). */
	float Degrees = 0.0f;
	/** FOR THE `Arrive` OF A SHOT WHOSE BURST DRAGS TO ITS OWN MIDDLE and not toward the user (Dark Star). */
	bool bDragsToItself = false;
	/** FOR THE `Arrive` AND EACH `Dragged` OF A BLINK THAT A ROW MAKES DRAG TO WHERE IT ARRIVES, not to where it left (Vanishing Point). */
	bool bDragsToItsArrival = false;
};

/**
 * LOOKS THAT ARE NO PARTICLE EFFECT: actors made of models, such as the Void's forms and Death's signs. Each kind is one of these, and a
 * skill's moment is asked of it beside the rows of the table: it counts as a look of the skill's own, its files are loaded ahead, and it
 * lasts and ends as an effect does. The kinds are listed in `CataclysmSkillOtherLooks.cpp`. No member but the last may be null.
 */
struct FCataclysmOtherLook
{
	/** Whether it shows something of this skill at this moment, or at any when none is given. */
	bool (*Has)(FName SkillRow, TOptional<ECataclysmVisualMoment> Moment);
	/** The files it shows this skill with. The skill draws nothing of its own until each is here. */
	TArray<FString> (*FilesOf)(FName SkillRow);
	/** Shows it once. It goes by itself. */
	void (*Play)(const AActor& User, FName SkillRow, ECataclysmVisualMoment Moment, FName DamageType, const FCataclysmVisualPlace& Place);
	/** Shows it until `End`, on `On` or, when that is null, at the place. Null when it could not. */
	AActor* (*Begin)(const AActor& User, FName SkillRow, ECataclysmVisualMoment Moment, FName DamageType, const FCataclysmVisualPlace& Place,
					 USceneComponent* On);
	/** Ends one of its own as it ends by itself, and answers false for an actor of another kind. MAY BE ASKED TWICE for one that is ending. */
	bool (*End)(AActor& Shown);
	/**
	 * Shows one of its own as full as this, from 0 to 1 (`FCataclysmVisualPlace::Strength`), and leaves an actor of another kind alone. MAY BE
	 * NULL, for a kind that looks the same however full it is.
	 */
	void (*SetStrength)(AActor& Shown, float Strength) = nullptr;
	/**
	 * Whether one is ended when its reach changes, for its skill to begin it anew as large as it is by then (`FCataclysmSkillVisuals::Resize`).
	 * For a ring of models: made larger as a whole, its models would leave the floor and grow with it.
	 */
	bool bBeginsAnewToResize = false;

	/** Every kind there is. */
	static TConstArrayView<const FCataclysmOtherLook*> All();
};

/**
 * THE EFFECTS A SKILL HAS OF ITS OWN, in place of the burst and the swing every skill draws. Begun 2026-12-22 with the
 * Demonic Dagger's five as a sample.
 *
 * ALL OR NOTHING FOR ONE SKILL. A skill draws these only when every effect its rows name loads; until then it draws what
 * it drew before (`UCataclysmCastEffect`,
 * `UCataclysmStrikeEffect`), and so does every skill with no row here.
 *
 * EVERY ONE IS OUR OWN since 2026-12-23, made by `tools/generate_skill_effects.py`. An effect of a bought pack may be named
 * here too, but then it is played as it is: its licence allows nobody to open or change one.
 */
struct CATACLYSM_API FCataclysmSkillVisuals
{
	/** What the rows of the looks any trap or gadget has are under, after the damage type: `Demonic_Device`. Alone, how a body sets one down. */
	static const TCHAR* const Device;

	/** What the rows of the sweep any widened strike has are under, after the damage type: `Demonic_AnyStrike`. */
	static const TCHAR* const AnyStrike;

	/** The name one of those two has for a damage type. EACH TYPE HAS ITS OWN, so that a trap that holds a Death skill shows no fire. */
	static FName ForType(const TCHAR* Common, FName DamageType);

	/** Draws one of a device's, of this damage type or of the user's own. Nothing until its effects are loaded, or for a type with none. */
	static void PlayForADevice(const AActor* User, ECataclysmVisualMoment Moment, const FVector& At, const FVector& Toward,
							   float RadiusCm = 0.0f, float TimesAsLarge = 1.0f, const AActor* Body = nullptr,
							   FName DamageType = NAME_None);

	/**
	 * Draws one that any strike may bring about (`AnyStrike`), of this damage type or of the user's own. With `Body`, on that body.
	 * @return whether the type has a look for it; when not, what was drawn before goes on being drawn
	 */
	static bool PlayForAnyStrike(const AActor* User, ECataclysmVisualMoment Moment, const FVector& At, const FVector& Toward,
								 float RadiusCm = 0.0f, const AActor* Body = nullptr, FName DamageType = NAME_None);

	/** Whether it would. */
	static bool HasForAnyStrike(const AActor* User, ECataclysmVisualMoment Moment, FName DamageType = NAME_None);

	/** This damage type, or for none the user's own; a player has the type of the weapon in its hand. */
	static FName TypeOrOf(const AActor* User, FName DamageType);

	/** Whether a skill has a look for this moment, and that is shown when it is asked for. */
	static bool HasFor(FName SkillRow, ECataclysmVisualMoment Moment);

	/** Every row of the table. */
	static TConstArrayView<FCataclysmSkillVisual> Table();

	/** Whether this skill draws effects of its own: it has rows, and each one's effect loads. */
	static bool HasOwn(FName SkillRow);

	/** The files everything these skills show is in: effects, movements, and the materials for a body, and what a trap, a gadget and a
	 *  widened strike of their damage types show. Each once. */
	static TArray<FString> FilesOf(TConstArrayView<FName> Asked);

	/**
	 * What any weapon's fight may need: the shared effects, the models that fly, the enemies' marked ground, every weapon's
	 * own model, and four tables. The tables are here because each was read from the disk in the middle of a fight, the
	 * drops' and the gold's at the first death (up to 0.07 seconds, measured 2026-12-22).
	 */
	static TArray<FString> FilesForAnyWeapon();

	/**
	 * Loads both. Asked when a weapon comes into the hand, because a use never waits for its picture
	 * (`FCataclysmReadyAssets`). `bWait` as there.
	 */
	static void LoadAhead(TConstArrayView<FName> SkillRows, bool bWait);

	/**
	 * How many of the oldest of an effect end so that one more may begin, given the frames in which those playing began, oldest first.
	 * `INDEX_NONE` WHEN ONE OF THOSE BEGAN IN THIS FRAME: then the new one does not begin, because a blow draws the nearest it struck first
	 * and a farther one must not take a nearer one's place.
	 */
	static int32 HowManyToEnd(TConstArrayView<uint64> BeganInFrame, int32 MostAtOnce, uint64 ThisFrame);

	/** How many of a skill's looks of a moment are seen at once, the fewest of its rows. No limit for one that has none. */
	static int32 MostAtOnce(FName SkillRow, ECataclysmVisualMoment Moment);

	/** Whether one of a skill's looks of a moment is drawn as long as the way from where it begins to where it goes. */
	static bool IsALine(FName SkillRow, ECataclysmVisualMoment Moment);

	/** Whether one of a skill's looks of a moment is drawn as wide as the skill strikes, so that it shows more than one spot. */
	static bool IsAsWideAsItStrikes(FName SkillRow, ECataclysmVisualMoment Moment);

	/** Whether a skill's look for `Arrive` is the end of the shot itself (`bBeforeTheBody`: the Void Staff's ball). It is shown once for every shot, whomever
	 *  that struck, and nothing for `Hit` shows it. */
	static bool EndsWithItsShot(FName SkillRow);

	/** How many times its made size an effect is drawn, 1 when the place gives no figure for it. */
	static float ScaleFor(const FCataclysmSkillVisual& Visual, const FCataclysmVisualPlace& Place);

	/** A place before a body, on the straight line from where it was struck to the camera, so that it covers the same spot of the screen. */
	struct FBeforeABody
	{
		FVector At = FVector::ZeroVector;
		/** How much of the way to the camera is left. What is drawn so many times as large as it would be at the struck place is as large on the screen. */
		float Share = 1.0f;
	};
	/** So far outside the body, never nearer to the struck place than this, and never more than this share of the way, or it would come at the player. */
	static constexpr double BeforeItsSurfaceCm = 40.0;
	static constexpr double BeforeTheStruckPlaceCm = 90.0;
	static constexpr double MostOfTheWay = 1.0 / 3.0;

	/**
	 * WHERE A FLASH STANDS THAT THE STRUCK BODY MAY NOT HIDE. The camera looks down at sixty degrees, so a step beside a body is still inside it or behind
	 * its shoulder. The body is an upright cylinder about `Middle`, and the line leaves it through its side or its top, whichever comes first. A CAMERA SO NEAR
	 * A VERY LARGE BODY that a third of the way is still inside it wins over the body.
	 */
	static FBeforeABody BeforeABody(const FVector& Camera, const FVector& Struck, const FVector& Middle, double RadiusCm, double HalfHeightCm);

	/** The same for the game's camera, or its usual place when there is none, before the body that is SEEN (`FCataclysmSeenBody`), alive or dead. `Struck` is
	 *  against the capsule, as `FCataclysmVisualPlace::At` is asked. Without a body, as before one of a man's size. */
	static FBeforeABody BeforeTheBody(const UWorld& World, const FVector& Struck, const AActor* Body);

	/**
	 * THE FLASH OF A BLOW IS NEVER DRAWN SMALLER THAN THIS, in cm, on a body that states its height: the height of an Imp's capsule, at which the owner
	 * saw and approved these flashes ("these look fantastic", 2026-12-21; "Looks right now", 2026-12-23). NOT MULTIPLIED BY THE RANK. The coordinating
	 * session's rule of 2026-12-30: the place of a hit was the fault, and not its size.
	 */
	static constexpr float FlashNeverSmallerThanCm = 176.0f;

	/** Whether what is drawn on a body at this moment flashes as a blow lands, and is gone: all of `IsDrawnOnTheBody` but the mark that festers. */
	static bool FlashesAtABlow(ECataclysmVisualMoment Moment);

	/**
	 * How large an effect sized by a body is drawn on this one, in cm, before `TimesAsLarge`. As high as the body that is SEEN at its rank's size, and
	 * its capsule's height for one that states none. A FLASH OF A BLOW on a body that states its height is never smaller than
	 * `FlashNeverSmallerThanCm`; WHAT STAYS ON A BODY (a wound, what burns, a mark) has the body's own size.
	 */
	static float SizeOnABodyCm(ECataclysmVisualMoment Moment, const AActor& Body);

	/** Which way an effect is turned: toward what the place faces, or as the user stands when it faces nothing. */
	static FRotator FacingFor(const FCataclysmVisualPlace& Place, float UserYaw);

	/**
	 * Draws a skill's effects of one moment. Nothing when `HasOwn` is false, and no line shorter than `ShortestLineCm`. `Moment` must not be `While`, which
	 * `BeginLasting` draws.
	 */
	static void Play(const AActor* User, FName SkillRow, ECataclysmVisualMoment Moment, FName DamageType,
					 const FCataclysmVisualPlace& Place);

	/** Whether what `Play` draws at this moment moves on with `FCataclysmVisualPlace::Body`. All else stays where it happened. */
	static bool GoesAlongWithTheBody(ECataclysmVisualMoment Moment);

	/**
	 * Whether what `Play` draws at this moment is drawn ON `FCataclysmVisualPlace::Body`, at `At`: a blow, a mark, a nail. WHOEVER ASKS GIVES `At` AGAINST
	 * THE CAPSULE'S MIDDLE, as `FCataclysmBodySlide::SeenAt` and `AActor::GetActorLocation` are, and `Play` puts it on the body that is seen.
	 */
	static bool IsDrawnOnTheBody(ECataclysmVisualMoment Moment);

	/**
	 * The place of such a moment on the body that is SEEN: as much lower as a low body stands in its capsule, as much higher as one flies
	 * (`FCataclysmSeenBody`). What it faces keeps its direction when that is one from the same point. UNCHANGED for every other moment, without a body,
	 * and on a body that states no height and does not fly. `Play` asks this itself; nobody else needs to.
	 */
	static FCataclysmVisualPlace OnTheSeenBody(ECataclysmVisualMoment Moment, const FCataclysmVisualPlace& Place);

	/** A `Hit` of such a place on the skin of the side its blow came from, for a place that says where that is. FOR THE EFFECTS: a look of models gets the place as it was asked. */
	static FCataclysmVisualPlace OnItsSkin(ECataclysmVisualMoment Moment, const FCataclysmVisualPlace& OnTheSeen);

	/** What a place faces is a direction from that place, and moves with it, when it is no farther from it than this. Whoever gives one gives 100 cm. */
	static constexpr double FacesFromWithinCm = 150.0;

	/**
	 * WHAT AN EFFECT OF THIS MOMENT HANGS ON, or null for one that stays where it happened. The part that goes with the body as it is SEEN
	 * (`FCataclysmBodySlide::HangsOn`), with two exceptions on a body that slides: the dust of a push hangs there always, and A BLOW THAT PUSHED THE BODY
	 * AWAY STAYS WHERE IT LANDED, on the body's root, so the body slides out of its burst. A BLOW THAT PULLS IT (`IsPulledNotPushed`) goes with the
	 * sliding body: Snare Line's flash stood where the enemy had been, and its drops fell on empty floor, 0.55 s later. Without
	 * `FCataclysmVisualPlace::StruckFrom` nobody can tell the two apart, and it stays where it landed, as before 2026-12-30.
	 */
	static USceneComponent* WhatItGoesAlongWith(ECataclysmVisualMoment Moment, const FCataclysmVisualPlace& Place);

	/**
	 * Whether this body slides now, and not AWAY from `From`: something has pulled it, toward where the blow came from or to another place, and its
	 * drawn body is still on the way. A blow knocks back away from where it came from, and nothing else slides a body that way.
	 */
	static bool IsPulledNotPushed(const AActor& Body, const FVector& From);

	/** How long until such a body is seen where the rules have it, or nought for one that is not pulled: what follows the blow (drops, a tear) opens then. */
	static float SecondsUntilAPulledBodyIsThere(const AActor& Body, const FVector& From);

	/**
	 * Puts a skill's `While` effects on the user's body. The caller ends them with `EndLasting`. On `On` instead when it is given, at its
	 * `Socket` or at `Offset` in its own space, and then upright and in its own size however that part is turned and scaled.
	 */
	static TArray<TWeakObjectPtr<UObject>> BeginLasting(
		AActor* User, FName SkillRow, FName DamageType, ECataclysmVisualMoment Moment = ECataclysmVisualMoment::While,
		USceneComponent* On = nullptr, FName Socket = NAME_None, const FVector& Offset = FVector::ZeroVector, float RadiusCm = 0.0f,
		bool bFromADevice = false, float Strength = 1.0f, float Seconds = 0.0f);

	/**
	 * The same on the user's body, for one whose strength follows what its skill holds, counts or has walked: `Strength` is what its first
	 * picture shows, and `SetStrength` every later one. Without it such a look begins at its strongest and falls (Inexorable's wall, 2026-12-23).
	 * `Seconds` is how long the skill lasts, for a look that shows the time run out (Battle Rage's strip).
	 */
	static TArray<TWeakObjectPtr<UObject>> BeginLasting(AActor* User, FName SkillRow, FName DamageType, ECataclysmVisualMoment Moment, float Strength,
														  float Seconds = 0.0f)
	{
		return BeginLasting(User, SkillRow, DamageType, Moment, static_cast<USceneComponent*>(nullptr), NAME_None, FVector::ZeroVector, 0.0f, false, Strength, Seconds);
	}

	/** The fire on the user's weapon and shoulders, for a skill whose rows name one. */
	static TArray<TWeakObjectPtr<UObject>> BeginOnWeaponAndShoulders(AActor* User, FName SkillRow, FName DamageType, float Strength = 1.0f);

	/** Puts a skill's `Flight` effects on `Shot`, and takes off the ones every shot is drawn with. Nothing for a skill without.
	 *  As wide as it strikes to each side, for one that is sized by a radius. A shot whose own may not begin keeps the usual ones. */
	static TArray<TWeakObjectPtr<UObject>> BeginFlight(AActor* User, AActor& Shot, FName SkillRow, FName DamageType,
														   float StrikesToEachSideCm = 0.0f, bool bFromADevice = false, float Strength = 1.0f);

	/**
	 * Puts a skill's `Wound` effects on an enemy, one of each, or those of another moment, and takes each off once the enemy carries none
	 * of `KeptBy` any more. With none given, once it no longer burns.
	 *
	 * `AtMostSeconds` IS FOR WHAT BELONGS TO ONE SKILL (a hex's letter, a brand): it ends then, though something else's curse of the same kind
	 * stands on. A new use begins it anew. NONE FOR A SIGN OF A CONDITION, which stays while the enemy carries that, whoever laid it.
	 * `LaidSeconds` only tells a look made of models how long the use's own effects last (`FCataclysmVisualPlace::LaidSeconds`).
	 * The last three are the place's own.
	 */
	static TArray<TWeakObjectPtr<UObject>> BeginWound(const AActor& User, AActor& Struck, FName SkillRow, FName DamageType,
													  const FVector& StruckFrom, TConstArrayView<FGameplayTag> KeptBy = {},
													  ECataclysmVisualMoment Moment = ECataclysmVisualMoment::Wound,
													  float AtMostSeconds = 0.0f, float LaidSeconds = 0.0f, bool bFromADevice = false,
													  bool bLaterBlow = false, float Strength = 1.0f);
	/** REFUSED BY THE COMPILER: a yes or no where the seconds belong, which it would otherwise take as one second or none and say nothing. */
	static TArray<TWeakObjectPtr<UObject>> BeginWound(const AActor& User, AActor& Struck, FName SkillRow, FName DamageType,
													  const FVector& StruckFrom, TConstArrayView<FGameplayTag> KeptBy,
													  ECataclysmVisualMoment Moment, bool, bool = false) = delete;

	/**
	 * Puts a skill's `HeldLine` effects from the first of these to the last, and takes them off once the first carries none of `KeptBy` any
	 * more: whoever of a line dies frees all of it. Nothing for fewer than two.
	 */
	static void BeginHeldLine(const AActor& User, TConstArrayView<AActor*> Line, FName SkillRow, FName DamageType,
							  TConstArrayView<FGameplayTag> KeptBy);

	/**
	 * Shows that this enemy has been driven mad, in the look its maddener's damage type has for that, until the madness ends. `SkillRow` is the
	 * skill that did it, or none when it was a hit of the weapon's.
	 */
	static void BeginOnTheMad(const AActor& By, AActor& Mad, FName SkillRow);

	/**
	 * Shows that this creature belongs to the player now, from its take or its return with a saved game until its death or its release: the look
	 * of the skill that took it, or the one its commander's damage type has. No type has one yet, so A CREATURE NO SKILL TOOK (Dominion) SHOWS
	 * NOTHING. ASKED AGAIN AS OFTEN AS ONE LIKES: nothing happens while it shows, nor while as many show it as may at once.
	 */
	static void BeginOnTheCommanded(const AActor& Commander, ACataclysmEnemyCharacter& Taken);

	/** What is sized by a line has none to follow when it begins and ends in one place: a sword called back on the spot. */
	static constexpr float ShortestLineCm = 30.0f;

	/** Draws the user's store being spent on this enemy (`Spent`), larger the more of what it may hold was spent. */
	static void PlaySpent(const AActor& User, const AActor& Struck, FName SkillRow, FName DamageType, float ShareOfWhatItHolds);

	/** How large that is, times its made size: a store that was nearly empty is seen, and a full one is more than twice as large. */
	static float SpentTimesAsLarge(float ShareOfWhatItHolds);

	/** Puts a skill's effects of a moment at a place. They go on until the caller ends them with `EndLasting`. */
	static TArray<TWeakObjectPtr<UObject>> BeginStanding(const AActor& User, FName SkillRow, FName DamageType,
																	ECataclysmVisualMoment Moment, const FCataclysmVisualPlace& Place);

	/** The same at a point, `RadiusCm` wide and facing as the user does. */
	static TArray<TWeakObjectPtr<UObject>> BeginStanding(const AActor& User, FName SkillRow, FName DamageType,
																	ECataclysmVisualMoment Moment, const FVector& At, float RadiusCm);

	/**
	 * Shows looks that last as full as this from now on, from 0 to 1 (`FCataclysmVisualPlace::Strength`). Asked by the skill each time what it
	 * counts changes. It costs one figure for each look, so a blow may ask it.
	 */
	static void SetStrength(const TArray<TWeakObjectPtr<UObject>>& Lasting, float Strength);

	/** How full a count without a highest figure is: half at `Half`, and never quite 1. */
	static float StrengthOfACount(int32 Count, int32 Half);

	/** What a shot that has glanced `Bounces` times shows its blow as: larger with each up to the fourth, and as strong. Below nought: one that
	 * cannot glance, whose blow is as large as it is made and as strong as it gets. */
	static float BounceTimesAsLarge(int32 Bounces);
	static float BounceStrength(int32 Bounces);

	/** Whether any of what `BeginLasting` was asked for is there: with too many of one kind at once it begins none. In a test, always. */
	static bool AnyBegan(const TArray<TWeakObjectPtr<UObject>>& Lasting);

	/** Lets each fade out, and empties the list: an effect's component, or the actor of an `FCataclysmOtherLook`. */
	static void EndLasting(TArray<TWeakObjectPtr<UObject>>& Lasting);

	/**
	 * Whether any of these is still seen: none is when none could begin, or when the last was ended to make room for a newer one. WHAT A TEST
	 * ASKS FOR IS NEVER MADE, so it counts as seen, unless the test brought looks of its own (`InPlaceOfTheOtherLooks`).
	 */
	static bool IsAnySeen(const TArray<TWeakObjectPtr<UObject>>& Lasting);

	/** What keeps one of these on an enemy: its own condition when its row names one, else `KeptBy`. */
	static TArray<FGameplayTag> WhatKeeps(const FCataclysmSkillVisual& Visual, TConstArrayView<FGameplayTag> KeptBy);

	/** What `BeginWound` gave a latest end ends this many seconds from now instead: the same was laid again. Nothing for what has none. */
	static void KeepFor(const TArray<TWeakObjectPtr<UObject>>& Lasting, float Seconds);

	/** The marks with a latest end that this skill of `User`'s has on `Struck` last so many seconds longer, because the curse they are of does. */
	static void LengthenMarks(const AActor& User, const AActor& Struck, FName SkillRow, float Seconds);

	/** Draws looks that last this many times as large as they are now. */
	static void Resize(const TArray<TWeakObjectPtr<UObject>>& Lasting, float Times);

	/** Puts looks that stand at a place (`BeginStanding`) at another one. Nothing opens again, so it may be asked every frame. */
	static void MoveStanding(const TArray<TWeakObjectPtr<UObject>>& Lasting, const FVector& At);

	/** Whether one more of a skill's looks of a moment may begin without ending an older one. */
	static bool HasRoomFor(FName SkillRow, ECataclysmVisualMoment Moment);

	/** One effect asked for. Kept for tests: the harness has no rendering device, so none is ever made there. */
	struct FAsked
	{
		FName SkillRow;
		ECataclysmVisualMoment Moment = ECataclysmVisualMoment::Leave;
		/** Null for a look that is no effect (`FCataclysmOtherLook`). */
		const TCHAR* Path = nullptr;
		FVector At = FVector::ZeroVector;
		FVector Toward = FVector::ZeroVector;
		float Scale = 1.0f;
		/** What the scale is counted by, and that times the size at scale one: how large it is drawn, in centimetres. */
		ECataclysmVisualSize Size = ECataclysmVisualSize::Radius;
		float DrawnCm = 0.0f;
		/** Which way the effect was turned. */
		float Yaw = 0.0f;
		FName DamageType;
		/** Half a turn about the way it points when the weapon came from the left. */
		float Roll = 0.0f;
		bool bMirrored = false;
		/** As the place gave them. */
		TWeakObjectPtr<const AActor> Body;
		float Seconds = 0.0f;
		float Strength = 1.0f;
		bool bFromACopy = false;
		float LaidSeconds = 0.0f;
		bool bTearsSomethingOut = false;
	};

	/**
	 * FOR TESTS ONLY. While one of these lives, every effect counts as loaded or as missing, as it was told, whatever
	 * is on disk, and `Asked` collects what was asked for.
	 */
	struct CATACLYSM_API FScopedTestAnswer
	{
		explicit FScopedTestAnswer(bool bEveryEffectLoads);
		~FScopedTestAnswer();
		TArray<FAsked> Asked;
		/** What `SetStrength` was asked for, in order. */
		TArray<float> Strengths;
		/** The table for as long as it lives, when it holds anything: for a kind of skill none of whose looks is made yet. */
		TArray<FCataclysmSkillVisual> InPlaceOfTheTable;
		/** The other kinds of look for as long as it lives, when it holds any. ONLY THESE ARE MADE while it lives; the game's are noted alone. */
		TArray<const FCataclysmOtherLook*> InPlaceOfTheOtherLooks;
		/** Both ends of every line that was moved (`FCataclysmLineBetween::Follow`), in order. */
		TArray<TPair<FVector, FVector>> Followed;
		/** As if as many of everything were seen as may be at once. */
		bool bNoRoom = false;
		/** Whether `BeginLasting` and `BeginWound` hang an empty component where they would hang an effect: no test has a renderer, and without one there are no effects. */
		bool bHangsStandIns = false;
		/** Those, each with the row it stands for. */
		TArray<TPair<const FCataclysmSkillVisual*, TWeakObjectPtr<USceneComponent>>> StandIns;
	};

	/** Turns, moves and stretches looks that last so that they run from one point to another. For `FCataclysmLineBetween`. */
	static void StretchBetween(const TArray<TWeakObjectPtr<UObject>>& Lasting, const TArray<float>& ScaleForACm, const FVector& From, const FVector& To);
};

/**
 * A LINE HELD BETWEEN TWO POINTS THAT MOVE: Tether's chain, and the line between two mages of Death's Staff. Its owner calls `Follow` in every
 * frame. The skill's row for `Between` must be sized by `Length`, and its effect must keep its particles in its own space, or what is already
 * drawn stays behind.
 */
struct CATACLYSM_API FCataclysmLineBetween
{
	/**
	 * Draws it. False, and it may be asked again, for a skill without a look for it, two points nearer than `ShortestLineCm`, or as many lines
	 * already as are seen at once: A LINE THAT IS SEEN IS NOT ENDED FOR ANOTHER, because it still holds.
	 */
	bool Begin(const AActor& User, FName SkillRow, FName DamageType, const FVector& From, const FVector& To, float Taut);

	/** Where its ends are now and how taut it is, from 0 to 1. Nothing before `Begin`. */
	void Follow(const FVector& From, const FVector& To, float Taut);

	/** Lets it fade. */
	void End();

	/** Whether it is drawn now. Not any more once something else ended what was. */
	bool HasBegun() const { return bHasBegun && FCataclysmSkillVisuals::IsAnySeen(Lasting); }

private:
	TArray<TWeakObjectPtr<UObject>> Lasting;
	/** For each of those, its scale for each centimetre of length. */
	TArray<float> ScaleForACm;
	float LastTaut = -1.0f;
	bool bHasBegun = false;
};
