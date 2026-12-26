// On the title screen our picture replaces the logo (title_screen.py). The Z hint, the version and BY ASMGECKO
// (title_art.py) are copies of a game image in PRESS START's slide, which the game always draws.

static struct image_copy title_copies[3] STATE;
static struct image_swap title_swap STATE;
static const unsigned char clear[4] = {0, 0, 0, 0};

// x and y are screen coordinates, below is the component's y
static TLInstance *title_picture(struct image_copy *copy, TLSlide *slide, TLImageInstance *template_image,
                                 unsigned texture, const char *name, unsigned hash, float width, float height, float x,
                                 float y, float below)
{
    TLInstance *node = clone_image(copy, &slide->instances, template_image, texture, name, hash, width, height);
    TLInstance__SetAssetColour(node, white);
    TLInstance__SetAssetPosition(node, x, y - below, 0.0f);
    return node;
}

static void title_extras(FEPresentation *presentation)
{
    TLInstance *layer = instance_named(slide_named(presentation, "Slide1"), "Layer2");
    TLInstance *component = layer ? child_named(layer, "Component2") : 0;
    TLSlide *slide = component ? TLComponentInstance__GetActiveSlide(component) : 0;
    // The copyright line is the image our copies are made of
    TLImageInstance *template_image = layer ? child_named(layer, "tempcopyright") : 0;
    if (!slide || !template_image)
    {
        return;
    }
    if (instance_named(slide, "ULTRA_HINT"))
    {
        return;
    }
    add_title_textures();
    // The title draws in reverse, so PRESS START's component, the first child, ends up on top of the logo
    float below = component->attributes.position.y;
    title_picture(&title_copies[0], slide, template_image, HINT_TEXTURE_NAME, "ULTRA_HINT", 0x55534849, HINT_WIDTH,
                  HINT_HEIGHT, 239.0f, -210.0f, below);
    // The version starts at the credit line's old left edge, the name just under ULTRA
    title_picture(&title_copies[1], slide, template_image, VERSION_TEXTURE_NAME, "ULTRA_VERSION", 0x55535652,
                  VERSION_WIDTH, VERSION_HEIGHT, -302.0f + VERSION_WIDTH / 2.0f, -218.0f, below);
    title_picture(&title_copies[2], slide, template_image, CREDIT_TEXTURE_NAME, "ULTRA_CREDIT", 0x55534352,
                  CREDIT_WIDTH, CREDIT_HEIGHT, 0.0f, -92.0f, below);
}

// Our full screen picture in the logo's place, without the burst and the registered mark
static void title_swap_logo(FEPresentation *presentation)
{
    TLInstance *layer = instance_named(slide_named(presentation, "Slide1"), "Layer2");
    TLInstance *component = layer ? child_named(layer, "Component") : 0;
    TLSlide *burst_slide = component ? TLComponentInstance__GetActiveSlide(component) : 0;
    TLInstance *burst = burst_slide ? instance_named(burst_slide, "BIG-STAR_CENTERED") : 0;
    TLImageInstance *logo = layer ? child_named(layer, "ss_logo") : 0;
    TLInstance *mark = layer ? child_named(layer, "R") : 0;
    TLInstance *copyright = layer ? child_named(layer, "tempcopyright") : 0;
    if (burst)
    {
        TLInstance__SetAssetColour(burst, clear);
    }
    if (mark)
    {
        TLInstance__SetAssetColour(mark, clear);
    }
    // Its text is 2 units left of the middle of its image
    if (copyright)
    {
        TLInstance__SetAssetPosition(copyright, 2.0f, -144.0f, 0.0f);
    }
    if (logo && glTextureLoad(SCREEN_TEXTURE_NAME))
    {
        swap_image_texture(&title_swap, logo, SCREEN_TEXTURE_NAME);
        TLInstance__SetAssetColour(&logo->instance, white);
        TLInstance__SetAssetScale(&logo->instance, 6.4f, 4.8f, 1.0f);
        TLInstance__SetAssetPosition(&logo->instance, 0.0f, 0.0f, 0.0f);
    }
}

// The front end may swap its texture list, so the textures are checked every frame
VTABLE_HOOK(0x802AA31C, TitleScene__Update, ultra_title_update)  // __vt__10TitleScene + 0xC
void ultra_title_update(BaseSceneHandler *scene, float dt)
{
    TitleScene__Update(scene, dt);
    add_title_textures();
    title_swap_logo(scene->presentation);
    // The screen may not be ready in its first frames
    title_extras(scene->presentation);
}
