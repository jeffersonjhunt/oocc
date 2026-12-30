/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/**
 * @file harness.cpp
 * @brief oocc C6(a) and C6(b): programs built by cl65 -t oodos run under OODOS 2.x on the emulated OO-2
 *        (plans/c6-oodos-programs.md, part 6 and C6(b)), against ooe-6502's test API, as test/oo2's runners are.
 *
 *   oodosrun [-x CYCLES] [-d DIR] [-v FILE] [-p FILE] [-m] [-a] [-l BOOT.lbl] [-k SCRIPT] [-t LINE [-L FILE]]
 *            [-s FILE] [-g FILE] KIT CARD VOLUME STACK [KEYS...]
 *
 * CARD is OODOS's published card (ci/fetch-card.sh); VOLUME an OOFS image (test/oodos/run.sh and suites.sh make it
 * with mkfs.oofs and oofs, from the oofs pin), which is added to the card's FAT side as TESTS.IMG, in memory: the
 * card's file is only read. The kit boots the card to the shell's prompt, and the harness types
 *
 *     MOUNT T: TESTS.IMG
 *     CD T:/
 *     RUNNER -k LIST.TXT
 *
 * RUNNER.816 (test/oodos/runner.c) says "run: LINE" for each line of LIST.TXT and waits for a key; the harness types
 * "g" and then KEYS[i] for the i-th run (\r in them as Return, \d as Ctrl-D, \b as Backspace, \z as ^Z), if
 * given. What COM1 says from the RUNNER line on (its echo left out) goes to stdout, CR LF as LF.
 *
 * A run's time: from the key, CYCLES of the CPU's (-x; 60 s of the machine's time to start and 600 s to end, if not
 * given) for the program to start, and as many again from its start to the runner's "exit:" line. A run that takes
 * longer (a hang), or after which the shell's prompt comes back (the runner gone), goes in stdout as its exit line,
 * "exit: a hang, after N cycles" ("the runner ended", "it never started"); then the harness boots a new machine
 * with the card as given and types "RUNNER -k -s N LIST.TXT" to go on after it. stderr gets "cycles: N: LINE" for
 * each run that ended, from the key to its exit line. A CPU that stops (STP, or the Console card holding it) runs no
 * more cycles, so the time would never come: it is a hang at once, and stderr says where the CPU stopped. Every
 * wait is counted in the machine's cycles and ends when they stop, so oodosrun always ends.
 *
 * The stack: STACK is the programs' stack in bytes (their .816 header's), or with -d each program's from the header of
 * its file in DIR (DIR/PATH, PATH as LIST.TXT names it). After each key the harness steps the CPU an instruction at a
 * time until the program starts, in OODOS's start state (the OODOS 2.x Programmer's Guide, chapter 6): native mode, A,
 * X and Y 16 bits, decimal clear, interrupts on; the PC at a page's start (the entry, at its code segment's start:
 * lib/oodos.cfg); A the process ID; Y and X the run's command line, Y its bank and X a page's start (OODOS 2.2 put it
 * in bank 0, Y 0; from 2.3 it is a page of the page allocator's, outside bank 0); D a page's start; and S three bytes
 * below a page's end, the RTL address on the stack's top, with the stack's pages below it in bank 0. (OODOS's own code
 * passes through states like it as it loads a program, so each of these is checked.) The stack's pages below S are
 * filled with a pattern, all but their lowest word, which is OODOS's guard from 2.3 (chapter 2: a program that changes
 * it ends as a fault), and once the program has said its "exit:" line the lowest byte changed says the deepest it went,
 * OODOS's calls on it included. stderr gets a line a run: "stack: N bytes of STACK: LINE", and "reached its bottom" if
 * the pattern was gone to the last byte (the stack reached its guard, or may have overflowed).
 *
 * With -v FILE, once the runner has ended, the harness types "CD SYSTEM:/" and "MOUNT T: -D" (the volume
 * unmounted, what was waiting written), and TESTS.IMG is read back from the card in the slot and written to FILE:
 * the volume as the last boot left it, for fsck.oofs.
 *
 * With -p FILE (oocc issue 52, doc/guide/profile.md), the first run's program is profiled from its start to its exit
 * line, and the profile written to FILE (oodos_profile.h: ooe-6502's cycle profile, version 1, with the time split
 * between the program, OODOS on its behalf, interrupts, other processes and idle, its calls followed on its own
 * stacks, and where each of its segments was loaded). -l BOOT.lbl is the card's OODOS's labels (ld65 -Ln, from the
 * build of the card's BOOT.BIN: ci/fetch-card.sh --labels), for the page allocator's table and the CPU's current
 * process; -d DIR gives the program's file. stderr gets "profile: N cycles: LINE" (the profile's total, the
 * machine's cycles from the program's start to its exit line) and the split. A program whose segments aren't found
 * is a failure (exit 1).
 *
 * With -m (oocc issue 61, oodos_heap.h), each run's program is watched from its start to its exit line for what it
 * holds from MEM_ALLOC, read from the page allocator's table (-l BOOT.lbl), as MEM_INFO counts it but from outside:
 * the run is the same, cycle for cycle, measured or not. stderr gets "heap: N pages (B bytes) at most, in K blocks at
 * most: LINE" for each run that started.
 *
 * With -k SCRIPT (oocc issue 88), the first run's program is given keys on the USB card's keyboard, as a user types
 * them to a program that reads the keyboard itself (D-Flat's EDIT and Basic's IDE: INO_TAKE): SCRIPT's lines are
 * played from the program's start, each at its time on the machine's clock, so the same script gives the same run,
 * cycle for cycle. A line is one of
 *
 *     wait MS              MS milliseconds of the machine's time before the next line
 *     key [MOD+]...USAGE   a key pressed and let go (its HID usage, in hex), each MOD (a modifier's usage: E0 Ctrl,
 *                          E1 Shift, E2 Alt) held down around it: "key E2+09" is Alt+F
 *     type TEXT            TEXT typed (the test API's type_usb: US keys; \r Enter, \t Tab, \b Backspace, \e Escape)
 *     screen               the screen's text to stderr, between "screen:" and "screen." lines (the test API's
 *                          screen_text, read with no bus cycle): to see where a script has got to while writing it
 *
 * and blank lines and lines that start with '#' are skipped. The key changes go into the card's queue, which gives them
 * to the machine at the keyboard's pace, so a line's keys are typed after the last line's, whatever the waits. stderr
 * gets "keys: N of M lines played: LINE" once the run has ended, counting the key, type and screen lines: a program
 * that ends before its script does leaves the rest unplayed. A type line's TEXT comes out exactly as written; a key
 * line's letter goes by Caps Lock, which the kit's keyboard starts with on, as the OO-2's does. With -t too (oocc
 * issue 241), the script is -t's program's instead, played from when LINE is seen typed on terminal 0, and its "keys:"
 * line names LINE: the USB keyboard's keys go to the main screen's terminals, and from OODOS 2.13 a program on COM1's
 * terminal can't take them (IN_OPEN's E_UNSUPP), so the runner's programs get none.
 *
 * With -t LINE (oocc issue 143), once the runner has ended (and before -v), LINE and Return are typed on the USB
 * card's keyboard, to the main screen's terminal, terminal 0, whose shell is at its prompt in SYSTEM:/ (COM1's
 * terminal, where the runner ran, is another, with its own shell and output: the OODOS 2.x Programmer's Guide,
 * "Terminals"). The harness waits, as long as a run may take, until the screen's text has shown LINE and then its last
 * line that isn't empty is the prompt again, "SYSTEM:/>"; stderr gets "screen:", the screen's text and "screen.". With -L FILE,
 * the screen's layer 1 as it shows then, read from the video card (the test API's session's video card: layer 1's
 * registers, its surface's handle and memory, no bus cycle), is written to FILE: a line "L1 WIDTH HEIGHT", the
 * screen's size, then for each of its pixels, row by row, the RGB444 word of layer 1's surface there ($0RGB, low byte
 * first; bit 15 a transparent pixel), the layer's scrolls taken as the card takes them. Layer 1 must be on and a
 * direct-colour layer (OODOS's sixel images, from OODOS 2.14), or it is a failure.
 *
 * With -s FILE (oocc issue 276), the card's SYSTEM.OOF, the system volume SYSTEM:, is replaced by FILE (an OOFS image
 * of the same size), in memory, as TESTS.IMG is added: a test's own files on SYSTEM:. With -g FILE, SYSTEM.OOF is
 * written to FILE as the card holds it, for a test to change with oofs's tools and give back by -s, and nothing is
 * booted (VOLUME and STACK are still given, and must be valid, but aren't used).
 *
 * With -a (oocc issue 140), the OO-AP, the math card, is fitted at each boot: the test API's OO-AP switch (set_ooap),
 * which fits the kit's `ooap` line; without it the switch is off, as it is by default, and module 5 is empty.
 *
 * The clock (oocc issue 59): each boot's machine starts with its DS3231 at 2026-12-04 12:00:00, 0 ms into the second,
 * not at the host's time, and it runs on the machine's own cycles from there. OODOS and the programs read the clock (its
 * second's tick, the time a file is written), so with the host's time a run's cycles would vary between identical runs;
 * with the same start they are the same every run, as run816's are. Every caller here is a test or a measurement, and
 * none needs the date, so it is the default, not an option.
 *
 * Exit 0 if the runner ran every line, none hung and none reached its stack's bottom, and the shell's prompt came
 * back; 1 if not (stdout has what the runs said, a hang's exit line with them); 2 for a bad argument.
 */

