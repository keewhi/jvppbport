// JVPPBPort: the 3D table ([Display] View=3D, see view.c): the GBA's
// picture as a lit diorama.
//
// The game and the software renderer (ppu.c) run exactly as in the other
// views; only the last step differs. The GBA builds its picture from layers
// stacked by priority, not from 3D shapes, and its art is already drawn as
// if seen from an angle (wall faces, shading and shadows painted in, raised
// ramps drawn shifted). So the 3D view keeps the GBA's layering and adds
// depth around it rather than under it:
//
//  - Each background layer is its own sheet, drawn in the GBA's order:
//      BG3 (the table's art)  the floor, flat
//      BG2 (the ramps)        raised where the ramps are, sloping down to the
//                             floor at their ends; the rest of BG2 on the floor
//      BG1 (rails)            on whatever is under it
//    with the sprites of each priority right after the layers they're drawn
//    over (3 after BG3, 2 after BG2, 0-1 last). Nothing uses a depth
//    buffer, so nothing can clip or flicker: what the GBA draws in front is
//    drawn in front. The tilted camera gives the layers real parallax.
//  - Walls aren't built up; they are lit. A height map from the game's
//    collision data (view3d_maps.c) gives the floor a light map: slopes lit
//    from the top left as the art's own painted shading is, soft contact
//    shade at the foot of walls, and the ramps' shadow on the floor. Every
//    art pixel stays exactly where the GBA drew it.
//  - Sprites: priority 2-3 (the ball, lights, the picture screen) lie on
//    their surface; priority 0-1 (Pokémon, figures) stand as cards facing
//    the camera, on a soft shadow.
//  - The GBA screen's own parts (score row, banners, pause) go flat on top.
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
#define GL_SRC_ALPHA 0x0302
#define GL_ONE_MINUS_SRC_ALPHA 0x0303
#define GL_BLEND_DST_RGB 0x80C8
#define GL_BLEND_SRC_RGB 0x80C9
#define GL_BLEND_DST_ALPHA 0x80CA
#define GL_BLEND_SRC_ALPHA 0x80CB
#define GL_TEXTURE1 0x84C1
#define GL_TRUE 1
#define GL_FALSE 0

#define GL_FUNCS \
    X(void, glActiveTexture, (GLenum)) \
    X(void, glAttachShader, (GLuint, GLuint)) \
    X(void, glBindAttribLocation, (GLuint, GLuint, const GLchar *)) \
    X(void, glBindBuffer, (GLenum, GLuint)) \
    X(void, glBindFramebuffer, (GLenum, GLuint)) \
    X(void, glBindTexture, (GLenum, GLuint)) \
    X(void, glBlendFunc, (GLenum, GLenum)) \
    X(void, glBlendFuncSeparate, (GLenum, GLenum, GLenum, GLenum)) \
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

// uMode 0: a layer (drawn where it has something); 1: the sprites of one
// priority group (uClass: their alpha, see PortTableLayerRgba); 2: a soft
// shadow (vTex 0-1 across it, vShade its darkness).
// The texture is read "sharp bilinear": each art pixel stays a solid square,
// blended with its neighbour only over the last screen pixel at its edge
// (uSharp: screen pixels per art pixel), so the tilted table doesn't shimmer
// with uneven pixel sizes. uLight: the floor's light map (half brightness).
static const char *const sFragmentSrc =
    "uniform sampler2D uTex;\n"
    "uniform sampler2D uLight;\n"
    "uniform float uUseLight;\n"
    "uniform float uMode;\n"
    "uniform float uClass;\n"
    "uniform vec4 uFade;\n"
    "uniform vec2 uSize;\n"
    "uniform float uSharp;\n"
    "varying vec2 vTex;\n"
    "varying float vShade;\n"
    "void main() {\n"
    "    if (uMode > 1.5) {\n"
    "        float a = (1.0 - smoothstep(0.25, 1.0, length(vTex * 2.0 - 1.0))) * vShade;\n"
    "        gl_FragColor = vec4(0.0, 0.0, 0.0, a * (1.0 - uFade.a));\n"
    "        return;\n"
    "    }\n"
    "    vec2 texel = vTex * uSize;\n"
    "    vec2 base = floor(texel);\n"
    "    vec2 dist = fract(texel) - 0.5;\n"
    "    float range = 0.5 - 0.5 / uSharp;\n"
    "    vec2 f = (dist - clamp(dist, -range, range)) * uSharp + 0.5;\n"
    "    vec4 c = texture2D(uTex, (base + f) / uSize);\n"
    "    if (uMode < 0.5) { if (c.a < 0.5) discard; }\n"
    "    else if (abs(c.a - uClass) > 0.15) discard;\n"
    "    float l = vShade * mix(1.0, texture2D(uLight, vTex).r * 2.0, uUseLight);\n"
    "    gl_FragColor = vec4(mix(c.rgb * l, uFade.rgb, uFade.a), 1.0);\n"
    "}\n";

