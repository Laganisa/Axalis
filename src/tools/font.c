#include "tools/_font.h"
#include "tools/_virtio.h"
#include "tools/_utils.h"
#include "global/_io.h"
#include "manage/_gm.h"

#pragma region logo

const uint32_t logo_sgn[LOGO_HEIGHT][LOGO_WIDTH / 8U] = {0};

#pragma endregion

#pragma region ascii

const uint32_t font_MISS[8] = {
    0xFFFFFFFF,
    0xF000000F,
    0xF0FFFF0F,
    0xF0F00F0F,
    0xF0F00F0F,
    0xFF0FF0FF,
    0xF000000F,
    0xFFFFFFFF};

const uint32_t font_NULL[8] = {
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000};

const uint32_t font_EXCL[8] = {
    0x000FF000,
    0x000FF000,
    0x000FF000,
    0x000FF000,
    0x00000000,
    0x000FF000,
    0x00000000,
    0x00000000};

const uint32_t font_DBLQ[8] = {
    0x00F0F000,
    0x00F0F000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000};

const uint32_t font_HASH[8] = {
    0x00F00F00,
    0x0FFFFFF0,
    0x00F00F00,
    0x00F00F00,
    0x0FFFFFF0,
    0x00F00F00,
    0x00000000,
    0x00000000};

const uint32_t font_DLRS[8] = {
    0x000F0000,
    0x00FFFFF0,
    0x0F0F0000,
    0x00FFFF00,
    0x000F00F0,
    0x0FFFFF00,
    0x000F0000,
    0x00000000};

const uint32_t font_PERC[8] = {
    0x0FF000F0,
    0x0FF00F00,
    0x0000F000,
    0x000F0000,
    0x00F00FF0,
    0x0F000FF0,
    0x00000000,
    0x00000000};

const uint32_t font_AMPR[8] = {
    0x00FFF000,
    0x0F000F00,
    0x00F0F000,
    0x00FF0000,
    0x0F00F000,
    0x0FFF0F00,
    0x00000000,
    0x00000000};

const uint32_t font_APOS[8] = {
    0x000F0000,
    0x000F0000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000};

const uint32_t font_LPAR[8] = {
    0x000FF000,
    0x00F00000,
    0x00F00000,
    0x00F00000,
    0x00F00000,
    0x000FF000,
    0x00000000,
    0x00000000};

const uint32_t font_RPAR[8] = {
    0x000FF000,
    0x00000F00,
    0x00000F00,
    0x00000F00,
    0x00000F00,
    0x000FF000,
    0x00000000,
    0x00000000};

const uint32_t font_ASTR[8] = {
    0x000F0000,
    0x00F0F000,
    0x000F0000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000};

const uint32_t font_PLUS[8] = {
    0x000F0000,
    0x000F0000,
    0x0FFFFF00,
    0x000F0000,
    0x000F0000,
    0x00000000,
    0x00000000,
    0x00000000};

const uint32_t font_COMM[8] = {
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x000FF000,
    0x000FF000,
    0x0000F000,
    0x00000000};

const uint32_t font_MINS[8] = {
    0x00000000,
    0x00000000,
    0x00FFFF00,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000};

const uint32_t font_DOTS[8] = {
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x000FF000,
    0x000FF000,
    0x00000000,
    0x00000000};

const uint32_t font_SLSH[8] = {
    0x000000F0,
    0x00000FF0,
    0x0000FF00,
    0x000FF000,
    0x00FF0000,
    0x0FF00000,
    0x00000000,
    0x00000000};

const uint32_t font_0[8] = {
    0x000FF000,
    0x00F00F00,
    0x00F0FF00,
    0x00FF0F00,
    0x00F00F00,
    0x000FF000,
    0x00000000,
    0x00000000};

const uint32_t font_1[8] = {
    0x000FF000,
    0x00FFF000,
    0x0000F000,
    0x0000F000,
    0x0000F000,
    0x00FFFFF0,
    0x00000000,
    0x00000000};

