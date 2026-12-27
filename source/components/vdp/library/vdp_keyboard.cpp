// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      vdp_keyboard.cpp
//      Purpose :   The keyboard's layouts, and the mouse
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Keys come as USB codes, which say where a key is and not what is on it. A layout is what is on each, in this order : A to
//      Z of an American keyboard, 1 to 0, then - = [ ] \ ; ' ` , . / and the one beside the left shift, if there is one. A space
//      is nothing. "alternate" is pairs : an American key, and what AltGr makes it ("|" is the one beside the shift).
//      Accents that wait for a letter on the real thing are only typed, here.
//

#include "vdp_local.h"
#include <mutex>

namespace fabgl {

#define KEYS    "abcdefghijklmnopqrstuvwxyz1234567890-=[]\\;'`,./|"
#define LOWER   "abcdefghijklmnopqrstuvwxyz"
#define UPPER   "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
#define LOWERZ  "abcdefghijklmnopqrstuvwxzy"
#define UPPERZ  "ABCDEFGHIJKLMNOPQRSTUVWXZY"

const KeyboardLayout UKLayout = { "UK",LOWER "1234567890-=[]#;'`,./\\",UPPER "!\"£$%^&*()_+{}~:@¬<>?|","4€`|eéuúiíoóaá" };
const KeyboardLayout USLayout = { "US",LOWER "1234567890-=[]\\;'`,./\\",UPPER "!@#$%^&*()_+{}|:\"~<>?|","" };
const KeyboardLayout GermanLayout = { "German",LOWERZ "1234567890ß´ü+#öä^,.-<",UPPERZ "!\"§$%&/()=?`Ü*'ÖÄ°;:_>","2²3³7{8[9]0}-\\]~|\x7Cq@e€mµ" };
const KeyboardLayout ItalianLayout = { "Italian",LOWER "1234567890'ìè+ùòà\\,.-<",UPPER "!\"£$%&/()=?^é*§ç°|;:_>","7{0}[[]];@'#e€" };
const KeyboardLayout SpanishLayout = { "Spanish",LOWER "1234567890'¡`+çñ´º,.-<",UPPER "!\"·$%&/()=?¿^*ÇÑ¨ª;:_>","1|2@3#4~6¬[[]]'{\\}`\\e€" };
const KeyboardLayout FrenchLayout = { "French","qbcdefghijkl,noparstuvzxyw&é\"'(-è_çà)=^$*mù²;:!<","QBCDEFGHIJKL?NOPARSTUVZXYW1234567890°+¨£µM%³./§>",
                                      "2~3#4{5[6|7`8\\9^0@-]=}]¤e€" };
const KeyboardLayout BelgianLayout = { "Belgian","qbcdefghijkl,noparstuvzxyw&é\"'(§è!çà)-^$µmù²;:=<","QBCDEFGHIJKL?NOPARSTUVZXYW1234567890°_¨*£M%³./+>",
                                       "1|2@3#6^9{0}[[]]'´\\`/~|\\e€" };
const KeyboardLayout NorwegianLayout = { "Norwegian",LOWER "1234567890+\\å¨'øæ|,.-<",UPPER "!\"#¤%&/()=?`Å^*ØÆ§;:_>","2@3£4$7{8[9]0}=´]~e€" };
const KeyboardLayout JapaneseLayout = { "Japanese",LOWER "1234567890-^@[];:`,./\\",UPPER "!\"#$%&'() =~`{}+*~<>?_","" };
#define WORLD   "1¡2²3³4¤5€7½8¾-¥=×qäwåeér®tþyüuúiíoóaásßdðløzæc©nñmµ[«]»\\¬;¶'´,ç/¿"
const KeyboardLayout USInternationalLayout = { "US International",USLayout.plain,USLayout.shifted,WORLD };
const KeyboardLayout USInternationalAltLayout = { "US International (2)",USLayout.plain,USLayout.shifted,WORLD };
const KeyboardLayout SwissGLayout = { "Swiss German",LOWERZ "1234567890'^ü¨$öä§,.-<",UPPERZ "+\"*ç%&/()=?`è!£éà°;:_>","1¦2@3#6¬7|8¢-´=~[[]]'{\\}|\\e€" };
const KeyboardLayout SwissFLayout = { "Swiss French",LOWERZ "1234567890'^è¨$éà§,.-<",UPPERZ "+\"*ç%&/()=?`ü!£öä°;:_>",SwissGLayout.alternate };
const KeyboardLayout DanishLayout = { "Danish",LOWER "1234567890+´å¨'æø½,.-<",UPPER "!\"#¤%&/()=?`Å^*ÆØ§;:_>","2@3£4$7{8[9]0}=|]~|\\e€" };
const KeyboardLayout SwedishLayout = { "Swedish",LOWER "1234567890+´å¨'öä§,.-<",UPPER "!\"#¤%&/()=?`Å^*ÖÄ½;:_>","2@3£4$7{8[9]0}-\\]~||e€" };
const KeyboardLayout PortugueseLayout = { "Portuguese",LOWER "1234567890'«+´~çº\\,.-<",UPPER "!\"#$%&/()=?»*`^Çª|;:_>","2@3£4§7{8[9]0}[¨e€" };
const KeyboardLayout BrazilianPortugueseLayout = { "Brazilian",LOWER "1234567890-=´[]ç~',.;\\",UPPER "!@#$%¨&*()_+`{}Ç^\"<>:|","1¹2²3³4£5¢6¬=§[ª]ºe°" };
const KeyboardLayout DvorakLayout = { "Dvorak","axje.uidchtnmbrl'poygk,qf;1234567890[]/=\\s-`wvz\\","AXJE>UIDCHTNMBRL\"POYGK<QF:!@#$%^&*(){}?+|S_~WVZ|","" };

static const KeyboardLayout *const layouts[] = {                                    // As the firmware numbers them
    &UKLayout,&USLayout,&GermanLayout,&ItalianLayout,&SpanishLayout,&FrenchLayout,&BelgianLayout,&NorwegianLayout,&JapaneseLayout,
    &USInternationalLayout,&USInternationalAltLayout,&SwissGLayout,&SwissFLayout,&DanishLayout,&SwedishLayout,&PortugueseLayout,
    &BrazilianPortugueseLayout,&DvorakLayout
};

/**
 * @brief      The next letter of these. They are all in Latin 1, but for the euro.
 */
static int _Next(const char *&p) {
    const uint8_t c = *p;
    if (c == 0) return 0;
    p++;
    if (c < 0x80) return c;
    if (c < 0xE0) return ((c & 0x1F) << 6) | (*p++ & 0x3F);
    p += 2;
    return 0x80;                                                                    // The euro, in code page 1252
}

static int _At(const char *keys,int n) { int c;do c = _Next(keys); while (n-- > 0 && c != 0);return (c == ' ') ? 0 : c; }

static int _Alternate(const char *pairs,char key) {
    for (;;) {
        const int k = _Next(pairs),c = _Next(pairs);
        if (k == 0) return 0;
        if (k == key) return c;
    }
}

/**
 * @brief      The number of what a key types, in code page 1252
 */
static VirtualKey _VirtualOf(int c) {
    static uint8_t table[256];
    if (table['a'] == 0) {
        for (int i = 0;i < 10;i++) table['0' + i] = VK_0 + i;
        for (int i = 0;i < 26;i++) { table['a' + i] = VK_a + i;table['A' + i] = VK_A + i; }
        static const struct { const char *text;int first; } runs[] = {
            { " ",VK_SPACE },{ "`´'\"=-",VK_GRAVEACCENT },{ "+",VK_PLUS },{ "*\\",VK_ASTERISK },{ "/",VK_SLASH },{ ".:,;&|#@^$£€%!?{}[]()<>_°§~¬",VK_PERIOD },
            { "àèìòù",VK_GRAVE_a },{ "áéíóúýÀÈÌÒÙ",VK_ACUTE_a },{ "ÁÉÍÓÚÝäëïöüÿÄËÏÖÜ",VK_ACUTE_A },{ "âêîôû",VK_CARET_a },{ "ÂÊÎÔÛ",VK_CARET_A },
            { "çÇãõñÃÕÑ",VK_CEDILLA_c },{ "ªß¡¿·¨²¤µæøåÆØÅ¥",VK_UPPER_a }
        };
        for (const auto &r : runs) { const char *p = r.text;for (int n = r.first,k;(k = _Next(p)) != 0;n++) table[k] = n; }
    }
    return (VirtualKey)table[c & 255];
}

static bool _IsLetter(int c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= 0xC0 && c != 0xD7 && c != 0xF7 && c != 0xDF); }