static GLuint sProgram;
static GLint sUMvp, sUTex, sULight, sUUseLight, sUMode, sUClass, sUFade, sUSize, sUSharp;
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

// ---- Camera ----

#define TILT_DEG 30.0f   // from straight down
#define FOV_DEG 34.0f
#define WIDTH_MARGIN 1.03f

// ---- Sheets ----

// One vertex: position (x, up the table, height), texture position, shade.
struct Vertex
{
    float x, y, z, u, v, shade;
};

enum { SHEET_RIM, SHEET_FLOOR, SHEET_BG2, SHEET_BG1, NUM_SHEETS };
enum { TEX_BG1, TEX_BG2, TEX_BG3, TEX_SPRITES, NUM_TEX, TEX_OVERLAY = NUM_TEX, TEX_LIGHT, TEX_WHITE, NUM_GLTEX };
static const int sSheetTex[NUM_SHEETS] = {TEX_BG3, TEX_BG3, TEX_BG2, TEX_BG1};
static const float sSpriteClass[4] = {85 / 255.0f, 85 / 255.0f, 170 / 255.0f, 1.0f};  // by GBA priority

static GLuint sBuffers[NUM_SHEETS];
static int sCounts[NUM_SHEETS];
static GLuint sTex[NUM_GLTEX];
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

// An axis-aligned flat rectangle at height z, texture laid straight down
// (or all one texture spot, if `spot`).
static void FlatRect(float x0, float y0, float x1, float y1, float z, int spot, float su, float sv)
{
    float u0 = spot ? su : x0, u1 = spot ? su : x1, v0 = spot ? sv : y0, v1 = spot ? sv : y1;

    Put(x0, y1, z, u0, v1, 1), Put(x1, y1, z, u1, v1, 1), Put(x1, y0, z, u1, v0, 1);
    Put(x0, y1, z, u0, v1, 1), Put(x1, y0, z, u1, v0, 1), Put(x0, y0, z, u0, v0, 1);
}

// Light from the top left (toward the light: x left, y up the table, height),
// as the art's own painted shading has it.
#define LIGHT_X -0.45f
#define LIGHT_Y -0.60f
#define LIGHT_Z 0.66f
#define RELIEF 1.6f          // how strongly the height map's slopes are lit
#define CONTACT_DARK 0.30f   // at the foot of walls
#define RAMP_SHADOW 0.24f    // the ramps' shadow on the floor

// Brightness of a surface of slope (gx, gy) (height per table pixel), flat = 1.
static float SlopeLight(float gx, float gy)
{
    static int ready;
    static float lx, ly, lz, flat;
    float nx = -gx, ny = -gy, nz = 1, len, d;

    if (!ready)
    {
        len = sqrtf(LIGHT_X * LIGHT_X + LIGHT_Y * LIGHT_Y + LIGHT_Z * LIGHT_Z);
        lx = LIGHT_X / len, ly = LIGHT_Y / len, lz = LIGHT_Z / len;
        flat = 0.45f + 0.55f * lz;
        ready = 1;
    }
    len = sqrtf(nx * nx + ny * ny + nz * nz);
    d = (nx * lx + ny * ly + nz * lz) / len;
    return (0.45f + 0.55f * (d > 0 ? d : 0)) / flat;
}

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

