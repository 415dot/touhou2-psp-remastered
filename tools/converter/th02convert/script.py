"""Fits the game's dialogue into the port's text box.

The original shows two lines of 38 equally wide letters. The port's letters have
different widths and the speaker's name has a line of its own, so the lines are
broken again, and introductions move next to the name.
"""

import re

from .pack import plain_text

LINE_MAX = 36  # letters, see LINE_LENGTH in port/src/game/dialogue.cpp
# In front of an introduction, such as "Old Turtle of Wisdom".
INTRODUCTION = "@"

# Introductions end with the name in wide letters.
_INTRODUCTION = re.compile(r"\s*([A-Za-z][A-Za-z ]*?)\s+[\uff21-\uff3a\uff41-\uff5a]+\s*")

# The few places where the wording would be misunderstood today.
_CORRECTIONS = {
    "I'll lick her in no time!": "I'll beat her in no time!",
    "if you get to have conditions": "if you get to set conditions",
}


def _break(text):
    """Into two lines that are about equally long."""
    if len(text) <= LINE_MAX:
        return text, ""
    breaks = [
        i for i, c in enumerate(text)
        if c == " " and i <= LINE_MAX and len(text) - i - 1 <= LINE_MAX
    ]
    if not breaks:
        return None

    def cost(i):
        after_pause = text[i - 1] in ".,!?"
        return max(i, len(text) - i - 1) - (8 if after_pause else 0)

    at = min(breaks, key=cost)
    return text[:at], text[at + 1:]


def arrange(first, second):
    """Takes the two lines of a box as in the game's file, returns the new ones."""
    introduction = _INTRODUCTION.fullmatch(second.decode("cp932", "replace"))
    first, second = plain_text(first), plain_text(second)
    if introduction:
        return first, INTRODUCTION + introduction[1]
    # A number is filled in before the text that starts with spaces.
    joined = f"{first} {second}"
    if second and not first.endswith((".", "!", "?", ")")) and not first.startswith(" "):
        broken = _break(_correct(joined))
        if broken:
            return broken
    return _correct(first), _correct(second)


def _correct(text):
    for wrong, right in _CORRECTIONS.items():
        text = text.replace(wrong, right)
    return text


def arrange_all(lines):
    result = []
    for i in range(0, len(lines), 2):
        result += arrange(lines[i], lines[i + 1])
    return result
