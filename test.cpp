/* 
 AI-generated (Claude Opus 5.5), December 2026.
 Hand-verified by me that these are indeed correct tests with the correct results.
*/

#include "t414.hpp"

#include <cstdio>
#include <cstring>
#include <vector>

using namespace t414;
using Bytes = std::vector<uint8_t>;

namespace {

int checks = 0, failures = 0;

#define CHECK(cond)                                                              \
    do {                                                                         \
        ++checks;                                                                \
        if (!(cond)) {                                                           \
            ++failures;                                                          \
            std::printf("%s:%d: CHECK(%s) failed\n", __FILE__, __LINE__, #cond); \
        }                                                                        \
    } while (0)

constexpr uint32_t X = 0x8000'0100u; // where test code is loaded
constexpr uint32_t W = 0x8000'0400u; // test workspace

uint32_t u(int32_t v) { return static_cast<uint32_t>(v); }

// A fresh machine with code at X, Iptr = X, Wptr = W.
Machine machine(const Bytes& code)
{
    Machine t;
    t.load(code, X);
    t.Iptr = X;
    t.Wptr = W;
    return t;
}

void steps(Machine& t, int n)
{
    while (n-- > 0) t.step();
}

// One instruction with the stack set directly.
Machine op(const Bytes& code, uint32_t a, uint32_t b = 0, uint32_t c = 0)
{
    Machine t = machine(code);
    t.A = a;
    t.B = b;
    t.C = c;
    t.step();
    return t;
}

uint32_t size(const Bytes& code) { return static_cast<uint32_t>(code.size()); }

// ------------------------------------------------------------------------------

void testMemory() // CWG p.5 s.3.1, p.6 s.3.2
{
    Machine t;
    t.writeWord(MostNeg, 0x1122'3344u);
    CHECK(t.readByte(MostNeg) == 0x44); // little-endian
    CHECK(t.readByte(MostNeg + 3) == 0x11);
    CHECK(t.firstFault == Status::Ok);
    t.writeWord(0x7FFF'FFFCu, 1); // far out of range
    CHECK(t.firstFault == Status::FaultRange);

    Machine m;
    m.readWord(MostNeg + 2);
    CHECK(m.firstFault == Status::FaultAlign);

    Machine e;
    e.writeWord(MostNeg + DefaultMemoryBytes - 4, 7); // last word: ok
    CHECK(e.firstFault == Status::Ok);
    e.readByte(MostNeg + DefaultMemoryBytes); // one past: not
    CHECK(e.firstFault == Status::FaultRange);
}

void testConstants() // CWG p.84 Table 10.1; App. C p.113; p.127
{
    CHECK(linkOutput(0) == 0x8000'0000u);
    CHECK(linkOutput(3) == 0x8000'000Cu);
    CHECK(linkInput(0) == 0x8000'0010u);
    CHECK(linkInput(3) == 0x8000'001Cu);
    CHECK(EventChannel == 0x8000'0020u);
    CHECK(TPtrLoc0 == 0x8000'0024u && TPtrLoc1 == 0x8000'0028u);
    CHECK(SaveArea == 0x8000'002Cu);
    CHECK(MemStart == 0x8000'0048u);
    CHECK(NotProcess == MostNeg && MostPos == MostNeg - 1);
    CHECK(ByteSelectMask == BytesPerWord - 1 && (1u << ByteSelectLength) == BytesPerWord);
    CHECK(static_cast<uint32_t>(Op::Out) == 0x0B); // Errata p.117
}

void testDecoding() // CWG p.7 s.4.2; p.132
{
    struct Case {
        Bytes code;
        uint32_t value;
    };
    const Case cases[] = {
        {{0x45}, 5},
        {{0x21, 0x22, 0x43}, 0x123},
        {{0x60, 0x4F}, 0xFFFF'FFFFu},       // -1
        {{0x23, 0x6E, 0x48}, 0xFFFF'FC18u}, // -1000
        {{0x21, 0x62, 0x43}, 0xFFFF'FED3u}, // -301
        {{0x27, 0x2F, 0x2F, 0x2F, 0x2F, 0x2F, 0x2F, 0x4F}, 0x7FFF'FFFFu},
        {{0x27, 0x2F, 0x2F, 0x2F, 0x2F, 0x2F, 0x6F, 0x40}, 0x8000'0000u},
        {{0x60, 0x60, 0x4F}, 0xFFu},
        {{0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x28, 0x49}, 0x2345'6789u},
    };
    for (const Case& c : cases) {
        Machine t = machine(c.code);
        t.step();
        CHECK(t.A == c.value);
        CHECK(t.Iptr == X + size(c.code));
        CHECK(t.Oreg == 0);
        CHECK(t.instructions == 1); // prefixes included in one instruction
        CHECK(t.fetches == c.code.size());
    }
}

void testDirect() // CWG pp.133-134
{
    Machine t = machine({0x41, 0x26, 0x43, 0x12, 0xE0}); // ldc 1; ldc 99; ldlp 2; stnl 0
    steps(t, 4);
    CHECK(t.readWord(W + 8) == 99); // stnl: address A, value B
    CHECK(t.A == 1);                // A' = C

    Machine o = machine({0x27, 0x2F, 0x2F, 0x2F, 0x2F, 0x2F, 0x2F, 0x4F, 0x81}); // MostPos; adc 1
    steps(o, 2);
    CHECK(o.error);
    CHECK(o.A == MostNeg); // wrapped value kept (R6)
}

void testCj() // CWG p.133
{
    Machine t = machine({0x49, 0x40, 0xA2, 0x41, 0x42, 0x45}); // ldc 9; ldc 0; cj 2; (skip); ldc 5
    steps(t, 4);
    CHECK(t.A == 5 && t.B == 0 && t.C == 9); // the 0 stayed on the stack

    Machine n = machine({0x43, 0x47, 0xA2, 0x45}); // ldc 3; ldc 7; cj 2; ldc 5
    steps(n, 4);
    CHECK(n.A == 5 && n.B == 3); // the 7 was popped
}

void testCallRet() // CWG p.134 + errata, p.139, s.5.10 p.31
{
    // ldc 1; ldc 2; ldc 3; call 1; ldc 7; ret
    Machine t = machine({0x41, 0x42, 0x43, 0x91, 0x47, 0x22, 0xF0});
    steps(t, 4);
    CHECK(t.Wptr == W - 16);
    CHECK(t.readWord(W - 16) == X + 4); // Nextinst
    CHECK(t.readWord(W - 12) == 3);     // A
    CHECK(t.readWord(W - 8) == 2);      // B
    CHECK(t.readWord(W - 4) == 1);      // C
    CHECK(t.A == X + 4);                // A' = Nextinst
    CHECK(t.Iptr == X + 5);
    steps(t, 2); // ret (at X+5), then ldc 7 (at X+4)
    CHECK(t.Wptr == W);
    CHECK(t.A == 7);
    CHECK(t.Iptr == X + 5);
}

void testArithmetic() // CWG pp.135-136, errata p.135, MC
{
    const Bytes add{0xF5}, sub{0xFC}, mul{0x25, 0xF3};
    const Bytes dv{0x22, 0xFC}, rm{0x21, 0xFF}, sum{0x25, 0xF2};
    Machine t = op(add, 3, 2, 9);
    CHECK(t.A == 5 && t.B == 9 && !t.error);
    CHECK(op(add, 1, 0x7FFF'FFFFu).error);
    CHECK(op(sub, 1, MostNeg).error);
    CHECK(op(mul, 0x1'0000u, 0x1'0000u).error);
    t = op(mul, u(-3), 7);
    CHECK(t.A == u(-21) && !t.error);
    CHECK(op(dv, 2, u(-7)).A == u(-3)); // truncates toward zero (Assumption)
    t = op(dv, 0, 7);
    CHECK(t.error && t.A == 0);          // A unchanged on error (MC); A was 0
    t = op(dv, u(-1), MostNeg);
    CHECK(t.error && t.A == u(-1));      // A unchanged (MC)
    CHECK(op(rm, 2, u(-7)).A == u(-1));  // sign of the dividend (Assumption)
    t = op(rm, u(-1), MostNeg);
    CHECK(t.A == 0 && !t.error);         // errata p.135
    CHECK(op(rm, 0, 5).error);
    t = op(sum, 1, 0x7FFF'FFFFu);
    CHECK(t.A == MostNeg && !t.error);
}

void testLogicAddresses() // CWG pp.136-137, errata p.136
{
    CHECK(op({0xF9}, 1, u(-1)).A == 0);              // gt is signed
    CHECK(op({0x24, 0xF0}, 31, MostNeg).A == 1);     // shr is logical
    CHECK(op({0x24, 0xF1}, 32, 1).A == 0);           // shl by 32
    const Machine w = op({0x23, 0xFF}, 0x8000'0407u, 9); // wcnt
    CHECK(w.A == 0xE000'0101u && w.B == 3 && w.C == 9);
    const Machine m = op({0x24, 0xF2}, 5); // mint
    CHECK(m.A == MostNeg && m.B == 5);
    CHECK(op({0x23, 0xF4}, 5).A == 20);              // bcnt
    CHECK(op({0xFA}, W, 3).A == W + 12);             // wsub
    CHECK(op({0x21, 0xFB}, 6).A == X + 2 + 6);       // ldpi
}

void testBytesChecks() // CWG pp.138, 142
{
    Machine m = machine({0x24, 0xFA}); // move: A bytes from C to B
    for (uint32_t i = 0; i < 4; ++i) m.writeByte(W + i, static_cast<uint8_t>(0x10 + i));
    m.A = 3;
    m.B = W + 0x40;
    m.C = W;
    m.step();
    CHECK(m.readByte(W + 0x42) == 0x12);
    CHECK(m.readByte(W + 0x43) == 0); // exactly A bytes

    Machine s = op({0x23, 0xFB}, W + 1, 0x1234u, 77); // sb
    CHECK(s.readByte(W + 1) == 0x34 && s.A == 77);
    Machine l = machine({0xF1}); // lb
    l.writeByte(W + 5, 0xAB);
    l.A = W + 5;
    l.step();
    CHECK(l.A == 0xAB);

    Machine c = op({0x21, 0xF3}, 4, 4); // csub0
    CHECK(c.error && c.A == 4);
    CHECK(op({0x21, 0xF3}, 4, u(-1)).error); // unsigned
    CHECK(!op({0x21, 0xF3}, 4, 3).error);
    CHECK(op({0x24, 0xFD}, 4, 0).error);     // ccnt1
    CHECK(!op({0x24, 0xFD}, 4, 4).error);

    Machine e = machine({0x22, 0xF9}); // testerr
    e.error = true;
    e.step();
    CHECK(e.A == 0 && !e.error);
}

void testConversions() // CWG pp.142-143 + errata p.142; s.5.8
{
    const Bytes xword{0x23, 0xFA}, cword{0x25, 0xF6}, xdble{0x21, 0xFD}, csngl{0x24, 0xFC};
    CHECK(op(xword, 0x80, 0xFF).A == 0xFFFF'FFFFu);
    CHECK(op(xword, 0x80, 0x7F).A == 0x7F);
    CHECK(op(xword, 0x4, 0x5).A == u(-3));
    CHECK(op(cword, 0x80, 0x80).error);
    Machine c = op(cword, 0x80, u(-128));
    CHECK(!c.error && c.A == u(-128));
    CHECK(op(cword, 0x80, u(-129)).error);
    Machine d = op(xdble, u(-5), 7);
    CHECK(d.A == u(-5) && d.B == 0xFFFF'FFFFu && d.C == 7);
    CHECK(!op(csngl, 5, 0).error);
    CHECK(op(csngl, 5, 1).error);
    CHECK(!op(csngl, u(-5), 0xFFFF'FFFFu).error);
}

void testLongArithmetic() // CWG pp.143-144
{
    const Bytes ladd{0x21, 0xF6}, lsum{0x23, 0xF7}, ldiff{0x24, 0xFF}, lmul{0x23, 0xF1},
        ldiv{0x21, 0xFA}, lshl{0x23, 0xF6}, lshr{0x23, 0xF5}, norm{0x21, 0xF9};
    Machine t = op(ladd, 0, 0x7FFF'FFFFu, 1);
    CHECK(t.error && t.A == MostNeg);
    t = op(ladd, 2, 3, 1);
    CHECK(!t.error && t.A == 6);
    t = op(lsum, 1, 0xFFFF'FFFFu, 0);
    CHECK(t.A == 0 && t.B == 1);
    t = op(ldiff, 1, 0, 0);
    CHECK(t.A == 0xFFFF'FFFFu && t.B == 1);
    t = op(ldiff, 1, 5, 1);
    CHECK(t.A == 3 && t.B == 0);
    t = op(lmul, 0xFFFF'FFFFu, 0xFFFF'FFFFu, 0xFFFF'FFFFu);
    CHECK(t.A == 0 && t.B == 0xFFFF'FFFFu);
    t = op(ldiv, 7, 100, 0);
    CHECK(t.A == 14 && t.B == 2 && !t.error);
    t = op(ldiv, 2, 0, 1);
    CHECK(t.A == MostNeg && t.B == 0);
    CHECK(op(ldiv, 5, 0, 5).error);
    t = op(lshl, 1, MostNeg, 0);
    CHECK(t.A == 0 && t.B == 1);
    t = op(lshl, 64, 1, 1);
    CHECK(t.A == 0 && t.B == 0);
    t = op(lshr, 1, 0, 1);
    CHECK(t.A == MostNeg && t.B == 0);
    t = op(norm, 1, 0, 0);
    CHECK(t.B == MostNeg && t.A == 0 && t.C == 63);
    CHECK(op(norm, 0, 0, 9).C == 64);
}

void testHaltOnError() // CWG p.78 s.9.4; pp.145-146
{
    // sethalterr; testhalterr; mint; adc -1
    const Bytes code{0x25, 0xF8, 0x25, 0xF9, 0x24, 0xF2, 0x60, 0x8F};
    Machine t = machine(code);
    CHECK(t.step() == Status::Ok);
    CHECK(t.step() == Status::Ok);
    CHECK(t.A == 1); // testhalterr: true
    CHECK(t.step() == Status::Ok);
    CHECK(t.step() == Status::HaltedOnError);
    CHECK(t.Iptr == X + size(code) + 2); // two bytes beyond
    CHECK(t.error);
}

void testUnimplemented()
{
    Machine t = op({0xF7}, 0); // in
    CHECK(t.firstFault == Status::FaultUnimplemented && t.faultAddress == 0x07);
    CHECK(t.step() == Status::FaultUnimplemented); // sticky
    CHECK(std::strcmp(operationName(0x07), "in") == 0);
    CHECK(operationName(0x14) == nullptr);
}

// ---- Compiled occam, from CWG chapter 5 ---------------------------------------

void testOccamWhile() // CWG p.23 s.5.6.3-5.6.4
{
    // WHILE x <> 0       L:  ldl x; eqc 0; eqc 0; cj END   (x<>0 = NOT(x = 0))
    //   SEQ                  ldl x; adc -1; stl x
    //     x := x - 1         ldl n; adc 1; stl n
    //     n := n + 1         j L
    //                     END:
    // x in workspace 0 (starts at 5), n in workspace 1.
    const Bytes code{0x70, 0xC0, 0xC0, 0xA9, 0x70, 0x60, 0x8F, 0xD0, 0x71, 0x81, 0xD1, 0x60, 0x03};
    Machine t = machine(code);
    t.writeWord(W, 5);
    CHECK(t.run(X + size(code), 1000) == Status::Ok);
    CHECK(t.readWord(W) == 0);
    CHECK(t.readWord(W + 4) == 5);
}

void testOccamReplicatedSeq() // CWG p.31 s.5.9 (form for a non-zero count)
{
    // SEQ i = 0 FOR 5           ldc 0; stl i; ldc 5; stl i+1
    //   total := total + i   L: ldl total; ldl i; add; stl total
    //                           ldlp i; ldc (END - L); lend
    //                        END:
    // total in workspace 0; i and the count in workspace 1 and 2.
    const Bytes code{0x40, 0xD1, 0x45, 0xD2, 0x70, 0x71, 0xF5, 0xD0, 0x11, 0x48, 0x22, 0xF1};
    Machine t = machine(code);
    CHECK(t.run(X + size(code), 1000) == Status::Ok);
    CHECK(t.readWord(W) == 10);    // 0+1+2+3+4
    CHECK(t.readWord(W + 4) == 4); // i ends at its last value
    CHECK(t.readWord(W + 8) == 0); // count used up
}

void testLendEdges() // CWG p.137; p.31 (a negative count runs once)
{
    const Bytes code{0x70, 0x81, 0xD0, 0x11, 0x46, 0x22, 0xF1}; // w0++; lend
    for (uint32_t count : {0xFFFF'FFFFu, MostNeg, 0u, 1u}) {
        Machine t = machine(code);
        t.writeWord(W + 8, count);
        CHECK(t.run(X + size(code), 100) == Status::Ok);
        CHECK(t.readWord(W) == 1);
    }
}

void testBoot() // CWG p.74 s.9.2.1
{
    Machine t;
    t.Iptr = 0x1111'1111u;
    t.Wptr = 0x2222'2220u;
    t.error = true;
    CHECK(t.bootFromLink({3, 0x41, 0x42, 0x43}) == Status::Ok); // ldc 1; ldc 2; ldc 3
    CHECK(t.Iptr == MemStart);
    CHECK(t.Wptr == 0x8000'004Cu); // smallest word address > MemStart + 3
    CHECK(t.A == 0x1111'1111u);    // old Iptr
    CHECK(t.B == 0x2222'2221u);    // old Wdesc (low priority)
    CHECK(t.C == linkInput(0));
    CHECK(t.error); // preserved
    CHECK(t.run(MemStart + 3, 10) == Status::Ok);
    CHECK(t.A == 3);

    Machine f;
    f.bootFromLink({4, 0x41, 0x42, 0x43, 0x44}); // code length 4: still strictly >
    CHECK(f.Wptr == 0x8000'0050u);

    Machine p;
    CHECK(p.bootFromLink({0, 1, 2}) == Status::FaultBoot); // poke: not supported
}

} // namespace

int main()
{
    testMemory();
    testConstants();
    testDecoding();
    testDirect();
    testCj();
    testCallRet();
    testArithmetic();
    testLogicAddresses();
    testBytesChecks();
    testConversions();
    testLongArithmetic();
    testHaltOnError();
    testUnimplemented();
    testOccamWhile();
    testOccamReplicatedSeq();
    testLendEdges();
    testBoot();
    std::printf("%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}