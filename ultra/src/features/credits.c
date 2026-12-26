// Y in the Ultra menu rolls the game's credits (CreditScene) with our lines in front of credits.txt. In that file + is
// an empty row and {clr:RRGGBB} colours a row.

// SetupForCredits: bl nlLoadEntireFile for credits.txt
CALL_HOOK(0x8010F918, nlLoadEntireFile, credits_load_ex)

// At most 36 characters a row, the length of the game's longest
static const char ultra_credits[] = "+\n"
                                    "{clr:40C5E4}ULTRA CREDITS{clr:pop}\n"
                                    "+\n"
                                    "{clr:FDC800}MADE BY{clr:pop}\n"
                                    "AsmGecko\n"
                                    "+\n"
                                    "{clr:FDC800}THANKS TO{clr:pop}\n"
                                    "Double Dash Deluxe\n"
                                    "for the ideas behind boot.dol\n"
                                    "Next Level Games\n"
                                    "for the beta content on the disc\n"
                                    "RenolY2 for gc-c-kit\n"
                                    "cristian64 for MKDD Extender\n"
                                    "+\n"
                                    "{clr:FDC800}DECOMPILATION{clr:pop}\n"
                                    "yannicksuter\n"
                                    "the smstrikers-decomp team\n"
                                    "+\n"
                                    "{clr:FDC800}DEBUG CODES{clr:pop}\n"
                                    "Ralf\n"
                                    "+\n"
                                    "+\n"
                                    "Thank you for playing!\n"
                                    "+\n"
                                    "+\n";

// Allocated like the file so the scene frees it the same way (alloc type 1 is AllocateEnd)
void *credits_load_ex(const char *name, unsigned long *size, unsigned alignment, int alloc_type)
{
    char *game = nlLoadEntireFile(name, size, alignment, alloc_type);
    int ours = sizeof(ultra_credits) - 1;
    char *both = game ? nlMalloc(ours + *size, alignment, alloc_type == 1) : 0;
    if (!both)
    {
        return game;
    }
    for (int i = 0; i < ours; i++)
    {
        both[i] = ultra_credits[i];
    }
    for (unsigned long i = 0; i < *size; i++)
    {
        both[ours + i] = game[i];
    }
    nlFree(game);
    *size += ours;
    return both;
}
