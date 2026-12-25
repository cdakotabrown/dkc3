# taken over from https://github.com/cdakotabrown/umihara-kawase, commit b417c6f (MIT, licences/umihara-kawase.txt)
"""Where the tools find the game: the ROM and the map of its code and data (made from cfg/code_map.txt)."""
import os

ROOT = DIR = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
GAME = "dkc3"
ROM = os.path.join("baserom", "game.sfc")                        # relative to DIR
CDL = os.path.join("build", "game.cdl")
