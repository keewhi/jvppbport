// JVPPBPort: the 3D view's shapes, worked out from the game's own collision
// data. Nothing here changes what the game does: it only reads the tables.
//
// Debug: JVPPBPORT_MAPDUMP=<frame> writes, at that frame of a Ruby or
// Sapphire game, pictures (PPM) of the board layers, their priorities and
// each collision slot into the data folder, then carries on.
#include <stdio.h>
#include <stdlib.h>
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
    fprintf(stderr, "JVPPBPort: map dump at frame %u, field %d, ball layer %d\n", frame, gMain.selectedField,
            gCurrentPinballGame->boardLayerDepth);
}