#include "oodos_heap.h"
#include "oodos_profile.h"
#include "dp_video.h"
#include "ooe/test_api.h"
#include "sd_media.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <algorithm>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

using namespace ooe::test_api;

namespace
{
    /// The machine's clock at each boot (oocc issue 59): 2026-12-04 12:00:00, as the tests' volumes' (mkfs.oofs -T)
    constexpr int64_t FIXED_TIME = 1796385600;

    std::vector<uint8_t> read_file(const char *path)
    {
        std::ifstream f(path, std::ios::binary);
        return {std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
    }

    unsigned get16(const std::vector<uint8_t> &b, size_t at) { return b[at] | b[at + 1] << 8; }
    void put16(std::vector<uint8_t> &b, size_t at, unsigned v)
    {
        b[at] = static_cast<uint8_t>(v);
        b[at + 1] = static_cast<uint8_t>(v >> 8);
    }

    /// `file` added to the root of the FAT16 volume `card` (a superfloppy: no partition table) as NAME.EXT (8.3, upper
    /// case, space-padded in `name83`), its clusters the first free ones, chained, in every FAT. @return why not, or ""
    std::string fat16_add(std::vector<uint8_t> &card, const char name83[11], const std::vector<uint8_t> &file)
    {
        if (card.size() < 512 || card[510] != 0x55 || card[511] != 0xAA)
            return "the card has no boot sector";
        const unsigned bps = get16(card, 11), spc = card[13], rsvd = get16(card, 14), nfat = card[16];
        const unsigned roots = get16(card, 17), fatsz = get16(card, 22);
        const unsigned long tot = get16(card, 19) ? get16(card, 19) : (get16(card, 32) | get16(card, 34) << 16);
        if (bps != 512 || spc == 0 || nfat == 0 || fatsz == 0 || roots == 0)
            return "the card's FAT isn't one this reads (512-byte sectors, FAT16)";
        const unsigned long fat = static_cast<unsigned long>(rsvd) * bps;
        const unsigned long root = fat + static_cast<unsigned long>(nfat) * fatsz * bps;
        const unsigned long data = root + ((roots * 32UL + bps - 1) / bps) * bps;
        const unsigned long csize = static_cast<unsigned long>(spc) * bps;
        const unsigned long clusters = (tot * bps - data) / csize;
        if (clusters < 4085 || clusters >= 65525 || tot * bps > card.size())
            return "the card's volume isn't FAT16";
        // The root's first free entry
        size_t dir = 0;
        for (unsigned i = 0; i < roots && !dir; ++i)
        {
            const size_t e = root + i * 32UL;
            if (card[e] == 0 || card[e] == 0xE5)
                dir = e;
            else if (std::memcmp(&card[e], name83, 11) == 0)
                return "the card has a file of that name";
        }
        if (!dir)
            return "the card's root is full";
        // The clusters: the first free ones, chained
        const unsigned long need = file.empty() ? 0 : (file.size() + csize - 1) / csize;
        std::vector<unsigned> chain;
        for (unsigned c = 2; c < clusters + 2 && chain.size() < need; ++c)
            if (get16(card, fat + 2UL * c) == 0)
                chain.push_back(c);
        if (chain.size() < need)
            return "the card is full";
        for (size_t i = 0; i < chain.size(); ++i)
        {
            const unsigned next = i + 1 < chain.size() ? chain[i + 1] : 0xFFFF;
            for (unsigned f = 0; f < nfat; ++f)
                put16(card, fat + static_cast<unsigned long>(f) * fatsz * bps + 2UL * chain[i], next);
            const size_t from = i * csize, n = std::min<size_t>(csize, file.size() - from);
            std::memcpy(&card[data + (chain[i] - 2UL) * csize], &file[from], n);
        }
        std::memset(&card[dir], 0, 32);
        std::memcpy(&card[dir], name83, 11);
        card[dir + 11] = 0x20; // ARCHIVE
        put16(card, dir + 26, chain.empty() ? 0 : chain[0]);
        put16(card, dir + 28, static_cast<unsigned>(file.size() & 0xFFFF));
        put16(card, dir + 30, static_cast<unsigned>(file.size() >> 16));
        return "";
    }

    /// The file NAME.EXT (`name83`) in the root of the FAT16 volume `card`, by its chain in the first FAT, into `file`.
    /// @return why not, or ""
    std::string fat16_get(const std::vector<uint8_t> &card, const char name83[11], std::vector<uint8_t> &file)
    {
        const unsigned bps = get16(card, 11), spc = card[13], rsvd = get16(card, 14), nfat = card[16];
        const unsigned roots = get16(card, 17), fatsz = get16(card, 22);
        const unsigned long fat = static_cast<unsigned long>(rsvd) * bps;
        const unsigned long root = fat + static_cast<unsigned long>(nfat) * fatsz * bps;
        const unsigned long data = root + ((roots * 32UL + bps - 1) / bps) * bps;
        const unsigned long csize = static_cast<unsigned long>(spc) * bps;
        for (unsigned i = 0; i < roots; ++i)
        {
            const size_t e = root + i * 32UL;
            if (card[e] == 0)
                break;
            if (std::memcmp(&card[e], name83, 11) != 0)
                continue;
            const unsigned long size = get16(card, e + 28) | static_cast<unsigned long>(get16(card, e + 30)) << 16;
            file.clear();
            for (unsigned c = get16(card, e + 26); file.size() < size; c = get16(card, fat + 2UL * c))
            {
                if (c < 2 || c >= 0xFFF0 || data + (c - 2UL + 1) * csize > card.size())
                    return "its cluster chain is broken";
                const size_t from = data + (c - 2UL) * csize;
                file.insert(file.end(), card.begin() + from,
                            card.begin() + from + std::min<unsigned long>(csize, size - file.size()));
            }
            return "";
        }
        return "it isn't on the card";
    }

    /// The file NAME.EXT (`name83`) in the root of the FAT16 volume `card`, its bytes replaced by `file`'s, of the
    /// same size, along its chain in the first FAT (-s, oocc#276). @return why not, or ""
    std::string fat16_put(std::vector<uint8_t> &card, const char name83[11], const std::vector<uint8_t> &file)
    {
        const unsigned bps = get16(card, 11), spc = card[13], rsvd = get16(card, 14), nfat = card[16];
        const unsigned roots = get16(card, 17), fatsz = get16(card, 22);
        const unsigned long fat = static_cast<unsigned long>(rsvd) * bps;
        const unsigned long root = fat + static_cast<unsigned long>(nfat) * fatsz * bps;
        const unsigned long data = root + ((roots * 32UL + bps - 1) / bps) * bps;
        const unsigned long csize = static_cast<unsigned long>(spc) * bps;
        for (unsigned i = 0; i < roots; ++i)
        {
            const size_t e = root + i * 32UL;
            if (card[e] == 0)
                break;
            if (std::memcmp(&card[e], name83, 11) != 0)
                continue;
            const unsigned long size = get16(card, e + 28) | static_cast<unsigned long>(get16(card, e + 30)) << 16;
            if (size != file.size())
                return "its size is " + std::to_string(size) + " bytes, the new one's " + std::to_string(file.size());
            size_t done = 0;
            for (unsigned c = get16(card, e + 26); done < size; c = get16(card, fat + 2UL * c))
            {
                if (c < 2 || c >= 0xFFF0 || data + (c - 2UL + 1) * csize > card.size())
                    return "its cluster chain is broken";
                const size_t n = std::min<unsigned long>(csize, size - done);
                std::memcpy(&card[data + (c - 2UL) * csize], &file[done], n);
                done += n;
            }
            return "";
        }
        return "it isn't on the card";
    }

    /// -k: a key script's line, at its time from the program's start (machine cycles)
    struct KeyLine
    {
        uint64_t at;
        std::vector<std::pair<uint8_t, bool>> changes; // (usage, down), for a key line
        std::string text;                              // for a type line
        bool screen;                                   // a screen line
    };

    /// The key script at `path`, its times in cycles of a `hz` CPU, into `lines`. @return why not, or ""
    std::string read_keys(const std::string &path, uint32_t hz, std::vector<KeyLine> &lines)
    {
        std::ifstream f(path);
        if (!f)
            return "can't read " + path;
        std::string l;
        uint64_t at = 0;
        for (unsigned n = 1; std::getline(f, l); ++n)
        {
            if (!l.empty() && l.back() == '\r')
                l.pop_back();
            const size_t sp = l.find(' ');
            const std::string word = l.substr(0, sp), rest = sp == std::string::npos ? "" : l.substr(sp + 1);
            const std::string where = path + ":" + std::to_string(n) + ": ";
            if (l.empty() || l[0] == '#')
                continue;
            if (word == "wait")
            {
                char *e = nullptr;
                const unsigned long ms = std::strtoul(rest.c_str(), &e, 10);
                if (rest.empty() || *e)
                    return where + "wait takes milliseconds";
                at += static_cast<uint64_t>(ms) * hz / 1000;
            }
            else if (word == "key")
            {
                std::vector<uint8_t> u;
                for (size_t i = 0; i <= rest.size();)
                {
                    const size_t e = std::min(rest.find('+', i), rest.size());
                    char *x = nullptr;
                    const std::string h = rest.substr(i, e - i);
                    const unsigned long v = std::strtoul(h.c_str(), &x, 16);
                    if (h.empty() || *x || v == 0 || v > 0xFF)
                        return where + "key takes HID usages in hex, joined by +";
                    u.push_back(static_cast<uint8_t>(v));
                    i = e + 1;
                }
                KeyLine k{at, {}, "", false};
                for (const uint8_t m : u)
                    k.changes.emplace_back(m, true);
                for (size_t i = u.size(); i-- > 0;)
                    k.changes.emplace_back(u[i], false);
                lines.push_back(k);
            }
            else if (word == "type" && !rest.empty())
            {
                std::string t;
                for (size_t i = 0; i < rest.size(); ++i)
                    if (rest[i] == '\\' && i + 1 < rest.size() && std::strchr("rtbe\\", rest[i + 1]))
                    {
                        const char c = rest[++i];
                        t += c == 'r' ? '\r' : c == 't' ? '\t' : c == 'b' ? '\b' : c == 'e' ? '\x1B' : '\\';
                    }
                    else
                        t += rest[i];
                lines.push_back(KeyLine{at, {}, t, false});
            }
            else if (word == "screen" && rest.empty())
                lines.push_back(KeyLine{at, {}, "", true});
            else
                return where + "not a wait, key, type or screen line";
        }
        return "";
    }

    std::string unescape(const char *k)
    {
        std::string s;
        for (; *k; k++)
            if (k[0] == '\\' && k[1] == 'r')
                s += '\r', k++;
            else if (k[0] == '\\' && k[1] == 'd')
                s += '\x04', k++;
            else if (k[0] == '\\' && k[1] == 'b')
                s += '\x08', k++;
            else if (k[0] == '\\' && k[1] == 'z')
                s += '\x1A', k++;
            else
                s += *k;
        return s;
    }

    /// COM1, all of it so far, since the machine's last boot
    struct Com1
    {
        Rig *rig;
        std::string out;
        size_t seen = 0;
        /// Until `text` comes after what the last until() found (`limit_s` of the machine's time). @return whether
        bool until(const std::string &text, unsigned limit_s)
        {
            out += rig->take_output();
            if (out.find(text, seen) == std::string::npos)
            {
                rig->wait_for(text, seconds(limit_s));
                out += rig->take_output();
            }
            const size_t f = out.find(text, seen);
            if (f == std::string::npos)
                return false;
            seen = f + text.size();
            return true;
        }
        /// The line that starts at `from`, without its CR LF
        std::string line_at(size_t from) const
        {
            const size_t e = out.find("\r\n", from);
            return out.substr(from, e == std::string::npos ? std::string::npos : e - from);
        }
    };

    /// `t` with each CR LF as LF
    std::string lf(const std::string &t)
    {
        std::string o;
        for (size_t i = 0; i < t.size(); ++i)
            if (!(t[i] == '\r' && i + 1 < t.size() && t[i + 1] == '\n'))
                o += t[i];
        return o;
    }
} // namespace

int main(int argc, char **argv)
{
    uint64_t limit = 0;
    std::string dir, volout, profile, labels, keyscript, t0line, layerout, sysin, sysout;
    bool heap = false, ooap = false;
    int a = 1;
    for (; a + 1 < argc && argv[a][0] == '-'; a += 2)
        if (std::strcmp(argv[a], "-m") == 0)
            heap = true, --a; // (no value)
        else if (std::strcmp(argv[a], "-a") == 0)
            ooap = true, --a; // (no value)
        else if (std::strcmp(argv[a], "-x") == 0)
            limit = std::strtoull(argv[a + 1], nullptr, 0);
        else if (std::strcmp(argv[a], "-d") == 0)
            dir = argv[a + 1];
        else if (std::strcmp(argv[a], "-v") == 0)
            volout = argv[a + 1];
        else if (std::strcmp(argv[a], "-p") == 0)
            profile = argv[a + 1];
        else if (std::strcmp(argv[a], "-l") == 0)
            labels = argv[a + 1];
        else if (std::strcmp(argv[a], "-k") == 0)
            keyscript = argv[a + 1];
        else if (std::strcmp(argv[a], "-t") == 0)
            t0line = argv[a + 1];
        else if (std::strcmp(argv[a], "-L") == 0)
            layerout = argv[a + 1];
        else if (std::strcmp(argv[a], "-s") == 0)
            sysin = argv[a + 1];
        else if (std::strcmp(argv[a], "-g") == 0)
            sysout = argv[a + 1];
        else
            break;
    if (argc - a < 4 || argv[a][0] == '-' || (!profile.empty() && (labels.empty() || dir.empty())) ||
        (heap && labels.empty()) || (!layerout.empty() && t0line.empty()))
    {
        std::fprintf(stderr, "usage: oodosrun [-x CYCLES] [-d DIR] [-v FILE] [-p FILE] [-m] [-a] [-l BOOT.lbl] [-k SCRIPT] "
                             "[-t LINE [-L FILE]] [-s FILE] [-g FILE] KIT CARD VOLUME STACK [KEYS...]\n       (-p needs -l and -d, -m "
                             "needs -l, -L needs -t)\n");
        return 2;
    }
    // -p and -m: OODOS's labels for the page allocator's table, where it ends (the next label above it), and the
    // CPU's record (BOOT.lbl, ld65 -Ln)
    uint32_t m_runs = 0, m_n = 0, m_end = 0, k_cpu = 0;
    if (!labels.empty())
    {
        std::ifstream lf(labels);
        std::string al, addr, name;
        std::vector<uint32_t> all;
        while (lf >> al >> addr >> name)
        {
            const uint32_t v = static_cast<uint32_t>(std::strtoul(addr.c_str(), nullptr, 16));
            all.push_back(v);
            if (name == ".m_runs")
                m_runs = v;
            else if (name == ".m_n")
                m_n = v;
            else if (name == ".k_cpu")
                k_cpu = v;
        }
        for (const uint32_t v : all)
            if (v > m_runs && (!m_end || v < m_end))
                m_end = v;
        if (!m_runs || !m_n || !k_cpu || !m_end)
        {
            std::fprintf(stderr, "oodosrun: %s has no m_runs, m_n or k_cpu: not OODOS 2.x's BOOT.lbl\n", labels.c_str());
            return 2;
        }
    }
    const char *kit = argv[a];
    std::vector<uint8_t> card = read_file(argv[a + 1]);
    const std::vector<uint8_t> vol = read_file(argv[a + 2]);
    const unsigned long stack = std::strtoul(argv[a + 3], nullptr, 0);
    char **keys = argv + a + 4;
    const int nkeys = argc - a - 4;
    if (card.empty() || vol.empty() || stack < 256 || stack > 16384)
    {
        std::fprintf(stderr, "oodosrun: no card, no volume, or a stack outside 256 to 16384\n");
        return 2;
    }
    // -g: the card's SYSTEM.OOF to a file, and no boot; -s: SYSTEM.OOF replaced by a file (oocc#276)
    if (!sysout.empty())
    {
        std::vector<uint8_t> sys;
        const std::string why = fat16_get(card, "SYSTEM  OOF", sys);
        std::ofstream o(sysout, std::ios::binary);
        if (!why.empty() || !o.write(reinterpret_cast<const char *>(sys.data()), static_cast<std::streamsize>(sys.size())))
        {
            std::fprintf(stderr, "oodosrun: SYSTEM.OOF not written to %s: %s\n", sysout.c_str(),
                         why.empty() ? "can't write it" : why.c_str());
            return 2;
        }
        return 0;
    }
    if (!sysin.empty())
    {
        const std::string why = fat16_put(card, "SYSTEM  OOF", read_file(sysin.c_str()));
        if (!why.empty())
        {
            std::fprintf(stderr, "oodosrun: SYSTEM.OOF not replaced by %s: %s\n", sysin.c_str(), why.c_str());
            return 2;
        }
    }
    const std::string why = fat16_add(card, "TESTS   IMG", vol);
    if (!why.empty())
    {
        std::fprintf(stderr, "oodosrun: TESTS.IMG not added: %s\n", why.c_str());
        return 2;
    }

    std::unique_ptr<Rig> rig;
    std::shared_ptr<ooe::emu::MemoryMedia> media; // the card in the slot, held to read TESTS.IMG back (-v)
    Com1 com{nullptr, "", 0};
    std::string transcript; // COM1 from each boot's RUNNER line on, CR LF as LF, and the harness's hang lines
    size_t from = 0;        // where this boot's runner began
    auto fail = [&](const std::string &what) {
        com.out += rig->take_output();
        std::fprintf(stderr, "oodosrun: %s; COM1 said:\n%s\n", what.c_str(), com.out.c_str());
        return 1;
    };
    // A new machine, the card as it was given, and the runner started after the first `skip` runs. @return why not
    // The last boot's machine and its copy of the card are freed first (oocc issue 241), so the process holds the
    // card and one copy, never two: at 128 MB a card, a copy made before the old one went was 128 MB more a job.
    auto boot = [&](int skip) -> std::string {
        rig.reset();   // the machine, which holds the card in its slot
        media.reset(); // and the copy itself
        rig = std::make_unique<Rig>();
        rig->set_ooap(ooap); // before the kit is loaded, which fits the card
        com = Com1{rig.get(), "", 0};
        media = std::make_shared<ooe::emu::MemoryMedia>(card, "card");
        if (!rig->load_kit(kit) || !rig->insert_sd(media))
            return rig->error();
        rig->session().set_rtc_time(ooe::emu::Ds3231::from_seconds(FIXED_TIME), 0); // before it runs a cycle
        if (!com.until("SYSTEM:/> ", 60))
            return "no shell prompt";
        rig->type("MOUNT T: TESTS.IMG\r");
        if (!com.until("T: mounted (TESTS.IMG)\r\n", 20) || !com.until("SYSTEM:/> ", 10))
            return "TESTS.IMG not mounted";
        rig->type("CD T:/\r");
        if (!com.until("T:/> ", 10))
            return "no T:/ prompt";
        const std::string runline = "RUNNER -k" + (skip ? " -s " + std::to_string(skip) : std::string()) + " LIST.TXT";
        rig->type(runline + "\r");
        if (!com.until(runline + "\r\n", 10))
            return "the runner's line wasn't echoed";
        from = com.seen;
        return "";
    };
    // Whether the CPU has stopped (STP) or is held (the Console card): it runs no more cycles, so no wait counted in
    // them would end. Where it stopped, for stderr.
    bool cpu_stopped = false;
    auto stop_where = [&] {
        char at[64];
        const auto &g = rig->regs816();
        std::snprintf(at, sizeof at, " (the CPU %s at %02X:%04X)", rig->session().stopped() ? "stopped" : "held",
                      unsigned(g.pbr), unsigned(g.pc));
        return std::string(at);
    };
    // -k: the key script, played from `play_from` while `playing` (the first run), `played` of its lines so far
    std::vector<KeyLine> script;
    bool playing = false;
    uint64_t play_from = 0;
    size_t played = 0;
    std::string key_err;
    // Run the machine until `text` comes after com.seen, or the machine's cycle count reaches `end`, or the CPU
    // stops (cpu_stopped); "T:/> ", the shell's prompt, ends the wait too (the runner is gone). The key script's
    // lines are given to the USB card each at its time. @return whether `text` came
    // The key script's lines that are due, given to the USB card
    auto play = [&] {
        for (; playing && played < script.size() && rig->cycles() >= play_from + script[played].at; ++played)
        {
            bool ok = true;
            for (const auto &c : script[played].changes)
                ok = ok && rig->usb_key(c.first, c.second);
            if (!script[played].text.empty())
                ok = ok && rig->type_usb(script[played].text);
            if (script[played].screen)
                std::fprintf(stderr, "screen:\n%sscreen.\n", rig->screen_text().c_str());
            if (!ok && key_err.empty())
                key_err = rig->error();
        }
    };
    auto within = [&](const std::string &text, uint64_t end) {
        const uint64_t frame = rig->cpu_hz() / 60;
        for (;;)
        {
            play();
            com.out += rig->take_output();
            const size_t f = com.out.find(text, com.seen);
            if (f != std::string::npos)
            {
                com.seen = f + text.size();
                return true;
            }
            if (com.out.find("T:/> ", com.seen) != std::string::npos || rig->cycles() >= end || cpu_stopped)
                return false;
            uint64_t step = std::min<uint64_t>(frame, end - rig->cycles());
            if (playing && played < script.size())
                step = std::min<uint64_t>(step, play_from + script[played].at - rig->cycles());
            if (rig->run(step).why != Rig::Session::Stop::Budget)
                cpu_stopped = true; // (its output taken, and the text looked for, once more above)
        }
    };
    std::string err = boot(0);
    if (!err.empty())
        return com.rig ? fail(err) : (std::fprintf(stderr, "oodosrun: %s\n", err.c_str()), 1);
    if (!keyscript.empty())
    {
        const std::string why = read_keys(keyscript, rig->cpu_hz(), script);
        if (!why.empty())
        {
            std::fprintf(stderr, "oodosrun: -k: %s\n", why.c_str());
            return 2;
        }
    }

    const uint64_t start_limit = limit ? limit : 60ULL * rig->cpu_hz();
    const uint64_t run_limit = limit ? limit : 600ULL * rig->cpu_hz();
    int status = 0;
    std::string hung; // the run that hung, until the next run line
    for (int run = 0;; ++run)
    {
        // The runner's next "run:" line, or its last, within the time a run may take to start
        com.out += rig->take_output();
        const uint64_t w0 = rig->cycles();
        while (com.out.find("run: ", com.seen) == std::string::npos &&
               com.out.find("runner: ", com.seen) == std::string::npos)
        {
            if (!rig->wait_for("\r\n", seconds(30)) || rig->cycles() - w0 >= start_limit || rig->session().stopped())
                return fail("the runner said nothing more");
            com.out += rig->take_output();
        }
        const size_t r = com.out.find("run: ", com.seen), e = com.out.find("runner: ", com.seen);
        if (e != std::string::npos && (r == std::string::npos || e < r))
            break;
        com.seen = r;
        if (!com.until("\r\n", 10))
            return fail("no whole run line");
        const std::string line = com.line_at(r + 5);
        // After a boot again, the runner must have gone on past the run that hung, or this would never end
        if (line == hung)
        {
            std::fwrite(transcript.data(), 1, transcript.size(), stdout);
            return fail("the runner ran " + line + " again after it hung: it didn't skip it");
        }
        hung.clear();
        const size_t sp = line.find(' ');
        const std::string args = sp == std::string::npos ? "" : line.substr(sp + 1);

        // The run's stack: STACK, or its file's header's (-d), 0 there meaning 4096
        unsigned long size = stack;
        if (!dir.empty())
        {
            const std::vector<uint8_t> h = read_file((dir + "/" + line.substr(0, sp)).c_str());
            size = h.size() < 18 ? 0 : get16(h, 16) ? get16(h, 16) : 4096;
            if (size < 256 || size > 16384)
                return fail("no stack size in the header of " + dir + "/" + line.substr(0, sp));
        }
        const unsigned long pages = (size + 255) / 256;

        rig->type("g" + (run < nkeys ? unescape(keys[run]) : std::string()));
        // The program's start (chapter 6's state), an instruction at a time; or its exit line, if PROC_RUN failed
        const uint64_t t0 = rig->cycles();
        // (Y is read as the line's bank: on OODOS 2.3 and later a check for Y 0 matched no program's start, only a
        // state of the runner's or OODOS's that looked like one, and the pattern then went over the runner's stack and
        // its guard)
        auto started = [&] {
            const auto &g = rig->regs816();
            if (g.e || (g.p & 0x3C) != 0 || (g.pc & 0xFF) != 0 || g.pbr == 0 || (g.x & 0xFF) != 0 || g.y > 0xFF ||
                (g.s & 0xFF) != 0xFC || g.s + 4u < pages * 256 || (g.d & 0xFF) != 0 || g.a > 0xFF)
                return false;
            const uint32_t at = static_cast<uint32_t>(g.y) << 16 | g.x;
            for (size_t i = 0; i <= args.size(); ++i)
                if (rig->peek_cpu(at + i) != (i < args.size() ? static_cast<uint8_t>(args[i]) : 0))
                    return false;
            return true;
        };
        bool go = false, ended = false;
        cpu_stopped = false;
        for (unsigned long n = 0; rig->cycles() - t0 < start_limit && !(go = started()) && !ended && !cpu_stopped; ++n)
        {
            if (rig->run(1).why != Rig::Session::Stop::Budget)
                cpu_stopped = true;
            if (n % 4096 == 0)
            {
                com.out += rig->take_output();
                ended = com.out.find("exit: ", com.seen) != std::string::npos;
            }
        }
        uint32_t s = 0, bottom = 0;
        const uint8_t FILL = 0x5A;
        if (go)
        {
            s = rig->regs816().s;
            bottom = ((s | 0xFF) + 1) - pages * 256 + 2; // (above the guard word, OODOS's: left as it is)
            bool mapped = true;
            for (uint32_t b = bottom; b <= s; ++b)
                mapped = mapped && rig->peek_cpu(b) == rig->peek_physical(b);
            if (!mapped || s >= 0x10000 || bottom >= s)
                return fail("the stack isn't bank 0's RAM as the harness reads it");
            rig->write_physical(bottom, std::vector<uint8_t>(s - bottom + 1, FILL));
        }
        // -p: the first run's program, from here to its exit line
        std::unique_ptr<oodos_profile::OodosProfiler> prof;
        if (go && run == 0 && !profile.empty())
        {
            oodos_profile::Program prog;
            std::string why = prog.read(dir + "/" + line.substr(0, sp));
            const uint8_t id = static_cast<uint8_t>(rig->regs816().a);
            if (why.empty())
                why = oodos_profile::find_segments(*rig, prog, m_runs, m_n, id);
            if (!why.empty())
                return fail("the profile: " + why);
            const uint32_t k_cur = k_cpu + oodos_profile::PC_CUR;
            const uint16_t record = static_cast<uint16_t>(rig->peek_cpu(k_cur) | rig->peek_cpu(k_cur + 1) << 8);
            prof = std::make_unique<oodos_profile::OodosProfiler>(*rig, k_cur, record, id, prog);
        }
        // -m: each run's program, from here to its exit line (the profiler, if -p, on the meter)
        std::unique_ptr<oodos_heap::HeapMeter> meter;
        if (go && heap)
            meter = std::make_unique<oodos_heap::HeapMeter>(m_n, m_runs, m_end,
                                                            static_cast<uint8_t>(rig->regs816().a), prof.get());
        if (meter || prof)
            rig->set_observer(meter ? static_cast<ooe::emu::MachineObserver *>(meter.get()) : prof.get());
        const uint64_t t1 = rig->cycles();
        playing = go && run == 0 && !keyscript.empty() && t0line.empty(); // with -t, LINE's program has the keys
        play_from = t1;
        const bool exited = (go || ended) && within("exit: ", t1 + run_limit) && com.until("\r\n", 10);
        if (playing)
        {
            playing = false;
            if (!key_err.empty())
                return fail("-k: " + key_err);
            std::fprintf(stderr, "keys: %zu of %zu lines played: %s\n", played, script.size(), line.c_str());
        }
        if (meter || prof)
            rig->set_observer(nullptr);
        if (meter)
            std::fprintf(stderr, "heap: %u pages (%lu bytes) at most, in %u blocks at most: %s\n", meter->pages(),
                         static_cast<unsigned long>(meter->pages()) * 256, meter->blocks(), line.c_str());
        if (prof)
        {
            const std::string why = prof->write(profile);
            if (!why.empty())
                return fail("the profile: " + why);
            const uint64_t *sp5 = prof->split();
            std::fprintf(stderr,
                         "profile: %llu cycles: %s\nprofile: the program %llu, OODOS on its behalf %llu, interrupts %llu, "
                         "other processes %llu, idle %llu\n",
                         static_cast<unsigned long long>(rig->cycles() - t1), line.c_str(),
                         static_cast<unsigned long long>(sp5[0]), static_cast<unsigned long long>(sp5[1]),
                         static_cast<unsigned long long>(sp5[2]), static_cast<unsigned long long>(sp5[3]),
                         static_cast<unsigned long long>(sp5[4]));
        }
        if (go)
        {
            const std::vector<uint8_t> after = rig->read_physical(bottom, s - bottom + 1);
            size_t low = 0;
            while (low < after.size() && after[low] == FILL)
                ++low;
            std::fprintf(stderr, "stack: %lu bytes of %lu: %s%s\n", static_cast<unsigned long>(after.size() - low),
                         size, line.c_str(), low == 0 ? " (reached its bottom)" : "");
            if (low == 0)
                status = 1;
        }
        if (exited)
            std::fprintf(stderr, "cycles: %llu: %s\n", static_cast<unsigned long long>(rig->cycles() - t0),
                         line.c_str());
        else
        {
            // A hang, or the runner gone: say so in the transcript as its exit line, and boot again for the rest
            com.out += rig->take_output();
            std::string seg = lf(com.out.substr(from));
            if (!seg.empty() && seg.back() != '\n')
                seg += '\n';
            const unsigned long long used = rig->cycles() - (go ? t1 : t0);
            const bool gone = com.out.find("T:/> ", com.seen) != std::string::npos;
            const std::string what = gone ? "the runner ended" : !go && !ended ? "it never started" : "a hang";
            transcript += seg + "exit: " + what + ", after " + std::to_string(used) + " cycles\n";
            std::fprintf(stderr, "oodosrun: %s, after %llu cycles%s: %s; booting again\n", what.c_str(), used,
                         cpu_stopped ? stop_where().c_str() : "", line.c_str());
            status = 1;
            hung = line;
            err = boot(run + 1);
            if (!err.empty())
            {
                std::fwrite(transcript.data(), 1, transcript.size(), stdout);
                return fail(err);
            }
        }
    }
    if (!com.until("runner: ", 10) || !com.until("\r\n", 10) || !com.until("T:/> ", 10))
        return fail("the runner didn't end");

    // COM1 from the runner on, without the prompt after it, CR LF as LF
    transcript += lf(com.out.substr(from, com.out.rfind("T:/> ") - from));
    std::fwrite(transcript.data(), 1, transcript.size(), stdout);
    // -t: LINE on terminal 0, until its prompt is back; -L: layer 1 as the screen shows it then
    if (!t0line.empty())
    {
        if (!rig->type_usb(t0line + "\r"))
            return fail("-t: " + rig->error());
        // LINE seen on the screen (typed), then the prompt as its last line (the program may clear the screen)
        bool typed = false;
        auto back = [&] {
            const std::string t = rig->screen_text();
            if (!typed)
            {
                typed = t.find(t0line) != std::string::npos;
                return false;
            }
            size_t e = t.size();
            while (e > 0 && t[e - 1] == '\n')
                --e;
            const size_t b = t.rfind('\n', e ? e - 1 : 0);
            const size_t s0 = b == std::string::npos ? 0 : b + 1;
            const std::string last = t.substr(s0, e - s0);
            return last == "SYSTEM:/>";
        };
        // -k with -t: the key script is LINE's program's, played from when LINE is seen typed (oocc#241)
        const uint64_t t0end = rig->cycles() + run_limit;
        const uint64_t frame = rig->cpu_hz() / 60;
        while (!back())
        {
            if (typed && !playing && played == 0 && !keyscript.empty())
            {
                playing = true;
                play_from = rig->cycles();
            }
            play();
            uint64_t step = frame;
            if (playing && played < script.size())
                step = std::min<uint64_t>(step, play_from + script[played].at - rig->cycles());
            if (rig->cycles() >= t0end || rig->run(step ? step : 1).why != Rig::Session::Stop::Budget)
            {
                std::fprintf(stderr, "screen:\n%sscreen.\n", rig->screen_text().c_str());
                return fail("-t: the screen's prompt didn't come back after " + t0line);
            }
        }
        std::fprintf(stderr, "screen:\n%sscreen.\n", rig->screen_text().c_str());
        if (!keyscript.empty())
        {
            playing = false;
            if (!key_err.empty())
                return fail("-k: " + key_err);
            std::fprintf(stderr, "keys: %zu of %zu lines played: %s\n", played, script.size(), t0line.c_str());
        }
        if (!layerout.empty())
        {
            ooe::emu::DpVideo *v = rig->session().dp_video();
            using V = ooe::emu::DpVideo;
            if (!v)
                return fail("-L: no video card");
            const auto reg = [&](uint8_t r) { return v->peek(r); };
            const uint8_t mod = static_cast<uint8_t>(v->peek(V::ID_REG) >> 4);
            const uint16_t h = static_cast<uint16_t>(reg(V::LAYER1 + V::MAP) | reg(V::LAYER1 + V::MAP + 1) << 8);
            const unsigned hs = reg(V::LAYER1 + V::HSCROLL) | reg(V::LAYER1 + V::HSCROLL + 1) << 8;
            const unsigned vs = reg(V::LAYER1 + V::VSCROLL) | reg(V::LAYER1 + V::VSCROLL + 1) << 8;
            const auto *sf = v->handle(h);
            if (!(reg(V::CTRL) & V::LAYER1_ON) || (reg(V::LAYER1 + V::CONFIG) & 0x07) != V::DIRECT640 || !sf ||
                sf->format != V::FMT_RGB444 || !sf->width || !sf->height)
                return fail("-L: layer 1 isn't on, or isn't a direct-colour layer on an RGB444 surface");
            const unsigned sw = v->mode().width, sh = v->mode().height;
            const std::vector<uint8_t> mem = rig->dp_read(mod, h, 0, static_cast<size_t>(sf->pitch) * sf->height);
            if (mem.size() != static_cast<size_t>(sf->pitch) * sf->height)
                return fail("-L: layer 1's surface not read");
            std::string o = "L1 " + std::to_string(sw) + " " + std::to_string(sh) + "\n";
            for (unsigned y = 0; y < sh; ++y)
                for (unsigned x = 0; x < sw; ++x)
                {
                    const size_t at =
                        static_cast<size_t>((y + vs) % sf->height) * sf->pitch + ((x + hs) % sf->width) * 2;
                    o += static_cast<char>(mem[at]);
                    o += static_cast<char>(mem[at + 1]);
                }
            std::ofstream f(layerout, std::ios::binary);
            if (!f.write(o.data(), static_cast<std::streamsize>(o.size())))
                return fail("-L: " + layerout + " not written");
        }
    }
    // The volume, unmounted (MOUNT's -D: what was waiting written, the volume marked clean), read back from the card
    if (!volout.empty())
    {
        rig->type("CD SYSTEM:/\r");
        if (!com.until("SYSTEM:/> ", 10))
            return fail("no SYSTEM:/ prompt after the runner");
        rig->type("MOUNT T: -D\r");
        if (!com.until("MOUNT T: -D\r\n", 10) || !com.until("SYSTEM:/> ", 20))
            return fail("T: not unmounted");
        const size_t said = com.out.rfind("MOUNT T: -D\r\n") + 13;
        if (com.out.compare(said, 10, "SYSTEM:/> ") != 0)
            return fail("MOUNT T: -D said something: " + com.line_at(said));
        std::vector<uint8_t> after;
        const std::string why2 = fat16_get(media->bytes(), "TESTS   IMG", after);
        std::ofstream f(volout, std::ios::binary);
        if (!why2.empty() || !f.write(reinterpret_cast<const char *>(after.data()), after.size()))
        {
            std::fprintf(stderr, "oodosrun: TESTS.IMG not read back: %s\n",
                         why2.empty() ? volout.c_str() : why2.c_str());
            return 1;
        }
    }
    return status;
}
