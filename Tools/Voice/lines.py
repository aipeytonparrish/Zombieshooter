# Every spoken line of the game: who says it, how, what the subtitle is and, where it differs, what is said aloud ("subtitle => said").
# The game finds a line by its subtitle without numbers and points (ZSVoices.cpp does the same), whole first, then sentence by sentence.
#   python Tools/Voice/lines.py SPEAKER        the text to send, in parts of about 2,200 letters
import re, sys, json

def key(s):
    s = re.sub(r"\d+ ?(metres|meters|seconds|degrees)?", " ", s.lower().replace("'", "").replace("\u2019", ""))
    return re.sub(r" +", " ", re.sub(r"[^a-z ]", " ", s)).strip()

NAMES = {"mako": ["Brick", "Doc"], "brick": ["Mako", "Doc"], "doc": ["Mako", "Brick"]}
SIDES = ["front", "front left", "front right", "left", "right", "back left", "back right", "behind us"]

def squad(me):
    fight = []
    for s in SIDES:
        fight += [f"Contact {s}. => Contact, {s}!", f"Two, {s}. => Two of them, {s}!", f"Three, {s}. => Three, {s}!", f"Contact, several of them, {s}. => Contact! Several of them, {s}!"]
    for n in NAMES[me]:
        fight += [f"{n} is down! Man down!", f"We've lost {n}. He's gone.", f"Moving to {n}.", f"{n} is back up."]
    if me == "doc": fight += ["Doc moving to Mako. Cover me!", "Doc moving to Brick. Cover me!", "Doc moving to One. Cover me!"]
    twice = ["Reloading!", "Reloading, cover me.", "Got one.", "He's down.", "Got him.", "One down.", "Grenade! Move!", "Grenade on us! Get clear!", "I'm hit! Still in it.", "I'm hit! I'm hit bad!", "Moving.", "Roger, moving up."]
    fight += twice + [t + " ##2" for t in twice] + ["I'm up. Thanks, One.", "Check your fire!", "Friendly! Watch your fire, One!", "RPG! On the roof! Move!", "RPG! RPG! Get out of there!",
        "One, you're hit bad! Get behind something!", "One's hit! Covering!", "They're falling back!", "He's running for his friends. Stay on them.", "They're pulling back. Keep the pressure on.",
        "Flanker! He's working round behind us!", "Flanker, right side! He's going round on your right!", "Flanker, left side! Watch your left!", "Charge on the mast. Seven seconds. Move!",
        "Fuse is lit. Twenty five seconds. Get out of here!", "South! They're crossing the gully!", "North side, in the trees!", "East! Open ground, east!", "Trucks up the valley. Far side of the pad!",
        "Flash out!", "We're in. Clear.", "Civilian! Stay down! Stay down!", "Check fire! Check fire! That is a civilian!", "Civilian down. They are firing through their own people.",
        "He has seen us! He is running, telephone in his hand! Stop him!", "Behind us! Rifles, coming through the crowd. Watch what is behind them.", "Engines! Pickups, coming round the corner. Get to cover, now!",
        "Another pickup! Same road!", "They know we're here. Whole village is waking up.", "They know we're here. The whole village heard that.", "More of them coming in from the east side. Watch the flank.",
        "Men coming down from the compound.", "They're sending men out from the barracks."]
    low = ["Clear.", "No movement.", "We're clear, One.", "Clear here.", "Good kill, One.", "He's down, One.", "Nice shot.", "On you.", "Roger, moving with you.", "Holding here.", "Roger, holding.", "Stacking up.", "Set.",
        "Can't get there, One.", "Door's barred. Stand clear, I've got it.", "They heard something. Hold up.", "One of them is coming to look. Stay low.", "Muzzle, One! I'm on your side.", "Off me, One. Watch your muzzle.",
        "Friendly! Get your barrel off me.", "That's a civilian, One. Muzzle off him.", "Civilian! Lower it, One.", "He's not a threat. Watch your muzzle.", "Hands where I can see them. Stay on the floor.",
        "Civilian here, he is clean. Moving past him.", "Village off our left, people round a fire. They are not his. Watch your fire, Kestrel.", "Weapons tight. We shoot when you shoot.", "Quartermaster is down.",
        "This is his room. Records are on the table.", "This is the room. The doctor is in the corner, alive.", "Anchor, Kestrel. One is down. I say again, Kestrel One is down.", "Anchor, Kestrel. The doctor is dead. We lost him.",
        "That is him. That is him. Take him when nobody is behind him.", "The pack is right. The face is not. Leave him.", "Could be his brother. Wrong pack. Keep looking.", "Not him.",
        "Street ahead just emptied. Shutters down, nobody about. I do not like it."]
    return [("[shouting] [urgent]", fight), ("[softly] [tense]", low)]

