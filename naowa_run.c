/* =====================================================================
 *  naowa_run.c  --  "奶娃跑酷" Naowa Run
 *  A cute subway-surfers style endless runner starring the evolved milk baby
 *  (yellow, big-eyed, horned, drooling) with BOOST / FLY / SHIELD power-ups.
 *  Rendered as 120x72 pixel art inside a plain Win32 / POSIX terminal.
 *
 *  Build (MSVC):   build.bat
 *  Build (gcc):    gcc -O2 -o naowa.exe naowa_run.c -lm
 *
 *  Run:            naowa.exe              play
 *                  naowa.exe --demo       watch the bot play
 *                  naowa.exe --shots out  dump 3 screenshot .bmp files
 *                  naowa.exe --check      validate sprite data
 *
 *  Controls:  <- ->  /  A D      change lane
 *             UP / W / SPACE     jump  (clear milk cartons)
 *             DOWN / S           slide (pass under candy gates)
 *             P pause   R restart   Q quit
 * ===================================================================== */

#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#ifdef _WIN32
#  define WIN32_LEAN_AND_MEAN
#  include <windows.h>
#  include <conio.h>
#else
#  include <termios.h>
#  include <unistd.h>
#  include <fcntl.h>
#  include <sys/select.h>
#endif

/* TinyCC on Windows links msvcrt, which lacks the float-suffixed math names */
#ifdef __TINYC__
#  define floorf floor
#  define ceilf  ceil
#  define sqrtf  sqrt
#  define fmodf  fmod
#  define sinf   sin
#  define cosf   cos
#  define fabsf  fabs
#endif

/* ---------------------------------------------------------------- *
 *  screen geometry  (pixel canvas -> terminal cells: 1 cell = 2 px)
 * ---------------------------------------------------------------- */
#define PX_W 120
#define PX_H 72
#define CELL_H (PX_H / 2)

#define HORIZON_Y 18.0f   /* row where the road vanishes        */
#define FLOOR_Y   72.0f   /* bottom edge of the canvas          */
#define CX        60.0f   /* horizontal center                  */
#define ROAD_HW   39.0f   /* road half width at the bottom      */

#define MAX_OBJ   64
#define MAX_PART  160

/* ---------------------------------------------------------------- *
 *  palette  (kept in enum order, PAL[] mirrors it 1:1)
 * ---------------------------------------------------------------- */
enum {
    C_NONE = 0, C_OUT, C_GREEN, C_GREEND, C_WHITE, C_BLACK, C_BLUSH,
    C_MILK, C_MILKD, C_STRAW, C_TEA, C_PEARL, C_PINK, C_PINKD, C_BLUE,
    C_GOLD, C_GOLDD, C_CREAM, C_GRAY, C_RED, C_ROADC, C_ROADD, C_GRASSC,
    C_GRASSD, C_UIBG, C_UIFG, C_UIACC, C_UIWARN, C_SHADOW,
    C_YELLOW, C_YELLOWD, C_YELLOWL, C_HORN, C_IRIS, C_DROOL,
    C_BOOST, C_BOOSTD, C_WING, C_WINGD, C_SHINE,
    C_SKY0, C_SKY1, C_SKY2, C_SKY3, C_SKY4, C_SKY5, C_SKY6, C_SKY7,
    C_HAZE1, C_HAZE2, C_HAZE3,
    C_DK0, C_DK1, C_DK2, C_DK3, C_TEADK, C_CHOC, C_PLUM, C_AMBER,
    C_SAND, C_GRASS2, C_ROSE,
    /* --- obstacle materials ----------------------------------------
     * The obstacles stay darker than the road so they read as danger,
     * but each material now has a real 4-stop ramp (shadow / body /
     * lit / rim) and a saturated hue, so a box does not collapse into
     * a black blob.  These are what the renderer multiplies together. */
    C_NAVY0, C_NAVY1, C_NAVY2, C_NAVY3,          /* milk-carton pack   */
    C_CARM0, C_CARM1, C_CARM2,                   /* boba tea / caramel */
    C_LIDW,                                      /* cream lid highlight */
    C_INK,                                       /* contour ink        */
    C_NPAL
};

static const unsigned char PAL[C_NPAL][3] = {
    {  0,   0,   0},  /* NONE   */
    { 43,  43,  54},  /* OUT    */
    {126, 211,  92},  /* GREEN  */
    { 74, 160,  58},  /* GREEND */
    {255, 255, 255},  /* WHITE  */
    { 30,  30,  38},  /* BLACK  */
    {255, 158, 176},  /* BLUSH  */
    {255, 251, 240},  /* MILK   */
    {224, 208, 180},  /* MILKD  */
    {240, 110, 130},  /* STRAW  */
    {192, 138,  90},  /* TEA    */
    { 58,  42,  34},  /* PEARL  */
    {255, 194, 209},  /* PINK   */
    {224, 122, 152},  /* PINKD  */
    {111, 182, 232},  /* BLUE   */
    {255, 206,  79},  /* GOLD   */
    {217, 154,  43},  /* GOLDD  */
    {251, 246, 217},  /* CREAM  */
    {154, 161, 174},  /* GRAY   */
    {232,  87,  76},  /* RED    */
    {240, 220, 192},  /* ROADC  */
    {216, 190, 158},  /* ROADD  */
    {182, 232, 176},  /* GRASSC */
    {144, 206, 138},  /* GRASSD */
    { 35,  39,  51},  /* UIBG   */
    {255, 255, 255},  /* UIFG   */
    {255, 206,  79},  /* UIACC  */
    {255, 120, 120},  /* UIWARN */
    {198, 166, 130},  /* SHADOW */
    {255, 214,  74},  /* YELLOW */
    {226, 156,  42},  /* YELLOWD */
    {255, 242, 158},  /* YELLOWL */
    {247, 126,  38},  /* HORN   */
    { 88, 194, 120},  /* IRIS   */
    {176, 231, 246},  /* DROOL  */
    { 88, 230, 240},  /* BOOST  */
    { 32, 150, 194},  /* BOOSTD */
    {208, 180, 250},  /* WING   */
    {150, 110, 214},  /* WINGD  */
    {255, 255, 255},  /* SHINE  */
    {147, 215, 247},  /* SKY0   */
    {168, 224, 249},  /* SKY1   */
    {186, 232, 250},  /* SKY2   */
    {205, 239, 250},  /* SKY3   */
    {224, 245, 246},  /* SKY4   */
    {241, 249, 238},  /* SKY5   */
    {252, 249, 233},  /* SKY6   */
    {255, 246, 226},  /* SKY7   */
    {244, 231, 206},  /* HAZE1  */
    {248, 239, 219},  /* HAZE2  */
    {252, 244, 228},  /* HAZE3  */
    { 18,  24,  42},  /* DK0    */
    { 40,  52,  86},  /* DK1    */
    { 74,  94, 140},  /* DK2    */
    { 176, 198, 236}, /* DK3    */
    { 52,  30,  18},  /* TEADK  */
    { 84,  50,  36},  /* CHOC   */
    { 92,  46,  80},  /* PLUM   */
    { 206, 134,  56}, /* AMBER  */
    {226, 196, 154},  /* SAND   */
    {128, 197, 126},  /* GRASS2 */
    {228, 108, 112},  /* ROSE   */
    /* obstacle material ramps (shadow / body / lit / rim) */
    { 18,  24,  42},  /* NAVY0  */
    { 42,  54,  90},  /* NAVY1  */
    { 78,  98, 146},  /* NAVY2  */
    {182, 204, 240},  /* NAVY3  */
    { 46,  24,  14},  /* CARM0  */
    {112,  62,  30},  /* CARM1  */
    {198, 126,  58},  /* CARM2  */
    {255, 251, 234},  /* LIDW   */
    { 10,  12,  18}   /* INK    */
};

static unsigned char xtab[C_NPAL];   /* palette index -> xterm-256 */

#ifdef _WIN32
static int g_truecolor = 1;
#else
static int g_truecolor = 0;
#endif

/* the 240 usable colours of a 256-colour terminal (16..255) */
static unsigned char XTERM[256][3];
/* perceptual lookup: dark materials differ by only a few levels of 8-bit
 * red/green/blue, so matching in a sqrt-compressed space keeps the four
 * tones of an obstacle apart instead of collapsing them onto one entry. */
static unsigned char PTONE[256];

static void initXterm(void)
{
    int i;
    for (i = 0; i < 256; i++)
        PTONE[i] = (unsigned char)(sqrt((double)i / 255.0) * 255.0 + 0.5);
    for (i = 0; i < 216; i++) {
        int r = i / 36, g = (i % 36) / 6, b = i % 6;
        int lv[6] = { 0, 95, 135, 175, 215, 255 };
        XTERM[16 + i][0] = (unsigned char)lv[r];
        XTERM[16 + i][1] = (unsigned char)lv[g];
        XTERM[16 + i][2] = (unsigned char)lv[b];
    }
    for (i = 0; i < 24; i++) {
        int v = 8 + i * 10;
        XTERM[232 + i][0] = XTERM[232 + i][1] = XTERM[232 + i][2] = (unsigned char)v;
    }
    for (i = 0; i < 16; i++) {
        XTERM[i][0] = XTERM[i][1] = XTERM[i][2] = 0;   /* unusable / theme dependent */
    }
}

