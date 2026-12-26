// The ball's colour in the game modes, which modes.c picks. DrawableBall::Render draws the ball lit, then five unlit
// motion blur copies (BallBlurCB) in a constant 200 grey, which make up most of what you see. Our colour goes on the
// copies (ball_colour_blur_attach) and on the lit draw (ball_colour_cb).

void glUserAttach(const void *data, void *packet, bool perm);
void *glUserGetData(const void *data);
void *glUserAlloc(int type, unsigned long size, bool perm);
extern int g_nBallGlowA0;
extern int g_nBallGlowRed;
extern int g_nBallGlowGreen;
extern int g_nBallGlowBlue;

// eGLUserData
#define BALL_COLOUR_CONSTANT 7

static bool ball_colour_painted STATE;
static unsigned char ball_colour_rgb[3] STATE;
static int ball_colour_glow_alpha STATE;
static float ball_colour_phase STATE;

// DrawableObject::m_CB, called by DrawModel
typedef glModel *(*ball_colour_draw_cb)(glModel *model, int *view, unsigned long *layer);
static ball_colour_draw_cb ball_colour_stock_cb STATE;
typedef struct
{
    union
    {
        FIELD(0x98, ball_colour_draw_cb, callback);   // m_CB, none in the stock game
    };
} DrawableObject;

// The glow under the ball (DrawableModel's light blob)
static int ball_colour_stock_glow[4] STATE;
static bool ball_colour_glow_saved STATE;
static bool ball_colour_glow_ours STATE;

static void ball_colour_mix(const unsigned char *from, const unsigned char *to, float k)
{
    for (int i = 0; i < 3; i++)
    {
        ball_colour_rgb[i] = (unsigned char)(int)(from[i] + (to[i] - from[i]) * k);
    }
}

// Triangle wave, 0 to 1 and back per unit of phase
static float ball_colour_pulse(float dt, float rate)
{
    ball_colour_phase += dt * rate;
    ball_colour_phase -= (float)(int)ball_colour_phase;
    return ball_colour_phase < 0.5f ? 2.0f * ball_colour_phase : 2.0f - 2.0f * ball_colour_phase;
}

// The lit draw. The lighting doubles its colour (lighting/range is 2), so it gets half of ours
static glModel *ball_colour_cb(glModel *model, int *view, unsigned long *layer)
{
    if (ball_colour_stock_cb)
    {
        model = ball_colour_stock_cb(model, view, layer);
    }
    if (model && ball_colour_painted)
    {
        void *data = glUserAlloc(BALL_COLOUR_CONSTANT, 4, 0);
        unsigned char *colour = glUserGetData(data);
        for (int i = 0; i < 3; i++)
        {
            colour[i] = ball_colour_rgb[i] / 2;
        }
        colour[3] = 255;
        for (unsigned i = 0; i < model->packet_count; i++)
        {
            glUserAttach(data, glModel__packet(model, i), 0);
        }
    }
    return model;
}

// bl glUserAttach in BallBlurCB: ours goes over the copies' grey, their alpha stays
CALL_HOOK(0x8011E504, glUserAttach, ball_colour_blur_attach)
void ball_colour_blur_attach(void *data, void *packet, bool perm)
{
    if (ball_colour_painted)
    {
        unsigned char *colour = glUserGetData(data);
        for (int i = 0; i < 3; i++)
        {
            colour[i] = ball_colour_rgb[i];
        }
    }
    glUserAttach(data, packet, perm);
}

static void ball_colour_paint(bool painted)
{
    ball_colour_painted = painted;
    DrawableObject *drawable = g_pBall ? g_pBall->drawable : 0;
    if (drawable)
    {
        ball_colour_draw_cb *cb = &drawable->callback;
        if (painted && *cb != ball_colour_cb)
        {
            ball_colour_stock_cb = *cb;
            *cb = ball_colour_cb;
        }
        else if (!painted && *cb == ball_colour_cb)
        {
            *cb = ball_colour_stock_cb;
        }
    }
    int *glow[4] = {&g_nBallGlowRed, &g_nBallGlowGreen, &g_nBallGlowBlue, &g_nBallGlowA0};
    if (!ball_colour_glow_saved)
    {
        for (int i = 0; i < 4; i++)
        {
            ball_colour_stock_glow[i] = *glow[i];
        }
        ball_colour_glow_saved = 1;
    }
    if (painted)
    {
        // The glow is white in the game, so 200 grey of ours is full
        for (int i = 0; i < 3; i++)
        {
            int c = ball_colour_rgb[i] * 255 / 200;
            *glow[i] = c > 255 ? 255 : c;
        }
        *glow[3] = ball_colour_glow_alpha > 255 ? 255 : ball_colour_glow_alpha;
    }
    else if (ball_colour_glow_ours)
    {
        for (int i = 0; i < 4; i++)
        {
            *glow[i] = ball_colour_stock_glow[i];
        }
    }
    ball_colour_glow_ours = painted;
}