static std::mutex busy;                                                             // On the board, keys come from another task.

/**
 * @param[in]  modifiers  As USB has them : left control, shift, alt, GUI, then the right ones
 */
void Keyboard::usbKey(uint8_t code,uint8_t modifiers,bool down) {
    static const uint8_t others[] = {                                               // From 0x28. 0 is one of the layout's
        VK_RETURN,VK_ESCAPE,VK_BACKSPACE,VK_TAB,VK_SPACE
    };
    static const uint8_t rest[] = {                                                 // From 0x39
        VK_CAPSLOCK,VK_F1,VK_F2,VK_F3,VK_F4,VK_F5,VK_F6,VK_F7,VK_F8,VK_F9,VK_F10,VK_F11,VK_F12,VK_PRINTSCREEN,VK_SCROLLLOCK,VK_PAUSE,VK_INSERT,
        VK_HOME,VK_PAGEUP,VK_DELETE,VK_END,VK_PAGEDOWN,VK_RIGHT,VK_LEFT,VK_DOWN,VK_UP,VK_NUMLOCK
    };
    static const uint8_t padOn[] = { VK_KP_DIVIDE,VK_KP_MULTIPLY,VK_KP_MINUS,VK_KP_PLUS,VK_KP_ENTER,VK_KP_1,VK_KP_2,VK_KP_3,VK_KP_4,VK_KP_5,VK_KP_6,
                                     VK_KP_7,VK_KP_8,VK_KP_9,VK_KP_0,VK_KP_PERIOD };
    static const uint8_t padOff[] = { VK_KP_DIVIDE,VK_KP_MULTIPLY,VK_KP_MINUS,VK_KP_PLUS,VK_KP_ENTER,VK_KP_END,VK_KP_DOWN,VK_KP_PAGEDOWN,VK_KP_LEFT,
                                      VK_KP_CENTER,VK_KP_RIGHT,VK_KP_HOME,VK_KP_UP,VK_KP_PAGEUP,VK_KP_INSERT,VK_KP_DELETE };
    static const uint8_t held[] = { VK_LCTRL,VK_LSHIFT,VK_LALT,VK_LGUI,VK_RCTRL,VK_RSHIFT,VK_RALT,VK_RGUI };

    std::lock_guard<std::mutex> hold(busy);
    const bool shift = modifiers & 0x22,control = modifiers & 0x11,alternate = modifiers & 0x40;
    int vk = VK_NONE,c = 0;
    if (code >= 0x28 && code <= 0x2C) vk = others[code - 0x28];
    else if (code >= 0x39 && code <= 0x53) vk = rest[code - 0x39];
    else if (code >= 0x54 && code <= 0x63) {
        vk = (isNum ? padOn : padOff)[code - 0x54];
        if (isNum || code < 0x59) c = "/*-+\r1234567890."[code - 0x54];
    }
    else if (code == 0x65) vk = VK_APPLICATION;
    else if (code >= 0xE0 && code <= 0xE7) vk = held[code - 0xE0];
    else {
        int n = -1;
        if (code >= 0x04 && code <= 0x31) n = (code <= 0x27) ? code - 0x04 : code - 0x2D + 36;
        else if (code == 0x32) n = 40;                                              // Where America's \ is, but another code
        else if (code >= 0x33 && code <= 0x38) n = code - 0x33 + 41;
        else if (code == 0x64) n = 47;
        if (n < 0) return;
        if (alternate) c = _Alternate(layout->alternate,KEYS[n]);
        else {
            const int plain = _At(layout->plain,n);
            c = _At((shift != (isCaps && _IsLetter(plain))) ? layout->shifted : layout->plain,n);
        }
        if (c == 0 && !control) return;
        if (c == 0) c = _At(layout->plain,n);
        vk = _VirtualOf(c);
        if (control) {
            const int letter = _At(layout->plain,n);
            if (letter >= 'a' && letter <= 'z') { c = letter - 'a' + 1;vk = VK_a + letter - 'a'; }
            else if (c >= '[' && c <= '_') c -= 0x40;
        }
    }
    if (vk == VK_RETURN) c = 13;
    if (vk == VK_ESCAPE) c = 27;
    if (vk == VK_BACKSPACE) c = 8;
    if (vk == VK_TAB) c = 9;
    if (vk == VK_SPACE) c = ' ';
    if (vk == VK_DELETE) c = 127;
    if (down && vk == VK_CAPSLOCK) isCaps = !isCaps;
    if (down && vk == VK_NUMLOCK) isNum = !isNum;
    if (down && vk == VK_SCROLLLOCK) isScroll = !isScroll;
    if (down) pressedAs[code] = vk; else { vk = pressedAs[code];pressedAs[code] = VK_NONE; } // What went down is what comes up.
    if (vk < VK_LAST) isDown[vk] = down;

    VirtualKeyItem item;
    memset(&item,0,sizeof(item));
    item.vk = (VirtualKey)vk;item.down = down;item.ASCII = c;item.scancode[0] = code;
    item.CTRL = control;item.SHIFT = shift;item.LALT = (modifiers & 4) != 0;item.RALT = alternate;item.GUI = (modifiers & 0x88) != 0;
    item.CAPSLOCK = isCaps;item.NUMLOCK = isNum;item.SCROLLLOCK = isScroll;
    _Add(item);
    const bool repeats = code < 0xE0 && vk != VK_CAPSLOCK && vk != VK_NUMLOCK && vk != VK_SCROLLLOCK;
    if (down && repeats) { repeating = item;repeatCode = code;repeatAt = VDPMilliseconds() + repeatDelay; }
    if (!down && code == repeatCode) repeatCode = -1;
}

