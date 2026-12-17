#include "puzzleScripts.h"

#include <algorithm>
#include <cstring>

namespace {

constexpr size_t kThreads = 6;            // FUN_0046fef9: FUN_00471e2e(.., 6)
constexpr size_t kStackSize = 0x1000;     // setOtherScriptNatives
constexpr size_t kButtons = 16;           // +0x148 to +0x1C8, 8 bytes each

// The handles the scripts get for the things of the screen (the game hands
// them pointers): a kind and a number
enum HandleKind : uint32_t { kImageHandle = 1, kTextHandle = 2, kPolygonHandle = 3, kObjectHandle = 4 };

int32_t handle(HandleKind kind, size_t number)
{
    return int32_t((uint32_t(kind) << 24) | uint32_t(number));
}

uint32_t readU32(const std::vector<uint8_t>& b, size_t at)
{
    if (at + 4 > b.size())
        return 0;
    return uint32_t(b[at]) | uint32_t(b[at + 1]) << 8 | uint32_t(b[at + 2]) << 16 | uint32_t(b[at + 3]) << 24;
}

int32_t readI32(const std::vector<uint8_t>& b, size_t at)
{
    return int32_t(readU32(b, at));
}

int16_t readI16(const std::vector<uint8_t>& b, size_t at)
{
    if (at + 2 > b.size())
        return 0;
    return int16_t(uint16_t(b[at] | (b[at + 1] << 8)));
}

// A colour of the scripts: red, green, blue as three arguments
uint32_t colourOf(int32_t red, int32_t green, int32_t blue)
{
    return (uint32_t(red) & 0xFF) | (uint32_t(green) & 0xFF) << 8 | (uint32_t(blue) & 0xFF) << 16;
}

} // namespace

// The functions of the screens (table 0x4C7EE4): they reach its private
// parts through this
struct PuzzleScreen::Access {
    static PuzzleScreen& of(void* c) { return *static_cast<PuzzleScreen*>(c); }

    template <typename T>
    static T* thing(std::vector<T>& list, HandleKind kind, int32_t h)
    {
        const uint32_t number = uint32_t(h) & 0xFFFFFFu;
        if ((uint32_t(h) >> 24) != kind || number >= list.size())
            return nullptr;
        return &list[number];
    }
    static PuzzleImage* image(void* c, int32_t h) { return thing(of(c).images, kImageHandle, h); }
    static PuzzleText* text(void* c, int32_t h) { return thing(of(c).texts, kTextHandle, h); }
    static PuzzlePolygon* polygon(void* c, int32_t h) { return thing(of(c).polygons, kPolygonHandle, h); }
    static PuzzleObject* object(void* c, int32_t h) { return thing(of(c).objects, kObjectHandle, h); }

    // 0: a script known by a number, found by another (FUN_0047110f)
    static NativeResult know(ScriptMachine& m, void* c)
    {
        PuzzleScreen& s = of(c);
        for (Known& k : s.known_)
            if (k.place == 0) {
                k.number = int16_t(m.argument(0));
                k.place = s.scriptPlace(m.argument(4));
                break;
            }
        return NativeResult::Continue;
    }

    // 1, 61: a script (argument 0) started when one of these buttons
    // (argument 4) is pressed, or while one is held (FUN_004711d4,
    // FUN_0047123c)
    template <bool Held>
    static NativeResult button(ScriptMachine& m, void* c)
    {
        PuzzleScreen& s = of(c);
        if (s.buttons_.size() < kButtons)
            s.buttons_.push_back({ m.argument(0), uint32_t(int32_t(int16_t(m.argument(4)))), Held });
        s.know(m.argument(0));
        return NativeResult::Continue;
    }

