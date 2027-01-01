/*
 * run816: run a flat 65816 image on ooe-6502's W65C816S core, through its test API, as sim65 runs a 6502
 * program for cc65's tests. oocc C0 (U4); see plans/c0-fork-setup.md.
 *
 *   run816 [-x CYCLES] [-c] [--load ADDR] [--irq CYCLES [--irq-every N] --irq-handler ADDR] [--profile FILE]
 *          [--chipset REV] IMAGE [ARG...]
 *
 * -x CYCLES: stop with 254 after that many cycles; 0 is no limit, as in sim65. --load ADDR is hex. A number with
 * anything after it, or too big, is refused (255).
 *
 * --irq CYCLES (plans/oodos-kernel-asks.md): pull /IRQ at the first instruction boundary at or after that many
 * cycles, and with --irq-every N again every N cycles after it. --irq-handler ADDR (hex, 24 bits) is the image's
 * handler: the ROM's native IRQ vector leads to a JML to it, so it is entered as any native IRQ handler is (PB, PC
 * and P pushed, I set, PB 0 until the JML) and returns by RTI. /IRQ is held until the CPU takes it (its fetch of
 * the native IRQ vector, as the OO-2's bridge acknowledges it), so with I set it waits; one not yet taken when
 * the next is due stays one. Without --irq, every IRQ still traps, as below.
 *
 * --profile FILE (oocc issue 51, doc/guide/profile.md): count the run's cycles with ooe-6502's CycleProfiler and
 * write its profile (ooe-6502's docs/PROFILE.md, version 1) to FILE when the run ends, however it ends. The machine,
 * the output, the exit status and -c's count are those of a run without it. run816 adds the host waits: a request's
 * cycles from the write that sets the mailbox's `go` byte to the first read that finds it clear, which hang on where
 * the 2,000-cycle slice ends and not on the code. They stay in the instructions' cycles (the totals still add up) and
 * are also given apart: `hostwait CYCLES REQUESTS` after the header's lines, and `W ADDRESS CYCLES` lines at the end,
 * each instruction's share of them. ooprof's diff leaves them out.
 *
 * --chipset REV (oocc#293): the machine has the OO-2's north bridge too, ooe-6502's `northbridge oo2 rev=REV`, 6 or
 * 7 (kit oo2/0.16's and oo2/0.17's): its registers at $F8D000, with `bootsel` (no boot shadow: bank 0 is the RAM and
 * this ROM, as without it) and no random number chip. Revision 7's has the multiply and divide unit at $F8D100,
 * which a program built with -muldiv uses and checks for at its start; revision 6's reads $FF there. The bridge
 * answers the native IRQ vector's fetch by its poll, so --irq can't go with it. Without --chipset, nothing answers at
 * $F8D000.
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
 *   - Host I/O (oocc C1(e2), spec/run816-hostio.md): a request in the mailbox at $0F:FF00, its `go` byte set last,
 *     is served between run slices (files, stdin, stdout, stderr, the time, and the ARGs after IMAGE as argv);
 *     the image spins on `go` until run816 clears it. File names lead to the host's files, relative to run816's
 *     working directory, as sim65's do.
 *
 * Exit status, as sim65's: the image's exit code (0-255); 254 if it ran past CYCLES; 255 on any other failure:
 * a BRK, COP, NMI or IRQ (the ROM traps them all), an unloadable image, or an emulator error. The ambiguity with
 * an image that returns 254 or 255 is sim65's too.
 *
 * oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
 */

#include "cycle_profiler.h"
#include "ooe/test_api.h"

