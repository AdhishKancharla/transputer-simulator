#include "t414.hpp"
#include <cstring>
#include <iterator>

namespace t414 {
    namespace {
        constexpr const char* functionNames[16] = {
            "j", "ldlp", "pfix", "ldnl", "ldc", "ldnlp", "nfix", "ldl",
            "adc", "call", "cj", "ajw", "eqc", "stl", "stnl", "opr"
        };
        struct OpName {
            Op op;
            const char* name;
        };
        constexpr OpName operationNames[] = {
            {Op::Rev, "rev"}, {Op::Lb, "lb"}, {Op::Bsub, "bsub"}, {Op::Endp, "endp"},
            {Op::Diff, "diff"}, {Op::Add, "add"}, {Op::Gcall, "gcall"}, {Op::In, "in"},
            {Op::Prod, "prod"}, {Op::Gt, "gt"}, {Op::Wsub, "wsub"}, {Op::Out, "out"},
            {Op::Sub, "sub"}, {Op::Startp, "startp"}, {Op::Outbyte, "outbyte"}, {Op::Outword, "outword"},
            {Op::Seterr, "seterr"}, {Op::Resetch, "resetch"}, {Op::Csub0, "csub0"}, {Op::Stopp, "stopp"},
            {Op::Ladd, "ladd"}, {Op::Stlb, "stlb"}, {Op::Sthf, "sthf"}, {Op::Norm, "norm"},
            {Op::Ldiv, "ldiv"}, {Op::Ldpi, "ldpi"}, {Op::Stlf, "stlf"}, {Op::Xdble, "xdble"},
            {Op::Ldpri, "ldpri"}, {Op::Rem, "rem"}, {Op::Ret, "ret"}, {Op::Lend, "lend"},
            {Op::Ldtimer, "ldtimer"}, {Op::Testerr, "testerr"}, {Op::Testpranal, "testpranal"},
            {Op::Tin, "tin"},
            {Op::Div, "div"}, {Op::Dist, "dist"}, {Op::Disc, "disc"}, {Op::Diss, "diss"},
            {Op::Lmul, "lmul"}, {Op::Not, "not"}, {Op::Xor, "xor"}, {Op::Bcnt, "bcnt"},
            {Op::Lshr, "lshr"}, {Op::Lshl, "lshl"}, {Op::Lsum, "lsum"}, {Op::Lsub, "lsub"},
            {Op::Runp, "runp"}, {Op::Xword, "xword"}, {Op::Sb, "sb"}, {Op::Gajw, "gajw"},
            {Op::Savel, "savel"}, {Op::Saveh, "saveh"}, {Op::Wcnt, "wcnt"}, {Op::Shr, "shr"},
            {Op::Shl, "shl"}, {Op::Mint, "mint"}, {Op::Alt, "alt"}, {Op::Altwt, "altwt"},
            {Op::Altend, "altend"}, {Op::And, "and"}, {Op::Enbt, "enbt"}, {Op::Enbc, "enbc"},
            {Op::Enbs, "enbs"}, {Op::Move, "move"}, {Op::Or, "or"}, {Op::Csngl, "csngl"},
            {Op::Ccnt1, "ccnt1"}, {Op::Talt, "talt"}, {Op::Ldiff, "ldiff"}, {Op::Sthb, "sthb"},
            {Op::Taltwt, "taltwt"}, {Op::Sum, "sum"}, {Op::Mul, "mul"}, {Op::Sttimer, "sttimer"},
            {Op::Stoperr, "stoperr"}, {Op::Cword, "cword"}, {Op::Clrhalterr, "clrhalterr"},
            {Op::Sethalterr, "sethalterr"}, {Op::Testhalterr, "testhalterr"}, {Op::Unpacksn, "unpacksn"},
            {Op::Postnormsn, "postnormsn"}, {Op::Roundsn, "roundsn"}, {Op::Ldinf, "ldinf"},
            {Op::Fmul, "fmul"}, {Op::Cflerr, "cflerr"}
        };
        
