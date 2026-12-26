"""Lists the files a match reads, in the order it reads them, for Disc.save to put at the faster outer edge of the
disc. A seek costs 50 to 125 ms.
Usage: disc_order.py <out file>
"""
import sys
from pathlib import Path

STADIUMS = ["Mario_Stadium", "The_Palace", "DK_Daisy", "Wario_Stadium", "Yoshi_Stadium", "Super_Stadium",
            "Forbidden_Dome", "Peach_Toad_Stadium"]
# Captains and sidekicks, with the name of their .ini
CHARACTERS = {"Mario": "mario", "Luigi": "luigi", "Peach": "peach", "Daisy": "daisy", "Wario": "wario",
              "Waluigi": "waluigi", "Yoshi": "yoshi", "DonkeyKong": "dk", "SuperTeam": "superteam", "Toad": "toad",
              "Koopa": "koopa", "Birdo": "birdo", "HammerBro": "hammerbros"}


def model(name):
    """A character's files in the order the game reads them."""
    return [f"art/characters/{name}/{name}.glt", f"art/characters/{name}/{name}.glg",
            f"art/characters/{name}/{name}_blend.glg", f"art/animation/{name}.shier", f"art/animation/{name}.cph",
            f"art/animation/{name}.sanim", f"art/animation/{name}.trg"]


def patterns():
    found = ["GameTweaks.ini", "FuzzyTweaks.ini", "FormationSets.ini", "Difficulty*.ini", "art/debug/debug.glg",
             "art/effects/meshes.glg", "art/effects/effects.glt", "art/effects/templates.fx", "art/effects/scripts.fx",
             "art/fe/fe.glt", "art/Gameplay/*", "art/Environment/Sideline_Objects/bench*", "Stadium.ini",
             "GoalPostDimensions.ini", "PlanarShadow.ini"]
    for stadium in STADIUMS:
        folder = f"art/Environment/{stadium}/{stadium}"
        found += [f"{folder}.glt", f"{folder}.glg", f"{folder}.wld", f"art/Environment/{stadium}/*",
                  f"{stadium}-*", f"art/crowd/{stadium}_*"]
    found += ["audio/data/sebring.samp", "DefaultAudioOptions.ini", "audio/soundevents.byte_code",
              "audio/data/Streams/Music DSP Files/FE_Load_Loop_*", *model("StandupCamera"),
              "art/Environment/Sideline_Objects/*", *model("Chainchomp"), *model("Bowser"),
              "art/characters/*Goalie/*.glt", *model("MarioGoalie"), "art/characters/*Goalie/*", "goalie.ini"]
    for name, ini in CHARACTERS.items():
        found += [*model(name), f"art/characters/{name}/AnimRetarget/*", f"{ini}.ini", f"art/characters/{name}/*",
                  f"art/animation/{name}*"]
    found += ["art/cameras/startscreen.cam", "art/cameras/*shoottoscore*", "art/cameras/*", "art/jumbotron/kickoff*",
              "art/jumbotron/*", "art/fe/english.loc", "art/fe/fonts/engfonttext18.res",
              "art/fe/fonts/engfontheading24.res", "art/fe/InGameUI.*", "art/fe/ingame_text.fen", "art/fe/hud.fen",
              "art/fe/CaptainIconsUI.Res", "art/fe/goal_overlay.fen", "art/fe/x2_sts.fen", "art/fe/loadingtest.fen",
              "art/fe/LoadingScreensUI.Res", "art/nis/*"]
    return found


if __name__ == "__main__":
    Path(sys.argv[1]).write_text("\n".join(patterns()) + "\n")
