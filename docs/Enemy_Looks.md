# How enemies, bosses and modifiers look

One line for every attack of an enemy and of a boss, and for everything a modifier puts into the world, in all four Cataclysms.
The project owner approved the page on 2026-12-23: "Yes, all thirteen". Everything from "The thirteen picks" on is that page word
for word. What the owner picked is the column "My pick"; "the other way" was not chosen.

**In the page's own words:** "(yours)" marks what the owner had asked for, "(stays)" what was in the game already, and "you" is the
player. "Nobody has seen any of this" was true when the page was approved. A line that has been built since is still the measure: a
change to it needs the owner. A change that is approved is written into the line here, with an entry in `docs/DECISIONS.md`.

**What no effect may do:** hide or resemble the red warning on the floor, be taken for the player's own, or hide the player when many
attack at once. How the player's skills look is in `docs/Skill_Looks.md`.

## The thirteen picks

| | What | My pick | The other way |
|---|---|---|---|
| **1** | Demonic: the two fireballs | The Succubus throws a dark red one with black smoke and a white heart, the Corrupted Sentinel a lump of bright orange slag. You see at once who shoots. | Both bright orange |
| **2** | Demonic: the power of the Psyker, its last boss | Dark red smoke, hanging stones and burning letters | Violet, as the ring around him is today. Violet belongs to the Void. |
| **3** | Demonic: the Demon Prince, who climbs out of a killed demon | The same kind you just killed, larger, with a crown of black horns | One great demon of his own |
| **4** | Death: the enemy's light | Pale green for the boss, his graveyard and all of Death's enemies. Pale blue only for you. The Reaper keeps the blue you chose. | Pale blue for both sides |
| **5** | Death: who climbs out of the boss's graves | Villagers in burial clothes | Dead soldiers in rusted armor |
| **6** | Death: the bone pyre | Bones pull together at your feet for 3 seconds, then fly apart. No fire. | Bones that burn with a pale flame |
| **7** | Death: the Reaper's killing blow | He raises the scythe for one second over a marked half circle. Step out and he misses. | As today: he kills with one blow, without a warning |
| **8** | War: the enemy army's cloth | Soot-black. Yours stays blue-grey. | Blue-grey for both |
| **9** | War: who pulls the supply wagon | Two of your soldiers on ropes, because those bodies exist and walk | Two oxen, which need a new model with its own walk |
| **10** | War: one small flame on things you can use | Yes: an oil lamp that goes out once used, so you find them in the dark | No light, only their shape and moving cloth |
| **11** | The Void: the floor where the boss's Erase has struck | Rows of teeth chew there for 30 seconds. You can still walk there, but it hurts. | Floor torn away to the depth, which looks as if you'd fall |
| **12** | The Void: what gives an illusion away | Only the missing shadow | Also a wrong eye or mouth |
| **13** | The Void: places that are safe | A pale stone with white light, the only bright, clean thing on a Void floor | Something of the Void itself, such as a sleeping eye |

---

## Demonic

**The style, as you approved it for the skills:** weapons and beasts burn bright orange; curses, summons and spells burn darker and redder, with black smoke; broken ground is stone first, and its glow is thin and deep.

**Signs from your approved skills, with the same meaning here:** small flames = it burns. Burning letters = a curse. A thread of red smoke = a hold on the mind. A burning chain = two are bound. A burning tear with claws = a demon comes.

The warning on the floor stays on top of everything below. MODEL = a thing that needs a model of its own. EFFECT = ground, air or a sign on a body. BOTH = both.

### Enemies

| Attack | What you see | What the body does |
|---|---|---|
| **Imp: Rend** | Three short, thin scratches of dull orange where the claws pass, gone in a blink. Ten Imps at once still leave you visible. | Swipes left and right in turn. |
| **Hellhound: Maul** | Teeth snap shut in a small spray of sparks; the bite keeps small flames while you burn. | Snaps and tears its head aside. |
| **Hellhound: Hellrush** | Its paws smoke, then it shoots forward. Four claw furrows open in the stone; low flames rise from them for 4 seconds. | Crouches until its belly touches the floor. |
| **Succubus: Soulfire** | A flaming fireball (yours): nearly white heart, torn dark red flames, a long tail of black smoke. It lights the floor below it. | The fire gathers over her open palm for half a second. |
| **Succubus: Wither the Living** | She blows ash at you. It settles on your arms and weapon, and grey flakes keep falling from them for 5 seconds. | Blows over her flat hand. |
| **Succubus: Dominion** | Every demon near her carries a small ember between its shoulders and leaves sparks at each step. When she dies, all go out. | |
| **Brute: Slam** | Dust and stone chips jump where the fist lands. No fire at all. | |
| **Brute: Stomp** | All slabs in the circle jump up a hand's height and fall back cracked; a low roll of dust runs to the edge. | Lifts one knee to the chest and holds it. |
| **Brute: Rip and Toss** | It tears a rock out of the floor and leaves a dark hole. The rock flies high, loses earth, breaks into six pieces. **MODEL** | Pulls with both arms, throws over the head. |
| **Corrupted Sentinel: Siege Bolt** | A heavy lump of burning slag (yours: clearly visible), white-hot in front. It flies flat and drips molten drops onto the floor. | Plants its feet; the muzzle glows, then it is thrown back. |
| **Corrupted Sentinel: Brimstone Mortar** | A black ball of burning pitch climbs, trailing smoke, and falls. One pale yellow flash, thick smoke; nothing stays burning. | Leans back and fires upward. |
| **Corrupted Sentinel: one of its deaths** | The coal in the muzzle swells and the barrel bursts: orange slag is thrown out and falls, thick black smoke rolls out of the torn mouth. It hurts nobody, nothing lies on the floor, all is gone two seconds later. Added 2026-12-23 with its new body. | Raises the barrel once more; the tail is thrown back over its whole length. |
| **Abyssal Warden: Sunder** | A stone fist breaks splinters out of the floor; a few glow at the edges. | Left and right in turn, with the whole weight. |
| **Abyssal Warden: Stampede** | Broken slabs and dust are thrown to both sides like water before a ship. No fire; the lane stays cracked for a moment. | Lowers the head and scrapes the floor. |
| **Abyssal Warden: Molten Roar** | Ash is drawn toward it, its cracks brighten. Then a ring of slabs rises, runs outward over thin lava light, and falls shut. | Breathes in for two seconds, then roars at the floor. |

