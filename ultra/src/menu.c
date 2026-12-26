// The Ultra menu is the game's gameplay options page (Slide3 of main_options_v2.fen), constructed with a dummy settings
// struct. The game only draws the rows: setting_table (settings.c) sets what they show and page_update reads left
// and right.

char ultra_open_page STATE;
char ultra_quick_page STATE;
char ultra_open_credits STATE;
static char ultra_page STATE;

// The row nodes of Slide3, and the value components with one text per slide
static const char *const row_names[ROWS] = {"MENU ITEM1", "MENU ITEM2", "MENU ITEM3",
                                            "MENU ITEM4", "MENU ITEM5", "MENU ITEM6"};
static const char *const value_names[ROWS] = {"SKILLLEVEL", "GAME TIME", "PUPS", "S2S", "RUMBLE", "BOWSER"};

// What the game's constructor reads
static GameplaySettings dummy STATE = {1, 120, 1, 1, 1, 1};

static TLInstance *row_components[ROWS] STATE;
static TLInstance *value_components[ROWS] STATE;
static TLInstance *button_component STATE;
static const unsigned char gold[4] = {255, 200, 0, 255};
static TLTextInstance *description_node STATE;
static TLTextInstance *header_node STATE;
static TLInstance *header_l STATE;
static TLInstance *header_r STATE;
static struct image_copy header_l_copy STATE;
static struct image_copy header_r_copy STATE;
static struct image_copy credits_image_copy STATE;
static int description_row STATE;
// Y CREDITS is on the bar (only in the options)
static bool page_credits STATE;

static void set_text(TLInstance *component, const char *node, const unsigned short *text)
{
    TLSlide *slides = component_slides(component);
    TLSlide *slide = slides ? slides->next : 0;
    while (slide)
    {
        TLTextInstance *text_node = instance_named(slide, node);
        if (text_node)
        {
            TLTextInstance__SetString(text_node, text);
        }
        if (slide == slides)
        {
            break;
        }
        slide = slide->next;
    }
}

static void text_colour(TLTextInstance *text, const void *colour)
{
    TLInstance__SetAssetColour(&text->instance, colour);
}

// Flag 8, cleared by SetString, draws the loc id again
static void text_localise(TLTextInstance *text, const void *unused)
{
    (void)unused;
    text->overload_flags |= 8;
}

// What the game does for every cursor move
static void colour_value(TLInstance *component, const void *colour)
{
    each_text(component, text_colour, colour);
}

// Our text lines are copies of a button label in the button bar's slide, which is always drawn. A slide that already
// has a copy from an earlier visit keeps it.
static TLTextInstance description_buffer __attribute__((aligned(8))) STATE;
static TLTextInstance header_buffer __attribute__((aligned(8))) STATE;
static TLTextInstance credits_label_buffer __attribute__((aligned(8))) STATE;

static TLTextInstance *host_text(TLInstance *buttons, const char *name, unsigned hash, TLTextInstance *copy)
{
    TLSlide *slide = TLComponentInstance__GetActiveSlide(buttons);
    TLTextInstance *existing = slide ? instance_named(slide, name) : 0;
    if (existing)
    {
        existing->instance.visible = 1;
        return existing;
    }
    TLTextInstance *source = slide ? instance_named(slide, "accept") : 0;
    if (!source)
    {
        return 0;
    }
    return clone_text(copy, &slide->instances, source, name, hash);
}

// Screen coordinates minus the bar's position
static void place_texts(void)
{
    float x = button_component->attributes.position.x;
    float y = button_component->attributes.position.y;
    if (description_node)
    {
        TLInstance__SetAssetPosition(&description_node->instance, -280.0f - x, -148.0f - y, 0.0f);
    }
    if (header_node && header_l && header_r)
    {
        float width = label_width(header_node, page_headers[(int)ultra_page]);
        if (width == 0.0f)
        {
            width = 160.0f;
        }
        float start = -(L_BUTTON_WIDTH + 12.0f + width + 12.0f + R_BUTTON_WIDTH) / 2.0f - x;
        TLInstance__SetAssetPosition(header_l, start + L_BUTTON_WIDTH / 2.0f, 150.0f - y, 0.0f);
        TLInstance__SetAssetPosition(&header_node->instance, start + L_BUTTON_WIDTH + 12.0f, 150.0f - y, 0.0f);
        TLInstance__SetAssetPosition(header_r, start + L_BUTTON_WIDTH + 12.0f + width + 12.0f + R_BUTTON_WIDTH / 2.0f,
                                     150.0f - y, 0.0f);
    }
}

