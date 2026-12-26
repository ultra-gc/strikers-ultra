// Adds our cameras to CAMERA TYPE in the VISUAL options, after AUTO ZOOM and MANUAL ZOOM. CLOSE, END TO END and
// DIAGONAL are the gameplay camera with our own values in gCameraData. RETRO is the game's unused TopDownCamera,
// swapped in through g_eCurrentCameraType.

extern int g_eCurrentCameraType;
extern void *cCameraManager__m_cameraStack;
extern void *WorldManager__s_World;
// TopDownCamera's settings; the height is kept as float bits
extern char sbFocusOnBall;
extern unsigned sfCameraHeight;

// Near and far zoom, then both again for 16:9. Each has three knot tables, for nobody, home or away on the ball.
// Orientation 270 looks from the side of the pitch.
struct camera_data
{
    int knots_x, knots_y;
    const float *target_x[3], *field_x[3], *target_y[3], *field_y[3];
    float fov, distance, pitch, orientation;
};
extern struct camera_data gCameraData[4];
// GameplayCamera::Update's 0.2 to 0.7 of the way from near to far zoom (float bits, only read there)
extern unsigned camera_zoom_range[2];
#define CAMERA_ZOOM_NEAR 0x3E4CCCCD
#define CAMERA_ZOOM_FAR 0x3F333333
#define CAMERA_ZOOM_ALL 0x3F800000

// The camera byte of the save's VisualSettings
enum { CAMERA_NORMAL, CAMERA_CLOSE, CAMERA_END_TO_END, CAMERA_DIAGONAL, CAMERA_RETRO, CAMERA_MODES };

// eCameraType
enum { TYPE_TOP_DOWN = 6, TYPE_GAMEPLAY = 7 };
// 21 m is the game's, 14 m is close enough to follow the ball
#define CAMERA_HEIGHT_STOCK 0x41A80000
#define CAMERA_HEIGHT_RETRO 0x41600000

// Our knots across the pitch; along it we keep the game's near zoom knots
static const float camera_field_y[3] = {-11.65f, 0.0f, 11.65f};
static const float camera_close_x[2] = {-16.8f, 16.8f};
static const float camera_close_y[3] = {-6.5f, 0.0f, 6.0f};
// Stops short of the goal it stands behind
static const float camera_end_x[2][2] = {{-12.0f, 11.0f}, {-11.0f, 12.0f}};
static const float camera_end_y[3] = {-5.0f, 0.0f, 5.0f};
static const float camera_diagonal_x[2] = {-14.0f, 14.0f};
static const float camera_diagonal_y[3] = {-6.0f, 0.0f, 5.0f};
// Across the pitch it stays where the bottom of the picture is on the near wall; past that the stadium is empty
static const float camera_high_x[2] = {-13.3f, 13.3f};
static const float camera_high_y[3] = {-1.2f, -1.2f, -1.2f};
// Fixed between the spot and the goal for the penalties
static const float camera_penalty_x[2][2] = {{-15.5f, -15.5f}, {15.5f, 15.5f}};
static const float camera_penalty_y[3] = {0.0f, 0.0f, 0.0f};

// HIGH is the far end of MANUAL ZOOM. END TO END and DIAGONAL stand behind the humans' goal, turned around when only
// the away side has humans. The 16:9 FOV widens as the game's does (tan(fov / 2) times 4 / 3)
enum { VIEW_CLOSE, VIEW_END_TO_END, VIEW_DIAGONAL, VIEW_HIGH, VIEW_PENALTY };
static const struct
{
    float fov, wide_fov, distance, pitch, orientation[2];
    const float *target_x[2];
    const float *target_y;
} camera_views[5] = {
    {33.4f, 44.3f, 15.0f, 22.0f, {270.0f, 270.0f}, {camera_close_x, camera_close_x}, camera_close_y},
    {44.3f, 57.0f, 23.0f, 45.0f, {180.0f, 0.0f}, {camera_end_x[0], camera_end_x[1]}, camera_end_y},
    {38.0f, 49.3f, 22.0f, 40.0f, {225.0f, 315.0f}, {camera_diagonal_x, camera_diagonal_x}, camera_diagonal_y},
    {33.4f, 44.3f, 48.0f, 55.0f, {270.0f, 270.0f}, {camera_high_x, camera_high_x}, camera_high_y},
    {40.0f, 52.0f, 12.0f, 18.0f, {0.0f, 180.0f}, {camera_penalty_x[0], camera_penalty_x[1]}, camera_penalty_y},
};

static struct camera_data camera_stock[4] STATE;
static bool camera_stock_kept STATE;

static int camera_mode(void)
{
    int mode = g_pGameInfoManager ? g_pGameInfoManager->visual.camera : 0;
    return mode < CAMERA_MODES ? mode : CAMERA_NORMAL;
}