static int rgb2xterm(int r, int g, int b)
{
    int i, best = 16, bd = 1 << 30;
    int pr = PTONE[r & 255], pg = PTONE[g & 255], pb = PTONE[b & 255];
    for (i = 16; i < 256; i++) {
        int dr = PTONE[XTERM[i][0]] - pr;
        int dg = PTONE[XTERM[i][1]] - pg;
        int db = PTONE[XTERM[i][2]] - pb;
        int d = dr * dr * 3 + dg * dg * 4 + db * db * 2;
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}

static void buildColorTables(void)
{
    int i;
    initXterm();
    for (i = 0; i < C_NPAL; i++)
        xtab[i] = (unsigned char)rgb2xterm(PAL[i][0], PAL[i][1], PAL[i][2]);
}

/* ---------------------------------------------------------------- *
 *  colour helpers  (float 0..1, sRGB-ish)
 * ---------------------------------------------------------------- */
typedef struct { float r, g, b; } RGB;

static RGB c3(int i)
{
    RGB c;
    c.r = (float)PAL[i][0] / 255.0f;
    c.g = (float)PAL[i][1] / 255.0f;
    c.b = (float)PAL[i][2] / 255.0f;
    return c;
}
static RGB cF(float r, float g, float b)
{
    RGB c;
    c.r = r; c.g = g; c.b = b;
    return c;
}
static RGB cmix(RGB a, RGB b, float t)
{
    RGB c;
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    c.r = a.r + (b.r - a.r) * t;
    c.g = a.g + (b.g - a.g) * t;
    c.b = a.b + (b.b - a.b) * t;
    return c;
}
static RGB cmul(RGB a, float k)
{
    RGB c;
    c.r = a.r * k; c.g = a.g * k; c.b = a.b * k;
    if (c.r > 1.0f) c.r = 1.0f;
    if (c.g > 1.0f) c.g = 1.0f;
    if (c.b > 1.0f) c.b = 1.0f;
    if (c.r < 0.0f) c.r = 0.0f;
    if (c.g < 0.0f) c.g = 0.0f;
    if (c.b < 0.0f) c.b = 0.0f;
    return c;
}
static RGB clight(RGB a, float k) { return cmix(a, cF(1.0f, 1.0f, 1.0f), k); }
static RGB cdark(RGB a, float k)  { return cmix(a, cF(0.06f, 0.05f, 0.09f), k); }

/* ---------------------------------------------------------------- *
 *  supersampled framebuffer
 *  everything is drawn at SS x SS per logical pixel and box-filtered
 *  down afterwards, which is where the smooth (non-pixel) edge comes
 *  from -- no hard staircase, no palette banding.
 * ---------------------------------------------------------------- */
#define SS  3
#define FBW (PX_W * SS)
#define FBH (PX_H * SS)

static unsigned char fbr[FBH][FBW][3];
static unsigned char pxr[PX_H][PX_W][3];

static unsigned char clamp255(float v)
{
    if (v <= 0.0f) return 0;
    if (v >= 255.0f) return 255;
    return (unsigned char)(v + 0.5f);
}
static void setSS(int x, int y, RGB c)
{
    unsigned char *p;
    if ((unsigned)x >= (unsigned)FBW || (unsigned)y >= (unsigned)FBH) return;
    p = fbr[y][x];
    p[0] = clamp255(c.r * 255.0f);
    p[1] = clamp255(c.g * 255.0f);
    p[2] = clamp255(c.b * 255.0f);
}
static void putSS(int x, int y, RGB c, float a)
{
    unsigned char *p;
    float ia;
    if ((unsigned)x >= (unsigned)FBW || (unsigned)y >= (unsigned)FBH) return;
    if (a <= 0.0f) return;
    if (a > 1.0f) a = 1.0f;
    ia = 1.0f - a;
    p = fbr[y][x];
    p[0] = clamp255(p[0] * ia + c.r * 255.0f * a);
    p[1] = clamp255(p[1] * ia + c.g * 255.0f * a);
    p[2] = clamp255(p[2] * ia + c.b * 255.0f * a);
}
static void addSS(int x, int y, RGB c, float a)
{
    unsigned char *p;
    if ((unsigned)x >= (unsigned)FBW || (unsigned)y >= (unsigned)FBH) return;
    if (a <= 0.0f) return;
    p = fbr[y][x];
    p[0] = clamp255(p[0] + c.r * 255.0f * a);
    p[1] = clamp255(p[1] + c.g * 255.0f * a);
    p[2] = clamp255(p[2] + c.b * 255.0f * a);
}
static void mulSS(int x, int y, float k)
{
    unsigned char *p;
    if ((unsigned)x >= (unsigned)FBW || (unsigned)y >= (unsigned)FBH) return;
    p = fbr[y][x];
    p[0] = clamp255(p[0] * k);
    p[1] = clamp255(p[1] * k);
    p[2] = clamp255(p[2] * k);
}
static void downsample(void)
{
    int x, y, i, j;
    for (y = 0; y < PX_H; y++)
        for (x = 0; x < PX_W; x++) {
            int sr = 0, sg = 0, sb = 0;
            for (j = 0; j < SS; j++)
                for (i = 0; i < SS; i++) {
                    const unsigned char *p = fbr[y * SS + j][x * SS + i];
                    sr += p[0]; sg += p[1]; sb += p[2];
                }
            pxr[y][x][0] = (unsigned char)(sr / (SS * SS));
            pxr[y][x][1] = (unsigned char)(sg / (SS * SS));
            pxr[y][x][2] = (unsigned char)(sb / (SS * SS));
        }
}

/* ---------------------------------------------------------------- *
 *  lighting model: one soft key light from upper-left-front, plus
 *  fresnel rim light so silhouettes stay readable against the sky.
 * ---------------------------------------------------------------- */
#define LX (-0.42f)
#define LY (-0.56f)
#define LZ ( 0.72f)
#define HX (-0.226f)
#define HY (-0.302f)
#define HZ ( 0.926f)

/* solid ellipse, anti-aliased by the supersampler */
static void ellA(float cx, float cy, float rx, float ry, RGB c, float a)
{
    int y, x, iy0, iy1;
    if (rx <= 0.0f || ry <= 0.0f) return;
    iy0 = (int)floorf((cy - ry) * SS) - 1;
    iy1 = (int)ceilf((cy + ry) * SS) + 1;
    if (iy0 < 0) iy0 = 0;
    if (iy1 > FBH - 1) iy1 = FBH - 1;
    for (y = iy0; y <= iy1; y++) {
        float ly = (y + 0.5f) / SS;
        float dy = (ly - cy) / ry;
        float t = 1.0f - dy * dy;
        float l, r;
        if (t <= 0.0f) continue;
        t = sqrtf(t);
        l = cx - t * rx; r = cx + t * rx;
        for (x = (int)floorf(l * SS); x <= (int)ceilf(r * SS); x++)
            putSS(x, y, c, a);
    }
}

/* soft, feathered blob (clouds, blush, glows, drool) */
static void blobA(float cx, float cy, float rx, float ry, RGB c, float a, float soft)
{
    int y, x, iy0, iy1;
    if (rx <= 0.0f || ry <= 0.0f || soft <= 0.0f) return;
    iy0 = (int)floorf((cy - ry) * SS) - 1;
    iy1 = (int)ceilf((cy + ry) * SS) + 1;
    if (iy0 < 0) iy0 = 0;
    if (iy1 > FBH - 1) iy1 = FBH - 1;
    for (y = iy0; y <= iy1; y++) {
        float ly = (y + 0.5f) / SS;
        float dy = (ly - cy) / ry;
        for (x = (int)floorf((cx - rx) * SS) - 1; x <= (int)ceilf((cx + rx) * SS) + 1; x++) {
            float lx = (x + 0.5f) / SS;
            float dx = (lx - cx) / rx;
            float d = sqrtf(dx * dx + dy * dy);
            float f;
            if (d >= 1.0f) continue;
            f = (1.0f - d) / soft;
            if (f > 1.0f) f = 1.0f;
            f = f * f * (3.0f - 2.0f * f);
            putSS(x, y, c, a * f);
        }
    }
}

/* convex polygon with a vertical gradient */
static void polyG(const float *vx, const float *vy, int n, RGB top, RGB bot, float a)
{
    int i, y, iy0, iy1;
    float miny = 1e9f, maxy = -1e9f;
    if (n < 3) return;
    for (i = 0; i < n; i++) {
        if (vy[i] < miny) miny = vy[i];
        if (vy[i] > maxy) maxy = vy[i];
    }
    if (maxy - miny < 0.0001f) return;
    iy0 = (int)floorf(miny * SS);
    iy1 = (int)ceilf(maxy * SS);
    if (iy0 < 0) iy0 = 0;
    if (iy1 > FBH - 1) iy1 = FBH - 1;
    for (y = iy0; y <= iy1; y++) {
        float ly = (y + 0.5f) / SS;
        float xl = 1e9f, xr = -1e9f;
        float t;
        RGB c;
        for (i = 0; i < n; i++) {
            int j = (i + 1) % n;
            float y0 = vy[i], y1 = vy[j];
            if ((ly >= y0 && ly < y1) || (ly >= y1 && ly < y0)) {
                float xx = vx[i] + (vx[j] - vx[i]) * (ly - y0) / (y1 - y0);
                if (xx < xl) xl = xx;
                if (xx > xr) xr = xx;
            }
        }
        if (xl > xr) continue;
        t = (ly - miny) / (maxy - miny);
        c = cmix(top, bot, t);
        for (i = (int)floorf(xl * SS); i <= (int)ceilf(xr * SS); i++)
            putSS(i, y, c, a);
    }
}

/* shaded sphere / squashed sphere */
static void ballS(float cx, float cy, float rx, float ry, RGB base, float gloss)
{
    int y, x, iy0, iy1;
    if (rx <= 0.0f || ry <= 0.0f) return;
    iy0 = (int)floorf((cy - ry) * SS) - 1;
    iy1 = (int)ceilf((cy + ry) * SS) + 1;
    if (iy0 < 0) iy0 = 0;
    if (iy1 > FBH - 1) iy1 = FBH - 1;
    for (y = iy0; y <= iy1; y++) {
        float ly = (y + 0.5f) / SS;
        float ny = (ly - cy) / ry;
        for (x = (int)floorf((cx - rx) * SS) - 1; x <= (int)ceilf((cx + rx) * SS) + 1; x++) {
            float lx = (x + 0.5f) / SS;
            float nx = (lx - cx) / rx;
            float d2 = nx * nx + ny * ny;
            float nz, diff, k, sd, sp, fres;
            RGB c;
            if (d2 > 1.0f) continue;
            nz = sqrtf(1.0f - d2);
            diff = nx * LX + ny * LY + nz * LZ;
            k = 0.30f + 0.86f * diff;
            if (k < 0.14f) k = 0.14f;
            c = cmul(base, k);
            sd = nx * HX + ny * HY + nz * HZ;
            if (sd > 0.0f) {
                sp = sd * sd; sp *= sp; sp *= sp;
                c = clight(c, sp * gloss);
            }
            fres = 1.0f - nz;
            fres *= fres; fres *= fres;
            c = clight(c, fres * 0.30f);
            setSS(x, y, c);
        }
    }
}

/* vertical cylinder with a horizontal light ramp + vertical falloff */
static void cylS(float cx, float y0, float y1, float rx, RGB base, float gloss)
{
    int y, x, iy0, iy1;
    if (rx <= 0.0f || y1 <= y0) return;
    iy0 = (int)floorf(y0 * SS);
    iy1 = (int)ceilf(y1 * SS);
    if (iy0 < 0) iy0 = 0;
    if (iy1 > FBH - 1) iy1 = FBH - 1;
    for (y = iy0; y <= iy1; y++) {
        float ly = (y + 0.5f) / SS;
        float vt;
        if (ly < y0 || ly > y1) continue;
        vt = (ly - y0) / (y1 - y0);
        for (x = (int)floorf((cx - rx) * SS) - 1; x <= (int)ceilf((cx + rx) * SS) + 1; x++) {
            float lx = (x + 0.5f) / SS;
            float nx = (lx - cx) / rx;
            float nz, diff, k, sd, sp, fres;
            RGB c;
            if (nx < -1.0f || nx > 1.0f) continue;
            nz = sqrtf(1.0f - nx * nx);
            diff = nx * LX + nz * LZ;
            k = 0.32f + 0.84f * diff;
            if (k < 0.16f) k = 0.16f;
            k *= 1.0f - 0.16f * vt;
            c = cmul(base, k);
            sd = nx * HX + nz * HZ;
            if (sd > 0.0f) {
                sp = sd * sd; sp *= sp; sp *= sp;
                c = clight(c, sp * gloss);
            }
            fres = 1.0f - nz;
            fres *= fres; fres *= fres;
            c = clight(c, fres * 0.22f);
            setSS(x, y, c);
        }
    }
}

/* contact shadow: multiplies the ground darker with a soft falloff */
static void shadowS(float cx, float cy, float rx, float ry, float strength)
{
    int y, x, iy0, iy1;
    if (rx <= 0.0f || ry <= 0.0f) return;
    if (cx != cx || cy != cy) return;                 /* NaN guard */
    if (cy - ry > FLOOR_Y + 6.0f) return;
    if (cy + ry < HORIZON_Y - 2.0f) return;          /* keep shadows on the ground */
    iy0 = (int)floorf((cy - ry) * SS);
    iy1 = (int)ceilf((cy + ry) * SS);
    if (iy0 < (int)(HORIZON_Y * SS)) iy0 = (int)(HORIZON_Y * SS);
    if (iy0 < 0) iy0 = 0;
    if (iy1 > FBH - 1) iy1 = FBH - 1;
    for (y = iy0; y <= iy1; y++) {
        float ly = (y + 0.5f) / SS;
        float dy = (ly - cy) / ry;
        for (x = (int)floorf((cx - rx) * SS); x <= (int)ceilf((cx + rx) * SS); x++) {
            float lx = (x + 0.5f) / SS;
            float dx = (lx - cx) / rx;
            float d2 = dx * dx + dy * dy;
            float f;
            if (d2 >= 1.0f) continue;
            f = 1.0f - d2;
            mulSS(x, y, 1.0f - strength * f * f);
        }
    }
}

/* additive glow */
static void glowS(float cx, float cy, float r, RGB c, float strength)
{
    int y, x, iy0, iy1;
    if (r <= 0.0f) return;
    iy0 = (int)floorf((cy - r) * SS);
    iy1 = (int)ceilf((cy + r) * SS);
    if (iy0 < 0) iy0 = 0;
    if (iy1 > FBH - 1) iy1 = FBH - 1;
    for (y = iy0; y <= iy1; y++) {
        float ly = (y + 0.5f) / SS;
        float dy = (ly - cy) / r;
        for (x = (int)floorf((cx - r) * SS); x <= (int)ceilf((cx + r) * SS); x++) {
            float lx = (x + 0.5f) / SS;
            float dx = (lx - cx) / r;
            float d2 = dx * dx + dy * dy;
            float f;
            if (d2 >= 1.0f) continue;
            f = 1.0f - d2;
            addSS(x, y, c, strength * f * f);
        }
    }
}

/* thick anti-aliased polyline -- contours, rim highlights, creases.
 * A contour is what keeps a 9-pixel-wide obstacle readable at speed:
 * it separates the dark shape from the road, the way ink does in a
 * drawing.  The same primitive doubles as a specular rim by feeding
 * it a bright colour at a low alpha. */
static void edgeS(const float *vx, const float *vy, int n, float w,
                  RGB c, float a, int closed)
{
    int i, segs;
    float hw = w * 0.5f;
    if (n < 2 || w <= 0.0f) return;
    segs = closed ? n : n - 1;
    for (i = 0; i < segs; i++) {
        int j = (i + 1) % n;
        float ax = vx[i], ay = vy[i], bx = vx[j], by = vy[j];
        float dx = bx - ax, dy = by - ay;
        float len2 = dx * dx + dy * dy;
        float minx = (ax < bx ? ax : bx) - hw - 0.5f;
        float maxx = (ax > bx ? ax : bx) + hw + 0.5f;
        float miny = (ay < by ? ay : by) - hw - 0.5f;
        float maxy = (ay > by ? ay : by) + hw + 0.5f;
        int x0, x1, y0, y1, x, y;
        if (len2 < 0.000001f) len2 = 0.000001f;
        x0 = (int)floorf(minx * SS); x1 = (int)ceilf(maxx * SS);
        y0 = (int)floorf(miny * SS); y1 = (int)ceilf(maxy * SS);
        if (x0 < 0) x0 = 0;
        if (y0 < 0) y0 = 0;
        if (x1 > FBW - 1) x1 = FBW - 1;
        if (y1 > FBH - 1) y1 = FBH - 1;
        for (y = y0; y <= y1; y++) {
            float py = (y + 0.5f) / SS;
            for (x = x0; x <= x1; x++) {
                float px = (x + 0.5f) / SS;
                float t = ((px - ax) * dx + (py - ay) * dy) / len2;
                float ex, ey, d, cov;
                if (t < 0.0f) t = 0.0f;
                if (t > 1.0f) t = 1.0f;
                ex = px - (ax + dx * t);
                ey = py - (ay + dy * t);
                d = sqrtf(ex * ex + ey * ey);
                cov = (hw - d) * SS + 0.5f;
                if (cov <= 0.0f) continue;
                if (cov > 1.0f) cov = 1.0f;
                putSS(x, y, c, a * cov);
            }
        }
    }
}

/* lit planar panel -- the workhorse for every flat face of a box.
 *   vertical ramp      : bright under the top edge, falling into shade
 *   horizontal falloff : the key light sits upper-left, so the far edge
 *                        of a face is always a step darker
 *   specular band      : a soft highlight across the middle (glossy pack)
 *   rim light          : thin bounce along the lit silhouette edge
 *   contact AO         : the bottom of the face sinks into shade
 * A single panel therefore carries six or seven distinct values, which
 * is what "colour depth" needs -- the old gradient had two.           */
static void panelS(const float *vx, const float *vy, int n, RGB base,
                   float kd, float specT, float specA, RGB rimC, float rimA)
{
    int i, y, iy0, iy1;
    float miny = 1e9f, maxy = -1e9f;
    if (n < 3) return;
    for (i = 0; i < n; i++) {
        if (vy[i] < miny) miny = vy[i];
        if (vy[i] > maxy) maxy = vy[i];
    }
    if (maxy - miny < 0.0001f) return;
    iy0 = (int)floorf(miny * SS);
    iy1 = (int)ceilf(maxy * SS);
    if (iy0 < 0) iy0 = 0;
    if (iy1 > FBH - 1) iy1 = FBH - 1;
    for (y = iy0; y <= iy1; y++) {
        float ly = (y + 0.5f) / SS;
        float xl = 1e9f, xr = -1e9f, t, w;
        for (i = 0; i < n; i++) {
            int j = (i + 1) % n;
            float y0 = vy[i], y1 = vy[j];
            if ((ly >= y0 && ly < y1) || (ly >= y1 && ly < y0)) {
                float xx = vx[i] + (vx[j] - vx[i]) * (ly - y0) / (y1 - y0);
                if (xx < xl) xl = xx;
                if (xx > xr) xr = xx;
            }
        }
        if (xl > xr) continue;
        t = (ly - miny) / (maxy - miny);
        w = xr - xl;
        if (w < 0.01f) w = 0.01f;
        for (i = (int)floorf(xl * SS); i <= (int)ceilf(xr * SS); i++) {
            float lx = (i + 0.5f) / SS;
            float u = (lx - xl) / w;
            float k, sp, rim, ao;
            RGB c;
            if (u < 0.0f) u = 0.0f;
            if (u > 1.0f) u = 1.0f;
            k = 1.24f - 0.66f * t + 0.12f * (1.0f - t) * (1.0f - t);
            k *= 0.78f + 0.36f * (1.0f - u) * (1.0f - u);
            ao = 1.0f;
            if (t > 0.78f) ao = 1.0f - (t - 0.78f) * 0.85f;
            c = cmul(base, kd * k * ao);
            if (specA > 0.0f) {
                float d = (t - specT) / 0.20f;
                sp = 1.0f / (1.0f + d * d);
                sp *= sp; sp *= sp;
                c = clight(c, sp * specA);
            }
            if (rimA > 0.0f) {
                rim = 1.0f - u / 0.17f;
                if (rim > 0.0f) {
                    rim = rim * rim * (1.0f - 0.45f * t);
                    c = cmix(c, rimC, rim * rimA);
                }
            }
            setSS(i, y, c);
        }
    }
}

/* rich cylinder: key lobe from the upper left, a weaker cool bounce
 * from the right, two specular streaks, silhouette rim and a foot
 * that darkens into its own contact shadow. */
static void cylR(float cx, float y0, float y1, float rx, RGB base,
                 float gloss, RGB rimC, float rimA)
{
    int y, x, iy0, iy1;
    if (rx <= 0.0f || y1 <= y0) return;
    iy0 = (int)floorf(y0 * SS);
    iy1 = (int)ceilf(y1 * SS);
    if (iy0 < 0) iy0 = 0;
    if (iy1 > FBH - 1) iy1 = FBH - 1;
    for (y = iy0; y <= iy1; y++) {
        float ly = (y + 0.5f) / SS;
        float vt, vk;
        if (ly < y0 || ly > y1) continue;
        vt = (ly - y0) / (y1 - y0);
        vk = 1.10f - 0.22f * vt - 0.16f * vt * vt;
        for (x = (int)floorf((cx - rx) * SS) - 1; x <= (int)ceilf((cx + rx) * SS) + 1; x++) {
            float lx = (x + 0.5f) / SS;
            float nx = (lx - cx) / rx;
            float nz, diff, k, sd, sp, sp2, fres;
            RGB c;
            if (nx < -1.0f || nx > 1.0f) continue;
            nz = sqrtf(1.0f - nx * nx);
            diff = nx * LX + nz * LZ;
            k = 0.34f + 0.84f * diff;
            if (k < 0.17f) k = 0.17f;
            /* cool bounce off the right shoulder */
            if (nx > 0.35f) k += (nx - 0.35f) * 0.30f;
            c = cmul(base, k * vk);
            sd = nx * HX + nz * HZ;
            if (sd > 0.0f) {
                sp = sd * sd; sp *= sp; sp *= sp;
                c = clight(c, sp * gloss);
            }
            sp2 = nx + 0.72f;
            sp2 = 1.0f / (1.0f + sp2 * sp2 * 26.0f);
            c = clight(c, sp2 * 0.30f);
            fres = 1.0f - nz;
            fres *= fres; fres *= fres;
            c = cmix(c, rimC, fres * rimA);
            setSS(x, y, c);
        }
    }
}

/* elliptical ring (coin embossing, rim highlights) */
static void ringS(float cx, float cy, float rx, float ry, float w, RGB c, float a)
{
    int y, x, iy0, iy1;
    if (rx <= 0.0f || ry <= 0.0f) return;
    iy0 = (int)floorf((cy - ry) * SS);
    iy1 = (int)ceilf((cy + ry) * SS);
    if (iy0 < 0) iy0 = 0;
    if (iy1 > FBH - 1) iy1 = FBH - 1;
    for (y = iy0; y <= iy1; y++) {
        float ly = (y + 0.5f) / SS;
        float dy = (ly - cy) / ry;
        for (x = (int)floorf((cx - rx) * SS); x <= (int)ceilf((cx + rx) * SS); x++) {
            float lx = (x + 0.5f) / SS;
            float dx = (lx - cx) / rx;
            float d = sqrtf(dx * dx + dy * dy);
            float e = fabsf(d - 1.0f) * (rx < ry ? rx : ry);
            if (e > w) continue;
            putSS(x, y, c, a * (1.0f - e / w));
        }
    }
}


/* ---------------------------------------------------------------- *
 *  terminal / platform layer
 * ---------------------------------------------------------------- */
static int g_rawmode = 0;

#ifdef _WIN32
static void sleepMs(int ms) { Sleep((DWORD)ms); }
static double nowSec(void)
{
    static LARGE_INTEGER freq;
    static int init = 0;
    LARGE_INTEGER c;
    if (!init) { QueryPerformanceFrequency(&freq); init = 1; }
    QueryPerformanceCounter(&c);
    return (double)c.QuadPart / (double)freq.QuadPart;
}
static void consoleOn(void)
{
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD m = 0;
    SetConsoleOutputCP(65001);
    if (GetConsoleMode(h, &m)) SetConsoleMode(h, m | 0x0004 /*VT processing*/);
    h = GetStdHandle(STD_INPUT_HANDLE);
    if (GetConsoleMode(h, &m))
        SetConsoleMode(h, (m | 0x0080 /*EXTENDED_FLAGS*/) & ~0x0040 /*QUICK_EDIT*/);
    printf("\x1b[2J\x1b[?25l");
    fflush(stdout);
}
static void consoleOff(void)
{
    printf("\x1b[0m\x1b[?25h\n");
    fflush(stdout);
}
static int readKey(void)          /* 0 = none */
{
    int k;
    if (!_kbhit()) return 0;
    k = _getch();
    if (k == 0 || k == 224) {
        int k2 = _getch();
        switch (k2) {
        case 72: return 'w';
        case 80: return 's';
        case 75: return 'a';
        case 77: return 'd';
        default: return 0;
        }
    }
    return k;
}
static void fitConsole(int cols, int rows)
{
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    COORD b;
    SMALL_RECT w;
    CONSOLE_SCREEN_BUFFER_INFO info;
    if (!GetConsoleScreenBufferInfo(h, &info)) return;
    if (info.dwSize.X < cols + 2 || info.dwSize.Y < rows + 2) {
        printf("\n  [!] console is %dx%d, need at least %dx%d - resizing / please widen the window\n",
               info.dwSize.X, info.dwSize.Y, cols + 2, rows + 2);
        fflush(stdout);
        Sleep(1500);
    }
    b.X = (SHORT)(cols < 120 ? 120 : cols);
    b.Y = (SHORT)(rows + 60);
    w.Left = 0; w.Top = 0;
    w.Right = (SHORT)(cols - 1); w.Bottom = (SHORT)(rows - 1);
    SetConsoleScreenBufferSize(h, b);
    SetConsoleWindowInfo(h, TRUE, &w);
}
#else
static void sleepMs(int ms) { usleep(ms * 1000); }
static double nowSec(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec * 1e-9;
}
static struct termios g_old;
static void consoleOn(void)
{
    struct termios t;
    tcgetattr(0, &g_old);
    t = g_old;
    t.c_lflag &= ~(ICANON | ECHO);
    t.c_cc[VMIN] = 0;
    t.c_cc[VTIME] = 0;
    tcsetattr(0, TCSANOW, &t);
    g_rawmode = 1;
    printf("\x1b[2J\x1b[?25l");
    fflush(stdout);
}
static void consoleOff(void)
{
    if (g_rawmode) { tcsetattr(0, TCSANOW, &g_old); g_rawmode = 0; }
    printf("\x1b[0m\x1b[?25h\n");
    fflush(stdout);
}
static int readKey(void)
{
    fd_set fs;
    struct timeval tv;
    unsigned char c;
    FD_ZERO(&fs); FD_SET(0, &fs);
    tv.tv_sec = 0; tv.tv_usec = 0;
    if (select(1, &fs, NULL, NULL, &tv) <= 0) return 0;
    if (read(0, &c, 1) != 1) return 0;
    if (c == 27) return 27;
    if (c == ' ') return ' ';
    return (int)c;
}
static void fitConsole(int cols, int rows) { (void)cols; (void)rows; }
#endif

/* ---------------------------------------------------------------- *
 *  cell layer (terminal output) -- each cell holds two RGB samples
 *  and is printed as a half block, plus an optional text overlay.
 * ---------------------------------------------------------------- */
typedef struct {
    unsigned char ch;
    unsigned char fg[3];
    unsigned char bg[3];
} Cell;

static Cell cells[CELL_H][PX_W];

static void cellSetColors(Cell *c, int fg, int bg)
{
    c->fg[0] = PAL[fg][0]; c->fg[1] = PAL[fg][1]; c->fg[2] = PAL[fg][2];
    c->bg[0] = PAL[bg][0]; c->bg[1] = PAL[bg][1]; c->bg[2] = PAL[bg][2];
}
static void cellText(int x, int y, const char *s, int fg, int bg)
{
    int i;
    if (y < 0 || y >= CELL_H) return;
    for (i = 0; s[i]; i++) {
        int cx = x + i;
        if (cx < 0 || cx >= PX_W) continue;
        cells[y][cx].ch = (unsigned char)s[i];
        cellSetColors(&cells[y][cx], fg, bg);
    }
}
static void cellTextC(int y, const char *s, int fg, int bg)
{
    int x = (PX_W - (int)strlen(s)) / 2;
    cellText(x, y, s, fg, bg);
}
static void cellBox(int x, int y, int w, int h, int fg, int bg)
{
    int i, j;
    for (j = y; j < y + h; j++)
        for (i = x; i < x + w; i++) {
            if (j < 0 || j >= CELL_H || i < 0 || i >= PX_W) continue;
            cells[j][i].ch = ' ';
            cellSetColors(&cells[j][i], fg, bg);
        }
}

/* supersample -> logical pixels -> half-block cells */
static void rasterize(void)
{
    int cx, cy;
    downsample();
    for (cy = 0; cy < CELL_H; cy++)
        for (cx = 0; cx < PX_W; cx++) {
            Cell *c = &cells[cy][cx];
            c->ch = 0;
            c->fg[0] = pxr[cy * 2][cx][0];
            c->fg[1] = pxr[cy * 2][cx][1];
            c->fg[2] = pxr[cy * 2][cx][2];
            c->bg[0] = pxr[cy * 2 + 1][cx][0];
            c->bg[1] = pxr[cy * 2 + 1][cx][1];
            c->bg[2] = pxr[cy * 2 + 1][cx][2];
        }
}

static void present(void)
{
    static char buf[1200000];
    int n = 0, x, y;
    int cf[3], cb[3];
    cf[0] = cf[1] = cf[2] = -99;
    cb[0] = cb[1] = cb[2] = -99;
    for (y = 0; y < CELL_H; y++) {
        n += sprintf(buf + n, "\x1b[%d;1H", y + 1);
        for (x = 0; x < PX_W; x++) {
            const Cell *c = &cells[y][x];
            int change;
            if (g_truecolor) {
                change = (abs((int)c->fg[0] - cf[0]) > 1) || (abs((int)c->fg[1] - cf[1]) > 1) ||
                         (abs((int)c->fg[2] - cf[2]) > 1) || (abs((int)c->bg[0] - cb[0]) > 1) ||
                         (abs((int)c->bg[1] - cb[1]) > 1) || (abs((int)c->bg[2] - cb[2]) > 1);
                if (change) {
                    n += sprintf(buf + n, "\x1b[38;2;%d;%d;%d;48;2;%d;%d;%dm",
                                 c->fg[0], c->fg[1], c->fg[2],
                                 c->bg[0], c->bg[1], c->bg[2]);
                    cf[0] = c->fg[0]; cf[1] = c->fg[1]; cf[2] = c->fg[2];
                    cb[0] = c->bg[0]; cb[1] = c->bg[1]; cb[2] = c->bg[2];
                }
            } else {
                int fi = rgb2xterm(c->fg[0], c->fg[1], c->fg[2]);
                int bi = rgb2xterm(c->bg[0], c->bg[1], c->bg[2]);
                change = (fi != cf[0]) || (bi != cb[0]);
                if (change) {
                    n += sprintf(buf + n, "\x1b[38;5;%d;48;5;%dm", fi, bi);
                    cf[0] = fi; cb[0] = bi;
                }
            }
            if (c->ch) {
                buf[n++] = (char)c->ch;
            } else {
                buf[n++] = (char)0xE2;
                buf[n++] = (char)0x96;
                buf[n++] = (char)0x80;
            }
        }
    }
    buf[n] = 0;
    fwrite(buf, 1, (size_t)n, stdout);
    fflush(stdout);
}

/* ---------------------------------------------------------------- *
 *  BMP writer : exports the supersampled buffer (no blocky upscale)
 * ---------------------------------------------------------------- */
static void writeShot(const char *path, int scale)
{
    FILE *f;
    int W, H, x, y, c;
    int rowBytes, pad;
    unsigned char hdr[54];

    if (scale < 1) scale = 1;
    W = FBW * scale;
    H = FBH * scale;
    rowBytes = (W * 3 + 3) & ~3;
    pad = rowBytes - W * 3;
    memset(hdr, 0, 54);
    hdr[0] = 'B'; hdr[1] = 'M';
    *(int *)(hdr + 2) = 54 + rowBytes * H;
    *(int *)(hdr + 10) = 54;
    *(int *)(hdr + 14) = 40;
    *(int *)(hdr + 18) = W;
    *(int *)(hdr + 22) = H;
    *(short *)(hdr + 26) = 1;
    *(short *)(hdr + 28) = 24;
    *(int *)(hdr + 34) = rowBytes * H;
    f = fopen(path, "wb");
    if (!f) { printf("cannot write %s\n", path); return; }
    fwrite(hdr, 1, 54, f);
    for (y = H - 1; y >= 0; y--) {
        float sy = ((float)y + 0.5f) / (float)scale - 0.5f;
        int y0 = (int)floorf(sy), y1 = y0 + 1;
        float fy = sy - (float)y0;
        if (y0 < 0) { y0 = 0; y1 = 0; fy = 0.0f; }
        if (y1 > FBH - 1) y1 = FBH - 1;
        for (x = 0; x < W; x++) {
            float sx = ((float)x + 0.5f) / (float)scale - 0.5f;
            int x0 = (int)floorf(sx), x1 = x0 + 1;
            float fx = sx - (float)x0;
            unsigned char bgr[3];
            if (x0 < 0) { x0 = 0; x1 = 0; fx = 0.0f; }
            if (x1 > FBW - 1) x1 = FBW - 1;
            for (c = 0; c < 3; c++) {
                float v00 = fbr[y0][x0][c], v10 = fbr[y0][x1][c];
                float v01 = fbr[y1][x0][c], v11 = fbr[y1][x1][c];
                float top = v00 + (v10 - v00) * fx;
                float bot = v01 + (v11 - v01) * fx;
                float v = top + (bot - top) * fy;
                bgr[2 - c] = clamp255(v);
            }
            fwrite(bgr, 1, 3, f);
        }
        for (c = 0; c < pad; c++) fputc(0, f);
    }
    fclose(f);
    printf("shot -> %s  (%dx%d)\n", path, W, H);
}


/* ---------------------------------------------------------------- *
 *  game data
 * ---------------------------------------------------------------- */
enum { OB_CARTON = 0, OB_CUP, OB_GATE, OB_COIN, OB_SHIELD, OB_BOOST, OB_FLY };
enum { ST_TITLE = 0, ST_PLAY, ST_OVER, ST_PAUSE };

typedef struct {
    float d;        /* distance ahead of the player (0 = at feet)  */
    int   lane;
    int   type;
    int   alive;
    float ph;       /* bob phase for coins                          */
} Obj;

typedef struct {
    int   lane;
    float x;        /* smoothed screen x at the floor line          */
    float jumpY;    /* pixels above ground                          */
    float vy;
    float slide;    /* remaining slide time                         */
    float invuln;
    int   shield;
    int   lives;
    float boost;    /* remaining speed-boost time      */
    float fly;      /* remaining flight time           */
} Player;

typedef struct { float x, y, vx, vy, life, maxlife; int col; float sz; } Part;

typedef struct {
    Player p;
    Obj    obj[MAX_OBJ];
    Part   part[MAX_PART];
    float  dist;
    float  speed;
    int    score, coins, best;
    int    state;
    float  t;
    float  nextObstacle, nextCoin;
    float  flash;
    int    hitFx;
    float  hue;      /* rolling phase                                */
} Game;

static float rnd01(void) { return (float)(rand() % 10000) / 10000.0f; }
static float rndR(float a, float b) { return a + (b - a) * rnd01(); }

static float scaleAt(float d)
{
    if (d < 0) d = 0;
    return 1.0f / (1.0f + d * 0.45f);
}
static float yAt(float d)
{
    return HORIZON_Y + (FLOOR_Y - HORIZON_Y) * scaleAt(d);
}
static float halfWidthAt(float y)
{
    float t = (y - HORIZON_Y) / (FLOOR_Y - HORIZON_Y);
    if (t < 0) t = 0;
    return t * ROAD_HW;
}
static float laneXAt(float y, int lane)
{
    return CX + (lane - 1) * (2.0f * halfWidthAt(y) / 3.0f);
}

static void spawnParticles(Game *g, float x, float y, int n, int col, float spd)
{
    int i;
    for (i = 0; i < MAX_PART; i++) {
        Part *p = &g->part[i];
        if (p->life > 0) continue;
        p->x = x; p->y = y;
        p->vx = rndR(-spd, spd);
        p->vy = rndR(-spd, -spd * 0.2f);
        p->maxlife = p->life = rndR(0.25f, 0.6f);
        p->col = col;
        p->sz = rndR(1.0f, 2.4f);
        if (--n <= 0) break;
    }
}

static void clearObj(Obj *o) { o->alive = 0; }

static void spawnObject(Game *g, int type, int lane, float d)
{
    int i;
    for (i = 0; i < MAX_OBJ; i++) {
        if (!g->obj[i].alive) {
            g->obj[i].alive = 1;
            g->obj[i].type = type;
            g->obj[i].lane = lane;
            g->obj[i].d = d;
            g->obj[i].ph = rndR(0.0f, 6.28f);
            return;
        }
    }
}

static void gameReset(Game *g, int keepBest)
{
    int best = keepBest ? g->best : 0;
    memset(g, 0, sizeof(*g));
    g->best = best;
    g->state = ST_TITLE;
    g->speed = 9.0f;
    g->p.lane = 1;
    g->p.lives = 3;
    g->p.x = laneXAt(FLOOR_Y, 1);
    g->nextObstacle = 6.0f;
    g->nextCoin = 4.0f;
}

static int laneFreeAhead(Game *g, int lane, float from, float to)
{
    int i;
    for (i = 0; i < MAX_OBJ; i++) {
        Obj *o = &g->obj[i];
        if (!o->alive || o->type == OB_COIN || o->type == OB_SHIELD ||
            o->type == OB_BOOST || o->type == OB_FLY || o->lane != lane) continue;
        if (o->d > from && o->d < to) return 0;
    }
    return 1;
}

static void spawnWave(Game *g)
{
    int r = rand() % 100;
    int lanes[3] = { 0, 1, 2 };
    int b1, b2 = -1, types[2], freeLane = -1, i, j;

    /* shuffle */
    for (i = 0; i < 3; i++) { j = rand() % 3; { int t = lanes[i]; lanes[i] = lanes[j]; lanes[j] = t; } }

    if (r < 42) {            /* one obstacle  */
        b1 = lanes[0];
    } else if (r < 78) {     /* two obstacles */
        b1 = lanes[0]; b2 = lanes[1];
    } else {                 /* one wide gate */
        b1 = lanes[0]; b2 = -1;
    }

    types[0] = rand() % 3;
    types[1] = rand() % 3;

    spawnObject(g, types[0], b1, 15.0f);
    if (b2 >= 0) spawnObject(g, types[1], b2, 15.0f);

    for (i = 0; i < 3; i++)
        if (i != b1 && i != b2) freeLane = i;

    /* a little coin trail down the open lane */
    if (freeLane >= 0 && (rand() % 100) < 78) {
        int n = 3 + rand() % 4;
        for (i = 0; i < n; i++)
            spawnObject(g, OB_COIN, freeLane, 13.0f - i * 1.05f);
    }
    /* power ups: shield, nitro boost and milk wings */
    if (freeLane >= 0) {
        int roll = rand() % 100;
        int t = OB_SHIELD;
        if (roll >= 7 && roll < 16) t = OB_BOOST;
        else if (roll >= 16 && roll < 25) t = OB_FLY;
        if (roll < 25)
            spawnObject(g, t, freeLane, 9.0f);
    }
}

static void updateSpawn(Game *g)
{
    if (g->dist > g->nextObstacle) {
        float gap;
        spawnWave(g);
        /* keep the random term separate: some tiny C compilers mis-evaluate
           an inline function call inside a long float expression */
        gap = 5.5f + g->speed * 0.45f + rndR(0.0f, 1.8f);
        g->nextObstacle = g->dist + gap;
    }
    if (g->dist > g->nextCoin) {
        float gap = 5.0f + rndR(0.0f, 4.0f);
        g->nextCoin = g->dist + gap;
    }
}

static void addScore(Game *g, int v)
{
    g->score += v;
    if (g->score > g->best) g->best = g->score;
}

static void playerHit(Game *g)
{
    Player *p = &g->p;
    if (p->invuln > 0) return;
    spawnParticles(g, p->x, FLOOR_Y - 8 - p->jumpY, 14, C_PINKD, 90.0f);
    if (p->shield) {
        p->shield = 0;
        p->invuln = 1.0f;
        g->flash = 0.10f;
        return;
    }
    p->lives--;
    p->invuln = 1.4f;
    g->flash = 0.16f;
    g->hitFx = 1;
    if (p->lives <= 0) {
        g->state = ST_OVER;
        g->t = 0;
        {
            FILE *f = fopen("naowa_best.txt", "w");
            if (f) { fprintf(f, "%d\n", g->best); fclose(f); }
        }
    }
}

static void doJump(Game *g)
{
    Player *p = &g->p;
    if (p->jumpY > 0.5f) return;
    p->vy = 94.0f;
    p->slide = 0;
    spawnParticles(g, p->x, FLOOR_Y - 1, 5, C_MILKD, 40.0f);
}
static void doSlide(Game *g)
{
    Player *p = &g->p;
    if (p->jumpY > 0.5f) { p->vy = -260.0f; }   /* fast fall */
    p->slide = 0.42f;
    spawnParticles(g, p->x, FLOOR_Y - 2, 4, C_ROADD, 50.0f);
}

static void updatePlayer(Game *g, float dt)
{
    Player *p = &g->p;
    float target = laneXAt(FLOOR_Y, p->lane);
    p->x += (target - p->x) * fminf(1.0f, dt * 13.0f);
    if (p->boost > 0) p->boost -= dt;
    if (p->fly > 0) {
        p->fly -= dt;
        p->jumpY += (14.0f - p->jumpY) * fminf(1.0f, dt * 6.0f);
        p->vy = 0;
        if (p->fly <= 0) p->vy = -20.0f;   /* gentle landing */
    } else if (p->jumpY > 0 || p->vy > 0) {
        p->vy -= 340.0f * dt;
        p->jumpY += p->vy * dt;
        if (p->jumpY <= 0) { p->jumpY = 0; p->vy = 0; }
    }
    if (p->slide > 0) p->slide -= dt;
    if (p->invuln > 0) p->invuln -= dt;
}

static void updateCollision(Game *g)
{
    Player *p = &g->p;
    int i;
    for (i = 0; i < MAX_OBJ; i++) {
        Obj *o = &g->obj[i];
        float w;
        if (!o->alive) continue;
        w = (o->type == OB_GATE) ? 0.55f : 0.42f;
        if (o->d < -w || o->d > w) continue;
        if (o->type == OB_COIN) {
            if (o->lane == p->lane) {
                clearObj(o);
                g->coins++;
                addScore(g, 10);
                spawnParticles(g, p->x, FLOOR_Y - 12 - p->jumpY, 7, C_GOLD, 60.0f);
            }
            continue;
        }
        if (o->type == OB_SHIELD) {
            if (o->lane == p->lane) {
                clearObj(o);
                p->shield = 1;
                spawnParticles(g, p->x, FLOOR_Y - 14 - p->jumpY, 10, C_BLUE, 70.0f);
            }
            continue;
        }
        if (o->type == OB_BOOST) {
            if (o->lane == p->lane) {
                clearObj(o);
                p->boost = 5.0f;
                addScore(g, 25);
                spawnParticles(g, p->x, FLOOR_Y - 12 - p->jumpY, 14, C_BOOST, 95.0f);
            }
            continue;
        }
        if (o->type == OB_FLY) {
            if (o->lane == p->lane) {
                clearObj(o);
                p->fly = 6.0f;
                p->jumpY = 9.0f;
                p->vy = 0;
                addScore(g, 25);
                spawnParticles(g, p->x, FLOOR_Y - 14 - p->jumpY, 14, C_WING, 85.0f);
            }
            continue;
        }
        if (o->lane != p->lane) continue;
        if (p->fly > 0) continue;   /* milk wings float you over everything */

        if (o->type == OB_CARTON && p->jumpY > 7.0f) continue;   /* cleared   */
        if (o->type == OB_GATE && p->slide > 0) continue;        /* slid under */

        clearObj(o);
        playerHit(g);
        if (g->state != ST_PLAY) return;
    }
}

static void updateParticles(Game *g, float dt)
{
    int i;
    for (i = 0; i < MAX_PART; i++) {
        Part *p = &g->part[i];
        if (p->life <= 0) continue;
        p->life -= dt;
        p->x += p->vx * dt;
        p->y += p->vy * dt;
        p->vy += 260.0f * dt;
    }
}

static void gameUpdate(Game *g, float dt)
{
    int i;
    if (g->state != ST_PLAY) {
        g->t += dt;
        updateParticles(g, dt);
        return;
    }
    g->t += dt;
    if (g->flash > 0) g->flash -= dt;

    g->speed = 9.0f + fminf(13.0f, g->dist * 0.035f);
    if (g->p.boost > 0) g->speed += 9.0f;
    g->dist += g->speed * dt;
    addScore(g, (int)(g->speed * dt * (g->p.boost > 0 ? 9.0f : 6.0f)));

    if (g->p.boost > 0 && (rand() % 3) == 0)
        spawnParticles(g, g->p.x + rndR(-6.0f, 6.0f), FLOOR_Y - 4.0f, 1, C_BOOST, 30.0f);
    if (g->p.fly > 0 && (rand() % 2) == 0)
        spawnParticles(g, g->p.x + rndR(-8.0f, 8.0f), FLOOR_Y - 16.0f - g->p.jumpY * 0.3f,
                       1, C_WING, 35.0f);

    for (i = 0; i < MAX_OBJ; i++) {
        Obj *o = &g->obj[i];
        if (!o->alive) continue;
        o->d -= g->speed * dt;
        if (o->d < -2.5f) o->alive = 0;
    }
    updateSpawn(g);
    updatePlayer(g, dt);
    updateCollision(g);
    updateParticles(g, dt);
}

/* ---------------------------------------------------------------- *
 *  background : smooth sky gradient, soft volumetric clouds, hills
 * ---------------------------------------------------------------- */
static void drawSky(float t)
{
    int y, x, i;
    RGB sky[5];
    sky[0] = c3(C_SKY0);
    sky[1] = c3(C_SKY2);
    sky[2] = c3(C_SKY4);
    sky[3] = c3(C_SKY6);
    sky[4] = c3(C_SKY7);

    for (y = 0; y < FBH; y++) {
        float ly = (y + 0.5f) / SS;
        RGB c;
        if (ly < HORIZON_Y) {
            float v = ly / HORIZON_Y * 4.0f;
            i = (int)v;
            if (i > 3) i = 3;
            c = cmix(sky[i], sky[i + 1], v - (float)i);
        } else {
            float v = (ly - HORIZON_Y) / (PX_H - HORIZON_Y);
            c = cmix(c3(C_HAZE3), c3(C_GRASSC), 0.10f + 0.90f * v * v);
        }
        for (x = 0; x < FBW; x++) setSS(x, y, c);
    }

    /* sun: wide halo + soft bright disc */
    glowS(95.0f, 5.0f, 30.0f, c3(C_SKY5), 0.38f);
    glowS(95.0f, 5.0f, 15.0f, cF(1.0f, 0.95f, 0.72f), 0.55f);
    ellA(95.0f, 5.0f, 6.6f, 6.6f, cF(1.0f, 0.97f, 0.80f), 0.90f);
    ellA(95.0f, 5.0f, 5.0f, 5.0f, c3(C_YELLOWL), 0.95f);

    /* fluffy clouds: shaded underside + bright crown */
    for (i = 0; i < 4; i++) {
        float cxx = fmodf(8.0f + i * 36.0f + t * (2.0f + i * 0.6f), 154.0f) - 22.0f;
        float cyy = 3.4f + i * 3.5f;
        float sc = 1.0f - i * 0.13f;
        blobA(cxx + 2.0f * sc, cyy + 2.0f * sc, 11.0f * sc, 3.0f * sc, c3(C_SKY6), 0.85f, 0.75f);
        blobA(cxx - 6.5f * sc, cyy + 1.5f * sc, 7.5f * sc, 2.4f * sc, c3(C_SKY6), 0.85f, 0.75f);
        blobA(cxx, cyy, 9.0f * sc, 3.3f * sc, c3(C_WHITE), 0.96f, 0.50f);
        blobA(cxx + 6.0f * sc, cyy + 0.7f * sc, 6.6f * sc, 2.7f * sc, c3(C_WHITE), 0.94f, 0.55f);
        blobA(cxx - 6.0f * sc, cyy + 0.8f * sc, 6.0f * sc, 2.5f * sc, c3(C_WHITE), 0.92f, 0.55f);
        blobA(cxx + 0.5f * sc, cyy - 1.4f * sc, 5.6f * sc, 2.1f * sc, c3(C_WHITE), 1.00f, 0.45f);
    }

    /* rolling hills behind the road */
    blobA(4.0f, HORIZON_Y + 2.4f, 30.0f, 9.0f, c3(C_GRASSD), 0.95f, 0.60f);
    blobA(40.0f, HORIZON_Y + 2.8f, 20.0f, 6.0f, c3(C_GRASSC), 0.70f, 0.65f);
    blobA(108.0f, HORIZON_Y + 2.4f, 24.0f, 7.5f, c3(C_GRASSD), 0.95f, 0.60f);
    blobA(74.0f, HORIZON_Y + 3.0f, 14.0f, 4.6f, c3(C_GRASSC), 0.55f, 0.70f);
}

static float zOfY(float y)
{
    float sc = (y - HORIZON_Y) / (FLOOR_Y - HORIZON_Y);
    if (sc < 0.012f) sc = 0.012f;
    return (1.0f / sc - 1.0f) / 0.45f;
}

/* ---------------------------------------------------------------- *
 *  road : perspective surface with curbs, dashes and grass tufts
 * ---------------------------------------------------------------- */
static void spanSS(float y, float x0, float x1, RGB c, float a)
{
    int yy0 = (int)floorf(y * SS);
    float sx0 = x0 * SS, sx1 = x1 * SS;
    int xa = (int)floorf(sx0) - 1, xb = (int)ceilf(sx1) + 1;
    int i, x;
    for (i = 0; i < SS; i++) {
        int yy = yy0 + i;
        for (x = xa; x <= xb; x++) {
            float l = (float)x > sx0 ? (float)x : sx0;
            float r = (float)(x + 1) < sx1 ? (float)(x + 1) : sx1;
            float cov = r - l;
            if (cov <= 0.0f) continue;
            if (cov > 1.0f) cov = 1.0f;
            putSS(x, yy, c, a * cov);
        }
    }
}

static void drawRoad(const Game *g)
{
    float vx[4], vy[4];
    int y, i;

    /* surface: per row keeps the distance haze smooth */
    for (y = (int)HORIZON_Y; y < PX_H; y++) {
        float ly = (float)y;
        float hw = halfWidthAt(ly);
        float v = (ly - HORIZON_Y) / (FLOOR_Y - HORIZON_Y);
        RGB surf, grass, haze;
        if (hw < 1.0f) hw = 1.0f;
        haze = c3(C_HAZE3);
        surf = cmix(haze, c3(C_SAND), 0.08f + 0.92f * v);
        grass = cmix(haze, c3(C_GRASS2), 0.06f + 0.94f * v);
        spanSS(ly, -1.0f, (float)PX_W + 1.0f, grass, 1.0f);
        spanSS(ly, CX - hw - 3.0f, CX + hw + 3.0f, cmul(grass, 0.93f), 1.0f);
        spanSS(ly, CX - hw, CX + hw, surf, 1.0f);
        spanSS(ly, CX - hw, CX - hw * 0.95f, cmul(surf, 0.88f), 0.80f);
        spanSS(ly, CX + hw * 0.95f, CX + hw, cmul(surf, 0.86f), 0.70f);
    }

    /* candy-striped curbs, built from perspective quads */
    for (i = 40; i >= 0; i--) {
        float z0 = (float)i * 1.40f;
        float z1 = z0 + 1.40f;
        float y0 = yAt(z0), y1 = yAt(z1);
        float t0, t1, hw0, hw1;
        RGB c;
        int phase;
        if (y0 < HORIZON_Y || y0 - y1 < 0.28f) continue;
        t0 = 2.5f * scaleAt(z0) + 0.30f;
        t1 = 2.5f * scaleAt(z1) + 0.30f;
        hw0 = halfWidthAt(y0);
        hw1 = halfWidthAt(y1);
        phase = (int)floorf((z0 + g->dist) / 1.40f);
        c = (phase % 2) ? c3(C_MILK) : c3(C_ROSE);

        vx[0] = CX - hw0 - t0; vy[0] = y0;
        vx[1] = CX - hw0;      vy[1] = y0;
        vx[2] = CX - hw1;      vy[2] = y1;
        vx[3] = CX - hw1 - t1; vy[3] = y1;
        polyG(vx, vy, 4, clight(c, 0.16f), cmul(c, 0.78f), 1.0f);

        vx[0] = CX + hw0;      vy[0] = y0;
        vx[1] = CX + hw0 + t0; vy[1] = y0;
        vx[2] = CX + hw1 + t1; vy[2] = y1;
        vx[3] = CX + hw1;      vy[3] = y1;
        polyG(vx, vy, 4, clight(c, 0.06f), cmul(c, 0.70f), 1.0f);

        /* thin contact line so the curb reads as a raised edge */
        vx[0] = CX - hw0 - 0.55f; vy[0] = y0;
        vx[1] = CX - hw0;         vy[1] = y0;
        vx[2] = CX - hw1;         vy[2] = y1;
        vx[3] = CX - hw1 - 0.55f; vy[3] = y1;
        polyG(vx, vy, 4, cF(0.42f, 0.30f, 0.26f), cF(0.42f, 0.30f, 0.26f), 0.30f);
    }

    /* subtle cross ties give the surface a sense of speed */
    for (i = 34; i >= 0; i--) {
        float z0 = (float)i * 1.55f;
        float z1 = z0 + 0.34f;
        float y0 = yAt(z0), y1 = yAt(z1);
        float hw0, hw1;
        if (y0 < HORIZON_Y + 1.0f || y0 - y1 < 0.20f) continue;
        hw0 = halfWidthAt(y0) - 1.2f;
        hw1 = halfWidthAt(y1) - 1.2f;
        if (hw0 < 1.0f) continue;
        vx[0] = CX - hw0; vy[0] = y0;
        vx[1] = CX + hw0; vy[1] = y0;
        vx[2] = CX + hw1; vy[2] = y1;
        vx[3] = CX - hw1; vy[3] = y1;
        polyG(vx, vy, 4, cmul(c3(C_SAND), 0.90f), cmul(c3(C_SAND), 0.94f), 0.55f);
    }

    /* lane dashes in world space, far to near */
    for (i = 26; i >= 0; i--) {
        float zp = fmodf(g->dist, 1.9f) + (float)i * 1.9f;
        float z0 = zp, z1 = zp + 0.90f;
        float y0 = yAt(z0), y1 = yAt(z1);
        float hw0, hw1, w0, w1;
        int k;
        if (y0 < HORIZON_Y + 1.0f || y0 - y1 < 0.22f) continue;
        hw0 = halfWidthAt(y0);
        hw1 = halfWidthAt(y1);
        w0 = hw0 * 0.062f + 0.18f;
        w1 = hw1 * 0.062f + 0.18f;
        for (k = -1; k <= 1; k += 2) {
            float c0 = CX + (float)k * hw0 / 3.0f;
            float c1 = CX + (float)k * hw1 / 3.0f;
            vx[0] = c0 - w0; vy[0] = y0;
            vx[1] = c0 + w0; vy[1] = y0;
            vx[2] = c1 + w1; vy[2] = y1;
            vx[3] = c1 - w1; vy[3] = y1;
            polyG(vx, vy, 4, c3(C_MILK), cmix(c3(C_MILK), c3(C_SAND), 0.18f), 1.0f);
        }
    }

    /* grass tufts flying past */
    for (i = 0; i < 22; i++) {
        float z = fmodf(g->dist, 3.1f) + i * 3.1f;
        float yy, hw, r;
        int k;
        if (z < 0.7f) continue;
        yy = yAt(z);
        if (yy < HORIZON_Y + 1.0f || yy >= PX_H - 0.5f) continue;
        hw = halfWidthAt(yy);
        for (k = 0; k < 2; k++) {
            float side = ((i + k) % 2) ? 1.0f : -1.0f;
            float off = 7.0f + 5.0f * (float)((i * 3 + k) % 4);
            float xx = CX + side * (hw + off);
            r = 1.1f + 3.0f * scaleAt(z);
            blobA(xx, yy - r * 0.55f, r * 1.15f, r, cmul(c3(C_GRASS2), 0.78f), 0.90f, 0.55f);
            blobA(xx - r * 0.25f, yy - r * 1.05f, r * 0.75f, r * 0.7f, c3(C_GRASS2), 0.95f, 0.50f);
        }
    }
}

/* atmospheric perspective: everything near the horizon melts into haze */
static void fogBand(void)
{
    int y, x, j;
    int h0 = (int)(HORIZON_Y * SS);
    int n = (int)(11.0f * SS);
    for (j = 0; j < n; j++) {
        float t = 1.0f - (float)j / (float)n;
        RGB c = c3(C_HAZE3);
        t = t * t * 0.62f;
        if (t <= 0.004f) continue;
        for (x = 0; x < FBW; x++) putSS(x, h0 + j, c, t);
    }
}

/* ---------------------------------------------------------------- *
 *  obstacles & pick-ups : real shaded volumes, no sprite grids
 * ---------------------------------------------------------------- */
static void drawCarton(float x, float y, float s)
{
    float w = 10.8f * s, h = 17.0f * s, d = 4.4f * s;
    float x0 = x - w * 0.5f, x1 = x + w * 0.5f, xm = x;
    float roof = 4.8f * s;
    float yTop = y - h;
    float yBody = yTop + roof;
    float body = y - yBody;
    float mid = yBody + body * 0.52f;
    float vx[8], vy[8];
    float cw = 0.26f + 0.30f * s;          /* contour width, canvas px */
    RGB face  = c3(C_NAVY1);
    RGB shade = c3(C_NAVY0);
    RGB lit   = c3(C_NAVY2);
    RGB rim   = c3(C_NAVY3);
    RGB ink   = c3(C_INK);
    RGB amber = c3(C_AMBER);
    RGB cream = c3(C_LIDW);

    shadowS(x + 0.5f * s, y + 0.5f * s, w * 1.06f, 1.9f * s, 0.54f);

    /* right side face: the plane turned away from the key light */
    vx[0] = x1;      vy[0] = yBody;
    vx[1] = x1 + d;  vy[1] = yBody - d * 0.62f;
    vx[2] = x1 + d;  vy[2] = y - d * 0.62f;
    vx[3] = x1;      vy[3] = y;
    panelS(vx, vy, 4, shade, 1.25f, 0.55f, 0.16f, rim, 0.26f);

    /* right half of the gable, a plane turned further from the key light */
    vx[0] = x1;      vy[0] = yBody;
    vx[1] = xm;      vy[1] = yTop;
    vx[2] = xm + d;  vy[2] = yTop - d * 0.62f;
    vx[3] = x1 + d;  vy[3] = yBody - d * 0.62f;
    panelS(vx, vy, 4, shade, 1.05f, 0.0f, 0.0f, rim, 0.24f);

    /* front face: body + gable are one pentagon */
    vx[0] = x0; vy[0] = y;
    vx[1] = x1; vy[1] = y;
    vx[2] = x1; vy[2] = yBody;
    vx[3] = xm; vy[3] = yTop;
    vx[4] = x0; vy[4] = yBody;
    panelS(vx, vy, 5, face, 1.05f, 0.46f, 0.30f, rim, 0.50f);

    /* printed band across the chest of the pack + cream rule */
    if (s > 0.18f) {
        float b0 = yBody + body * 0.13f, b1 = yBody + body * 0.27f;
        vx[0] = x0 + 0.4f;      vy[0] = b0;
        vx[1] = x1 - 0.4f;      vy[1] = b0;
        vx[2] = x1 - 0.4f;      vy[2] = b1;
        vx[3] = x0 + 0.4f;      vy[3] = b1;
        panelS(vx, vy, 4, lit, 0.80f, 0.0f, 0.0f, rim, 0.0f);
        vx[0] = x0 + 0.4f;      vy[0] = b1;
        vx[1] = x1 - 0.4f;      vy[1] = b1;
        vx[2] = x1 - 0.4f;      vy[2] = b1 + 0.45f;
        vx[3] = x0 + 0.4f;      vy[3] = b1 + 0.45f;
        polyG(vx, vy, 4, cmul(cream, 0.74f), cmul(cream, 0.52f), 0.48f);
    }

    /* vertical fold: ink line with a lit bevel beside it */
    if (s > 0.22f) {
        float fx = x0 + w * 0.31f;
        vx[0] = fx; vy[0] = yBody + 1.0f * s;
        vx[1] = fx; vy[1] = y - 0.8f * s;
        edgeS(vx, vy, 2, cw * 0.55f, ink, 0.30f, 0);
        vx[0] = fx + 0.55f * s; vy[0] = yBody + 1.0f * s;
        vx[1] = fx + 0.55f * s; vy[1] = y - 0.8f * s;
        edgeS(vx, vy, 2, cw * 0.45f, rim, 0.18f, 0);
    }

    /* amber label plate + milk drop */
    {
        float lw = w * 0.38f, lh = 2.7f * s;
        vx[0] = x - lw; vy[0] = mid - lh;
        vx[1] = x + lw; vy[1] = mid - lh;
        vx[2] = x + lw; vy[2] = mid + lh;
        vx[3] = x - lw; vy[3] = mid + lh;
        panelS(vx, vy, 4, amber, 1.02f, 0.30f, 0.34f, cream, 0.20f);
        edgeS(vx, vy, 4, cw * 0.55f, ink, 0.30f, 1);
        if (w > 6.2f) {
            ballS(x, mid + 0.35f * s, 0.92f * s, 1.05f * s, cream, 0.95f);
            vx[0] = x - 0.78f * s; vy[0] = mid + 0.12f * s;
            vx[1] = x + 0.78f * s; vy[1] = mid + 0.12f * s;
            vx[2] = x;             vy[2] = mid - 1.65f * s;
            polyG(vx, vy, 3, cream, cmul(cream, 0.88f), 0.98f);
            blobA(x - 0.28f * s, mid + 0.30f * s, 0.34f * s, 0.40f * s,
                  c3(C_WHITE), 0.80f, 0.80f);
        }
    }

    /* folded foil ridge along the apex, running back to the right */
    vx[0] = xm - 0.60f * s;              vy[0] = yTop + 0.16f * s;
    vx[1] = xm + 0.60f * s;              vy[1] = yTop + 0.16f * s;
    vx[2] = xm + d * 0.92f + 0.50f * s;  vy[2] = yTop - d * 0.58f;
    vx[3] = xm + d * 0.92f - 0.60f * s;  vy[3] = yTop - d * 0.58f;
    polyG(vx, vy, 4, cmul(rim, 0.94f), cmul(rim, 0.44f), 1.0f);

    /* dark seam under the ridge, gives the top depth */
    vx[0] = xm - 0.35f * s; vy[0] = yTop + 0.62f * s;
    vx[1] = xm + 0.95f * s; vy[1] = yTop + 0.62f * s;
    vx[2] = x1 + d * 0.2f;  vy[2] = yBody + 0.2f * s;
    vx[3] = x1 - 0.3f * s;  vy[3] = yBody + 0.2f * s;
    polyG(vx, vy, 4, ink, ink, 0.26f);

    /* ink contour, then the lit rim back on top of it */
    vx[0] = x0; vy[0] = y;
    vx[1] = x1; vy[1] = y;
    vx[2] = x1; vy[2] = yBody;
    vx[3] = xm; vy[3] = yTop;
    vx[4] = x0; vy[4] = yBody;
    edgeS(vx, vy, 5, cw, ink, 0.34f, 1);
    vx[0] = x0; vy[0] = yBody + 0.6f;
    vx[1] = x0; vy[1] = y - 1.2f;
    edgeS(vx, vy, 2, cw * 0.75f, rim, 0.40f, 0);
    vx[0] = x0 + 0.2f; vy[0] = yBody;
    vx[1] = xm;        vy[1] = yTop + 0.2f;
    edgeS(vx, vy, 2, cw * 0.75f, clight(rim, 0.22f), 0.42f, 0);

    /* glossy sweep + base occlusion on the front panel */
    blobA(x0 + w * 0.32f, yBody + body * 0.34f, w * 0.075f, body * 0.30f,
          c3(C_WHITE), 0.32f, 0.92f);
    blobA(x + w * 0.26f, y - 1.0f * s, w * 0.32f, 1.25f * s, ink, 0.34f, 0.85f);
}

static void drawBobaCupTone(float x, float y, float s, int dark)
{
    float w = 14.8f * s, h = 20.4f * s, rx = w * 0.5f;
    float top = y - h;
    float cw = 0.26f + 0.28f * s;
    RGB tea    = dark ? c3(C_CARM1) : c3(C_TEA);
    RGB teaD   = dark ? c3(C_CARM0) : cmul(c3(C_TEA), 0.55f);
    RGB teaL   = dark ? c3(C_CARM2) : clight(c3(C_TEA), 0.25f);
    RGB cream  = dark ? c3(C_LIDW) : c3(C_MILK);
    RGB straw  = c3(C_STRAW);
    RGB ink    = c3(C_INK);
    RGB rim    = c3(C_NAVY3);
    float vx[4], vy[4];
    int i;

    shadowS(x + 0.5f * s, y + 0.5f * s, w * 0.88f, 1.8f * s, 0.52f);

    /* ink arc under the base so the cup sits on the road */
    ellA(x, y - 0.30f * s, rx * 1.02f, rx * 0.34f, ink, 0.42f);

    /* straw first: the dome lid will swallow its foot */
    if (w > 5.4f) {
        float ax = x + rx * 0.10f, ay = top + 0.6f * s;
        float bx = x + rx * 0.44f, by = top - 7.4f * s;
        vx[0] = ax - 0.90f * s; vy[0] = ay;
        vx[1] = ax + 0.90f * s; vy[1] = ay;
        vx[2] = bx + 0.90f * s; vy[2] = by;
        vx[3] = bx - 0.90f * s; vy[3] = by;
        polyG(vx, vy, 4, clight(straw, 0.14f), cdark(straw, 0.45f), 1.0f);
        vx[0] = ax - 0.84f * s; vy[0] = ay;
        vx[1] = ax - 0.18f * s; vy[1] = ay;
        vx[2] = bx - 0.18f * s; vy[2] = by;
        vx[3] = bx - 0.84f * s; vy[3] = by;
        polyG(vx, vy, 4, c3(C_WHITE), c3(C_WHITE), 0.36f);
        vx[0] = ax + 0.52f * s; vy[0] = ay;
        vx[1] = ax + 0.90f * s; vy[1] = ay;
        vx[2] = bx + 0.90f * s; vy[2] = by;
        vx[3] = bx + 0.52f * s; vy[3] = by;
        polyG(vx, vy, 4, ink, ink, 0.24f);
        /* the crop-cut end */
        ellA(bx, by, 0.90f * s, 0.40f * s, cmul(straw, 0.60f), 1.0f);
        ellA(bx, by - 0.06f * s, 0.58f * s, 0.23f * s, ink, 0.62f);
    }

    /* wall: key lobe, right bounce, two specular streaks, silhouette rim */
    cylR(x, top + 1.4f * s, y, rx, tea, dark ? 1.05f : 0.80f, rim, 0.24f);

    /* tea surface: deep caramel ring, milk tea just under the lid */
    ellA(x, top + 1.7f * s, rx * 0.97f, rx * 0.31f, cmix(tea, teaL, 0.50f), 0.95f);
    blobA(x, top + 2.5f * s, rx * 0.82f, rx * 0.20f, cmix(teaL, cream, 0.35f), 0.40f, 0.75f);
    blobA(x, y - h * 0.10f, rx * 0.78f, h * 0.12f, teaD, 0.45f, 0.80f);
    ellA(x, y - 0.45f * s, rx * 0.94f, rx * 0.28f, cmul(teaD, 0.85f), 0.50f);

    /* pearls: dark cocoa balls with a hard specular dot */
    for (i = 0; i < (w > 6.2f ? 6 : 0); i++) {
        float px = x + ((float)(i % 3) - 1.0f) * rx * 0.48f;
        float py = y - h * ((i < 3) ? 0.145f : 0.080f);
        if (i >= 3) px += rx * 0.24f;
        ballS(px, py, 1.24f * s, 1.24f * s, cmix(c3(C_PEARL), teaL, 0.28f), 1.10f);
        blobA(px - 0.38f * s, py - 0.40f * s, 0.30f * s, 0.24f * s, c3(C_WHITE), 0.42f, 0.85f);
    }

    /* lid: domed cover first, then the flange disc hides its underside */
    ballS(x, top + 0.30f * s, rx * 0.84f, rx * 0.46f, cream, 0.95f);
    ellA(x, top + 1.05f * s, rx * 1.00f, rx * 0.34f, cmul(cream, 0.70f), 1.0f);
    ellA(x, top + 0.70f * s, rx * 1.00f, rx * 0.30f, cream, 1.0f);
    if (w > 5.4f) {
        /* the straw pierces the dome here */
        ellA(x + rx * 0.30f, top - 3.05f * s, 0.60f * s, 0.26f * s,
             cmix(cream, ink, 0.30f), 0.55f);
    }
    /* dome glint */
    blobA(x - rx * 0.38f, top - 0.9f * s, rx * 0.24f, 0.55f * s, c3(C_WHITE), 0.60f, 0.85f);

    /* wall contours (ink), a touch heavier on the shaded side */
    vx[0] = x - rx + 0.25f; vy[0] = top + 1.3f * s;
    vx[1] = x - rx + 0.25f; vy[1] = y - 1.1f * s;
    edgeS(vx, vy, 2, cw * 0.7f, ink, 0.24f, 0);
    vx[0] = x + rx - 0.25f; vy[0] = top + 1.3f * s;
    vx[1] = x + rx - 0.25f; vy[1] = y - 1.1f * s;
    edgeS(vx, vy, 2, cw * 0.7f, ink, 0.30f, 0);

    /* specular sweep down the lit side of the wall */
    blobA(x - rx * 0.46f, top + h * 0.46f, 0.85f * s, h * 0.26f, c3(C_WHITE),
          dark ? 0.42f : 0.34f, 0.92f);
    blobA(x + rx * 0.58f, top + h * 0.34f, 0.48f * s, h * 0.18f, c3(C_WHITE), 0.16f, 0.92f);
}

static void drawBobaCup(float x, float y, float s) { drawBobaCupTone(x, y, s, 1); }

static void drawGate(float x, float y, float s)
{
    float w = 20.6f * s, h = 12.4f * s, beam = 3.4f * s, post = 2.3f * s;
    float x0 = x - w * 0.5f, x1 = x + w * 0.5f;
    float top = y - h;
    float cw = 0.26f + 0.30f * s;
    RGB bar   = c3(C_CHOC);
    RGB barL  = c3(C_CARM2);
    RGB postc = cmix(c3(C_CARM0), c3(C_CHOC), 0.55f);
    RGB cap   = cmix(c3(C_LIDW), c3(C_AMBER), 0.10f);
    RGB ink   = c3(C_INK);
    RGB cream = c3(C_LIDW);
    float vx[4], vy[4];
    int k;

    shadowS(x + 0.4f * s, y + 0.4f * s, w * 0.55f, 1.6f * s, 0.48f);

    /* posts: lit cylinder + warm rim, then a cap disc */
    cylR(x0 + post * 0.55f, top, y, post * 0.66f, postc, 1.05f, barL, 0.26f);
    cylR(x1 - post * 0.55f, top, y, post * 0.66f, postc, 1.05f, barL, 0.26f);
    ellA(x0 + post * 0.55f, top, post * 0.66f, post * 0.26f, cmul(postc, 1.9f), 1.0f);
    ellA(x1 - post * 0.55f, top, post * 0.66f, post * 0.26f, cmul(postc, 1.9f), 1.0f);

    /* beam underside (the face that meets the slider's head) */
    vx[0] = x0 - 0.7f * s; vy[0] = top + beam;
    vx[1] = x1 + 0.7f * s; vy[1] = top + beam;
    vx[2] = x1 + 0.7f * s; vy[2] = top + beam + 1.2f * s;
    vx[3] = x0 - 0.7f * s; vy[3] = top + beam + 1.2f * s;
    polyG(vx, vy, 4, cmul(bar, 0.50f), cmul(bar, 0.26f), 1.0f);

    /* beam front face: chocolate slab with a glossy waist */
    vx[0] = x0 - 0.7f * s; vy[0] = top;
    vx[1] = x1 + 0.7f * s; vy[1] = top;
    vx[2] = x1 + 0.7f * s; vy[2] = top + beam;
    vx[3] = x0 - 0.7f * s; vy[3] = top + beam;
    panelS(vx, vy, 4, bar, 1.55f, 0.30f, 0.26f, barL, 0.18f);

    /* top face: the cream cap this obstacle is named after */
    vx[0] = x0 - 0.7f * s; vy[0] = top;
    vx[1] = x1 + 0.7f * s; vy[1] = top;
    vx[2] = x1 + 0.1f * s; vy[2] = top - 2.2f * s;
    vx[3] = x0 - 0.1f * s; vy[3] = top - 2.2f * s;
    panelS(vx, vy, 4, cap, 0.96f, 0.34f, 0.26f, clight(cream, 0.40f), 0.10f);

    /* ink contour of the beam + bright top edge */
    vx[0] = x0 - 0.7f * s; vy[0] = top;
    vx[1] = x1 + 0.7f * s; vy[1] = top;
    vx[2] = x1 + 0.7f * s; vy[2] = top + beam;
    vx[3] = x0 - 0.7f * s; vy[3] = top + beam;
    edgeS(vx, vy, 4, cw * 0.9f, ink, 0.30f, 1);
    vx[0] = x0 - 0.6f * s; vy[0] = top + 0.15f * s;
    vx[1] = x1 + 0.6f * s; vy[1] = top + 0.15f * s;
    edgeS(vx, vy, 2, cw * 0.85f, c3(C_AMBER), 0.34f, 0);

    /* cream drizzle running off the cap: three narrow drips, each with a
     * soft shadow, so the cocoa slab keeps its gloss instead of being
     * sliced up by wide stripes */
    if (w > 8.0f) {
        for (k = 0; k < 3; k++) {
            float sx = x - w * 0.30f + w * 0.29f * (float)k;
            float dw = (0.62f + 0.14f * (float)(k % 2)) * s;
            float dh = (1.20f + 0.35f * (float)k) * s;
            blobA(sx + 0.28f * s, top + dh * 1.10f, dw * 1.05f, dw * 0.72f, ink, 0.16f, 0.88f);
            blobA(sx, top + 0.25f * s, dw, dh, cap, 0.96f, 0.50f);
            blobA(sx, top + dh * 1.10f, dw * 0.62f, dw * 0.80f, cap, 0.94f, 0.55f);
            blobA(sx - dw * 0.34f, top + 0.05f * s, dw * 0.30f, 0.34f * s,
                  c3(C_WHITE), 0.42f, 0.85f);
        }
    }
}

static void drawCoin(float x, float cy, float s, float phase, float t)
{
    float r = 3.9f * s;
    float spin = 0.20f + 0.80f * fabsf(cosf(t * 3.1f + phase));
    float rx = r * spin;

    glowS(x, cy, r * 2.4f, c3(C_GOLD), 0.22f);
    /* coin thickness sits slightly behind and below */
    ballS(x + 1.0f * s, cy + 0.35f * s, rx, r, cmul(c3(C_GOLDD), 0.82f), 0.45f);
    /* face */
    ballS(x, cy, rx, r, c3(C_GOLD), 1.15f);
    if (rx > 1.5f) ringS(x, cy, rx * 0.58f, r * 0.58f, 0.55f * s, c3(C_YELLOWL), 0.80f);
    if (rx > 2.0f) ballS(x, cy, rx * 0.22f, r * 0.22f, c3(C_YELLOWL), 1.20f);
    /* rim glint */
    blobA(x - rx * 0.30f, cy - r * 0.55f, rx * 0.42f, r * 0.16f, c3(C_WHITE), 0.55f, 0.85f);
}

static void drawBottle(float x, float y, float s)
{
    float w = 9.2f * s, h = 16.4f * s, rx = w * 0.5f;
    float top = y - h;
    float vx[4], vy[4];

    shadowS(x + 0.3f * s, y + 0.4f * s, w * 0.85f, 1.3f * s, 0.30f);

    cylS(x, top + 3.4f * s, y, rx, c3(C_MILK), 0.95f);
    cylS(x, top + 1.4f * s, top + 3.8f * s, rx * 0.44f, c3(C_MILK), 0.95f);
    ellA(x, y, rx, rx * 0.30f, c3(C_MILKD), 1.0f);
    ellA(x, top + 3.5f * s, rx, rx * 0.26f, c3(C_MILKD), 0.85f);

    /* blue label */
    vx[0] = x - rx * 0.94f; vy[0] = top + h * 0.38f;
    vx[1] = x + rx * 0.94f; vy[1] = top + h * 0.38f;
    vx[2] = x + rx * 0.94f; vy[2] = top + h * 0.66f;
    vx[3] = x - rx * 0.94f; vy[3] = top + h * 0.66f;
    polyG(vx, vy, 4, cmix(c3(C_BLUE), c3(C_WHITE), 0.20f), c3(C_BLUE), 1.0f);

    /* cap + nipple */
    ellA(x, top + 1.4f * s, rx * 0.58f, 1.0f * s, c3(C_PINKD), 1.0f);
    ellA(x, top + 0.9f * s, rx * 0.44f, 0.7f * s, c3(C_PINK), 1.0f);
    blobA(x - rx * 0.42f, top + h * 0.52f, 0.55f * s, h * 0.20f, c3(C_WHITE), 0.55f, 0.9f);
}

static void drawBoost(float x, float cy, float s, float t)
{
    float r = 5.2f * s * (1.0f + 0.04f * sinf(t * 9.0f));
    float vx[7], vy[7];
    int i;

    glowS(x, cy, r * 3.2f, c3(C_BOOST), 0.30f);
    glowS(x, cy, r * 1.7f, c3(C_BOOST), 0.30f);
    ballS(x, cy, r, r, c3(C_BOOST), 1.20f);
    ballS(x, cy, r * 0.72f, r * 0.72f, cmix(c3(C_BOOST), c3(C_WHITE), 0.35f), 1.20f);

    /* lightning bolt */
    vx[0] = x + 0.6f * s;  vy[0] = cy - 3.2f * s;
    vx[1] = x - 1.9f * s;  vy[1] = cy + 0.3f * s;
    vx[2] = x - 0.4f * s;  vy[2] = cy + 0.3f * s;
    vx[3] = x - 1.2f * s;  vy[3] = cy + 3.2f * s;
    vx[4] = x + 1.9f * s;  vy[4] = cy - 0.6f * s;
    vx[5] = x + 0.3f * s;  vy[5] = cy - 0.6f * s;
    polyG(vx, vy, 6, c3(C_WHITE), cmix(c3(C_WHITE), c3(C_BOOST), 0.25f), 1.0f);
    for (i = 0; i < 3; i++) {
        float ang = t * 2.4f + i * 2.1f;
        blobA(x + cosf(ang) * r * 1.9f, cy + sinf(ang) * r * 1.9f,
              0.7f * s, 0.7f * s, c3(C_WHITE), 0.55f, 0.9f);
    }
}

/* one pair of feathered wings, drawn behind the body */
static void drawWingPair(float x, float cy, float s, float t, float alpha)
{
    float flap = sinf(t * 9.0f) * 0.20f;
    int side, k;
    for (side = -1; side <= 1; side += 2)
        for (k = 0; k < 3; k++) {
            float out = (4.4f + (float)k * 2.6f) * s;
            float up = (-2.2f + (float)k * 1.1f + flap * 4.0f) * s;
            float len = (5.2f - (float)k * 1.1f) * s;
            float thick = (2.6f - (float)k * 0.55f) * s;
            RGB c = (k == 0) ? c3(C_WHITE) : ((k == 1) ? c3(C_WING) : c3(C_WINGD));
            float a = alpha * ((k == 0) ? 0.55f : (k == 1 ? 0.85f : 0.75f));
            blobA(x + side * out, cy + up, len, thick, c, a, 0.80f);
        }
}

/* ---------------------------------------------------------------- *
 *  the evolved milk baby, drawn from shaded volumes
 * ---------------------------------------------------------------- */
static void drawBaby(float px, float by, float sx, float sy, float t, int wings)
{
    float headY = by - 16.2f * sy;
    float bodyY = by - 6.0f * sy;
    int side;

    if (wings) drawWingPair(px, bodyY - 1.0f * sy, sy, t, 0.9f);

    /* feet */
    ellA(px - 2.7f * sx, by - 0.9f * sy, 2.5f * sx, 1.15f * sy, cmul(c3(C_YELLOW), 0.80f), 1.0f);
    ellA(px + 2.7f * sx, by - 0.9f * sy, 2.5f * sx, 1.15f * sy, cmul(c3(C_YELLOW), 0.72f), 1.0f);

    /* body */
    ballS(px, bodyY, 5.7f * sx, 5.5f * sy, c3(C_CREAM), 0.55f);
    /* arms */
    ellA(px - 6.0f * sx, bodyY - 0.6f * sy, 2.1f * sx, 1.5f * sy, cmul(c3(C_YELLOW), 0.94f), 1.0f);
    ellA(px + 6.0f * sx, bodyY - 0.6f * sy, 2.1f * sx, 1.5f * sy, cmul(c3(C_YELLOW), 0.86f), 1.0f);

    /* side fins */
    for (side = -1; side <= 1; side += 2)
        ellA(px + side * 7.9f * sx, headY + 0.9f * sy, 1.8f * sx, 2.2f * sy,
             cmul(c3(C_YELLOW), side < 0 ? 0.94f : 0.82f), 1.0f);

    /* horns */
    for (side = -1; side <= 1; side += 2) {
        float hx = px + side * 4.6f * sx;
        float vx[4], vy[4];
        vx[0] = hx - 1.3f * sx; vy[0] = headY - 6.4f * sy;
        vx[1] = hx + 1.3f * sx; vy[1] = headY - 6.4f * sy;
        vx[2] = hx + 0.5f * sx; vy[2] = headY - 9.4f * sy;
        vx[3] = hx - 0.1f * sx; vy[3] = headY - 9.0f * sy;
        polyG(vx, vy, 4, cmix(c3(C_HORN), c3(C_YELLOWL), 0.30f), c3(C_HORN), 1.0f);
    }

    /* head */
    ballS(px, headY, 8.1f * sx, 7.7f * sy, c3(C_YELLOW), 0.28f);
    /* forehead highlight */
    blobA(px - 2.6f * sx, headY - 4.4f * sy, 3.8f * sx, 2.0f * sy, c3(C_YELLOWL), 0.35f, 0.95f);

    /* blush */
    blobA(px - 5.7f * sx, headY + 3.1f * sy, 2.1f * sx, 1.3f * sy, c3(C_BLUSH), 0.55f, 0.80f);
    blobA(px + 5.7f * sx, headY + 3.1f * sy, 2.1f * sx, 1.3f * sy, c3(C_BLUSH), 0.45f, 0.80f);

    /* eyes */
    for (side = -1; side <= 1; side += 2) {
        float ex = px + side * 3.05f * sx;
        float ey = headY - 1.0f * sy;
        ballS(ex, ey, 2.35f * sx, 2.55f * sy, c3(C_WHITE), 0.55f);
        ballS(ex, ey + 0.32f * sy, 1.42f * sx, 1.52f * sy, c3(C_IRIS), 0.90f);
        ballS(ex, ey + 0.42f * sy, 0.80f * sx, 0.88f * sy, c3(C_BLACK), 0.60f);
        blobA(ex - 0.85f * sx, ey - 1.0f * sy, 0.65f * sx, 0.65f * sy, c3(C_WHITE), 0.95f, 0.8f);
        blobA(ex + 0.75f * sx, ey + 1.2f * sy, 0.35f * sx, 0.35f * sy, c3(C_WHITE), 0.55f, 0.8f);
    }

    /* smile: lens-shaped mouth with a tongue */
    {
        float vx[5], vy[5];
        float my = headY + 2.75f * sy;
        vx[0] = px - 2.75f * sx; vy[0] = my;
        vx[1] = px + 2.75f * sx; vy[1] = my;
        vx[2] = px + 2.05f * sx; vy[2] = my + 1.15f * sy;
        vx[3] = px;              vy[3] = my + 1.95f * sy;
        vx[4] = px - 2.05f * sx; vy[4] = my + 1.15f * sy;
        polyG(vx, vy, 5, cF(0.16f, 0.09f, 0.12f), cF(0.10f, 0.06f, 0.09f), 1.0f);
    }
    ellA(px, headY + 4.15f * sy, 1.30f * sx, 0.55f * sy, c3(C_PINKD), 0.90f);
    /* drool */
    if (fmodf(t, 3.4f) < 2.6f) {
        float dlen = 1.0f + 0.5f * sinf(t * 2.0f);
        ballS(px + 2.6f * sx, headY + 4.9f * sy, 0.68f * sx, 1.05f * sy * dlen, c3(C_DROOL), 1.0f);
        blobA(px + 2.45f * sx, headY + 4.5f * sy, 0.22f * sx, 0.26f * sy, c3(C_WHITE), 0.85f, 0.8f);
    }

    /* the boba cup hugged against the belly */
    drawBobaCupTone(px, by - 0.1f * sy, 0.38f * sx, 1);
}

/* ---------------------------------------------------------------- */
static void drawObject(const Game *g, const Obj *o)
{
    float d = o->d;
    float y, s, x;
    if (d < 0.02f || d > 17.0f) return;
    y = yAt(d);
    s = scaleAt(d);
    x = laneXAt(y, o->lane);

    switch (o->type) {
    case OB_CARTON: { float q = s * 1.16f; drawCarton(x, y, q); } break;
    case OB_CUP:    { float q = s * 1.16f; drawBobaCup(x, y, q); } break;
    case OB_GATE:   { float q = s * 1.08f; drawGate(x, y, q); } break;
    case OB_COIN: {
        float bob = sinf(g->t * 4.0f + o->ph) * 2.2f * (0.35f + s);
        drawCoin(x, y - 5.5f * s - 8.0f * s - bob, s * 1.06f, o->ph, g->t);
        break;
    }
    case OB_SHIELD: {
        float bob = sinf(g->t * 4.0f + o->ph) * 2.0f * (0.35f + s);
        drawBottle(x, y - 1.0f * s - 6.5f * s - bob, s * 1.04f);
        break;
    }
    case OB_BOOST: {
        float bob = sinf(g->t * 4.0f + o->ph) * 2.0f * (0.35f + s);
        drawBoost(x, y - 2.0f * s - 7.5f * s - bob, s * 1.04f, g->t);
        break;
    }
    case OB_FLY: {
        float bob = sinf(g->t * 4.0f + o->ph) * 2.0f * (0.35f + s);
        float cy = y - 2.0f * s - 7.5f * s - bob;
        glowS(x, cy, 7.4f * s, c3(C_WING), 0.28f);
        drawWingPair(x, cy, s * 1.35f, g->t + 1.0f, 0.95f);
        break;
    }
    default: break;
    }
}

static void drawPlayer(const Game *g, float ox, float oy)
{
    const Player *p = &g->p;
    float sy = 1.0f, sx = 1.0f;
    float by = FLOOR_Y - 3.0f - p->jumpY;
    float px = p->x + ox;

    if (p->jumpY < 0.5f && p->slide <= 0 && p->fly <= 0)
        by += sinf(g->t * 13.0f) * 1.1f;

    if (p->slide > 0) { sy = 0.66f; sx = 1.16f; }
    if (p->jumpY > 1.0f && p->fly <= 0) { sy = 1.05f; sx = 0.95f; }
    if (p->fly > 0) { sx = 1.02f; sy = 1.00f; }

    /* ground shadow */
    if (p->jumpY < 7.0f) {
        float shrink = 1.0f - p->jumpY / 20.0f;
        if (shrink < 0.42f) shrink = 0.42f;
        shadowS(px, FLOOR_Y - 2.8f + oy, 9.0f * shrink, 1.9f * shrink, 0.40f);
    }

    /* nitro trail */
    if (p->boost > 0) {
        int i;
        for (i = 0; i < 7; i++) {
            float yy = by + oy - 4.0f - i * 4.4f;
            float xoff = 7.0f + i * 1.4f;
            blobA(px - xoff, yy, 3.4f - i * 0.25f, 0.9f, c3(C_BOOST), 0.42f - i * 0.04f, 0.85f);
            blobA(px + xoff, yy, 3.4f - i * 0.25f, 0.9f, c3(C_BOOSTD), 0.38f - i * 0.04f, 0.85f);
        }
    }

    if (p->invuln > 0 && ((int)(g->t * 16.0f) % 2)) return;

    drawBaby(px, by + oy, sx, sy, g->t, p->fly > 0);

    if (p->shield) {
        float r = 15.0f + sinf(g->t * 6.0f) * 0.9f;
        float cy = by + oy - 13.0f * sy;
        ringS(px, cy, r, r * 1.04f, 1.1f, c3(C_BLUE), 0.55f);
        ringS(px, cy, r + 1.4f, (r + 1.4f) * 1.04f, 0.7f, c3(C_MILK), 0.35f);
        blobA(px - r * 0.55f, cy - r * 0.62f, r * 0.22f, r * 0.14f, c3(C_WHITE), 0.65f, 0.8f);
    }
}

static void drawParticles(const Game *g)
{
    int i;
    for (i = 0; i < MAX_PART; i++) {
        const Part *p = &g->part[i];
        float k;
        if (p->life <= 0) continue;
        k = p->life / p->maxlife;
        blobA(p->x, p->y, p->sz * 0.85f, p->sz * 0.85f, c3(p->col), 0.85f * k, 0.7f);
    }
}

static void renderScene(const Game *g)
{
    int i, j;
    float ox = 0, oy = 0;

    drawSky(g->t);
    drawRoad(g);

    if (g->state == ST_PLAY && g->flash > 0) {
        ox = (g->flash * 14.0f) * ((rand() % 3) - 1);
        oy = (g->flash * 10.0f) * ((rand() % 3) - 1);
    }

    /* painter's algorithm: far objects first */
    {
        int idx[MAX_OBJ], n = 0;
        for (i = 0; i < MAX_OBJ; i++) if (g->obj[i].alive) idx[n++] = i;
        for (i = 0; i < n; i++)
            for (j = i + 1; j < n; j++)
                if (g->obj[idx[j]].d > g->obj[idx[i]].d) { int t = idx[i]; idx[i] = idx[j]; idx[j] = t; }
        for (i = 0; i < n; i++) drawObject(g, &g->obj[idx[i]]);
    }

    drawParticles(g);
    fogBand();

    if (g->state == ST_TITLE) {
        shadowS(CX, FLOOR_Y - 2.6f, 14.0f, 3.0f, 0.38f);
        drawBaby(CX, FLOOR_Y - 3.0f, 1.75f, 1.75f, g->t, 0);
    } else {
        drawPlayer(g, ox, oy);
    }
}

/* ---------------------------------------------------------------- *
 *  HUD & screens
 * ---------------------------------------------------------------- */
static void drawHUD(const Game *g)
{
    char line[128];
    int w;
    if (g->state == ST_TITLE) return;

    sprintf(line, " SCORE %06d ", g->score);
    cellText(1, 0, line, C_UIFG, C_UIBG);
    w = (int)strlen(line);
    sprintf(line, " COIN %03d ", g->coins);
    cellText(1 + w + 1, 0, line, C_UIACC, C_UIBG);
    w += (int)strlen(line) + 2;
    sprintf(line, " BEST %06d ", g->best);
    cellText(1 + w, 0, line, C_UIFG, C_UIBG);
    w += (int)strlen(line) + 1;
    sprintf(line, " LIFE %s", g->p.lives >= 3 ? "***" : (g->p.lives == 2 ? "**-" : (g->p.lives == 1 ? "*--" : "---")));
    cellText(1 + w, 0, line, C_UIWARN, C_UIBG);

    if (g->p.shield) cellText(1, 1, " SHIELD ", C_UIBG, C_BLUE);
    if (g->p.boost > 0) {
        sprintf(line, " BOOST %.1fs ", g->p.boost);
        cellText(11, 1, line, C_UIBG, C_BOOST);
    }
    if (g->p.fly > 0) {
        sprintf(line, " FLY %.1fs ", g->p.fly);
        cellText(26, 1, line, C_UIBG, C_WING);
    }
    if (g->state == ST_PAUSE) {
        cellBox(44, 12, 32, 4, C_UIFG, C_UIBG);
        cellTextC(13, "PAUSED", C_UIACC, C_UIBG);
        cellTextC(14, "P resume   Q quit", C_UIFG, C_UIBG);
    }
}

static void drawTitle(void)
{
    cellBox(34, 9, 52, 13, C_UIFG, C_UIBG);
    cellTextC(10, "N A O W A   R U N", C_UIACC, C_UIBG);
    cellTextC(11, "evolved milk baby runner", C_UIFG, C_UIBG);
    cellTextC(13, "< > / A D    change lane", C_UIFG, C_UIBG);
    cellTextC(14, "UP / W / SPACE    jump", C_UIFG, C_UIBG);
    cellTextC(15, "DOWN / S        slide", C_UIFG, C_UIBG);
    cellTextC(16, "grab BOOST / WING / SHIELD", C_UIACC, C_UIBG);
    cellTextC(19, "SPACE to start", C_UIACC, C_UIBG);
}

static void drawOver(const Game *g)
{
    char buf[64];
    cellBox(34, 10, 52, 10, C_UIFG, C_UIBG);
    cellTextC(11, "GAME OVER", C_UIWARN, C_UIBG);
    sprintf(buf, "SCORE %06d", g->score);
    cellTextC(13, buf, C_UIFG, C_UIBG);
    sprintf(buf, "BEST  %06d", g->best);
    cellTextC(14, buf, C_UIACC, C_UIBG);
    if (g->best > 0 && g->score >= g->best)
        cellTextC(15, "* NEW RECORD *", C_UIACC, C_UIBG);
    cellTextC(17, "R restart    Q quit", C_UIFG, C_UIBG);
}

static void drawFrame(const Game *g)
{
    rasterize();
    drawHUD(g);
    if (g->state == ST_TITLE) drawTitle();
    if (g->state == ST_OVER) drawOver(g);
}

/* ---------------------------------------------------------------- *
 *  bot (demo mode / screenshots)
 * ---------------------------------------------------------------- */
static void botThink(Game *g)
{
    Player *p = &g->p;
    float best = 1e9f;
    int type = -1, i;

    for (i = 0; i < MAX_OBJ; i++) {
        Obj *o = &g->obj[i];
        if (!o->alive || o->type == OB_COIN || o->type == OB_SHIELD ||
            o->type == OB_BOOST || o->type == OB_FLY) continue;
        if (o->lane != p->lane) continue;
        if (o->d > -0.6f && o->d < best) { best = o->d; type = o->type; }
    }
    if (type < 0) return;

    if (type == OB_CARTON && best < 1.9f) { doJump(g); return; }
    if (type == OB_GATE && best < 1.5f) { doSlide(g); return; }
    if (type == OB_CUP && best < 3.6f) {
        int cand[2], n = 0, k, pick = -1;
        float pickD = -1;
        for (k = 0; k < 3; k++) if (k != p->lane) cand[n++] = k;
        for (k = 0; k < n; k++) {
            int l = cand[k], j;
            float nearest = 99.0f;
            for (j = 0; j < MAX_OBJ; j++) {
                Obj *o = &g->obj[j];
                if (!o->alive || o->type == OB_COIN || o->type == OB_SHIELD ||
            o->type == OB_BOOST || o->type == OB_FLY) continue;
                if (o->lane != l) continue;
                if (o->d > -0.4f && o->d < nearest) nearest = o->d;
            }
            if (nearest > pickD) { pickD = nearest; pick = l; }
        }
        if (pick >= 0 && pickD > 1.2f) p->lane = pick;
    }
}

/* ---------------------------------------------------------------- *
 *  main loop
 * ---------------------------------------------------------------- */
static void saveBest(Game *g)
{
    FILE *f = fopen("naowa_best.txt", "w");
    if (f) { fprintf(f, "%d\n", g->best); fclose(f); }
}
static int loadBest(void)
{
    FILE *f = fopen("naowa_best.txt", "r");
    int v = 0;
    if (!f) return 0;
    if (fscanf(f, "%d", &v) != 1) v = 0;
    fclose(f);
    return v;
}

static void handleKey(Game *g, int k, int demo, int *running)
{
    if (k == 'q' || k == 27) { *running = 0; return; }

    if (g->state == ST_TITLE) {
        if (k == ' ' || k == '\r' || k == '\n' || k == 'w' || k == 'd' || k == 'a' || k == 's') {
            g->state = ST_PLAY;
            g->t = 0;
            g->nextObstacle = g->dist + 6.0f;
            g->nextCoin = g->dist + 3.0f;
        }
        return;
    }
    if (g->state == ST_OVER) {
        if (k == 'r' || k == ' ') {
            int best = g->best;
            gameReset(g, 1);
            g->best = best;
            g->state = ST_PLAY;
        }
        return;
    }
    if (k == 'p') { g->state = (g->state == ST_PLAY) ? ST_PAUSE : ST_PLAY; return; }
    if (g->state == ST_PAUSE) return;

    switch (k) {
    case 'a': case 'A': if (g->p.lane > 0) g->p.lane--; break;
    case 'd': case 'D': if (g->p.lane < 2) g->p.lane++; break;
    case 'w': case 'W': case ' ': doJump(g); break;
    case 's': case 'S': doSlide(g); break;
    default: break;
    }
    (void)demo;
}

static void runGame(int demo)
{
    static Game g;
    int running = 1;
    double last, now, acc = 0;
    const double frame = 1.0 / 30.0;

    buildColorTables();
    fitConsole(PX_W, CELL_H + 1);
    consoleOn();
    atexit(consoleOff);

    srand((unsigned)nowSec());
    gameReset(&g, 0);
    g.best = loadBest();
    if (demo) g.state = ST_PLAY;

    last = nowSec();
    while (running) {
        int k;
        now = nowSec();
        acc = now - last;
        last = now;
        if (acc > 0.12) acc = 0.12;

        while ((k = readKey()) != 0) handleKey(&g, k, demo, &running);
        if (!running) break;

        if (demo) {
            if (g.state == ST_OVER) {
                int best = g.best;
                gameReset(&g, 1);
                g.best = best;
                g.state = ST_PLAY;
            }
            botThink(&g);
        }
        gameUpdate(&g, (float)acc);
        renderScene(&g);
        drawFrame(&g);
        present();

        {
            double used = nowSec() - now;
            if (used < frame) sleepMs((int)((frame - used) * 1000.0));
        }
    }
    saveBest(&g);
}

/* ---------------------------------------------------------------- *
 *  screenshot scenes
 * ---------------------------------------------------------------- */
static void sceneCover(Game *g)
{
    int i;
    gameReset(g, 0);
    g->state = ST_PLAY;
    g->t = 1.35f;
    g->dist = 62.0f;
    g->speed = 11.0f;
    g->score = 1284;
    g->coins = 17;
    g->best = 2048;
    g->p.lane = 1;
    g->p.x = laneXAt(FLOOR_Y, 1);
    g->p.jumpY = 8.0f;
    g->p.vy = 0.0f;
    g->p.lives = 3;
    g->p.boost = 3.2f;
    memset(g->obj, 0, sizeof(g->obj));
    spawnObject(g, OB_CARTON, 0, 1.05f);
    spawnObject(g, OB_CUP, 2, 2.05f);
    spawnObject(g, OB_GATE, 1, 4.30f);
    spawnObject(g, OB_COIN, 1, 3.30f);
    spawnObject(g, OB_COIN, 1, 4.20f);
    spawnObject(g, OB_COIN, 1, 5.10f);
    spawnObject(g, OB_COIN, 0, 3.60f);
    spawnObject(g, OB_COIN, 2, 4.80f);
    spawnObject(g, OB_SHIELD, 0, 6.60f);
    spawnObject(g, OB_BOOST, 1, 6.10f);
    spawnObject(g, OB_FLY, 1, 7.90f);
    for (i = 0; i < 9; i++) spawnObject(g, OB_COIN, 1, 9.0f + i * 1.15f);
}

static void scenePlay(Game *g)
{
    int i;
    gameReset(g, 0);
    g->state = ST_PLAY;
    g->t = 3.0f;
    g->dist = 180.0f;
    g->speed = 16.0f;
    g->score = 4820;
    g->coins = 63;
    g->best = 6712;
    g->p.lane = 1;
    g->p.x = laneXAt(FLOOR_Y, 1);
    g->p.slide = 0.30f;
    g->p.lives = 2;
    g->p.shield = 1;
    g->p.fly = 4.0f;
    memset(g->obj, 0, sizeof(g->obj));
    spawnObject(g, OB_GATE, 1, 1.05f);
    spawnObject(g, OB_CUP, 2, 2.30f);
    spawnObject(g, OB_CARTON, 0, 1.25f);
    spawnObject(g, OB_CARTON, 2, 6.20f);
    spawnObject(g, OB_GATE, 0, 7.40f);
    spawnObject(g, OB_COIN, 2, 1.40f);
    spawnObject(g, OB_COIN, 0, 4.60f);
    spawnObject(g, OB_COIN, 0, 5.50f);
    spawnObject(g, OB_BOOST, 1, 5.20f);
    spawnObject(g, OB_FLY, 0, 4.10f);
    for (i = 0; i < 6; i++) spawnObject(g, OB_COIN, 1, 4.0f + i * 1.05f);
}

static void sceneOver(Game *g)
{
    int i;
    scenePlay(g);
    g->state = ST_OVER;
    g->score = 9134;
    g->best = 9134;
    g->p.lives = 0;
    g->t = 1.0f;
    for (i = 0; i < 12; i++)
        spawnParticles(g, CX, 40.0f, 1, C_PINKD, 80.0f);
}

static void makeShots(const char *prefix, int sc)
{
    static Game g;
    char path[512];
    buildColorTables();

    sceneCover(&g); renderScene(&g); drawFrame(&g);
    sprintf(path, "%s_1_cover.bmp", prefix);  writeShot(path, sc > 1 ? 2 : 1);

    scenePlay(&g);  renderScene(&g); drawFrame(&g);
    sprintf(path, "%s_2_play.bmp", prefix);   writeShot(path, sc > 1 ? 2 : 1);

    sceneOver(&g);  renderScene(&g); drawFrame(&g);
    sprintf(path, "%s_3_over.bmp", prefix);   writeShot(path, sc > 1 ? 2 : 1);

    gameReset(&g, 0); renderScene(&g); drawFrame(&g);
    sprintf(path, "%s_4_title.bmp", prefix);  writeShot(path, sc > 1 ? 2 : 1);
}

/* dev tool: the three obstacles on a neutral studio backdrop, blown up,
 * so the art can be judged without a live terminal. */
static void makeObstacleSheet(const char *prefix, int sc)
{
    int x, y;
    char path[512];
    buildColorTables();

    for (y = 0; y < FBH; y++) {
        float ly = (y + 0.5f) / SS;
        RGB rowc;
        if (ly < 44.0f) rowc = cmix(c3(C_SKY5), c3(C_SKY2), ly / 44.0f);
        else rowc = cmix(c3(C_SAND), c3(C_ROADD), (ly - 44.0f) / 28.0f);
        for (x = 0; x < FBW; x++) setSS(x, y, rowc);
    }
    drawCarton(26.0f, 62.0f, 2.35f);
    drawBobaCup(60.0f, 62.0f, 1.95f);
    drawGate(97.0f, 62.0f, 1.40f);

    sprintf(path, "%s_obstacles.bmp", prefix);
    writeShot(path, sc < 1 ? 6 : sc);
}

/* dev tool: average scene cost, so art changes can be checked against the
 * 30 fps budget without staring at a choppy terminal. */
static void benchScene(int n)
{
    static Game g;
    int i;
    double t0, t1;
    buildColorTables();
    scenePlay(&g);
    renderScene(&g); drawFrame(&g);
    t0 = nowSec();
    for (i = 0; i < n; i++) { renderScene(&g); drawFrame(&g); }
    t1 = nowSec();
    printf("bench %d frames  %.2f ms/frame  (%.1f fps)\n",
           n, (t1 - t0) * 1000.0 / (double)n, (double)n / (t1 - t0));
}

static void selftest(void)
{
    static Game g;
    int frames = 30 * 90, i, deaths = 0, maxScore = 0, runs = 0, sumScore = 0;
    float dt = 1.0f / 30.0f;
    srand(12345);
    gameReset(&g, 0);
    g.state = ST_PLAY;
    for (i = 0; i < frames; i++) {
        int before = g.p.lives;
        botThink(&g);
        gameUpdate(&g, dt);
        renderScene(&g);
        drawFrame(&g);
        if (g.p.lives < before) deaths++;
        if (g.state == ST_OVER) {
            if (g.score > maxScore) maxScore = g.score;
            sumScore += g.score;
            runs++;
            printf("  run %2d: score %5d  coins %3d  dist %.1f\n", runs, g.score, g.coins, g.dist);
            gameReset(&g, 1);
            g.state = ST_PLAY;
        }
    }
    printf("frames %d  dist %.0f  score %d  coins %d  best %d  hits %d  runs %d\n",
           frames, g.dist, g.score, g.coins, g.best, deaths, runs);
    printf("avg score %d\n", runs ? sumScore / runs : 0);
    printf("objects alive: ");
    for (i = 0; i < MAX_OBJ; i++) if (g.obj[i].alive) printf("%d ", i);
    printf("\n");
    printf("selftest done\n");
}

static void dumpText(void)
{
    static Game g;
    int y, x;
    buildColorTables();
    sceneCover(&g);
    renderScene(&g);
    drawFrame(&g);
    printf("cells %dx%d\n", PX_W, CELL_H);
    for (y = 0; y < CELL_H; y++) {
        for (x = 0; x < PX_W; x++) {
            Cell c = cells[y][x];
            putchar(c.ch ? c.ch : '#');
        }
        putchar('|');
        putchar('\n');
    }
}

/* quick sanity check for the art pipeline */
static void renderCheck(void)
{
    static Game g;
    int x, y, c, dark = 0, bright = 0, uniq = 0;
    unsigned long sum[3];
    static unsigned char seen[4096];
    memset(seen, 0, sizeof(seen));
    sceneCover(&g);
    renderScene(&g);
    rasterize();
    sum[0] = sum[1] = sum[2] = 0;
    for (y = 0; y < PX_H; y++)
        for (x = 0; x < PX_W; x++) {
            int lum = (pxr[y][x][0] * 30 + pxr[y][x][1] * 59 + pxr[y][x][2] * 11) / 100;
            sum[0] += pxr[y][x][0];
            sum[1] += pxr[y][x][1];
            sum[2] += pxr[y][x][2];
            if (lum < 24) dark++;
            if (lum > 236) bright++;
            c = ((pxr[y][x][0] >> 4) << 8) | ((pxr[y][x][1] >> 4) << 4) | (pxr[y][x][2] >> 4);
            if (!seen[c]) { seen[c] = 1; uniq++; }
        }
    printf("canvas      %dx%d  (supersampled %dx%d, %dx AA)\n", PX_W, PX_H, FBW, FBH, SS);
    printf("mean rgb    %lu %lu %lu\n", sum[0] / (PX_W * PX_H), sum[1] / (PX_W * PX_H), sum[2] / (PX_W * PX_H));
    printf("dark px %d  blown px %d  colour buckets %d\n", dark, bright, uniq);
    printf("render check ok\n");
}

int main(int argc, char **argv)
{
    buildColorTables();
    {
        int i;
        for (i = 1; i < argc; i++) {
            if (strcmp(argv[i], "--tc") == 0) g_truecolor = 1;
            if (strcmp(argv[i], "--256") == 0) g_truecolor = 0;
        }
#ifndef _WIN32
        {
            const char *ct = getenv("COLORTERM");
            if (ct && (strstr(ct, "truecolor") || strstr(ct, "24bit"))) g_truecolor = 1;
        }
#endif
    }
    if (argc > 1 && strcmp(argv[1], "--check") == 0) {
        renderCheck();
        return 0;
    }
    if (argc > 1 && strcmp(argv[1], "--selftest") == 0) {
        selftest();
        return 0;
    }
    if (argc > 1 && strcmp(argv[1], "--dump") == 0) {
        dumpText();
        return 0;
    }
    if (argc > 1 && strcmp(argv[1], "--shots") == 0) {
        makeShots(argc > 2 ? argv[2] : "shot", argc > 3 ? atoi(argv[3]) : 6);
        return 0;
    }
    if (argc > 1 && strcmp(argv[1], "--obstacles") == 0) {
        makeObstacleSheet(argc > 2 ? argv[2] : "obst", argc > 3 ? atoi(argv[3]) : 6);
        return 0;
    }
    if (argc > 1 && strcmp(argv[1], "--bench") == 0) {
        benchScene(argc > 2 ? atoi(argv[2]) : 200);
        return 0;
    }
    runGame(argc > 1 && strcmp(argv[1], "--demo") == 0);
    return 0;
}
