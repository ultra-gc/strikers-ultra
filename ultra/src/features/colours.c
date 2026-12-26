// Mirror matches: when both sides of a friendly have the same captain, the away side gets recoloured copies of its
// textures (MIRROR LOOK), swapped in through normal_texture and swap_texture (DrawableCharacter::SendToGl). The copies
// live in the glx resource pool and are freed when the match unloads.

// Eyes open, half closed, closed and half open
typedef struct Blinker
{
    union
    {
        FIELD(0x18, unsigned, textures[4]);     // m_Textures
    };
} Blinker;
typedef struct
{
    union
    {
        FIELD(0x04, unsigned short, width);     // m_Width
        FIELD(0x06, unsigned short, height);    // m_Height
        FIELD(0x08, unsigned char, levels);     // m_Levels, of the mipmap
        FIELD(0x0C, int, format);               // m_Format (eGXTextureFormat)
        FIELD(0x14, void *, data);              // m_SwizzledData, the GX data
        FIELD(0x20, unsigned, bits);            // m_Bits, per channel
    };
} PlatTexture;
#define COLOURS_CMPR 2

void CreateCharacters(void);
PlatTexture *glx_GetTex(unsigned long handle, bool fatal, bool grids);
PlatTexture *glx_CreatePlatTexture(void);
void PlatTexture__Create(PlatTexture *self, int width, int height, int format, int levels, bool linear, bool heap);
void PlatTexture__Prepare(PlatTexture *self);
bool glx_AddTex(unsigned long handle, PlatTexture *texture);
unsigned long GCTextureSize(int format, int width, int height, int levels, unsigned long handle);
void cCharacter__PerformBlinking(cCharacter *character, void *mesh, glModel *model);

// Room left free in the glx pool, which nlBreaks when it runs out
#define COLOURS_MARGIN 0x40000
#define COLOURS_HEADER 0x80
// XORed into a copy's name ("SHDW")
#define COLOURS_NAME 0x53484457

// The body texture of each captain's eCharacterClass
static const unsigned colours_bodies[NUM_FIELDER_CLASSES] = {0,          0x2E4D5F2D, 0xE56379A0, 0,          0,
                                            0x4442532D, 0x4C2A66A9, 0x01DE1D05, 0,          0x26F5C1E7,
                                            0x31A701C7, 0xDAED8B36, 0x67C6069A};

// The eye textures of the captains that don't blink: Birdo, Koopa and Yoshi
static const unsigned colours_still_eyes[NUM_FIELDER_CLASSES] = {0x826567B0, 0, 0, 0, 0x8B9FC844, 0, 0, 0, 0, 0, 0,
                                                                 0xDAED4DE8, 0};
static unsigned colours_still_copies[NUM_FIELDER_CLASSES] STATE;

static PlatTexture *colours_texture(unsigned name)
{
    PlatTexture *texture = name && name != 0xFFFFFFFF ? glx_GetTex(name, 0, 0) : 0;
    return texture && texture->format == COLOURS_CMPR ? texture : 0;
}

// With half set, the copy starts at the second mip level
static void colours_size(PlatTexture *texture, bool half, int *width, int *height, int *levels)
{
    *width = texture->width;
    *height = texture->height;
    *levels = texture->levels;
    if (half && *levels > 1)
    {
        *width /= 2;
        *height /= 2;
        *levels -= 1;
    }
}

static unsigned long colours_bytes(PlatTexture *texture, bool half)
{
    int width, height, levels;
    colours_size(texture, half, &width, &height, &levels);
    return GCTextureSize(COLOURS_CMPR, width, height, levels, -1) + COLOURS_HEADER;
}

static unsigned colours_565(unsigned r, unsigned g, unsigned b)
{
    return (r > 255 ? 255 : r) >> 3 << 11 | (g > 255 ? 255 : g) >> 2 << 5 | (b > 255 ? 255 : b) >> 3;
}

static unsigned colours_luma(unsigned colour)
{
    unsigned r = colour >> 11;
    unsigned g = colour >> 5 & 63;
    unsigned b = colour & 31;
    return (77 * (r << 3 | r >> 2) + 150 * (g << 2 | g >> 4) + 29 * (b << 3 | b >> 2)) >> 8;
}

static unsigned colours_shadow(unsigned colour)
{
    unsigned y = colours_luma(colour);
    return colours_565(3 * y / 8 + 8, y / 4 + 4, 5 * y / 8 + 24);
}

static unsigned colours_metal(unsigned colour)
{
    unsigned y = colours_luma(colour);
    return colours_565(7 * y / 8 + 24, 15 * y / 16 + 24, y + 36);
}