// The game's own gameplay options use the same page (in the options, the quick options and three in the cup options),
// so restore their texts and hide our lines.
CALL_HOOK(0x800B3754, OptionsGameplayMenuV2__ctor, gameplay_ctor_ex)
CALL_HOOK(0x8010CFF8, OptionsGameplayMenuV2__ctor, gameplay_ctor_ex)
CALL_HOOK(0x800E9BC0, OptionsGameplayMenuV2__ctor, gameplay_ctor_ex)
CALL_HOOK(0x800E9C10, OptionsGameplayMenuV2__ctor, gameplay_ctor_ex)
CALL_HOOK(0x800E9C68, OptionsGameplayMenuV2__ctor, gameplay_ctor_ex)
OptionsGameplayMenuV2 *gameplay_ctor_ex(OptionsGameplayMenuV2 *self, FEPresentation *presentation, int button_state,
                                        GameplaySettings *settings, int skill_to_skip)
{
    OptionsGameplayMenuV2 *menu =
        OptionsGameplayMenuV2__ctor(self, presentation, button_state, settings, skill_to_skip);
    TLInstance *layer = instance_named(slide_named(presentation, "Slide3"), "Layer");
    for (int i = 0; layer && i < ROWS; i++)
    {
        TLInstance *parts[2] = {child_named(layer, row_names[i]), child_named(layer, value_names[i])};
        for (int k = 0; k < 2; k++)
        {
            if (parts[k])
            {
                parts[k]->visible = 1;
                each_text(parts[k], text_localise, 0);
            }
        }
    }
    TLInstance *buttons = layer ? child_named(layer, "buttons") : 0;
    TLSlide *slide = buttons ? TLComponentInstance__GetActiveSlide(buttons) : 0;
    static const char *const names[] = {"ULTRA_TEXT", "ULTRA_HEAD", "ULTRA_L", "ULTRA_R", "ULTRA_Y", "ULTRA_Y_TEXT"};
    for (int i = 0; i < COUNT(names); i++)
    {
        TLInstance *line = slide ? instance_named(slide, names[i]) : 0;
        if (line)
        {
            line->visible = 0;
        }
    }
    return menu;
}

static int page_rows(int page)
{
    int rows = 0;
    while (rows < ROWS && pages[page][rows] >= 0)
    {
        rows++;
    }
    return rows;
}

static void show_description(int row)
{
    description_row = row;
    if (description_node && row >= 0 && row < page_rows(ultra_page))
    {
        int id = pages[(int)ultra_page][row];
        const struct setting *setting = &setting_table[id];
        const unsigned short *text = setting->value_help ? setting->value_help[(int)ultra_value[id]]
                                                         : setting->description;
        TLTextInstance__SetString(description_node, ultra_value[S_DESCRIPTIONS] ? TEXT("") : text);
    }
}

static void show_value(int row)
{
    int id = pages[(int)ultra_page][row];
    set_value_text(value_components[row], setting_table[id].values[(int)ultra_value[id]]);
}

static void show_page(OptionsSubMenu *self, bool move_cursor)
{
    int rows = page_rows(ultra_page);
    for (int i = 0; i < ROWS; i++)
    {
        bool used = i < rows;
        row_components[i]->visible = used;
        value_components[i]->visible = used;
        if (used)
        {
            set_text(row_components[i], "R JUST", setting_table[(int)pages[(int)ultra_page][i]].label);
            show_value(i);
        }
    }
    if (header_node)
    {
        TLTextInstance__SetString(header_node, page_headers[(int)ultra_page]);
    }
    show_description(self->items.current < rows ? self->items.current : 0);
    // The game's list only walks over the rows it has
    self->items.count = rows;
    if (move_cursor)
    {
        int old = self->items.current;
        if (old >= 0 && old < ROWS)
        {
            SingleHighlite__CloseItem(row_components[old]);
            colour_value(value_components[old], &SubMenuUnhighliteColour);
        }
        self->items.current = 0;
        SingleHighlite__TempDisableSound();
        SingleHighlite__OpenItem(row_components[0]);
        colour_value(value_components[0], &SubMenuHighliteColour);
        show_description(0);
    }
}