    // 2: starts the script argument 0 and waits until it is over
    // (FUN_00471748 on the first call: started and run at once;
    // FUN_0047178a)
    static NativeResult callScript(ScriptMachine& m, void* c)
    {
        PuzzleScreen& s = of(c);
        const int number = m.argument(0);
        if (m.retries() == 0) {
            const int thread = s.startScript(number, true);
            if (thread >= 0) {
                ScriptMachine& other = *s.threads_[size_t(thread)].machine;
                other.run(s.natives(), 0);
            }
        }
        for (Thread& t : s.threads_)
            if (t.waited && t.script == number) {
                if (t.machine->busy())
                    return NativeResult::Retry;
                t.waited = false;
                break;
            }
        return NativeResult::Continue;
    }

    // 3: starts the script argument 0 (FUN_00471722)
    static NativeResult startScript(ScriptMachine& m, void* c)
    {
        of(c).startScript(m.argument(0), false);
        return NativeResult::Continue;
    }

    // 4: the result (argument 0) and the screen closes (FUN_0046fe79); 65
    // also the second result (argument 4)
    static NativeResult finish(ScriptMachine& m, void* c)
    {
        of(c).result_ = m.argument(0);
        of(c).done_ = true;
        return NativeResult::Continue;
    }
    static NativeResult finishTwo(ScriptMachine& m, void* c)
    {
        of(c).result_ = m.argument(0);
        of(c).secondResult_ = m.argument(4);
        of(c).done_ = true;
        return NativeResult::Continue;
    }

    // 13, 21, 44, 54: the handle of a text, picture, polygon or object by its
    // number (argument 0; result at 4). 54 gives 0 past the last
    // (FUN_00470f94); the others do not look
    template <HandleKind Kind>
    static NativeResult handleOf(ScriptMachine& m, void* c)
    {
        PuzzleScreen& s = of(c);
        const int32_t n = m.argument(0);
        const size_t count = Kind == kImageHandle   ? s.images.size()
                             : Kind == kTextHandle  ? s.texts.size()
                             : Kind == kPolygonHandle ? s.polygons.size()
                                                      : s.objects.size();
        m.setArgument(4, n >= 0 && size_t(n) < count ? handle(Kind, size_t(n)) : 0);
        return NativeResult::Continue;
    }

    // 14, 22: the colour of a text or a picture (arguments 4, 8, 12: red,
    // green, blue)
    static NativeResult textColour(ScriptMachine& m, void* c)
    {
        if (PuzzleText* t = text(c, m.argument(0)))
            t->colour = colourOf(m.argument(4), m.argument(8), m.argument(12));
        return NativeResult::Continue;
    }
    static NativeResult imageColour(ScriptMachine& m, void* c)
    {
        if (PuzzleImage* i = image(c, m.argument(0)))
            i->colour = colourOf(m.argument(4), m.argument(8), m.argument(12));
        return NativeResult::Continue;
    }

    // 16, 24: where a text or a picture is (arguments 4, 8); 19, 20, 28, 29
    // read it (result at 4)
    static NativeResult textPlace(ScriptMachine& m, void* c)
    {
        if (PuzzleText* t = text(c, m.argument(0))) {
            t->x = m.argument(4);
            t->y = m.argument(8);
        }
        return NativeResult::Continue;
    }
    static NativeResult imagePlace(ScriptMachine& m, void* c)
    {
        if (PuzzleImage* i = image(c, m.argument(0))) {
            i->x = m.argument(4);
            i->y = m.argument(8);
        }
        return NativeResult::Continue;
    }
    template <bool Y>
    static NativeResult textWhere(ScriptMachine& m, void* c)
    {
        const PuzzleText* t = text(c, m.argument(0));
        m.setArgument(4, t ? (Y ? t->y : t->x) : 0);
        return NativeResult::Continue;
    }
    template <bool Y>
    static NativeResult imageWhere(ScriptMachine& m, void* c)
    {
        const PuzzleImage* i = image(c, m.argument(0));
        m.setArgument(4, i ? (Y ? i->y : i->x) : 0);
        return NativeResult::Continue;
    }

