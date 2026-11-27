// JVPPBPort: the 3D view's shapes, worked out from the game's own collision
// data. Nothing here changes what the game does: it only reads the tables.
//
// Debug: JVPPBPORT_MAPDUMP=<frame> writes, at that frame of a Ruby or
// Sapphire game, pictures (PPM) of the board layers, their priorities and
// each collision slot into the data folder, then carries on.
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include "global.h"
#include "main.h"
#include "constants/fields.h"
#include "jvppbport.h"

#define TW PORT_TABLE_WIDTH
#define TH PORT_TABLE_HEIGHT

static void WritePpm(const char *name, const uint32_t *argb, int w, int h)
{
    char path[1100];
    FILE *f = fopen(PortDataPath(path, sizeof(path), name), "wb");
    int i;

    if (!f)
        return;
    fprintf(f, "P6\n%d %d\n255\n", w, h);
    for (i = 0; i < w * h; i++)
    {
        u8 rgb[3] = {argb[i] >> 16, argb[i] >> 8, argb[i]};
        if (!(argb[i] >> 24))
            rgb[0] = 255, rgb[1] = 0, rgb[2] = 255;  // transparent: magenta
        fwrite(rgb, 3, 1, f);
    }
    fclose(f);
}

// The collision type (low nibble) and trigger (high nibble) at half-pixel
// board position (x2, y2) on board layer `layer` (0, 2 or 3:
// boardLayerDepth), read exactly as the game's CollisionCheck_* functions
// do: the maps are 512x512 half-pixel pages, and page p of layer l is
// collision slot l + p. -1: no map there.
int PortCollisionAt(int layer, int x2, int y2, u16 *angle)
{
    const struct BoardCollisionDataSet *c = &gBoardConfig.fieldLayout.collision;
    int page, slot, tile;

    if (x2 < 0 || y2 < 0 || x2 >= 512)
        return -1;
    page = (y2 / 8) / 64;
    slot = layer + page;
    if (slot > 3 || !c->tileData[slot] || !c->typeData[slot])
        return -1;
    tile = c->tileData[slot][((y2 / 8) % 64) * 64 + x2 / 8];
    if (angle)
        *angle = c->angleData[slot][tile * 64 + (y2 % 8) * 8 + x2 % 8];
    return c->typeData[slot][tile * 64 + (y2 % 8) * 8 + x2 % 8];
}

// ---- The table's shape ----
//
// Heights are in table pixels. The collision maps hold walls as outlines
// (half-pixel lines) with nothing filled in, so the solid parts are found
// by what the ball can reach:
//  - Floor (drawn with BG3, the table's art): the open area the ball can roll
//    on (layer 0, flood-filled from the ball's spawn spot and the ball) is
//    at 0. Wall lines and the islands they enclose
//    are walls; the area outside the outer wall is the table's rim.
//  - Ramps (BG2, the ramp art, which the ball rolls under on the floor and
//    over on a ramp): the open area of collision layer 2 under the ramp art,
//    flood-filled from layer 0's "up a layer" zones. A ramp rises with the
//    distance the ball travels from where it gets on, levels off, and comes
//    down again near layer 2's "down a layer" zones.
//  - BG1 (rails and wall tops drawn over the ramps) sits just on top of what
//    is under it.
//  - Sprites (view3d.c) lie on the surface of their layer at their middle:
//    the GBA's sprite priority says which (the ball is priority 3 on the
//    floor, 2 on a ramp).

#define WALL_H 4.0f
#define RIM_H 6.0f
#define RAMP_H 12.0f
#define RAMP_RISE 36.0f   // table pixels from a ramp's ends to its full height
#define BALL_R 7.0f       // the collision maps trace the ball's middle: walls are this far out
#define BEVEL 2.5f        // table pixels over which a wall rises to its full height
#define RAMP_ART_D 4      // off the art, how far from a lane to look for it
#define LANE_MAX_W 16     // table pixels: wider open areas aren't ramp lanes
#define TRIGGER_UP 2     // RUBY_/SAPPHIRE_TRIGGER_CHANGE_LAYER_UP
#define TRIGGER_DOWN 3

