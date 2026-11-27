// JVPPBPort: the 3D table ([Display] View=3D, see view.c).
//
// The game and the software renderer (ppu.c) run exactly as in the other
// views; only the last step differs. Each frame, the board's three
// background layers and the table's sprites, which ppu.c already draws as
// separate whole-table pictures, become four GL textures, laid over 3D
// surfaces built once per table from the game's collision data
// (view3d_maps.c):
//
//   BG3 (the table's art)   on the floor: playfield at 0, raised walls, rim
//   BG2 (the ramps)         on the ramps, bridges over the floor
//   BG1 (rails, wall tops)  just above what is under it
//   sprites                 each flat on the surface of its layer (by GBA priority)
//
// Each background surface is a grid of table pixels, one column ("voxel") per pixel;
// where a layer has nothing the pixel is left out (alpha test), so the
// floor shows under a ramp and the ball rolls under it. The GBA screen's own
// parts (score row, banners, pause) are drawn flat on top by platform.c.
//
// GL is reached through SDL's renderer's context (GL ES 2 or desktop GL 2),
// with the functions looked up at run time, so the program links no GL
// library. SDL's own GL state is saved before drawing and put back after.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL.h>
#include "global.h"
#include "main.h"
#include "jvppbport.h"

#define TW PORT_TABLE_WIDTH
#define TH PORT_TABLE_HEIGHT

// ---- The GL ES 2 functions used ----

typedef unsigned int GLenum, GLuint, GLbitfield;
typedef int GLint, GLsizei;
typedef unsigned char GLboolean;
typedef float GLfloat;
typedef char GLchar;
typedef ptrdiff_t GLsizeiptr, GLintptr;

#define GL_DEPTH_BUFFER_BIT 0x0100
#define GL_COLOR_BUFFER_BIT 0x4000
#define GL_TRIANGLES 0x0004
#define GL_LEQUAL 0x0203
#define GL_DEPTH_TEST 0x0B71
#define GL_CULL_FACE 0x0B44
#define GL_BLEND 0x0BE2
#define GL_SCISSOR_TEST 0x0C11
#define GL_VIEWPORT 0x0BA2
#define GL_SCISSOR_BOX 0x0C10
#define GL_DEPTH_WRITEMASK 0x0B72
#define GL_DEPTH_FUNC 0x0B74
#define GL_DEPTH_BITS 0x0D56
#define GL_TEXTURE_2D 0x0DE1
#define GL_UNSIGNED_BYTE 0x1401
#define GL_FLOAT 0x1406
#define GL_RGBA 0x1908
#define GL_NEAREST 0x2600
#define GL_LINEAR 0x2601
#define GL_TEXTURE_MAG_FILTER 0x2800
#define GL_TEXTURE_MIN_FILTER 0x2801
#define GL_TEXTURE_WRAP_S 0x2802
#define GL_TEXTURE_WRAP_T 0x2803
#define GL_CLAMP_TO_EDGE 0x812F
#define GL_TEXTURE0 0x84C0
#define GL_ACTIVE_TEXTURE 0x84E0
#define GL_TEXTURE_BINDING_2D 0x8069
#define GL_ARRAY_BUFFER 0x8892
#define GL_ELEMENT_ARRAY_BUFFER 0x8893
#define GL_ARRAY_BUFFER_BINDING 0x8894
#define GL_ELEMENT_ARRAY_BUFFER_BINDING 0x8895
#define GL_STATIC_DRAW 0x88E4
#define GL_FRAGMENT_SHADER 0x8B30
#define GL_VERTEX_SHADER 0x8B31
#define GL_COMPILE_STATUS 0x8B81
#define GL_LINK_STATUS 0x8B82
#define GL_CURRENT_PROGRAM 0x8B8D
#define GL_FRAMEBUFFER_BINDING 0x8CA6
#define GL_FRAMEBUFFER 0x8D40
#define GL_VERTEX_ATTRIB_ARRAY_ENABLED 0x8622
#define GL_UNPACK_ALIGNMENT 0x0CF5
#define GL_UNPACK_ROW_LENGTH 0x0CF2
#define GL_TRUE 1
#define GL_FALSE 0