const uint32_t font_2[8] = {
    0x00FFF000,
    0x0F000F00,
    0x0000F000,
    0x000F0000,
    0x00F00000,
    0x0FFFFFF0,
    0x00000000,
    0x00000000};

const uint32_t font_3[8] = {
    0x00FFF000,
    0x00000F00,
    0x00000F00,
    0x00FFF000,
    0x00000F00,
    0x00FFF000,
    0x00000000,
    0x00000000};

const uint32_t font_4[8] = {
    0x00F0F000,
    0x00F0F000,
    0x0F00F000,
    0x0FFFFFF0,
    0x0000F000,
    0x0000F000,
    0x00000000,
    0x00000000};

const uint32_t font_5[8] = {
    0x00FFFFF0,
    0x00F00000,
    0x000FFF00,
    0x000000F0,
    0x00F000F0,
    0x000FFF00,
    0x00000000,
    0x00000000};

const uint32_t font_6[8] = {
    0x00FFFF00,
    0x0F000000,
    0x0FFFF000,
    0x0F000F00,
    0x0F000F00,
    0x00FFF000,
    0x00000000,
    0x00000000};

const uint32_t font_7[8] = {
    0x0FFFFF00,
    0x00000F00,
    0x0000F000,
    0x000F0000,
    0x000F0000,
    0x000F0000,
    0x00000000,
    0x00000000};

const uint32_t font_8[8] = {
    0x00FFF000,
    0x0F000F00,
    0x00FFF000,
    0x0F000F00,
    0x0F000F00,
    0x00FFF000,
    0x00000000,
    0x00000000};

const uint32_t font_9[8] = {
    0x00FFF000,
    0x0F000F00,
    0x00FFFF00,
    0x00000F00,
    0x0F000F00,
    0x00FFF000,
    0x00000000,
    0x00000000};

const uint32_t font_COLN[8] = {
    0x000FF000,
    0x000FF000,
    0x00000000,
    0x000FF000,
    0x000FF000,
    0x00000000,
    0x00000000,
    0x00000000};

const uint32_t font_SCLN[8] = {
    0x000FF000,
    0x000FF000,
    0x00000000,
    0x000FF000,
    0x000FF000,
    0x0000F000,
    0x00000000,
    0x00000000};

const uint32_t font_LESS[8] = {
    0x000FFF00,
    0x00FF0000,
    0x0FF00000,
    0x00FF0000,
    0x000FFF00,
    0x00000000,
    0x00000000,
    0x00000000};

const uint32_t font_EQUL[8] = {
    0x00000000,
    0x0FFFFFF0,
    0x00000000,
    0x00000000,
    0x0FFFFFF0,
    0x00000000,
    0x00000000,
    0x00000000};

const uint32_t font_GRTR[8] = {
    0x00FFF000,
    0x0000FF00,
    0x00000FF0,
    0x0000FF00,
    0x00FFF000,
    0x00000000,
    0x00000000,
    0x00000000};

const uint32_t font_QUES[8] = {
    0x000FF000,
    0x0000FF00,
    0x000FF000,
    0x00000000,
    0x000FF000,
    0x00000000,
    0x00000000,
    0x00000000};

const uint32_t font_ATSN[8] = {
    0x00FFFF00,
    0x0F0000F0,
    0x0F0FF0F0,
    0x0F0FFF00,
    0x0F000000,
    0x00FFFFF0,
    0x00000000,
    0x00000000};

const uint32_t font_A[8] = {
    0x000FF000,
    0x00FFFF00,
    0x0FF00FF0,
    0x0FFFFFF0,
    0x0F0000F0,
    0x0F0000F0,
    0x00000000,
    0x00000000};

const uint32_t font_B[8] = {
    0x0FFFFF00,
    0x0F0000F0,
    0x0FFFFF00,
    0x0F0000F0,
    0x0F0000F0,
    0x0FFFFF00,
    0x00000000,
    0x00000000};

