"""One knee for every body that can kneel: the pose of a stunned enemy, worked out from its skeleton at rest (`docs/Skill_Looks.md`, "Twelve signs").

THE SAME SIGN ON EVERY BODY: the right knee and the right fist on the floor, the hips back on the heel, the left foot before them, the left forearm on the raised knee, the head
down. It is a loop: one slow breath and one slight sway. THE HAND, THE KNEE AND BOTH FEET DO NOT MOVE while it lasts; the body moves above them.

Nothing here comes from a pack. The skeleton is handed in: {bone: (place, rotation)} in the space of the mesh, with +Y ahead, -X right and +Z up, in cm, and each
bone's parent. The names are those of Unreal's mannequin, which every creature of the game but one has.
"""
from __future__ import annotations

import math

import own_movements as own

#: One breath and one sway. A whole number of frames at 30 and at 60 a second.
SECONDS = 2.4
NEEDS = ("pelvis", "spine_01", "neck_01", "head", *(f"{bone}_{side}" for bone in ("thigh", "calf", "foot", "upperarm", "lowerarm", "hand") for side in "lr"))
#: A person's thigh and shin together, in cm. What is said in cm below is said for that and grows with the body.
PERSON = 86.0
#: The hand is out of reach of nobody by less than this share of the arm, so that it stays where it is while the body sways.
MOST_REACH = 0.955
AHEAD, RIGHT, DOWN = (0.0, 1.0, 0.0), (-1.0, 0.0, 0.0), (0.0, 0.0, -1.0)
#: Around this a positive turn bends the body forward.
FORWARD = (-1.0, 0.0, 0.0)


#: HOW A HAND IS SET DOWN: where its fingers point, where its back faces, how far it is closed, and how high the wrist stands: 1 for as high as the back of
#: the hand is long. The first with which nothing it holds goes into the floor.
# THE FIRST is a fist with its palm to the body: a blade in it lies flat over the floor and points ahead.
RIGHT_HAND = (((0.0, 0.05, -1.0), RIGHT, 1.0, 1.0), ((0.0, 0.12, -1.0), AHEAD, 1.0, 1.0), ((0.12, 1.0, 0.0), RIGHT, 0.9, 0.62), ((0.75, 0.65, 0.0), (-0.65, 0.75, 0.0), 0.9, 0.62))
#: AND HOW THE LEFT ONE HANGS OVER THE KNEE.
LEFT_HAND = (((-0.35, 0.55, -0.75), (-0.2, 0.8, 0.6), 0.25), ((0.1, 1.0, -0.15), (1.0, 0.0, 0.2), 0.8), ((-0.9, 0.4, -0.1), (0.3, 0.7, 0.6), 0.8),
             ((0.5, 0.8, 0.3), (0.6, -0.5, 0.6), 0.8))
#: The Hellhound carries a rider with bones of its own.
RIDER = ("Goblin_spine_01", "Goblin_spine_02", "Goblin_spine_03", "Goblin_neck_01")
FINGERS = ("index", "middle", "ring", "pinky", "thumb")


#: Kinds that cannot kneel, and how they hang instead.
SAGS = {"CorruptedSentinel": {}, "Gatekeeper": {"floats": True}, "VoidNexus": {"floats": True}}
#: A boss cannot be stunned; the Voidling gets a body of its own, and its pose is made with it.
LEFT_OUT = ("Warlord", "Voidling")


def can(base) -> bool:
    return all(bone in base for bone in NEEDS)


def above(parents, bone):
    """Every bone over this one, up to the root."""
    while bone := parents[bone]:
        yield bone


def held(base, parents, idle):
    """The rest pose with all that hangs under the hands as another pose of the same body has it: at rest a bow is nowhere near its hand."""
    body, near = own.Body(base, parents), own.local(idle, parents)
    for side in "lr":
        for bone in body.below(f"hand_{side}")[1:]:
            if not bone.startswith(FINGERS) and bone in near:
                (place, turns), (there, faces) = near[bone], body.at[parents[bone]]
                body.at[bone] = (own.add(there, own.turned(faces, place)), own.after(faces, turns))
    return body.at