// Brightness, R, G, B
static const unsigned char colours_gold_ramp[4][4] = {
    {40, 110, 62, 8}, {110, 205, 138, 22}, {180, 245, 195, 60}, {247, 255, 238, 155}};

static unsigned colours_gold(unsigned colour)
{
    int y = 40 + colours_luma(colour) * 13 / 16;
    int i = 1;
    while (i < 3 && y > colours_gold_ramp[i][0])
    {
        i++;
    }
    const unsigned char *from = colours_gold_ramp[i - 1];
    const unsigned char *to = colours_gold_ramp[i];
    unsigned rgb[3];
    for (int k = 1; k < 4; k++)
    {
        rgb[k - 1] = from[k] + (to[k] - from[k]) * (y - from[0]) / (to[0] - from[0]);
    }
    return colours_565(rgb[0], rgb[1], rgb[2]);
}

// SHADOW keeps the whites of the eyes light with a violet tint and makes the irises glow yellow
static unsigned colours_glow(unsigned colour)
{
    unsigned r = colour >> 11;
    unsigned g = colour >> 5 & 63;
    unsigned b = colour & 31;
    r = r << 3 | r >> 2;
    g = g << 2 | g >> 4;
    b = b << 3 | b >> 2;
    unsigned high = r > g ? (r > b ? r : b) : (g > b ? g : b);
    unsigned low = r < g ? (r < b ? r : b) : (g < b ? g : b);
    unsigned y = (77 * r + 150 * g + 29 * b) >> 8;
    // Skin is warm (red well above blue), the white of the eye grey to blue
    if (high - low < 64 && y > 140 && b + 24 >= r)
    {
        return colours_565(y * 7 / 8, y * 13 / 16, y);
    }
    if (b > r + 32 && b >= g && high - low >= 48)
    {
        return colours_565(140 + 2 * y, 50 + 2 * y, y / 4);
    }
    return colours_shadow(colour);
}

// Body and eyes per look
static unsigned (*const colours_looks[3][2])(unsigned) = {
    {colours_shadow, colours_glow}, {colours_metal, colours_metal}, {colours_gold, colours_gold}};

// A CMPR block has four colours when its first colour is the greater, else three and transparent. When the new
// colours swap order the indices are swapped too, so the block keeps its kind.
static void colours_recolour(unsigned *to, const unsigned *from, unsigned long bytes, unsigned (*paint)(unsigned))
{
    for (unsigned long i = 0; i < bytes / 8; i++)
    {
        unsigned c0 = from[2 * i] >> 16;
        unsigned c1 = from[2 * i] & 0xFFFF;
        unsigned bits = from[2 * i + 1];
        unsigned n0 = paint(c0);
        unsigned n1 = paint(c1);
        unsigned swap = n0;
        if (c0 > c1)
        {
            if (n0 < n1)
            {
                n0 = n1;
                n1 = swap;
                bits ^= 0x55555555;
            }
            else if (n0 == n1)
            {
                bits = 0;
            }
        }
        else if (n0 > n1)
        {
            n0 = n1;
            n1 = swap;
            // 0 and 1 trade places, 2 and transparent stay
            bits ^= ~(bits >> 1) & 0x55555555;
        }
        to[2 * i] = n0 << 16 | n1;
        to[2 * i + 1] = bits;
    }
}

// Creates the texture the way InitializeGameObjectLighting creates its light ramp
static unsigned colours_copy(unsigned source, bool half, unsigned (*paint)(unsigned))
{
    unsigned name = source ^ COLOURS_NAME;
    PlatTexture *from = colours_texture(source);
    if (!from)
    {
        return 0;
    }
    if (glx_GetTex(name, 0, 0))
    {
        return name;
    }
    int width, height, levels;
    colours_size(from, half, &width, &height, &levels);
    // The first level of CMPR is 4 bits a texel
    unsigned long skip = levels < from->levels ? (unsigned long)width * height * 2 : 0;
    PlatTexture *copy = glx_CreatePlatTexture();
    PlatTexture__Create(copy, width, height, COLOURS_CMPR, levels, 0, 0);
    copy->bits = from->bits;
    colours_recolour(copy->data, (unsigned *)((char *)from->data + skip),
                     GCTextureSize(COLOURS_CMPR, width, height, levels, -1), paint);
    PlatTexture__Prepare(copy);
    glx_AddTex(name, copy);
    return name;
}