const uint32_t font_C[8] = {
    0x00FFFFF0,
    0x0FF00000,
    0x0F000000,
    0x0F000000,
    0x0FF00000,
    0x00FFFFF0,
    0x00000000,
    0x00000000};

const uint32_t font_D[8] = {
    0x0FFFFF00,
    0x0F0000F0,
    0x0F0000F0,
    0x0F0000F0,
    0x0F0000F0,
    0x0FFFFF00,
    0x00000000,
    0x00000000};

const uint32_t font_E[8] = {
    0x0FFFFFF0,
    0x0F000000,
    0x0FFFFFF0,
    0x0F000000,
    0x0F000000,
    0x0FFFFFF0,
    0x00000000,
    0x00000000};

const uint32_t font_F[8] = {
    0x0FFFFFF0,
    0x0F000000,
    0x0FFFFFF0,
    0x0F000000,
    0x0F000000,
    0x0F000000,
    0x00000000,
    0x00000000};

const uint32_t font_G[8] = {
    0x00FFFF00,
    0x0FF00000,
    0x0F000000,
    0x0F000FF0,
    0x0FF00FF0,
    0x00FFF0F0,
    0x00000000,
    0x00000000};

const uint32_t font_H[8] = {
    0x0F0000F0,
    0x0F0000F0,
    0x0FFFFFF0,
    0x0F0000F0,
    0x0F0000F0,
    0x0F0000F0,
    0x00000000,
    0x00000000};

const uint32_t font_I[8] = {
    0x0FFFFF00,
    0x000F0000,
    0x000F0000,
    0x000F0000,
    0x000F0000,
    0x0FFFFF00,
    0x00000000,
    0x00000000};

const uint32_t font_J[8] = {
    0x0FFFFF00,
    0x000F0000,
    0x000F0000,
    0x000F0000,
    0x0F0F0000,
    0x0FFF0000,
    0x00000000,
    0x00000000};

const uint32_t font_K[8] = {
    0x0F000FF0,
    0x0F00FF00,
    0x0FFFF000,
    0x0F00FF00,
    0x0F000FF0,
    0x0F0000F0,
    0x00000000,
    0x00000000};

const uint32_t font_L[8] = {
    0x0F000000,
    0x0F000000,
    0x0F000000,
    0x0F000000,
    0x0F000000,
    0x0FFFFFF0,
    0x00000000,
    0x00000000};

const uint32_t font_M[8] = {
    0x0FF000FF,
    0x0FFF0F0F,
    0x0F0FFF0F,
    0x0F00F00F,
    0x0F00000F,
    0x0F00000F,
    0x00000000,
    0x00000000};

const uint32_t font_N[8] = {
    0x0F0000F0,
    0x0FF000F0,
    0x0F0F00F0,
    0x0F00F0F0,
    0x0F000FF0,
    0x0F0000F0,
    0x00000000,
    0x00000000};

const uint32_t font_O[8] = {
    0x00FFFF00,
    0x0F0000F0,
    0x0F0000F0,
    0x0F0000F0,
    0x0F0000F0,
    0x00FFFF00,
    0x00000000,
    0x00000000};

const uint32_t font_P[8] = {
    0x0FFFFF00,
    0x0F0000F0,
    0x0F0000F0,
    0x0FFFFF00,
    0x0F000000,
    0x0F000000,
    0x00000000,
    0x00000000};

const uint32_t font_Q[8] = {
    0x00FFFF00,
    0x0F0000F0,
    0x0F0000F0,
    0x0F00F0F0,
    0x0F000F00,
    0x00FFF0F0,
    0x00000000,
    0x00000000};

const uint32_t font_R[8] = {
    0x0FFFFF00,
    0x0F0000F0,
    0x0F0000F0,
    0x0FFFFF00,
    0x0F0000F0,
    0x0F0000F0,
    0x00000000,
    0x00000000};