// The floor's light map, from the table's height map: slopes, contact
// shade, the ramps' shadow. Stored at half brightness (so up to 2x fits).
static void BuildLightMap(const struct PortTableShape *s)
{
    static float h[TH][TW], wide[TH][TW], shadow[TH][TW], soft[TH][TW];
    static uint32_t pixels[TH * TW];
    int x, y;

    Blur(h, s->floorH, 1);
    Blur(wide, s->floorH, 4);
    // the ramps' shadow: their raised art moved away from the light by their height
    memset(shadow, 0, sizeof(shadow));
    for (y = 0; y < TH; y++)
        for (x = 0; x < TW; x++)
            if ((s->ramp[y][x] & RAMP_ART) && s->rampH[y][x] > 1)
            {
                float k = s->rampH[y][x] * 0.9f;
                int sx = (int)(x - LIGHT_X * k), sy = (int)(y - LIGHT_Y * k);
                if (sx >= 0 && sy >= 0 && sx < TW && sy < TH)
                    shadow[sy][sx] = 1;
            }
    Blur(soft, shadow, 2);
    for (y = 0; y < TH; y++)
        for (x = 0; x < TW; x++)
        {
            float gx = (h[y][x < TW - 1 ? x + 1 : x] - h[y][x > 0 ? x - 1 : x]) * 0.5f * RELIEF;
            float gy = (h[y < TH - 1 ? y + 1 : y][x] - h[y > 0 ? y - 1 : y][x]) * 0.5f * RELIEF;
            float light = SlopeLight(gx, gy), d = (wide[y][x] - h[y][x]) / 3.0f;
            int v;
            light *= 1 - CONTACT_DARK * (d < 0 ? 0 : d > 1 ? 1 : d);
            light *= 1 - RAMP_SHADOW * (soft[y][x] > 1 ? 1 : soft[y][x]);
            if (light < 0.3f)
                light = 0.3f;
            if (light > 1.5f)
                light = 1.5f;
            v = (int)(light * 127.5f + 0.5f);
            pixels[y * TW + x] = 0xFF000000u | v * 0x010101u;
        }
    p_glBindTexture(GL_TEXTURE_2D, sTex[TEX_LIGHT]);
    p_glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, TW, TH, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
}

