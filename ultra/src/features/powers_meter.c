// The captain powers meter under each side's name. It is made of copies of the HUD's star image (the item slot images
// have no texture while empty), put in the name's layer so they slide with it.

#define POWERS_METER_WIDTH 44.0f
#define POWERS_METER_HEIGHT 3.0f
#define POWERS_METER_BELOW 11.0f
#define POWERS_METER_FROM_NAME 22.0f
#define POWERS_METER_GLOW_SIZE 14.0f
enum { POWERS_METER_LINE, POWERS_METER_SHADE, POWERS_METER_GLOW };
static const unsigned char powers_meter_shadow[4] = {0, 0, 0, 170};
static struct image_copy powers_meter_copies[2][2][3] STATE;
static float powers_meter_time STATE;
static float powers_meter_shown[2] STATE;
static float powers_meter_lit[2] STATE;
static float powers_meter_glowing[2] STATE;

static TLInstance *powers_meter_node(TLInstance *layer, TLImageInstance *star, int s, int side, int kind)
{
    static const char *const names[6] = {"ULTRA_LINE_L", "ULTRA_LINE_R", "ULTRA_SHADE_L", "ULTRA_SHADE_R",
                                          "ULTRA_GLOW_L", "ULTRA_GLOW_R"};
    const char *name = names[kind * 2 + side];
    TLInstance *node = child_named(layer, name);
    if (!node && star)
    {
        // At the start of the ring, so it ends up on top
        TLInstance *last = layer->children;
        bool glow = kind == POWERS_METER_GLOW;
        node = clone_image(&powers_meter_copies[s][side][kind], &layer->children, star,
                           glow ? METER_GLOW_TEXTURE_NAME : METER_TEXTURE_NAME, name, 0x554C4D00 + kind * 2 + side,
                           POWERS_METER_WIDTH + (glow ? POWERS_METER_GLOW_SIZE : 0.0f),
                           glow ? POWERS_METER_GLOW_SIZE : POWERS_METER_HEIGHT);
        layer->children = last;
        node->start_time = 0.0f;
        node->duration = 100000.0f;
        if (kind == POWERS_METER_SHADE)
        {
            TLInstance__SetAssetColour(node, powers_meter_shadow);
        }
        ULTRA_EVENT("power meter", side);
    }
    return node;
}

static unsigned char powers_meter_mix(int from, int to, float amount)
{
    return (unsigned char)(from + (int)((float)(to - from) * amount));
}

static void powers_meter_animate(int side, float charge, float dt)
{
    float gap = charge - powers_meter_shown[side];
    float step = dt * 8.0f;
    powers_meter_shown[side] += gap * (step < 1.0f ? step : 1.0f);
    if (gap > 0.002f)
    {
        powers_meter_lit[side] = 1.0f;
    }
    else if (powers_meter_lit[side] > 0.0f)
    {
        powers_meter_lit[side] -= dt * 2.5f;
    }
    powers_meter_glowing[side] += (charge >= 1.0f ? dt : -dt) * 3.0f;
    if (powers_meter_glowing[side] < 0.0f)
    {
        powers_meter_glowing[side] = 0.0f;
    }
    else if (powers_meter_glowing[side] > 1.0f)
    {
        powers_meter_glowing[side] = 1.0f;
    }
}

static void powers_meter_draw(bool show, const float charge[2], float dt)
{
    BaseSceneHandler *hud = match_hud();
    if (!hud)
    {
        return;
    }
    if (show)
    {
        add_texture(METER_TEXTURE_NAME, meter_texture, sizeof(meter_texture));
        add_texture(METER_GLOW_TEXTURE_NAME, meter_glow_texture, sizeof(meter_glow_texture));
    }
    // One pulse a second, up and down and eased at both ends
    powers_meter_time += dt;
    while (powers_meter_time >= 1.0f)
    {
        powers_meter_time -= 1.0f;
    }
    float breath = powers_meter_time < 0.5f ? powers_meter_time * 2.0f : 2.0f - powers_meter_time * 2.0f;
    breath = breath * breath * (3.0f - 2.0f * breath);
    for (int side = 0; side < 2; side++)
    {
        powers_meter_animate(side, charge[side], dt);
        ULTRA_ASSERT(powers_meter_shown[side] >= 0.0f && powers_meter_shown[side] < 1.001f);
    }
    TLInstance *in_layer = hud_layer(hud, 0);
    // Only create the nodes while the meter shows
    TLImageInstance *star = in_layer && show ? child_named(in_layer, "star") : 0;
    for (int s = 0; s < 2; s++)
    {
        TLInstance *layer = hud_layer(hud, s);
        for (int side = 0; layer && side < 2; side++)
        {
            TLInstance *name = hud_name(layer, side);
            // Created bottom to top
            TLInstance *glow = name ? powers_meter_node(layer, star, s, side, POWERS_METER_GLOW) : 0;
            TLInstance *shade = name ? powers_meter_node(layer, star, s, side, POWERS_METER_SHADE) : 0;
            TLInstance *line = name ? powers_meter_node(layer, star, s, side, POWERS_METER_LINE) : 0;
            ULTRA_ASSERT(!show || !name || (glow && shade && line));
            if (!glow || !shade || !line)
            {
                continue;
            }
            glow->visible = show && powers_meter_glowing[side] > 0.0f;
            shade->visible = show;
            line->visible = show && powers_meter_shown[side] > 0.002f;
            if (show)
            {
                // Placed toward the score, where the home side's name ends and the other's starts
                const nlVector3 *at = TLInstance__GetPosition(name);
                float mid = at->x + (side ? POWERS_METER_FROM_NAME : -POWERS_METER_FROM_NAME);
                float y = at->y - POWERS_METER_BELOW;
                float width = POWERS_METER_WIDTH * powers_meter_shown[side];
                float full = powers_meter_glowing[side] * breath;
                float light = powers_meter_lit[side] > full ? powers_meter_lit[side] : full;
                // The score digits' colour, brightening to a pale gold
                unsigned char colour[4] = {255, powers_meter_mix(172, 236, light), powers_meter_mix(0, 130, light),
                                           255};
                unsigned char aura[4] = {255, 205, 90,
                                         powers_meter_mix(0, 70 + (int)(110.0f * breath), powers_meter_glowing[side])};
                TLInstance__SetAssetColour(line, colour);
                TLInstance__SetAssetColour(glow, aura);
                TLInstance__SetAssetPosition(glow, mid, y, 0.0f);
                TLInstance__SetAssetPosition(shade, mid + 1.0f, y - 1.0f, 0.0f);
                TLInstance__SetAssetScale(line, width / 100.0f, POWERS_METER_HEIGHT / 100.0f, 1.0f);
                float line_x = mid + (side ? POWERS_METER_WIDTH - width : width - POWERS_METER_WIDTH) / 2.0f;
                TLInstance__SetAssetPosition(line, line_x, y, 0.0f);
            }
        }
    }
}
