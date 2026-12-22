# SPDX-License-Identifier: AGPL-3.0-or-later
"""SOTN Ultimate: the familiars' subtitle lines (tools/gen_subtitles.py).

Text, page breaks and page starts from the SOTN Ultimate add-on by Gerardo
(aquagon-drag, sotn-ultimate-v2: src/servant/mod_sub_<familiar>.h, its
JP-dub column; his transcripts of the Japanese takes), used with credit;
wording approved by the 2026-12-11. The voices (XA ids 0x4xx) stay up
for their JP take's length (build/us/jp_dub) + 20 frames; the call-outs
(sound ids 0x8xx) for his hold. Shown with the JP dub only, any area,
over the familiar.
"""

# (id, frames, text or [(start frame, page text), ...])
FAMILIAR_LINES = {
    # the Faerie (tt_002)
    "faerie": [
        (0x472, 337, 'I thank you from the bottom of\nmy heart for giving me life.'),
        (0x473, 185, 'Everything is for the sake\nof my master...'),
        (0x476, 80, "Let's do our best."),
        (0x479, 146, "Let's work hard again today."),
        (0x47A, 161, 'This wall looks suspicious...'),
        (0x48A, 258, 'You know, this looks\nkind of fishy...'),
        (0x48E, 178, 'You could slip through this\ngap if you turned into mist.'),
        (0x492, 264, [(0, 'Remember that some animals\nare fine even'), (160, 'in pitch-black darkness.')]),
        # her item call-outs (sound ids 0x885-0x888, her JP bank's takes;
        # from the clips' order; wording 2026-12-14)
        (0x885, 72, 'Healing!'),
        (0x886, 60, 'Potion!'),
        (0x887, 84, 'Regeneration!'),
        (0x888, 90, "I'm out of medicine!"),
    ],
    # the Demon (tt_003)
    "demon": [
        (0x4E8, 218, 'Pleased to meet you, Master.\nNow, let us go.'),
        (0x4ED, 189, [(0, 'I apologize\nfor making you wait.'), (124, 'Now, let us go.')]),
        (0x4EE, 281, [(0, 'Hmm, why is there\na switch here?'), (200, 'Shall I try pressing it?')]),
        (0x4EF, 225, "Hmm? This switch still\nhasn't been pressed."),
        (0x8A1, 60, 'Go!'),
        (0x8A2, 72, 'Die!'),
        (0x8A3, 112, 'Fire Spear!'),
        (0x8A4, 112, 'Frost Spear!'),
        (0x8A5, 128, 'Lightning Spear!'),
        (0x8A6, 92, 'Thunder Blade!'),
        (0x8A7, 60, 'Take this!'),
    ],
    # the Sword (tt_004)
    "sword": [
        (0x4FB, 136, 'Do you possess\nthe capability to wield me?'),
        (0x4FC, 178, "I shan't allow you\nto hold me back."),
        (0x4FE, 386, [(0, 'Such wonderful skills.'), (124, 'I acknowledge you as my master\nand will lend you my strength.')]),
        (0x4FF, 81, "'Tis an honor."),
        (0x8B2, 60, 'Cut!'),
        (0x8B3, 60, 'Cleave!'),
        (0x8B4, 128, 'There is nothing I cannot cut!'),
        (0x8B5, 80, 'Darkness Edge!'),
        (0x8B6, 196, 'A hundred blades made\nunto one... Gather here!'),
    ],
    # the Nose Demon (tt_006)
    "nosedevil": [
        (0x45E, 592, [(0, 'Hellooo, everybody!\nHow are we all doing tonight?'), (216, "Hm? You're my master? Huh...\nI'm way better-looking."), (496, "Okay, let's roll!")]),
        (0x45F, 597, [(0, 'And a big hello to all the\nhigh school girls out there!'), (320, "Hm? You're my master?\nHuh... I'm way prettier."), (496, "Okay, let's roll!")]),
        (0x464, 455, [(0, 'Castlevania fans everywhere,\nthanks for waiting!'), (284, "C'mon, Al-baby, chop chop!")]),
        (0x465, 272, "Ta-da-daaa! Let's get\nthis show on the road!"),
        (0x466, 456, [(0, 'Ooh, a switch\nin a place like this?'), (240, "And now, this week's\nbig feature..."), (372, 'Boop!')]),
        (0x467, 397, [(0, "Oh my, nobody's pressed\nthis switch yet!"), (244, 'Here we go... Boop!')]),
        # his idle lines (about 5 minutes standing still; the PSP English
        # takes are silent): wording 2026-12-14
        (0x46C, 148, "I'm kinda bored, y'know..."),
        (0x46D, 129, "Isn't there anything to do?"),
        (0x8AB, 92, 'Drop dead!'),
        (0x8AC, 88, 'Burn to ashes!'),
        (0x8AD, 80, 'Freeze!'),
        (0x8AE, 108, "I'm gonna shock ya!"),
        (0x8AF, 100, 'Lightning Lance!'),
        (0x8B0, 100, 'This is kinda weird!'),
        (0x8B1, 60, 'Destroyed.'),
    ],
    # the Half-Faerie (tt_005)
    "sprite": [
        (0x4A1, 297, [(0, "I've been looking forward\nto this since I was an egg!"), (152, "I'll do my best\nfor you, Alucard!")]),
        (0x4A4, 140, "Let's do our best, Alucard!"),
        (0x4A5, 79, 'Go, go!'),
        (0x4A7, 132, "OK, let's give it our all!"),
        (0x4A8, 214, 'There is...\nsomething behind this wall!'),
        (0x4B8, 264, 'This clearly looks fishy.\nWhat do you think?'),
        (0x4BC, 220, "You'd surely be able\nto enter this gap as mist."),
        (0x4D4, 378, [(0, "Um, it's so dark\nwe can't see anything."), (156, 'You should transform into\nTHAT in moments like this!')]),
    ],
}