        int32_t sgn(uint32_t v) { return static_cast<int32_t>(v); }
        uint32_t uns(int32_t v) { return static_cast<uint32_t>(v); }

        bool isNegative(uint32_t v) { return (v & MostNeg) != 0; }
        bool addOverflows(uint32_t a, uint32_t b, uint32_t s) { return isNegative((a ^ s) & (b ^ s)); }
        bool subOverflows(uint32_t b, uint32_t a, uint32_t d) { return isNegative((b ^ a) & (b ^ d)); }
        bool outOfWordRange(int64_t v) { return v < INT32_MIN || v > INT32_MAX; }

        uint32_t wordIndex(uint32_t base, uint32_t n) { return base + BytesPerWord * n; }
        uint32_t byteIndex(uint32_t base, uint32_t n) { return base + n; }

        uint32_t wordAlignDown(uint32_t address) { return address & ~ByteSelectMask; }

        uint64_t doubleWord(uint32_t high, uint32_t low) { return (uint64_t{high} << WordLength) | low; }
        uint32_t lowWord(uint64_t v) { return static_cast<uint32_t>(v); }
        uint32_t highWord(uint64_t v) { return static_cast<uint32_t>(v >> WordLength); }
    }

    Machine::Machine(uint32_t memoryBytes) {
        if (memoryBytes == 0) memoryBytes = BytesPerWord;
        memoryBytes = wordAlignDown(memoryBytes + ByteSelectMask);
        memory.assign(memoryBytes, 0);
    }

    void Machine::setFault(Status fault, uint32_t address){
        if (firstFault == Status::Ok) {
            firstFault = fault;
            faultAddress = address;
        }
    }

    bool Machine::locate(uint32_t address, uint32_t width, uint32_t& offset) {
        const uint32_t o = address - MostNeg;
        const auto size = static_cast<uint32_t>(memory.size());
        if (width == BytesPerWord && (address & ByteSelectMask) != 0) {
            setFault(Status::FaultAlign, address);
            return false;
        }
        if (o >= size || size - o < width) {
            setFault(Status::FaultRange, address);
            return false;
        }
        offset = o; // not the best practice but oh well
        return true;
    }

    uint8_t Machine::readByte(uint32_t address) {
        uint32_t offset = 0;
        if (!locate(address, 1, offset)) return 0;
        ++reads;
        return memory[offset];
    }

    uint32_t Machine::readWord(uint32_t address) {
        uint32_t offset = 0;
        if (!locate(address, BytesPerWord, offset)) return 0;
        ++reads;
        uint32_t value = 0;
        for (uint32_t k = 0; k < BytesPerWord; ++k) {
            value |= static_cast<uint32_t>(memory[offset + k]) << (8 * k);
        }
        return value;
    }

    void Machine::writeByte(uint32_t address, uint8_t value) {
        uint32_t offset = 0;
        if (!locate(address, 1, offset)) return;
        ++writes;
        memory[offset] = value;
    }

    void Machine::writeWord(uint32_t address, uint32_t value) {
        uint32_t offset = 0;
        if (!locate(address, BytesPerWord, offset)) return;
        ++writes;
        for (uint32_t k = 0; k < BytesPerWord; ++k) {
            memory[offset + k] = static_cast<uint8_t>((value >> (8 * k)) & ByteMask);
        }
    }

    Status Machine::load(const std::vector<uint8_t>& program, uint32_t address) {
        if (program.empty()) return Status::Ok;
        uint32_t offset = 0;
        if (!locate(address, 1, offset)) return firstFault; // locate will set firstFault if needed: again not necessarily the best practice
        if (memory.size() - offset < program.size()) { // all or nothing
            setFault(Status::FaultRange, address);
            return firstFault;
        }
        std::memcpy(memory.data() + offset, program.data(), program.size());
        return Status::Ok;
    }