const uint32_t font_S[8] = {
    0x00FFFFF0,
    0x0F000000,
    0x00FFFF00,
    0x000000F0,
    0x000000F0,
    0x00FFFF00,
    0x00000000,
    0x00000000};

const uint32_t font_T[8] = {
    0x0FFFFFF0,
    0x000F0000,
    0x000F0000,
    0x000F0000,
    0x000F0000,
    0x000F0000,
    0x00000000,
    0x00000000};

const uint32_t font_U[8] = {
    0x0F0000F0,
    0x0F0000F0,
    0x0F0000F0,
    0x0F0000F0,
    0x0F0000F0,
    0x00FFFF00,
    0x00000000,
    0x00000000};

const uint32_t font_V[8] = {
    0x0F0000F0,
    0x0F0000F0,
    0x0F0000F0,
    0x00F00F00,
    0x00FFFF00,
    0x000FF000,
    0x00000000,
    0x00000000};

const uint32_t font_W[8] = {
    0x0F00000F,
    0x0F00000F,
    0x0F00F00F,
    0x0F0FFF0F,
    0x00FF0FF0,
    0x00F000F0,
    0x00000000,
    0x00000000};

const uint32_t font_X[8] = {
    0x0F0000F0,
    0x0FF00FF0,
    0x00FFFF00,
    0x000FF000,
    0x00F00F00,
    0x0FF00FF0,
    0x00000000,
    0x00000000};

const uint32_t font_Y[8] = {
    0x0F0000F0,
    0x0FF00FF0,
    0x00FFFF00,
    0x000F0000,
    0x000F0000,
    0x000F0000,
    0x00000000,
    0x00000000};

const uint32_t font_Z[8] = {
    0x0FFFFFF0,
    0x00000F00,
    0x0000F000,
    0x000F0000,
    0x00F00000,
    0x0FFFFFF0,
    0x00000000,
    0x00000000};

const uint32_t font_LSBR[8] = {
    0x00FFF000,
    0x00F00000,
    0x00F00000,
    0x00F00000,
    0x00F00000,
    0x00FFF000,
    0x00000000,
    0x00000000};

const uint32_t font_BSLH[8] = {
    0x0F000000,
    0x0FF00000,
    0x00FF0000,
    0x000FF000,
    0x0000FF00,
    0x00000FF0,
    0x00000000,
    0x00000000};

const uint32_t font_RSBR[8] = {
    0x000FFF00,
    0x00000F00,
    0x00000F00,
    0x00000F00,
    0x00000F00,
    0x000FFF00,
    0x00000000,
    0x00000000};

const uint32_t font_CART[8] = {
    0x000F0000,
    0x00FFF000,
    0x00F0F000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000};

const uint32_t font_UNDS[8] = {
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x0FFFFFF0,
    0x00000000,
    0x00000000};

const uint32_t font_GRVE[8] = {
    0x00FF0000,
    0x000FF000,
    0x0000F000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000};

const uint32_t font_a[8] = {
    0x00000000,
    0x00FF0000,
    0x0000F000,
    0x00FFF000,
    0x0F00F000,
    0x00FF0F00,
    0x00000000,
    0x00000000};

const uint32_t font_b[8] = {
    0x00000000,
    0x00F00000,
    0x00F00000,
    0x00FFF000,
    0x00F00F00,
    0x00FFF000,
    0x00000000,
    0x00000000};

const uint32_t font_c[8] = {
    0x00000000,
    0x00000000,
    0x000FFF00,
    0x00F00000,
    0x00F00000,
    0x000FFF00,
    0x00000000,
    0x00000000};

const uint32_t font_d[8] = {
    0x00000000,
    0x00000F00,
    0x00000F00,
    0x000FFF00,
    0x00F00F00,
    0x000FFF00,
    0x00000000,
    0x00000000};

const uint32_t font_e[8] = {
    0x00000000,
    0x000FF000,
    0x00F00F00,
    0x00FFFF00,
    0x00F00000,
    0x000FFF00,
    0x00000000,
    0x00000000};

