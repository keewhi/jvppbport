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

// Each table frame, with the table's picture (the canvas, before the window
// is taken from it) and the rows shown (top, h): keeps the darkest
// brightness of each pixel there.
void PortStyleTrack(const uint32_t *table, int top, int h)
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
    PortTableSpriteMaskRows(top, h, sprites + top * TW);
    for (i = top * TW; i < (top + h) * TW; i++)
    {
        int v;
        if (sprites[i] || overlay[i])
            continue;
        v = Bright(table[i]);
        if (v < (&sRest[0][0])[i])
            (&sRest[0][0])[i] = v;
    }
}


// The glow is gathered in a box that grows to take in each glowing cell;
// cells newly inside it are cleared first (so the buffer never needs a
// full clear), the box kept a blur's reach wider than what glows.
#define GLOW_R 3
static float sHalf[3][(TH / 2) * (TW / 2)];

static void GlowBox(int *x0, int *x1, int *y0, int *y1, int hx, int hy, int gw)
{
    int nx0 = *x1 < *x0 ? hx - GLOW_R - 1 : (hx - GLOW_R - 1 < *x0 ? hx - GLOW_R - 1 : *x0);
    int nx1 = *x1 < *x0 ? hx + GLOW_R + 1 : (hx + GLOW_R + 1 > *x1 ? hx + GLOW_R + 1 : *x1);
    int ny0 = *y1 < *y0 ? hy - GLOW_R - 1 : (hy - GLOW_R - 1 < *y0 ? hy - GLOW_R - 1 : *y0);
    int ny1 = *y1 < *y0 ? hy + GLOW_R + 1 : (hy + GLOW_R + 1 > *y1 ? hy + GLOW_R + 1 : *y1);
    int x, y, c;

    if (nx0 < 0) nx0 = 0;
    if (ny0 < 0) ny0 = 0;
    if (nx1 > gw - 1) nx1 = gw - 1;
    if (ny1 > TH / 2 - 1) ny1 = TH / 2 - 1;
    for (y = ny0; y <= ny1; y++)
        for (x = nx0; x <= nx1; x++)
            if (*x1 < *x0 || x < *x0 || x > *x1 || y < *y0 || y > *y1)
                for (c = 0; c < 3; c++)
                    sHalf[c][y * gw + x] = 0;
    *x0 = nx0, *x1 = nx1, *y0 = ny0, *y1 = ny1;
}

// The ball's light by squared distance / 4, x 256 (NEON).
#define BALL_LUT 1522  // 9 * BALL_LIGHT_R^2 / 4 + 1
static u16 sBallLut[BALL_LUT];

static void FillBallLut(void)
{
    int k;

    if (sBallLut[0])
        return;
    for (k = 0; k < BALL_LUT; k++)
        sBallLut[k] = (u16)(256 * BALL_LIGHT * expf(-(k * 4.0f) / (2 * BALL_LIGHT_R * BALL_LIGHT_R)) + 0.5f);
}