### Bosses

| Attack or mechanic | What you see | What the body does |
|---|---|---|
| **Abyssal Warden as boss** of ordinary Demonic dungeons and a Rift's last floor | Twice as large, one horn broken off. As it loses health, stone plates fall from it and its dark, hot inside shows. | Its three attacks look as above, only larger. |
| **Psyker: Mind Lash** | Dark red smoke winds round his arm, then cuts the wedge as one broad lash with a burning edge. | Draws the arm far back. |
| **Psyker: Hurled Ruin** | A slab of floor as large as a cart tears loose, hangs turning, flies flat and bursts on floor or pillar. **MODEL** | Lifts and pushes it without touching it. |
| **Psyker: Psychic Echo** | Your own last footprints light up like embers. Then the strip splits, and fire climbs out; low flames stay for 5 seconds. | Points at your feet. |
| **Psyker: Psychic Bolt** | A dark red spindle of fire as long as a man; two threads of smoke twist round it. It flies on to the wall. | A flick of two fingers. |
| **Psyker: Psychic Pressure** | Small stones and ash hang trembling around him, exactly as far as it hurts. Each second they jerk downward together. | |
| **Psyker: Ascension** | The slabs under him break and hang below his feet. Three conduits push up through the floor; a cord of smoke from each lifts him. | Rises with hanging arms, like a puppet. |
| **Psyker: Dive** | He sweeps low along the line. Slabs tip up behind him like a wave and fall back; ash is pressed out sideways. | Leans back, then flies head first. |
| **Psyker: Mind Rain** | Red smoke turns above each circle. Then a shower of burning splinters drops straight down, sticks in the floor and goes out. | Lifts both hands, then lets them fall. |
| **Psyker: The Fall** | The floor breaks into a shallow bowl under him. For 6 seconds his forehead stands open, smoking, with one bright crack: strike now. | Down on one knee, a hand on the head. |
| **Psyker: Mirror Split** | He tears into three with smoke stretched between them; all are real. A killed one turns to ash; his chest keeps a dark gap. | Each leaps along its own streak of smoke. |
| **Psyker: Psychic Nova** | From the middle everything flies OUTWARD: a low wall of fire and stone. Behind a pillar not even the ash moves. | Leaps to the middle, folds up, throws the arms wide. |
| **Psyker: Psychic Collapse** | First everything is pulled INWARD: ash, stones and light; the room darkens. Then all of it slams down at once. Shelter stays still. | Slowly closes both fists. |
| **Shots of anchors and conduits** | The soul inside tears itself free: a small fireball with an open mouth and a ragged tail of smoke. | |

**The plain Gatekeeper** stands on Demonic's boss floors only until the Warden takes his place, so he gets no new look. Until then his fire, imps and ring borrow the Mortar's, Summon Imp's and Molten Roar's.

| What you break, hide behind or run to | What you see: unused, awake, destroyed |
|---|---|
| **The Rift's altar** (one on each of its four floors) **MODEL** | Low, square, black stone; chains into the floor, a bowl of embers in it. Damaged: two deep cracks burn. Destroyed: split in four, cold. |
| **Soul Anchor** (three) **MODEL** | A thick, crooked iron stake, chains spread like a star, a soul glowing inside. Each keeps one stone slab before the Psyker. Destroyed: snapped, dark. |
| **Psychic Conduit** (three) **MODEL** | Three curved horns of black stone round one hanging ember. Destroyed: the horns fall outward, the ember dies, its cord burns off. |
| **Stone pillar** (four) **MODEL** | Round, dark rock. After one block a third is broken away, after two only a cracked core stands. Then only rubble: no shelter. |
| **His round room** EFFECT | Calm, dark slabs with one huge ring of worn letters. Black rock wall, empty cages. No fire, so every warning is clear. |

### Dungeon modifiers

| Modifier | | What you see |
|---|---|---|
| **Abyssal Rifts** | BOTH | Two bent black stone fangs, a slowly widening burning tear between. Hunters leave smoking claw prints leading back. Destroyed: crossed fangs, a closed scar. |
| **Blood Altar** | BOTH | A long stone table; deaths fill its dry basin. Every 30 seconds a dark ripple crosses the floor to you, higher when fuller. |
| **Pact of Temptation** | BOTH | A leaning black stone holds out three iron hands, a flame in each: the pacts. Your choice goes into your chest; the other hands close. |
| **Infernal Beacons** | BOTH | A tall iron basket on three crooked legs. Unlit: black coal. Lit: a high flame that stays; sparks run into you and every demon near. |
| **Blood Gates** | BOTH | Two iron wings lie over the stairs like a cellar door. Every death fills their groove with dark blood. Full: bolts burst, wings open. |
| **Infernal Seals** | BOTH | A round iron seal on the stairs lacks four quarters. Four strong enemies carry them on their backs; each death returns one. Then it splits. |
| **Demonic Guide** | BOTH | An old, bent demon, iron collar, yellow lantern, yellow footprints and steady ring (yours). Your chain shows from 9 meters; beyond 12 it spits sparks. |
| **Demon Prince** | BOTH | Two clawed hands tear the body open from inside. The same kind climbs out, larger, crowned with long black horns, visible from above. |
| **Infernal Rain** | EFFECT | A ragged burning rock falls slantwise. It leaves a dark crust with thin glowing veins, low flames only at the rim, for 10 seconds. |
| **Hellfire** | EFFECT | The corpse bursts in one ball of dark red fire and black smoke. A cold, scorched patch stays, so you know it no longer hurts. |
| **Soul Harvest** | EFFECT | A thin flame rises from the dead and floats to the nearest demon, which breathes it in. Each lights a spot on its back. |
| **Blood Bond** | EFFECT | A dark, beating vein runs over the floor from you to that elite. Your blows only strike off grey ash. You die, it dies. |
| **Brand of the Aggressor** | EFFECT | Every hit you land makes a glow creep higher up your weapon arm. At the shoulder it breaks out as fire around you. |
| **Blood Price** | EFFECT | At every altar, chest or lever, blood runs from your hand into it. After that dark drops fall behind you, more for every price. |

