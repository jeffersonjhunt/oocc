/**
 * @file harness.cpp
 * @brief oocc C6(a): programs built by cl65 -t oodos run under OODOS 2.x on the emulated OO-2
 *        (plans/c6-oodos-programs.md, part 6), against ooe-6502's test API, as test/oo2's runners are.
 *
 *   oodosrun KIT CARD VOLUME STACK [KEYS...]
 *
 * CARD is OODOS's published card (ci/fetch-card.sh); VOLUME an OOFS image (test/oodos/run.sh makes it with mkfs.oofs
 * and oofs, from the oofs pin), which is added to the card's FAT side as TESTS.IMG, in memory: the card's file is
 * only read. The kit boots the card to the shell's prompt, and the harness types
 *
 *     MOUNT T: TESTS.IMG
 *     CD T:/
 *     RUNNER -k LIST.TXT
 *
 * RUNNER.816 (test/oodos/runner.c) says "run: LINE" for each line of LIST.TXT and waits for a key; the harness types
 * "g" and then KEYS[i] for the i-th run (\r in them as Return, \d as Ctrl-D, \b as Backspace, \z as ^Z), if
 * given. What COM1 says from the RUNNER line on (its echo left out) goes to stdout, CR LF as LF.
 *
 * The stack: STACK is the programs' stack in bytes (their .816 header's). After each key the harness steps the CPU
 * an instruction at a time until the program starts: native mode, the PC at a page's start (the entry, at its code
 * segment's start: lib/oodos.cfg), X a page's start in bank 0 holding the run's command line, Y 0 (OODOS's start
 * state, the OODOS 2.x Programmer's Guide, chapter 6). There S is the stack's top; the stack's pages below it are
 * filled with a pattern, and once the program has said its "exit:" line the lowest byte changed says the deepest it
 * went, OODOS's calls on it included. stderr gets a line a run: "stack: N bytes of STACK: LINE", and "reached its
 * bottom" if the pattern was gone to the last byte (the stack may have overflowed).
 *
 * Exit 0 if the runner ran every line and the shell's prompt came back; 1 if not; 2 for a bad argument.
 */

#include "ooe/test_api.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

using namespace ooe::test_api;

namespace
{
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

