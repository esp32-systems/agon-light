// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      mat.h
//      Purpose :   What the firmware uses of Espressif's matrices
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

#include <math.h>
#include <stdlib.h>
#include <utility>
#include <string.h>
#include "dspm_mult.h"

namespace dspm {
    class Mat {
        public:
            float *data;
            int rows,cols;
            Mat(const float *from,int r,int c) : data((float *)malloc(r * c * sizeof(float))),rows(r),cols(c) { memcpy(data,from,r * c * sizeof(float)); }
            Mat(const Mat &m) : Mat(m.data,m.rows,m.cols) { }
            Mat &operator=(const Mat &) = delete;
            ~Mat() { free(data); }
            Mat inverse() const;                                                    // All 0 if it hasn't got one
    };

    inline Mat Mat::inverse() const {
        const int n = rows;
        Mat from(*this),to(*this);
        for (int i = 0;i < n * n;i++) to.data[i] = (i % (n + 1) == 0) ? 1 : 0;
        for (int column = 0;column < n;column++) {
            int best = column;
            for (int r = column + 1;r < n;r++) if (fabsf(from.data[r * n + column]) > fabsf(from.data[best * n + column])) best = r;
            const float pivot = from.data[best * n + column];
            if (pivot == 0) { memset(to.data,0,n * n * sizeof(float));return to; }
            for (int i = 0;i < n;i++) {
                std::swap(from.data[best * n + i],from.data[column * n + i]);
                std::swap(to.data[best * n + i],to.data[column * n + i]);
                from.data[column * n + i] /= pivot;to.data[column * n + i] /= pivot;
            }
            for (int r = 0;r < n;r++) {
                const float by = from.data[r * n + column];
                if (r != column) for (int i = 0;i < n;i++) { from.data[r * n + i] -= by * from.data[column * n + i];to.data[r * n + i] -= by * to.data[column * n + i]; }
            }
        }
        return to;
    }
}