#include <cerrno>
#include <ctime>
#include <fcntl.h>
#include <sys/stat.h>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <sstream>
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
#ifndef SLICE_CYCLES
#define SLICE_CYCLES 2000
#endif
    constexpr uint32_t ROM_BASE = 0xFF00;
    constexpr uint16_t RETURN_STP = 0xFF15, TRAP_STP = 0xFF20; // the ROM's two STPs
    constexpr uint16_t IRQ_JML = 0xFF30, IRQ_VECTOR = 0xFFEE;   // --irq's: the JML to the image's handler, its vector
    constexpr uint64_t NO_IRQ = UINT64_MAX;

    // Written to a temporary folder with the ROM; the rom line's image is replaced by load()'s `rom`.
    const char *const MACHINE = "# run816's bare 65816 (oocc util/run816/run816.cpp)\n"
                                "cpu      w65c816s\n"
                                "clock    master  hz=6300000000/22\n"
                                "clock    cpu     ticks=28\n"
                                "ram      0000-EFFF\n"
                                "acia6551 F000-F003  name=terminal\n"
                                "rom      FF00-FFFF  run816.rom\n"
                                "ram      010000-0FFFFF\n";

    /// --chipset's lines, after MACHINE's cpu line: the bridge and the clocks it counts (kit oo2/0.17's file's)
    std::string machine_for(unsigned chipset)
    {
        std::string m = MACHINE;
        if (chipset)
        {
            const std::string cpu = "cpu      w65c816s\n";
            m.insert(m.find(cpu) + cpu.size(), "northbridge oo2 rev=" + std::to_string(chipset) +
                                                   " bootsel rng_chip=none\n"
                                                   "clock    osc     ticks=20\n"
                                                   "clock    apple   ticks=280  long=320/65\n");
        }
        return m;
    }

    /// The ROM: 256 bytes at $FF00, the JSL's target patched in; with `irq_handler` (not NO_HANDLER), the native IRQ
    /// vector leads to a JML to it.
    constexpr uint32_t NO_HANDLER = UINT32_MAX;
    std::vector<uint8_t> rom_for(uint32_t load, uint32_t irq_handler)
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
        if (irq_handler != NO_HANDLER)
        {
            const uint8_t jml[] = {0x5C, uint8_t(irq_handler), uint8_t(irq_handler >> 8), uint8_t(irq_handler >> 16)};
            std::memcpy(&rom[IRQ_JML - ROM_BASE], jml, sizeof jml); // FF30  JML handler
            vec(IRQ_VECTOR, IRQ_JML);
        }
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
        std::fprintf(stderr,
                     "usage: run816 [-x CYCLES] [-c] [--load ADDR] [--irq CYCLES [--irq-every N] --irq-handler ADDR]\n"
                     "              [--profile FILE] [--chipset REV] IMAGE [ARG...]\n"
                     "  -x CYCLES          stop (exit 254) after that many cycles; 0: no limit\n"
                     "  -c                 print the cycles run on stderr\n"
                     "  --load ADDR        load and call the image at ADDR (hex, banks 1-15; default 010000)\n"
                     "  --irq CYCLES       raise an IRQ at the first instruction boundary at or after CYCLES, held\n"
                     "                     until the CPU takes it (its native IRQ vector fetch)\n"
                     "  --irq-every N      and again every N cycles after it\n"
                     "  --irq-handler ADDR the image's IRQ handler (hex, 24 bits), JML'd to from the native IRQ\n"
                     "                     vector; it returns by RTI. Needed with --irq.\n"
                     "  --profile FILE     write the run's cycle profile to FILE (doc/guide/profile.md)\n"
                     "  --chipset REV      the OO-2's north bridge too, revision 6 or 7 (7: the multiply and divide\n"
                     "                     unit); not with --irq\n"
                     "Without --irq, any IRQ, NMI, BRK or COP traps (exit 255).\n");
        return EXIT_ERROR;
    }

    /// --irq's source: /IRQ, mapped over the ROM's native IRQ vector ($00FFEE-$00FFEF), whose bytes it answers
    /// with; the CPU's fetch of them takes the IRQ (lets /IRQ go), as the OO-2's bridge acknowledges one.
    class IrqLine : public ooe::emu::Device
    {
    public:
        IrqLine(uint8_t lo, uint8_t hi) : vec_{lo, hi} {}
        size_t size() const override { return 2; }
        uint8_t read(uint32_t offset) override
        {
            held_ = false;
            return vec_[offset & 1];
        }
        uint8_t peek(uint32_t offset) const override { return vec_[offset & 1]; }
        void write(uint32_t, uint8_t) override {}
        bool irq() const override { return held_; }
        void raise() { held_ = true; }

    private:
        uint8_t vec_[2];
        bool held_{false};
    };

    // ---- host I/O: the mailbox (spec/run816-hostio.md) ---------------------------------------------------------

    constexpr uint32_t MBOX = 0x0FFF00;
    enum Field : uint32_t { GO = 0, OP = 1, FD = 2, BUF = 4, BUF2 = 7, N = 10, OFF = 12, RESULT = 16, ERR = 20 };
    enum Op : uint8_t { WRITE = 1, READ, OPEN, CLOSE, SEEK, REMOVE, RENAME, TIME, ARGS };
    constexpr unsigned HANDLES = 16;   // the image's handles; 0-2 are stdin, stdout and stderr
    constexpr size_t NAME_MAX_ = 1024; // longest file name taken from the image

    // The library's open modes (OOCLib's, include/ooclib/_OOCLIB_internal.h)
    constexpr unsigned M_READ = 1u << 3, M_WRITE = 1u << 4, M_APPEND = 1u << 5, M_RW = 1u << 6;

    // oocc's errno values (POSIX's numbers as Linux has them: _OOCLIB_config.h), from the host's names
    uint16_t oocc_errno(int e)
    {
        switch (e)
        {
        case EPERM: return 1;
        case ENOENT: return 2;
        case EIO: return 5;
        case EBADF: return 9;
        case ENOMEM: return 12;
        case EACCES: return 13;
        case EBUSY: return 16;
        case EEXIST: return 17;
        case EXDEV: return 18;
        case ENOTDIR: return 20;
        case EISDIR: return 21;
        case EINVAL: return 22;
        case ENFILE: return 23;
        case EMFILE: return 24;
        case EFBIG: return 27;
        case ENOSPC: return 28;
        case ESPIPE: return 29;
        case EROFS: return 30;
        case ERANGE: return 34;
        case ENAMETOOLONG: return 36;
        case ENOSYS: return 38;
        case ENOTEMPTY: return 39;
        case EOVERFLOW: return 75;
        default: return 5; // EIO
        }
    }

    class HostIO
    {
    public:
        HostIO(Rig &rig, std::vector<std::string> args) : rig_(rig), args_(std::move(args))
        {
            for (unsigned i = 0; i < HANDLES; ++i)
                fd_[i] = i < 3 ? int(i) : -1;
        }
        ~HostIO()
        {
            for (unsigned i = 3; i < HANDLES; ++i)
                if (fd_[i] >= 0)
                    ::close(fd_[i]);
        }

        /// Serve the request in the mailbox, if there is one: true if one was served.
        bool serve()
        {
            if (rig_.peek_physical(MBOX + GO) == 0)
                return false;
            const uint8_t op = rig_.peek_physical(MBOX + OP);
            const unsigned fd = get(FD, 2);
            const uint32_t buf = get(BUF, 3), buf2 = get(BUF2, 3), n = get(N, 2);
            const int32_t off = int32_t(get(OFF, 4));
            errno = 0;
            long long r = -1;
            int err = 0;
            switch (op)
            {
            case WRITE: r = do_write(fd, buf, n, err); break;
            case READ: r = do_read(fd, buf, n, err); break;
            case OPEN: r = do_open(buf, fd, err); break;
            case CLOSE: r = do_close(fd, err); break;
            case SEEK: r = do_seek(fd & 0xFF, off, fd >> 8, err); break;
            case REMOVE: r = name_call(buf, err, [](const std::string &a) { return ::unlink(a.c_str()); }); break;
            case RENAME:
            {
                std::string b;
                if (!name(buf2, b))
                    err = ENAMETOOLONG;
                else
                    r = name_call(buf, err, [&](const std::string &a) { return std::rename(a.c_str(), b.c_str()); });
                break;
            }
            case TIME: r = (long long)(uint32_t)std::time(nullptr); break;
            case ARGS: r = do_args(buf, n); break;
            default: err = EINVAL; break;
            }
            put(RESULT, 4, uint32_t(r < 0 ? -1 : r));
            put(ERR, 2, r < 0 ? oocc_errno(err ? err : EIO) : 0);
            rig_.poke_physical(MBOX + GO, 0); // last: the image waits on it
            return true;
        }

    private:
        uint32_t get(uint32_t at, unsigned bytes) const
        {
            uint32_t v = 0;
            for (unsigned i = 0; i < bytes; ++i)
                v |= uint32_t(rig_.peek_physical(MBOX + at + i)) << (8 * i);
            return v;
        }
        void put(uint32_t at, unsigned bytes, uint32_t v)
        {
            for (unsigned i = 0; i < bytes; ++i)
                rig_.poke_physical(MBOX + at + i, uint8_t(v >> (8 * i)));
        }
        /// A NUL-ended name at addr; false if it runs past NAME_MAX_
        bool name(uint32_t addr, std::string &out) const
        {
            out.clear();
            for (size_t i = 0; i < NAME_MAX_; ++i)
            {
                const uint8_t c = rig_.peek_physical((addr + i) & 0xFFFFFF);
                if (c == 0)
                    return true;
                out.push_back(char(c));
            }
            return false;
        }
        template <typename F> long long name_call(uint32_t addr, int &err, F f)
        {
            std::string a;
            if (!name(addr, a))
            {
                err = ENAMETOOLONG;
                return -1;
            }
            if (f(a) != 0)
            {
                err = errno;
                return -1;
            }
            return 0;
        }
        int host_fd(unsigned fd) const { return fd < HANDLES ? fd_[fd] : -1; }

        long long do_write(unsigned fd, uint32_t buf, uint32_t n, int &err)
        {
            const int h = host_fd(fd);
            if (h < 0 || fd == 0)
            {
                err = EBADF;
                return -1;
            }
            std::vector<uint8_t> bytes(n);
            for (uint32_t i = 0; i < n; ++i)
                bytes[i] = rig_.peek_physical((buf + i) & 0xFFFFFF);
            if (fd == 1 || fd == 2) // through stdio, so they keep their order with the ACIA's output
            {
                FILE *f = fd == 1 ? stdout : stderr;
                if (fd == 2)
                    std::fflush(stdout);
                const size_t w = std::fwrite(bytes.data(), 1, n, f);
                std::fflush(f);
                if (w != n)
                {
                    err = EIO;
                    return -1;
                }
                return n;
            }
            const ssize_t w = ::write(h, bytes.data(), n);
            if (w < 0)
                err = errno;
            return w;
        }
        long long do_read(unsigned fd, uint32_t buf, uint32_t n, int &err)
        {
            const int h = host_fd(fd);
            if (h < 0 || fd == 1 || fd == 2)
            {
                err = EBADF;
                return -1;
            }
            std::vector<uint8_t> bytes(n);
            const ssize_t r = ::read(h, bytes.data(), n);
            if (r < 0)
            {
                err = errno;
                return -1;
            }
            for (ssize_t i = 0; i < r; ++i)
                rig_.poke_physical((buf + uint32_t(i)) & 0xFFFFFF, bytes[size_t(i)]);
            return r;
        }
        long long do_open(uint32_t buf, unsigned mode, int &err)
        {
            std::string path;
            if (!name(buf, path))
            {
                err = ENAMETOOLONG;
                return -1;
            }
            int flags; // append first: OOCLib's "a" is M_APPEND | M_WRITE
            if (mode & M_READ)
                flags = (mode & M_RW) ? O_RDWR : O_RDONLY;
            else if (mode & M_APPEND)
                flags = ((mode & M_RW) ? O_RDWR : O_WRONLY) | O_CREAT | O_APPEND;
            else if (mode & M_WRITE)
                flags = ((mode & M_RW) ? O_RDWR : O_WRONLY) | O_CREAT | O_TRUNC;
            else
            {
                err = EINVAL;
                return -1;
            }
            unsigned slot = 3;
            while (slot < HANDLES && fd_[slot] >= 0)
                ++slot;
            if (slot == HANDLES)
            {
                err = EMFILE;
                return -1;
            }
            const int h = ::open(path.c_str(), flags, 0666);
            if (h < 0)
            {
                err = errno;
                return -1;
            }
            fd_[slot] = h;
            return slot;
        }
        long long do_close(unsigned fd, int &err)
        {
            if (host_fd(fd) < 0)
            {
                err = EBADF;
                return -1;
            }
            const int h = fd_[fd];
            fd_[fd] = -1;
            if (fd < 3) // the host's own streams stay open
                return 0;
            if (::close(h) != 0)
            {
                err = errno;
                return -1;
            }
            return 0;
        }
        long long do_seek(unsigned fd, int32_t off, unsigned whence, int &err)
        {
            const int h = host_fd(fd);
            if (h < 0)
            {
                err = EBADF;
                return -1;
            }
            if (fd < 3)
            {
                err = ESPIPE;
                return -1;
            }
            const int w = whence == 0 ? SEEK_SET : whence == 1 ? SEEK_CUR : whence == 2 ? SEEK_END : -1;
            if (w < 0)
            {
                err = EINVAL;
                return -1;
            }
            const off_t r = ::lseek(h, off_t(off), w);
            if (r < 0)
            {
                err = errno;
                return -1;
            }
            if (r > 0x7FFFFFFF)
            {
                err = EOVERFLOW;
                return -1;
            }
            return r;
        }
        /// argv in the image's buffer: argc pointers (16-bit, bank 0 like all C data), a null one, then the
        /// strings; the result is argc. If they don't fit in n bytes, run816 stops (exit 255).
        long long do_args(uint32_t buf, uint32_t n)
        {
            const size_t ptrs = 2 * (args_.size() + 1);
            size_t need = ptrs;
            for (const auto &a : args_)
                need += a.size() + 1;
            if (need > n || ((buf & 0xFFFF) + need) > 0x10000)
            {
                // A program given fewer arguments than run816 was must not run on as if all were well
                std::fflush(stdout);
                std::fprintf(stderr, "run816: the arguments need %zu bytes; the program has room for %u\n", need,
                             unsigned(n));
                std::exit(255);
            }
            uint32_t at = buf + uint32_t(ptrs);
            for (size_t i = 0; i < args_.size(); ++i)
            {
                rig_.poke_physical(buf + 2 * uint32_t(i), uint8_t(at));
                rig_.poke_physical(buf + 2 * uint32_t(i) + 1, uint8_t(at >> 8));
                for (char c : args_[i])
                    rig_.poke_physical(at++, uint8_t(c));
                rig_.poke_physical(at++, 0);
            }
            rig_.poke_physical(buf + 2 * uint32_t(args_.size()), 0);
            rig_.poke_physical(buf + 2 * uint32_t(args_.size()) + 1, 0);
            return (long long)args_.size();
        }

        Rig &rig_;
        std::vector<std::string> args_;
        int fd_[HANDLES];
    };
    // ---- --profile: the cycle profiler, and the host waits apart ------------------------------------------------

    /// ooe-6502's CycleProfiler on the machine, with the mailbox's waits counted beside it: from the CPU's write that
    /// sets `go` to its first read that finds it clear, each cycle's length (as the profiler measures it) charged to
    /// the instruction it falls in. An interrupt taken during a wait (--irq) is in the wait.
    class Profiler : public ooe::emu::MachineObserver
    {
    public:
        void attach(const ooe::emu::Decoder &bus, const std::string &cpu, ReadCpu read) override
        {
            last_ = read().cycles;
            waiting_ = false; // a new machine: no request
            profiler_.attach(bus, cpu, std::move(read));
        }
        void detach() override { profiler_.detach(); }
        void on_cycle(const ooe::emu::BusCycle &c) override
        {
            profiler_.on_cycle(c);
            if (c.dma || c.master)
                return;
            const uint64_t length = c.cycle - last_;
            last_ = c.cycle;
            if (c.sync)
                pc_ = uint32_t(c.bank) << 16 | c.addr;
            if (waiting_)
                waits_[pc_] += length;
            const bool go = (uint32_t(c.bank) << 16 | c.addr) == MBOX + GO &&
                            (c.status & ooe::emu::BusCycle::STATUS_VDA);
            if (!go)
                return;
            if (c.write && c.data != 0 && !waiting_)
            {
                waiting_ = true;
                ++requests_;
            }
            else if (!c.write && c.data == 0 && waiting_)
                waiting_ = false;
        }

        /// The profile, the host waits added: false if it can't be written.
        bool write(const std::string &path)
        {
            std::ostringstream text;
            profiler_.write(text);
            uint64_t waited = 0;
            for (const auto &w : waits_)
                waited += w.second;
            std::ofstream out(path, std::ios::binary);
            std::istringstream in(text.str());
            std::string line;
            bool added = false;
            char buf[64];
            while (std::getline(in, line))
            {
                // the header's lines come first; `hostwait` after them, before the first I, C or X line
                if (!added && line.size() > 1 && line[1] == ' ' && (line[0] == 'I' || line[0] == 'C' || line[0] == 'X'))
                {
                    std::snprintf(buf, sizeof buf, "hostwait %llu %llu\n", (unsigned long long)waited,
                                  (unsigned long long)requests_);
                    out << buf;
                    added = true;
                }
                out << line << '\n';
            }
            if (!added)
            {
                std::snprintf(buf, sizeof buf, "hostwait %llu %llu\n", (unsigned long long)waited,
                              (unsigned long long)requests_);
                out << buf;
            }
            for (const auto &w : waits_)
            {
                std::snprintf(buf, sizeof buf, "W %06X %llu\n", unsigned(w.first), (unsigned long long)w.second);
                out << buf;
            }
            out.close();
            return bool(out);
        }

    private:
        ooe::emu::CycleProfiler profiler_;
        uint64_t last_{0};
        uint32_t pc_{0};
        bool waiting_{false};
        uint64_t requests_{0};
        std::map<uint32_t, uint64_t> waits_; ///< by instruction address, in order for the file
    };
}