static struct PortTableShape sShape;
static u8 sMark[TH][TW];
static s16 sDist[2][TH][TW];
static int sQueue[TH * TW];

static int Wall0(int x, int y)
{
    int dx, dy;
    for (dy = 0; dy < 2; dy++)
        for (dx = 0; dx < 2; dx++)
        {
            int t = PortCollisionAt(0, x * 2 + dx, y * 2 + dy, NULL);
            if (t > 0 && (t & 0xF))
                return TRUE;
        }
    return FALSE;
}

// Trigger number at (x, y) of a layer: the first trigger among the four half-pixels.
static int TriggerAt(int layer, int x, int y)
{
    int dx, dy;
    for (dy = 0; dy < 2; dy++)
        for (dx = 0; dx < 2; dx++)
        {
            int t = PortCollisionAt(layer, x * 2 + dx, y * 2 + dy, NULL);
            if (t > 0 && (t >> 4))
                return t >> 4;
        }
    return 0;
}

// Open on layer 2 (a map exists there and no wall).
static int Open2(int x, int y)
{
    int dx, dy, any = FALSE;
    for (dy = 0; dy < 2; dy++)
        for (dx = 0; dx < 2; dx++)
        {
            int t = PortCollisionAt(2, x * 2 + dx, y * 2 + dy, NULL);
            if (t < 0)
                return FALSE;
            if (t & 0xF)
                return FALSE;
            any = TRUE;
        }
    return any;
}

// Breadth-first distances (4-neighbours) over the pixels where ok[y][x],
// from the seeds already in the queue (dist 0); others get -1.
static void Distances(s16 dist[TH][TW], u8 ok[TH][TW], int head, int tail)
{
    static const int dx[4] = {1, -1, 0, 0}, dy[4] = {0, 0, 1, -1};
    while (head < tail)
    {
        int p = sQueue[head++], x = p % TW, y = p / TW, i;
        for (i = 0; i < 4; i++)
        {
            int nx = x + dx[i], ny = y + dy[i];
            if (nx < 0 || ny < 0 || nx >= TW || ny >= TH || !ok[ny][nx] || dist[ny][nx] >= 0)
                continue;
            dist[ny][nx] = dist[y][x] + 1;
            sQueue[tail++] = ny * TW + nx;
        }
    }
}

// Exact Euclidean distance to the nearest pixel with in[y][x] set
// (Felzenszwalb and Huttenlocher's two-pass method).
static void DistanceTo(float out[TH][TW], const u8 in[TH][TW])
{
    static float f[TH > TW ? TH : TW], d[TH > TW ? TH : TW], z[(TH > TW ? TH : TW) + 1];
    static int v[TH > TW ? TH : TW];
    static float g[TH][TW];
    const float inf = 1e9f;
    int x, y, n, q, k;

    for (y = 0; y < TH; y++)
        for (x = 0; x < TW; x++)
            g[y][x] = in[y][x] ? 0 : inf;
    for (int pass = 0; pass < 2; pass++)
    {
        int lines = pass ? TH : TW;
        n = pass ? TW : TH;
        for (int line = 0; line < lines; line++)
        {
            for (q = 0; q < n; q++)
                f[q] = pass ? g[line][q] : g[q][line];
            k = 0, v[0] = 0, z[0] = -inf, z[1] = inf;
            for (q = 1; q < n; q++)
            {
                float sv;
                for (;;)
                {
                    sv = ((f[q] + q * q) - (f[v[k]] + v[k] * v[k])) / (2.0f * q - 2.0f * v[k]);
                    if (sv > z[k] || k == 0)
                        break;
                    k--;
                }
                if (sv <= z[k] && k == 0)
                {
                    v[0] = q, z[0] = -inf, z[1] = inf;
                    continue;
                }
                k++, v[k] = q, z[k] = sv, z[k + 1] = inf;
            }
            k = 0;
            for (q = 0; q < n; q++)
            {
                while (z[k + 1] < q)
                    k++;
                d[q] = (q - v[k]) * (q - v[k]) + f[v[k]];
            }
            for (q = 0; q < n; q++)
            {
                if (pass)
                    g[line][q] = d[q];
                else
                    g[q][line] = d[q];
            }
        }
    }
    for (y = 0; y < TH; y++)
        for (x = 0; x < TW; x++)
            out[y][x] = sqrtf(g[y][x]);
}