// A layer as a sheet at heights h over the whole table: corner heights the
// average of the pixels around them, the texture laid straight down, each
// corner lit by its slope; level runs merged. Where the layer has nothing
// its pixels aren't drawn (the shader), so the sheet can cover the table.
// Raised pixels (the ramps) share smooth corners, the average of the raised
// pixels around each; the others lie flat at their own height. So neither a
// ramp's edge nor the art beside it is pulled into a slope (which would
// stretch its pixels).
static void BuildSheet(const float h[TH][TW], const u8 raised[TH][TW])
{
    static float corner[TH + 1][TW + 1], light[TH + 1][TW + 1];
    int x, y, x0, dx, dy;

    for (y = 0; y <= TH; y++)
        for (x = 0; x <= TW; x++)
        {
            float sum = 0, rsum = 0;
            int n = 0, rn = 0;
            for (dy = -1; dy <= 0; dy++)
                for (dx = -1; dx <= 0; dx++)
                    if (x + dx >= 0 && y + dy >= 0 && x + dx < TW && y + dy < TH)
                    {
                        sum += h[y + dy][x + dx], n++;
                        if (raised[y + dy][x + dx])
                            rsum += h[y + dy][x + dx], rn++;
                    }
            corner[y][x] = rn ? rsum / rn : sum / n;
        }
    for (y = 0; y <= TH; y++)
        for (x = 0; x <= TW; x++)
        {
            float gx = (corner[y][x < TW ? x + 1 : x] - corner[y][x > 0 ? x - 1 : x]) * 0.5f;
            float gy = (corner[y < TH ? y + 1 : y][x] - corner[y > 0 ? y - 1 : y][x]) * 0.5f;
            light[y][x] = roundf(SlopeLight(gx, gy) * 64) / 64;
        }
    for (y = 0; y < TH; y++)
        for (x = 0; x < TW;)
        {
            static const int order[6] = {0, 1, 2, 0, 2, 3};
            float c = corner[y][x], l = light[y][x];
            int k;
            x0 = x++;
            if (!raised[y][x0])
            {
                // not raised: flat at its own height, all of a run at once (a
                // pixel beside a ramp doesn't share the ramp's corners)
                float z = h[y][x0];
                while (x < TW && !raised[y][x] && h[y][x] == z)
                    x++;
                Put(x0, y + 1, z, x0, y + 1, 1), Put(x, y + 1, z, x, y + 1, 1), Put(x, y, z, x, y, 1);
                Put(x0, y + 1, z, x0, y + 1, 1), Put(x, y, z, x, y, 1), Put(x0, y, z, x0, y, 1);
                continue;
            }
            if (corner[y + 1][x0] == c && light[y + 1][x0] == l)
                while (x < TW && raised[y][x] && corner[y][x] == c && corner[y + 1][x] == c && light[y][x] == l
                       && light[y + 1][x] == l && corner[y][x + 1] == c && corner[y + 1][x + 1] == c
                       && light[y][x + 1] == l && light[y + 1][x + 1] == l)
                    x++;
            {
                const float cx[4] = {x0, x, x, x0}, cy[4] = {y + 1, y + 1, y, y};
                const float cz[4] = {corner[y + 1][x0], corner[y + 1][x], corner[y][x], corner[y][x0]};
                const float cl[4] = {light[y + 1][x0], light[y + 1][x], light[y][x], light[y][x0]};
                for (k = 0; k < 6; k++)
                    Put(cx[order[k]], cy[order[k]], cz[order[k]], cx[order[k]], cy[order[k]], cl[order[k]]);
            }
        }
}

static void Upload(int sheet)
{
    if (!sBuffers[sheet])
        p_glGenBuffers(1, &sBuffers[sheet]);
    p_glBindBuffer(GL_ARRAY_BUFFER, sBuffers[sheet]);
    p_glBufferData(GL_ARRAY_BUFFER, sVertCount * sizeof(struct Vertex), sVerts, GL_STATIC_DRAW);
    sCounts[sheet] = sVertCount;
}

// Around the table: its rim carried on outwards in one color (the rim at the
// middle of the table's left edge), so the tilted view never shows black.
#define RIM_OUT 192.0f

static void BuildSurfaces(void)
{
    static u8 raised[TH][TW];
    const struct PortTableShape *s = sShape = PortBuildTableShape();
    int x, y;
    Uint64 t0 = SDL_GetPerformanceCounter();
    int d, total = 0;

    BuildLightMap(s);
    for (y = 0; y < TH; y++)
        for (x = 0; x < TW; x++)
            raised[y][x] = (s->ramp[y][x] & RAMP_ART) != 0;
    for (d = 0; d < NUM_SHEETS; d++)
    {
        sVertCount = 0;
        switch (d)
        {
        case SHEET_RIM:
            FlatRect(-RIM_OUT, -RIM_OUT, 0, TH + RIM_OUT, 0, 1, 1.5f, TH / 2 + 0.5f);
            FlatRect(TW, -RIM_OUT, TW + RIM_OUT, TH + RIM_OUT, 0, 1, 1.5f, TH / 2 + 0.5f);
            FlatRect(0, -RIM_OUT, TW, 0, 0, 1, 1.5f, TH / 2 + 0.5f);
            FlatRect(0, TH, TW, TH + RIM_OUT, 0, 1, 1.5f, TH / 2 + 0.5f);
            break;
        case SHEET_FLOOR:
            FlatRect(0, 0, TW, TH, 0, 0, 0, 0);
            break;
        case SHEET_BG2:
            BuildSheet(s->bg2H, raised);
            break;
        case SHEET_BG1:
            BuildSheet(s->capH, raised);
            break;
        }
        Upload(d);
        total += sVertCount;
    }
    p_glBindBuffer(GL_ARRAY_BUFFER, 0);
    sBuiltField = s->field;
    fprintf(stderr, "JVPPBPort: 3D view: %d triangles for field %d (%.0f ms)\n", total / 3, s->field,
            (SDL_GetPerformanceCounter() - t0) * 1000.0 / SDL_GetPerformanceFrequency());
}