    Status Machine::bootFromLink(const std::vector<uint8_t>& stream) {
        if (stream.empty() || stream[0] < 2 || stream.size() < 1u + stream[0]){
            setFault(Status::FaultBoot, 0);
            return firstFault;
        }
        const uint32_t codeLength = stream[0];
        const std::vector<uint8_t> code(stream.begin() + 1, stream.begin() + 1 + codeLength);
        const Status loadStatus = load(code, MemStart);
        if (loadStatus != Status::Ok) return loadStatus;

        const uint32_t oldIptr = Iptr;
        const uint32_t oldWdesc = wdesc();
        Iptr = MemStart;
        Wptr = wordAlignDown(MemStart + codeLength) + BytesPerWord; // next word after code
        priority = 1;
        A = oldIptr;
        B = oldWdesc;
        C = linkInput(0);
        return Status::Ok;
    }

    void Machine::execute(Fn function){
        const uint32_t Areg = A, Breg = B, Creg = C;
        const uint32_t nextinst = Iptr;

        switch (function) {
        case Fn::Pfix:
        case Fn::Nfix:
            break;
        case Fn::Opr:
            operate(Oreg);
            break;
        case Fn::Ldc:
            A = Oreg;
            B = Areg;
            C = Breg;
            break;

        case Fn::Ldl:
            A = readWord(wordIndex(Wptr, Oreg));
            B = Areg;
            C = Breg;
            break;
        case Fn::Stl:
            writeWord(wordIndex(Wptr, Oreg), Areg);
            A = Breg;
            B = Creg;
            break;
        case Fn::Ldlp:
            A = wordIndex(Wptr, Oreg);
            B = Areg;
            C = Breg;
            break;
        case Fn::Adc: {
            const uint32_t sum = Areg + Oreg;
            if (addOverflows(Areg, Oreg, sum)) error = true;
            A = sum;
            break;
        }
        case Fn::Eqc:
            A = (Areg == Oreg) ? MachineTrue : MachineFalse;
            break;
        case Fn::J:
            Iptr = byteIndex(nextinst, Oreg);
            break;
        case Fn::Cj:
            if (Areg == MachineFalse) {
                Iptr = byteIndex(nextinst, Oreg);
            } 
            else {
                A = Breg;
                B = Creg;
            }
            break;

        case Fn::Ldnl:
            A = readWord(wordIndex(Areg, Oreg));
            break;
        case Fn::Stnl:
            writeWord(wordIndex(Areg, Oreg), Breg);
            A = Creg;
            break;
        case Fn::Ldnlp:
            A = wordIndex(Areg, Oreg);
            break;
        case Fn::Call: {
            const uint32_t newWptr = wordIndex(Wptr, uns(-4));
            writeWord(wordIndex(newWptr, 0), nextinst);
            writeWord(wordIndex(newWptr, 1), Areg);
            writeWord(wordIndex(newWptr, 2), Breg);
            writeWord(wordIndex(newWptr, 3), Creg);
            Wptr = newWptr;
            A = nextinst;
            Iptr = byteIndex(nextinst, Oreg);
            break;
        }
        case Fn::Ajw:
            Wptr = wordIndex(Wptr, Oreg);
            break;
        }
    }

