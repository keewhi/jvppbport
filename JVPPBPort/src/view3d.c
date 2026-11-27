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
static const char *const sFragmentSrc =
    "uniform sampler2D uTex;\n"
    "uniform float uClass;\n"
    "uniform vec4 uFade;\n"
    "varying vec2 vTex;\n"
    "varying float vShade;\n"
    "void main() {\n"
    "    vec4 c = texture2D(uTex, vTex);\n"
    "    if (uClass < 0.0) { if (c.a < 0.5) discard; }\n"
    "    else if (abs(c.a - uClass) > 0.15) discard;\n"
    "    gl_FragColor = vec4(mix(c.rgb * vShade, uFade.rgb, uFade.a), 1.0);\n"
    "}\n";

static GLuint sProgram;
static GLint sUMvp, sUTex, sUClass, sUFade;
static int sIsEs;

static GLuint Compile(GLenum type, const char *src)
{
    const char *parts[2];
    GLuint shader = p_glCreateShader(type);
    GLint ok = 0;

    parts[0] = sIsEs ? "#version 100\nprecision mediump float;\n" : "#version 110\n";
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

// ---- Surfaces ----

// One vertex: position (x, up the table, height), texture position, shade.
struct Vertex
{
    float x, y, z, u, v, shade;
};

enum { DECK_FLOOR, DECK_RAMP, DECK_CAP, DECK_RIM, NUM_DECKS };
enum { TEX_BG1, TEX_BG2, TEX_BG3, TEX_SPRITES, NUM_TEX, TEX_OVERLAY = NUM_TEX };
static const int sDeckTex[NUM_DECKS] = {TEX_BG3, TEX_BG2, TEX_BG1, TEX_BG3};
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

// Light from up the table on the left: the faces' brightness (tops 1, so
// the table's colors stay as they are seen from above).
#define SHADE_FRONT 0.80f  // facing down the table, toward the player
#define SHADE_BACK 0.60f
#define SHADE_LEFT 0.90f   // facing left
#define SHADE_RIGHT 0.68f

static float HeightAt(const float h[TH][TW], int x, int y, float outside)
{
    if (x < 0 || y < 0 || x >= TW || y >= TH)
        return outside;
    return h[y][x];
}

// A layer as columns: a flat top per pixel (runs of equal height merged)
// and sides down to lower neighbours. Only the pixels in `member` (all if
// NULL); where a neighbour isn't a member, the sides go `thickness` down
// (ramps are bridges, not walls down to the floor), or to 0 if that is 0.
static void BuildColumns(const float h[TH][TW], const u8 member[TH][TW], float thickness)
{
    int x, y, x0;

    for (y = 0; y < TH; y++)
    {
        for (x = 0; x < TW;)
        {
            float top = h[y][x];
            if (member && !member[y][x])
            {
                x++;
                continue;
            }
            x0 = x;
            while (x < TW && h[y][x] == top && (!member || member[y][x]))
                x++;
            {
                const float c[4][3] = {{x0, y + 1, top}, {x, y + 1, top}, {x, y, top}, {x0, y, top}};
                const float t[4][2] = {{x0, y + 1}, {x, y + 1}, {x, y}, {x0, y}};
                Quad(c, t, 1.0f);
            }
        }
    }
    // Sides: between each pixel and its right and lower neighbours, facing
    // the lower one.
    for (y = 0; y < TH; y++)
        for (x = 0; x < TW; x++)
        {
            int in = !member || member[y][x], d;
            for (d = 0; d < 4; d++)
            {
                static const int dx[4] = {1, -1, 0, 0}, dy[4] = {0, 0, 1, -1};
                int nx = x + dx[d], ny = y + dy[d];
                int nin = nx >= 0 && ny >= 0 && nx < TW && ny < TH && (!member || member[ny][nx]);
                float top = h[y][x], low;
                float tu = x + 0.5f, tv = y + 0.5f;
                const float t[4][2] = {{tu, tv}, {tu, tv}, {tu, tv}, {tu, tv}};
                float c[4][3];

                if (!in)
                    break;
                low = nin ? HeightAt(h, nx, ny, 0) : (thickness > 0 ? top - thickness : 0);
                if (low >= top - 0.01f)
                    continue;
                switch (d)
                {
                case 0:  // right edge, facing right
                    c[0][0] = c[1][0] = c[2][0] = c[3][0] = x + 1;
                    c[0][1] = y + 1, c[1][1] = y, c[2][1] = y, c[3][1] = y + 1;
                    c[0][2] = low, c[1][2] = low, c[2][2] = top, c[3][2] = top;
                    Quad(c, t, SHADE_RIGHT);
                    break;
                case 1:  // left edge
                    c[0][0] = c[1][0] = c[2][0] = c[3][0] = x;
                    c[0][1] = y, c[1][1] = y + 1, c[2][1] = y + 1, c[3][1] = y;
                    c[0][2] = low, c[1][2] = low, c[2][2] = top, c[3][2] = top;
                    Quad(c, t, SHADE_LEFT);
                    break;
                case 2:  // lower edge (down the table), facing the player
                    c[0][1] = c[1][1] = c[2][1] = c[3][1] = y + 1;
                    c[0][0] = x, c[1][0] = x + 1, c[2][0] = x + 1, c[3][0] = x;
                    c[0][2] = low, c[1][2] = low, c[2][2] = top, c[3][2] = top;
                    Quad(c, t, SHADE_FRONT);
                    break;
                case 3:  // upper edge
                    c[0][1] = c[1][1] = c[2][1] = c[3][1] = y;
                    c[0][0] = x + 1, c[1][0] = x, c[2][0] = x, c[3][0] = x + 1;
                    c[0][2] = low, c[1][2] = low, c[2][2] = top, c[3][2] = top;
                    Quad(c, t, SHADE_BACK);
                    break;
                }
            }
        }
}

// Around the table: its rim carried on outwards (the edge pixels of the
// art, stretched), so a tilted view never looks past the table into black.
#define RIM_OUT 192.0f
static void BuildRim(void)
{
    float h = sShape->floorH[0][0];
    const float t[4][2] = {{0, 0}, {0, 0}, {0, 0}, {0, 0}};
    float c[4][3];
    int i;
    // left, right, top, bottom strips; texture taken from the nearest edge
    static const float r[4][4] = {
        {-RIM_OUT, -RIM_OUT, 0, TH + RIM_OUT}, {TW, -RIM_OUT, TW + RIM_OUT, TH + RIM_OUT},
        {0, -RIM_OUT, TW, 0}, {0, TH, TW, TH + RIM_OUT},
    };
    (void)t;
    for (i = 0; i < 4; i++)
    {
        float x0 = r[i][0], y0 = r[i][1], x1 = r[i][2], y1 = r[i][3];
        float u0 = x0 < 0 ? 0.5f : x0 >= TW ? TW - 0.5f : x0, u1 = x1 <= 0 ? 0.5f : x1 > TW ? TW - 0.5f : x1;
        float v0 = y0 < 0 ? 0.5f : y0 >= TH ? TH - 0.5f : y0, v1 = y1 <= 0 ? 0.5f : y1 > TH ? TH - 0.5f : y1;
        const float tt[4][2] = {{u0, v1}, {u1, v1}, {u1, v0}, {u0, v0}};
        c[0][0] = x0, c[0][1] = y1, c[1][0] = x1, c[1][1] = y1, c[2][0] = x1, c[2][1] = y0, c[3][0] = x0, c[3][1] = y0;
        c[0][2] = c[1][2] = c[2][2] = c[3][2] = h;
        Quad(c, tt, 1.0f);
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
    static u8 rampMember[TH][TW];
    const struct PortTableShape *s = sShape = PortBuildTableShape();
    Uint64 t0 = SDL_GetPerformanceCounter();
    int x, y, d, total = 0;

    for (y = 0; y < TH; y++)
        for (x = 0; x < TW; x++)
            rampMember[y][x] = s->ramp[y][x] != 0;
    for (d = 0; d < NUM_DECKS; d++)
    {
        sVertCount = 0;
        switch (d)
        {
        case DECK_FLOOR:
            BuildColumns(s->floorH, NULL, 0);
            break;
        case DECK_RAMP:
            // the ramp itself as bridges 3 px thick, the rest of BG2 a sheet just on the floor
            BuildColumns(s->rampH, rampMember, 3);
            for (y = 0; y < TH; y++)
                for (x = 0; x < TW; x++)
                    rampMember[y][x] = !rampMember[y][x];
            BuildColumns(s->rampH, rampMember, 0.25f);
            break;
        case DECK_CAP:
            BuildColumns(s->capH, NULL, 0);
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
    p_glGenTextures(NUM_TEX + 1, sTex);
    p_glGenBuffers(1, &sOverlayBuffer);
    p_glGenBuffers(1, &sSpriteBuffer);
    for (i = 0; i <= NUM_TEX; i++)
    {
        p_glBindTexture(GL_TEXTURE_2D, sTex[i]);
        p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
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
#define TILT_DEG 30.0f
#define FOV_DEG 34.0f
#define WIDTH_MARGIN 1.03f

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

// The table's sprites: each a flat picture lying on the surface of its
// layer at its middle (the ball, priority 3 on the floor, rolls under a
// ramp; priority 2 on a ramp, on it; Pokémon on a raised spot stand on it).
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
            h += 0.75f;
            {
                struct Vertex *v = &verts[total];
                float px[6] = {x0, x1, x1, x0, x1, x0}, py[6] = {y1, y1, y0, y1, y0, y0};
                int k;
                for (k = 0; k < 6; k++)
                {
                    v[k].x = px[k], v[k].y = -py[k], v[k].z = h;
                    v[k].u = px[k] / TW, v[k].v = py[k] / TH, v[k].shade = 1;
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