// AILoader::StartLoad: bl CreateCharacters. The characters' textures are loaded by then and nothing is drawn yet.
CALL_HOOK(0x800056F8, CreateCharacters, colours_create_characters)
void colours_create_characters(void)
{
    cPlayer **players = g_pCharacters;
    CreateCharacters();
    // The copies of the last match went with it
    for (int i = 0; i < NUM_FIELDER_CLASSES; i++)
    {
        colours_still_copies[i] = 0;
    }
    if (!friendly_match() || !players[0] || !players[4] || !players[9])
    {
        return;
    }
    int captain = players[4]->character.character_class;
    if (players[0]->character.character_class != captain || captain < 0 || captain >= NUM_FIELDER_CLASSES ||
        !colours_bodies[captain])
    {
        return;
    }
    // Captain, sidekicks, goalie
    unsigned sources[3] = {colours_bodies[captain], 0, players[9]->character.swap_texture};
    if (players[5] && players[5]->character.character_class != captain)
    {
        sources[1] = players[5]->character.swap_texture;
    }
    // The away side's eyes, each once
    unsigned eyes[8];
    int eye_count = 0;
    for (int i = 4; i < 8; i++)
    {
        cPlayer *player = players[i];
        int class = player ? player->character.character_class : -1;
        Blinker *blinker = player ? player->character.blinker : 0;
        for (int k = 0; k < 4; k++)
        {
            unsigned eye = blinker ? blinker->textures[k]
                                   : k == 0 && class >= 0 && class < NUM_FIELDER_CLASSES ? colours_still_eyes[class]
                                                                                          : 0;
            bool known = 0;
            for (int n = 0; n < eye_count; n++)
            {
                known |= eyes[n] == eye;
            }
            if (colours_texture(eye) && !known && eye_count < 8)
            {
                eyes[eye_count++] = eye;
            }
        }
    }
    // Full size if the pool has room for all of them, else half size, else the stock look
    unsigned long whole = 0;
    unsigned long half = 0;
    for (int i = 0; i < 3 + eye_count; i++)
    {
        PlatTexture *texture = colours_texture(i < 3 ? sources[i] : eyes[i - 3]);
        if (texture)
        {
            whole += colours_bytes(texture, 0);
            half += colours_bytes(texture, 1);
        }
    }
    unsigned long room = glx_GetFreeMemory();
    if (room < half + COLOURS_MARGIN)
    {
        return;
    }
    bool small = room < whole + COLOURS_MARGIN;
    unsigned (*const *look)(unsigned) = colours_looks[(int)ultra_value[S_MIRROR_LOOK]];
    unsigned copies[3];
    for (int i = 0; i < 3; i++)
    {
        copies[i] = colours_copy(sources[i], small, look[0]);
    }
    for (int i = 4; i < 8; i++)
    {
        cPlayer *player = players[i];
        if (!player)
        {
            continue;
        }
        if (player->character.character_class == captain)
        {
            if (copies[0])
            {
                player->character.normal_texture = sources[0];
                player->character.swap_texture = copies[0];
            }
        }
        else if (copies[1])
        {
            player->character.swap_texture = copies[1];
        }
        Blinker *blinker = player->character.blinker;
        int class = player->character.character_class;
        for (int k = 0; blinker && k < 4; k++)
        {
            unsigned eye = colours_copy(blinker->textures[k], small, look[1]);
            if (eye)
            {
                blinker->textures[k] = eye;
            }
        }
        if (!blinker && class >= 0 && class < NUM_FIELDER_CLASSES && colours_still_eyes[class])
        {
            colours_still_copies[class] = colours_copy(colours_still_eyes[class], small, look[1]);
        }
    }
    if (copies[2])
    {
        players[9]->character.swap_texture = copies[2];
    }
}

// DrawableCharacter::SendToGl: bl cCharacter::PerformBlinking. A face that doesn't blink has its eyes in the model, so
// swap them in this frame's copy of it.
CALL_HOOK(0x8011AD40, cCharacter__PerformBlinking, colours_blink)
void colours_blink(cCharacter *character, void *mesh, glModel *model)
{
    cCharacter__PerformBlinking(character, mesh, model);
    int class = character->character_class;
    if (class < 0 || class >= NUM_FIELDER_CLASSES || !colours_still_copies[class])
    {
        return;
    }
    bool away = 0;
    for (int i = 4; i < 8; i++)
    {
        away |= &g_pCharacters[i]->character == character;
    }
    for (unsigned i = 0; away && i < model->packet_count; i++)
    {
        glModelPacket *packet = glModel__packet(model, i);
        if (packet->texture == colours_still_eyes[class])
        {
            packet->texture = colours_still_copies[class];
        }
    }
}
