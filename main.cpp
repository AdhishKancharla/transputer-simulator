/* 
 AI-generated (Claude Opus 5.5), December 2026.
 Yet to verify with real programs that the simulator works correctly.
*/

#include "t414.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

namespace {

void usage(){
    std::fprintf(stderr, "usage: tsim PROGRAM.bin --halt ADDR [--boot] [--trace] [--max N]\n");
}

bool readFile(const char* path, std::vector<uint8_t>& bytes){
    std::FILE* in = std::fopen(path, "rb");
    if (in == nullptr) return false;
    uint8_t buffer[4096];
    std::size_t n = 0;
    while ((n = std::fread(buffer, 1, sizeof buffer, in)) > 0)
        bytes.insert(bytes.end(), buffer, buffer + n);
    std::fclose(in);
    return true;
}

}

int main(int argc, char** argv)
{
    const char* path = nullptr;
    uint32_t halt = 0;
    bool haveHalt = false, boot = false, trace = false;
    unsigned long long max = 10'000'000ull;

    for (int k = 1; k < argc; ++k) {
        if (std::strcmp(argv[k], "--halt") == 0 && k + 1 < argc) {
            halt = static_cast<uint32_t>(std::strtoul(argv[++k], nullptr, 16));
            haveHalt = true;
        } else if (std::strcmp(argv[k], "--boot") == 0) {
            boot = true;
        } else if (std::strcmp(argv[k], "--trace") == 0) {
            trace = true;
        } else if (std::strcmp(argv[k], "--max") == 0 && k + 1 < argc) {
            max = std::strtoull(argv[++k], nullptr, 10);
        } else if (path == nullptr && argv[k][0] != '-') {
            path = argv[k];
        } else {
            usage();
            return 2;
        }
    }
    if (path == nullptr || !haveHalt) { usage(); return 2; }

    std::vector<uint8_t> file;
    if (!readFile(path, file)) { std::perror(path); return 2; }
    if (!boot) {
        if (file.size() < 2 || file.size() > 255) {
            std::fprintf(stderr, "%s: raw code must be 2..255 bytes\n", path);
            return 2;
        }
        file.insert(file.begin(), static_cast<uint8_t>(file.size()));
    }

    t414::Machine t;
    t414::Status s = t.bootFromLink(file);
    if (s == t414::Status::Ok) s = t.run(halt, max, trace ? stdout : nullptr);

    using ull = unsigned long long;
    using ul = unsigned long;
    std::printf("%s after %llu instructions (%llu bytes fetched, %llu reads, %llu writes)\n",
                t414::statusText(s), static_cast<ull>(t.instructions), static_cast<ull>(t.fetches),
                static_cast<ull>(t.reads), static_cast<ull>(t.writes));
    std::printf("A=%08lX B=%08lX C=%08lX Wptr=%08lX Iptr=%08lX Error=%d\n", static_cast<ul>(t.A),
                static_cast<ul>(t.B), static_cast<ul>(t.C), static_cast<ul>(t.Wptr),
                static_cast<ul>(t.Iptr), t.error ? 1 : 0);
    if (t414::isFault(s))
        std::printf("fault at instruction %08lX (detail %08lX)\n",
                    static_cast<ul>(t.instructionStart), static_cast<ul>(t.faultAddress));
    return s == t414::Status::Ok ? 0 : 1;
}