// ---- Setup ----

int PortView3dInit(void *renderer)
{
    static const uint32_t white = 0xFFFFFFFF;
    SDL_RendererInfo info;
    GLuint vs, fs;
    GLint ok = 0;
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
    sULight = p_glGetUniformLocation(sProgram, "uLight");
    sUUseLight = p_glGetUniformLocation(sProgram, "uUseLight");
    sUMode = p_glGetUniformLocation(sProgram, "uMode");
    sUClass = p_glGetUniformLocation(sProgram, "uClass");
    sUFade = p_glGetUniformLocation(sProgram, "uFade");
    sUSize = p_glGetUniformLocation(sProgram, "uSize");
    sUSharp = p_glGetUniformLocation(sProgram, "uSharp");
    p_glGenTextures(NUM_GLTEX, sTex);
    p_glGenBuffers(1, &sOverlayBuffer);
    p_glGenBuffers(1, &sSpriteBuffer);
    for (i = 0; i < NUM_GLTEX; i++)
    {
        p_glBindTexture(GL_TEXTURE_2D, sTex[i]);
        p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        if (i == TEX_WHITE)
            p_glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, &white);
        else if (i < NUM_TEX)
        {
            p_glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, TW, TH, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
            memset(sTexSent[i], 0xFF, sizeof(sTexSent[i]));  // send everything the first time
        }
    }
    p_glBindTexture(GL_TEXTURE_2D, 0);
    p_glUseProgram(0);
    fprintf(stderr, "JVPPBPort: 3D view on %s\n", info.name);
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

static void Attribs(void)
{
    p_glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(struct Vertex), (void *)0);
    p_glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(struct Vertex), (void *)(3 * sizeof(float)));
    p_glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, sizeof(struct Vertex), (void *)(5 * sizeof(float)));
}

static void DrawSheet(int sheet)
{
    if (!sCounts[sheet])
        return;
    p_glBindTexture(GL_TEXTURE_2D, sTex[sSheetTex[sheet]]);
    p_glUniform1f(sUMode, 0);
    p_glUniform1f(sUUseLight, sheet == SHEET_FLOOR ? 1.0f : 0.0f);
    p_glBindBuffer(GL_ARRAY_BUFFER, sBuffers[sheet]);
    Attribs();
    p_glDrawArrays(GL_TRIANGLES, 0, sCounts[sheet]);
}

// ---- Sprites ----
//
// The table's sprites, drawn in the GBA's order: each priority right after
// the layers it is drawn over, and within one, higher OAM numbers first
// (lower ones are in front, as on the GBA). The height under a sprite is
// that of its surface at its middle: a ramp where there is one under a
// priority 0-2 sprite (the ball on a ramp is priority 2; on the floor, 3,
// under the ramp), the floor otherwise.
//  - Priority 2-3 (the ball, lights, the picture screen) lie flat on it.
//  - Priority 0-1 (Pokémon, figures) stand on their bottom edge as cards
//    leaning back to face the camera, so they look as the GBA drew them,
//    on a soft shadow cast toward the bottom right (the light is top left).
#define MAX_SPRITES 128
#define CARD_SHADOW 0.30f

static struct PortSpriteRect sRects[MAX_SPRITES];
static int sRectCount;

