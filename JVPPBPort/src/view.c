// JVPPBPort: how a Ruby/Sapphire table is shown ([Display] View in
// jvppbport.ini, or JVPPBPORT_VIEW=table|follow|3d):
//
//  - TABLE: the whole table at once (the port's own view).
//  - FOLLOW: a window onto the table, the table's full width and as tall as
//    the screen's shape allows (256 x 192 on a 4:3 screen: 1024 x 768 is
//    exactly 4x), following the ball like the GBA's camera. More of the
//    table than the GBA showed (240 x 160), never less.
//  - 3D: the same window, drawn as a tilted 3D table (view3d.c; experimental).
//
// Only drawing changes. The window is placed from the game's own camera
// (the GBA's 160 rows widened to the window's height, centered on the same
// spot), so it follows the ball the way the original does and frames the
// same scenes. The GBA screen's parts (score row, banners, pause) are put in
// the window instead of the middle of the table (staticview.c).
#include <stdlib.h>
#include <string.h>
#include <SDL.h>
#include "global.h"
#include "jvppbport.h"

#define FOLLOW_MIN_H PORT_SCREEN_HEIGHT
#define FOLLOW_MAX_H PORT_TABLE_HEIGHT

static int sMode = -1;
static int sHeight = 192;  // window rows (from the screen's shape)
static int sTop;           // board row of the window's top edge, this frame
static int sActive;        // this frame is a table frame shown through the window

static int ParseMode(const char *s)
{
    if (!s)
        return -1;
    if (!SDL_strcasecmp(s, "table") || !SDL_strcasecmp(s, "full"))
        return PORT_VIEW_TABLE;
    if (!SDL_strcasecmp(s, "follow"))
        return PORT_VIEW_FOLLOW;
    if (!SDL_strcasecmp(s, "3d"))
        return PORT_VIEW_3D;
    return -1;
}

int PortViewMode(void)
{
    if (sMode < 0)
    {
        sMode = ParseMode(getenv("JVPPBPORT_VIEW"));
        if (sMode < 0)
            sMode = ParseMode(PortSettingGet("Display", "View"));
        if (sMode < 0)
        {
#ifdef PORT_HANDHELD
            sMode = PORT_VIEW_FOLLOW;
#else
            sMode = PORT_VIEW_TABLE;
#endif
        }
        // The touch layouts (Android) are made around the whole table.
        if (PortTouchEnabled())
            sMode = PORT_VIEW_TABLE;
    }
    return sMode;
}

void PortSetViewMode(int mode)
{
    static const char *const names[] = {"Table", "Follow", "3D"};

    if (mode < PORT_VIEW_TABLE || mode > PORT_VIEW_3D || PortTouchEnabled())
        return;
    sMode = mode;
    PortSettingSet("Display", "View", names[mode]);
}

// The 3D view couldn't start (no GL ES): fall back to the flat window.
void PortViewNo3d(void)
{
    if (sMode == PORT_VIEW_3D)
        sMode = PORT_VIEW_FOLLOW;
}

// The picture's shape on screen (output pixels), for the window's height.
void PortFollowSetAspect(int outW, int outH)
{
    int h;

    if (outW <= 0 || outH <= 0)
        return;
    h = (PORT_TABLE_WIDTH * outH + outW / 2) / outW;
    sHeight = h < FOLLOW_MIN_H ? FOLLOW_MIN_H : h > FOLLOW_MAX_H ? FOLLOW_MAX_H : h;
}

// Each frame from the renderer (ppu.c): `tableMode` a Ruby/Sapphire table is
// drawn this frame, `cameraY` the game's camera (BG3's scroll, the GBA
// screen's top edge on the board).
void PortFollowUpdate(int tableMode, int cameraY)
{
    int top;

    sActive = tableMode && gPortStaticView && PortViewMode() != PORT_VIEW_TABLE;
    if (!sActive)
        return;
    top = cameraY + PORT_SCREEN_HEIGHT / 2 - sHeight / 2;
    if (top > PORT_TABLE_HEIGHT - sHeight)
        top = PORT_TABLE_HEIGHT - sHeight;
    if (top < 0)
        top = 0;
    sTop = top;
}

int PortFollowActive(void)
{
    return sActive;
}

int PortFollowTop(void)
{
    return sTop;
}

int PortFollowHeight(void)
{
    return sHeight;
}
