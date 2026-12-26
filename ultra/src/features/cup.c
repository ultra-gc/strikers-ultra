// With everything unlocked the game treats the Super Team as earned and skips the Bowser Cup round where they steal
// the cup. These hooks check the Bowser Cup trophy instead, so that round comes back until the cup is won.

// GoalOverlay::DoMatchEndOverlay: in the Bowser Cup the trophy bit decides, unless the player is the Super Team
CALL_HOOK(0x80100E74, GameInfoManager__IsSuperTeamUnlocked, cup_super_team_earned)
CALL_HOOK(0x80100EB0, GameInfoManager__IsSuperTeamUnlocked, cup_super_team_earned)
bool cup_super_team_earned(GameInfoManager *info)
{
    if (info->mode != GM_BOWSER_CUP)
    {
        return 1;
    }
    BaseCup *cup = info->cup;
    if (!cup || cup->team == TEAM_MYSTERY)
    {
        return 1;
    }
    return info->trophies[0] >> 3 & 1;
}

// The game inlines these checks. Each stub puts our answer in r0 and jumps to the clrlwi. r0,r0,24 that tests it
// (named in game.ld)
// GetNextRoundNumber: after the final comes the Super Team round (-2 to -1) only while it isn't earned
BRANCH_HOOK(0x8017EA2C, 0x48056959, cup_next_stub)
// OnPreCupGameState: which match decides the cup, the Super Team round or the final
BRANCH_HOOK(0x80179C6C, 0x4805B719, cup_decides_super_stub)
BRANCH_HOOK(0x80179D3C, 0x4805B649, cup_decides_final_stub)
// The unlock state before and after a cup match (bit 0x10)
BRANCH_HOOK(0x801792C8, 0x4805C0BD, cup_before_stub)
BRANCH_HOOK(0x8017860C, 0x4805CD79, cup_after_stub)
__asm__(".pushsection .text\n"
        ".macro cup_stub name, test\n"
        ".globl \\name\n"
        "\\name:\n"
        "mr 3,31\n"
        "bl cup_super_team_earned\n"
        "mr 0,3\n"
        "b \\test\n"
        ".endm\n"
        "cup_stub cup_next_stub, GameInfoManager__GetNextRoundNumber_test\n"
        "cup_stub cup_decides_super_stub, GameInfoManager__OnPreCupGameState_super_test\n"
        "cup_stub cup_decides_final_stub, GameInfoManager__OnPreCupGameState_final_test\n"
        "cup_stub cup_before_stub, GameInfoManager__OnPreCupGameState_unlocked_test\n"
        "cup_stub cup_after_stub, GameInfoManager__OnPostCupGameState_unlocked_test\n"
        ".popsection\n");