#define GL_FUNCS \
    X(void, glActiveTexture, (GLenum)) \
    X(void, glAttachShader, (GLuint, GLuint)) \
    X(void, glBindAttribLocation, (GLuint, GLuint, const GLchar *)) \
    X(void, glBindBuffer, (GLenum, GLuint)) \
    X(void, glBindFramebuffer, (GLenum, GLuint)) \
    X(void, glBindTexture, (GLenum, GLuint)) \
    X(void, glBufferData, (GLenum, GLsizeiptr, const void *, GLenum)) \
    X(void, glClear, (GLbitfield)) \
    X(void, glClearColor, (GLfloat, GLfloat, GLfloat, GLfloat)) \
    X(void, glCompileShader, (GLuint)) \
    X(GLuint, glCreateProgram, (void)) \
    X(GLuint, glCreateShader, (GLenum)) \
    X(void, glDepthFunc, (GLenum)) \
    X(void, glDepthMask, (GLboolean)) \
    X(void, glDisable, (GLenum)) \
    X(void, glDisableVertexAttribArray, (GLuint)) \
    X(void, glDrawArrays, (GLenum, GLint, GLsizei)) \
    X(void, glEnable, (GLenum)) \
    X(void, glEnableVertexAttribArray, (GLuint)) \
    X(void, glGenBuffers, (GLsizei, GLuint *)) \
    X(void, glGenTextures, (GLsizei, GLuint *)) \
    X(void, glGetIntegerv, (GLenum, GLint *)) \
    X(void, glGetProgramInfoLog, (GLuint, GLsizei, GLsizei *, GLchar *)) \
    X(void, glGetProgramiv, (GLuint, GLenum, GLint *)) \
    X(void, glGetShaderInfoLog, (GLuint, GLsizei, GLsizei *, GLchar *)) \
    X(void, glGetShaderiv, (GLuint, GLenum, GLint *)) \
    X(GLint, glGetUniformLocation, (GLuint, const GLchar *)) \
    X(void, glGetVertexAttribiv, (GLuint, GLenum, GLint *)) \
    X(GLboolean, glIsEnabled, (GLenum)) \
    X(void, glLinkProgram, (GLuint)) \
    X(void, glPixelStorei, (GLenum, GLint)) \
    X(void, glScissor, (GLint, GLint, GLsizei, GLsizei)) \
    X(void, glShaderSource, (GLuint, GLsizei, const GLchar *const *, const GLint *)) \
    X(void, glTexImage2D, (GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void *)) \
    X(void, glTexParameteri, (GLenum, GLenum, GLint)) \
    X(void, glTexSubImage2D, (GLenum, GLint, GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, const void *)) \
    X(void, glUniform1f, (GLint, GLfloat)) \
    X(void, glUniform1i, (GLint, GLint)) \
    X(void, glUniform2f, (GLint, GLfloat, GLfloat)) \
    X(void, glUniform4f, (GLint, GLfloat, GLfloat, GLfloat, GLfloat)) \
    X(void, glUniformMatrix4fv, (GLint, GLsizei, GLboolean, const GLfloat *)) \
    X(void, glUseProgram, (GLuint)) \
    X(void, glVertexAttribPointer, (GLuint, GLint, GLenum, GLboolean, GLsizei, const void *)) \
    X(void, glViewport, (GLint, GLint, GLsizei, GLsizei))

#ifdef _WIN32
#define GLAPIENTRY __stdcall
#else
#define GLAPIENTRY
#endif
#define X(ret, name, args) static ret(GLAPIENTRY *p_##name) args;
GL_FUNCS
#undef X