// Save and Revert do nothing, since our settings are saved in step_setting
static void page_keep(OptionsSubMenu *self)
{
    (void)self;
}

static bool page_changes_made(OptionsSubMenu *self)
{
    (void)self;
    return 0;
}

// Saves every change itself: the game's Save only runs when the game's own value list of the row moved
static void step_setting(OptionsSubMenu *self, int direction)
{
    int row = self->items.current;
    if (row < 0 || row >= page_rows(ultra_page))
    {
        return;
    }
    int id = pages[(int)ultra_page][row];
    int count = setting_table[id].count;
    ultra_value[id] = (ultra_value[id] + direction + count) % count;
    show_value(row);
    save_settings();
    show_description(row);
}

static void page_update(OptionsSubMenu *self, float dt)
{
    int direction = 0;
    if (FEInput__IsAutoPressed(g_pFEInput, FE_ALL_PADS, FE_LEFT, 1, 0))
    {
        direction = -1;
    }
    else if (FEInput__IsAutoPressed(g_pFEInput, FE_ALL_PADS, FE_RIGHT, 1, 0))
    {
        direction = 1;
    }
    int turn = FEInput__JustPressed(g_pFEInput, FE_ALL_PADS, PAD_R, 0, 0)
               - FEInput__JustPressed(g_pFEInput, FE_ALL_PADS, PAD_L, 0, 0);
    if (turn)
    {
        ultra_page = (ultra_page + turn + PAGES) % PAGES;
        show_page(self, 1);
        FEAudio__PlayAnimAudioEvent(turn > 0 ? "sfx_option_scroll_right" : "sfx_option_scroll_left", 0);
        direction = 0;
    }
    // The game's Update returns after moving the cursor, so no change then
    bool vertical = FEInput__IsAutoPressed(g_pFEInput, FE_ALL_PADS, FE_UP, 1, 0)
                    || FEInput__IsAutoPressed(g_pFEInput, FE_ALL_PADS, FE_DOWN, 1, 0);
    if (direction && !vertical)
    {
        step_setting(self, direction);
    }
    // hotkey in ultra.c opens the credits, outside the menu's update
    if (page_credits && FEInput__JustPressed(g_pFEInput, FE_ALL_PADS, PAD_Y, 0, 0))
    {
        ultra_open_credits = 1;
        FEAudio__PlayAnimAudioEvent("sfx_accept", 0);
    }
    // The game's Update centres the bar by its button textures, and the Y is ours
    add_button_textures();
    OptionsSubMenu__Update(self, dt);
    if (self->items.current != description_row)
    {
        show_description(self->items.current);
    }
    place_texts();
}

// OptionsGameplayMenuV2's vtable with our Update, Save, Revert and ChangesMade
void *OptionsGameplayMenuV2__dt(OptionsGameplayMenuV2 *self, short flags);
void OptionsSubMenu__GoBack(OptionsSubMenu *self);
static void *const page_vtable[8] = {0, 0, (void *)OptionsGameplayMenuV2__dt, (void *)page_update, (void *)page_keep,
                                     (void *)page_keep, (void *)page_changes_made, (void *)OptionsSubMenu__GoBack};

// The team select's quick gameplay options show our page when Z opened them
VTABLE_HOOK(0x802AE06C, QuickGameplayOptionsScene__SceneCreated, ultra_quick_created)  // its vtable +0x24
void ultra_quick_created(QuickGameplayOptionsScene *scene)
{
    if (!ultra_quick_page)
    {
        QuickGameplayOptionsScene__SceneCreated(scene);
        return;
    }
    ultra_quick_page = 0;
    scene->submenu = ultra_page_new(scene->handler.presentation, 0);
}

// Y CREDITS beside B BACK, given to the game's ButtonComponent (mButtons) as its second button so it centres both.
// The options don't load the game's Y, so it's our texture.
static void add_credits_button(OptionsSubMenu *page, TLSlide *bar_slide)
{
    TLImageInstance *template_image = instance_named(bar_slide, "B_button");
    TLInstance *image = instance_named(bar_slide, "ULTRA_Y");
    if (template_image && !image)
    {
        image = clone_image(&credits_image_copy, &bar_slide->instances, template_image, Y_TEXTURE_NAME, "ULTRA_Y",
                            0x554C5942, Y_BUTTON_WIDTH, Y_BUTTON_HEIGHT);
    }
    TLTextInstance *label = host_text(button_component, "ULTRA_Y_TEXT", 0x554C5954, &credits_label_buffer);
    if (!image || !label)
    {
        return;
    }
    image->visible = 1;
    TLInstance__SetAssetColour(image, white);
    TLInstance__SetAssetColour(&label->instance, white);
    TLTextInstance__SetString(label, TEXT("CREDITS"));
    ButtonComponent *bar = &page->bar;
    bar->images[1] = (TLImageInstance *)image;
    bar->labels[1] = label;
    bar->count = 2;
    bar->centred = 0;
    page_credits = 1;
}