### Enemy modifiers

| Modifier | | What you see |
|---|---|---|
| **Unholy Sigils** | EFFECT | A huge circle of burning letters. Dying demons inside stay up, held by thin fire. The letters go out one by one: its time. |
| **Hellfire Aura** | EFFECT | A broken ring of low, dark red flames crawls along with the enemy, as far as it burns. Yours, Conflagration, is bright and closed. |
| **Abyssal Aura** | EFFECT | No flame: black smoke lies on the floor like fog, dull embers in it. Inside, your armor's edges glow: fire hurts you more. |
| **Inferno Charge** | EFFECT | For two seconds fire is sucked in behind its shoulders. Then it goes as a burning wedge; one glowing furrow burns behind it, 4 seconds. |
| **Infernal Brand** | EFFECT | Every hit hangs one burning letter around you. At the fifth they close on you and burst. |
| **Beguiling** | EFFECT | A thread of red smoke runs from its eyes to yours; for 2 seconds your direct blows pass through enemies as smoke. |
| **Infernal Sacrifice** | EFFECT | Claws of smoke seize the nearest ally. It crumbles to ash, which streams into the enemy's mouth; its back burns for 8 seconds. |
| **Sacrificial Bond** | EFFECT | Thin burning chains join it to the allies near it. Hit it, and the links flash and all flinch. No chain: hit it now. |

**None is left out:** each of Demonic's 14 dungeon and 8 enemy modifiers has something to show, also those that need no object.

---

## Death

**The style you approved:** dry and dull. Old yellow-grey bone, black earth, torn grey linen, rusted iron, dirty frost. Death begins slowly and ends at once. No fire, no slime, no sparks, and no red, because red is for warnings.

**Two rules for telling friend from foe:** your own dead are bare bones. The enemy's dead still have skin and burial clothes. The warning on the floor always lies on top and says where; the look says what is coming.

### Enemies

| Attack | What you see | What the body does |
|---|---|---|
| **Wraith: Reap** | A narrow, dull grey arc behind the scythe, gone at once. Dust falls from it. | Swings from the shoulder, floats on. |
| **Wraith: Phase Dash** | It folds into black burial cloth, the cloth shoots down the marked lane and through you, and opens behind you. | Bends low like a runner before it goes. |
| **Wraith: Soul Grab** | Frost creeps inward over the marked circle. Then thin chains snap up out of its edge and drag whoever stands there to the Wraith. | Opens one hand slowly, closes it at once. |
| **Lich: Grave Bolt** | A bone spike as long as an arm flies end over end, a small pale light on its tip. It breaks into dust. | Pulls it out of its sleeve, throws. |
| **Lich: Grave Burst** | Cracks run from its hand to the edge of the circle. Then black earth, slabs and bones burst up and fall back. | Leaps and comes down on its left hand. |
| **Lich: Raise the Fallen** | For two seconds a grey thread leads from its fingers to each body it is raising. Break the cast and the threads snap. | Lifts both hands like a puppeteer. |
| **Raised by a Lich** | The body is pulled up by its chest, arms hanging. The thread's end stays in its back. | Its feet find the floor last. |
| **The Reaper** | Black, with cold blue light at its edge (stays). Its cut leaves a long black line in the air for a moment. | Raises the scythe slowly and high, cuts once. |

### Death's boss and its graveyard

The Cursed Abomination: a giant of corpses sewn together, 5.4 m tall, a quarter larger here, with one stitched head, one bell for each fallen city and a hole in its chest with a weak pale green light. Before you act it is a still heap on the bier. It creeps on its arms and hands until it rises.