// Styles the window's pixels: `pixels` (w x h, 0xAARRGGBB) are board rows
// top..top+h-1 of a table frame (changed in place). Afterwards PortStyleGlow
// has the glow to add, if any. Most pixels need only a multiply, done in
// whole numbers; lights, tubes and the ball's surroundings get the rest.
void PortStyleApply(uint32_t *pixels, int w, int h, int top)
{
    static u8 sprites[TH * TW];
    static float tmp2[(TH / 2) * (TW / 2)];
    float (*half)[(TH / 2) * (TW / 2)] = sHalf;
    static u16 light8[TH][TW];  // sLight * 256
    static u8 edge8[TH][TW];    // sEdge * 255
    static int light8Field = -1;
    const u8 *overlay = PortOverlayMask() + top * TW;
    int style = PortStyle(), x, y, i, ballOn, neon = style == PORT_STYLE_NEON;
    int fade = PortTableFade();
    float fadeKeep = 1 - (fade < 0 ? -fade : fade) / 16.0f;
    float bx = gCurrentPinballGame->ball->positionQ0.x, by = gCurrentPinballGame->ball->positionQ0.y - top;
    float glowScale = neon ? GLOW_NEON : GLOW_LIT;
    int bx0, bx1, by0, by1;  // the box round the ball where its light or shadow reaches
    int gx0 = TW, gx1 = -1, gy0 = TH, gy1 = -1;  // the box of what glows (half size)

    sGlowOn = FALSE;
    if (style == PORT_STYLE_CLASSIC || w != TW || h > TH)
        return;
    if (sLightField != gMain.selectedField)
        BuildLight();
    if (light8Field != sLightField)
    {
        for (y = 0; y < TH; y++)
            for (x = 0; x < TW; x++)
                light8[y][x] = (u16)(sLight[y][x] * 256 + 0.5f), edge8[y][x] = (u8)(sEdge[y][x] * 255 + 0.5f);
        light8Field = sLightField;
    }
    PortTableSpriteMaskRows(top, h, sprites);
    FillBallLut();
    // the ball is drawn (some sprite pixel at its middle) and in the window
    ballOn = by >= 0 && by < h && bx >= 0 && bx < w && sprites[(int)by * TW + (int)bx];
    {
        int reach = neon ? (int)(3 * BALL_LIGHT_R) : 9;
        bx0 = ballOn ? (int)bx - reach : 1, bx1 = ballOn ? (int)bx + reach : 0;
        by0 = ballOn ? (int)by - reach : 1, by1 = ballOn ? (int)by + reach : 0;
    }
    for (y = 0; y < h; y++)
    {
        const u16 *lrow = light8[top + y];
        const u8 *erow = edge8[top + y], *rest = sRest[top + y];
        int nearBallRow = y >= by0 && y <= by1;
        for (x = 0; x < w; x++)
        {
            uint32_t c;
            int r, g, b, mx, d, e8, l, tube8, lit8;
            i = y * w + x;
            if (overlay[i])
                continue;  // score row, banners, pause: as they are
            c = pixels[i];
            r = (c >> 16) & 0xFF, g = (c >> 8) & 0xFF, b = c & 0xFF;
            mx = r > g ? (r > b ? r : b) : (g > b ? g : b);
            // how lit (a light brighter than its own rest): 0-255
            d = mx - rest[x];
            e8 = d <= 12 ? 0 : d >= 60 ? 255 : (d - 12) * 255 / 48;
            l = sprites[i] ? 256 : lrow[x];
            tube8 = neon && !sprites[i] ? erow[x] * 242 / 255 : 0;  // NEON_TUBE 0.95
            lit8 = e8 > tube8 ? e8 : tube8;
            if (!nearBallRow || x < bx0 || x > bx1)
            {
                if (!neon)
                {
                    if (!lit8)
                    {
                        // LIT, the usual pixel: one multiply
                        r = r * l >> 8, g = g * l >> 8, b = b * l >> 8;
                        pixels[i] = (c & 0xFF000000) | ((r > 255 ? 255 : r) << 16) | ((g > 255 ? 255 : g) << 8) | (b > 255 ? 255 : b);
                        continue;
                    }
                }
                else if (!lit8)
                {
                    // NEON, the usual pixel: dark and cool
                    l = l * (sprites[i] ? 200 : 77) >> 8;  // NEON_SPRITES, NEON_AMBIENT
                    r = r * l * 220 >> 16, g = g * l * 236 >> 16, b = b * l * 292 >> 16;
                    pixels[i] = (c & 0xFF000000) | ((r > 255 ? 255 : r) << 16) | ((g > 255 ? 255 : g) << 8) | (b > 255 ? 255 : b);
                    continue;
                }
            }
            else if (neon && !lit8)
            {
                // NEON near the ball, not a light: its light from a table, in whole numbers
                int dx = x - (int)bx, dy = y - (int)by, d2 = dx * dx + dy * dy, ball = 0;
                if (d2 < BALL_LUT * 4)
                    ball = sBallLut[d2 >> 2];
                if (!sprites[i] && (dx - 2) * (dx - 2) + (dy - 3) * (dy - 3) < 31)
                    goto slow;  // under the ball's shadow
                l = l * ((sprites[i] ? 200 : 77) + ball) >> 8;
                r = (r * l * 220 >> 16) + (ball * 14 >> 8), g = (g * l * 236 >> 16) + (ball * 8 >> 8), b = b * l * 292 >> 16;
                pixels[i] = (c & 0xFF000000) | ((r > 255 ? 255 : r) << 16) | ((g > 255 ? 255 : g) << 8) | (b > 255 ? 255 : b);
                continue;
            }
            if (lit8 && !(nearBallRow && x >= bx0 - 0 && x <= bx1 && ballOn
                          && (x - (int)bx - 2) * (x - (int)bx - 2) + (y - (int)by - 3) * (y - (int)by - 3) < 31))
            {
                // a light or a tube, in whole numbers
                int lum = (r + g + b) / 3, lm, ball = 0;
                if (neon)
                {
                    int k = 256 + (179 * lit8 >> 8);  // NEON_SATURATE 1.7
                    if (nearBallRow && x >= bx0 && x <= bx1)
                    {
                        int dx = x - (int)bx, dy = y - (int)by, d2 = dx * dx + dy * dy;
                        if (d2 < BALL_LUT * 4)
                            ball = sBallLut[d2 >> 2];
                    }
                    r = lum + ((r - lum) * k >> 8), g = lum + ((g - lum) * k >> 8), b = lum + ((b - lum) * k >> 8);
                    if (r < 0) r = 0;
                    if (g < 0) g = 0;
                    if (b < 0) b = 0;
                    lm = l * ((sprites[i] ? 200 : 77) + ball) >> 8;
                    lm = (lm * (255 - lit8) + 282 * lit8) / 255;  // lit: 1.1
                    r = (r * lm * 220 >> 16) + (ball * 14 >> 8), g = (g * lm * 236 >> 16) + (ball * 8 >> 8), b = b * lm * 292 >> 16;
                }
                else
                    r = r * l >> 8, g = g * l >> 8, b = b * l >> 8;
                if (r > 255) r = 255;
                if (g > 255) g = 255;
                if (b > 255) b = 255;
                pixels[i] = (c & 0xFF000000) | (r << 16) | (g << 8) | b;
                if (y < (h & ~1) && x < (w & ~1))
                {
                    int hx = x >> 1, hy = y >> 1, hi = hy * (w >> 1) + hx;
                    float e = lit8 * (0.25f / 255);
                    if (!sGlowOn || hx < gx0 || hx > gx1 || hy < gy0 || hy > gy1)
                        GlowBox(&gx0, &gx1, &gy0, &gy1, hx, hy, w >> 1);
                    half[0][hi] += r * e, half[1][hi] += g * e, half[2][hi] += b * e;
                    sGlowOn = TRUE;
                }
                continue;
            }
        slow:
            // the rest: lights, tubes, near the ball
            {
                float fr = r, fg = g, fb = b, fl = l / 256.0f, e = lit8 / 255.0f;
                if (ballOn && !sprites[i])
                {
                    // the ball's soft shadow, cast down and right (the light is top left)
                    float dx = x - (bx + 2.0f), dy = y - (by + 3.0f), d2 = (dx * dx + dy * dy) / (5.5f * 5.5f);
                    if (d2 < 1)
                        fl *= 1 - BALL_SHADOW * (1 - d2) * (1 - d2);
                }
                if (neon)
                {
                    float ballL = 0, lum;
                    if (ballOn)
                    {
                        float dx = x - bx, dy = y - by, d2 = dx * dx + dy * dy;
                        if (d2 < 9 * BALL_LIGHT_R * BALL_LIGHT_R)
                            ballL = BALL_LIGHT * expf(-d2 / (2 * BALL_LIGHT_R * BALL_LIGHT_R));
                    }
                    fl *= (sprites[i] ? NEON_SPRITES : NEON_AMBIENT) + ballL;
                    lum = (fr + fg + fb) / 3;
                    if (e > 0)
                    {
                        float k = 1 + (NEON_SATURATE - 1) * e;
                        fr = lum + (fr - lum) * k, fg = lum + (fg - lum) * k, fb = lum + (fb - lum) * k;
                    }
                    fl = fl * (1 - e) + e * 1.1f;
                    fr *= fl * 0.86f, fg *= fl * 0.92f, fb *= fl * 1.14f;
                    if (ballL > 0)  // the ball's light is a little warm
                        fr += ballL * 14, fg += ballL * 8;
                }
                else
                    fr *= fl, fg *= fl, fb *= fl;
                pixels[i] = (c & 0xFF000000) | (Clamp255(fr) << 16) | (Clamp255(fg) << 8) | Clamp255(fb);
                if (e > 0 && y < (h & ~1) && x < (w & ~1))
                {
                    // the glow, at half size (it's soft anyway; the GPU scales it up smoothly)
                    int hx = x >> 1, hy = y >> 1, hi = hy * (w >> 1) + hx;
                    if (!sGlowOn || hx < gx0 || hx > gx1 || hy < gy0 || hy > gy1)
                        GlowBox(&gx0, &gx1, &gy0, &gy1, hx, hy, w >> 1);
                    half[0][hi] += fr * e * 0.25f, half[1][hi] += fg * e * 0.25f, half[2][hi] += fb * e * 0.25f;
                    sGlowOn = TRUE;
                }
            }
        }
    }
    if (ballOn && neon)
    {
        // the ball glows a little itself
        int cx = (int)bx, cy = (int)by;
        for (y = cy - 4; y <= cy + 4; y++)
            for (x = cx - 4; x <= cx + 4; x++)
                if (x >= 0 && y >= 0 && x < (w & ~1) && y < (h & ~1) && sprites[y * w + x])
                {
                    int hx = x >> 1, hy = y >> 1, hi = hy * (w >> 1) + hx;
                    if (!sGlowOn || hx < gx0 || hx > gx1 || hy < gy0 || hy > gy1)
                        GlowBox(&gx0, &gx1, &gy0, &gy1, hx, hy, w >> 1);
                    half[0][hi] += 6.5f, half[1][hi] += 8.5f, half[2][hi] += 11, sGlowOn = TRUE;
                }
    }
    if (!sGlowOn)
        return;
    // The half-size glow softened (one box blur, over the glowing box only)
    // and made a picture; outside the box it is black.
    {
        int gw = w / 2, gh = h / 2, r = GLOW_R;
        float k = glowScale * fadeKeep * 1.6f / ((2 * r + 1) * (2 * r + 1));
        if (gy1 > gh - 1)
            gy1 = gh - 1;
        memset(sGlow, 0, gw * gh * sizeof(sGlow[0]));
        for (int c = 0; c < 3; c++)
        {
            float *a = half[c];
            for (y = gy0; y <= gy1; y++)
            {
                float sum = 0;
                for (x = gx0 - r; x <= gx0 + r; x++)
                    sum += x >= gx0 && x <= gx1 ? a[y * gw + x] : 0;
                for (x = gx0; x <= gx1; x++)
                {
                    tmp2[y * gw + x] = sum;
                    sum += (x + r + 1 <= gx1 ? a[y * gw + x + r + 1] : 0) - (x - r >= gx0 ? a[y * gw + x - r] : 0);
                }
            }
            for (x = gx0; x <= gx1; x++)
            {
                float sum = 0;
                for (y = gy0 - r; y <= gy0 + r; y++)
                    sum += y >= gy0 && y <= gy1 ? tmp2[y * gw + x] : 0;
                for (y = gy0; y <= gy1; y++)
                {
                    int v = Clamp255(sum * k), shift = 16 - 8 * c;
                    sGlow[y * gw + x] |= 0xFF000000u | ((uint32_t)v << shift);
                    sum += (y + r + 1 <= gy1 ? tmp2[(y + r + 1) * gw + x] : 0) - (y - r >= gy0 ? tmp2[(y - r) * gw + x] : 0);
                }
            }
        }
        sGlowW = gw, sGlowH = gh;
    }
}

// The glow of the last styled frame (to be added on top, smoothly scaled;
// half the picture's size), or NULL.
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
