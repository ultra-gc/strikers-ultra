// Front end helpers for our textures, finding nodes by name, setting texts and copying the game's nodes. Included
// before menu.c.

#include "buttons.h"
#include "title_art.h"
#include "title_screen.h"

// UTF-16 like the game's texts
#define TEXT(string) ((const unsigned short *)u"" string)

static const unsigned char white[4] = {255, 255, 255, 255};

// Our texture names: "ZBUT", "LBUT", "RBUT", "YBUT"
#define Z_TEXTURE_NAME 0x5A425554
#define L_TEXTURE_NAME 0x4C425554
#define R_TEXTURE_NAME 0x52425554
#define Y_TEXTURE_NAME 0x59425554
#define METER_TEXTURE_NAME 0x4D544552   // "MTER"
#define METER_GLOW_TEXTURE_NAME 0x4D474C4F   // "MGLO"
// The title screen: "TSCR", "HINT", "VERS", "CRED"
#define SCREEN_TEXTURE_NAME 0x54534352
#define HINT_TEXTURE_NAME 0x48494E54
#define VERSION_TEXTURE_NAME 0x56455253
#define CREDIT_TEXTURE_NAME 0x43524544

// The front end may swap its texture list, so callers add them again every frame they draw
static void add_texture(unsigned long name, const void *data, unsigned long size)
{
    if (!glTextureLoad(name))
    {
        glTextureAdd(name, data, size);
    }
}

static void add_button_textures(void)
{
    add_texture(Z_TEXTURE_NAME, z_button_texture, sizeof(z_button_texture));
    add_texture(L_TEXTURE_NAME, l_button_texture, sizeof(l_button_texture));
    add_texture(R_TEXTURE_NAME, r_button_texture, sizeof(r_button_texture));
    add_texture(Y_TEXTURE_NAME, y_button_texture, sizeof(y_button_texture));
}

static void add_title_textures(void)
{
    add_texture(SCREEN_TEXTURE_NAME, title_screen_texture, sizeof(title_screen_texture));
    add_texture(HINT_TEXTURE_NAME, hint_texture, sizeof(hint_texture));
    add_texture(VERSION_TEXTURE_NAME, version_texture, sizeof(version_texture));
    add_texture(CREDIT_TEXTURE_NAME, credit_texture, sizeof(credit_texture));
}

static bool names_equal(const char *a, const char *b)
{
    while (*a && *a == *b)
    {
        a++;
        b++;
    }
    return *a == *b;
}

// A front end ring points to its last node, whose next is the first. next is a node's first word.
static void *ring_find(void *list, const char *name, int name_offset)
{
    void *node = list ? *(void **)list : 0;
    while (node)
    {
        if (names_equal((char *)node + name_offset, name))
        {
            return node;
        }
        if (node == list)
        {
            break;
        }
        node = *(void **)node;
    }
    return 0;
}

static TLSlide *slide_named(FEPresentation *presentation, const char *name)
{
    return ring_find(presentation->slides, name, offsetof(TLSlide, name));
}

static void *instance_named(TLSlide *slide, const char *name)
{
    return ring_find(slide->instances, name, offsetof(TLInstance, name));
}

static void *child_named(TLInstance *instance, const char *name)
{
    return ring_find(instance->children, name, offsetof(TLInstance, name));
}

static TLSlide *component_slides(TLInstance *component)
{
    return ((TLComponent *)component->component)->slides;
}

static void each_text(TLInstance *component, void (*action)(TLTextInstance *text, const void *arg), const void *arg)
{
    TLSlide *slides = component_slides(component);
    TLSlide *slide = slides ? slides->next : 0;
    while (slide)
    {
        TLInstance *instances = slide->instances;
        TLInstance *node = instances ? instances->next : 0;
        while (node)
        {
            if (node->type == TL_TEXT)
            {
                action((TLTextInstance *)node, arg);
            }
            if (node == instances)
            {
                break;
            }
            node = node->next;
        }
        if (slide == slides)
        {
            break;
        }
        slide = slide->next;
    }
}

static void text_set(TLTextInstance *text, const void *string)
{
    TLTextInstance__SetString(text, string);
}

// On every slide, so it shows whichever slide the game is on
static void set_value_text(TLInstance *component, const unsigned short *text)
{
    each_text(component, text_set, text);
}

// Back to the game's text: flag 8 (cleared by SetString) shows its loc id again
static void text_restore(TLTextInstance *text)
{
    text->overload_flags |= 8;
    text->font_string = 0;
}

// ASCII into a UTF-16 string, returns where it ends
static int text_put(unsigned short *to, int at, int size, const char *text)
{
    while (*text && at < size - 1)
    {
        to[at++] = (unsigned char)*text++;
    }
    to[at] = 0;
    return at;
}