static float Smooth(float t)
{
    if (t <= 0)
        return 0;
    if (t >= 1)
        return 1;
    return t * t * (3 - 2 * t);
}

// Works out the shape of the table now on screen (call on a table frame:
// it uses the ramp art of this frame's BG2).
const struct PortTableShape *PortBuildTableShape(void)
{
    static uint32_t bg2[TH * TW];
    static u8 open[TH][TW], ramp2[TH][TW];
    struct PortTableShape *s = &sShape;
    int x, y, head, tail;
    int sx = gBoardConfig.fieldLayout.ballSpawnX, sy = gBoardConfig.fieldLayout.ballSpawnY;
    int bx = gCurrentPinballGame->ball->positionQ0.x, by = gCurrentPinballGame->ball->positionQ0.y;
    int hasRamps = gMain.selectedField < FIELD_BONUS_START && PortCollisionAt(2, 0, 0, NULL) >= 0;

    memset(s, 0, sizeof(*s));
    s->field = gMain.selectedField;
    PortTableLayer(1, bg2, NULL);

    // Floor: what the ball can reach on layer 0.
    for (y = 0; y < TH; y++)
        for (x = 0; x < TW; x++)
            open[y][x] = !Wall0(x, y);
    memset(sDist, 0xFF, sizeof(sDist));
    tail = 0;
#define SEED(px, py) do { int _x = (px), _y = (py); \
        if (_x >= 0 && _y >= 0 && _x < TW && _y < TH && open[_y][_x] && sDist[0][_y][_x] < 0) \
        { sDist[0][_y][_x] = 0; sQueue[tail++] = _y * TW + _x; } } while (0)
    // From where the ball starts and where it is. (Not from the trigger
    // zones: some lie inside walled-off spots, like the picture screen's
    // catch area, which would become pits.)
    SEED(sx, sy);
    SEED(bx, by);
    Distances(sDist[0], open, 0, tail);
    // The rest: the rim (reached from the picture's edge without crossing
    // the playfield) or islands and walls.
    memset(sMark, 0, sizeof(sMark));
    for (y = 0; y < TH; y++)
        for (x = 0; x < TW; x++)
            sMark[y][x] = sDist[0][y][x] < 0;  // not playfield
    memset(sDist[1], 0xFF, sizeof(sDist[1]));
    tail = 0;
    for (y = 0; y < TH; y++)
        for (x = 0; x < TW; x++)
            if ((x == 0 || y == 0 || x == TW - 1 || y == TH - 1) && sMark[y][x] && !Wall0(x, y))
                sDist[1][y][x] = 0, sQueue[tail++] = y * TW + x;
    for (y = 0; y < TH; y++)  // the rim doesn't spread through wall lines
        for (x = 0; x < TW; x++)
            ramp2[y][x] = sMark[y][x] && !Wall0(x, y);
    Distances(sDist[1], ramp2, 0, tail);
    // The ball's middle stays BALL_R from the walls, so the drawn floor
    // reaches that much further; walls rise from there over BEVEL, so the
    // art's drawn wall edges land on the slope.
    {
        static u8 centre[TH][TW];
        static float out[TH][TW], h[TH][TW];
        for (y = 0; y < TH; y++)
            for (x = 0; x < TW; x++)
                centre[y][x] = sDist[0][y][x] >= 0;
        DistanceTo(out, centre);
        for (y = 0; y < TH; y++)
            for (x = 0; x < TW; x++)
            {
                float top = sDist[1][y][x] >= 0 ? RIM_H : WALL_H;
                s->playfield[y][x] = out[y][x] <= BALL_R;
                h[y][x] = s->playfield[y][x] ? 0 : top * Smooth((out[y][x] - BALL_R) / BEVEL);
            }
        // soften the step where walls meet the rim, and the pixel steps along
        // diagonal walls (two passes); the floor stays at 0
        for (int pass = 0; pass < 2; pass++)
        {
        if (pass)
            memcpy(h, s->floorH, sizeof(h));
        for (y = 0; y < TH; y++)
            for (x = 0; x < TW; x++)
            {
                float sum = 0;
                int n = 0, dx, dy;
                if (s->playfield[y][x])
                {
                    s->floorH[y][x] = 0;
                    continue;
                }
                for (dy = -1; dy <= 1; dy++)
                    for (dx = -1; dx <= 1; dx++)
                        if (x + dx >= 0 && y + dy >= 0 && x + dx < TW && y + dy < TH)
                            sum += h[y + dy][x + dx], n++;
                s->floorH[y][x] = sum / n;
            }
        }
    }

    // Ramps.
    memset(ramp2, 0, sizeof(ramp2));
    if (hasRamps)
    {
        // Where the ramp can be: inside a lane of layer 2 (open, with a wall
        // close by on both sides along one of four directions). The ramp
        // art isn't used for this: the GBA draws raised ramps shifted up the
        // table (a perspective trick), so it doesn't sit on the lane.
        static u8 wall2[TH][TW];
        for (y = 0; y < TH; y++)
            for (x = 0; x < TW; x++)
                wall2[y][x] = !Open2(x, y) && PortCollisionAt(2, x * 2, y * 2, NULL) >= 0;
        for (y = 0; y < TH; y++)
            for (x = 0; x < TW; x++)
            {
                static const int dirs[4][2] = {{1, 0}, {0, 1}, {1, 1}, {1, -1}};
                int d, lane = FALSE;
                open[y][x] = FALSE;
                if (wall2[y][x] || !Open2(x, y))
                    continue;
                for (d = 0; d < 4 && !lane; d++)
                {
                    int hit[2] = {FALSE, FALSE}, side, step;
                    for (side = 0; side < 2; side++)
                        for (step = 1; step <= LANE_MAX_W && !hit[side]; step++)
                        {
                            int nx = x + dirs[d][0] * step * (side ? -1 : 1), ny = y + dirs[d][1] * step * (side ? -1 : 1);
                            if (nx < 0 || ny < 0 || nx >= TW || ny >= TH)
                                break;
                            hit[side] = wall2[ny][nx];
                        }
                    lane = hit[0] && hit[1];
                }
                open[y][x] = lane;
            }
        memset(sDist, 0xFF, sizeof(sDist));
        tail = 0;
        for (y = 0; y < TH; y++)
            for (x = 0; x < TW; x++)
                if (open[y][x] && TriggerAt(0, x, y) == TRIGGER_UP)
                    sDist[0][y][x] = 0, sQueue[tail++] = y * TW + x;
        s->rampSeeds = tail;
        Distances(sDist[0], open, 0, tail);
        tail = 0;
        for (y = 0; y < TH; y++)
            for (x = 0; x < TW; x++)
                if (sDist[0][y][x] >= 0 && TriggerAt(2, x, y) == TRIGGER_DOWN)
                    sDist[1][y][x] = 0, sQueue[tail++] = y * TW + x;
        for (y = 0; y < TH; y++)
            for (x = 0; x < TW; x++)
                ramp2[y][x] = sDist[0][y][x] >= 0;
        Distances(sDist[1], ramp2, 0, tail);
        for (y = 0; y < TH; y++)
            for (x = 0; x < TW; x++)
                if (ramp2[y][x])
                {
                    float up = Smooth(sDist[0][y][x] / RAMP_RISE);
                    float down = sDist[1][y][x] >= 0 ? Smooth(sDist[1][y][x] / RAMP_RISE) : 1;
                    float h = RAMP_H * up * down;
                    // never below the floor it starts from or crosses
                    if (h < s->floorH[y][x] + 1)
                        h = s->floorH[y][x] + 1;
                    s->rampH[y][x] = h;
                    s->ramp[y][x] = RAMP_LANE;
                    s->rampPixels++;
                }
    }
    // What is drawn raised: the ramp art (BG2) joined to a lane, each pixel at
    // the height of the nearest lane pixel through the art. (The GBA draws
    // raised ramps a little off their lanes, a perspective trick, so the art
    // itself decides where the 3D ramp is: it then lies exactly under the
    // picture, all of a piece.) Lane pixels without art keep their height
    // for the ball (the gap at the top).
    memset(sDist[0], 0xFF, sizeof(sDist[0]));
    tail = 0;
    for (y = 0; y < TH; y++)
        for (x = 0; x < TW; x++)
            if (s->ramp[y][x])
                sDist[0][y][x] = 0, sQueue[tail++] = y * TW + x;
    head = 0;
    {
        static const int dx[8] = {1, -1, 0, 0, 1, 1, -1, -1}, dy[8] = {0, 0, 1, -1, 1, -1, 1, -1};
        while (head < tail)
        {
            int p = sQueue[head++], px = p % TW, py = p / TW, i;
            for (i = 0; i < 8; i++)
            {
                int nx = px + dx[i], ny = py + dy[i];
                if (nx < 0 || ny < 0 || nx >= TW || ny >= TH || sDist[0][ny][nx] >= 0)
                    continue;
                // through the art; off it only a few pixels from a lane (to reach art beside it)
                if (!(bg2[ny * TW + nx] >> 24) && (!s->ramp[py][px] || sDist[0][py][px] >= RAMP_ART_D))
                    continue;
                sDist[0][ny][nx] = sDist[0][py][px] + 1;
                s->rampH[ny][nx] = s->rampH[py][px];
                sQueue[tail++] = ny * TW + nx;
            }
        }
    }
    for (y = 0; y < TH; y++)
        for (x = 0; x < TW; x++)
        {
            int art = (bg2[y * TW + x] >> 24) != 0 && sDist[0][y][x] >= 0;
            s->ramp[y][x] = (s->ramp[y][x] ? RAMP_LANE : 0) | (art ? RAMP_ART : 0);
            if (!s->ramp[y][x])
                s->rampH[y][x] = 0;
            else if (s->rampH[y][x] < s->floorH[y][x] + 1)
                s->rampH[y][x] = s->floorH[y][x] + 1;
        }
    // smooth the heights along the ramps (the nearest-pixel spread is stepped)
    {
        static float h[TH][TW];
        int pass;
        for (pass = 0; pass < 2; pass++)
        {
            memcpy(h, s->rampH, sizeof(h));
            for (y = 0; y < TH; y++)
                for (x = 0; x < TW; x++)
                {
                    float sum = 0;
                    int n = 0, dx, dy;
                    if (!s->ramp[y][x])
                        continue;
                    for (dy = -2; dy <= 2; dy++)
                        for (dx = -2; dx <= 2; dx++)
                            if (x + dx >= 0 && y + dy >= 0 && x + dx < TW && y + dy < TH && s->ramp[y + dy][x + dx])
                                sum += h[y + dy][x + dx], n++;
                    s->rampH[y][x] = sum / n;
                }
        }
    }
    for (y = 0; y < TH; y++)
        for (x = 0; x < TW; x++)
        {
            if (!(s->ramp[y][x] & RAMP_ART))
                s->bg2H[y][x] = s->floorH[y][x] + 0.2f;  // other BG2 art lies on the floor
            else
                s->bg2H[y][x] = s->rampH[y][x];
            // BG1: just on top of the floor or the ramp under it.
            s->capH[y][x] = ((s->ramp[y][x] & RAMP_ART) ? s->rampH[y][x] : s->floorH[y][x]) + 0.35f;
        }

    fprintf(stderr, "JVPPBPort: 3D shape for field %d: %d ramp pixels from %d entry pixels\n", s->field, s->rampPixels,
            s->rampSeeds);
    return s;
}

