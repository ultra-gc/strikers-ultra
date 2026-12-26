// The settings in the game's save. The game rejects a save of another size, so they go in the unused padding of the
// eight cup records (Spoil): 32 bytes, a two-byte signature (the padding is never cleared), then four bits per
// setting.

#define SAVE_BYTES 32
static const short spoil_padding[4] = {offsetof(Spoil, padding_a), offsetof(Spoil, padding_b[0]),
                                       offsetof(Spoil, padding_b[1]), offsetof(Spoil, padding_b[2])};
static const unsigned char signature[2] = {0xA5, 0x57};

// New settings go at the end and a removed one leaves -1, so the others keep their place. DEBUG is not saved.
static const signed char saved_settings[] = {
    S_DESCRIPTIONS, S_GAME_MODE, S_MATCH_TIME, S_GOAL_LIMIT, S_SIDEKICK_STRIKE, S_UNDERDOG, S_SUPERHUMAN_CPU,
    S_PLAYER_SPEED, S_SHOT_POWER, S_BALL_BOUNCE, S_BALL_GRIP, S_SUPER_TACKLE, S_POWERUP_RATE, S_POWERUP_TYPE, S_BOWSER,
    S_BOWSER_ATTACK, S_FENCE, S_BETA_POWERUPS, S_ALL_CAPTAINS, S_ROTATE, S_CAPTAIN_POWERS, S_RED_CARDS, S_RANDOM,
    S_MIRROR_LOOK, S_MENU_MUSIC, S_PENALTIES, S_SERIES, S_STRIKE_BLOCK,
};
_Static_assert(COUNT(saved_settings) <= (SAVE_BYTES - 2) * 2, "more settings than the save has room for");

static unsigned char *save_byte(int n)
{
    return (unsigned char *)&g_pGameInfoManager->spoils[n / 4] + spoil_padding[n % 4];
}

static void save_settings(void)
{
    if (!g_pGameInfoManager)
    {
        return;
    }
    for (int n = 0; n < SAVE_BYTES; n++)
    {
        *save_byte(n) = n < 2 ? signature[n] : 0;
    }
    for (int i = 0; i < COUNT(saved_settings); i++)
    {
        if (saved_settings[i] >= 0)
        {
            ULTRA_ASSERT(setting_values(saved_settings[i]) <= 16);
            *save_byte(2 + i / 2) |= (ultra_value[(int)saved_settings[i]] & 15) << (i % 2 * 4);
        }
    }
}

static void load_settings(void)
{
    if (!g_pGameInfoManager)
    {
        return;
    }
    if (*save_byte(0) != signature[0] || *save_byte(1) != signature[1])
    {
        return;
    }
    for (int i = 0; i < COUNT(saved_settings); i++)
    {
        int setting = saved_settings[i];
        int value = *save_byte(2 + i / 2) >> (i % 2 * 4) & 15;
        if (setting >= 0 && value < setting_values(setting))
        {
            ultra_value[setting] = value;
        }
    }
}

// boot.dol runs with the retail disc ID, so the memory card gets our maker code here. It then uses the ISO's save
// and leaves the stock game's alone.
static unsigned char save_disc_id[32] __attribute__((aligned(32))) STATE;

// CARDInit: bl __CARDSetDiskID
CALL_HOOK(0x8023E9B4, __CARDSetDiskID, save_disc_id_ex)
void save_disc_id_ex(const void *id)
{
    memcpy(save_disc_id, id, sizeof(save_disc_id));
    memcpy(save_disc_id + 4, OUR_MAKER, 2);
    __CARDSetDiskID(save_disc_id);
}

// When SaveLoad has read a save
CALL_HOOK(0x8018CFF4, GameInfoManager__SetMemoryCardData, ultra_load_ex)
void ultra_load_ex(GameInfoManager *manager, void *data)
{
    GameInfoManager__SetMemoryCardData(manager, data);
    load_settings();
}