ROOF = [("[tense] [firm voice]", [f"{s} of the bomb, 1 degrees, about 1 meters, {h}. => {s} of the bomb, {h}." for s in ("Right", "Left") for h in ("higher than you", "well below you", "about your height")]
    + [f"Beyond the bomb, 1 degrees, about 1 meters, {h}. => Beyond the bomb, {h}." for h in ("higher than you", "well below you", "about your height")]
    + [f"Shot! {s}. Look for the flash." for s in ("Right of the bomb", "Left of the bomb", "Beyond the bomb")] + [f"{n} is hit! {n} is down!" for n in ("Doc", "Brick", "Tanner")]
    + ["Doc is on the bomb. He needs three minutes. Intercepts say two rifles, somewhere they can see him. Watch roofs and open windows. Range and wind are in your glass: hold over, and hold into it.",
       "They have seen your flash. They are looking for you now. Get down behind the edge between shots!", "One more like that and they will know where you are.", "Good hit. He is down. One more out there.",
       "Both down. Doc says the wire is cut. Nice shooting, One."])]

ANCHOR = [("[calm] [professional]", ["Kestrel, Anchor."] + [f"{m}, a {c} pack on his back." for m in ("An older man, grey beard", "A young man, no beard", "A man of about forty, dark beard") for c in ("red", "blue", "yellow", "black")] + [
    "He has the trigger on his telephone.", "He is somewhere in the marked streets.", "Weapons tight: those are families.", "He is on the telephone now. Within 1 meters of the mark. => He is on the telephone now. Your mark is fresh.",
    "Good hit. The bomb is dead without him. Get that telephone: whoever gave it to him is the last number he called.",
    "We have the number. It is ringing in a walled yard, marked now. A dozen rifles round him. Everyone in that yard is his. Everyone outside it is not.",
    "That is him. Car is on the corner, engine running. His friends are on their way, so do not stroll.", "Convoy is finished. Your car is coming round to the corner. Get in it.", "Kestrel is clear. Nobody in that street will ever know.",
    "Kestrel, Anchor. You're on the ground. Village is north. Up the track is quick and open. The orchard on your left is slow, and quiet.", "Their net just went quiet. Fewer of them will know where to go.",
    "We can see that one from here. No heavy guns for whoever comes after you.", "That phone called him an hour ago. He is in the main house, upstairs.", "That phone called him an hour ago. He is in the guest house, north-west corner.",
    "That phone called him an hour ago. He is in the barracks, back room.", "East gate is the short way, and they know it. Men at the crossing. More on foot behind you.", "Copy EMBER. The whole room just stood up. Come on home, Kestrel. => Copy Ember. The whole room just stood up. Come on home, Kestrel.",
    "Kestrel, Anchor. Radio check. Kestrel, respond. ... Nothing heard.", "There will be another one. Next time, sooner.", "Closer than I like. Good work, Kestrel.", "They went home for lunch and never knew. Good work, Kestrel."])]