def slumps(body, breath):
    """The rider on a beast's back sits as it sits, bent over what is before it."""
    for bone in RIDER:
        if bone in body.at:
            body.turn_at(bone, own.turn(FORWARD, 13.0 - 1.0 * breath))


#: DEATH'S FOUR SERVANTS. Their clips keep how the weapon lies in the hand, and the game puts it there after all blending
#: (`UCataclysmCreatureAnimInstance`), so a clip that moved the weapon's bone with the hand would add the hand's place a second time.
WEAPON_PUT_INTO_THE_HAND_BY_THE_GAME = "/Game/Models/DeathServants/"


class Kneels:
    """How one body kneels. What it stands on is worked out once, and `at` answers the pose at a moment of the loop."""

    def __init__(self, base, parents, carries_its_weapon=True):
        self.carries_its_weapon = carries_its_weapon
        missing = [bone for bone in NEEDS if bone not in base]
        if missing:
            raise ValueError(f"this body has no {', '.join(missing)}")
        self.base, self.parents = base, parents
        place = {bone: base[bone][0] for bone in NEEDS}
        self.thigh = own.size(own.less(place["calf_r"], place["thigh_r"]))
        self.shin = own.size(own.less(place["foot_r"], place["calf_r"]))
        self.arm = own.size(own.less(place["lowerarm_r"], place["upperarm_r"])) + own.size(own.less(place["hand_r"], place["lowerarm_r"]))
        self.large = (self.thigh + self.shin) / PERSON
        self.spine = [bone for bone in own.SPINE if bone in base]
        self.ankle = place["foot_l"][2]
        # A BEAST WHOSE BACK LIES FLAT AT REST needs no bending: how far the back leans already, in degrees from upright.
        back = own.less(place["neck_01"], place["pelvis"])
        self.leans = math.degrees(math.atan2(back[1], back[2]))
        # ON ITS KNUCKLES the wrist stands as high as the back of the hand is long.
        knuckle = next((base[bone][0] for bone in ("middle_01_r", "ring_01_r", "index_01_r") if bone in base), None)
        self.knuckles = 2.2 * self.large + (own.size(own.less(knuckle, place["hand_r"])) if knuckle else 7.0 * self.large)
        self.right, self.left = RIGHT_HAND[0], LEFT_HAND[0]
        tried = []
        for way in RIGHT_HAND:
            self.right = way
            self.settle()
            tried.append((min(self.lowest("hand_r"), -1.0), self.reaches, way))
            if self.lowest("hand_r") >= -1.0:
                break
        self.right = max(tried, key=lambda one: one[:2])[2]
        self.settle()
        tried = []
        for way in LEFT_HAND:
            self.left = way
            tried.append((min(self.lowest("hand_l"), 1.0), way))
            if tried[-1][0] >= 1.0:
                break
        self.left = max(tried, key=lambda one: one[0])[1]

    def lowest(self, hand):
        """How high the lowest thing is that this hand holds."""
        body = self.bent(0.0, 0.0, 0.0)
        self.arms(body)
        return min([body.at[bone][0][2] for bone in body.below(hand)[1:] if not bone.startswith((*FINGERS, "ik_"))], default=1000.0)

    def settle(self):
        """How far the hips sit back and the back bends: as little as brings the hand to the floor."""
        self.lifts = self.right[3] * self.knuckles
        best = None
        for back in range(38, 69, 5):
            for lean in range(36, 121, 4):
                self.back, self.lean = float(back), max(float(lean) - max(self.leans - 15.0, 0.0), 0.0)
                shoulder = self.bent(0.0, 0.0, 0.0).at["upperarm_r"][0]
                needs = math.hypot(shoulder[2] - self.lifts, 0.10 * self.arm) / self.arm
                # AS UPRIGHT AS IT GOES, and nearly on the heel; a beast with a flat back stays higher, or its belly lies on the floor.
                worth = self.lean + 0.6 * abs(back - (63 if self.leans < 45.0 else 38)) + (0.0 if needs <= MOST_REACH else 1000.0 + 400.0 * needs)
                if best is None or worth < best[0]:
                    best = (worth, self.back, self.lean, needs)
        _, self.back, self.lean, self.needs = best
        self.reaches = self.needs <= MOST_REACH
        shoulder = self.bent(0.0, 0.0, 0.0).at["upperarm_r"][0]
        high = shoulder[2] - self.lifts
        out = min(math.sqrt(max((MOST_REACH * self.arm) ** 2 - high * high, 0.0)), 0.3 * self.arm)
        self.hand = (shoulder[0] - 0.3 * out, shoulder[1] + 0.92 * out, self.lifts)

    def bent(self, breath, aside, ahead):
        """Legs, back and head. `breath` is 1 with full lungs; `aside` and `ahead` are the sway about the knee, in degrees."""
        body = own.Body(self.base, self.parents)
        toes = body.at["foot_l"][1]
        # THE KNEE STANDS UNDER THE BODY WHERE IT STOOD, so that nobody jumps as it sinks down.
        knee_high = 6.5 * self.large
        slant = math.radians(self.back)
        wanted = knee_high + self.thigh * math.cos(slant)
        # A PERSON WHO REACHES FOR THE FLOOR bends in the hips first, and only then in the back.
        body.turn_at("pelvis", own.turn(FORWARD, 0.42 * self.lean))
        hip = body.at["thigh_r"][0]
        body.move("pelvis", (0.0, -0.45 * self.thigh * math.sin(slant), wanted - hip[2]))
        hip = body.at["thigh_r"][0]
        knee = (hip[0] - 0.08 * self.thigh, hip[1] + self.thigh * math.sin(slant), knee_high)
        body.turn_at("thigh_r", own.from_to(own.less(body.at["calf_r"][0], hip), own.less(knee, hip)))
        knee = body.at["calf_r"][0]
        # ITS SHIN LIES BEHIND IT, the foot on its toes.
        rises = min(max(1.1 * self.ankle - knee_high, 0.0) / self.shin, 0.5)
        behind = (-0.05, -math.sqrt(1.0 - rises * rises), rises)
        body.turn_at("calf_r", own.from_to(own.less(body.at["foot_r"][0], knee), behind))
        if "ball_r" in body.at:
            # THE INSTEP LIES ON THE FLOOR, the toes point back.
            ankle, ball = body.at["foot_r"][0], body.at["ball_r"][0]
            long, falls = own.size(own.less(ball, ankle)), ankle[2] - self.base["ball_r"][0][2]
            falls = min(max(falls, -0.9 * long), 0.9 * long)
            body.turn_at("foot_r", own.from_to(own.less(ball, ankle), (0.0, -math.sqrt(long * long - falls * falls), -falls)))
        else:
            body.turn_at("foot_r", own.turn(FORWARD, 55.0))
        stays = {bone: body.at[bone] for bone in body.below("calf_r")}
        hip = body.at["thigh_l"][0]
        # AS FAR AHEAD AS THE LEG GOES with something to spare for the sway.
        aside_cm, falls = 0.2 * self.thigh, hip[2] - self.ankle
        most = math.sqrt(max((0.93 * (self.thigh + self.shin)) ** 2 - falls ** 2 - aside_cm ** 2, 0.0))
        foot = (hip[0] + aside_cm, min(knee[1] + 0.62 * self.thigh, hip[1] + most), self.ankle)

        # THE SWAY: all that is above the knee turns about it.
        whole = own.after(own.turn(AHEAD, aside), own.turn(FORWARD, ahead))
        for bone in body.below("pelvis"):
            place, rotation = body.at[bone]
            body.at[bone] = (own.add(knee, own.turned(whole, own.less(place, knee))), own.after(whole, rotation))
        body.at.update(stays)
        body.reach("thigh_l", "calf_l", "foot_l", foot, (0.25, 1.0, 0.35))
        body.turn_at("foot_l", own.after(toes, own.back(body.at["foot_l"][1])))

        lean = (0.58 * self.lean - 2.6 * breath) / len(self.spine)
        for bone in self.spine:
            body.turn_at(bone, own.turn(FORWARD, lean))
            # TOWARD THE FIST ON THE FLOOR: that shoulder hangs lower and the other one stands over the raised knee.
            body.turn_at(bone, own.turn(AHEAD, 24.0 / len(self.spine)))
        body.turn_at("clavicle_r" if "clavicle_r" in body.at else "upperarm_r", own.turn(AHEAD, 12.0))
        # THE HEAD HANGS, and no farther than straight down: a back that is bent far has brought it there already.
        hangs = min(max(96.0 - self.lean - max(self.leans - 15.0, 0.0), 0.0), 26.0)
        body.turn_at("neck_01", own.turn(FORWARD, 0.4 * hangs + 2.0 * breath))
        body.turn_at("head", own.turn(FORWARD, 0.6 * hangs))
        slumps(body, breath)
        return body

    def arms(self, body):
        body.reach("upperarm_r", "lowerarm_r", "hand_r", self.hand, (-1.0, -0.5, 0.15))
        self.lay("r", body, *self.right[:3])
        # THE LEFT FOREARM LIES ON THE RAISED KNEE, the hand hangs over it.
        knee = body.at["calf_l"][0]
        goal, shoulder = own.add(knee, own.times((-3.0, 9.0, 5.5), self.large)), body.at["upperarm_l"][0]
        if own.size(own.less(goal, shoulder)) > 1.1 * self.arm:
            # ARMS TOO SHORT for it hang.
            goal = own.add(shoulder, own.times((0.1, 0.3, -0.8), self.arm))
        body.reach("upperarm_l", "lowerarm_l", "hand_l", goal, (1.0, -0.3, 0.3))
        self.lay("l", body, *self.left)

    def lay(self, side, body, fingers, back, closed):
        """The hand turned so that its fingers point where they are told and its back faces `back`; and how far it is closed, 1 for a fist."""
        wrist, first, last = f"hand_{side}", f"index_01_{side}", f"pinky_01_{side}"
        middle = next((bone for bone in (f"middle_01_{side}", f"ring_01_{side}", first) if bone in body.at), None)
        if not middle:
            return
        at = body.at[wrist][0]
        body.turn_at(wrist, own.from_to(own.less(body.at[middle][0], at), fingers))
        if last not in body.at:
            # A CLAW WITH TWO FINGERS AND A THUMB.
            first, last = f"thumb_01_{side}", middle
        if first not in body.at or first == last:
            return
        along = own.unit(own.less(body.at[middle][0], at))
        thumbward = own.cross(along, back) if side == "r" else own.cross(back, along)
        body.turn_at(wrist, own.turn(along, own.angle_about(along, own.less(body.at[first][0], body.at[last][0]), thumbward)))
        across = own.unit(own.less(body.at[first][0], body.at[last][0]))
        away = own.cross(across, along) if side == "r" else own.cross(along, across)
        inward = own.cross(along, own.times(away, -1.0))
        for finger in ("index", "middle", "ring", "pinky"):
            for joint, degrees in (("01", 78.0), ("02", 88.0), ("03", 55.0)):
                if f"{finger}_{joint}_{side}" in body.at:
                    body.turn_at(f"{finger}_{joint}_{side}", own.turn(inward, closed * degrees))

    def at(self, second):
        """The whole body `second` seconds into the loop."""
        turn = 2.0 * math.pi * second / SECONDS
        body = self.bent(math.sin(turn), 1.5 * math.sin(turn + 0.9), 0.8 * math.sin(turn + 2.2))
        self.arms(body)
        for bone, follows in (("ik_foot_l", "foot_l"), ("ik_foot_r", "foot_r"), ("ik_hand_l", "hand_l"), ("ik_hand_r", "hand_r"), ("ik_hand_gun", "hand_r")):
            if bone in body.at and (bone != "ik_hand_gun" or self.carries_its_weapon):
                body.at[bone] = body.at[follows]
        return body.at


