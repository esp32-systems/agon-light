// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      dspm_mult.h
//      Purpose :   Matrices, multiplied
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

//      a has m rows of n, b n of k, and the answer m of k
static inline int dspm_mult_f32(const float *a,const float *b,float *to,int m,int n,int k) {
    for (int row = 0;row < m;row++) for (int column = 0;column < k;column++) {
        float sum = 0;
        for (int i = 0;i < n;i++) sum += a[row * n + i] * b[i * k + column];
        to[row * k + column] = sum;
    }
    return 0;
}
static inline int dspm_mult_3x3x3_f32(const float *a,const float *b,float *to) { return dspm_mult_f32(a,b,to,3,3,3); }
static inline int dspm_mult_4x4x4_f32(const float *a,const float *b,float *to) { return dspm_mult_f32(a,b,to,4,4,4); }
static inline int dspm_mult_3x3x1_f32(const float *a,const float *b,float *to) { return dspm_mult_f32(a,b,to,3,3,1); }
static inline int dspm_mult_4x4x1_f32(const float *a,const float *b,float *to) { return dspm_mult_f32(a,b,to,4,4,1); }