| Attack or thing | What you see | What the body does |
|---|---|---|
| **Sweep** | Grey dust, earth and rags torn up along the half circle the way the arm goes, and two rows of shallow furrows where its limbs dragged. | One arm swings across, from the right and from the left in turn. |
| **Throw** | Old dark blood and rags at its shoulder as a corpse is torn out. It flies, dripping, and bursts where it lands. Three graves tear open in a row there. They stay open for ten seconds, with mist inside, then fall shut. | On its feet, tears corpses out of its right shoulder and throws them. |
| **Grave Grasp** | The floor opens where its arm goes in. Something runs on under the floor, earth thrown up over it, and dead hands break out along the lane one after another. If they catch you they hold your legs, and you are pulled in. | Drives one arm into the ground, then pulls it out. |
| **The Souls it holds** | One of the faces at its front is lit for each. You can count them. | |
| **Soul shard** | A pale copy of your own head and shoulders is knocked out of you. It lies there, then flies to it, unless you touch it. | |
| **Soul Siphon** | The stream you know (stays); a pale thread is drawn out of your chest into the hole in its own. Held long enough, one more face lights. | Its chest opens and shows the pale green light in it; it turns after you. |
| **The Harvest** | Dust, grit and the Risen slide over the floor to the stone bier. At the blow all of it is crushed there: bones, rags and old blood leap up in the middle, earth flies far out. | Runs there on all its arms, opens its chest, then falls on the bier with its whole body. |
| **The Harvest missed** | One of its faces goes dark. The light in its eyes goes dull for as long as it lies. | Lies where it fell, then gets up heavily. |
| **Change of phase** | The first time, all the earth that lay on it runs off it. The second time a low front of dust runs outward from its feet. Hardly anything hurts it meanwhile. | The first time it rises to its full height, the second time it roars. |
| **The Reaping** | Light falls out of the crypt's door. At each blow it goes dark, stone breaks off the steps, and cracks run from them over the yard, another way each time. | Runs to the steps, goes up on its feet and beats the ground with its arms, once for each face. |
| **Headstone, asleep** | An old, leaning grey stone. No light, closed earth in front. | |
| **Headstone, awake** | Its letters and a tall flame above it burn pale. Its grave lies open and black. | |
| **Headstone, broken** | It cracks across, the top falls into its own grave, and earth closes over both. | |
| **The Risen** | A corpse in rotten burial clothes, black earth running off it. Eyes dull. Its strike leaves only dust. | A hand comes out first, then the elbow. Walks stiffly, strikes with both arms. |

**The lair, Death's quest dungeon.** At the edge where a wave enters, a row of old graves tears open; the wave climbs out and the graves fall shut. The next row leans already, so you see where the next wave comes from. Its boss is The Cursed Abomination:

| Attack | What you see | What the body does |
|---|---|---|
| **Sweep** | As in the graveyard. | As in the graveyard. |
| **Fall** | The floor breaks in low slabs, grave earth flies outward, a pale breath is pressed out of its chest and runs along the floor. | Drops its whole weight, lies a moment, gets up. |
| **Feed** | A pale thread runs from its chest to each of the dead it calls. Each that arrives falls into flakes and bones that are drawn into the hole, and the light in it flares. | Stands still with its chest open. |
| **Throw** | As in the graveyard, one corpse and no graves; where it bursts, one of the dead gets up and fights. | On its feet, tears it out of its right shoulder and throws it. |
| **Death** | Single corpses fall off it, earth and flesh run down it, and the green light goes out slowly. | Breaks down from its full height. |

### Dungeon modifiers

| Modifier | What you see | Needs |
|---|---|---|
| **The Reaper** | As above. Where it enters, the light sinks for a second and the dust falls straight down. | EFFECT |
| **Echoes of the Past** | A figure of grey dust, without eyes, frozen in its last pose. It wakes as you come near, strikes once, and falls to dust. | EFFECT |
| **Mortal Decay** | Grey dust blows off you all the time. After a kill a small light sinks into the floor, and the dust nearly stops. | EFFECT |
| **Cryptquake** | The slabs crack and sag, then drop. A dark pit full of old bones stays. Skeleton hands reach over its rim. | BOTH |
| **Dead Rising** | The corpse lies still. Then its joints snap straight one after another, and it stands, black earth in its mouth. | EFFECT |
| **Dirge Resonance** | One ring of dust runs over the whole floor. For ten seconds every enemy's eyes burn pale and dust trails behind it. | EFFECT |
| **Funereal Procession** | Six Wraiths carry an old coffin on two poles (later the new Pallbearers, if you like them). *In a fight:* it stands on the floor. *Broken:* split lid, treasure beside it. | MODEL, made |
| **Grave Tide** | Under each circle a grave tears open, a hand comes out, then the creature. The later the wave, the more earth flies. | EFFECT |
| **Grim Totem** | A crooked post with skulls and a cold lantern. *Embraced:* its light enters your weapon, three graves open. *Dispelled:* the lantern falls, and enemies around turn dry ash-grey. | BOTH |
| **Necrotic Bloom** | A chest-high flower of bone petals. *Closed:* it swells. *Open:* graves around it open too. *Broken or used up:* the petals lie flat. | BOTH |
| **Obsidian Sarcophagus** | A black glass coffin with eight iron bands. Enemies near it turn glassy black. Each death breaks a band. *Open:* a pale lord rises. | BOTH |
| **Soul Chains** | Rusted chains with pale faces close a passage. Each of two guards drags a loose end. *Open:* the chains lie on the floor. | BOTH |
| **Vengeful Wraiths** | Black cloth is pulled out of the fresh corpse and stands up as a Wraith. It keeps the dead one's skull under its hood. | EFFECT |
| **Necrotic Ground** | The low grey fog (stays), also in the boss's graveyard. Round a wounded enemy it turns slowly inward: it heals. *Since 2026-12-30 the fog is low banks that drift below the knee. The turning round a wounded enemy is not made yet.* | EFFECT |

Death's Embrace only changes numbers and gets no line.

### Modifiers on an enemy

| Modifier | What you see | Needs |
|---|---|---|
| **Haunting** | From the corpse its own pale soul stands up and fights on. Whom it strikes, a pale copy hangs from their shoulders for five seconds. | EFFECT |
| **Undying Will** | It gets up once more with its chest torn open, ribs standing out like hooks, a cold light between them. | EFFECT |
| **Shadow Step** | Nothing at all while it is hidden. As it strikes, black cloth falls from it and is gone. | EFFECT |
| **Spectral Shift** | For five seconds black cloth is wound tight round it, and it is half transparent: nothing hurts it. Then the cloth falls. | EFFECT |
| **Lingering Decay** | Behind it stay round patches of dead grey ground with black veins. Healing is halved there. | EFFECT |
| **Final Curse** | A bony hand springs from the corpse onto your back. For five seconds it clenches each time you use a skill. | EFFECT |
| **Funeral Pyre** | Long bones rise at your feet, pull together for three seconds, then fly apart. *Broken in time:* the heap falls over. | BOTH |
| **Soul Tether** | A thin pale thread runs from its wound to your chest and throbs while you lose health. | EFFECT |
| **Mortal Reminder** | A small burnt-down candle with a cold flame stands over your head. When it goes out, you can heal again. | EFFECT |