    // 17: the text a text shows (argument 4, FUN_0046e570)
    static NativeResult textNumber(ScriptMachine& m, void* c)
    {
        if (PuzzleText* t = text(c, m.argument(0)))
            t->text = m.argument(4);
        return NativeResult::Continue;
    }

    // 18, 27, 48: a text, picture or polygon shown or not (argument 4)
    static NativeResult textShown(ScriptMachine& m, void* c)
    {
        if (PuzzleText* t = text(c, m.argument(0)))
            t->shown = m.argument(4) != 0;
        return NativeResult::Continue;
    }
    static NativeResult imageShown(ScriptMachine& m, void* c)
    {
        if (PuzzleImage* i = image(c, m.argument(0)))
            i->shown = m.argument(4) != 0;
        return NativeResult::Continue;
    }
    static NativeResult polygonShown(ScriptMachine& m, void* c)
    {
        if (PuzzlePolygon* p = polygon(c, m.argument(0)))
            p->shown = m.argument(4) != 0;
        return NativeResult::Continue;
    }

    // 23: the first byte of a picture's object (argument 4; not known what
    // it does)
    static NativeResult imageFlag(ScriptMachine& m, void* c)
    {
        if (PuzzleImage* i = image(c, m.argument(0)))
            i->flag = m.argument(4) != 0;
        return NativeResult::Continue;
    }

    // 26: the picture of the file a picture shows (argument 4, FUN_0046e0bf)
    static NativeResult imagePicture(ScriptMachine& m, void* c)
    {
        if (PuzzleImage* i = image(c, m.argument(0)))
            i->picture = m.argument(4);
        return NativeResult::Continue;
    }

    // 45: the colour of a corner of a polygon (argument 4; -1 all of them;
    // red, green, blue: 8, 12, 16)
    static NativeResult polygonColour(ScriptMachine& m, void* c)
    {
        PuzzlePolygon* p = polygon(c, m.argument(0));
        const int corner = m.argument(4);
        const uint32_t colour = colourOf(m.argument(8), m.argument(12), m.argument(16));
        if (p && corner == -1)
            std::fill(std::begin(p->colour), std::end(p->colour), colour);
        else if (p && corner >= 0 && corner < 4)
            p->colour[corner] = colour;
        return NativeResult::Continue;
    }

    // 46: how a polygon blends (argument 4)
    static NativeResult polygonMode(ScriptMachine& m, void* c)
    {
        if (PuzzlePolygon* p = polygon(c, m.argument(0)))
            p->mode = m.argument(4);
        return NativeResult::Continue;
    }

    // 47: where a corner of a polygon is (argument 4; x 8, y 12). With -1 the
    // game moves corners 3, 2 and 1 by where they are from corner 0, which
    // it leaves (FUN_0047303d)
    static NativeResult polygonCorner(ScriptMachine& m, void* c)
    {
        PuzzlePolygon* p = polygon(c, m.argument(0));
        const int corner = m.argument(4);
        if (!p)
            return NativeResult::Continue;
        if (corner == -1) {
            for (int k = 3; k != 0; k--) {
                p->x[k] = m.argument(8) + int16_t(p->x[k] - p->x[0]);
                p->y[k] = m.argument(12) + int16_t(p->y[k] - p->y[0]);
            }
        } else if (corner >= 0 && corner < 4) {
            p->x[corner] = m.argument(8);
            p->y[corner] = m.argument(12);
        }
        return NativeResult::Continue;
    }

    // 49, 50: where a corner of a polygon is (argument 4; result at 8)
    template <bool Y>
    static NativeResult polygonWhere(ScriptMachine& m, void* c)
    {
        const PuzzlePolygon* p = polygon(c, m.argument(0));
        const int corner = m.argument(4);
        m.setArgument(8, p && corner >= 0 && corner < 4 ? (Y ? p->y[corner] : p->x[corner]) : 0);
        return NativeResult::Continue;
    }

