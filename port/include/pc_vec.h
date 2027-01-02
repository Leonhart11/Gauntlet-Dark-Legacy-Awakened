/* The small vector functions of fakelib.c, mathfunc.c and mtx.c that sDrawGeom (pb_objregs.cpp) calls a dozen times for every
 * corner it draws, here as inline ones: the same steps in the same order, so the same results to the last bit. Only for that
 * file, which includes this after all other headers. */
#ifndef PC_VEC_H
#define PC_VEC_H

#ifdef __cplusplus
extern "C" {
#endif
struct DrawVtx;
int gx_pc_strip(const struct DrawVtx* v, int n, int two_uv);   /* gx.c: a whole strip at once; 0: not with this vertex format */
#ifdef __cplusplus
}
#endif

#define PC_VEC static inline __attribute__((always_inline))
PC_VEC f32 pcv_InnerProduct(const f32* a, const f32* b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
PC_VEC void pcv_DivVectorXYZ(f32* o, const f32* a, f32 q) { o[0] = a[0] / q; o[1] = a[1] / q; o[2] = a[2] / q; }
PC_VEC void pcv_DivVector(f32* o, const f32* a, f32 q) { o[0] = a[0] / q; o[1] = a[1] / q; o[2] = a[2] / q; o[3] = a[3] / q; }
PC_VEC void pcv_MulVectorXYZ(f32* o, const f32* a, const f32* b) { o[0] = a[0] * b[0]; o[1] = a[1] * b[1]; o[2] = a[2] * b[2]; }
PC_VEC void pcv_MulVector(f32* o, const f32* a, const f32* b) { o[0] = a[0] * b[0]; o[1] = a[1] * b[1]; o[2] = a[2] * b[2]; o[3] = a[3] * b[3]; }
PC_VEC void pcv_SubVector(f32* o, const f32* a, const f32* b) { o[0] = a[0] - b[0]; o[1] = a[1] - b[1]; o[2] = a[2] - b[2]; o[3] = a[3] - b[3]; }
PC_VEC void pcv_AddVector(f32* o, const f32* a, const f32* b) { o[0] = a[0] + b[0]; o[1] = a[1] + b[1]; o[2] = a[2] + b[2]; o[3] = a[3] + b[3]; }
PC_VEC void pcv_ScaleVectorXYZ(f32* o, const f32* a, f32 s) { o[0] = a[0] * s; o[1] = a[1] * s; o[2] = a[2] * s; }
PC_VEC void pcv_ScaleVector(f32* o, const f32* a, f32 s) { o[0] = a[0] * s; o[1] = a[1] * s; o[2] = a[2] * s; o[3] = a[3] * s; }
PC_VEC void pcv_FTOI0Vector(s32* o, const f32* a) { o[0] = (s32)a[0]; o[1] = (s32)a[1]; o[2] = (s32)a[2]; o[3] = (s32)a[3]; }
PC_VEC void pcv_CopyVector(f32* o, const f32* a) { __builtin_memcpy(o, a, 16); }
PC_VEC void pcv_ClampVector(f32* o, const f32* a, f32 min, f32 max) {
    int i;
    __builtin_memmove(o, a, 16);
    for (i = 0; i < 3; i++) if (o[i] < min) o[i] = min;
    for (i = 0; i < 3; i++) if (o[i] > max) o[i] = max;
}
PC_VEC void pcv_MultVec(f32* o, f32 (*m)[4], const f32* a) {
    f32 x = a[0], y = a[1], z = a[2];
    o[0] = m[0][0] * x + m[0][1] * y + m[0][2] * z + m[0][3];
    o[1] = m[1][0] * x + m[1][1] * y + m[1][2] * z + m[1][3];
    o[2] = m[2][0] * x + m[2][1] * y + m[2][2] * z + m[2][3];
}
#define sceVu0InnerProduct pcv_InnerProduct
#define sceVu0DivVectorXYZ pcv_DivVectorXYZ
#define sceVu0DivVector pcv_DivVector
#define sceVu0MulVectorXYZ pcv_MulVectorXYZ
#define sceVu0MulVector pcv_MulVector
#define sceVu0SubVector pcv_SubVector
#define sceVu0AddVector pcv_AddVector
#define sceVu0ScaleVectorXYZ pcv_ScaleVectorXYZ
#define sceVu0ScaleVector pcv_ScaleVector
#define sceVu0FTOI0Vector pcv_FTOI0Vector
#define sceVu0CopyVector pcv_CopyVector
#define sceVu0ClampVector pcv_ClampVector
#define sceSamp0MultVec pcv_MultVec
#endif
