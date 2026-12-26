// Adds "Z ULTRA MENU" to the team select's button bar. ButtonComponent has room for three buttons, so ours is a copy of
// the Y button with our Z texture (buttons.py), placed after the game centres the bar.

typedef struct
{
    union
    {
        BaseSceneHandler handler;
        FIELD(0x18C, ButtonComponent, bar);     // mButtons
    };
} ChooseCaptainsSceneV2;
void ChooseCaptainsSceneV2__SceneCreated(ChooseCaptainsSceneV2 *self);
void ChooseCaptainsSceneV2__Update(ChooseCaptainsSceneV2 *self, float dt);

static ChooseCaptainsSceneV2 *z_scene STATE;
// One team select exists at a time, and the game never frees nodes it didn't allocate
static struct image_copy z_image_buffer STATE;
static TLTextInstance z_label_buffer __attribute__((aligned(8))) STATE;

static void make_z_nodes(ButtonComponent *bar, TLImageInstance **image, TLTextInstance **label)
{
    TLSlide *slide = TLComponentInstance__GetActiveSlide(bar->instance);
    if (!slide)
    {
        *image = 0;
        return;
    }
    clone_image(&z_image_buffer, &slide->instances, bar->images[2], Z_TEXTURE_NAME, "ULTRA_Z", 0x555A4254,
                Z_BUTTON_WIDTH, Z_BUTTON_HEIGHT);
    // Keeps CentreButtons from seeing it
    z_image_buffer.node.texture = 0;
    TLTextInstance *z_label = clone_text(&z_label_buffer, &slide->instances, bar->labels[2], "ULTRA_Z_TEXT",
                                         0x555A4C42);
    TLTextInstance__SetString(z_label, TEXT("ULTRA MENU"));
    *image = &z_image_buffer.node;
    *label = z_label;
}

static void place_z_button(ButtonComponent *bar, bool new_scene)
{
    static TLImageInstance *z_image STATE;
    static TLTextInstance *z_label STATE;
    if (new_scene)
    {
        make_z_nodes(bar, &z_image, &z_label);
    }
    if (!z_image)
    {
        return;
    }
    TLInstance *bar_instance = bar->instance;
    TLTextInstance *y_label = bar->labels[2];
    // The game centred the bar, so its width is -2 times its x
    float total = -2.0f * bar_instance->attributes.position.x;
    float z_label_width = label_width(y_label, TEXT("ULTRA MENU"));
    if (z_label_width == 0.0f)
    {
        z_label_width = 150.0f;
    }
    float after = total + 32.0f;     // the gap the game leaves between buttons
    float y = bar->images[2]->instance.attributes.position.y;
    TLInstance__SetAssetPosition(&z_image->instance, after + Z_BUTTON_WIDTH / 2.0f, y, 0.0f);
    TLInstance__SetAssetPosition(&z_label->instance, after + Z_BUTTON_WIDTH, y_label->instance.attributes.position.y,
                                 0.0f);
    TLInstance__SetAssetPosition(bar_instance, -(after + Z_BUTTON_WIDTH + z_label_width) / 2.0f,
                                 bar_instance->attributes.position.y, 0.0f);
}

// Update runs CentreButtons, so ours is placed after it
VTABLE_HOOK(0x802ABF14, ChooseCaptainsSceneV2__Update, ultra_captains_update)  // __vt__21ChooseCaptainsSceneV2 + 0xC
void ultra_captains_update(ChooseCaptainsSceneV2 *scene, float dt)
{
    ButtonComponent *bar = &scene->bar;
    bool was_centred = bar->centred;
    ChooseCaptainsSceneV2__Update(scene, dt);
    bool new_scene = z_scene != scene;
    if (new_scene || !was_centred)
    {
        if (bar->centred && bar->count == 3)
        {
            add_button_textures();
            place_z_button(bar, new_scene);
            z_scene = scene;
        }
    }
}

VTABLE_HOOK(0x802ABF2C, ChooseCaptainsSceneV2__SceneCreated, ultra_captains_created)  // same vtable + 0x24
void ultra_captains_created(ChooseCaptainsSceneV2 *scene)
{
    ChooseCaptainsSceneV2__SceneCreated(scene);
    z_scene = 0;
}