static float SurfaceUnder(const struct PortSpriteRect *r, int *x0, int *y0, int *x1, int *y1)
{
    int cx, cy;

    *x0 = r->x < 0 ? 0 : r->x, *y0 = r->y < 0 ? 0 : r->y;
    *x1 = r->x + r->w > TW ? TW : r->x + r->w, *y1 = r->y + r->h > TH ? TH : r->y + r->h;
    cx = (*x0 + *x1) / 2, cy = (*y0 + *y1) / 2;
    if (cx >= TW) cx = TW - 1;
    if (cy >= TH) cy = TH - 1;
    return r->priority <= 2 && sShape->ramp[cy][cx] ? sShape->rampH[cy][cx] : 0;
}

// Draws the sprites of one priority group (3, 2, or 1 for 0-1); shadows:
// only their shadows.
static void DrawSprites(int group, int shadows)
{
    static struct Vertex verts[MAX_SPRITES * 6];
    float t = TILT_DEG * (float)M_PI / 180;
    int i, n = 0;

    for (i = sRectCount - 1; i >= 0; i--)
    {
        const struct PortSpriteRect *r = &sRects[i];
        int x0, y0, x1, y1, k;
        float h, tall;
        struct Vertex *v = &verts[n];

        if ((r->priority <= 1 ? 1 : r->priority) != group)
            continue;
        h = SurfaceUnder(r, &x0, &y0, &x1, &y1);
        tall = y1 - y0;
        if (shadows)
        {
            // an ellipse at the card's foot, as wide as the sprite, cast a little away from the light
            float w = (x1 - x0) * 0.95f, d = w * 0.38f, cx = (x0 + x1) * 0.5f + 1.5f, cy = y1 - 1.0f + 1.0f;
            const float px[6] = {cx - w / 2, cx + w / 2, cx + w / 2, cx - w / 2, cx + w / 2, cx - w / 2};
            const float py[6] = {cy + d / 2, cy + d / 2, cy - d / 2, cy + d / 2, cy - d / 2, cy - d / 2};
            const float pu[6] = {0, 1, 1, 0, 1, 0}, pv[6] = {1, 1, 0, 1, 0, 0};
            for (k = 0; k < 6; k++)
            {
                v[k].x = px[k], v[k].y = -py[k], v[k].z = h;
                v[k].u = pu[k], v[k].v = pv[k], v[k].shade = CARD_SHADOW;
            }
        }
        else
        {
            const float px[6] = {x0, x1, x1, x0, x1, x0}, tv[6] = {y1, y1, y0, y1, y0, y0};
            const float up[6] = {0, 0, 1, 0, 1, 1};
            int card = group == 1;
            for (k = 0; k < 6; k++)
            {
                v[k].x = px[k];
                v[k].y = -(y1 - up[k] * tall * (card ? cosf(t) : 1));
                v[k].z = h + (card ? up[k] * tall * sinf(t) : 0);
                v[k].u = px[k] / TW, v[k].v = tv[k] / TH, v[k].shade = 1;
            }
        }
        n += 6;
    }
    if (!n)
        return;
    p_glBindBuffer(GL_ARRAY_BUFFER, sSpriteBuffer);
    p_glBufferData(GL_ARRAY_BUFFER, n * sizeof(struct Vertex), verts, 0x88E8 /* GL_DYNAMIC_DRAW */);
    Attribs();
    p_glUniform1f(sUUseLight, 0);
    if (shadows)
    {
        p_glEnable(GL_BLEND);
        p_glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        p_glUniform1f(sUMode, 2);
        p_glDrawArrays(GL_TRIANGLES, 0, n);
        p_glDisable(GL_BLEND);
        return;
    }
    p_glBindTexture(GL_TEXTURE_2D, sTex[TEX_SPRITES]);
    p_glUniform1f(sUMode, 1);
    p_glUniform1f(sUClass, sSpriteClass[group]);
    p_glDrawArrays(GL_TRIANGLES, 0, n);
}