    void Machine::operate(uint32_t code)
    {
        const uint32_t Areg = A, Breg = B, Creg = C;
        const uint32_t nextinst = Iptr;

        if (code > ByteMask) {
            setFault(Status::FaultUnimplemented, code);
            return;
        }

        switch (static_cast<Op>(code)) {

        case Op::Rev:
            A = Breg;
            B = Areg;
            break;

        case Op::Add: {
            const uint32_t sum = Breg + Areg;
            if (addOverflows(Breg, Areg, sum)) error = true;
            A = sum;
            B = Creg;
            break;
        }
        case Op::Sub: {
            const uint32_t difference = Breg - Areg;
            if (subOverflows(Breg, Areg, difference)) error = true;
            A = difference;
            B = Creg;
            break;
        }
        case Op::Mul:
            if (outOfWordRange(int64_t{sgn(Breg)} * int64_t{sgn(Areg)})) error = true;
            A = lowWord(uint64_t{Breg} * Areg);
            B = Creg;
            break;
        case Op::Div:
            if (Areg == 0 || (Areg == MinusOne && Breg == MostNeg)) error = true;
            else A = uns(sgn(Breg) / sgn(Areg));
            B = Creg;
            break;
        case Op::Rem:
            if (Areg == 0) error = true;
            else if (Areg == MinusOne) A = 0;
            else A = uns(sgn(Breg) % sgn(Areg));
            B = Creg;
            break;
        case Op::Sum:
            A = Breg + Areg;
            B = Creg;
            break;
        case Op::Diff:
            A = Breg - Areg;
            B = Creg;
            break;

        case Op::Prod:
            A = lowWord(uint64_t{Breg} * Areg);
            B = Creg;
            break;
        case Op::And:
            A = Breg & Areg;
            B = Creg;
            break;
        case Op::Or:
            A = Breg | Areg;
            B = Creg;
            break;
        case Op::Xor:
            A = Breg ^ Areg;
            B = Creg;
            break;
        case Op::Not:
            A = ~Areg;
            break;
        case Op::Shl:
            A = (Areg >= WordLength) ? 0u : Breg << Areg;
            B = Creg;
            break;
        case Op::Shr:
            A = (Areg >= WordLength) ? 0u : Breg >> Areg;
            B = Creg;
            break;
        case Op::Gt:
            A = (sgn(Breg) > sgn(Areg)) ? MachineTrue : MachineFalse;
            B = Creg;
            break;

        case Op::Lend: {
            const uint32_t count = readWord(wordIndex(Breg, 1));
            writeWord(wordIndex(Breg, 1), count - 1);
            if (sgn(count) > 1) {
                writeWord(wordIndex(Breg, 0), readWord(wordIndex(Breg, 0)) + 1);
                Iptr = byteIndex(nextinst, 0u - Areg);
            }
            break;
        }
        case Op::Bcnt:
            A = Areg * BytesPerWord;
            break;
        case Op::Wcnt:
            A = uns(sgn(Areg) >> ByteSelectLength);
            B = Areg & ByteSelectMask;
            C = Breg;
            break;
        case Op::Ldpi:
            A = byteIndex(nextinst, Areg);
            break;
        case Op::Mint:
            A = MostNeg;
            B = Areg;
            C = Breg;
            break;
        case Op::Bsub:
            A = byteIndex(Areg, Breg);
            B = Creg;
            break;
        case Op::Wsub:
            A = wordIndex(Areg, Breg);
            B = Creg;
            break;

        case Op::Move:
            for (uint32_t i = 0; i < Areg && firstFault == Status::Ok; ++i)
                writeByte(byteIndex(Breg, i), readByte(byteIndex(Creg, i)));
            break;
        case Op::Lb:
            A = readByte(Areg);
            break;
        case Op::Sb:
            writeByte(Areg, static_cast<uint8_t>(Breg & ByteMask));
            A = Creg;
            break;

        case Op::Gcall:
            A = nextinst;
            Iptr = Areg;
            break;
        case Op::Gajw:
            if ((Areg & ByteSelectMask) != 0) {
                setFault(Status::FaultAlign, Areg);
                break;
            }
            A = Wptr;
            Wptr = Areg;
            break;
        case Op::Ret: {
            const uint32_t oldWptr = Wptr;
            Iptr = readWord(wordIndex(oldWptr, 0));
            Wptr = wordIndex(oldWptr, 4);
            break;
        }
        case Op::Ldpri:
            A = priority;
            B = Areg;
            C = Breg;
            break;

        case Op::Csub0:
            if (Breg >= Areg) error = true;
            A = Breg;
            B = Creg;
            break;
        case Op::Ccnt1:
            if (Breg == 0 || Breg > Areg) error = true;
            A = Breg;
            B = Creg;
            break;
        case Op::Testerr:
            A = error ? MachineFalse : MachineTrue;
            B = Areg;
            C = Breg;
            error = false;
            break;
        case Op::Seterr:
            error = true;
            break;
        case Op::Xword:
            A = (Breg < Areg) ? Breg : Breg - 2u * Areg;
            B = Creg;
            break;

        case Op::Cword: {
            const int64_t value = sgn(Breg);
            const int64_t limit = sgn(Areg);
            if (value >= limit || value < -limit) error = true;
            A = Breg;
            B = Creg;
            break;
        }
        case Op::Xdble:
            B = isNegative(Areg) ? MinusOne : 0u;
            C = Breg;
            break;
        case Op::Csngl:
            if (isNegative(Areg) ? (Breg != MinusOne) : (Breg != 0)) error = true;
            B = Creg;
            break;
        case Op::Ladd: {
            const uint32_t carry = Creg & 1u;
            if (outOfWordRange(int64_t{sgn(Breg)} + sgn(Areg) + carry)) error = true;
            A = Breg + Areg + carry;
            break;
        }
        case Op::Lsub: {
            const uint32_t borrow = Creg & 1u;
            if (outOfWordRange(int64_t{sgn(Breg)} - sgn(Areg) - borrow)) error = true;
            A = Breg - Areg - borrow;
            break;
        }
        case Op::Lsum: {
            const uint64_t total = uint64_t{Breg} + Areg + (Creg & 1u);
            A = lowWord(total);
            B = highWord(total);
            break;
        }
        case Op::Ldiff: {
            const uint32_t borrow = Creg & 1u;
            A = Breg - Areg - borrow;
            B = (uint64_t{Breg} < uint64_t{Areg} + borrow) ? 1u : 0u;
            break;
        }
        case Op::Lmul: {
            const uint64_t product = uint64_t{Breg} * Areg + Creg;
            A = lowWord(product);
            B = highWord(product);
            break;
        }

        case Op::Ldiv:
            if (Creg >= Areg) {
                error = true;
            } else {
                const uint64_t dividend = doubleWord(Creg, Breg);
                A = lowWord(dividend / Areg);
                B = lowWord(dividend % Areg);
            }
            break;
        case Op::Lshl: {
            const uint64_t value = doubleWord(Creg, Breg);
            const uint64_t result = (Areg >= 2 * WordLength) ? 0 : value << Areg;
            A = lowWord(result);
            B = highWord(result);
            break;
        }
        case Op::Lshr: {
            const uint64_t value = doubleWord(Creg, Breg);
            const uint64_t result = (Areg >= 2 * WordLength) ? 0 : value >> Areg;
            A = lowWord(result);
            B = highWord(result);
            break;
        }
        case Op::Norm: {
            uint64_t value = doubleWord(Breg, Areg);
            uint32_t places = 0;
            if (value == 0) {
                places = 2 * WordLength;
            } else {
                while (!isNegative(highWord(value))) {
                    value <<= 1;
                    ++places;
                }
            }
            A = lowWord(value);
            B = highWord(value);
            C = places;
            break;
        }

        case Op::Clrhalterr:
            haltOnError = false;
            break;
        case Op::Sethalterr:
            haltOnError = true;
            break;
        case Op::Testhalterr:
            A = haltOnError ? MachineTrue : MachineFalse;
            B = Areg;
            C = Breg;
            break;

        // Not implemented
        case Op::Endp: case Op::In: case Op::Out: case Op::Startp: case Op::Outbyte:
        case Op::Outword: case Op::Resetch: case Op::Stopp: case Op::Stlb: case Op::Sthf:
        case Op::Stlf: case Op::Ldtimer: case Op::Testpranal: case Op::Tin: case Op::Dist:
        case Op::Disc: case Op::Diss: case Op::Runp: case Op::Savel: case Op::Saveh:
        case Op::Alt: case Op::Altwt: case Op::Altend: case Op::Enbt: case Op::Enbc:
        case Op::Enbs: case Op::Talt: case Op::Sthb: case Op::Taltwt: case Op::Sttimer:
        case Op::Stoperr:
        
        case Op::Unpacksn: case Op::Postnormsn: case Op::Roundsn: case Op::Ldinf:
        case Op::Fmul: case Op::Cflerr:
        
        default:
            setFault(Status::FaultUnimplemented, code); // store the operation code in (first)faultAddress for debugging
            break;
        }
    }