const uint32_t font_f[8] = {
    0x0000FF00,
    0x000F0000,
    0x000F0000,
    0x00FFF000,
    0x000F0000,
    0x000F0000,
    0x00000000,
    0x00000000};

const uint32_t font_g[8] = {
    0x00000000,
    0x000FF000,
    0x00F00F00,
    0x00F00F00,
    0x000FFF00,
    0x00000F00,
    0x00FFF000,
    0x00000000};

const uint32_t font_h[8] = {
    0x00F00000,
    0x00F00000,
    0x00F00000,
    0x00FFF000,
    0x00F00F00,
    0x00F00F00,
    0x00000000,
    0x00000000};

const uint32_t font_i[8] = {
    0x00000000,
    0x000F0000,
    0x00000000,
    0x000F0000,
    0x000F0000,
    0x000F0000,
    0x00000000,
    0x00000000};

const uint32_t font_j[8] = {
    0x00000000,
    0x000F0000,
    0x00000000,
    0x000F0000,
    0x000F0000,
    0x000F0000,
    0x0FF00000,
    0x00000000};

const uint32_t font_k[8] = {
    0x00F00000,
    0x00F00000,
    0x00F00F00,
    0x00FFF000,
    0x00F0F000,
    0x00F00F00,
    0x00000000,
    0x00000000};

const uint32_t font_l[8] = {
    0x000F0000,
    0x000F0000,
    0x000F0000,
    0x000F0000,
    0x000F0000,
    0x000FF000,
    0x00000000,
    0x00000000};

const uint32_t font_m[8] = {
    0x00000000,
    0x00000000,
    0x00F0F000,
    0x0F0F0F00,
    0x0F0F0F00,
    0x0F0F0F00,
    0x00000000,
    0x00000000};

const uint32_t font_n[8] = {
    0x00000000,
    0x00000000,
    0x000F0000,
    0x00F0F000,
    0x00F0F000,
    0x00F0F000,
    0x00000000,
    0x00000000};

const uint32_t font_o[8] = {
    0x00000000,
    0x00000000,
    0x000FF000,
    0x00F00F00,
    0x00F00F00,
    0x000FF000,
    0x00000000,
    0x00000000};

const uint32_t font_p[8] = {
    0x00000000,
    0x00000000,
    0x000FF000,
    0x00F00F00,
    0x00FFF000,
    0x00F00000,
    0x00F00000,
    0x00000000};

const uint32_t font_q[8] = {
    0x00000000,
    0x00000000,
    0x000FF000,
    0x00F00F00,
    0x000FFF00,
    0x00000F00,
    0x00000F00,
    0x00000000};

const uint32_t font_r[8] = {
    0x00000000,
    0x00000000,
    0x00F00000,
    0x00F0FF00,
    0x00FF0000,
    0x00F00000,
    0x00000000,
    0x00000000};

const uint32_t font_s[8] = {
    0x00000000,
    0x000FFF00,
    0x00F00000,
    0x000FF000,
    0x00000F00,
    0x00FFF000,
    0x00000000,
    0x00000000};

const uint32_t font_t[8] = {
    0x00000000,
    0x000F0000,
    0x00FFF000,
    0x000F0000,
    0x000F0F00,
    0x000FF000,
    0x00000000,
    0x00000000};

const uint32_t font_u[8] = {
    0x00000000,
    0x00000000,
    0x00F00F00,
    0x00F00F00,
    0x00F00F00,
    0x00FFFF00,
    0x00000000,
    0x00000000};

const uint32_t font_v[8] = {
    0x00000000,
    0x00000000,
    0x00F0F000,
    0x00F0F000,
    0x00FFF000,
    0x000F0000,
    0x00000000,
    0x00000000};

const uint32_t font_w[8] = {
    0x00000000,
    0x00000000,
    0x0F0F0F00,
    0x0F0F0F00,
    0x0FFFFF00,
    0x00F0F000,
    0x00000000,
    0x00000000};