    /// COM1, all of it so far
    struct Com1
    {
        Rig &rig;
        std::string out;
        size_t seen = 0;
        /// Until `text` comes after what the last until() found (`limit_s` of the machine's time). @return whether
        bool until(const std::string &text, unsigned limit_s)
        {
            out += rig.take_output();
            if (out.find(text, seen) == std::string::npos)
            {
                rig.wait_for(text, seconds(limit_s));
                out += rig.take_output();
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
} // namespace

int main(int argc, char **argv)
{
    if (argc < 5)
    {
        std::fprintf(stderr, "usage: oodosrun KIT CARD VOLUME STACK [KEYS...]\n");
        return 2;
    }
    std::vector<uint8_t> card = read_file(argv[2]);
    const std::vector<uint8_t> vol = read_file(argv[3]);
    const unsigned long stack = std::strtoul(argv[4], nullptr, 0);
    if (card.empty() || vol.empty() || stack < 256 || stack > 16384)
    {
        std::fprintf(stderr, "oodosrun: no card, no volume, or a stack outside 256 to 16384\n");
        return 2;
    }
    const std::string why = fat16_add(card, "TESTS   IMG", vol);
    if (!why.empty())
    {
        std::fprintf(stderr, "oodosrun: TESTS.IMG not added: %s\n", why.c_str());
        return 2;
    }

    Rig rig;
    Com1 com{rig, "", 0};
    if (!rig.load_kit(argv[1]) || !rig.insert_sd(card))
    {
        std::fprintf(stderr, "oodosrun: %s\n", rig.error().c_str());
        return 2;
    }
    auto fail = [&](const char *what) {
        com.out += rig.take_output();
        std::fprintf(stderr, "oodosrun: %s; COM1 said:\n%s\n", what, com.out.c_str());
        return 1;
    };
    if (!com.until("SYSTEM:/> ", 60))
        return fail("no shell prompt");
    rig.type("MOUNT T: TESTS.IMG\r");
    if (!com.until("T: mounted (TESTS.IMG)\r\n", 20) || !com.until("SYSTEM:/> ", 10))
        return fail("TESTS.IMG not mounted");
    rig.type("CD T:/\r");
    if (!com.until("T:/> ", 10))
        return fail("no T:/ prompt");
    const std::string runline = "RUNNER -k LIST.TXT";
    rig.type(runline + "\r");
    if (!com.until(runline + "\r\n", 10))
        return fail("the runner's line wasn't echoed");
    const size_t from = com.seen;

    const unsigned long pages = (stack + 255) / 256;
    int status = 0;
    for (int run = 0;; ++run)
    {
        // The runner's next "run:" line, or its last
        com.out += rig.take_output();
        while (com.out.find("run: ", com.seen) == std::string::npos &&
               com.out.find("runner: ", com.seen) == std::string::npos)
        {
            if (!rig.wait_for("\r\n", seconds(30)))
                return fail("the runner said nothing more");
            com.out += rig.take_output();
        }
        const size_t r = com.out.find("run: ", com.seen), e = com.out.find("runner: ", com.seen);
        if (e != std::string::npos && (r == std::string::npos || e < r))
            break;
        com.seen = r;
        if (!com.until("\r\n", 10))
            return fail("no whole run line");
        const std::string line = com.line_at(r + 5);
        const size_t sp = line.find(' ');
        const std::string args = sp == std::string::npos ? "" : line.substr(sp + 1);

        rig.type("g" + (5 + run < argc ? unescape(argv[5 + run]) : std::string()));
        // The program's start (chapter 6's state), an instruction at a time
        const uint64_t end = rig.cycles() + 60ULL * rig.cpu_hz();
        auto started = [&] {
            const auto &g = rig.regs816();
            if (g.e || (g.pc & 0xFF) != 0 || g.y != 0 || (g.x & 0xFF) != 0 || g.pbr == 0)
                return false;
            for (size_t i = 0; i <= args.size(); ++i)
                if (rig.peek_cpu(g.x + i) != (i < args.size() ? static_cast<uint8_t>(args[i]) : 0))
                    return false;
            return true;
        };
        while (rig.cycles() < end && !started())
            rig.run(1);
        if (!started())
            return fail(("the program didn't start: " + line).c_str());
        const uint32_t s = rig.regs816().s;
        const uint32_t bottom = ((s | 0xFF) + 1) - pages * 256;
        const uint8_t FILL = 0x5A;
        bool mapped = true;
        for (uint32_t a = bottom; a <= s; ++a)
            mapped = mapped && rig.peek_cpu(a) == rig.peek_physical(a);
        if (!mapped || s >= 0x10000 || bottom >= s)
            return fail("the stack isn't bank 0's RAM as the harness reads it");
        rig.write_physical(bottom, std::vector<uint8_t>(s - bottom + 1, FILL));

        if (!com.until("exit: ", 600) || !com.until("\r\n", 10))
            return fail(("no exit line: " + line).c_str());
        const std::vector<uint8_t> after = rig.read_physical(bottom, s - bottom + 1);
        size_t low = 0;
        while (low < after.size() && after[low] == FILL)
            ++low;
        const unsigned long deep = after.size() - low;
        std::fprintf(stderr, "stack: %lu bytes of %lu: %s%s\n", deep, stack, line.c_str(),
                     low == 0 ? " (reached its bottom)" : "");
        if (low == 0)
            status = 1;
    }
    if (!com.until("runner: ", 10) || !com.until("\r\n", 10) || !com.until("T:/> ", 10))
        return fail("the runner didn't end");

    // COM1 from the runner on, without the prompt after it, CR LF as LF
    std::string t = com.out.substr(from, com.out.rfind("T:/> ") - from), o;
    for (size_t i = 0; i < t.size(); ++i)
        if (!(t[i] == '\r' && i + 1 < t.size() && t[i + 1] == '\n'))
            o += t[i];
    std::fwrite(o.data(), 1, o.size(), stdout);
    return status;
}
