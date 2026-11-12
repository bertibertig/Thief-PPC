// Thief PPC: lgd3d's primitives (x:\prj\tech\libsrc\lgd3d\d6Prim_s.cpp).
//
// cD6Primitives turns fans of r3s_points into D3DTLVERTEX
// (ReservePolySlots 0x006269A0) and draws them (DrawPoly 0x006269F0,
// DrawPrimitive TRIANGLEFAN). A vertex (Trifan 0x00626FF0, LitTrifan
// 0x00627160): the screen position sx, sy (16.16) plus half a pixel,
// clamped to the canvas' clip rectangle, times 1/65536, plus the
// offsets; z = z1 - w * z2 clamped to 0..1 (or the 2D z); rhw = w; the
// colour white with the states' alpha, or the light i in all three
// components; u, v as they are.
//
// The port fills RAVE vertices the same way and draws the fan's
// triangles one by one (QADrawTriTexture, QADrawTriGouraud). RAVE takes
// u/w and v/w, and the light as the texture's modulation (kd). The half
// pixel is left out: the ATI engine samples at the pixel centres where
// Direct3D 6 samples at the corners (Siedler4-PPC findings, "Hardware
// landscape").

#include "d6_.h"

double z_near = 1.0, z_far = 200.0, z1, z2, z2d, w2d = 1.0, zbias;
static int s_bFlat2d;                      // 0x00AA4CE0: 2D polygons at z2d
static float s_fClipRight, s_fClipBottom;  // lgd3d_clip (0x00AA0BF8)

// cD6Primitives::StartFrame (0x006268F0)
void D6PrimStartFrame(void)
{
    s_fClipRight = (float)g_nD6Width;
    s_fClipBottom = (float)g_nD6Height;
}

// Dromed.exe 0x0061D350
void lgd3d_set_znearfar(double znear, double zfar)
{
    double k = zfar / (zfar - znear);

    z_near = znear;
    z_far = zfar;
    z2 = znear * k;
    z1 = k - zbias;
}

// Dromed.exe 0x0061D580
void lgd3d_set_z(float z)
{
    float value = (float)z1 - (float)z2 / z;

    z2d = value > 1.0f ? 1.0 : value < 0.0f ? 0.0 : (double)value;
    w2d = 1.0 / z;
}

static inline void Position(const r3s_point *p, float *x, float *y, float *z, float *invW)
{
    float sx = p->grp.sx * (1.0f / 65536.0f), sy = p->grp.sy * (1.0f / 65536.0f);

    *x = sx < 0.0f ? 0.0f : sx > s_fClipRight ? s_fClipRight : sx;
    *y = sy < 0.0f ? 0.0f : sy > s_fClipBottom ? s_fClipBottom : sy;
    if (s_bFlat2d) {
        *z = (float)z2d;
    } else {
        float value = (float)z1 - p->grp.w * (float)z2;

        *z = value > 1.0f ? 1.0f : value < 0.0f ? 0.0f : value;
    }
    *invW = p->grp.w;
}

#define MAX_FAN 64

static int TexturedFan(int n, r3s_phandle *vlist, int lit)
{
    TQAVTexture v[MAX_FAN];
    float alpha;
    int i;

    if (g_pD6Context == NULL || n < 3 || n > MAX_FAN)
        return 0;
    if (!D6StatesTextured())
        return 0;
    alpha = D6StatesApply(TRUE, lit);
    for (i = 0; i < n; ++i) {
        const r3s_point *p = vlist[i];
        TQAVTexture *q = &v[i];
        float light = lit ? p->grp.i : 1.0f;

        Position(p, &q->x, &q->y, &q->z, &q->invW);
        q->r = q->g = q->b = 1.0f;
        q->a = alpha;
        q->uOverW = p->grp.u * p->grp.w;
        q->vOverW = p->grp.v * p->grp.w;
        q->kd_r = q->kd_g = q->kd_b = light < 0.0f ? 0.0f : light > 1.0f ? 1.0f : light;
        q->ks_r = q->ks_g = q->ks_b = 0.0f;
    }
    for (i = 1; i + 1 < n; ++i)
        QADrawTriTexture(g_pD6Context, &v[0], &v[i], &v[i + 1], kQATriFlags_None);
    lgd3d_stats.triangles += n - 2;
    return 0;
}

static int SolidFan(int n, r3s_phandle *vlist, int shaded)
{
    TQAVGouraud v[MAX_FAN];
    float alpha;
    int i;

    if (g_pD6Context == NULL || n < 3 || n > MAX_FAN)
        return 0;
    alpha = D6StatesApply(FALSE, FALSE);
    for (i = 0; i < n; ++i) {
        const r3s_point *p = vlist[i];
        TQAVGouraud *q = &v[i];
        float light = shaded ? (p->grp.i < 0.0f ? 0.0f : p->grp.i > 1.0f ? 1.0f : p->grp.i) : 1.0f;

        Position(p, &q->x, &q->y, &q->z, &q->invW);
        q->r = g_fD6Colour[0] * light;
        q->g = g_fD6Colour[1] * light;
        q->b = g_fD6Colour[2] * light;
        q->a = alpha;
    }
    for (i = 1; i + 1 < n; ++i)
        QADrawTriGouraud(g_pD6Context, &v[0], &v[i], &v[i + 1], kQATriFlags_None);
    lgd3d_stats.triangles += n - 2;
    return 0;
}

// cD6Primitives::Trifan (0x00626FF0)
int lgd3d_trifan(int n, r3s_phandle *vlist)
{
    return TexturedFan(n, vlist, FALSE);
}

// cD6Primitives::LitTrifan (0x00627160)
int lgd3d_lit_trifan(int n, r3s_phandle *vlist)
{
    return TexturedFan(n, vlist, TRUE);
}

// cD6Primitives::Poly (0x00626A90)
int lgd3d_poly(int n, r3s_phandle *vlist)
{
    return SolidFan(n, vlist, FALSE);
}

// cD6Primitives::SPoly (0x00626BF0)
int lgd3d_spoly(int n, r3s_phandle *vlist)
{
    return SolidFan(n, vlist, TRUE);
}