void camera_frame(void)
{
    int mode = camera_mode();
    if (!camera_stock_kept)
    {
        for (int i = 0; i < 4; i++)
        {
            copy_object(&camera_stock[i], &gCameraData[i], sizeof(camera_stock[i]));
        }
        camera_stock_kept = 1;
    }
    bool penalty = g_pGame && penalties_on && penalties_end;
    int away = penalty ? penalties_end > 0
                       : (mode == CAMERA_END_TO_END || mode == CAMERA_DIAGONAL) && g_pGame && human_sides() == 2;
    // MANUAL ZOOM's steps go all the way from CLOSE to HIGH. The near zoom alone shows after a goal
    // (m_ForceNeutralAndNearZoom), so it has to be a usable camera
    bool manual = mode == CAMERA_NORMAL && g_pGameInfoManager && !g_pGameInfoManager->visual.auto_zoom;
    camera_zoom_range[0] = manual ? 0 : CAMERA_ZOOM_NEAR;
    camera_zoom_range[1] = manual ? CAMERA_ZOOM_ALL : CAMERA_ZOOM_FAR;
    for (int i = 0; i < 4; i++)
    {
        struct camera_data *data = &gCameraData[i];
        int v = penalty ? VIEW_PENALTY : manual ? (i % 2 ? VIEW_HIGH : VIEW_CLOSE) : mode - CAMERA_CLOSE;
        if (!penalty && !manual && (mode < CAMERA_CLOSE || mode > CAMERA_DIAGONAL))
        {
            copy_object(data, &camera_stock[i], sizeof(*data));
            continue;
        }
        for (int k = 0; k < 3; k++)
        {
            data->target_x[k] = camera_views[v].target_x[away];
            data->field_x[k] = camera_stock[0].field_x[k];
            data->target_y[k] = camera_views[v].target_y;
            data->field_y[k] = camera_field_y;
        }
        data->fov = i < 2 ? camera_views[v].fov : camera_views[v].wide_fov;
        data->distance = camera_views[v].distance;
        data->pitch = camera_views[v].pitch;
        data->orientation = camera_views[v].orientation[away];
    }

    // TopDownCamera::Update reads the ball without checking it
    sbFocusOnBall = mode == CAMERA_RETRO && g_pBall;
    sfCameraHeight = mode == CAMERA_RETRO ? CAMERA_HEIGHT_RETRO : CAMERA_HEIGHT_STOCK;
    // The swap goes through World::HandleCameraSwitch
    if (!g_pGame || !cCameraManager__m_cameraStack || !WorldManager__s_World)
    {
        return;
    }
    if (g_eCurrentCameraType == TYPE_GAMEPLAY || g_eCurrentCameraType == TYPE_TOP_DOWN)
    {
        g_eCurrentCameraType = mode == CAMERA_RETRO && !penalty ? TYPE_TOP_DOWN : TYPE_GAMEPLAY;
    }
}

// The game's list only has AUTO ZOOM and MANUAL ZOOM. We handle left and right ourselves and keep the list on one of
// those two, so its Save and the ZOOM LEVEL row still work
static const unsigned short *const camera_types[] = {TEXT("AUTO ZOOM"), TEXT("MANUAL ZOOM"), TEXT("CLOSE"),
                                                     TEXT("END TO END"), TEXT("DIAGONAL"), TEXT("RETRO")};

// OptionsVisualMenuV2::Update in its vtable. The game's Update runs first
VTABLE_HOOK(0x802AA9BC, OptionsVisualMenuV2__Update, camera_visual_update)
void camera_visual_update(OptionsVisualMenuV2 *self, float dt)
{
    VisualSettings *settings = self->settings;
    int type = settings->camera && settings->camera < CAMERA_MODES ? settings->camera + 1 : !settings->auto_zoom;
    OptionsSubMenu__Update(&self->menu, dt);
    // Left wins over right, as in OptionsSubMenu::Update
    int direction = FEInput__IsAutoPressed(g_pFEInput, FE_ALL_PADS, FE_LEFT, 1, 0)
                        ? -1
                        : FEInput__IsAutoPressed(g_pFEInput, FE_ALL_PADS, FE_RIGHT, 1, 0);
    bool vertical = FEInput__IsAutoPressed(g_pFEInput, FE_ALL_PADS, FE_UP, 1, 0)
                    || FEInput__IsAutoPressed(g_pFEInput, FE_ALL_PADS, FE_DOWN, 1, 0);
    // Only write a change, since the game's checksum of the settings decides whether it saves
    if (direction && !vertical && self->menu.items.current == 0)
    {
        type = (type + direction + COUNT(camera_types)) % COUNT(camera_types);
        settings->auto_zoom = type != 1;
        settings->camera = type > 1 ? type - 1 : CAMERA_NORMAL;
    }
    SlideMenuList *list = self->menu.lists[0];
    if (list)
    {
        list->list.current = type == 1;
        set_value_text(list->component, camera_types[type]);
    }
    // ZOOM LEVEL only with MANUAL ZOOM
    MenuItem *zoom = &self->menu.items.items[1];
    zoom->instance->visible = type == 1;
    zoom->disabled = type != 1;
    ULTRA_ASSERT(self->menu.lists[1]);
    self->menu.lists[1]->component->visible = type == 1;
}