static int text_put_number(unsigned short *to, int at, int size, int n)
{
    if (n >= 10)
    {
        at = text_put_number(to, at, size, n / 10);
    }
    char digit[2] = {(char)('0' + n % 10), 0};
    return text_put(to, at, size, digit);
}

// A new HUD every match, so it's looked up every time
static BaseSceneHandler *match_hud(void)
{
    BaseGameSceneManager *manager = OverlayManager__s_pInstance;
    BaseSceneHandler *hud = manager ? BaseGameSceneManager__GetScene(manager, OVERLAY_HUD) : 0;
    FEScene *scene = hud ? hud->scene : 0;
    return scene && scene->valid && hud->presentation ? hud : 0;
}

static TLInstance *hud_layer(BaseSceneHandler *hud, int out)
{
    TLSlide *slide = slide_named(hud->presentation, out ? "OUT" : "IN");
    return slide ? instance_named(slide, "Layer") : 0;
}

static void *hud_name(TLInstance *layer, int side)
{
    return child_named(layer, side ? "RIGHT NAME" : "LEFT NAME");
}

static void *slide1_node(BaseSceneHandler *scene, const char *name)
{
    TLSlide *slide = slide_named(scene->presentation, "Slide1");
    TLInstance *layer = slide ? instance_named(slide, "Layer") : 0;
    return layer ? child_named(layer, name) : 0;
}

static void copy_object(void *to, const void *from, int size)
{
    unsigned *t = to;
    const unsigned *f = from;
    for (int i = 0; i < size / 4; i++)
    {
        t[i] = f[i];
    }
}

static void ring_append(TLInstance **ring, TLInstance *node)
{
    TLInstance *last = *ring;
    TLInstance *first = last->next;
    node->next = first;
    node->prev = last;
    last->next = node;
    first->prev = node;
    *ring = node;
}

static void name_node(TLInstance *node, const char *name, unsigned hash)
{
    for (int i = 0; i < 32; i++)
    {
        node->name[i] = name[i];
        if (!name[i])
        {
            for (i++; i < 32; i++)
            {
                node->name[i] = 0;
            }
            break;
        }
    }
    node->hash = hash;
}

// Measured as CentreButtons does. 0 until the screen's font has loaded.
static int text_width(TLTextInstance *label, const unsigned short *text)
{
    const FEFontResource *resource = ((FEText *)label->instance.component)->font;
    void *font = resource ? resource->font : 0;
    int width = 0;
    unsigned short previous = 0;
    for (const unsigned short *c = text; font && *c; c++)
    {
        width += nlFont__GetCharWidth(font, *c, previous);
        previous = *c;
    }
    return width;
}

static float label_width(TLTextInstance *label, const unsigned short *text)
{
    return (float)(int)(label->instance.attributes.scale.x * text_width(label, text));
}

// A copy of a game image showing one of our textures
struct image_copy
{
    TLImageInstance node;
    FEImage lib;
    FETextureResource resource;
} __attribute__((aligned(8)));

// Our own library object and resource for a game image, so it shows one of our textures
struct image_swap
{
    FEImage lib;
    FETextureResource resource;
} __attribute__((aligned(8)));

static void swap_image_texture(struct image_swap *swap, TLImageInstance *node, unsigned texture)
{
    if (node->instance.component == &swap->lib)
    {
        return;
    }
    copy_object(&swap->lib, node->instance.component, sizeof(swap->lib));
    copy_object(&swap->resource, swap->lib.texture, sizeof(swap->resource));
    swap->resource.texture = texture;
    swap->resource.valid = 1;
    swap->lib.texture = &swap->resource;
    node->instance.component = &swap->lib;
}

static TLInstance *clone_image(struct image_copy *copy, TLInstance **ring, TLImageInstance *template_image,
                               unsigned texture, const char *name, unsigned hash, float width, float height)
{
    copy_object(&copy->node, template_image, sizeof(copy->node));
    copy_object(&copy->lib, template_image->instance.component, sizeof(copy->lib));
    copy_object(&copy->resource, copy->lib.texture, sizeof(copy->resource));
    copy->resource.texture = texture;
    // The one we copied may still be loading
    copy->resource.valid = 1;
    copy->lib.texture = &copy->resource;
    copy->node.instance.component = &copy->lib;
    // The draw takes the resource from the library object, ButtonComponent::CentreButtons from the image itself
    copy->node.texture = &copy->resource;
    name_node(&copy->node.instance, name, hash);
    TLInstance__SetAssetScale(&copy->node.instance, width / 100.0f, height / 100.0f, 1.0f);
    ring_append(ring, &copy->node.instance);
    return &copy->node.instance;
}

static TLTextInstance *clone_text(TLTextInstance *copy, TLInstance **ring, const TLTextInstance *source,
                                  const char *name, unsigned hash)
{
    copy_object(copy, source, sizeof(*copy));
    copy->font_string = 0;
    name_node(&copy->instance, name, hash);
    ring_append(ring, &copy->instance);
    return copy;
}