static int LoadGl(void)
{
#define X(ret, name, args)                                         \
    p_##name = (ret(GLAPIENTRY *) args)SDL_GL_GetProcAddress(#name); \
    if (!p_##name)                                                 \
    {                                                              \
        fprintf(stderr, "JVPPBPort: 3D view: no %s\n", #name);     \
        return FALSE;                                              \
    }
    GL_FUNCS
#undef X
    return TRUE;
}

// ---- Shaders ----

static const char *const sVertexSrc =
    "attribute vec3 aPos;\n"
    "attribute vec2 aTex;\n"
    "attribute float aShade;\n"
    "uniform mat4 uMvp;\n"
    "varying vec2 vTex;\n"
    "varying float vShade;\n"
    "void main() {\n"
    "    gl_Position = uMvp * vec4(aPos, 1.0);\n"
    "    vTex = aTex;\n"
    "    vShade = aShade;\n"
    "}\n";

// uClass < 0: draw where the layer has something; else only the sprites of
// that priority group (their alpha, see PortTableLayerRgba).
// The texture is read "sharp bilinear": each art pixel stays a solid square,
// blended with its neighbour only over the last screen pixel at its edge
// (uSharp: screen pixels per art pixel), so tilted surfaces don't shimmer
// with uneven pixel sizes the way plain nearest-pixel reading does.
static const char *const sFragmentSrc =
    "uniform sampler2D uTex;\n"
    "uniform float uClass;\n"
    "uniform vec4 uFade;\n"
    "uniform vec2 uSize;\n"
    "uniform float uSharp;\n"
    "varying vec2 vTex;\n"
    "varying float vShade;\n"
    "void main() {\n"
    "    vec2 texel = vTex * uSize;\n"
    "    vec2 base = floor(texel);\n"
    "    vec2 dist = fract(texel) - 0.5;\n"
    "    float range = 0.5 - 0.5 / uSharp;\n"
    "    vec2 f = (dist - clamp(dist, -range, range)) * uSharp + 0.5;\n"
    "    vec4 c = texture2D(uTex, (base + f) / uSize);\n"
    "    if (uClass < 0.0) { if (c.a < 0.5) discard; }\n"
    "    else if (abs(c.a - uClass) > 0.15) discard;\n"
    "    gl_FragColor = vec4(mix(c.rgb * vShade, uFade.rgb, uFade.a), 1.0);\n"
    "}\n";

static GLuint sProgram;
static GLint sUMvp, sUTex, sUClass, sUFade, sUSize, sUSharp;
static int sIsEs;

static GLuint Compile(GLenum type, const char *src)
{
    const char *parts[2];
    GLuint shader = p_glCreateShader(type);
    GLint ok = 0;

    parts[0] = sIsEs ? "#version 100\n#ifdef GL_FRAGMENT_PRECISION_HIGH\nprecision highp float;\n#else\nprecision mediump float;\n#endif\n"
                     : "#version 110\n";
    parts[1] = src;
    p_glShaderSource(shader, 2, parts, NULL);
    p_glCompileShader(shader);
    p_glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok)
    {
        char log[1024];
        p_glGetShaderInfoLog(shader, sizeof(log), NULL, log);
        fprintf(stderr, "JVPPBPort: 3D view: shader: %s\n", log);
        return 0;
    }
    return shader;
}

#define TILT_DEG 30.0f
#define FOV_DEG 34.0f
#define WIDTH_MARGIN 1.03f

// ---- Surfaces ----

// One vertex: position (x, up the table, height), texture position, shade.
struct Vertex
{
    float x, y, z, u, v, shade;
};

enum { DECK_FLOOR, DECK_RAMP, DECK_BG2, DECK_CAP, DECK_RIM, NUM_DECKS };
enum { TEX_BG1, TEX_BG2, TEX_BG3, TEX_SPRITES, NUM_TEX, TEX_OVERLAY = NUM_TEX };
static const int sDeckTex[NUM_DECKS] = {TEX_BG3, TEX_BG2, TEX_BG2, TEX_BG1, TEX_BG3};
static const float sSpriteClass[4] = {85 / 255.0f, 85 / 255.0f, 170 / 255.0f, 1.0f};  // by GBA priority

static GLuint sBuffers[NUM_DECKS];
static int sCounts[NUM_DECKS];
static GLuint sTex[NUM_TEX + 1];
static GLuint sOverlayBuffer, sSpriteBuffer;
static const struct PortTableShape *sShape;
static uint32_t sTexData[NUM_TEX][TH * TW], sTexSent[NUM_TEX][TH * TW];
static int sBuiltField = -1;
static int sReady, sFailed;

static struct Vertex *sVerts;
static int sVertCount, sVertCap;

static void Put(float x, float y, float z, float u, float v, float shade)
{
    struct Vertex *p;

    if (sVertCount == sVertCap)
    {
        sVertCap = sVertCap ? sVertCap * 2 : 65536;
        sVerts = realloc(sVerts, sVertCap * sizeof(*sVerts));
    }
    p = &sVerts[sVertCount++];
    p->x = x, p->y = -y, p->z = z, p->u = u / TW, p->v = v / TH, p->shade = shade;
}

// A quad from 4 corners (counter-clockwise seen from outside), all with
// the same texture spot or each its own.
static void Quad(const float c[4][3], const float t[4][2], float shade)
{
    static const int order[6] = {0, 1, 2, 0, 2, 3};
    int i;
    for (i = 0; i < 6; i++)
        Put(c[order[i]][0], c[order[i]][1], c[order[i]][2], t[order[i]][0], t[order[i]][1], shade);
}

// ---- Surfaces: one smooth sheet per layer ----
//
// Every layer is a sheet over the table's pixel grid: corner heights are the
// average of the pixels around them (of the same sheet), and the texture is
// laid straight down onto it (u, v = x, y), so every art pixel sits where it
// is on the GBA and nothing is stretched up a wall. Walls are slopes a few
// pixels wide (view3d_maps.c), on which the art's own drawn wall edges lie.
//
// Light: per corner, from the slope (the light comes from up the table on
// the left, as the art's own shading does), darkened where walls rise
// close by (contact shade) and where a wall stands between the corner and
// the light (shadow). Flat open floor gets exactly 1: the table's colors.

#define LIGHT_X -0.45f  // toward the light, in table pixels (y down the table) and height
#define LIGHT_Y -0.60f
#define LIGHT_Z 0.66f
#define SHADOW_RISE 0.75f  // the light's rise per table pixel toward it
#define SHADOW_STEPS 18
#define SHADOW_DARK 0.68f
#define CONTACT_DARK 0.38f

static float sScene[TH + 1][TW + 1];      // corner heights of what shades: floor and raised ramps
static float sSceneBlur[TH + 1][TW + 1];  // ... averaged around (contact shade)

static float SceneAt(float x, float y)
{
    int ix = (int)(x + 0.5f), iy = (int)(y + 0.5f);

    if (ix < 0 || iy < 0 || ix > TW || iy > TH)
        return 0;
    return sScene[iy][ix];
}

static float Light(const float c[TH + 1][TW + 1], int x, int y)
{
    static int ready;
    static float lx, ly, lz, flat, sx, sy;
    float gx, gy, nx, ny, nz, len, d, h = c[y][x], light, ao, shadow = 1;
    int i;

    if (!ready)
    {
        len = sqrtf(LIGHT_X * LIGHT_X + LIGHT_Y * LIGHT_Y + LIGHT_Z * LIGHT_Z);
        lx = LIGHT_X / len, ly = LIGHT_Y / len, lz = LIGHT_Z / len;
        flat = 0.45f + 0.55f * lz;
        len = sqrtf(LIGHT_X * LIGHT_X + LIGHT_Y * LIGHT_Y);
        sx = LIGHT_X / len, sy = LIGHT_Y / len;  // one table pixel toward the light
        ready = 1;
    }
    gx = (c[y][x < TW ? x + 1 : x] - c[y][x > 0 ? x - 1 : x]) * 0.5f;
    gy = (c[y < TH ? y + 1 : y][x] - c[y > 0 ? y - 1 : y][x]) * 0.5f;
    nx = -gx, ny = -gy, nz = 1;
    len = sqrtf(nx * nx + ny * ny + nz * nz);
    d = (nx * lx + ny * ly + nz * lz) / len;
    light = (0.45f + 0.55f * (d > 0 ? d : 0)) / flat;
    d = (sSceneBlur[y][x] - h) / 3.0f;
    ao = 1 - CONTACT_DARK * (d < 0 ? 0 : d > 1 ? 1 : d);
    for (i = 2; i <= SHADOW_STEPS; i++)
        if (SceneAt(x + i * sx, y + i * sy) > h + i * SHADOW_RISE + 0.3f)
        {
            shadow = SHADOW_DARK;
            break;
        }
    light *= ao * shadow;
    if (light < 0.3f)
        light = 0.3f;
    if (light > 1.35f)
        light = 1.35f;
    return roundf(light * 64) / 64;  // equal values let flat runs merge
}

static void BuildScene(const struct PortTableShape *s)
{
    static float px[TH][TW];
    int x, y, dx, dy;

    for (y = 0; y < TH; y++)
        for (x = 0; x < TW; x++)
            px[y][x] = (s->ramp[y][x] & RAMP_ART) && s->rampH[y][x] > s->floorH[y][x] ? s->rampH[y][x] : s->floorH[y][x];
    for (y = 0; y <= TH; y++)
        for (x = 0; x <= TW; x++)
        {
            float sum = 0;
            int n = 0;
            for (dy = -1; dy <= 0; dy++)
                for (dx = -1; dx <= 0; dx++)
                    if (x + dx >= 0 && y + dy >= 0 && x + dx < TW && y + dy < TH)
                        sum += px[y + dy][x + dx], n++;
            sScene[y][x] = sum / n;
        }
    for (y = 0; y <= TH; y++)
        for (x = 0; x <= TW; x++)
        {
            float sum = 0;
            int n = 0;
            for (dy = -4; dy <= 4; dy++)
                for (dx = -4; dx <= 4; dx++)
                    if (x + dx >= 0 && y + dy >= 0 && x + dx <= TW && y + dy <= TH)
                        sum += sScene[y + dy][x + dx], n++;
            sSceneBlur[y][x] = sum / n;
        }
}

// One quad with its own corners, texture laid straight down.
static void SheetQuad(int x0, int x1, int y, const float corner[TH + 1][TW + 1], const float light[TH + 1][TW + 1])
{
    static const int order[6] = {0, 1, 2, 0, 2, 3};
    const float cx[4] = {x0, x1, x1, x0}, cy[4] = {y + 1, y + 1, y, y};
    const float cz[4] = {corner[y + 1][x0], corner[y + 1][x1], corner[y][x1], corner[y][x0]};
    const float cl[4] = {light[y + 1][x0], light[y + 1][x1], light[y][x1], light[y][x0]};
    int k;

    for (k = 0; k < 6; k++)
        Put(cx[order[k]], cy[order[k]], cz[order[k]], cx[order[k]], cy[order[k]], cl[order[k]]);
}

// A sheet over the pixels in `member` (all if NULL) at heights h. Where a
// member pixel's neighbour isn't one, a skirt `skirt` deep hangs down (the
// ramps' edges: they are bridges); 0: none.
static void BuildSheet(const float h[TH][TW], const u8 member[TH][TW], float skirt)
{
    static float corner[TH + 1][TW + 1], light[TH + 1][TW + 1];
    int x, y, x0, dx, dy;

#define IN(px, py) ((px) >= 0 && (py) >= 0 && (px) < TW && (py) < TH && (!member || member[py][px]))
    for (y = 0; y <= TH; y++)
        for (x = 0; x <= TW; x++)
        {
            float sum = 0;
            int n = 0;
            for (dy = -1; dy <= 0; dy++)
                for (dx = -1; dx <= 0; dx++)
                    if (IN(x + dx, y + dy))
                        sum += h[y + dy][x + dx], n++;
            corner[y][x] = n ? sum / n : 0;
        }
    for (y = 0; y <= TH; y++)
        for (x = 0; x <= TW; x++)
            light[y][x] = Light(corner, x, y);
    for (y = 0; y < TH; y++)
        for (x = 0; x < TW;)
        {
            float c = corner[y][x], l = light[y][x];
            if (!IN(x, y))
            {
                x++;
                continue;
            }
            x0 = x++;
            // merge along the row while all corners stay level and lit alike
            if (corner[y + 1][x0] == c && light[y + 1][x0] == l)
                while (x < TW && IN(x, y) && corner[y][x] == c && corner[y + 1][x] == c && light[y][x] == l
                       && light[y + 1][x] == l && corner[y][x + 1] == c && corner[y + 1][x + 1] == c
                       && light[y][x + 1] == l && light[y + 1][x + 1] == l)
                    x++;
            if (x - x0 > 1)
                SheetQuad(x0, x, y, corner, light);
            else
                SheetQuad(x0, x0 + 1, y, corner, light);
        }
    if (skirt > 0)
    {
        for (y = 0; y < TH; y++)
            for (x = 0; x < TW; x++)
            {
                // each edge: the neighbour beyond it, its two corners (left to right seen from outside)
                static const int nb[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
                static const int ed[4][4] = {{1, 1, 1, 0}, {0, 0, 0, 1}, {0, 1, 1, 1}, {1, 0, 0, 0}};
                int d;
                if (!IN(x, y))
                    continue;
                for (d = 0; d < 4; d++)
                {
                    int ax = x + ed[d][0], ay = y + ed[d][1], bx = x + ed[d][2], by = y + ed[d][3];
                    float tu = x + 0.5f, tv = y + 0.5f, shade = 0.55f * light[ay][ax];
                    if (IN(x + nb[d][0], y + nb[d][1]))
                        continue;
                    Put(ax, ay, corner[ay][ax] - skirt, tu, tv, shade);
                    Put(bx, by, corner[by][bx] - skirt, tu, tv, shade);
                    Put(bx, by, corner[by][bx], tu, tv, shade);
                    Put(ax, ay, corner[ay][ax] - skirt, tu, tv, shade);
                    Put(bx, by, corner[by][bx], tu, tv, shade);
                    Put(ax, ay, corner[ay][ax], tu, tv, shade);
                }
            }
    }
#undef IN
}

// Around the table: its rim carried on outwards (the edge pixels of the
// art, stretched), so a tilted view never looks past the table into black.
#define RIM_OUT 192.0f
static void BuildRim(void)
{
    // one color all round: the table's rim at the middle of its left edge
    const float u = 1.5f, v = TH / 2 + 0.5f, h = sShape->floorH[TH / 2][1];
    static const float r[4][4] = {
        {-RIM_OUT, -RIM_OUT, 0, TH + RIM_OUT}, {TW, -RIM_OUT, TW + RIM_OUT, TH + RIM_OUT},
        {0, -RIM_OUT, TW, 0}, {0, TH, TW, TH + RIM_OUT},
    };
    int i;

    for (i = 0; i < 4; i++)
    {
        const float c[4][3] = {{r[i][0], r[i][3], h}, {r[i][2], r[i][3], h}, {r[i][2], r[i][1], h}, {r[i][0], r[i][1], h}};
        const float t[4][2] = {{u, v}, {u, v}, {u, v}, {u, v}};
        Quad(c, t, 1.0f);
    }
}

static void Upload(int deck)
{
    if (!sBuffers[deck])
        p_glGenBuffers(1, &sBuffers[deck]);
    p_glBindBuffer(GL_ARRAY_BUFFER, sBuffers[deck]);
    p_glBufferData(GL_ARRAY_BUFFER, sVertCount * sizeof(struct Vertex), sVerts, GL_STATIC_DRAW);
    sCounts[deck] = sVertCount;
}

static void BuildSurfaces(void)
{
    static u8 member[TH][TW];
    static uint32_t layer[TH * TW];
    const struct PortTableShape *s = sShape = PortBuildTableShape();
    Uint64 t0 = SDL_GetPerformanceCounter();
    int x, y, d, total = 0;

    BuildScene(s);
    for (d = 0; d < NUM_DECKS; d++)
    {
        sVertCount = 0;
        switch (d)
        {
        case DECK_FLOOR:
            BuildSheet(s->floorH, NULL, 0);
            break;
        case DECK_RAMP:  // the raised ramp art, as bridges
            for (y = 0; y < TH; y++)
                for (x = 0; x < TW; x++)
                    member[y][x] = (s->ramp[y][x] & RAMP_ART) != 0;
            BuildSheet(s->rampH, member, 2.5f);
            break;
        case DECK_BG2:  // other BG2 art (where it is drawn now, a pixel round), on the floor
        case DECK_CAP:  // BG1, just on what is under it
            PortTableLayerRgba(d == DECK_BG2 ? 1 : 0, layer);
            for (y = 0; y < TH; y++)
                for (x = 0; x < TW; x++)
                {
                    int dx, dy, any = 0;
                    for (dy = -1; dy <= 1 && !any; dy++)
                        for (dx = -1; dx <= 1 && !any; dx++)
                            if (x + dx >= 0 && y + dy >= 0 && x + dx < TW && y + dy < TH
                                && (layer[(y + dy) * TW + x + dx] >> 24))
                                any = 1;
                    member[y][x] = any && !(d == DECK_BG2 && (s->ramp[y][x] & RAMP_ART));
                }
            BuildSheet(d == DECK_BG2 ? s->bg2H : s->capH, member, 0);
            break;
        case DECK_RIM:
            BuildRim();
            break;
        }
        Upload(d);
        total += sVertCount;
        if (getenv("JVPPBPORT_3D_TRACE"))
            fprintf(stderr, "JVPPBPort: 3D deck %d: %d triangles\n", d, sVertCount / 3);
    }
    p_glBindBuffer(GL_ARRAY_BUFFER, 0);
    sBuiltField = s->field;
    fprintf(stderr, "JVPPBPort: 3D view: %d triangles for field %d (%.0f ms)\n", total / 3, s->field,
            (SDL_GetPerformanceCounter() - t0) * 1000.0 / SDL_GetPerformanceFrequency());
}

// ---- Setup ----

int PortView3dInit(void *renderer)
{
    SDL_RendererInfo info;
    GLuint vs, fs;
    GLint ok = 0, depth = 0;
    int i;

    if (sReady)
        return TRUE;
    if (sFailed)
        return FALSE;
    sFailed = TRUE;
    if (SDL_GetRendererInfo(renderer, &info) != 0 || strncmp(info.name, "opengl", 6) != 0)
    {
        fprintf(stderr, "JVPPBPort: 3D view needs SDL's GL renderer (got %s)\n", info.name ? info.name : "none");
        return FALSE;
    }
    sIsEs = strcmp(info.name, "opengles2") == 0;
    if (!LoadGl())
        return FALSE;
    p_glGetIntegerv(GL_DEPTH_BITS, &depth);
    if (depth < 16)
        fprintf(stderr, "JVPPBPort: 3D view: depth buffer of %d bits\n", depth);
    if (depth == 0)
        return FALSE;
    vs = Compile(GL_VERTEX_SHADER, sVertexSrc);
    fs = Compile(GL_FRAGMENT_SHADER, sFragmentSrc);
    if (!vs || !fs)
        return FALSE;
    sProgram = p_glCreateProgram();
    p_glAttachShader(sProgram, vs);
    p_glAttachShader(sProgram, fs);
    p_glBindAttribLocation(sProgram, 0, "aPos");
    p_glBindAttribLocation(sProgram, 1, "aTex");
    p_glBindAttribLocation(sProgram, 2, "aShade");
    p_glLinkProgram(sProgram);
    p_glGetProgramiv(sProgram, GL_LINK_STATUS, &ok);
    if (!ok)
    {
        char log[1024];
        p_glGetProgramInfoLog(sProgram, sizeof(log), NULL, log);
        fprintf(stderr, "JVPPBPort: 3D view: link: %s\n", log);
        return FALSE;
    }
    sUMvp = p_glGetUniformLocation(sProgram, "uMvp");
    sUTex = p_glGetUniformLocation(sProgram, "uTex");
    sUClass = p_glGetUniformLocation(sProgram, "uClass");
    sUFade = p_glGetUniformLocation(sProgram, "uFade");
    sUSize = p_glGetUniformLocation(sProgram, "uSize");
    sUSharp = p_glGetUniformLocation(sProgram, "uSharp");
    p_glGenTextures(NUM_TEX + 1, sTex);
    p_glGenBuffers(1, &sOverlayBuffer);
    p_glGenBuffers(1, &sSpriteBuffer);
    for (i = 0; i <= NUM_TEX; i++)
    {
        p_glBindTexture(GL_TEXTURE_2D, sTex[i]);
        p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        p_glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, TW, TH, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
        if (i < NUM_TEX)
            memset(sTexSent[i], 0xFF, sizeof(sTexSent[i]));  // send everything the first time
    }
    p_glBindTexture(GL_TEXTURE_2D, 0);
    p_glUseProgram(0);
    fprintf(stderr, "JVPPBPort: 3D view on %s, depth %d bits\n", info.name, depth);
    sReady = TRUE;
    sFailed = FALSE;
    return TRUE;
}

// ---- Each frame ----

// This frame's layers into the textures: only the rows that changed.
static void UpdateTextures(void)
{
    int i, y;

    for (i = 0; i < NUM_TEX; i++)
    {
        PortTableLayerRgba(i, sTexData[i]);
        p_glBindTexture(GL_TEXTURE_2D, sTex[i]);
        for (y = 0; y < TH;)
        {
            int y0;
            if (!memcmp(&sTexData[i][y * TW], &sTexSent[i][y * TW], TW * 4))
            {
                y++;
                continue;
            }
            y0 = y;
            while (y < TH && memcmp(&sTexData[i][y * TW], &sTexSent[i][y * TW], TW * 4))
                y++;
            p_glTexSubImage2D(GL_TEXTURE_2D, 0, 0, y0, TW, y - y0, GL_RGBA, GL_UNSIGNED_BYTE, &sTexData[i][y0 * TW]);
            memcpy(&sTexSent[i][y0 * TW], &sTexData[i][y0 * TW], (y - y0) * TW * 4);
        }
    }
}

static void Multiply(float out[16], const float a[16], const float b[16])
{
    float r[16];
    int i, j, k;
    for (i = 0; i < 4; i++)
        for (j = 0; j < 4; j++)
        {
            r[j * 4 + i] = 0;
            for (k = 0; k < 4; k++)
                r[j * 4 + i] += a[k * 4 + i] * b[j * 4 + k];
        }
    memcpy(out, r, sizeof(r));
}

// The camera: tilted back from straight down by TILT, aimed at the middle of
// the window the flat view would show, far enough away that the table's
// full width fits across the picture there.

static void CameraMatrix(float out[16], float aspect, float focusX, float focusY)
{
    float t = TILT_DEG * (float)M_PI / 180, f = 1.0f / tanf(FOV_DEG * (float)M_PI / 360);
    float halfW = TW / 2 * WIDTH_MARGIN;
    float dist = halfW * f / aspect;  // the width fits at the focus point
    float eye[3], fwd[3], up[3], right[3], len;
    float view[16], proj[16];
    float nearZ = dist * 0.3f, farZ = dist * 3.0f;

    // Positions are (x, -y, height): up the table is +y.
    eye[0] = focusX;
    eye[1] = -focusY - dist * sinf(t);
    eye[2] = dist * cosf(t);
    fwd[0] = 0, fwd[1] = sinf(t), fwd[2] = -cosf(t);
    right[0] = 1, right[1] = 0, right[2] = 0;
    // up = right x forward
    up[0] = right[1] * fwd[2] - right[2] * fwd[1];
    up[1] = right[2] * fwd[0] - right[0] * fwd[2];
    up[2] = right[0] * fwd[1] - right[1] * fwd[0];
    len = sqrtf(up[0] * up[0] + up[1] * up[1] + up[2] * up[2]);
    up[0] /= len, up[1] /= len, up[2] /= len;
    memset(view, 0, sizeof(view));
    view[0] = right[0], view[4] = right[1], view[8] = right[2];
    view[1] = up[0], view[5] = up[1], view[9] = up[2];
    view[2] = -fwd[0], view[6] = -fwd[1], view[10] = -fwd[2];
    view[12] = -(right[0] * eye[0] + right[1] * eye[1] + right[2] * eye[2]);
    view[13] = -(up[0] * eye[0] + up[1] * eye[1] + up[2] * eye[2]);
    view[14] = (fwd[0] * eye[0] + fwd[1] * eye[1] + fwd[2] * eye[2]);
    view[15] = 1;
    memset(proj, 0, sizeof(proj));
    proj[0] = f / aspect;
    proj[5] = f;
    proj[10] = (farZ + nearZ) / (nearZ - farZ);
    proj[11] = -1;
    proj[14] = 2 * farZ * nearZ / (nearZ - farZ);
    Multiply(out, proj, view);
}

// The table's sprites, at the height of the surface under their middle:
//  - priority 2-3 (the ball, lights, the picture screen: things on the
//    table) lie flat on it, between the layers the GBA draws them between:
//    the ball (3) on the floor rolls under a ramp, on a ramp (2) over it;
//  - priority 0-1 (Pokémon and other figures, drawn over everything) stand
//    as cards turned to face the camera at their bottom edge, so they look
//    exactly as the GBA drew them (the art is drawn for a view from the
//    front, not from straight above), on a raised spot if they're on one.
// Each is drawn only where the sprite texture has its own priority group.
#define MAX_SPRITE_QUADS 128
static void DrawSprites(void)
{
    static struct PortSpriteRect rects[MAX_SPRITE_QUADS];
    static struct Vertex verts[MAX_SPRITE_QUADS * 6];
    int n = PortTableSpriteRects(rects, MAX_SPRITE_QUADS), i, cls;
    int first[4] = {0}, count[4] = {0}, total = 0;

    // grouped by priority class, so each group is one draw
    for (cls = 0; cls < 4; cls++)
    {
        first[cls] = total;
        for (i = 0; i < n; i++)
        {
            const struct PortSpriteRect *r = &rects[i];
            int x0 = r->x < 0 ? 0 : r->x, y0 = r->y < 0 ? 0 : r->y;
            int x1 = r->x + r->w > TW ? TW : r->x + r->w, y1 = r->y + r->h > TH ? TH : r->y + r->h;
            int cx = (x0 + x1) / 2, cy = (y0 + y1) / 2;
            int pc = r->priority <= 1 ? 1 : r->priority;
            float floorH, h;
            if (pc != (cls <= 1 ? 1 : cls) || cls == 0)
                continue;
            if (cx >= TW) cx = TW - 1;
            if (cy >= TH) cy = TH - 1;
            floorH = sShape->floorH[cy][cx];
            h = floorH;
            if (sShape->ramp[cy][cx] && (r->priority <= 2) && sShape->rampH[cy][cx] > h)
                h = sShape->rampH[cy][cx];
            {
                struct Vertex *v = &verts[total];
                // Priority 2-3 sprites are on the table's surface (the ball,
                // lights, the picture screen): flat, between the layers the
                // GBA draws them between. 0-1 (Pokémon, figures): cards.
                int decal = r->priority >= 2;
                float tall = y1 - y0, t = TILT_DEG * (float)M_PI / 180;
                // priority 3: over the table's art (BG3), under BG2 (+0.2)
                // and BG1 (+0.35); priority 2: over BG2 and a ramp, under BG1
                h += r->priority == 3 ? 0.08f : r->priority == 2 ? 0.27f : 0.5f;
                float px[6] = {x0, x1, x1, x0, x1, x0}, tv[6] = {y1, y1, y0, y1, y0, y0};
                float up[6] = {0, 0, 1, 0, 1, 1};
                int k;
                for (k = 0; k < 6; k++)
                {
                    v[k].x = px[k];
                    v[k].y = -(y1 - up[k] * tall * (decal ? 1 : cosf(t)));
                    v[k].z = decal ? h : h + up[k] * tall * sinf(t);
                    v[k].u = px[k] / TW, v[k].v = tv[k] / TH, v[k].shade = 1;
                }
                total += 6;
            }
        }
        count[cls] = total - first[cls];
    }
    if (!total)
        return;
    p_glBindTexture(GL_TEXTURE_2D, sTex[TEX_SPRITES]);
    p_glBindBuffer(GL_ARRAY_BUFFER, sSpriteBuffer);
    p_glBufferData(GL_ARRAY_BUFFER, total * sizeof(struct Vertex), verts, 0x88E8 /* GL_DYNAMIC_DRAW */);
    p_glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(struct Vertex), (void *)0);
    p_glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(struct Vertex), (void *)(3 * sizeof(float)));
    p_glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, sizeof(struct Vertex), (void *)(5 * sizeof(float)));
    for (cls = 1; cls < 4; cls++)
    {
        if (!count[cls])
            continue;
        p_glUniform1f(sUClass, sSpriteClass[cls]);
        p_glDrawArrays(GL_TRIANGLES, first[cls], count[cls]);
    }
}

