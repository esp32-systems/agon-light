// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      vdp_terminal.cpp
//      Purpose :   A terminal, for CP/M and programs like it
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      What an ANSI terminal, and a VT100, do : moving, clearing, inserting, scrolling, colours, line drawing and its keys.
//

#include "vdp_local.h"

namespace fabgl {

enum { BOLD = 1,UNDERLINE = 2,INVERSE = 4,FLASHING = 8,LINES = 16 };
enum { TEXT,ESCAPE,CSI,SETS,USER,IGNORED };                                         // "state"

static const RGB888 ansi[16] = {
    RGB888(0,0,0),RGB888(170,0,0),RGB888(0,170,0),RGB888(170,85,0),RGB888(0,0,170),RGB888(170,0,170),RGB888(0,170,170),RGB888(170,170,170),
    RGB888(85,85,85),RGB888(255,0,0),RGB888(0,255,0),RGB888(255,255,0),RGB888(0,0,255),RGB888(255,0,255),RGB888(0,255,255),RGB888(255,255,255)
};

void Terminal::begin(VGABaseController *c) {
    controller = c;
    canvas = new Canvas(c);
    loadFont(VDPDefaultFont());
}

void Terminal::deactivate() { delete canvas;canvas = nullptr;free(cells);cells = nullptr; }

void Terminal::loadFont(const FontInfo *f) {
    if (canvas == nullptr || f == nullptr || f->width == 0 || f->height == 0) return;
    font = f;
    canvas->selectFont(f);
    canvas->setGlyphOptions(GlyphOptions().FillBackground(true));
    columns = canvas->getWidth() / f->width;rows = canvas->getHeight() / f->height;
    free(cells);
    cells = (CELL *)VDPAllocate(columns * rows * sizeof(CELL));
    top = 0;bottom = rows - 1;x = y = 0;isCursorDrawn = false;
    canvas->setBrushColor(ansi[0]);
    canvas->fillRectangle(0,0,canvas->getWidth() - 1,canvas->getHeight() - 1);
    if (cells != nullptr) _Clear(0,columns * rows - 1);
}

/**
 * @brief      The VT100's line drawing characters, as lines from the middle : 1 up, 2 down, 4 left, 8 right
 */
static int _Lines(uint8_t c) {
    static const char lines[] = "jklmnqtuvwx";
    static const uint8_t which[] = { 5,6,10,9,15,12,11,7,13,14,3 };
    const char *p = (c != 0) ? strchr(lines,c) : nullptr;
    return p ? which[p - lines] : 0;
}

void Terminal::_Draw(int column,int row,bool isCursor) {
    if (cells == nullptr || column < 0 || column >= columns || row < 0 || row >= rows) return;
    const CELL &c = cells[row * columns + column];
    int ink = c.colours & 15,paper = c.colours >> 4;
    if ((c.style & BOLD) && ink < 8) ink += 8;
    if (((c.style & INVERSE) != 0) != isCursor) std::swap(ink,paper);
    canvas->setPenColor(ansi[ink]);canvas->setBrushColor(ansi[paper]);
    const int w = font->width,h = font->height,px = column * w,py = row * h;
    const int lines = (c.style & LINES) ? _Lines(c.c) : 0;
    if (lines == 0) canvas->drawChar(px,py,c.c);
    else {
        canvas->fillRectangle(px,py,px + w - 1,py + h - 1);
        canvas->setBrushColor(ansi[ink]);
        const int mx = px + w / 2,my = py + h / 2;
        if (lines & 3) canvas->fillRectangle(mx,(lines & 1) ? py : my,mx,(lines & 2) ? py + h - 1 : my);
        if (lines & 12) canvas->fillRectangle((lines & 4) ? px : mx,my,(lines & 8) ? px + w - 1 : mx,my);
    }
    if (c.style & UNDERLINE) { canvas->setBrushColor(ansi[ink]);canvas->fillRectangle(px,py + h - 1,px + w - 1,py + h - 1); }
}

void Terminal::_Clear(int from,int to) {
    CELL blank = now;
    blank.c = ' ';blank.style = 0;
    for (int i = std::max(0,from);i <= to && i < columns * rows;i++) { cells[i] = blank;_Draw(i % columns,i / columns,false); }
}

void Terminal::_Scroll(int first,int last,int by) {
    const int size = last - first + 1,n = std::min(abs(by),size);
    if (size <= 0 || n == 0) return;
    const int h = font->height,w = columns * font->width;
    if (n < size) {
        const int from = (by > 0) ? first + n : first,to = (by > 0) ? first : first + n;
        memmove(cells + to * columns,cells + from * columns,(size - n) * columns * sizeof(CELL));
        canvas->copyRect(0,from * h,0,to * h,w,(size - n) * h);
    }
    const int blank = (by > 0) ? last - n + 1 : first;
    _Clear(blank * columns,(blank + n) * columns - 1);
}

void Terminal::_NewLine() {
    if (y == bottom) _Scroll(top,bottom,1);
    else if (y < rows - 1) y++;
}

void Terminal::_Character(uint8_t c) {
    if (isWrapDue && isWrapping) { x = 0;_NewLine(); }
    isWrapDue = false;
    CELL *line = cells + y * columns;
    if (isInsert) {
        memmove(line + x + 1,line + x,(columns - x - 1) * sizeof(CELL));
        for (int i = x + 1;i < columns;i++) _Draw(i,y,false);
    }
    line[x] = now;line[x].c = c;
    if (isGraphics[set] && _Lines(c) != 0) line[x].style |= LINES;
    _Draw(x,y,false);
    if (x == columns - 1) isWrapDue = true; else x++;
}

void Terminal::_Colours() {
    for (int i = 0;i < count;i++) {
        const int n = numbers[i];
        if (n == 0) { now.colours = 7;now.style = 0; }
        else if (n == 1) now.style |= BOLD;
        else if (n == 4) now.style |= UNDERLINE;
        else if (n == 5) now.style |= FLASHING;
        else if (n == 7) now.style |= INVERSE;
        else if (n == 22) now.style &= ~BOLD;
        else if (n == 24) now.style &= ~UNDERLINE;
        else if (n == 25) now.style &= ~FLASHING;
        else if (n == 27) now.style &= ~INVERSE;
        else if (n >= 30 && n <= 37) now.colours = (now.colours & 0xF0) | (n - 30);
        else if (n == 39) now.colours = (now.colours & 0xF0) | 7;
        else if (n >= 40 && n <= 47) now.colours = (now.colours & 0x0F) | (n - 40) << 4;
        else if (n == 49) now.colours &= 0x0F;
        else if (n >= 90 && n <= 97) now.colours = (now.colours & 0xF0) | (n - 90 + 8);
        else if (n >= 100 && n <= 107) now.colours = (now.colours & 0x0F) | (n - 100 + 8) << 4;
        else if ((n == 38 || n == 48) && i + 2 < count && numbers[i + 1] == 5) {     // Of 256 : only the first 16 are here
            const int c = (numbers[i + 2] < 16) ? numbers[i + 2] : 7;
            now.colours = (n == 38) ? (now.colours & 0xF0) | c : (now.colours & 0x0F) | c << 4;
            i += 2;
        }
    }
}

/**
 * @brief      The end of ESC [ : what it does
 */
void Terminal::_Sequence(char c) {
    const int n = numbers[0],one = std::max(1,n),here = y * columns + x;
    const int last = columns * rows - 1;
    char text[24];
    if (strchr("ABCDEFGHdfs`ar",c)) isWrapDue = false;
    switch (c) {
        case 'A': y = std::max((y >= top) ? top : 0,y - one);break;
        case 'B': case 'e': y = std::min((y <= bottom) ? bottom : rows - 1,y + one);break;
        case 'C': case 'a': x = std::min(columns - 1,x + one);break;
        case 'D': x = std::max(0,x - one);break;
        case 'E': x = 0;y = std::min(rows - 1,y + one);break;
        case 'F': x = 0;y = std::max(0,y - one);break;
        case 'G': case '`': x = std::min(columns,one) - 1;break;
        case 'd': y = std::min(rows,one) - 1;break;
        case 'H': case 'f':
            y = std::min(rows - 1,one - 1 + (isOrigin ? top : 0));
            x = std::min(columns,(count > 1) ? std::max(1,numbers[1]) : 1) - 1;
            break;
        case 'J': _Clear((n == 0) ? here : 0,(n == 1) ? here : last);break;
        case 'K': _Clear((n == 0) ? here : y * columns,(n == 1) ? here : (y + 1) * columns - 1);break;
        case 'L': if (y >= top && y <= bottom) _Scroll(y,bottom,-one);break;
        case 'M': if (y >= top && y <= bottom) _Scroll(y,bottom,one);break;
        case 'S': _Scroll(top,bottom,one);break;
        case 'T': _Scroll(top,bottom,-one);break;
        case 'P': case '@': {
            CELL *line = cells + y * columns;
            const int by = std::min(one,columns - x),left = columns - x - by;
            if (c == 'P') memmove(line + x,line + x + by,left * sizeof(CELL)); else memmove(line + x + by,line + x,left * sizeof(CELL));
            for (int i = x;i < columns;i++) _Draw(i,y,false);
            _Clear((c == 'P') ? (y + 1) * columns - by : here,(c == 'P') ? (y + 1) * columns - 1 : here + by - 1);
            break;
        }
        case 'X': _Clear(here,std::min(here + one,(y + 1) * columns) - 1);break;
        case 'm': _Colours();break;
        case 'n':
            if (n == 5) _Say("\x1B[0n");
            if (n == 6) { snprintf(text,sizeof(text),"\x1B[%d;%dR",y + 1 - (isOrigin ? top : 0),x + 1);_Say(text); }
            break;
        case 'c': if (mark == 0) _Say("\x1B[?1;0c");break;
        case 'r':
            top = std::min(rows,one) - 1;
            bottom = ((count > 1 && numbers[1] > 0) ? std::min(rows,numbers[1]) : rows) - 1;
            if (bottom <= top) { top = 0;bottom = rows - 1; }
            x = 0;y = isOrigin ? top : 0;
            break;
        case 's': savedX = x;savedY = y;break;
        case 'u': x = savedX;y = savedY;break;
        case 'h': case 'l':
            for (int i = 0;i < count;i++) {
                const bool on = c == 'h';
                const int which = numbers[i];
                if (mark == '?') {
                    if (which == 1) isCursorKeys = on;
                    if (which == 6) { isOrigin = on;x = 0;y = on ? top : 0; }
                    if (which == 7) isWrapping = on;
                    if (which == 25) hasCursor = on;
                }
                else if (mark == 0) {
                    if (which == 4) isInsert = on;
                    if (which == 20) isNewLine = on;
                }
            }
            break;
    }
}

void Terminal::write(uint8_t c) {
    if (cells == nullptr) return;
    _HideCursor();
    if (state == USER) {                                                            // ESC _ # ... $
        if (c == '$') {
            state = TEXT;user[userLength] = '\0';
            if (user[0] == '#' && onUserSequence) onUserSequence(user + 1);
        }
        else if (userLength < (int)sizeof(user) - 1) user[userLength++] = c;
        return;
    }
    switch (c) {                                                                    // These work in the middle of a sequence too.
        case 7: return;
        case 8: isWrapDue = false;if (x > 0) x--;return;
        case 9: do x++; while (x % 8 != 0);x = std::min(x,columns - 1);return;
        case 10: case 11: case 12: if (isNewLine) x = 0;isWrapDue = false;_NewLine();return;
        case 13: x = 0;isWrapDue = false;return;
        case 14: set = 1;return;
        case 15: set = 0;return;
        case 24: case 26: state = TEXT;return;
        case 27: state = ESCAPE;return;
    }
    if (c < 32) return;
    switch (state) {
        case TEXT: if (c != 127) _Character(c);break;
        case ESCAPE:
            state = TEXT;
            switch (c) {
                case '[': state = CSI;count = 1;memset(numbers,0,sizeof(numbers));mark = 0;break;
                case '(': case ')': state = SETS;userLength = c == ')';break;
                case '_': state = USER;userLength = 0;break;
                case '#': state = IGNORED;break;
                case '7': savedX = x;savedY = y;saved = now;break;
                case '8': x = savedX;y = savedY;now = saved;break;
                case 'D': _NewLine();break;
                case 'E': x = 0;_NewLine();break;
                case 'M': if (y == top) _Scroll(top,bottom,-1); else if (y > 0) y--;break;
                case '=': isKeypad = true;break;
                case '>': isKeypad = false;break;
                case 'Z': _Say("\x1B[?1;0c");break;
                case 'c':
                    now.colours = 7;now.style = 0;set = 0;isGraphics[0] = isGraphics[1] = isInsert = isOrigin = isNewLine = isKeypad = isCursorKeys = false;
                    isWrapping = hasCursor = true;top = 0;bottom = rows - 1;x = y = 0;
                    _Clear(0,columns * rows - 1);
                    break;
            }
            break;
        case SETS: isGraphics[userLength] = c == '0';state = TEXT;break;
        case IGNORED: state = TEXT;break;
        case CSI:
            if (c >= '0' && c <= '9') numbers[count - 1] = std::min(9999,numbers[count - 1] * 10 + c - '0');
            else if (c == ';') { if (count < 16) count++; }
            else if (c >= '<' && c <= '?') mark = c;
            else if (c >= '@') { state = TEXT;_Sequence(c); }
            break;
    }
}

void Terminal::_Key(VirtualKeyItem *item) {
    if (onVirtualKeyItem) onVirtualKeyItem(item);
    if (!item->down || port == nullptr) return;
    const char *arrow = isCursorKeys ? "\x1BO" : "\x1B[";
    #define ARROW(c) { _Say(arrow);_Say(c);return; }
    switch (item->vk) {
        case VK_UP: case VK_KP_UP: ARROW("A");
        case VK_DOWN: case VK_KP_DOWN: ARROW("B");
        case VK_RIGHT: case VK_KP_RIGHT: ARROW("C");
        case VK_LEFT: case VK_KP_LEFT: ARROW("D");
        case VK_HOME: case VK_KP_HOME: _Say("\x1B[1~");return;
        case VK_INSERT: case VK_KP_INSERT: _Say("\x1B[2~");return;
        case VK_DELETE: case VK_KP_DELETE: _Say("\x1B[3~");return;
        case VK_END: case VK_KP_END: _Say("\x1B[4~");return;
        case VK_PAGEUP: case VK_KP_PAGEUP: _Say("\x1B[5~");return;
        case VK_PAGEDOWN: case VK_KP_PAGEDOWN: _Say("\x1B[6~");return;
        case VK_BACKSPACE: _Say("\x7F");return;
        case VK_F1: _Say("\x1BOP");return;
        case VK_F2: _Say("\x1BOQ");return;
        case VK_F3: _Say("\x1BOR");return;
        case VK_F4: _Say("\x1BOS");return;
        case VK_F5: _Say("\x1B[15~");return;
        case VK_F6: _Say("\x1B[17~");return;
        case VK_F7: _Say("\x1B[18~");return;
        case VK_F8: _Say("\x1B[19~");return;
        case VK_F9: _Say("\x1B[20~");return;
        case VK_F10: _Say("\x1B[21~");return;
        case VK_F11: _Say("\x1B[23~");return;
        case VK_F12: _Say("\x1B[24~");return;
        default: break;
    }
    if (item->ASCII != 0 || (item->CTRL && item->vk == VK_SPACE)) {
        if (item->LALT) port->write(27);
        port->write(item->ASCII);
        if (item->ASCII == 13 && isNewLine) port->write(10);
    }
}

void Terminal::update() {
    if (cells == nullptr) return;
    VirtualKeyItem item;
    while (cells != nullptr && PS2Controller::keyboard()->getNextVirtualKey(&item,0)) _Key(&item);
    if (VDPMilliseconds() - flashAt < 400) return;
    flashAt = VDPMilliseconds();
    if (isCursorDrawn || !hasCursor) _HideCursor(); else { isCursorDrawn = true;_Draw(x,y,true); }
}

}