OptionsSubMenu *ultra_page_new(FEPresentation *presentation, bool credits)
{
    OptionsGameplayMenuV2 *page = nlMalloc(sizeof(*page), 8, 0);
    if (!page)
    {
        return 0;
    }
    OptionsGameplayMenuV2__ctor(page, presentation, BS_B_ONLY, &dummy, -1);
    page->menu.vtable = page_vtable;

    TLInstance *layer = instance_named(slide_named(presentation, "Slide3"), "Layer");
    for (int i = 0; i < ROWS; i++)
    {
        row_components[i] = child_named(layer, row_names[i]);
        value_components[i] = child_named(layer, value_names[i]);
    }
    button_component = child_named(layer, "buttons");
    ULTRA_ASSERT(button_component);
    description_node = host_text(button_component, "ULTRA_TEXT", 0x554C5452, &description_buffer);
    header_node = host_text(button_component, "ULTRA_HEAD", 0x554C4844, &header_buffer);
    // The label we copy is transparent until the game fades it in
    if (header_node)
    {
        TLInstance__SetAssetColour(&header_node->instance, gold);
        TLInstance__SetAssetScale(&header_node->instance, 0.8f, 0.8f, 1.0f);
    }
    // L and R beside the page header, copies of the B button
    add_button_textures();
    TLSlide *bar_slide = TLComponentInstance__GetActiveSlide(button_component);
    TLImageInstance *template_image = bar_slide ? instance_named(bar_slide, "B_button") : 0;
    header_l = bar_slide ? instance_named(bar_slide, "ULTRA_L") : 0;
    header_r = bar_slide ? instance_named(bar_slide, "ULTRA_R") : 0;
    if (template_image && !header_l)
    {
        header_l = clone_image(&header_l_copy, &bar_slide->instances, template_image, L_TEXTURE_NAME, "ULTRA_L",
                               0x554C4C42, L_BUTTON_WIDTH, L_BUTTON_HEIGHT);
        header_r = clone_image(&header_r_copy, &bar_slide->instances, template_image, R_TEXTURE_NAME, "ULTRA_R",
                               0x554C5242, R_BUTTON_WIDTH, R_BUTTON_HEIGHT);
    }
    if (header_l && header_r)
    {
        header_l->visible = 1;
        header_r->visible = 1;
        TLInstance__SetAssetColour(header_l, white);
        TLInstance__SetAssetColour(header_r, white);
    }
    if (description_node)
    {
        TLInstance__SetAssetColour(&description_node->instance, white);
    }
    page_credits = 0;
    if (credits && bar_slide)
    {
        add_credits_button(&page->menu, bar_slide);
    }
    show_page(&page->menu, 0);
    return &page->menu;
}

// The last options row, CREDITS, becomes ULTRA MENU and is always shown (the game shows it once the Bowser Cup is won)
#define MS_CREDITS 6
VTABLE_HOOK(0x802AA798, OptionsScene__SceneCreated, ultra_options_created)  // __vt__12OptionsScene + 0x24
WORD_HOOK(0x800B41E4, 0x40820024, 0x48000024)  // bne 0x800B4208 -> b 0x800B4208: past the trophy in SceneCreated
void ultra_options_created(OptionsScene *scene)
{
    OptionsScene__SceneCreated(scene);
    FEPresentation *presentation = scene->handler.presentation;
    TLInstance *layer = instance_named(slide_named(presentation, "Slide1"), "Layer");
    TLInstance *row = child_named(layer, "MENU ITEM6");
    if (row)
    {
        set_text(row, "pauseresume", TEXT("ULTRA MENU"));
    }
    if (ultra_open_page)
    {
        ultra_open_page = 0;
        OptionsScene__ChangeMenuState(scene, MS_CREDITS);
    }
}
