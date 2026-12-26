// Jumps the slide of the loading screen into a match to its end: on the way in once the portraits are drawn, on the
// way out at once. The game only starts the load when the slide is over, and the picture stands still during the load
// anyway. Also has a faster atof for the text files a match load parses.

void SuperLoadingScene__Update(SuperLoadingScene *scene, float dt);

#define LOADING_HOLD 3      // frames the last picture is drawn, so both frame buffers have it when the load freezes it

// SuperLoadingScene::Update in its vtable; the scene moves on when its slide ends. A scene is only updated once
// everything it shows has loaded, so the screen after the load can end on its first update.
VTABLE_HOOK(0x802AA054, SuperLoadingScene__Update, loading_update)
void loading_update(SuperLoadingScene *scene, float dt)
{
    TLSlide *slide = scene->handler.presentation->current;
    float end = slide->start + slide->duration;
    if (scene->type == TT_OUT)
    {
        scene->handler.presentation->time = end;
    }
    // Wait for the portraits, or the frozen picture would lack them
    else if (scene->swapped && scene->held < LOADING_HOLD)
    {
        scene->handler.presentation->time = end - dt - 0.001f;
        scene->held++;
    }
    SuperLoadingScene__Update(scene, dt);
}

// SceneCreated loads both portraits from LoadingScreensUI.Res, starting at this li r3,28. The screen after the load
// (TT_OUT) is never drawn, so the stub skips them there. r31 is the scene
BRANCH_HOOK(0x800A7C08, 0x3860001C, loading_portraits_stub)
__asm__(".pushsection .text\n"
        ".globl loading_portraits_stub\n"
        "loading_portraits_stub:\n"
        "lwz 3,0x1C(31)\n"
        "cmpwi 3,1\n"
        "bne 1f\n"
        "b SuperLoadingScene__SceneCreated_portraits_done\n"
        "1:\n"
        "li 3,28\n"
        "b SuperLoadingScene__SceneCreated_portraits\n"
        ".popsection\n");

double atof(const char *text);

static const double LOADING_TENS[23] = {1e0, 1e1, 1e2, 1e3, 1e4, 1e5, 1e6, 1e7, 1e8, 1e9, 1e10, 1e11, 1e12, 1e13, 1e14,
                                        1e15, 1e16, 1e17, 1e18, 1e19, 1e20, 1e21, 1e22};

// Up to 15 significant digits and a power of ten up to 10^22 take one correctly rounded multiplication or division,
// which gives the library's result. Anything else returns false and goes to the library's atof.
static bool loading_fast_atof(const char *at, double *value)
{
    while (*at == ' ' || (*at >= '\t' && *at <= '\r'))
    {
        at++;
    }
    bool negative = *at == '-';
    if (*at == '-' || *at == '+')
    {
        at++;
    }
    if (at[0] == '0' && (at[1] | 0x20) == 'x')
    {
        return 0;
    }
    double mantissa = 0;
    int digits = 0, scale = 0;
    bool any = 0, fraction = 0;
    for (;; at++)
    {
        if (*at == '.' && !fraction)
        {
            fraction = 1;
            continue;
        }
        if (*at < '0' || *at > '9')
        {
            break;
        }
        any = 1;
        if (digits || *at != '0')
        {
            if (++digits > 15)
            {
                return 0;
            }
            mantissa = mantissa * 10 + (*at - '0');
        }
        if (fraction)
        {
            scale--;
        }
    }
    if (!any)
    {
        return 0;
    }
    if ((*at | 0x20) == 'e')
    {
        const char *e = at + 1;
        bool down = *e == '-';
        if (*e == '-' || *e == '+')
        {
            e++;
        }
        int exponent = 0;
        for (; *e >= '0' && *e <= '9'; e++)
        {
            exponent = exponent * 10 + (*e - '0');
            if (exponent > 400)
            {
                return 0;
            }
        }
        scale += down ? -exponent : exponent;
    }
    if (mantissa != 0 && (scale > 22 || scale < -22))
    {
        return 0;
    }
    double result = mantissa == 0 ? 0 : scale >= 0 ? mantissa * LOADING_TENS[scale] : mantissa / LOADING_TENS[-scale];
    *value = negative ? -result : result;
    return 1;
}

// The effects (templates.fx, 15,000 numbers) and the .ini files are text. The library's atof takes about 15,000 cycles
// a number, half a second of every match load.
ENTRY_HOOK(0x802350D8, 0x9421FFE0, atof, loading_atof)
double loading_atof(const char *text)
{
    double value;
    if (!loading_fast_atof(text, &value))
    {
        return atof(text);
    }
    ULTRA_ASSERT(value == atof(text));
    return value;
}
