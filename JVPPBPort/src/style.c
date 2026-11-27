// JVPPBPort: picture styles for the window views ([Display] Style in
// jvppbport.ini, or JVPPBPORT_STYLE=classic|lit|neon; Options -> SCREEN ->
// STYLE on handhelds).
//
//  - CLASSIC: the GBA's picture as it is.
//  - LIT: the table lit from the top left, as its art's painted shading is:
//    walls catch the light, their feet are in soft shade, the ramps cast a
//    shadow on the floor, and the ball has a soft shadow of its own.
//  - NEON: the table dark and cool; the edges of its walls and ramps are lit
//    like neon tubes in their own colors; its lights (lit arrows, letters,
//    signs) keep shining and glow; and the ball carries a light that lights
//    up the table around it as it rolls.
//
// What is a light: the table's art is almost all bright, strong colors, so
// color can't tell. Instead each table pixel's darkest brightness so far is
// kept (sprites and the GBA screen's parts aside): the art that never
// changes is always at it, and a light that is lit is brighter than its own
// unlit self, by as much as it glows.
//
// Everything is done on the window's own pixels (256 x the window's height),
// so the picture stays pixel-exact at any whole-number scale; only the glow
// is a separate, smooth picture added on top (platform.c). The game, the
// HUD, banners and menus are untouched: only the table's pixels change.
// The light map comes from the same collision-derived height map as the 3D
// view (view3d_maps.c), made once per table.
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <SDL.h>
#include "global.h"
#include "main.h"
#include "jvppbport.h"

#define TW PORT_TABLE_WIDTH
#define TH PORT_TABLE_HEIGHT

static int sStyle = -1;

static int ParseStyle(const char *s)
{
    if (!s)
        return -1;
    if (!SDL_strcasecmp(s, "classic"))
        return PORT_STYLE_CLASSIC;
    if (!SDL_strcasecmp(s, "lit"))
        return PORT_STYLE_LIT;
    if (!SDL_strcasecmp(s, "neon"))
        return PORT_STYLE_NEON;
    return -1;
}

int PortStyle(void)
{
    if (sStyle < 0)
    {
        sStyle = ParseStyle(getenv("JVPPBPORT_STYLE"));
        if (sStyle < 0)
            sStyle = ParseStyle(PortSettingGet("Display", "Style"));
        if (sStyle < 0)
        {
#ifdef PORT_HANDHELD
            sStyle = PORT_STYLE_LIT;
#else
            sStyle = PORT_STYLE_CLASSIC;
#endif
        }
    }
    return sStyle;
}

void PortSetStyle(int style)
{
    static const char *const names[] = {"Classic", "Lit", "Neon"};

    if (style < PORT_STYLE_CLASSIC || style > PORT_STYLE_NEON)
        return;
    sStyle = style;
    PortSettingSet("Display", "Style", names[style]);
}

// ---- The light map ----

// Toward the light (x left, y up the table, height): the art's own painted
// shading is lit from the top left.
#define LIGHT_X -0.45f
#define LIGHT_Y -0.60f
#define LIGHT_Z 0.66f
#define RELIEF 1.6f         // how strongly the height map's slopes are lit
#define CONTACT_DARK 0.28f  // at the foot of walls
#define RAMP_SHADOW 0.22f   // the ramps' shadow on the floor

static float sLight[TH][TW];  // brightness, 1 = as drawn
static float sEdge[TH][TW];   // NEON's tubes: 0-1, along the edges of walls and ramps
static int sLightField = -1;

static void Blur(float out[TH][TW], const float in[TH][TW], int r)
{
    static float tmp[TH][TW];
    int x, y, k;

    for (y = 0; y < TH; y++)
        for (x = 0; x < TW; x++)
        {
            float sum = 0;
            int n = 0;
            for (k = -r; k <= r; k++)
                if (x + k >= 0 && x + k < TW)
                    sum += in[y][x + k], n++;
            tmp[y][x] = sum / n;
        }
    for (y = 0; y < TH; y++)
        for (x = 0; x < TW; x++)
        {
            float sum = 0;
            int n = 0;
            for (k = -r; k <= r; k++)
                if (y + k >= 0 && y + k < TH)
                    sum += tmp[y + k][x], n++;
            out[y][x] = sum / n;
        }
}