// The GBA screen's parts (overlay: ow x oh, 0xAARRGGBB, alpha 0 where
// none) flat over the whole picture.
static void DrawOverlay(const uint32_t *overlay, int ow, int oh)
{
    static uint32_t rgba[TH * TW];
    static const float ident[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    float u = 1, v = 1;
    const struct Vertex quad[6] = {
        {-1, -1, 0, 0, v, 1}, {1, -1, 0, u, v, 1}, {1, 1, 0, u, 0, 1},
        {-1, -1, 0, 0, v, 1}, {1, 1, 0, u, 0, 1}, {-1, 1, 0, 0, 0, 1},
    };
    int i;

    for (i = 0; i < ow * oh; i++)
    {
        uint32_t c = overlay[i];
        rgba[i] = (c & 0xFF00FF00) | ((c >> 16) & 0xFF) | ((c & 0xFF) << 16);
    }
    p_glDisable(GL_DEPTH_TEST);
    p_glBindTexture(GL_TEXTURE_2D, sTex[TEX_OVERLAY]);
    p_glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, ow, oh, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    p_glUniformMatrix4fv(sUMvp, 1, GL_FALSE, ident);
    p_glUniform2f(sUSize, ow, oh);
    p_glUniform1f(sUClass, -1);
    p_glUniform4f(sUFade, 0, 0, 0, 0);
    p_glBindBuffer(GL_ARRAY_BUFFER, sOverlayBuffer);
    p_glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);
    p_glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(struct Vertex), (void *)0);
    p_glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(struct Vertex), (void *)(3 * sizeof(float)));
    p_glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, sizeof(struct Vertex), (void *)(5 * sizeof(float)));
    p_glDrawArrays(GL_TRIANGLES, 0, 6);
}