    // 51: a timer: the script argument 0 starts in argument 4 milliseconds
    // (FUN_004712a4: with all eight counting, the one nearest its end goes
    // off at once and makes room)
    static NativeResult timer(ScriptMachine& m, void* c)
    {
        PuzzleScreen& s = of(c);
        Timer* free = nullptr;
        for (Timer& t : s.timers_)
            if (t.left < 1) {
                free = &t;
                break;
            }
        if (!free) {
            free = &s.timers_[0];
            for (Timer& t : s.timers_)
                if (t.left < free->left)
                    free = &t;
            s.startKnown(free->script);
        }
        free->script = m.argument(0);
        free->left = m.argument(4);
        free->known = s.know(m.argument(0));
        return NativeResult::Continue;
    }

    // 52: a sound of the bank (argument 0; FUN_00471870)
    static NativeResult sound(ScriptMachine& m, void* c)
    {
        of(c).sounds.push_back(m.argument(0) & 0xFF);
        return NativeResult::Continue;
    }

    // 53, 66: the result and the second (at 0)
    static NativeResult getResult(ScriptMachine& m, void* c)
    {
        m.setArgument(0, of(c).result_);
        return NativeResult::Continue;
    }
    static NativeResult getSecondResult(ScriptMachine& m, void* c)
    {
        m.setArgument(0, of(c).secondResult_);
        return NativeResult::Continue;
    }

    // 55: where an object is: the axes of argument 4 (1 x, 2 y, 4 z) to
    // argument 8 (FUN_0047331b); 59 moves them by it (FUN_0046ef56); 56 reads
    // one (result at 8)
    static NativeResult objectPlace(ScriptMachine& m, void* c)
    {
        if (PuzzleObject* o = object(c, m.argument(0)))
            for (int axis = 0; axis < 3; axis++)
                if (m.argument(4) & (1 << axis))
                    o->place[axis] = float(m.argument(8));
        return NativeResult::Continue;
    }
    static NativeResult objectMove(ScriptMachine& m, void* c)
    {
        if (PuzzleObject* o = object(c, m.argument(0)))
            for (int axis = 0; axis < 3; axis++)
                if (m.argument(4) & (1 << axis))
                    o->place[axis] += float(m.argument(8));
        return NativeResult::Continue;
    }
    static NativeResult objectWhere(ScriptMachine& m, void* c)
    {
        int32_t value = 0;
        if (const PuzzleObject* o = object(c, m.argument(0)))
            for (int axis = 0; axis < 3; axis++)
                if (m.argument(4) & (1 << axis))
                    value = int32_t(o->place[axis]);
        m.setArgument(8, value);
        return NativeResult::Continue;
    }

    // 57: how an object is turned: the axes of argument 4 to argument 8
    // degrees (FUN_00473462); 60 turns them by it (FUN_0046eea3); 58 reads
    // one (result at 8)
    static NativeResult objectTurn(ScriptMachine& m, void* c)
    {
        if (PuzzleObject* o = object(c, m.argument(0)))
            for (int axis = 0; axis < 3; axis++)
                if (m.argument(4) & (1 << axis))
                    o->angles[axis] = float(m.argument(8));
        return NativeResult::Continue;
    }
    static NativeResult objectTurnBy(ScriptMachine& m, void* c)
    {
        if (PuzzleObject* o = object(c, m.argument(0)))
            for (int axis = 0; axis < 3; axis++)
                if (m.argument(4) & (1 << axis))
                    o->angles[axis] += float(m.argument(8));
        return NativeResult::Continue;
    }
    static NativeResult objectTurned(ScriptMachine& m, void* c)
    {
        int32_t value = 0;
        if (const PuzzleObject* o = object(c, m.argument(0)))
            for (int axis = 0; axis < 3; axis++)
                if (m.argument(4) & (1 << axis))
                    value = int32_t(o->angles[axis]);
        m.setArgument(8, value);
        return NativeResult::Continue;
    }