LONGBOW = [("[calm] [relaxed]", ["Longbow has your strobe. 1 seconds. They will come from every side, Kestrel. Use the walls. => Longbow has your strobe. I am inbound. They will come from every side, Kestrel. Use the walls.",
    "Longbow sees violet smoke. 1 seconds. They will come from every side, Kestrel. Use the walls. => Longbow sees violet smoke. I am inbound. They will come from every side, Kestrel. Use the walls.",
    "Longbow copies JACKPOT. I am holding down the valley. Get to the farm across the gully and mark it for me. => Longbow copies jackpot. I am holding down the valley. Get to the farm across the gully and mark it for me.",
    "Kestrel, Longbow. Coming up the river. Thirty seconds. Keep that pad clear.", "Right gun is hot. Keep your heads down.", "Longbow is on the deck. Move, Kestrel, move!", "Copy, gun is cold. They are all yours, Kestrel.",
    "Your word. Right gun, clear to fire.", "Three on the track post. Right gun, clear to fire.", "Everybody in. Longbow is lifting."])]

ONE = [("[low voice] [firm]", ["Anchor, Kestrel. JACKPOT. We have the doctor and he can walk. Coming out east. => Anchor, Kestrel. Jackpot. We have the doctor and he can walk. Coming out east.",
    "Anchor, Kestrel. JACKPOT. We have the records. Coming out east. => Anchor, Kestrel. Jackpot. We have the records. Coming out east.",
    "Anchor, Kestrel. EMBER. All four of us and the doctor, coming home. => Anchor, Kestrel. Ember. All four of us and the doctor, coming home.", "Anchor, Kestrel. EMBER. All four of us, coming home. => Anchor, Kestrel. Ember. All four of us, coming home.",
    "Anchor, Kestrel. EMBER. We are coming home short. => Anchor, Kestrel. Ember. We are coming home short.", "Anchor, Kestrel One. EMBER. I am the only one coming home. => Anchor, Kestrel One. Ember. I am the only one coming home."])]

SPEAKERS = {"mako": squad("mako"), "brick": squad("brick"), "doc": squad("doc"), "mako_roof": ROOF, "anchor": ANCHOR, "longbow": LONGBOW, "one": ONE}

# ---- The second sitting: what the first one left out --------------------------------------------------------------------------------
def rest(ride):
    return [("[firm]", ride + ["One, we need to move.", "Eyes up, One.", "Clock's running.", "Moving to One.", "One is back up.", "Mag! Here, take two.", "The rest are running. Leave them."]),
            ("[shouting] [in pain]", ["I'm hit. I'm down. One, I need you."])]
RIDE = ["Cannot see past the first wall. Families in there. Know what you shoot at.", "Goggles down. Lamps on in the village, families in there. Watch your shots.", "Cook fires going. Families in there. Watch your shots.",
    "Village is waking up. Families in there. Watch your shots."]
ANCHOR_B = [("[calm]", ["Kestrel, Anchor. The Quartermaster has the valley's doctor with him, to patch his wounded. Which house, we do not know. Bring him out alive.",
    "Kestrel, Anchor. The Quartermaster is in the compound, and his records are with him. Which house, we do not know.", "Copy COPPER. => Copy, Copper.", "He is in the main house, upstairs.", "He is in the guest house, north-west corner.",
    "He is in the barracks, back room.", "Radio mast is in the north-west corner, arms store by the east gate.", "Your call, Kestrel.", "He moves every night: main house, guest house or barracks.", "Check them all.",
    "Radio mast in the north-west corner, arms store by the east gate."]), ("[angry] [firm]", ["Kestrel, Anchor. Cease fire, cease fire. You have killed a civilian. This operation is over.",
    "Kestrel, Anchor. Cease fire. That is twice into civilians. This operation is over."])]
LONGBOW_B = [("[calm]", ["Kestrel, Longbow. Over the last ridge. One minute out.", "Gun is cold. River bed, right side. Three of them, forty metres, and they have seen us.", "Post is down. River bed, right side. The village will have heard that.",
    "Dust coming up. Ten feet. Five."])]