// Draws the table in the picture's rectangle (px, py, pw, ph, in output
// pixels from the top-left) of an outW x outH output, black around it;
// (dx, dy) the table's wobble (tilt, shake) in table pixels; then the
// overlay (ow x oh, the window's size) flat on top.
void PortView3dDraw(int outW, int outH, float px, float py, float pw, float ph, int dx, int dy,
                    const uint32_t *overlay, int ow, int oh)
{
    GLint program, arrayBuf, elementBuf, activeTex, tex0, viewport[4], scissor[4], fbo, attribOn[4], depthMask;
    GLboolean blend, depthTest, cull, scissorTest;
    float mvp[16], fade;
    int i, d, fadeLevel;

    if (!sReady)
        return;
    // Save what SDL's renderer has set.
    p_glGetIntegerv(GL_CURRENT_PROGRAM, &program);
    p_glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &arrayBuf);
    p_glGetIntegerv(GL_ELEMENT_ARRAY_BUFFER_BINDING, &elementBuf);
    p_glGetIntegerv(GL_ACTIVE_TEXTURE, &activeTex);
    p_glActiveTexture(GL_TEXTURE0);
    p_glGetIntegerv(GL_TEXTURE_BINDING_2D, &tex0);
    p_glGetIntegerv(GL_VIEWPORT, viewport);
    p_glGetIntegerv(GL_SCISSOR_BOX, scissor);
    p_glGetIntegerv(GL_FRAMEBUFFER_BINDING, &fbo);
    p_glGetIntegerv(GL_DEPTH_WRITEMASK, &depthMask);
    for (i = 0; i < 4; i++)
        p_glGetVertexAttribiv(i, GL_VERTEX_ATTRIB_ARRAY_ENABLED, &attribOn[i]);
    blend = p_glIsEnabled(GL_BLEND);
    depthTest = p_glIsEnabled(GL_DEPTH_TEST);
    cull = p_glIsEnabled(GL_CULL_FACE);
    scissorTest = p_glIsEnabled(GL_SCISSOR_TEST);

    if (sBuiltField != gMain.selectedField)
        BuildSurfaces();
    UpdateTextures();

    p_glBindFramebuffer(GL_FRAMEBUFFER, 0);
    p_glDisable(GL_BLEND);
    p_glDisable(GL_CULL_FACE);
    p_glDisable(GL_SCISSOR_TEST);
    p_glViewport(0, 0, outW, outH);
    p_glDepthMask(GL_TRUE);
    p_glClearColor(0, 0, 0, 1);
    p_glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    // The picture's rectangle (GL counts rows from the bottom).
    p_glViewport((GLint)px, (GLint)(outH - py - ph), (GLsizei)pw, (GLsizei)ph);
    p_glEnable(GL_SCISSOR_TEST);
    p_glScissor((GLint)px, (GLint)(outH - py - ph), (GLsizei)pw, (GLsizei)ph);
    p_glEnable(GL_DEPTH_TEST);
    p_glDepthFunc(GL_LEQUAL);

    CameraMatrix(mvp, pw / ph, TW / 2.0f - dx, PortFollowTop() + PortFollowHeight() / 2.0f - dy);
    p_glUseProgram(sProgram);
    p_glUniformMatrix4fv(sUMvp, 1, GL_FALSE, mvp);
    p_glUniform1i(sUTex, 0);
    p_glUniform2f(sUSize, TW, TH);
    p_glUniform1f(sUSharp, pw / TW > 1 ? pw / TW : 1);
    fadeLevel = PortTableFade();
    fade = (fadeLevel < 0 ? -fadeLevel : fadeLevel) / 16.0f;
    p_glUniform4f(sUFade, fadeLevel > 0 ? 1 : 0, fadeLevel > 0 ? 1 : 0, fadeLevel > 0 ? 1 : 0, fade);
    for (i = 0; i < 4; i++)
        if (i > 2)
            p_glDisableVertexAttribArray(i);
    for (i = 0; i < 3; i++)
        p_glEnableVertexAttribArray(i);
    for (d = 0; d < NUM_DECKS; d++)
    {
        if (!sCounts[d])
            continue;
        p_glBindTexture(GL_TEXTURE_2D, sTex[sDeckTex[d]]);
        p_glUniform1f(sUClass, -1);
        p_glBindBuffer(GL_ARRAY_BUFFER, sBuffers[d]);
        p_glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(struct Vertex), (void *)0);
        p_glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(struct Vertex), (void *)(3 * sizeof(float)));
        p_glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, sizeof(struct Vertex), (void *)(5 * sizeof(float)));
        p_glDrawArrays(GL_TRIANGLES, 0, sCounts[d]);
    }
    DrawSprites();
    if (overlay)
        DrawOverlay(overlay, ow, oh);

    // Put SDL's state back.
    for (i = 0; i < 4; i++)
        (attribOn[i] ? p_glEnableVertexAttribArray : p_glDisableVertexAttribArray)(i);
    p_glDepthMask(depthMask ? GL_TRUE : GL_FALSE);
    (depthTest ? p_glEnable : p_glDisable)(GL_DEPTH_TEST);
    (blend ? p_glEnable : p_glDisable)(GL_BLEND);
    (cull ? p_glEnable : p_glDisable)(GL_CULL_FACE);
    (scissorTest ? p_glEnable : p_glDisable)(GL_SCISSOR_TEST);
    p_glScissor(scissor[0], scissor[1], scissor[2], scissor[3]);
    p_glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
    p_glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    p_glBindBuffer(GL_ARRAY_BUFFER, arrayBuf);
    p_glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, elementBuf);
    p_glBindTexture(GL_TEXTURE_2D, tex0);
    p_glActiveTexture(activeTex);
    p_glUseProgram(program);
}
