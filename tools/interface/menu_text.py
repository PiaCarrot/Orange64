"""Casing of the GBC's English emphasis in Pokédex and Bag descriptions.

Run this only on visible text, after expanding the character map. Keep the
spelling, punctuation and order intact, including numeric species suffixes.
"""
import re

# Stat abbreviations, game terms and technical initials stay as written.
KEEP = frozenset("""AI DNA GS IQ PSI HP HPs PP ATK ATKs DEF SPD SDF SP SPCL
EXP EVs IV IVs KOs KO STAB SE""".split())
SPELLING = {"FARFETCH'D": "Farfetch'd", "SIRFETCH'D": "Sirfetch'd",
            "THUNDERSTONE": "Thunderstone", "SOLARBEAM": "SolarBeam"}
COMMON = frozenset("""BARRIERs BERRIES BIRD BUGs EARTHQUAKEs EGGs FISH FT
MPH OF PRESENTs SAMURAI TRAINER TRAINERs TRANSFORMs WHIRLPOOLs""".split())
STATUS = frozenset("""ABILITIES ACCURACY BURN BURNED CONFUSED EVASION
EVASIVENESS FREEZED INFATUATED INFATUATION ITEM PARALYSIS PARALYZED
POISONED POISONING SLEEP TYPE""".split())
WORD = re.compile(r"\b[A-Z][A-Z0-9]+(?:'[A-Z])?s?\b")


def menu_case(text):
    def replace(match):
        token = match[0]
        if token in KEEP:
            return token
        if token in SPELLING:
            return SPELLING[token]
        if token in COMMON or token in STATUS:
            before = text[:match.start()].rstrip()
            if before and before[-1] not in ".!?":
                return token.lower()
        return token.capitalize()
    result = WORD.sub(replace, text)
    # A formatting rule must never silently change the source prose.
    assert result.lower() == text.lower()
    return result