# ---- The other side, in its own tongue (the subtitle is the English) ---------------------------------------------------------------
SHOUTS = ["There! By the wall!", "They're here! Get up, get up!", "Soldiers! Shoot!", "Over there, in the open!", "Reloading! Cover me!", "I'm empty! Cover!", "Magazine! Keep shooting!", "Grenade! Throwing!", "Take this! Grenade!",
    "They got him! He's down!", "Brother's hit! Help him!", "Man down! Man down!", "He's dead! Fall back to the house!", "Too much fire! Stay down!", "I can't get up!", "Where are they shooting from?",
    "Up! To the walls! To the walls!", "Wake up! Soldiers outside!", "Go round! Go round the side!", "I'm going round, keep him down!", "Get on his side, quick!"]
DARI = ["آنجا! کنار دیوار!", "آمدند! برخیزید، برخیزید!", "عسکرها! بزنید!", "آن طرف، روی میدان!", "شاجور بدل می‌کنم! مرا پوشش بده!", "مرمی‌ام خلاص شد! پوشش بده!", "شاجور! فیر کنید، بس نکنید!", "بم دستی! می‌اندازم!", "بگیر! بم دستی!",
    "زدندش! افتاد!", "برادر زخمی شد! کمکش کنید!", "یک نفر افتاد! یک نفر افتاد!", "مُرد! پس بروید طرف خانه!", "آتش زیاد است! سرتان پایین!", "بلند شده نمی‌توانم!", "از کجا فیر می‌کنند؟",
    "بخیزید! سر دیوارها! سر دیوارها!", "بیدار شوید! عسکرها بیرون‌اند!", "دور بزنید! از پهلو بروید!", "من دور می‌زنم، نگذار سرش را بلند کند!", "از پهلویش بروید، زود!"]
ARABIC = ["هناك! عند الجدار!", "وصلوا! قوموا، قوموا!", "جنود! ارموا!", "هناك، بالمكان المكشوف!", "أبدّل المخزن! غطّوني!", "خلصت ذخيرتي! غطّوني!", "مخزن! لا توقفون الرمي!", "رمّانة! أرميها!", "خذها! رمّانة!",
    "أصابوه! وقع!", "أخونا انصاب! ساعدوه!", "واحد وقع! واحد وقع!", "مات! ارجعوا للبيت!", "الرمي قوي! خلّوكم تحت!", "ما أقدر أقوم!", "من وين يرمون؟",
    "قوموا! على الجدران! على الجدران!", "اصحوا! الجنود برّا!", "لفّوا! لفّوا من الجنب!", "أنا ألفّ عليه، لا تخلّوه يرفع راسه!", "روحوا على جنبه، بسرعة!"]
def other(said): return [("[shouting]", [f"{a} => {b}" for a, b in zip(SHOUTS, said, strict=True)])]
SPEAKERS |= {"mako_b": rest(RIDE), "brick_b": rest([]), "doc_b": rest([]), "anchor_b": ANCHOR_B, "longbow_b": LONGBOW_B, "longbowtwo": [("[calm]", ["Two is breaking west. We hold behind the ridge until you call."])],
    "doctor": [("[exhausted] [quietly]", ["I can walk. I will stay behind you. Please, go."])], "dari_a": other(DARI), "dari_b": other(DARI), "arabic_a": other(ARABIC), "arabic_b": other(ARABIC)}

# ---- Round 9: the taxi into the city ---
SPEAKERS |= {"anchor_c": [("[calm] [professional]", ["The driver is one of ours. He stops at the kerb, and he was never there."])],
    "mako_c": [("[quietly] [firm]", ["Rifles down, below the glass. Nobody looks twice at a taxi.", "Look at the hands. He will not let go of that telephone.", "This is it. Out, kerb side. Go."])],
    "brick_c": [("[quietly] [dry]", ["Whole city is out today. He could be any one of them."])]}