    // 62, 63, 64: texts for the makers (do nothing in this version)
    static NativeResult nothing(ScriptMachine&, void*) { return NativeResult::Continue; }

    // 67: a voice of xa\ by its number (argument 0; FUN_00480e32); 68 whether
    // one plays (at 0); 69 stops it. The dictaphone (book\MGDICTA, script
    // 1008) calls 68 over and over until its first voice ends, then plays the
    // next: the game's machine runs a script with no limit of instructions
    // (FUN_00411a32), so it waited there; ours stops a script that runs too
    // long in one frame, so 68 lets the frame end while a voice plays and the
    // script goes on asking in the next one
    static NativeResult playVoice(ScriptMachine& m, void* c)
    {
        of(c).voice = m.argument(0);
        of(c).voicePlaying = true;
        return NativeResult::Continue;
    }
    static NativeResult isVoicePlaying(ScriptMachine& m, void* c)
    {
        m.setArgument(0, of(c).voicePlaying ? 1 : 0);
        return of(c).voicePlaying ? NativeResult::Yield : NativeResult::Continue;
    }
    static NativeResult stopVoice(ScriptMachine&, void* c)
    {
        of(c).stopVoice = true;
        return NativeResult::Continue;
    }

    // 70, 71: the buttons that started the last script (pressed, held; at 0)
    static NativeResult pressedButtons(ScriptMachine& m, void* c)
    {
        m.setArgument(0, int32_t(of(c).pressed_));
        return NativeResult::Continue;
    }
    static NativeResult heldButtons(ScriptMachine& m, void* c)
    {
        m.setArgument(0, int32_t(of(c).held_));
        return NativeResult::Continue;
    }

    static void noteMissing(int number, void* c)
    {
        PuzzleScreen& s = of(c);
        if (number >= 0 && size_t(number) < s.missingSeen_.size() && !s.missingSeen_[size_t(number)]) {
            s.missingSeen_[size_t(number)] = 1;
            s.missing.push_back(number);
        }
    }

    static const std::array<ScriptNative, 72>& table()
    {
        static const std::array<ScriptNative, 72> f = [] {
            std::array<ScriptNative, 72> t{};
            t[0] = know;
            t[1] = button<false>;
            t[2] = callScript;
            t[3] = startScript;
            t[4] = finish;
            t[13] = handleOf<kTextHandle>;
            t[14] = textColour;
            t[15] = nothing;  // a value of the text's font object (FUN_004a8acd): not known
            t[16] = textPlace;
            t[17] = textNumber;
            t[18] = textShown;
            t[19] = textWhere<false>;
            t[20] = textWhere<true>;
            t[21] = handleOf<kImageHandle>;
            t[22] = imageColour;
            t[23] = imageFlag;
            t[24] = imagePlace;
            t[25] = nothing;  // +8 of the picture's sprite: not known
            t[26] = imagePicture;
            t[27] = imageShown;
            t[28] = imageWhere<false>;
            t[29] = imageWhere<true>;
            t[44] = handleOf<kPolygonHandle>;
            t[45] = polygonColour;
            t[46] = polygonMode;
            t[47] = polygonCorner;
            t[48] = polygonShown;
            t[49] = polygonWhere<false>;
            t[50] = polygonWhere<true>;
            t[51] = timer;
            t[52] = sound;
            t[53] = getResult;
            t[54] = handleOf<kObjectHandle>;
            t[55] = objectPlace;
            t[56] = objectWhere;
            t[57] = objectTurn;
            t[58] = objectTurned;
            t[59] = objectMove;
            t[60] = objectTurnBy;
            t[61] = button<true>;
            t[62] = nothing;
            t[63] = nothing;
            t[64] = nothing;
            t[65] = finishTwo;
            t[66] = getSecondResult;
            t[67] = playVoice;
            t[68] = isVoicePlaying;
            t[69] = stopVoice;
            t[70] = pressedButtons;
            t[71] = heldButtons;
            return t;
        }();
        return f;
    }
};

