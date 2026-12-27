// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      vdp_canvas.cpp
//      Purpose :   Drawing, for the video processor's firmware
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#include <vector>
#include "fabgl.h"

namespace fabgl {

Canvas::Canvas(VGABaseController *c) : to(c),width(c->width),height(c->pixels[0] ? c->height : 0) {
    clip = region = Rect(0,0,width - 1,height - 1);
}

/**
 * @brief      These rows are different. Everything that draws comes here, so it also lets the picture be shown.
 */
void Canvas::_Changed(int y1,int y2) {
    if (to->pixels[1] == nullptr) {
        if (y1 < 0) y1 = 0;
        if (y2 >= height) y2 = height - 1;
        if (y1 <= y2) memset(to->changed + y1,1,y2 - y1 + 1);
    }
    VDPService();
}

static inline uint8_t _Painted(uint8_t was,uint8_t c,PaintMode mode,uint8_t all) {
    switch (mode) {
        case PaintMode::Set: return c;
        case PaintMode::OR: return was | c;
        case PaintMode::AND: return was & c;
        case PaintMode::XOR: return was ^ c;
        case PaintMode::Invert: return was ^ all;
        case PaintMode::NoOp: return was;
        case PaintMode::ANDNOT: return was & (c ^ all);
        case PaintMode::ORNOT: return was | (c ^ all);
    }
    return was;
}

#define ALL ((uint8_t)(to->colours - 1))

void Canvas::_Dot(int x,int y,uint8_t c) {
    if (!clip.contains(x,y)) return;
    uint8_t *p = _Row(y) + x;
    *p = _Painted(*p,c,paint.mode,ALL);
}

void Canvas::_Span(int x1,int x2,int y,uint8_t c) {
    if (y < clip.Y1 || y > clip.Y2) return;
    if (x1 < clip.X1) x1 = clip.X1;
    if (x2 > clip.X2) x2 = clip.X2;
    if (x1 > x2) return;
    uint8_t *p = _Row(y);
    if (paint.mode == PaintMode::Set) { memset(p + x1,c,x2 - x1 + 1);return; }
    for (int x = x1;x <= x2;x++) p[x] = _Painted(p[x],c,paint.mode,ALL);
}

void Canvas::waitCompletion(bool waitVSync) {
    if (!waitVSync) return;
    const uint32_t frame = to->frameCounter;
    while (to->frameCounter == frame) VDPWait();
}

void Canvas::swapBuffers() { waitCompletion(true);to->swap(); }

RGB888 Canvas::getPixel(int x,int y) {
    if (x < 0 || y < 0 || x >= width || y >= height) return RGB888();
    return to->fromPixel(_Row(y)[x]);
}

void Canvas::setPixel(int x,int y) { at = Point(x,y);_Dot(x,y,to->toPixel(pen));_Changed(y,y); }

void Canvas::clear() {
    if (height == 0) return;
    memset(to->pixels[0],to->toPixel(brush),width * height);
    _Changed(0,height - 1);
}

// *******************************************************************************************
//
//                                       Lines and shapes
//
// *******************************************************************************************

void Canvas::_Line(int x1,int y1,int x2,int y2) {
    const uint8_t c = to->toPixel(pen);
    if (y1 == y2 && !line.usePattern) {
        const int by = (x1 <= x2) ? 1 : -1;
        if (x1 == x2 && (line.omitFirst || line.omitLast)) return;
        if (line.omitFirst) x1 += by;
        if (line.omitLast) x2 -= by;
        if ((x2 - x1) * by >= 0) _Span(std::min(x1,x2),std::max(x1,x2),y1,c);
        return;
    }
    const int dx = abs(x2 - x1),dy = abs(y2 - y1),sx = (x1 < x2) ? 1 : -1,sy = (y1 < y2) ? 1 : -1;
    int error = dx - dy;
    bool isFirst = true;
    while (true) {
        const bool isLast = x1 == x2 && y1 == y2;
        bool isDrawn = !(isFirst && line.omitFirst) && !(isLast && line.omitLast);
        if (isDrawn && line.usePattern) {
            isDrawn = pattern.pattern[patternAt >> 3] & (0x80 >> (patternAt & 7));
            if (++patternAt >= patternLength) patternAt = 0;
        }
        if (isDrawn) _Dot(x1,y1,c);
        if (isLast) return;
        isFirst = false;
        const int e = error * 2;
        if (e > -dy) { error -= dy;x1 += sx; }
        if (e < dx) { error += dx;y1 += sy; }
    }
}

void Canvas::lineTo(int x,int y) {
    const Point from = at;
    at = Point(x,y);
    if (thickness <= 1) {
        _Line(from.X,from.Y,x,y);
        _Changed(std::min<int>(from.Y,y),std::max<int>(from.Y,y));
        return;
    }
    const float dx = x - from.X,dy = y - from.Y,length = sqrtf(dx * dx + dy * dy);
    const float half = (thickness - 1) / 2.0f;
    const float px = (length == 0) ? 0 : -dy / length * half,py = (length == 0) ? half : dx / length * half;
    const float ex = (length == 0) ? half : 0;
    #define NEAR(v) ((int)floorf((v) + 0.5f))
    const Point p[4] = { Point(NEAR(from.X + px - ex),NEAR(from.Y + py)),Point(NEAR(x + px + ex),NEAR(y + py)),
                         Point(NEAR(x - px + ex),NEAR(y - py)),Point(NEAR(from.X - px - ex),NEAR(from.Y - py)) };
    const RGB888 was = brush;
    brush = pen;fillPath(p,4);brush = was;
}

void Canvas::fillRectangle(int x1,int y1,int x2,int y2) {
    if (x1 > x2) std::swap(x1,x2);
    if (y1 > y2) std::swap(y1,y2);
    if (y1 < clip.Y1) y1 = clip.Y1;
    if (y2 > clip.Y2) y2 = clip.Y2;
    const uint8_t c = to->toPixel(brush);
    for (int y = y1;y <= y2;y++) _Span(x1,x2,y,c);
    _Changed(y1,y2);
}

void Canvas::drawPath(const Point *p,int count) {
    int low = p[0].Y,high = p[0].Y;
    for (int i = 0;i < count;i++) {
        const Point &b = p[(i + 1) % count];
        _Line(p[i].X,p[i].Y,b.X,b.Y);
        low = std::min<int>(low,b.Y);high = std::max<int>(high,b.Y);
    }
    _Changed(low,high);
}

/**
 * @brief      Fill a shape, edges and all. Each row is filled between pairs of the places that edges cross it.
 */
void Canvas::fillPath(const Point *p,int count) {
    if (count < 3) return;
    int low = p[0].Y,high = p[0].Y;
    for (int i = 1;i < count;i++) { low = std::min<int>(low,p[i].Y);high = std::max<int>(high,p[i].Y); }
    const uint8_t c = to->toPixel(brush);
    std::vector<std::pair<int,int>> across,spans;                                   // Each edge's leftmost and rightmost pixels in the row
    for (int y = std::max<int>(low,clip.Y1);y <= std::min<int>(high,clip.Y2);y++) {
        across.clear();spans.clear();
        for (int i = 0;i < count;i++) {
            Point a = p[i],b = p[(i + 1) % count];
            if (a.Y > b.Y) std::swap(a,b);
            if (y < a.Y || y > b.Y) continue;
            if (a.Y == b.Y) { spans.push_back({ std::min(a.X,b.X),std::max(a.X,b.X) });continue; }
            const float slope = (float)(b.X - a.X) / (b.Y - a.Y);                   // Where it is half a row above, and half below
            const float at0 = a.X + (std::max(y - 0.5f,(float)a.Y) - a.Y) * slope,at1 = a.X + (std::min(y + 0.5f,(float)b.Y) - a.Y) * slope;
            int left = (int)ceilf(std::min(at0,at1) - 0.0001f),right = (int)floorf(std::max(at0,at1) + 0.0001f);
            const int middle = (int)floorf(a.X + (y - a.Y) * slope + 0.5f);
            left = std::min(left,middle);right = std::max(right,middle);
            if (y < b.Y || y == high) across.push_back({ left,right }); else spans.push_back({ left,right });
        }
        std::sort(across.begin(),across.end());
        for (size_t i = 0;i < across.size();i += 2) {
            const std::pair<int,int> &a = across[i],&b = across[std::min(i + 1,across.size() - 1)];
            spans.push_back({ std::min(a.first,b.first),std::max(a.second,b.second) });
        }
        std::sort(spans.begin(),spans.end());                                       // Each pixel only once, as it may be inverting.
        int done = INT_MIN;
        for (const auto &s : spans) {
            const int from = std::max(s.first,done);
            if (from <= s.second) { _Span(from,s.second,y,c);done = s.second + 1; }
        }
    }
    _Changed(low,high);
}

/**
 * @brief      Half an ellipse's width, that far from its middle.
 */
static int _Half(int w,int h,int y) {
    if (h == 0) return w / 2;
    const float a = w / 2.0f,b = h / 2.0f,t = 1.0f - (y * y) / (b * b);
    return (t <= 0) ? 0 : (int)(a * sqrtf(t) + 0.5f);
}

void Canvas::fillEllipseSheared(int x,int y,int w,int h,int shear) {
    const int high = h / 2;
    const uint8_t c = to->toPixel(brush);
    for (int row = std::max(-high,clip.Y1 - y);row <= std::min(high,clip.Y2 - y);row++) {
        const int half = _Half(w,h,row),middle = x - ((high != 0) ? (int)lroundf((float)shear * row / high) : 0);
        _Span(middle - half,middle + half,y + row,c);
    }
    _Changed(y - high,y + high);
}

void Canvas::drawEllipseSheared(int x,int y,int w,int h,int shear) {
    const int high = h / 2;
    const uint8_t c = to->toPixel(pen);
    for (int row = std::max(-high,clip.Y1 - y);row <= std::min(high,clip.Y2 - y);row++) {
        const int half = _Half(w,h,row),middle = x - ((high != 0) ? (int)lroundf((float)shear * row / high) : 0);
        const int far = abs(row) + 1;                                               // Each side goes in as far as the next row's
        const int in = (far > high) ? 0 : std::min(half,_Half(w,h,far) + 1);
        if (in <= 0) _Span(middle - half,middle + half,y + row,c);
        else { _Span(middle - half,middle - in,y + row,c);_Span(middle + in,middle + half,y + row,c); }
    }
    _Changed(y - high,y + high);
}

/**
 * @brief      Part of a circle, anticlockwise from the first point to the direction of the second.
 *
 * @param[in]  what  0 its edge, 1 filled to a line between its ends, 2 filled to the middle
 */
void Canvas::_Round(int what,int x,int y,int x1,int y1,int x2,int y2) {
    const int sx = x1 - x,sy = y - y1;                                              // From the middle, up being more
    int ex = x2 - x,ey = y - y2;
    const float radius = sqrtf((float)(sx * sx + sy * sy)),length = sqrtf((float)(ex * ex + ey * ey));
    const int r = (int)(radius + 0.5f),size = r * 2;
    if (length > 0) { ex = lroundf(ex * radius / length);ey = lroundf(ey * radius / length); }
    const uint8_t c = to->toPixel(what == 0 ? pen : brush);
    #define CROSS(ax,ay,bx,by) ((long)(ax) * (by) - (long)(ay) * (bx))
    const bool isWhole = sx == ex && sy == ey,isSmall = CROSS(sx,sy,ex,ey) > 0 || (CROSS(sx,sy,ex,ey) == 0 && sx * ex + sy * ey < 0);
    for (int row = std::max(-r,clip.Y1 - y);row <= std::min(r,clip.Y2 - y);row++) {
        const int half = _Half(size,size,row),py = -row,far = abs(row) + 1;
        const int in = (what != 0) ? 0 : (far > r) ? 0 : std::min(half,_Half(size,size,far) + 1);
        for (int px = -half;px <= half;px++) {
            if (abs(px) < in) continue;
            bool isIn = isWhole;
            if (!isWhole && what == 1) isIn = CROSS(ex - sx,ey - sy,px - sx,py - sy) <= 0;
            else if (!isWhole) {
                const bool afterStart = CROSS(sx,sy,px,py) >= 0,beforeEnd = CROSS(px,py,ex,ey) >= 0;
                isIn = isSmall ? afterStart && beforeEnd : afterStart || beforeEnd;
            }
            if (isIn) _Dot(x + px,y + row,c);
        }
    }
    _Changed(y - r,y + r);
}

// *******************************************************************************************
//
//                                         Filling
//
// *******************************************************************************************

#define IS_IN(p)    (((p) == c) != isTo)

void Canvas::fillRow(const RGB888 &colour,bool isLeft,bool isTo) {
    if (!clip.contains(at.X,at.Y)) return;
    const uint8_t c = to->toPixel(colour),*p = _Row(at.Y);
    if (!IS_IN(p[at.X])) return;
    int left = at.X,right = at.X;
    while (isLeft && left > clip.X1 && IS_IN(p[left - 1])) left--;
    while (right < clip.X2 && IS_IN(p[right + 1])) right++;
    _Span(left,right,at.Y,to->toPixel(pen));
    _Changed(at.Y,at.Y);
    at.X = right;
}

void Canvas::floodFill(const RGB888 &colour,bool isTo) {
    if (!clip.contains(at.X,at.Y)) return;
    const uint8_t c = to->toPixel(colour),ink = to->toPixel(pen);
    if (!IS_IN(_Row(at.Y)[at.X])) return;
    uint8_t *done = (uint8_t *)VDPAllocate(width * height);                         // Those that are filled, as they may still be the colour
    if (done == nullptr) return;
    memset(done,0,width * height);
    std::vector<Point> waiting { at };
    int low = at.Y,high = at.Y;
    #define FREE(x,y) (!done[(y) * width + (x)] && IS_IN(_Row(y)[x]))
    while (!waiting.empty()) {
        const Point p = waiting.back();
        waiting.pop_back();
        if (!FREE(p.X,p.Y)) continue;
        int left = p.X,right = p.X;
        while (left > clip.X1 && FREE(left - 1,p.Y)) left--;
        while (right < clip.X2 && FREE(right + 1,p.Y)) right++;
        memset(done + p.Y * width + left,1,right - left + 1);
        for (int y = p.Y - 1;y <= p.Y + 1;y += 2) {
            if (y < clip.Y1 || y > clip.Y2) continue;
            for (int x = left;x <= right;x++) if (FREE(x,y) && (x == right || !FREE(x + 1,y))) waiting.push_back(Point(x,y));
        }
        _Span(left,right,p.Y,ink);
        low = std::min<int>(low,p.Y);high = std::max<int>(high,p.Y);
    }
    free(done);
    _Changed(low,high);
}

// *******************************************************************************************
//
//                                    Moving, text and bitmaps
//
// *******************************************************************************************

void Canvas::copyRect(int x,int y,int toX,int toY,int w,int h) {
    if (x < 0) { w += x;toX -= x;x = 0; }
    if (y < 0) { h += y;toY -= y;y = 0; }
    if (toX < clip.X1) { w -= clip.X1 - toX;x += clip.X1 - toX;toX = clip.X1; }
    if (toY < clip.Y1) { h -= clip.Y1 - toY;y += clip.Y1 - toY;toY = clip.Y1; }
    w = std::min(std::min(w,width - x),clip.X2 + 1 - toX);
    h = std::min(std::min(h,height - y),clip.Y2 + 1 - toY);
    if (w <= 0 || h <= 0) return;
    if (toY <= y) for (int i = 0;i < h;i++) memmove(_Row(toY + i) + toX,_Row(y + i) + x,w);
    else for (int i = h - 1;i >= 0;i--) memmove(_Row(toY + i) + toX,_Row(y + i) + x,w);
    _Changed(toY,toY + h - 1);
}

void Canvas::scroll(int dx,int dy) {
    const Rect r = region,was = clip;
    const PaintOptions options = paint;
    const int w = r.width(),h = r.height();
    if (w <= 0 || h <= 0) return;
    dx = tclamp(dx,-w,w);dy = tclamp(dy,-h,h);
    clip = r;paint.mode = PaintMode::Set;
    copyRect(r.X1 + (dx < 0 ? -dx : 0),r.Y1 + (dy < 0 ? -dy : 0),r.X1 + (dx > 0 ? dx : 0),r.Y1 + (dy > 0 ? dy : 0),w - abs(dx),h - abs(dy));
    if (dx > 0) fillRectangle(r.X1,r.Y1,r.X1 + dx - 1,r.Y2);
    if (dx < 0) fillRectangle(r.X2 + dx + 1,r.Y1,r.X2,r.Y2);
    if (dy > 0) fillRectangle(r.X1,r.Y1,r.X2,r.Y1 + dy - 1);
    if (dy < 0) fillRectangle(r.X1,r.Y2 + dy + 1,r.X2,r.Y2);
    clip = was;paint = options;
}

void Canvas::drawChar(int x,int y,int n) {
    if (font == nullptr) return;
    const int w = font->width,h = font->height,bytes = (w + 7) >> 3;
    const uint8_t *data = font->data + (n & 255) * bytes * h;
    const uint8_t ink = to->toPixel(paint.swapFGBG ? brush : pen),paper = to->toPixel(paint.swapFGBG ? pen : brush);
    if (glyph.fillBackground && paint.mode == PaintMode::Set && x >= clip.X1 && x + w - 1 <= clip.X2 && y >= clip.Y1 && y + h - 1 <= clip.Y2) {
        for (int row = 0;row < h;row++) {                                           // Nearly always
            uint8_t *p = _Row(y + row) + x;
            for (int i = 0;i < w;i++) p[i] = (data[row * bytes + (i >> 3)] & (0x80 >> (i & 7))) ? ink : paper;
        }
    } else {
        for (int row = 0;row < h;row++) for (int i = 0;i < w;i++) {
            if (data[row * bytes + (i >> 3)] & (0x80 >> (i & 7))) _Dot(x + i,y + row,ink);
            else if (glyph.fillBackground) _Dot(x + i,y + row,paper);
        }
    }
    _Changed(y,y + h - 1);
}

void Canvas::_Bitmap(int x,int y,const Bitmap *b) {
    if (b == nullptr || b->data == nullptr) return;
    const int left = std::max<int>(0,clip.X1 - x),right = std::min<int>(b->width,clip.X2 + 1 - x);
    const uint8_t ink = to->toPixel(pen);
    const bool isNative = b->format == PixelFormat::Native;
    for (int row = std::max<int>(0,clip.Y1 - y);row < std::min<int>(b->height,clip.Y2 + 1 - y);row++) {
        uint8_t *p = _Row(y + row) + x;
        for (int i = left;i < right;i++) {
            const uint8_t c = b->get(i,row);
            if (!isNative && (c & 0xC0) == 0) continue;
            const uint8_t v = paint.swapFGBG ? ink : isNative ? c & ALL : to->nearest[c & 0x3F];
            p[i] = (paint.mode == PaintMode::Set) ? v : _Painted(p[i],v,paint.mode,ALL);
        }
    }
}

void Canvas::drawBitmap(int x,int y,const Bitmap *b) {
    x = (int16_t)x;y = (int16_t)y;                                                  // (The firmware has them without a sign.)
    _Bitmap(x,y,b);
    if (b != nullptr) _Changed(y,y + b->height - 1);
}

void Canvas::drawTransformedBitmap(int x,int y,const Bitmap *b,const float *matrix,const float *inverse) {
    if (b == nullptr || b->data == nullptr) return;
    x = (int16_t)x;y = (int16_t)y;
    float left = 1e9f,right = -1e9f,top = 1e9f,bottom = -1e9f;
    for (int i = 0;i < 4;i++) {                                                     // Its corners
        const float cx = (i & 1) ? b->width : 0,cy = (i & 2) ? b->height : 0;
        const float px = matrix[0] * cx + matrix[1] * cy + matrix[2],py = matrix[3] * cx + matrix[4] * cy + matrix[5];
        left = std::min(left,px);right = std::max(right,px);top = std::min(top,py);bottom = std::max(bottom,py);
    }
    const Rect r = Rect(std::max(-32768.0f,x + floorf(left)),std::max(-32768.0f,y + floorf(top)),std::min(32767.0f,x + ceilf(right)),
                        std::min(32767.0f,y + ceilf(bottom))).intersection(clip);
    const uint8_t ink = to->toPixel(pen);
    const bool isNative = b->format == PixelFormat::Native;
    for (int py = r.Y1;py <= r.Y2;py++) {
        uint8_t *p = _Row(py);
        float fx = inverse[0] * (r.X1 - x) + inverse[1] * (py - y) + inverse[2],fy = inverse[3] * (r.X1 - x) + inverse[4] * (py - y) + inverse[5];
        for (int px = r.X1;px <= r.X2;px++,fx += inverse[0],fy += inverse[3]) {
            if (fx < 0 || fy < 0 || fx >= b->width || fy >= b->height) continue;
            const uint8_t c = b->get((int)fx,(int)fy);
            if (!isNative && (c & 0xC0) == 0) continue;
            p[px] = _Painted(p[px],paint.swapFGBG ? ink : isNative ? c & ALL : to->nearest[c & 0x3F],paint.mode,ALL);
        }
    }
    _Changed(r.Y1,r.Y2);
}

void Canvas::copyToBitmap(int x,int y,Bitmap *b) {
    if (b == nullptr || b->data == nullptr) return;
    for (int row = 0;row < b->height;row++) for (int i = 0;i < b->width;i++) {
        const int px = x + i,py = y + row;
        const bool isIn = px >= 0 && py >= 0 && px < width && py < height;
        const uint8_t v = isIn ? _Row(py)[px] : 0;
        if (b->format == PixelFormat::Native) b->data[row * b->width + i] = v;
        else if (b->format == PixelFormat::RGBA2222) b->data[row * b->width + i] = isIn ? to->fromPixel(v).to222() | 0xC0 : 0;
    }
}

}