Grave Touch and Soul Eater only change numbers and get no line.

---

## War

**The style you approved for War:** soldiers at work, with dented steel, rough wood, rope, leather and brown earth; a man could have made all of it, so nothing glows.

Your side wears blue-grey cloth. The enemy's army wears **soot-black cloth** (pick 8). Red stays for warnings on the floor.

### Enemies

| Attack | What you see | What the body does |
|---|---|---|
| **Shieldbearer: Axe Swing** | A short, dull steel arc; a few sparks where it lands. | |
| **Shieldbearer: Wide Swing** | A low, heavy sweep. Earth flies up along the whole half circle; a curved rut stays 2 seconds. | Turns its back first, then swings. |
| **Shieldbearer: Hold the Line** | Shields slam into the floor, and cracked slabs stand up before them for 4 seconds. | The helmet claps shut. |
| **Shieldbearers: Advance** | All shields hit at once. A knee-high wave of dust rolls across the marked strip, and your heels tear two ruts. | One step, all together. |
| **Archer: Arrow** | A long black arrow with a thin grey streak. A miss stands in the floor for 2 seconds. | |
| **Archers: Volley** | Arrows climb over the line and fall steeply into the marked circle. They stay standing there for 2 seconds. | All lean back and draw together. |
| **Centurion: Focus** | An arrow with a black rag stands in your minion's shoulder: every bow and gun now aims at it. | Points at the minion. |
| **Gunner: Spread Shot** | One pale powder flash and three dark iron balls in a fan, each with thin smoke. | |
| **Gunner: The Eleven** | A fuse spits sparks. One big ball tears a straight tunnel through its own smoke; earth whips up on both sides. | Kneels; the shot shoves it back. |
| **Legionary: Sword Cut** | A thin, quick steel arc, narrower than a Shieldbearer's. | |
| **Legionary: Lunge** | A low trail of dust along the lane; gravel sprays forward where it stops. | Runs bent low, blade in front. |
| **Diver: Blade Cut** | Two short, crossing steel arcs. | |
| **Diver: Dive** | Its shadow waits inside the marked circle and grows darker. The landing throws stones outward to the circle's edge. | Rises, folds its wings, drops. |
| **Diver: Wing Flap** | One beat drives a round wall of dust to the circle's edge and slides you back, heels cutting ruts. | Both wings strike forward together. |
| **Centurion: Greatsword Swing** | A long, broad steel arc with one hard glint and heavy sparks. | |
| **Centurion: Sword Throw** | The sword turns over in the air and stands slanting in torn-up slabs for 8 seconds, black cloth on its hilt. | Its hands stay empty until then. |
| **Centurion: Return to the Sword** | The cloth on the hilt stands straight up. Dust bursts where it stood and again at the sword, then one round cut. | Rips the sword out while turning. |

When the Centurion gives an order, the black pennant on its back snaps upright.

### Bosses

**The Champion** guards the last floor of a War dungeon. It has the Centurion's three attacks, larger: every swing leaves a rut, and its thrown sword stands as tall as you. Two black pennants show its rank.

**The Siege Commander**, on the last floor of War's Quest dungeon: a tall officer in rusty iron with a bone-coloured skull mask, a long black coat open over it, a rolled map on his back, a heavy signal pistol in his hand. The owner chose the armour on 2027-01-01 ("Armor 1", of three); it keeps its own colours. His men are brown, as it is: so the coat is one large, calm, black shape from its high collar to the calf, the pale breast and the mask show in its opening, nothing of it comes before the mask, and two of War's standards stand where he commands from. He stands behind his men.

| Order | What you see | What the body does |
|---|---|---|
| **Signal Shot** | A smoking ball climbs, falls and opens as dark red-brown smoke at the first circle. Shells throw mud up out of each circle in turn. | Raises the pistol high and fires. |
| **Forward** | Eight shields come out of the dust at the far end, side by side, and press a low wave of mud before them. | Sweeps his arm down the strip. |
| **Pistol** | A flash, flat smoke along the lane, and a dark iron ball one can follow. | Aims along the lane; the shot jolts his shoulder. |
| **Step Back** | Mud flies off his boot in a low fan. | Kicks, turns and walks behind his men. |
| **The great weapon** | Poles with one, two or three black cloths shoot up out of his smoke along the middle of each strip. The strip struck next is the strongest red. A flash behind the hill, then the strip goes up in mud. | Points back at the weapon over the hill and brings his arm down before him. |
| **Half health** | The map falls in two pieces. | Takes the map from his back and tears it apart. |

**The Warlord**, in his arena:

| Attack or thing | What you see | What the body does |
|---|---|---|
| **Sword Chain** | Three wide steel arcs, each throwing a curtain of sand at its edge. The third is lower and goes half around him. | |
| **Shield Charge** | Two waves of sand rise from his shield, as wide as the marked lane, and fall behind him. | Runs head down behind the shield. |
| **He crashes into a gate** | Bars bend around his shield, and one of his Guard plates tears off and stays in the sand. | Reels for 2.5 seconds. |
| **Guard** | One thick iron plate for each stack, buckled over chest, back and shoulder. None left: bare armor. | |
| **Deflect** | Your shots stop dead on the shield in a fan of short sparks and fly straight back. | Bends his knees behind the shield. |
| **Volley** | Two sections of soldiers stand and draw. Black arrows cover both marked quarters and stay standing for 2 seconds. | Points his sword at you for 3 seconds. |
| **Siege Standard** | A black banner, 4 meters tall. While its volley is marked, the cloth pulls toward the soldiers who shoot. Broken: the pole falls. | |
| **Make Way** | A whirling wall of sand, knee-high, exactly as wide as the ring, with streaks of steel in it. | Spins and walks at you. |
| **A new life** | Grey stone grows up from his boots. Cracks run through it; then slabs fly 8 meters, and his plates are whole again. | Leaps to the middle and freezes. |
| **Kingsfall** | Arrows from the whole army cover all sand except the middle stone. Then he splits that stone; its pieces tip up and sink back. | Sword held high, then straight down. |
| **The four gates** | Whole: straight iron bars. Shaking, with dust trickling: it will stop him. One crash: bent. Two: torn open on one hinge, useless. | |

**A new life, since 2026-12-30:** his stone is dark granite, and in its last second the cracks open and glow a dull orange. The coordinator
decided it and told the owner on 2026-12-30; the owner may still say no.

### The siege's weapons

They stand in the pits of floors 4 to 7 of War's Quest dungeon, the siege. The same weapons stand still on any other battlefield. The order is the
coordinator's of 2026-12-31; the words below are new, and the owner has not read them yet. Nothing burns but powder and pitch.

| Weapon | What you see | What it does as it fires |
|---|---|---|
| **Bombard: the shot** | A tongue of fire and, lying flat before the muzzle, a cloud of powder smoke. The iron ball comes low and fast with a dull streak behind it. It strikes at a slant: a furrow, and the mud flies on ahead of it in a fan. | Is kicked back 40 cm, its muzzle jumps, the posts behind it give. It creeps forward again. |
| **Catapult: three stones** | Dust and rope fibres are beaten off the beam. Three stones climb side by side, shedding earth, and drop one after the other. Each throws a crown of mud straight round itself, sits in its hole for two seconds and sinks. | The arm strikes up against the beam and quivers; the frame jolts. It is wound down again slowly. |
| **Trebuchet: the burning bale** | It is set alight in the sling. It comes high and slow, fire streaming back, black smoke along its way, a large shadow under it. It breaks, and burning straw runs out to the circle's edge. There it burns knee-high for three seconds, for as long as it hurts. | The long arm swings over, the box of stones drops and swings out. The empty sling hangs until it is wound down. |
| **Bombard, destroyed** | Its powder blows up: one orange flash, scraps of iron, smoke that stays low and is gone in two seconds. Beams and sprung hoops lie to both sides of the split barrel. | |
| **Catapult or trebuchet, destroyed** | No fire. The wood lets go under its load: splinters as long as an arm, one body of dust. Beams, wheels and stones turn over in the air and lie beside the broken frame. | |

Every shot darkens the ground under it, the more the lower it is. Mud and water never stand higher than your knee a third of a second after the strike.

### What dungeon modifiers put into the world

| Modifier | What you see | Needs |
|---|---|---|
| **Supply Lines** (no rule built yet) | Two of your soldiers pull an oak wagon on ropes. Hit: arrows stick, canvas tears. Destroyed: a broken axle, rolling barrels, a heap. | BOTH |
| **Siege Lines** | A row of sharpened stakes, crossed beams and wagon wheels, higher than a man. The gap: two posts with black cloth. Never destroyed. | MODEL |
| **Battlefield Relic of Fury** | A notched sword, taller than you, stuck in a stone block. Used: the blade breaks, and the stump crumbles. | BOTH |
| **Battlefield Relic of Haste** | A war drum, chest-high, on crossed poles. Used: one beat, dust jumps, the skin tears and the poles fall. | BOTH |
| **Battlefield Relic of the Bulwark** | A giant shield leaning on heaped earth. Used: it falls on its face and breaks into planks. | BOTH |
| **Spirits a relic calls** | Soldiers grey from head to foot, as if dug up. Dust runs off them at every step. | EFFECT |
| **War Banner** | A tall pole, cloth tied up. Planted: blue-grey cloth drops; small flags mark the edge 12 meters away. Held: a second cloth unrolls. | BOTH |
| **Warzone Control Points** | A flagpole in a ring of sandbags. While you stand there, black cloth sinks and blue-grey climbs; at the top the point is yours. | BOTH |
| **The shortcut a point opens** | A gate of heavy planks. Point taken: its ropes tear, and it falls flat and becomes the floor. | MODEL |
| **Artillery Strike** | A shadow grows in the marked circle. A man-high boulder lands, bursts and throws earth to the circle's edge; a hollow stays. | BOTH |
| **Field Medic** | A frame of clay jars on its back, pale cloth above. A jar breaks; milky steam rolls 6 meters to those it heals. | BOTH |
| **Commander's Aura** and **March of Progress** | A black pennant on the leader's back. March of Progress: an iron plate hangs there instead, and flies to you when it dies. | MODEL |
| **Royal Guard** | It blows a horn. Dust bursts left and right, and two guards step out with shields touching. | EFFECT |
| **Blood-Forged Champions** | Iron from each soldier who dies near it flies to it and hangs there. At the third piece it straightens up, larger. | BOTH |
| **Morale Break** | Fleeing soldiers throw their shields away. When they return, a horn sounds and dust rises where they come in. | BOTH |
| **Forced March** | Stand still for 3 seconds, and black arrows strike the floor around your boots, one more each second. Move, and they stop. | EFFECT |
| **Blood Debt** | Each quarter paid ties a strip of blue-grey cloth to you. Unpaid at the last boss: torn leather ends hang from your arms. | EFFECT |
| **Fog of War** | Brown powder smoke stands 10 meters around you and drifts. Enemies step out of it. | EFFECT |