# ---- Round 9: the lake (STILL WATER) and the hospital (AMBER WARD) ---
HOUSE = ["the headquarters", "the barracks", "the radio hut", "the garage yard", "the cottage"]
WARD = ["the linen store", "the day room upstairs", "the theatre upstairs", "the theatre below", "the office upstairs"]
TEAM_D = [("[whispering] [tense]", ["He sees us. Drop him before he calls it in.", "He never got the word out.", "They found one. Stop him, or we have company.", "That is one each. Shoot when you like.",
    "On him. We shoot when you shoot.", "No shot from here. Move us up."]),
    ("[firm] [urgent]", ["There it is. Kestrel One, that is yours. We have the door."] + [f"Nothing in {w}." for w in WARD] + [f"Try {w}." for w in WARD] + ["It jumped! The clock just lost time.", "Read the notes again.",
    "One more like that and we are all done. Take your time. Not too much of it.", "More of them, coming round the building.", "They are coming back for it. Keep cutting. We have them."])]
LAKE_MAKO = [("[whispering] [firm]", ["That is him. The long coat. That is the colonel."] + [f"He is not in {h}." for h in HOUSE] + [f"Try {h}." for h in HOUSE] + ["Lights out. Somebody will come and see why. Do not be here."]),
    ("[shouting] [urgent]", ["That is the alarm. Weapons free. Everybody in this place is coming."])]
RUSSIAN = ["Вон там! У стены!", "Они здесь! Подъём, подъём!", "Солдаты! Огонь!", "Вон там, на открытом!", "Перезаряжаю! Прикрой!", "Я пустой! Прикрой!", "Магазин! Не прекращать огонь!", "Граната! Бросаю!", "Получай! Граната!",
    "Его сняли! Он упал!", "Нашего зацепило! Помогите ему!", "Человек ранен! Человек ранен!", "Он мёртв! Отходим к дому!", "Плотный огонь! Не высовываться!", "Не могу подняться!", "Откуда они стреляют?",
    "Наверх! К стенам! К стенам!", "Подъём! Снаружи солдаты!", "Обходи! Обходи сбоку!", "Я обойду, прижми его!", "Заходи ему сбоку, быстро!"]
RUS_LOW = ["What was that?", "Who is there?", "I heard something.", "I will go and look.", "It was nothing.", "Must have been the wind.", "Hey! Here is a dead man!", "Alarm! Alarm!", "Who put the light out?", "There! In the dark!"]
RUS_LOW_R = ["Что это было?", "Кто здесь?", "Я что-то слышал.", "Пойду посмотрю.", "Ничего. Показалось.", "Ветер, наверное.", "Эй! Здесь убитый!", "Тревога! Тревога!", "Кто погасил свет?", "Вон! В темноте!"]
SPEAKERS |= {"mako_d": TEAM_D + LAKE_MAKO, "brick_d": TEAM_D, "doc_d": TEAM_D + [("[firm]", ["He had a page on him. It is about the wires.", "Got a page of his notes. It is about the wires."])],
    "anchor_d": [("[calm] [professional]", ["Fifty men and one colonel. He changes his bed every night, so look before you knock. Nobody knows you are there. Keep it that way.", "Good copy, STILL WATER. => Good copy, Still Water.",
        "They are all awake now.", "The boat is in the reeds.", "Move.", "And not a light on.", "Walk out the way you came.", "Trucks on the forest road, coming to the north gate. That is their relief.", "More of them at the north gate.",
        "Kestrel is in the water.", "Let them shoot at the lake.", "They will find out at breakfast.", "They are pulling out, and they have left a bomb in the hospital.", "Nobody has moved the patients.", "Get up that avenue.",
        "They have started the clock.", "Find it.", "And find his notes: whoever wired it wrote it down.", "Good copy, AMBER WARD. => Good copy, Amber Ward.", "Everybody in that building owes you a drink.",
        "Longbow is inbound to the open ground behind it.", "The bomb was the easy part.", "Faster to the door.", "Slower with the wires.", "Steady hands.", "I would let you cut my hair.", "It jumped, and you did not.", "The dark was yours.", "Use more of it.", "Not quiet. But done.", "Nobody heard a thing. I am not sure I did."])],
    "longbow_d": [("[calm]", ["Kestrel, Longbow.", "I have your smoke, and everybody else's.", "Thirty seconds."])],
    "russian_a": other(RUSSIAN) + [("[suspicious] [low voice]", [f"{a} => {b}" for a, b in zip(RUS_LOW, RUS_LOW_R, strict=True)])], "russian_b": other(RUSSIAN) + [("[suspicious] [low voice]", [f"{a} => {b}" for a, b in zip(RUS_LOW, RUS_LOW_R, strict=True)])]}

