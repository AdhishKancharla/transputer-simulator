#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace t414 {
    // Word Format
    constexpr uint32_t BytesPerWord = 4;
    constexpr uint32_t WordLength = 32;
    constexpr uint32_t ByteSelectLength = 2;
    constexpr uint32_t ByteSelectMask = 3;
    constexpr uint32_t ByteMask = 0xFF;

    // Special Values
    constexpr uint32_t MostNeg = 0x8000'0000u;
    constexpr uint32_t MostPos = 0x7FFF'FFFFu;
    constexpr uint32_t MinusOne = 0xFFFF'FFFFu;
    constexpr uint32_t MachineTrue = 1;
    constexpr uint32_t MachineFalse = 0;
    constexpr uint32_t NotProcess = MostNeg;

    // Memory Map below MemStart: MinInt + 0 till MinInt + 17
    // Needed for the concurrency part: currently only linkInput(0) and MemStart are used by the sequential simulator

    constexpr uint32_t linkOutput(uint32_t n) { return MostNeg + BytesPerWord * n; } 
    constexpr uint32_t linkInput(uint32_t n) { return MostNeg + BytesPerWord * (4 + n); }
    constexpr uint32_t EventChannel = MostNeg + BytesPerWord * 8;
    
    constexpr uint32_t TPtrLoc0 = MostNeg + BytesPerWord * 9; // High priority
    constexpr uint32_t TPtrLoc1 = MostNeg + BytesPerWord * 10; // Low priority
    
    constexpr uint32_t SaveArea = MostNeg + BytesPerWord * 11; // Words 11 till 17: Wdesc, Iptr, A, B, C, STATUS, Ereg
    constexpr uint32_t MemStart = MostNeg + BytesPerWord * 18; // First word of user memory

    constexpr uint32_t DefaultMemoryBytes = 64 * 1024;

    enum class Status : uint8_t {
        Ok,
        HaltedOnError,
        FaultRange,
        FaultAlign,
        FaultUnimplemented,
        FaultLimit,
        FaultBoot
    };

    constexpr bool isFault (Status status) { return status >= Status::FaultRange; }

    enum class Fn : uint8_t {
        J, Ldlp, Pfix, Ldnl, Ldc, Ldnlp, Nfix, Ldl, Adc, Call, Cj, Ajw, Eqc, Stl, Stnl, Opr
    };

    enum class Op : uint8_t {
        Rev = 0x00, Lb = 0x01, Bsub = 0x02, Endp = 0x03, Diff = 0x04, Add = 0x05,
        Gcall = 0x06, In = 0x07, Prod = 0x08, Gt = 0x09, Wsub = 0x0A, Out = 0x0B,
        Sub = 0x0C, Startp = 0x0D, Outbyte = 0x0E, Outword = 0x0F,
        Seterr = 0x10, Resetch = 0x12, Csub0 = 0x13, Stopp = 0x15, Ladd = 0x16,
        Stlb = 0x17, Sthf = 0x18, Norm = 0x19, Ldiv = 0x1A, Ldpi = 0x1B, Stlf = 0x1C,
        Xdble = 0x1D, Ldpri = 0x1E, Rem = 0x1F,
        Ret = 0x20, Lend = 0x21, Ldtimer = 0x22, Testerr = 0x29, Testpranal = 0x2A,
        Tin = 0x2B, Div = 0x2C, Dist = 0x2E, Disc = 0x2F,
        Diss = 0x30, Lmul = 0x31, Not = 0x32, Xor = 0x33, Bcnt = 0x34, Lshr = 0x35,
        Lshl = 0x36, Lsum = 0x37, Lsub = 0x38, Runp = 0x39, Xword = 0x3A, Sb = 0x3B,
        Gajw = 0x3C, Savel = 0x3D, Saveh = 0x3E, Wcnt = 0x3F,
        Shr = 0x40, Shl = 0x41, Mint = 0x42, Alt = 0x43, Altwt = 0x44, Altend = 0x45,
        And = 0x46, Enbt = 0x47, Enbc = 0x48, Enbs = 0x49, Move = 0x4A, Or = 0x4B,
        Csngl = 0x4C, Ccnt1 = 0x4D, Talt = 0x4E, Ldiff = 0x4F,
        Sthb = 0x50, Taltwt = 0x51, Sum = 0x52, Mul = 0x53, Sttimer = 0x54,
        Stoperr = 0x55, Cword = 0x56, Clrhalterr = 0x57, Sethalterr = 0x58,
        Testhalterr = 0x59,
        Unpacksn = 0x63, Postnormsn = 0x6C, Roundsn = 0x6D,
        Ldinf = 0x71, Fmul = 0x72, Cflerr = 0x73
    };

    struct Machine{
        uint32_t A = 0, B = 0, C = 0;
        uint32_t Wptr = 0;
        uint32_t Iptr = 0;
        uint32_t Oreg = 0;

        bool error = false;
        bool haltOnError = false;
        uint32_t priority = 1;

        std::vector<uint8_t> memory;

        uint64_t instructions = 0;
        uint64_t fetches = 0;
        uint64_t reads = 0;
        uint64_t writes = 0;

        Status firstFault = Status::Ok; // First fault encountered, if any
        uint32_t faultAddress = 0;
        uint32_t instructionStart = 0;

        Fn lastFunction = Fn::J;
        uint32_t lastOperand = 0;

        explicit Machine(uint32_t memoryBytes = DefaultMemoryBytes);

        uint8_t readByte(uint32_t address);
        uint32_t readWord(uint32_t address);
        void writeByte(uint32_t address, uint8_t value);
        void writeWord(uint32_t address, uint32_t value);

        Status load(const std::vector<uint8_t>& program, uint32_t address);
        Status bootFromLink(const std::vector<uint8_t>& stream);
        Status step();
        Status run(uint32_t haltAddress, uint64_t maxInstructions = 10'000'000, std::FILE* trace = nullptr);
        
        uint32_t wdesc() const { return Wptr | priority; }
        std::string traceLine() const;

    private:
        bool locate(uint32_t address, uint32_t width, uint32_t& offset);
        void setFault(Status fault, uint32_t address);
        void execute(Fn function);
        void operate(uint32_t code);
    };
    
    const char* statusText(Status status);
    const char* operationName(uint32_t code);
}