### Signs on enemies from enemy modifiers

| Modifier | What you see | Needs |
|---|---|---|
| **Commander** | The black pennant on its back. Everyone it drives on kicks up dust at every step. | MODEL |
| **Drums of War** | A drum on its back that beats by itself. Dust hops off the floor 4 meters around at every beat. | BOTH |
| **Battle Cry** | It lifts a horn. A ring of dust runs 6 meters out; if it reaches you, a chalk-white stripe lies across you for 5 seconds. | BOTH |
| **Shield Wall** | Small round shields hang all over it. Shots stop on them with sparks or stay stuck; your blade goes past them. | MODEL |
| **Phalanx** | Spears stand up from its back, one for every enemy near it. Pull them apart, and they drop one by one. | MODEL |
| **Artillery Barrage** | A short iron tube on its back coughs three times. Three iron pots fall into the marked circles: pale flash, earth, scraps. | BOTH |
| **1 On 1** | Crossed pikes shoot up around you both; only shots pass. Its allies inside die, their weapons fly to it. Afterwards the pikes fall outward. | BOTH |

**Only numbers, so no look of their own:** Armored Juggernaut and Battle Scarred. Their names stay on the enemy's panel.

---

## The Void

**Style, as you approved it:** slimy black, wet, with violet light only at edges and deep inside; teeth of pale bone; no pink, and no red, because red is for warnings.
The seven forms keep their meanings: threads drag, a tear cuts, a hole stays, an arm holds, an eye watches or curses, a mouth eats, shards wound.
**Two signs are used everywhere here.** Black skin over a closed mouth means: you cannot use skills. A pale, clean stone with white light means: here you are safe.

### Enemies

| Attack | What you see | The body |
|---|---|---|
| **Voidling: bite** | A small mouth of slime snaps shut in front of it. Three drops fall. | Throws its whole head forward. |
| **Voidling: clings to you** | It leaps and wraps its arms around your back or leg. Its eye looks at you while it holds on. | Hangs there and pulls itself tighter. |
| **Voidling: falls off in light** | It dries up, turns grey, lets go and breaks on the floor. | Curls up like a dead spider. |
| **Rift Duelist: cut and kick** | A thin black scratch in the air; for the kick, a low splash. | One sword, then a low kick, in turn. |
| **Rift Duelist: circles you** | A thin wet line follows its feet, so you see which way it runs. | Runs bent low, always facing you. |
| **Rift Duelist: Twin Cut** | It rolls in, and one long tear opens across the circle. Half a second later a second tear crosses the first. Both close like eyelids. | Rolls, cuts left, cuts right, then stands bent and open to you. |

The third creature (the Angler) and the boss of the last floor (the Watcher) get their lines when you have answered the page about them.

### The Void Nexus

| Part of the fight | What you see | The body |
|---|---|---|
| **The steady pull** | Thin threads run from your feet to its mouth. On a lit seal they snap. | The mouth breathes in slowly. |
| **Smash** | The great arm falls. The floor breaks in a wedge, and slime flies to the edge of the marking. | One arm far up, a short stop, down. |
| **Every third Smash** | Both arms fall. A ring of small mouths bites once out of the floor around it. | Rises first, so you see it is the other one. |
| **Black Shot** | A black ball with an eye in it rolls out of the mouth and down its lane. The floor is dark behind it for a moment. It bursts at the wall. | The mouth closes, swells and spits. |
| **Erase** | An eye on its back turns to you. In the wedge the floor peels off like skin; under it, rows of teeth chew for 30 seconds. At the end the skin closes again. | The arm on that side draws a line through the air. |
| **Devour, 5 seconds before** | Light runs around the edge of each lit seal. All eyes of the boss open. | Leans back; the mouth opens as wide as it can. |
| **Devour, the drag** | Threads take everything on the floor. Dust, slime and stones flow to the middle. | Both arms claw the floor toward itself. |
| **Devour, the hit** | Teeth as tall as you come up through the whole floor and close; only the lit seals stay clear. Then everything sinks. | The mouth slams shut. It hangs down, tired, for 3 seconds. |
| **Roars at 60% and at 25%** | A dark ring of air goes out. At 60% new eyes open all over it. At 25% a second mouth tears open across its back. | Rises on both arms. A layer of black skin covers it while it takes little damage. |
| **Its voidlings** | An arm lifts each one out of a dark seal by the neck and sets it down. | |
| **Its death** | All eyes close, one after another. The body falls in on itself and is pulled into its own mouth; a tear is left, and that is the way out. | |

| Thing in its room | What you see |
|---|---|
| **Seal, lit** | A round, pale stone in the floor with carved rings and white light in them. The slime keeps away from it. |
| **Seal, dark** | The same stone, cracked and grown over with black skin. A closed eye lies in the middle. |
| **Seal, lit again** | The skin tears, dries and falls off; the light comes back from the edge inward. |
| **The room** | A round floor of worn dark stone, torn off at the edge and held by huge arms over a violet depth. Nothing stands on it. |

### What dungeon modifiers put on the floor