int main(int argc, char **argv)
{
    uint64_t max_cycles = 4000000000ULL; // cc65's tests give sim65 -x 4000000000
    bool print_cycles = false;
    uint32_t load = 0x010000;
    uint64_t irq_at = NO_IRQ, irq_every = 0;
    uint32_t irq_handler = NO_HANDLER;
    unsigned chipset = 0; // --chipset's revision; 0: no bridge
    std::string image, profile;
    std::vector<std::string> args;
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
        else if (a == "--irq" && i + 1 < argc)
        {
            if (!parse(argv[++i], 0, UINT64_MAX - 1, v))
                return usage();
            irq_at = v;
        }
        else if (a == "--irq-every" && i + 1 < argc)
        {
            if (!parse(argv[++i], 0, UINT64_MAX, v) || v == 0)
                return usage();
            irq_every = v;
        }
        else if (a == "--irq-handler" && i + 1 < argc)
        {
            if (!parse(argv[++i], 16, 0xFFFFFF, v))
                return usage();
            irq_handler = uint32_t(v);
        }
        else if (a == "--profile" && i + 1 < argc)
        {
            profile = argv[++i];
            if (profile.empty())
                return usage();
        }
        else if (a == "--chipset" && i + 1 < argc)
        {
            if (!parse(argv[++i], 10, 7, v) || v < 6)
                return usage();
            chipset = unsigned(v);
        }
        else if (a == "--version")
        {
            std::fprintf(stderr, "run816 (oocc): ooe-6502 %s, test API %s\n", OOE6502_PIN,
                         ooe::test_api::version_string().c_str());
            return 0;
        }
        else if (!a.empty() && a[0] != '-' && image.empty())
        {
            image = a;
            for (int j = i; j < argc; ++j) // argv[0] is the image's name, as sim65 gives it
                args.push_back(argv[j]);
            break;
        }
        else
            return usage();
    }
    if (image.empty())
        return usage();
    // --irq and --irq-handler go together; --irq-every only with them
    if ((irq_at == NO_IRQ) != (irq_handler == NO_HANDLER) || (irq_every != 0 && irq_at == NO_IRQ))
        return usage();
    // the bridge answers the native IRQ vector's fetch itself
    if (chipset && irq_at != NO_IRQ)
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
    const std::vector<uint8_t> rom = rom_for(load, irq_handler);
    const std::string text = machine_for(chipset);
    const bool written = write_bytes(machine, text.data(), text.size()) &&
                         write_bytes(romfile, rom.data(), rom.size());
    Profiler profiler; // before the Rig: it must outlive the machine it watches
    Rig rig;
    if (!profile.empty())
        rig.set_observer(&profiler); // before load(): the reset is counted too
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

    // --irq: its line over the ROM's native IRQ vector, where the ROM's own mapping puts $00FFEE
    IrqLine irq_line(uint8_t(IRQ_JML), uint8_t(IRQ_JML >> 8));
    if (irq_at != NO_IRQ)
    {
        auto &bus = rig.session().machine().bus();
        const uint32_t at = bus.physical(IRQ_VECTOR);
        ooe::emu::Mapping m;
        m.first = at;
        m.last = at + 1;
        m.device = &irq_line;
        m.irq_wired = true;
        if (!bus.map(m))
        {
            std::fprintf(stderr, "run816: --irq's line didn't map at %06X\n", unsigned(at));
            return EXIT_ERROR;
        }
    }

    // Run in slices, passing output on as it comes and serving the mailbox between them. A request waits for the
    // slice's end, spinning: the slice is short so the wait is (2,000 cycles: measured, plans/c1e2-hostio.md).
    constexpr uint64_t SLICE = SLICE_CYCLES;
    uint64_t ran = 0;
    Rig::RunResult r;
    HostIO io(rig, args);
    for (;;)
    {
        if (irq_at != NO_IRQ && ran >= irq_at) // due: /IRQ pulled, and the next one set
        {
            irq_line.raise();
            if (irq_every == 0)
                irq_at = NO_IRQ;
            else
                while (irq_at <= ran)
                    irq_at = irq_at > UINT64_MAX - irq_every ? NO_IRQ : irq_at + irq_every;
        }
        uint64_t budget = max_cycles == 0 || max_cycles - ran >= SLICE ? SLICE : max_cycles - ran;
        if (irq_at != NO_IRQ && irq_at - ran < budget) // the slice ends where the next IRQ is due
            budget = irq_at - ran;
        r = rig.run(budget);
        ran += r.cycles;
        const std::string out = rig.take_output();
        std::fwrite(out.data(), 1, out.size(), stdout);
        if (r.why != Rig::Session::Stop::Budget || (max_cycles != 0 && ran >= max_cycles))
            break;
        io.serve();
    }
    // An STP in the slice's last instruction is reported only by the next run(): the session knows already.
    if (r.why == Rig::Session::Stop::Budget && rig.session().stopped())
        r.why = Rig::Session::Stop::Stopped;
    std::fflush(stdout);
    if (!profile.empty() && !profiler.write(profile))
    {
        std::fprintf(stderr, "run816: can't write the profile %s\n", profile.c_str());
        return EXIT_ERROR;
    }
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