static uint32_t HeightColor(float h, int playfield)
{
    int v = (int)(h * 255 / RAMP_H);
    if (v > 255) v = 255;
    if (v < 0) v = 0;
    return 0xFF000000 | (v << 16) | (v << 8) | (playfield ? 0x40 : v);
}

void PortMapDebugDump(u32 frame)
{
    static long at = -2;
    static uint32_t argb[TH * TW], vis[TH * TW];
    static u8 prio[TH * TW];
    static const uint32_t typeColors[16] = {
        0xFF202020, 0xFFFFFFFF, 0xFFFF4040, 0xFF40FF40, 0xFF4080FF, 0xFFFFFF00, 0xFFFF00FF, 0xFF808080,
    };
    char name[64];
    int layer, slot, i, x, y;

    if (at == -2)
        at = getenv("JVPPBPORT_MAPDUMP") ? strtol(getenv("JVPPBPORT_MAPDUMP"), NULL, 10) : -1;
    if (at < 0 || frame != (u32)at || !PortTableModeFrame())
        return;
    for (layer = 0; layer < 4; layer++)
    {
        PortTableLayer(layer, argb, prio);
        snprintf(name, sizeof(name), "map_layer%d.ppm", layer);
        WritePpm(name, argb, TW, TH);
        for (i = 0; i < TW * TH; i++)
            vis[i] = prio[i] == 0xFF ? 0 : 0xFF000000 | (prio[i] * 0x55) * 0x010101;
        snprintf(name, sizeof(name), "map_prio%d.ppm", layer);
        WritePpm(name, vis, TW, TH);
    }
    {
        const struct BoardCollisionDataSet *c = &gBoardConfig.fieldLayout.collision;
        for (slot = 0; slot < 4; slot++)
            fprintf(stderr, "JVPPBPort: collision slot %d: tiles %p types %p\n", slot, (void *)c->tileData[slot],
                    (void *)c->typeData[slot]);
    }
    for (layer = 0; layer < 4; layer++)
    {
        static uint32_t big[896 * 512];
        int any = 0, trig[16] = {0};
        for (y = 0; y < 896; y++)
            for (x = 0; x < 512; x++)
            {
                int t = PortCollisionAt(layer, x, y, NULL);
                uint32_t c = t < 0 ? 0 : typeColors[t & 7];
                if (t > 0)
                    any = 1;
                if (t > 0 && (t >> 4))
                {
                    trig[t >> 4]++;
                    c = 0xFF000000 | (((t >> 4) * 16) << 8) | 0xFF0000;  // triggers: red-orange-yellow by number
                }
                big[y * 512 + x] = c;
            }
        snprintf(name, sizeof(name), "map_coll%d.ppm", layer);
        WritePpm(name, big, 512, 896);
        fprintf(stderr, "JVPPBPort: collision layer %d %s; triggers:", layer, any ? "used" : "empty");
        for (i = 1; i < 16; i++)
            if (trig[i])
                fprintf(stderr, " %d(%d px)", i, trig[i]);
        fprintf(stderr, "\n");
    }
    {
        static uint32_t img[TH * TW];
        const struct PortTableShape *sh = PortBuildTableShape();
        for (i = 0; i < TH * TW; i++)
            img[i] = HeightColor(sh->floorH[i / TW][i % TW], sh->playfield[i / TW][i % TW]);
        WritePpm("map_floor.ppm", img, TW, TH);
        for (i = 0; i < TH * TW; i++)
            img[i] = sh->ramp[i / TW][i % TW] ? HeightColor(sh->rampH[i / TW][i % TW], 0) | ((sh->ramp[i / TW][i % TW] & RAMP_ART) ? 0 : 0x00800000) : 0;
        WritePpm("map_ramp.ppm", img, TW, TH);
        // Ramp finding: art grey, layer-2 walls white, layer-0 up zones
        // green, layer-2 down zones red, ramp blue.
        {
            static uint32_t bg2[TH * TW];
            PortTableLayer(1, bg2, NULL);
            for (y = 0; y < TH; y++)
                for (x = 0; x < TW; x++)
                {
                    uint32_t c = (bg2[y * TW + x] >> 24) ? 0xFF606060 : 0xFF000000;
                    if (!Open2(x, y))
                        c = 0xFFFFFFFF;
                    if (TriggerAt(2, x, y) == TRIGGER_DOWN)
                        c = 0xFFFF0000;
                    if (TriggerAt(0, x, y) == TRIGGER_UP)
                        c = 0xFF00FF00;
                    if (sh->ramp[y][x] & RAMP_LANE)
                        c = (c & 0xFF7F7F7F) | 0xFF0000C0;
                    img[y * TW + x] = c;
                }
            WritePpm("map_rampfind.ppm", img, TW, TH);
        }
    }
    fprintf(stderr, "JVPPBPort: map dump at frame %u, field %d, ball layer %d\n", frame, gMain.selectedField,
            gCurrentPinballGame->boardLayerDepth);
}