bool Keyboard::getNextVirtualKey(VirtualKeyItem *item,int timeout) {
    const uint32_t start = VDPMilliseconds();
    for (;;) {
        {
            std::lock_guard<std::mutex> hold(busy);
            if (in != out) { *item = queue[out % QUEUE];out = out + 1;return true; }
            if (repeatCode >= 0 && (int32_t)(VDPMilliseconds() - repeatAt) >= 0) {
                repeatAt = VDPMilliseconds() + repeatRate;
                *item = repeating;
                return true;
            }
        }
        if (timeout >= 0 && VDPMilliseconds() - start >= (uint32_t)timeout) return false;
        VDPWait();
    }
}

void Keyboard::injectVirtualKey(VirtualKey vk,bool down,bool) {
    std::lock_guard<std::mutex> hold(busy);
    VirtualKeyItem item;
    memset(&item,0,sizeof(item));
    item.vk = vk;item.down = down;
    if (vk < VK_LAST) isDown[vk] = down;
    item.ASCII = std::max(0,virtualKeyToASCII(item,nullptr));
    _Add(item);
}

void Keyboard::reset() {
    std::lock_guard<std::mutex> hold(busy);
    in = out = 0;repeatCode = -1;isNum = true;isCaps = isScroll = false;
    repeatRate = 100;repeatDelay = 500;
    memset(isDown,0,sizeof(isDown));memset(pressedAs,0,sizeof(pressedAs));
}