const uint32_t font_x[8] = {
    0x00000000,
    0x00000000,
    0x0F000F00,
    0x0FF0FF00,
    0x00FFF000,
    0x0FF0FF00,
    0x00000000,
    0x00000000};

const uint32_t font_y[8] = {
    0x00000000,
    0x00000000,
    0x00F0F000,
    0x00F0F000,
    0x000FF000,
    0x0000F000,
    0x00FF0000,
    0x00000000};

const uint32_t font_z[8] = {
    0x00000000,
    0x00000000,
    0x00FFFF00,
    0x0000F000,
    0x000F0000,
    0x00FFFF00,
    0x00000000,
    0x00000000};

const uint32_t font_LCBR[8] = {
    0x000FF000,
    0x00F00000,
    0x0FF00000,
    0x00F00000,
    0x00F00000,
    0x000FF000,
    0x00000000,
    0x00000000};

const uint32_t font_VBAR[8] = {
    0x000F0000,
    0x000F0000,
    0x000F0000,
    0x000F0000,
    0x000F0000,
    0x000F0000,
    0x000F0000,
    0x000F0000};

const uint32_t font_RCBR[8] = {
    0x000FF000,
    0x00000F00,
    0x00000FF0,
    0x00000F00,
    0x00000F00,
    0x000FF000,
    0x00000000,
    0x00000000};

const uint32_t font_TILD[8] = {
    0x00000000,
    0x00000000,
    0x00F00000,
    0x0F0F00F0,
    0x0F00F0F0,
    0x00000F00,
    0x00000000,
    0x00000000};

#pragma endregion

static const uint32_t *const font_table[128] =
    {
        [32] = font_NULL,
        [33] = font_EXCL,
        [34] = font_DBLQ,
        [35] = font_HASH,
        [36] = font_DLRS,
        [37] = font_PERC,
        [38] = font_AMPR,
        [39] = font_APOS,
        [40] = font_LPAR,
        [41] = font_RPAR,
        [42] = font_ASTR,
        [43] = font_PLUS,
        [44] = font_COMM,
        [45] = font_MINS,
        [46] = font_DOTS,
        [47] = font_SLSH,
        [48] = font_0,
        [49] = font_1,
        [50] = font_2,
        [51] = font_3,
        [52] = font_4,
        [53] = font_5,
        [54] = font_6,
        [55] = font_7,
        [56] = font_8,
        [57] = font_9,
        [58] = font_COLN,
        [59] = font_SCLN,
        [60] = font_LESS,
        [61] = font_EQUL,
        [62] = font_GRTR,
        [63] = font_QUES,
        [64] = font_ATSN,
        [65] = font_A,
        [66] = font_B,
        [67] = font_C,
        [68] = font_D,
        [69] = font_E,
        [70] = font_F,
        [71] = font_G,
        [72] = font_H,
        [73] = font_I,
        [74] = font_J,
        [75] = font_K,
        [76] = font_L,
        [77] = font_M,
        [78] = font_N,
        [79] = font_O,
        [80] = font_P,
        [81] = font_Q,
        [82] = font_R,
        [83] = font_S,
        [84] = font_T,
        [85] = font_U,
        [86] = font_V,
        [87] = font_W,
        [88] = font_X,
        [89] = font_Y,
        [90] = font_Z,
        [91] = font_LSBR,
        [92] = font_BSLH,
        [93] = font_RSBR,
        [94] = font_CART,
        [95] = font_UNDS,
        [96] = font_GRVE,
        [97] = font_a,
        [98] = font_b,
        [99] = font_c,
        [100] = font_d,
        [101] = font_e,
        [102] = font_f,
        [103] = font_g,
        [104] = font_h,
        [105] = font_i,
        [106] = font_j,
        [107] = font_k,
        [108] = font_l,
        [109] = font_m,
        [110] = font_n,
        [111] = font_o,
        [112] = font_p,
        [113] = font_q,
        [114] = font_r,
        [115] = font_s,
        [116] = font_t,
        [117] = font_u,
        [118] = font_v,
        [119] = font_w,
        [120] = font_x,
        [121] = font_y,
        [122] = font_z,
        [123] = font_LCBR,
        [124] = font_VBAR,
        [125] = font_RCBR,
        [126] = font_TILD};