static void BuildLight(void)
{
    static float h[TH][TW], wide[TH][TW], shadow[TH][TW], soft[TH][TW];
    const struct PortTableShape *s = PortBuildTableShape();
    float len = sqrtf(LIGHT_X * LIGHT_X + LIGHT_Y * LIGHT_Y + LIGHT_Z * LIGHT_Z);
    float lx = LIGHT_X / len, ly = LIGHT_Y / len, lz = LIGHT_Z / len, flat = 0.45f + 0.55f * lz;
    int x, y;

    Blur(h, s->floorH, 1);
    Blur(wide, s->floorH, 4);
    memset(shadow, 0, sizeof(shadow));
    for (y = 0; y < TH; y++)
        for (x = 0; x < TW; x++)
            if ((s->ramp[y][x] & RAMP_ART) && s->rampH[y][x] > 1)
            {
                // the ramp's art moved away from the light by its height
                float k = s->rampH[y][x] * 0.9f;
                int sx = (int)(x - LIGHT_X * k), sy = (int)(y - LIGHT_Y * k);
                if (sx >= 0 && sy >= 0 && sx < TW && sy < TH && !(s->ramp[sy][sx] & RAMP_ART))
                    shadow[sy][sx] = 1;
            }
    Blur(soft, shadow, 2);
    for (y = 0; y < TH; y++)
        for (x = 0; x < TW; x++)
        {
            float gx = (h[y][x < TW - 1 ? x + 1 : x] - h[y][x > 0 ? x - 1 : x]) * 0.5f * RELIEF;
            float gy = (h[y < TH - 1 ? y + 1 : y][x] - h[y > 0 ? y - 1 : y][x]) * 0.5f * RELIEF;
            float nl = sqrtf(gx * gx + gy * gy + 1), d = (-gx * lx - gy * ly + lz) / nl;
            float light = (0.45f + 0.55f * (d > 0 ? d : 0)) / flat, c = (wide[y][x] - h[y][x]) / 3.0f;
            light *= 1 - CONTACT_DARK * (c < 0 ? 0 : c > 1 ? 1 : c);
            light *= 1 - RAMP_SHADOW * (soft[y][x] > 1 ? 1 : soft[y][x]);
            sLight[y][x] = light < 0.4f ? 0.4f : light > 1.4f ? 1.4f : light;
            // tubes: where a wall rises (the slope of the height map) or a
            // ramp's art ends
            {
                float e = sqrtf(gx * gx + gy * gy) / RELIEF * 0.9f;
                int ramp = s->ramp[y][x] & RAMP_ART, k;
                static const int nb[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
                for (k = 0; k < 4 && ramp; k++)
                {
                    int nx = x + nb[k][0], ny = y + nb[k][1];
                    if (nx >= 0 && ny >= 0 && nx < TW && ny < TH && !(s->ramp[ny][nx] & RAMP_ART))
                        e = 1;
                }
                sEdge[y][x] = e > 1 ? 1 : e;
            }
        }
    sLightField = gMain.selectedField;
}

// ---- Each frame ----

#define NEON_AMBIENT 0.30f     // the table's brightness in NEON
#define NEON_SPRITES 0.78f     // Pokémon and other sprites
#define NEON_TUBE 0.95f        // how bright the tubes are
#define NEON_SATURATE 1.7f     // lights and tubes: colors made stronger
#define BALL_LIGHT_R 26.0f     // the ball's light's reach (table pixels)
#define BALL_LIGHT 0.85f       // ... and strength
#define BALL_SHADOW 0.45f      // how dark the ball's shadow is at its middle
#define GLOW_LIT 0.45f
#define GLOW_NEON 0.85f

static uint32_t sGlow[TH * TW];
static int sGlowW, sGlowH, sGlowOn;

static inline int Clamp255(float v)
{
    return v < 0 ? 0 : v > 255 ? 255 : (int)v;
}

static u8 sRest[TH][TW];  // each table pixel's darkest brightness so far (this table)
static int sRestField = -1;

static inline int Bright(uint32_t c)
{
    int r = (c >> 16) & 0xFF, g = (c >> 8) & 0xFF, b = c & 0xFF;
    return r > g ? (r > b ? r : b) : (g > b ? g : b);
}

// Each table frame, with the whole table's picture (the canvas, before the
// window is taken from it): keeps the darkest brightness of each pixel.
void PortStyleTrack(const uint32_t *table)
{
    static u8 sprites[TH * TW];
    const u8 *overlay = PortOverlayMask();
    int i;

    if (PortStyle() == PORT_STYLE_CLASSIC || PortTableFade() != 0)
        return;
    if (sRestField != gMain.selectedField)
    {
        memset(sRest, 0xFF, sizeof(sRest));
        sRestField = gMain.selectedField;
    }
    PortTableSpriteMaskRows(0, TH, sprites);
    for (i = 0; i < TH * TW; i++)
    {
        int v;
        if (sprites[i] || overlay[i])
            continue;
        v = Bright(table[i]);
        if (v < (&sRest[0][0])[i])
            (&sRest[0][0])[i] = v;
    }
}

// How lit board pixel (x, y) of color c is: 0 at rest, up to 1.
static float Emissive(uint32_t c, int x, int y)
{
    int d = Bright(c) - sRest[y][x];
    return d <= 12 ? 0 : d >= 60 ? 1 : (d - 12) / 48.0f;
}

// Styles the window's pixels: `pixels` (w x h, 0xAARRGGBB) are board rows
// top..top+h-1 of a table frame (changed in place). Afterwards PortStyleGlow
// has the glow to add, if any.
void PortStyleApply(uint32_t *pixels, int w, int h, int top)
{
    static u8 sprites[TH * TW];
    static float glowR[TH * TW], glowG[TH * TW], glowB[TH * TW], tmp[TH * TW];
    const u8 *overlay = PortOverlayMask() + top * TW;
    int style = PortStyle(), x, y, i, ballOn;
    int fade = PortTableFade();
    float fadeKeep = 1 - (fade < 0 ? -fade : fade) / 16.0f;
    float bx = gCurrentPinballGame->ball->positionQ0.x, by = gCurrentPinballGame->ball->positionQ0.y - top;
    float glowScale = style == PORT_STYLE_NEON ? GLOW_NEON : GLOW_LIT;

    sGlowOn = FALSE;
    if (style == PORT_STYLE_CLASSIC || w != TW || h > TH)
        return;
    if (sLightField != gMain.selectedField)
        BuildLight();
    PortTableSpriteMaskRows(top, h, sprites);
    // the ball is drawn (some sprite pixel at its middle) and in the window
    ballOn = by >= 0 && by < h && bx >= 0 && bx < w && sprites[(int)by * TW + (int)bx];

    for (y = 0; y < h; y++)
        for (x = 0; x < w; x++)
        {
            uint32_t c;
            float r, g, b, l, e = 0;
            i = y * w + x;
            glowR[i] = glowG[i] = glowB[i] = 0;
            if (overlay[i])
                continue;  // score row, banners, pause: as they are
            c = pixels[i];
            r = (c >> 16) & 0xFF, g = (c >> 8) & 0xFF, b = c & 0xFF;
            l = sprites[i] ? 1.0f : sLight[top + y][x];
            if (ballOn && !sprites[i])
            {
                // the ball's soft shadow, cast down and right (the light is top left)
                float dx = x - (bx + 2.0f), dy = y - (by + 3.0f), d2 = (dx * dx + dy * dy) / (5.5f * 5.5f);
                if (d2 < 1)
                    l *= 1 - BALL_SHADOW * (1 - d2) * (1 - d2);
            }
            if (style == PORT_STYLE_NEON)
            {
                float ballL = 0, tube = sprites[i] ? 0 : sEdge[top + y][x], lit, lum;
                e = Emissive(c, x, top + y);
                if (ballOn)
                {
                    float dx = x - bx, dy = y - by, d2 = dx * dx + dy * dy;
                    if (d2 < 9 * BALL_LIGHT_R * BALL_LIGHT_R)  // (negligible beyond)
                        ballL = BALL_LIGHT * expf(-d2 / (2 * BALL_LIGHT_R * BALL_LIGHT_R));
                }
                // dark and cool; the ball lights its surroundings; lights and
                // tubes shine in stronger colors
                l *= (sprites[i] ? NEON_SPRITES : NEON_AMBIENT) + ballL;
                lit = e > tube * NEON_TUBE ? e : tube * NEON_TUBE;
                lum = (r + g + b) / 3;
                if (lit > 0)
                {
                    float k = 1 + (NEON_SATURATE - 1) * lit;
                    r = lum + (r - lum) * k, g = lum + (g - lum) * k, b = lum + (b - lum) * k;
                }
                l = l * (1 - lit) + lit * 1.1f;
                r *= l * 0.86f, g *= l * 0.92f, b *= l * 1.14f;
                if (ballL > 0)  // the ball's light is a little warm
                    r += ballL * 14, g += ballL * 8;
                e = lit;  // what glows
            }
            else
            {
                e = Emissive(c, x, top + y);
                r *= l, g *= l, b *= l;
            }
            pixels[i] = (c & 0xFF000000) | (Clamp255(r) << 16) | (Clamp255(g) << 8) | Clamp255(b);
            if (e > 0)
            {
                glowR[i] = r * e, glowG[i] = g * e, glowB[i] = b * e;
                sGlowOn = TRUE;
            }
        }
    if (ballOn && style == PORT_STYLE_NEON)
    {
        // the ball glows a little itself
        int cx = (int)bx, cy = (int)by;
        for (y = cy - 4; y <= cy + 4; y++)
            for (x = cx - 4; x <= cx + 4; x++)
                if (x >= 0 && y >= 0 && x < w && y < h && sprites[y * w + x])
                    glowR[y * w + x] += 26, glowG[y * w + x] += 34, glowB[y * w + x] += 44, sGlowOn = TRUE;
    }
    if (!sGlowOn)
        return;
    // soften the glow: two box blurs, each a pass across and a pass down
    for (int pass = 0; pass < 2; pass++)
    {
        float *ch[3] = {glowR, glowG, glowB};
        for (int k = 0; k < 3; k++)
        {
            float *a = ch[k];
            const int r = 3;
            for (y = 0; y < h; y++)
            {
                float sum = 0;
                for (x = -r; x <= r; x++)
                    sum += a[y * w + (x < 0 ? 0 : x >= w ? w - 1 : x)];
                for (x = 0; x < w; x++)
                {
                    tmp[y * w + x] = sum / (2 * r + 1);
                    sum += a[y * w + (x + r + 1 >= w ? w - 1 : x + r + 1)] - a[y * w + (x - r < 0 ? 0 : x - r)];
                }
            }
            for (x = 0; x < w; x++)
            {
                float sum = 0;
                for (y = -r; y <= r; y++)
                    sum += tmp[(y < 0 ? 0 : y >= h ? h - 1 : y) * w + x];
                for (y = 0; y < h; y++)
                {
                    a[y * w + x] = sum / (2 * r + 1);
                    sum += tmp[(y + r + 1 >= h ? h - 1 : y + r + 1) * w + x] - tmp[(y - r < 0 ? 0 : y - r) * w + x];
                }
            }
        }
    }
    for (i = 0; i < w * h; i++)
    {
        float k = glowScale * fadeKeep * 1.6f;
        sGlow[i] = 0xFF000000u | (Clamp255(glowR[i] * k) << 16) | (Clamp255(glowG[i] * k) << 8) | Clamp255(glowB[i] * k);
    }
    sGlowW = w, sGlowH = h;
}

// The glow of the last styled frame (to be added on top, smoothly scaled),
// or NULL.
const uint32_t *PortStyleGlow(int *w, int *h)
{
    if (!sGlowOn)
        return NULL;
    *w = sGlowW, *h = sGlowH;
    return sGlow;
}

void PortStyleNoGlow(void)
{
    sGlowOn = FALSE;
}
