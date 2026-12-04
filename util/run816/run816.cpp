/*
 * run816: run a flat 65816 image on ooe-6502's W65C816S core, through its test API, as sim65 runs a 6502
 * program for cc65's tests. oocc C0 (U4); see plans/c0-fork-setup.md.
 *
 *   run816 [-x CYCLES] [-c] [--load ADDR] IMAGE
 *
 * -x CYCLES: stop with 254 after that many cycles; 0 is no limit, as in sim65. --load ADDR is hex. A number with
 * anything after it, or too big, is refused (255).
 *
 * The machine is a bare 65816, not an OO-2: RAM at $0000-$EFFF and in banks 1-15, an ACIA at $F000 for output,
 * and a 256-byte ROM at $FF00 that this program writes. The ROM resets into native mode with 16-bit registers,
 * D = 0, DBR = 0, and the stack at $EFFF. It turns on the ACIA's transmitter, calls the image by JSL at ADDR
 * (default $010000), and stops (STP) when the image returns by RTL.
 *
 * The image's contract:
 *   - Output: bytes written to $00F000 (STA $F000 while DBR = 0) go to stdout as they are. Write them with
 *     8-bit A (SEP #$20): a 16-bit store also writes $F001, which resets the ACIA, and every later byte is
 *     silently dropped.
 *   - Exit: the low byte of A when it returns by RTL, or when it runs STP itself.
 *
 * Exit status, as sim65's: the image's exit code (0-255); 254 if it ran past CYCLES; 255 on any other failure:
 * a BRK, COP, NMI or IRQ (the ROM traps them all), an unloadable image, or an emulator error. The ambiguity with
 * an image that returns 254 or 255 is sim65's too.
 *
 * Copyright (c) 2026 the oocc authors. zlib licence, as cc65's (LICENSE).
 */

#include "ooe/test_api.h"

#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <unistd.h>
#include <vector>

using ooe::test_api::Rig;

#ifndef OOE6502_PIN
#define OOE6502_PIN "unknown"
#endif

namespace
{
    constexpr int EXIT_TIMEOUT = 254, EXIT_ERROR = 255;
    constexpr uint32_t ROM_BASE = 0xFF00;
    constexpr uint16_t RETURN_STP = 0xFF15, TRAP_STP = 0xFF20; // the ROM's two STPs

    // Written to a temporary folder with the ROM; the rom line's image is replaced by load()'s `rom`.
    const char *const MACHINE = "# run816's bare 65816 (oocc util/run816/run816.cpp)\n"
                                "cpu      w65c816s\n"
                                "clock    master  hz=6300000000/22\n"
                                "clock    cpu     ticks=28\n"
                                "ram      0000-EFFF\n"
                                "acia6551 F000-F003  name=terminal\n"
                                "rom      FF00-FFFF  run816.rom\n"
                                "ram      010000-0FFFFF\n";

    /// The ROM: 256 bytes at $FF00, the JSL's target patched in.
    std::vector<uint8_t> rom_for(uint32_t load)
    {
        std::vector<uint8_t> rom(256, 0xFF);
        const uint8_t reset[] = {
            0x18,                         // FF00  CLC
            0xFB,                         // FF01  XCE           native
            0xC2, 0x30,                   // FF02  REP #$30      16-bit A, X, Y
            0xA2, 0xFF, 0xEF,             // FF04  LDX #$EFFF
            0x9A,                         // FF07  TXS
            0xE2, 0x20,                   // FF08  SEP #$20
            0xA9, 0x0B,                   // FF0A  LDA #$0B      DTR, transmitter on
            0x8D, 0x02, 0xF0,             // FF0C  STA $F002     the ACIA's command register
            0xC2, 0x20,                   // FF0F  REP #$20
            0x22, uint8_t(load), uint8_t(load >> 8), uint8_t(load >> 16), // FF11  JSL load
            0xDB,                         // FF15  STP           returned: A holds the exit code
        };
        static_assert(sizeof reset == RETURN_STP - ROM_BASE + 1, "the return STP isn't at RETURN_STP");
        std::memcpy(rom.data(), reset, sizeof reset);
        rom[TRAP_STP - ROM_BASE] = 0xDB; // FF20  STP: every interrupt and BRK/COP lands here
        auto vec = [&](uint16_t at, uint16_t to) {
            rom[at - ROM_BASE] = uint8_t(to);
            rom[at - ROM_BASE + 1] = uint8_t(to >> 8);
        };
        for (uint16_t v : {0xFFE4, 0xFFE6, 0xFFE8, 0xFFEA, 0xFFEE, // native COP, BRK, ABORT, NMI, IRQ
                           0xFFF4, 0xFFF8, 0xFFFA, 0xFFFE})        // emulation COP, ABORT, NMI, IRQ/BRK
            vec(v, TRAP_STP);
        vec(0xFFFC, ROM_BASE); // RESET
        return rom;
    }

    /// A whole number in `base`, nothing after it, no overflow, at most `max`.
    bool parse(const char *text, int base, uint64_t max, uint64_t &out)
    {
        if (!*text || *text == '-')
            return false;
        char *end = nullptr;
        errno = 0;
        const unsigned long long v = std::strtoull(text, &end, base);
        if (errno || *end || v > max)
            return false;
        out = v;
        return true;
    }