void ltr(uint32_t x,
         uint32_t y,
         char c)
{
    if (x > gpu_display_width || y > gpu_display_height)
        return;

    // 글자 처리
    const uint32_t *glyph;

    if (c >= 33 && c <= 126)
    {
        glyph = font_table[(uint8_t)c];
    }
    else
    {
        glyph = font_MISS;
    }

    for (int row = 0; row < 8; ++row)
    {
        for (int col = 0; col < 8; ++col)
        {
            uint8_t coverage =
                (uint8_t)((glyph[row] >> (4 * (7 - col))) & 0xF);
            gm_pixel_coverage(
                x + col,
                y + row,
                0xFFFFFFFF,
                coverage,
                0,
                0,
                gpu_display_width,
                gpu_display_height);
        }
    }

    if (gpu_resource_flush(
            x,
            y,
            8,
            8) < 0)
    {
        puts("GPU partial flush failed\n");
        return;
    }
}

uint16_t ltrs(uint32_t x,
              uint32_t y,
              const char *string)
{
    return ltrs_color(x, y, string, 0xFFFFFFFF);
}

uint16_t ltrs_color(uint32_t x,
                    uint32_t y,
                    const char *string,
                    uint32_t color)
{
    return ltrs_color_clip(
        x,
        y,
        string,
        color,
        0,
        0,
        gpu_display_width,
        gpu_display_height);
}

uint16_t ltrs_color_clip(
    uint32_t x,
    uint32_t y,
    const char *string,
    uint32_t color,
    uint32_t clip_x,
    uint32_t clip_y,
    uint32_t clip_width,
    uint32_t clip_height)
{
    size_t len = kstrlen(string);
    uint16_t newline_count = 0;
    for (size_t i = 0; i < len; i++)
    {
        if (string[i] == '\n' && newline_count < 0xFFFF)
        {
            newline_count++;
        }
    }

    if (x > gpu_display_width || y > gpu_display_height)
    {
        return newline_count;
    }

    if (len == 0)
    {
        return newline_count;
    }

    uint32_t line_x = x;
    uint32_t line_y = y;
    uint32_t line_width = 0;

    for (size_t i = 0; i < len; i++)
    {
        if (string[i] == '\n')
        {
            if (line_width != 0 &&
                gpu_resource_flush(x, line_y, line_width, 8) < 0)
            {
                puts("GPU partial flush failed\n");
                return newline_count;
            }

            line_x = x;
            line_y += 8;
            line_width = 0;
            continue;
        }

        const uint32_t *glyph;

        // 일반 글자
        if (string[i] >= 33 && string[i] <= 126)
        {
            glyph = font_table[(uint8_t)string[i]];
        }
        // 스패이스
        else if (string[i] == 32 || string[i] == '\0')
        {
            glyph = font_NULL;
        }
        // 맞지 않는 글자
        else
        {
            glyph = font_MISS;
        }

        for (int row = 0; row < 8; ++row)
        {
            for (int col = 0; col < 8; ++col)
            {
                uint8_t coverage =
                    (uint8_t)((glyph[row] >> (4 * (7 - col))) & 0xF);
                gm_pixel_coverage(
                    line_x + col,
                    line_y + row,
                    color,
                    coverage,
                    clip_x,
                    clip_y,
                    clip_width,
                    clip_height);
            }
        }

        line_x += 8;
        line_width += 8;
    }

    if (line_width != 0 &&
        gpu_resource_flush(x, line_y, line_width, 8) < 0)
    {
        puts("GPU partial flush failed\n");
    }

    return newline_count;
}