class Sags:
    """A body that cannot kneel: it sinks a little, its back and head hang, its arms with them. A slow breath and a slight sway. Its feet stand still, unless
    it floats."""

    def __init__(self, base, parents, floats=False):
        self.base, self.parents, self.floats = base, parents, floats
        self.spine = [bone for bone in own.SPINE if bone in base]
        self.high = base["pelvis"][0][2]
        # ARMS LONGER THAN IT FLOATS HIGH do not hang into the floor: with 0 the hands stay where they are at rest.
        for hang in (1.0, 0.75, 0.5, 0.0):
            self.hang = hang
            body = self.pose(0.0)
            if min((body.at[bone][0][2] for side in "lr" if f"upperarm_{side}" in base for bone in body.below(f"upperarm_{side}")), default=9.0) > 2.0:
                break

    def at(self, second):
        return self.pose(second).at

    def pose(self, second):
        turn = 2.0 * math.pi * second / SECONDS
        breath, aside = math.sin(turn), math.sin(turn + 0.9)
        body = own.Body(self.base, self.parents)
        stands = {} if self.floats else {side: body.at[f"foot_{side}"] for side in "lr"}
        body.move("pelvis", (0.8 * aside, 0.0, -0.13 * self.high + 0.006 * self.high * breath))
        for bone in self.spine:
            body.turn_at(bone, own.turn(FORWARD, (34.0 - 2.4 * breath) / len(self.spine)))
            body.turn_at(bone, own.turn(AHEAD, (4.0 + 1.6 * aside) / len(self.spine)))
        for bone, degrees in (("neck_01", 16.0), ("head", 20.0)):
            if bone in body.at:
                body.turn_at(bone, own.turn(FORWARD, degrees))
        for side, (place, rotation) in stands.items():
            knee, foot = (own.less(self.base[f"{bone}_{side}"][0], self.base[f"thigh_{side}"][0]) for bone in ("calf", "foot"))
            bends = own.across(knee, own.unit(foot))
            body.reach(f"thigh_{side}", f"calf_{side}", f"foot_{side}", place, bends if own.size(bends) > 1.0 else AHEAD)
            body.turn_at(f"foot_{side}", own.after(rotation, own.back(body.at[f"foot_{side}"][1])))
        for side in "lr":
            arm = [f"{bone}_{side}" for bone in ("upperarm", "lowerarm", "hand")]
            if all(bone in body.at for bone in arm):
                if self.hang <= 0.0:
                    elbow, wrist = (own.less(self.base[bone][0], self.base[arm[0]][0]) for bone in arm[1:])
                    body.reach(*arm, self.base[arm[2]][0], own.across(elbow, own.unit(wrist)))
                    body.turn_at(arm[2], own.after(self.base[arm[2]][1], own.back(body.at[arm[2]][1])))
                    continue
                # THE ARMS HANG from where the shoulders are now.
                out = 0.12 if side == "l" else -0.12
                for bone, after, down in ((arm[0], arm[1], (out, 0.10, -1.0)), (arm[1], arm[2], (0.4 * out, 0.22, -1.0))):
                    now = own.unit(own.less(body.at[after][0], body.at[bone][0]))
                    body.turn_at(bone, own.from_to(now, own.add(own.times(now, 1.0 - self.hang), own.times(own.unit(down), self.hang))))
        return body