// The GBA screen's parts (overlay: ow x oh, 0xAARRGGBB, alpha 0 where
// none) flat over the whole picture.
static void DrawOverlay(const uint32_t *overlay, int ow, int oh)
{
    static uint32_t rgba[TH * TW];
    static const float ident[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    const struct Vertex quad[6] = {
        {-1, -1, 0, 0, 1, 1}, {1, -1, 0, 1, 1, 1}, {1, 1, 0, 1, 0, 1},
        {-1, -1, 0, 0, 1, 1}, {1, 1, 0, 1, 0, 1}, {-1, 1, 0, 0, 0, 1},
    };
    int i;

    for (i = 0; i < ow * oh; i++)
    {
        uint32_t c = overlay[i];
        rgba[i] = (c & 0xFF00FF00) | ((c >> 16) & 0xFF) | ((c & 0xFF) << 16);
    }
    p_glBindTexture(GL_TEXTURE_2D, sTex[TEX_OVERLAY]);
    p_glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, ow, oh, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    p_glUniformMatrix4fv(sUMvp, 1, GL_FALSE, ident);
    p_glUniform1f(sUMode, 0);
    p_glUniform1f(sUUseLight, 0);
    p_glUniform4f(sUFade, 0, 0, 0, 0);
    p_glUniform2f(sUSize, ow, oh);
    p_glBindBuffer(GL_ARRAY_BUFFER, sOverlayBuffer);
    p_glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);
    Attribs();
    p_glDrawArrays(GL_TRIANGLES, 0, 6);
}