    Status Machine::step(){
        if (firstFault != Status::Ok) return firstFault;
        instructionStart = Iptr;

        Fn function = Fn::J;
        for (;;) {
            uint32_t offset = 0;
            if (!locate(Iptr, 1, offset)) return firstFault;
            const uint8_t byte = memory[offset];
            ++fetches;
            Iptr = byteIndex(Iptr, 1);
            function = static_cast<Fn>(byte >> 4);
            Oreg |= byte & 0xFu;
            if (function == Fn::Pfix) { Oreg <<= 4; continue; }
            if (function == Fn::Nfix) { Oreg = ~Oreg << 4; continue; }
            break;
        }

        const uint32_t operand = Oreg;
        const bool errorBefore = error;
        execute(function);
        Oreg = 0;
        if (firstFault != Status::Ok) return firstFault;

        ++instructions;
        lastFunction = function;
        lastOperand = operand;

        if (haltOnError && !errorBefore && error) {
            Iptr = byteIndex(Iptr, 2);
            return Status::HaltedOnError;
        }
        return Status::Ok;
    }

    Status Machine::run(uint32_t haltAddress, uint64_t maxInstructions, std::FILE* trace){
        for (uint64_t n = 0; Iptr != haltAddress; ++n) {
            if (n == maxInstructions) {
                setFault(Status::FaultLimit, Iptr);
                return firstFault;
            }
            const Status s = step();
            if (s == Status::Ok && trace != nullptr) std::fprintf(trace, "%s\n", traceLine().c_str());
            if (s != Status::Ok) return s;
        }
        return Status::Ok;
    }