| Modifier | What you see | |
|---|---|---|
| **Portal Unleashing** | A broken stone arch with teeth on its inner side and a tear between the pillars. Before a creature comes, an eye looks out of the tear, then two arms push it apart. Never destroyed. | BOTH |
| **Grasping Tentacles** | Waiting: a crack with four arms, tips feeling over the floor. Grabbing: they shoot up around your legs, to the hip. After 1.5 seconds they slip off and lie limp until they can grab again. | MODEL |
| **Singularity Wells** | A black ball full of closed eyes hangs low over the floor and swells like a heart. Threads pull you; small arms hold your ankles. Projectiles bend toward it. | BOTH |
| **Anti-Magic Zones** | One great closed mouth lies in the floor, with black skin grown over it. Try a spell there and the skin bulges. | EFFECT |
| **Those in the Dark, chasm** | A real hole, 4 meters wide, with torn edges, wet folds going down and dim violet mist far below, with no bright spot. The floor round it has sagged and cracked. As far as it pulls you, 8 meters, shadow and dust run toward it in long streaks, with thin violet threads among them. | EFFECT |
| **Those in the Dark, the floor you fall to** | Thick, deep purple fog lies beyond the 10 meters you see, in billows 3 to 6 meters large that roll slowly, lighter violet on one side and darker on the other. Its edge is uneven, wisps drift 3 meters into the clear ground at knee height, and a thin veil lies over the ground round you. Red warnings are seen through it. | EFFECT |
| **Light places** (every Void floor) | A beam of searing light from above, seen from afar: a thin, nearly white line that fades out toward its outline, in a wide, faint shaft of warm white with a little gold and motes rising in it. Where it stands the stone is seared pale; its light lies on the floor as far as it takes voidlings off and ends in a thin broken line. (Until 2026-12-30: a small pale stone with light as high as your knee, which was built as rings of an impact.) | EFFECT |
| **The Hollow's seals** (the Void's Quest dungeon) | A slab of black, worn stone let into the floor, 4 meters wide, with carved rings, channels between them and an eye in the middle. Violet light fills the lines from the rim inward while you hold it, a ring as each wave comes. The eye is open while the seal is, a slit of violet in it, and shuts with it; then every line is lit, pale and still. | EFFECT |
| **The Blackest Shadow** | A small pale light floats at your shoulder. Beyond it everything is black. What steps into it comes out of the dark dripping. | BOTH |
| **Void Parasite** | The dead enemy swells and splits, and a voidling climbs out. | EFFECT |
| **Mind-Shattering Illusions** | An enemy like the others, but it casts no shadow. One hit, and it falls apart into black drops. | EFFECT |
| **Insanity Bursts** | For 3 seconds, eyes open around you in the air and come nearer. Then they shut: black skin covers your mouth, or you go down on one knee, or your minions' eyes turn violet. | EFFECT |
| **Nothing Is Forgotten** | A violet light leaves each dead enemy and runs under the floor to the stairs. On the last floor the boss has more open eyes the more it was fed, ten at most. | EFFECT |

**The Nihil's Embrace** and **Shadowy Enemies** only change numbers and put nothing on the floor.

### What enemy modifiers show

| Modifier | What you see | |
|---|---|---|
| **Void Twin** | The enemy tears down the middle, threads between the halves; each half grows into a whole one. | EFFECT |
| **Void Rift** | A tear opens flat in the floor under you and grows teeth. It bites until it closes. | EFFECT |
| **Nullification Field** | A thin, half clear black skin stands around the enemy like a tent, closed mouths along its foot. | EFFECT |
| **Crawling Insanity** | Small violet eyes crawl over your arms, or over your minions. | EFFECT |
| **Echoes of the Void** | A small mouth on the enemy swallows a part of each hit. Three seconds later it spits it at you as one black drop. | EFFECT |
| **All Consuming** | Black shards stick in you, violet veins around them. | EFFECT |
| **Touch of Nothing** | A black hand print on your chest. When you would gain a buff, the hand closes over it. | EFFECT |
| **Corrupted** | A puddle of thick slime creeps out from its feet, with small bubbles that look like closed mouths. | EFFECT |
| **Event Horizon** | A hole opens where it died. Gold and items slide into it on threads; then its teeth bite shut. | EFFECT |

---

## For all four

These can appear in every dungeon, so none belongs to one Cataclysm. **The same everywhere:** the shape, the place on the body and the moment. **Dressed by the dungeon's Cataclysm:** only what flies off: sparks (Demonic), brown dust (War), grey ash (Death), black slime (the Void).

| On an enemy | | What you see everywhere |
|---|---|---|
| **Commander** (War's own, but others give it too) | EFFECT | A black pennant on the back means "leader". Everyone it drives faster kicks up sparks, dust, ash or slime at the heels. |
| **Horde Leader** | EFFECT | Two crossed black pennants on the back. When it dies they snap, a ring runs outward, and everyone it reaches is faster for 5 seconds. |
| **Phasewalker** | EFFECT | It is gone between two steps. Its empty outline hangs for a blink where it stood; a small puff shows where it stands now. |
| **Shielder** | EFFECT | A thin, clear shell close around the body. Blows crack it, it falls off in pieces, and it closes again from the feet up. |
| **Thorns of Glass** | EFFECT | Clear glass splinters stand out of back and shoulders. When it strikes back, one shoots at you. They grow again: hit when they are gone. |
| **Unyielding** | EFFECT | Heavy iron rings on both ankles. A stun, push or pull breaks on them with one hard spark, and it does not move. |
| **Perfect Aim** | EFFECT | Two white points of light in the eyes that never leave you. |
| **Overpowered** | EFFECT | Each of its blows lands with a hard white flash, larger than any other enemy's. |
| **Bloodthirsty** | EFFECT | When it wounds you, a few dark drops fly from you into its mouth. |
| **Relentless** | EFFECT | Its open wounds slowly close while you watch. Only its name tells you more. |
| **Titanic Resolve** | none | Only more health: its name is enough. |

| Hunting you through the dungeon | | What you see everywhere |
|---|---|---|
| **Corrupted Stalker** | EFFECT | A glowing red aura (yours), close around body and gear, embers rising, no ring on the floor. Red in every Cataclysm, skills unchanged. |
| **Your corrupted double** | EFFECT | The same red aura, but it is you: your gear, your weapons, your walk. Only the eyes are empty and red. |