// Draws the table in the picture's rectangle (px, py, pw, ph, in output
// pixels from the top-left) of an outW x outH output, black around it;
// (dx, dy) the table's wobble (tilt, shake) in table pixels; then the
// overlay (ow x oh, the window's size) flat on top.
void PortView3dDraw(int outW, int outH, float px, float py, float pw, float ph, int dx, int dy,
                    const uint32_t *overlay, int ow, int oh)
{
    GLint program, arrayBuf, elementBuf, activeTex, tex0, tex1, viewport[4], scissor[4], fbo, attribOn[4];
    GLint blendSrc, blendDst, blendSrcA, blendDstA;
    GLboolean blend, depthTest, cull, scissorTest;
    float mvp[16], fade;
    int i, fadeLevel;

    if (!sReady)
        return;
    // Save what SDL's renderer has set.
    p_glGetIntegerv(GL_CURRENT_PROGRAM, &program);
    p_glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &arrayBuf);
    p_glGetIntegerv(GL_ELEMENT_ARRAY_BUFFER_BINDING, &elementBuf);
    p_glGetIntegerv(GL_ACTIVE_TEXTURE, &activeTex);
    p_glActiveTexture(GL_TEXTURE1);
    p_glGetIntegerv(GL_TEXTURE_BINDING_2D, &tex1);
    p_glActiveTexture(GL_TEXTURE0);
    p_glGetIntegerv(GL_TEXTURE_BINDING_2D, &tex0);
    p_glGetIntegerv(GL_VIEWPORT, viewport);
    p_glGetIntegerv(GL_SCISSOR_BOX, scissor);
    p_glGetIntegerv(GL_FRAMEBUFFER_BINDING, &fbo);
    p_glGetIntegerv(GL_BLEND_SRC_RGB, &blendSrc);
    p_glGetIntegerv(GL_BLEND_DST_RGB, &blendDst);
    p_glGetIntegerv(GL_BLEND_SRC_ALPHA, &blendSrcA);
    p_glGetIntegerv(GL_BLEND_DST_ALPHA, &blendDstA);
    for (i = 0; i < 4; i++)
        p_glGetVertexAttribiv(i, GL_VERTEX_ATTRIB_ARRAY_ENABLED, &attribOn[i]);
    blend = p_glIsEnabled(GL_BLEND);
    depthTest = p_glIsEnabled(GL_DEPTH_TEST);
    cull = p_glIsEnabled(GL_CULL_FACE);
    scissorTest = p_glIsEnabled(GL_SCISSOR_TEST);

    if (sBuiltField != gMain.selectedField)
        BuildSurfaces();
    UpdateTextures();
    sRectCount = PortTableSpriteRects(sRects, MAX_SPRITES);

    p_glBindFramebuffer(GL_FRAMEBUFFER, 0);
    p_glDisable(GL_BLEND);
    p_glDisable(GL_CULL_FACE);
    p_glDisable(GL_DEPTH_TEST);  // drawn in the GBA's order instead
    p_glDisable(GL_SCISSOR_TEST);
    p_glViewport(0, 0, outW, outH);
    p_glClearColor(0, 0, 0, 1);
    p_glClear(GL_COLOR_BUFFER_BIT);
    // The picture's rectangle (GL counts rows from the bottom).
    p_glViewport((GLint)px, (GLint)(outH - py - ph), (GLsizei)pw, (GLsizei)ph);
    p_glEnable(GL_SCISSOR_TEST);
    p_glScissor((GLint)px, (GLint)(outH - py - ph), (GLsizei)pw, (GLsizei)ph);

    CameraMatrix(mvp, pw / ph, TW / 2.0f - dx, PortFollowTop() + PortFollowHeight() / 2.0f - dy);
    p_glUseProgram(sProgram);
    p_glUniformMatrix4fv(sUMvp, 1, GL_FALSE, mvp);
    p_glUniform1i(sUTex, 0);
    p_glUniform1i(sULight, 1);
    p_glUniform2f(sUSize, TW, TH);
    p_glUniform1f(sUSharp, pw / TW > 1 ? pw / TW : 1);
    fadeLevel = PortTableFade();
    fade = (fadeLevel < 0 ? -fadeLevel : fadeLevel) / 16.0f;
    p_glUniform4f(sUFade, fadeLevel > 0 ? 1 : 0, fadeLevel > 0 ? 1 : 0, fadeLevel > 0 ? 1 : 0, fade);
    p_glActiveTexture(GL_TEXTURE1);
    p_glBindTexture(GL_TEXTURE_2D, sTex[TEX_LIGHT]);
    p_glActiveTexture(GL_TEXTURE0);
    p_glDisableVertexAttribArray(3);
    for (i = 0; i < 3; i++)
        p_glEnableVertexAttribArray(i);

    // The GBA's order: BG3, its sprites (3), BG2, sprites 2, BG1, sprites 0-1.
    DrawSheet(SHEET_RIM);
    DrawSheet(SHEET_FLOOR);
    DrawSprites(3, FALSE);
    DrawSheet(SHEET_BG2);
    DrawSprites(2, FALSE);
    DrawSheet(SHEET_BG1);
    DrawSprites(1, TRUE);
    DrawSprites(1, FALSE);
    if (overlay)
        DrawOverlay(overlay, ow, oh);

    // Put SDL's state back.
    for (i = 0; i < 4; i++)
        (attribOn[i] ? p_glEnableVertexAttribArray : p_glDisableVertexAttribArray)(i);
    (depthTest ? p_glEnable : p_glDisable)(GL_DEPTH_TEST);
    (blend ? p_glEnable : p_glDisable)(GL_BLEND);
    p_glBlendFuncSeparate(blendSrc, blendDst, blendSrcA, blendDstA);
    (cull ? p_glEnable : p_glDisable)(GL_CULL_FACE);
    (scissorTest ? p_glEnable : p_glDisable)(GL_SCISSOR_TEST);
    p_glScissor(scissor[0], scissor[1], scissor[2], scissor[3]);
    p_glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
    p_glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    p_glBindBuffer(GL_ARRAY_BUFFER, arrayBuf);
    p_glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, elementBuf);
    p_glActiveTexture(GL_TEXTURE1);
    p_glBindTexture(GL_TEXTURE_2D, tex1);
    p_glActiveTexture(GL_TEXTURE0);
    p_glBindTexture(GL_TEXTURE_2D, tex0);
    p_glActiveTexture(activeTex);
    p_glUseProgram(program);
}