namespace {

ScriptNatives puzzleNatives(PuzzleScreen* screen)
{
    const auto& table = PuzzleScreen::Access::table();
    return { table.data(), table.size(), screen, PuzzleScreen::Access::noteMissing };
}

} // namespace

ScriptNatives PuzzleScreen::natives()
{
    return puzzleNatives(this);
}

bool PuzzleScreen::load(const std::vector<uint8_t>& block)
{
    *this = PuzzleScreen();
    if (block.size() < 0x60)
        return false;
    block_ = block;
    const std::vector<uint8_t>& b = block_;
    auto count = [&](size_t at) { return size_t(std::max<int16_t>(0, readI16(b, at))); };
    auto list = [&](size_t at, size_t n, size_t size) {
        const size_t place = readU32(b, at);
        return place != 0 && place + n * size <= b.size() ? place : 0;
    };
    // The pictures (+0 how many, +0x20 where)
    if (const size_t at = list(0x20, count(0), 0x1C))
        for (size_t k = 0; k < count(0); k++) {
            const size_t e = at + 0x1C * k;
            PuzzleImage i;
            i.x = readI32(b, e + 4);
            i.y = readI32(b, e + 8);
            i.colour = readU32(b, e + 0x10) & 0xFFFFFF;
            i.blend = readI16(b, e + 0x14);
            i.picture = readI16(b, e + 0x16);
            i.priority = readI32(b, e + 0x18);
            images.push_back(i);
        }
    // The texts (+2, +0x24)
    if (const size_t at = list(0x24, count(2), 0x20))
        for (size_t k = 0; k < count(2); k++) {
            const size_t e = at + 0x20 * k;
            PuzzleText t;
            t.flags = readU32(b, e);
            t.x = readI32(b, e + 4);
            t.y = readI32(b, e + 8);
            t.colour = readU32(b, e + 0x10) & 0xFFFFFF;
            t.text = readI16(b, e + 0x16);
            t.font = readI16(b, e + 0x18);
            texts.push_back(t);
        }
    // The polygons (+0xA, +0x30)
    if (const size_t at = list(0x30, count(0xA), 0x4C))
        for (size_t k = 0; k < count(0xA); k++) {
            const size_t e = at + 0x4C * k;
            PuzzlePolygon p;
            for (int c = 0; c < 4; c++) {
                p.x[c] = readI32(b, e + 4 + 12 * size_t(c));
                p.y[c] = readI32(b, e + 8 + 12 * size_t(c));
                p.colour[c] = readU32(b, e + 0x34 + 4 * size_t(c)) & 0xFFFFFF;
            }
            p.mode = readI16(b, e + 0x44);
            p.priority = readI32(b, e + 0x48);
            polygons.push_back(p);
        }
    // The 3D objects (+8, +0x3C), lights (+0xE, +0x38), cameras (+0x10, +0x40)
    if (const size_t at = list(0x3C, count(8), 0x20))
        for (size_t k = 0; k < count(8); k++) {
            const size_t e = at + 0x20 * k;
            PuzzleObject o;
            for (int i = 0; i < 3; i++) {
                o.place[i] = float(readI32(b, e + 4 + 4 * size_t(i)));
                o.angles[i] = float(readI32(b, e + 0x10 + 4 * size_t(i)));
            }
            o.model = readI16(b, e + 0x1C);
            objects.push_back(o);
        }
    if (const size_t at = list(0x38, count(0xE), 0x20))
        for (size_t k = 0; k < count(0xE); k++) {
            const size_t e = at + 0x20 * k;
            PuzzleLight l;
            for (int i = 0; i < 3; i++)
                l.place[i] = float(readI32(b, e + 4 + 4 * size_t(i)));
            l.colour = readU32(b, e + 0x10) & 0xFFFFFF;
            l.inner = readI32(b, e + 0x14);
            l.outer = readI32(b, e + 0x18);
            lights.push_back(l);
        }
    if (const size_t at = list(0x40, count(0x10), 0x20))
        for (size_t k = 0; k < count(0x10); k++) {
            const size_t e = at + 0x20 * k;
            PuzzleCamera c;
            for (int i = 0; i < 3; i++) {
                c.place[i] = float(readI32(b, e + 4 + 4 * size_t(i)));
                c.angles[i] = float(readI32(b, e + 0x10 + 4 * size_t(i)));
            }
            c.focal = readI32(b, e + 0x1C);
            cameras.push_back(c);
        }
    // Its own variables (FUN_00471075) and six machines
    const int16_t size = readI16(b, 0x16);
    variables_.assign(size != 0 ? size_t(uint16_t(size)) : 0x400, 0);
    for (size_t k = 0; k < kThreads; k++) {
        Thread t;
        t.machine = std::make_unique<ScriptMachine>(kStackSize, &variables_);
        threads_.push_back(std::move(t));
    }
    missingSeen_.assign(72, 0);
    return scriptPlace(0) != 0;
}