    bool write_bytes(const std::string &path, const void *data, size_t n)
    {
        std::ofstream out(path, std::ios::binary);
        out.write(static_cast<const char *>(data), std::streamsize(n));
        return bool(out);
    }

    int usage()
    {
        std::fprintf(stderr, "usage: run816 [-x CYCLES] [-c] [--load ADDR] IMAGE\n");
        return EXIT_ERROR;
    }
}

int main(int argc, char **argv)
{
    uint64_t max_cycles = 4000000000ULL; // cc65's tests give sim65 -x 4000000000
    bool print_cycles = false;
    uint32_t load = 0x010000;
    std::string image;
    for (int i = 1; i < argc; ++i)
    {
        const std::string a = argv[i];
        uint64_t v = 0;
        if (a == "-x" && i + 1 < argc)
        {
            if (!parse(argv[++i], 0, UINT64_MAX, v))
                return usage();
            max_cycles = v; // 0: no limit
        }
        else if (a == "-c")
            print_cycles = true;
        else if (a == "--load" && i + 1 < argc)
        {
            if (!parse(argv[++i], 16, 0xFFFFFF, v))
                return usage();
            load = uint32_t(v);
        }
        else if (a == "--version")
        {
            std::fprintf(stderr, "run816 (oocc): ooe-6502 %s, test API %s\n", OOE6502_PIN,
                         ooe::test_api::version_string().c_str());
            return 0;
        }
        else if (!a.empty() && a[0] != '-' && image.empty())
            image = a;
        else
            return usage();
    }
    if (image.empty())
        return usage();
    if (load < 0x010000 || load > 0x0FFFFF)
    {
        std::fprintf(stderr, "run816: --load %06X is outside banks 1-15\n", unsigned(load));
        return EXIT_ERROR;
    }

    std::ifstream in(image, std::ios::binary);
    if (!in)
    {
        std::fprintf(stderr, "run816: can't read %s\n", image.c_str());
        return EXIT_ERROR;
    }
    const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    if (bytes.empty() || load + bytes.size() > 0x100000)
    {
        std::fprintf(stderr, "run816: %s is %zu bytes: empty, or past bank 15 from %06X\n", image.c_str(),
                     bytes.size(), unsigned(load));
        return EXIT_ERROR;
    }

    // The machine and its ROM, in a folder of their own for this run.
    char tmpl[] = "/tmp/run816.XXXXXX";
    const char *tmp = mkdtemp(tmpl);
    if (!tmp)
    {
        std::fprintf(stderr, "run816: mkdtemp: %s\n", std::strerror(errno));
        return EXIT_ERROR;
    }
    const std::string dir = tmp, machine = dir + "/run816.machine", romfile = dir + "/run816.rom";
    const std::vector<uint8_t> rom = rom_for(load);
    const bool written = write_bytes(machine, MACHINE, std::strlen(MACHINE)) &&
                         write_bytes(romfile, rom.data(), rom.size());
    Rig rig;
    const bool loaded = written && rig.load(machine, romfile);
    std::remove(machine.c_str());
    std::remove(romfile.c_str());
    rmdir(dir.c_str());
    if (!loaded)
    {
        std::fprintf(stderr, "run816: the machine didn't load: %s\n", written ? rig.error().c_str() : "can't write");
        return EXIT_ERROR;
    }
    rig.write_physical(load, bytes);

    // Run in slices, passing output on as it comes.
    constexpr uint64_t SLICE = 1000000;
    uint64_t ran = 0;
    Rig::RunResult r;
    for (;;)
    {
        const uint64_t budget = max_cycles == 0 || max_cycles - ran >= SLICE ? SLICE : max_cycles - ran;
        r = rig.run(budget);
        ran += r.cycles;
        const std::string out = rig.take_output();
        std::fwrite(out.data(), 1, out.size(), stdout);
        if (r.why != Rig::Session::Stop::Budget || (max_cycles != 0 && ran >= max_cycles))
            break;
    }
    // An STP in the slice's last instruction is reported only by the next run(): the session knows already.
    if (r.why == Rig::Session::Stop::Budget && rig.session().stopped())
        r.why = Rig::Session::Stop::Stopped;
    std::fflush(stdout);
    if (print_cycles)
        std::fprintf(stderr, "%llu cycles\n", static_cast<unsigned long long>(ran));

    const auto &regs = rig.regs816();
    if (r.why == Rig::Session::Stop::Budget)
    {
        std::fprintf(stderr, "run816: still running after %llu cycles, at %02X:%04X\n",
                     static_cast<unsigned long long>(ran), regs.pbr, regs.pc);
        return EXIT_TIMEOUT;
    }
    if (r.why != Rig::Session::Stop::Stopped)
    {
        std::fprintf(stderr, "run816: the CPU halted, not stopped, at %02X:%04X\n", regs.pbr, regs.pc);
        return EXIT_ERROR;
    }
    // After STP the PC is the next address (ooe-6502's core increments it on the opcode fetch). A trap tells us
    // no more about where it came from.
    if (regs.pbr == 0 && regs.pc == TRAP_STP + 1)
    {
        std::fprintf(stderr, "run816: trapped: a BRK, COP or interrupt (S=%04X)\n", regs.s);
        return EXIT_ERROR;
    }
    return regs.a & 0xFF;
}