int virtualKeyToASCII(const VirtualKeyItem &item,const CodePage *) {
    if (item.ASCII != 0) return item.ASCII;
    for (int c = 32;c < 256;c++) if (_VirtualOf(c) == item.vk) return c;
    switch (item.vk) {
        case VK_RETURN: case VK_KP_ENTER: return 13;
        case VK_ESCAPE: return 27;
        case VK_BACKSPACE: return 8;
        case VK_TAB: return 9;
        case VK_DELETE: return 127;
        default: return -1;
    }
}

// *******************************************************************************************
//
//                                             The mouse
//
// *******************************************************************************************

void Mouse::moved(int dx,int dy,int dz,int b) {
    std::lock_guard<std::mutex> hold(busy);
    x += dx;y += dy;z += dz;buttons = b;isMoved = true;
}

bool Mouse::getNextDelta(MouseDelta *d,int) {
    std::lock_guard<std::mutex> hold(busy);
    if (!isMoved) return false;
    memset(d,0,sizeof(*d));
    d->deltaX = x;d->deltaY = -y;d->deltaZ = z;                                     // Up is more, as the real one says it
    d->buttons.left = buttons & 1;d->buttons.right = (buttons >> 1) & 1;d->buttons.middle = (buttons >> 2) & 1;
    x = y = z = 0;isMoved = false;
    return true;
}

void Mouse::updateAbsolutePosition(MouseDelta *d) {
    where.X = tclamp(where.X + d->deltaX,0,width - 1);
    where.Y = tclamp(where.Y - d->deltaY,0,height - 1);
    where.wheelDelta = d->deltaZ;where.buttons = d->buttons;
}

static Keyboard theKeyboard;
static Mouse theMouse;
Keyboard *PS2Controller::keyboard() { return &theKeyboard; }
Mouse *PS2Controller::mouse() { return &theMouse; }

}

bool VDPFindKey(uint8_t c,uint8_t *code,uint8_t *modifiers) {
    using namespace fabgl;
    *modifiers = 0;
    *code = (c == '\n' || c == '\r') ? 0x28 : (c == 27) ? 0x29 : (c == 8) ? 0x2A : (c == '\t') ? 0x2B : (c == ' ') ? 0x2C : 0;
    if (*code != 0) return true;
    const KeyboardLayout *l = theKeyboard.getLayout();
    for (int shift = 0;shift < 2;shift++) for (int n = 0;n < 48;n++) if (_At(shift ? l->shifted : l->plain,n) == c) {
        *code = (n < 36) ? n + 0x04 : (n < 41) ? n - 36 + 0x2D : (n < 47) ? n - 41 + 0x33 : 0x64;*modifiers = shift ? 0x02 : 0;
        return true;
    }
    return false;
}

void VDPKey(uint8_t code,uint8_t modifiers,bool isDown) { fabgl::theKeyboard.usbKey(code,modifiers,isDown); }
void VDPMouse(int dx,int dy,int dz,int buttons) { fabgl::theMouse.moved(dx,dy,dz,buttons); }
void VDPSetLayout(int n) { if (VDPLayoutName(n) != nullptr) fabgl::theKeyboard.setLayout(fabgl::layouts[n]); }
const char *VDPLayoutName(int n) { return (n >= 0 && n < (int)(sizeof(fabgl::layouts) / sizeof(fabgl::layouts[0]))) ? fabgl::layouts[n]->name : nullptr; }