uint32_t PuzzleScreen::scriptPlace(int number) const
{
    const size_t count = size_t(std::max<int16_t>(0, readI16(block_, 0x14)));
    const size_t at = readU32(block_, 0x4C);
    for (size_t k = 0; k < count && at != 0; k++)
        if (readI32(block_, at + 8 * k + 4) == number)
            return readU32(block_, at + 8 * k);
    return 0;
}

int PuzzleScreen::startScript(int number, bool waited)
{
    const uint32_t place = scriptPlace(number);
    if (place == 0)
        return -1;
    for (size_t k = 0; k < threads_.size(); k++) {
        Thread& t = threads_[k];
        if (t.machine->busy() || t.waited)
            continue;
        if (!t.machine->start(block_.data(), block_.size(), place))
            return -1;
        if (waited) {
            t.waited = true;
            t.script = number;
        }
        return int(k);
    }
    return -1;
}

void PuzzleScreen::startKnown(int number)
{
    for (const Known& k : known_)
        if (k.place != 0 && k.number == number) {
            startScript(number, false);
            return;
        }
}

int PuzzleScreen::know(int number)
{
    for (size_t k = 0; k < known_.size(); k++)
        if (known_[k].place == 0) {
            known_[k].number = int16_t(number);
            known_[k].place = scriptPlace(number);
            return int(k);
        }
    return int(known_.size());
}

void PuzzleScreen::runAll(int milliseconds)
{
    const ScriptNatives n = natives();
    for (Thread& t : threads_)
        if (t.machine->busy())
            t.machine->run(n, float(milliseconds));
}

void PuzzleScreen::open(int32_t result, int32_t secondResult)
{
    result_ = result;
    secondResult_ = secondResult;
    done_ = false;
    startScript(0, false);
    runAll(0);
}

void PuzzleScreen::step(uint32_t pressed, uint32_t held, int milliseconds)
{
    // The buttons (FUN_004713f3)
    for (const Button& button : buttons_) {
        if (!button.held && (button.mask & pressed) != 0) {
            pressed_ = pressed;
            startKnown(button.script);
        }
        if (button.held && (button.mask & held) != 0) {
            held_ = held;
            startKnown(button.script);
        }
    }
    // The timers (FUN_0047149e): the script starts and its number is known
    // no more
    for (Timer& t : timers_)
        if (t.left > 0) {
            t.left -= milliseconds;
            if (t.left < 1) {
                startKnown(t.script);
                t.left = 0;
                if (t.known >= 0 && size_t(t.known) < known_.size())
                    known_[size_t(t.known)].place = 0;
            }
        }
    // Script 2, then all of them (FUN_004715bf)
    startScript(2, false);
    runAll(milliseconds);
}

void PuzzleScreen::close()
{
    startScript(1, false);
    runAll(0);
}