    const char* operationName(uint32_t code){
        for (const OpName& entry : operationNames)
            if (static_cast<uint32_t>(entry.op) == code) return entry.name;
        return nullptr;
    }

    const char* statusText(Status status){
        switch (status) {
        case Status::Ok: return "ok";
        case Status::HaltedOnError: return "halted on error";
        case Status::FaultRange: return "address out of range";
        case Status::FaultAlign: return "misaligned word address";
        case Status::FaultUnimplemented: return "unimplemented operation";
        case Status::FaultLimit: return "instruction limit reached";
        case Status::FaultBoot: return "malformed boot stream";
        }
        return "?";
    }

    std::string Machine::traceLine() const{
        char text[32];
        if (lastFunction == Fn::Opr) {
            const char* name = operationName(lastOperand);
            std::snprintf(text, sizeof text, "%s", name != nullptr ? name : "opr ?");
        } else {
            const char* name = functionNames[static_cast<std::size_t>(lastFunction)];
            std::snprintf(text, sizeof text, "%s %ld", name, static_cast<long>(sgn(lastOperand)));
        }
        char line[128];
        std::snprintf(line, sizeof line, "%08lX  %-14s A=%08lX B=%08lX C=%08lX W=%08lX%s",
                    static_cast<unsigned long>(instructionStart), text,
                    static_cast<unsigned long>(A), static_cast<unsigned long>(B),
                    static_cast<unsigned long>(C), static_cast<unsigned long>(Wptr),
                    error ? " E" : "");
        return line;
    }

}