# ---- The ways in to both ---
SPEAKERS |= {"longbow_e": [("[calm]", ["Kestrel, lake is flat and there is no moon to speak of. Lights are off. Two minutes.", "Ten feet over the water. Out you go."])],
    "mako_e": [("[whispering] [firm]", ["Heads low. No splashing. Make for the reeds.", "Masks off, goggles down. Nobody shoots until One does.", "Hold on. Roadblock at the crossing. We walk from here."])],
    "brick_e": [("[whispering] [dry]", ["Somebody told me this was the warm lake.", "Look at that sky. It is noon, and I cannot find the sun."])]}

# ---- Round 10: lines the screen showed and nobody said (the nudge to get going, the houses in the valley, command's last word on every end page) ---
TEAM_G = [("[firm] [urgent]", ["Dead ahead.", "On your left.", "On your right.", "Behind you.", "Main house is clear.", "Guest house is clear.", "Barracks is clear.", "He is not here.", "Next one.",
    "That leaves the main house, upstairs.", "That leaves the guest house, north-west corner.", "That leaves the barracks, back room.", "Behind us! They are coming back for it!"])]
SPEAKERS |= {"mako_g": TEAM_G, "brick_g": TEAM_G, "doc_g": TEAM_G, "anchor_g": [("[calm] [dry]", ["Those were the people we came for. Remember them next time.",
    "The street is still standing. The man who paid for it still has to answer.", "They were good. Be better.", "Two rounds. I am going to frame that.", "Everybody down there owes you a drink, Kestrel.", "He is still in there. We go again.",
    "The records are still in that compound. We go again.", "We have what we came for. It cost us.", "He is asking when he can go back to his clinic. Good work, Kestrel.", "Every scrap of it, and everyone home. That is how it is done.",
    "Good work, Kestrel. Analysts already have the drive."])]}

# ---- Round 10: the man in the city as he really looks (the first words for two of the three were false) ---
SPEAKERS |= {"anchor_h": [("[calm] [professional]", [f"White beard, {w}, a {c} pack on his back." for w in ("brown shawl", "green vest") for c in ("red", "blue", "yellow", "black")])]}

# ---- Round 10: lost on the way out of the valley, with what they came for in hand ---
SPEAKERS |= {"anchor_i": [("[calm] [dry]", ["You had it in your hands. Next time, bring it home."])]}

# ---- Round 10: the light is what decides the lake, and nobody said so ---
SPEAKERS |= {"mako_h": [("[whispering] [firm]", ["It is lit up like a ball game. Cut the power, and the dark is ours.", "You are standing in the light. Get out of it.", "Too bright here. Shoot the lamp, or go round it."])]}

def parts(who, most=2400):
    """[(text to send, [(key, subtitle, said, take)])]"""
    out = []
    for tag, lines in SPEAKERS[who]:
        text, have = "", []
        for l in lines:
            take = 2 if l.endswith("##2") else 1
            l = l.replace(" ##2", ""); sub, _, said = l.partition(" => "); said = said or sub
            add = (f"{tag} " if not have else " [long pause]\n\n" + tag + " ") + said
            if len(text) + len(add) > most and have: out.append((text, have)); text, have, add = "", [], f"{tag} {said}"
            text += add; have.append((key(sub), sub, said, take))
        if have: out.append((text, have))
    return out

if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8")
    for who in sys.argv[1:] or SPEAKERS:
        for i, (t, h) in enumerate(parts(who)): print(f"=== {who} {i}: {len(h)} lines, {len(t)} letters"); print(t) if sys.argv[1:] else None
