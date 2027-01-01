/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/**
 * @file threads.cpp
 * @brief oocc#254: C11's threads and the thread-safe library on OODOS 2.17, the threads design's tests 13 to 15 (the
 *        oocs wiki's "OODOS threads and OOGS jobs", section 10), and two from the review of pull request 258,
 *        against ooe-6502's test API.
 *
 *   oodosthreads KIT CARD VOLUME BOOT.lbl [KIT17 KIT16]
 *
 * CARD is OODOS's card with threads (test/oodos/threads-card.pin), VOLUME an OOFS image holding THTEST.816
 * (thtest.c with thold.s) and a folder DIR, added to the card's FAT side as TESTS.IMG in memory, as harness.cpp adds
 * its own; BOOT.lbl the card's kernel's labels (ci/fetch-card.sh --pin threads-card.pin --labels), for its process
 * table (k_procs). Each test boots the card to COM1's shell, mounts the volume and runs "THTEST CASE".
 *
 * No test uses time (the oocs AGENTS.md's rule): where a thread must be held, it spins in its own code on its byte
 * of THTEST's Hold, having set its byte of At (a hold), and the test writes Hold through the emulator's memory
 * interface when what it waits for holds: a line said, a byte set, or the program's thread records asleep, read from
 * the process table (a record's PR_STATE PS_SLEEP and PR_WAITQ: WQ_ADDR in TH_WAIT, or the joined record's address
 * in TH_JOIN). A limit is only how long to wait before calling it a failure. The tests run on two CPUs (oocc
 * issue 255): kit oo2/0.16, the dual-816 card's, with the rig's CPU 1 switch on (set_cpu1), each boot checked to
 * have CPU 1 running; at the end, how often each CPU was seen in THTEST's code, and with how many threads' direct
 * pages, is said (not checked: where a thread runs is OODOS's to choose).
 *
 * oocc#293: with KIT17 and KIT16 (kits oo2/0.17 and oo2/0.16), and MDTEST.816 (mdtest.c, built with -muldiv) on the
 * volume, muldiv_two_cpus on KIT17's machine, revision 7's north bridge with the multiply and divide unit, and
 * muldiv_needs_rev7 on KIT16's, revision 6's without it, CPU 1 on in both.
 *
 * Exit 0 if every test passed; 1 if not, each failure said; 2 for a bad argument.
 */

#include "ooe/test_api.h"
#include "sd_media.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <functional>
#include <iterator>
#include <memory>
#include <set>
#include <string>
#include <vector>

using namespace ooe::test_api;

namespace
{
    /// The machine's clock at each boot (harness.cpp's): 2026-12-04 12:00:00
    constexpr int64_t FIXED_TIME = 1796385600;
    /// The kernel's (oodos's kernel.inc): a record's fields and states, and TH_WAIT's tag
    constexpr unsigned PR_ID = 2, PR_STATE = 3, PR_FLAGS = 5, PR_WAITQ = 58, K_PROCS = 64;
    constexpr uint8_t PS_SLEEP = 4, PF_THREAD = 0x08;
    constexpr unsigned WQ_ADDR = 25;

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

    /// `file` added to the root of the FAT16 volume `card` as NAME.EXT (harness.cpp's fat16_add). @return why not
    std::string fat16_add(std::vector<uint8_t> &card, const char name83[11], const std::vector<uint8_t> &file)
    {
        if (card.size() < 512 || card[510] != 0x55 || card[511] != 0xAA)
            return "the card has no boot sector";
        const unsigned bps = get16(card, 11), spc = card[13], rsvd = get16(card, 14), nfat = card[16];
        const unsigned roots = get16(card, 17), fatsz = get16(card, 22);
        const unsigned long tot = get16(card, 19) ? get16(card, 19) : (get16(card, 32) | get16(card, 34) << 16);
        if (bps != 512 || spc == 0 || nfat == 0 || fatsz == 0 || roots == 0)
            return "the card's FAT isn't one this reads";
        const unsigned long fat = static_cast<unsigned long>(rsvd) * bps;
        const unsigned long root = fat + static_cast<unsigned long>(nfat) * fatsz * bps;
        const unsigned long data = root + ((roots * 32UL + bps - 1) / bps) * bps;
        const unsigned long csize = static_cast<unsigned long>(spc) * bps;
        const unsigned long clusters = (tot * bps - data) / csize;
        size_t dir = 0;
        for (unsigned i = 0; i < roots && !dir; ++i)
        {
            const size_t e = root + i * 32UL;
            if (card[e] == 0 || card[e] == 0xE5)
                dir = e;
        }
        if (!dir)
            return "the card's root is full";
        const unsigned long need = (file.size() + csize - 1) / csize;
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
        card[dir + 11] = 0x20;
        put16(card, dir + 26, chain.empty() ? 0 : chain[0]);
        put16(card, dir + 28, static_cast<unsigned>(file.size() & 0xFFFF));
        put16(card, dir + 30, static_cast<unsigned>(file.size() >> 16));
        return "";
    }

    std::string kit, labels, kit17, kit16;
    std::vector<uint8_t> card, vol;
    int failures = 0;

    /// What shows that both CPUs ran THTEST's threads (oocc issue 255): at each look the harness takes at the
    /// machine, each CPU found with its program bank THTEST's code bank, and the direct pages (each thread's own) it
    /// had there. Said at the end, not checked: which thread runs where is OODOS's to choose.
    unsigned looks[2], in_code[2];
    std::set<unsigned> pages[2];

    /// A machine booted to COM1's shell in T:/, THTEST's case `name` started, and its first line read
    struct Run
    {
        std::unique_ptr<Rig> rig;
        std::shared_ptr<ooe::emu::MemoryMedia> media;
        std::string out, why;
        uint32_t k_procs = 0, at = 0, hold = 0, code = 0;
        unsigned id = 0;
        unsigned seen[2] = {0, 0}; ///< this run's looks that found each CPU in the program's code bank
        bool thtest = true;        ///< THTEST's run, counted in looks, in_code and pages

        /// COM1's new output, and a look at where each CPU is (once THTEST's code bank is known)
        void take()
        {
            out += rig->take_output();
            if (!code)
                return;
            for (unsigned c = 0; c < 2; ++c)
            {
                const auto &g = rig->regs816(c);
                looks[c] += thtest;
                if (g.pbr == (code >> 16))
                {
                    ++seen[c];
                    if (thtest)
                    {
                        ++in_code[c];
                        pages[c].insert(g.d);
                    }
                }
            }
        }
        /// Until COM1 has said `text` (since the boot)
        bool said(const std::string &text, unsigned limit_s = 120)
        {
            take();
            if (out.find(text) != std::string::npos)
                return true;
            rig->run_until([&](const Rig &) {
                take();
                return out.find(text) != std::string::npos;
            }, seconds(limit_s));
            if (out.find(text) != std::string::npos)
                return true;
            why = "no \"" + text + "\"";
            return false;
        }
        /// Until COM1 has said a whole line that begins `prefix`. @return where the line begins, or npos
        size_t line(const std::string &prefix, unsigned limit_s = 120)
        {
            const auto whole = [&] {
                take();
                const size_t f = out.find(prefix);
                return f != std::string::npos && out.find("\r\n", f) != std::string::npos;
            };
            if (whole() || rig->run_until([&](const Rig &) { return whole(); }, seconds(limit_s)))
                return out.find(prefix);
            why = "no line \"" + prefix + "...\"";
            return std::string::npos;
        }
        uint8_t at8(uint32_t a) const { return rig->peek_physical(a); }
        unsigned word(uint32_t a) const { return at8(a) | at8(a + 1) << 8; }
        uint32_t record(unsigned i) const { return k_procs + (i - 1) * word(k_procs); }
        /// The program's thread records asleep on `waitq` (WQ_ADDR, or a record's address)
        unsigned asleep(unsigned waitq) const
        {
            unsigned n = 0;
            for (unsigned i = 1; i <= K_PROCS; ++i)
            {
                const uint32_t r = record(i);
                n += at8(r + PR_STATE) == PS_SLEEP && at8(r + PR_ID) == id && (at8(r + PR_FLAGS) & PF_THREAD) &&
                     word(r + PR_WAITQ) == waitq;
            }
            return n;
        }
        /// Until `pred` holds
        bool until(const std::function<bool()> &pred, const std::string &what, unsigned limit_s = 120)
        {
            if (pred() || rig->run_until([&](const Rig &) { return pred(); }, seconds(limit_s)))
                return true;
            take();
            why = what;
            return false;
        }
        /// Hold n reached (its At byte set)
        bool reached(unsigned n)
        {
            return until([&] { return at8(at + n) != 0; }, "never at hold " + std::to_string(n));
        }
        void release(unsigned n) { rig->poke_physical(hold + n, 1); }

        /// A machine of kit `with` booted to COM1's shell in T:/, the volume mounted, and `command` typed
        bool boot(const std::string &with, const std::string &command)
        {
            rig = std::make_unique<Rig>();
            rig->set_cpu1(true);    // the dual-816 card's CPU 1 fitted and run (oocc issue 255; kit oo2/0.16)
            media = std::make_shared<ooe::emu::MemoryMedia>(card, "card");
            if (!rig->load_kit(with) || !rig->insert_sd(media) || !rig->add_labels(labels))
                return why = rig->error(), false;
            const auto k = rig->label_long("k_procs");
            if (!k)
                return why = "no k_procs in " + labels, false;
            k_procs = *k;
            rig->session().set_rtc_time(ooe::emu::Ds3231::from_seconds(FIXED_TIME), 0);
            if (!said("SYSTEM:/> ", 60))
                return false;
            if (!rig->cpu1_started())
                return why = "CPU 1 isn't running (the kit's second cpu line, the switch, or OODOS)", false;
            rig->type("MOUNT T: TESTS.IMG\r");
            if (!said("T: mounted (TESTS.IMG)\r\n", 20))
                return false;
            rig->type("CD T:/\r");
            if (!said("T:/> ", 10))
                return false;
            out.clear();
            rig->type(command + "\r");
            return true;
        }

        bool start(const std::string &name)
        {
            if (!boot(kit, "THTEST " + name))
                return false;
            const size_t f = line("thtest: id ", 60);
            if (f == std::string::npos)
                return false;
            if (std::sscanf(out.c_str() + f, "thtest: id %u at=0x%x hold=0x%x code=0x%x", &id, &at, &hold, &code) != 4)
                return why = "no addresses", false;
            return true;
        }
    };

    void report(const char *test, bool ok, Run &r)
    {
        if (ok)
        {
            std::printf("PASS %s\n", test);
            return;
        }
        r.take();
        std::printf("FAIL %s: %s; COM1 said:\n%s\n", test, r.why.c_str(), r.out.c_str());
        ++failures;
    }

    /// Test 13. Thread A makes a failing library call (fopen: ENOENT, E_NOTFOUND), then is held before it reads errno
    /// and oodos_a; thread B makes one that fails otherwise (mkdir of DIR: EEXIST, E_EXISTS), and says them. Let go, A
    /// says its own. Then oocc 1.13.0's object (thold.s, linked into THTEST) reads _oodos_a on the main thread a
    /// thousand times, each after a main-thread call with a known result (0, then E_BADARG) and two of a worker's
    /// failing calls (E_NOTFOUND): it must read that result every time. Fails if: the call results or errno are
    /// shared between threads (A says B's), an object built before 1.15 no longer links or reads _oodos_a (RT-6), or
    /// a worker's call writes the BSS words that the old object reads (RT2-3).
    void call_results_and_errno_are_each_threads()
    {
        Run r;
        const bool ok = r.start("results") && r.reached(0) &&
                        r.said("thtest: B failed errno EEXIST a 13\r\n") && r.reached(1) &&
                        (r.release(0), r.said("thtest: A failed errno ENOENT a 4\r\n")) &&
                        r.said("thtest: old object 0 of 1000 wrong\r\n", 600) && r.said("thtest: results done\r\n") &&
                        r.said("T:/> ");
        report("call_results_and_errno_are_each_threads", ok, r);
    }

    /// Test 14. Thread A takes the heap's lock (__oodos_heap_mtx) and is held; thread B's malloc then sleeps (its
    /// record asleep on WQ_ADDR). Let go, both get blocks that don't overlap, and freeing both leaves the heap as it
    /// was (__heapmemavail). Fails if: the heap isn't locked (B's malloc never sleeps, or the blocks overlap).
    void malloc_waits_for_the_heap()
    {
        Run r;
        const bool ok = r.start("heap") && r.reached(0) &&
                        r.until([&] { return r.asleep(WQ_ADDR) == 1; }, "B's malloc never asleep on the heap") &&
                        (r.release(0), r.said("thtest: heap blocks apart\r\n")) && r.said("thtest: heap as it was\r\n") &&
                        r.said("thtest: heap done\r\n") && r.said("T:/> ");
        report("malloc_waits_for_the_heap", ok, r);
    }

    /// Test 15. C11's calls: thrd_create and thrd_join give the start's int, and a detached thread is freed (its
    /// record collected, and its join refused); call_once runs once with four threads racing (the winner held while
    /// the other three are asleep on the flag); a cnd_signal wakes one cnd_wait and a cnd_broadcast all four, each
    /// sent only once every waiter is asleep on WQ_ADDR (RT2-8); mtx_timedlock with the deadline {0, 0} on a held lock
    /// gives thrd_timedout, with no clock read (RT2-6); a recursive mutex taken twice and dropped twice; tss_ values
    /// each thread's, their destructor run at thrd_exit and at a return, the heap as it was after, and a key's slot
    /// made again read NULL in a thread that had set the old key (RT2-7); and the main thread's thrd_exit while
    /// worker A is blocked in thrd_join of worker B (A's record asleep on B's, and the main one asleep, before B is
    /// let go): A's join gets B's 42, and exit's flush writes A's last line, which has no newline (RT2-2). Fails if: a
    /// C11 call is mapped wrongly onto OODOS's, a once runs twice, a signal is lost, a reused key's stale value is
    /// seen, a thread's block leaks, the main thread's thrd_exit robs a join, or output is lost at that exit.
    void c11_threads_calls()
    {
        Run r;
        unsigned jb = 0;
        const bool ok =
            r.start("c11") && r.said("thtest: join 42\r\n") && r.said("thtest: detach ok\r\n") &&
            r.said("thtest: detached freed, join refused\r\n") && r.reached(1) &&
            r.until([&] { return r.asleep(WQ_ADDR) == 3; }, "the other three never asleep on the once") &&
            (r.release(1), r.said("thtest: once 1 seen by all\r\n")) && r.reached(2) &&
            r.until([&] { return r.asleep(WQ_ADDR) == 1; }, "the waiter never asleep") &&
            (r.release(2), r.said("thtest: signal woke 1\r\n")) && r.reached(3) &&
            r.until([&] { return r.asleep(WQ_ADDR) == 4; }, "the four never asleep") &&
            (r.release(3), r.said("thtest: broadcast woke 4\r\n")) && r.said("thtest: timedlock timedout\r\n") &&
            r.said("thtest: recursive busy then free\r\n") &&
            r.said("thtest: tss own, 2 destructors, heap as it was\r\n") && r.said("thtest: tss reused null\r\n") &&
            r.line("thtest: joiner B ") != std::string::npos &&
            std::sscanf(r.out.c_str() + r.out.find("thtest: joiner B ") + 17, "%u", &jb) == 1 && r.reached(4) &&
            r.until([&] {
                const uint32_t main = r.record(r.id);
                return r.asleep(r.record(jb) & 0xFFFF) == 1 && r.at8(main + PR_STATE) == PS_SLEEP &&
                       r.word(main + PR_WAITQ) == (main & 0xFFFF);
            }, "A never asleep joining B, or the main thread never in thrd_exit") &&
            (r.release(4), r.said("thtest: join got 42\r\n")) && r.said("thtest: c11 done") && r.said("T:/> ");
        report("c11_threads_calls", ok, r);
    }
    /// The review of pull request 258 (R258-1, R258-3). A thread in mtx_timedlock and two in cnd_timedwait, with
    /// deadlines 30 days and 3 days ahead, must be asleep on WQ_ADDR; then still asleep after the main thread has
    /// slept 70 s of the machine's clock (past one TH_WAIT's 0xFFFF ms); and each returns thrd_success when the
    /// main thread lets them go. Fails if: a far deadline times out at once (a 30-day deadline overflowing the
    /// millisecond count, or compared signed), or a condition's wait takes one TH_WAIT's timeout for its deadline.
    void timed_waits_far_deadline_succeed()
    {
        Run r;
        const bool ok =
            r.start("far") && r.reached(0) &&
            r.until([&] { return r.asleep(WQ_ADDR) == 3; }, "the three never asleep on their far deadlines") &&
            (r.release(0), r.until([&] { return r.at8(r.at + 1) != 0; }, "the main thread never woke from 70 s",
                                   300)) &&
            r.until([&] { return r.asleep(WQ_ADDR) == 3; }, "the three not still asleep after 70 s", 10) &&
            (r.release(1), r.said("thtest: far mtx 0 cnd3 0 cnd30 0\r\n")) && r.said("thtest: far done\r\n") &&
            r.said("T:/> ");
        report("timed_waits_far_deadline_succeed", ok, r);
    }

    /// The review of pull request 258 (R258-2). Thread A holds a stream's lock, as a locked read does, having read
    /// its first byte; thread B's fgetc on the same stream, its next bytes waiting in the buffer, must sleep on the
    /// lock (asleep on WQ_ADDR) until A lets it go; then A has 'a' and B 'b'. Fails if: fgetc reads the buffer
    /// without the stream's lock once threads exist.
    void stream_reads_are_locked()
    {
        Run r;
        const bool ok = r.start("stream") && r.reached(0) &&
                        r.until([&] { return r.asleep(WQ_ADDR) == 1; }, "B's fgetc never asleep on the stream") &&
                        (r.release(0), r.said("thtest: stream A a B b\r\n")) && r.said("thtest: stream done\r\n") &&
                        r.said("T:/> ");
        report("stream_reads_are_locked", ok, r);
    }

    /// oocc#293's line from a -muldiv program on a chipset without the unit
    const char *const NEEDS_REV7 = "this program needs the NorthBridge multiplier: chipset revision 7 or later\r\n";

    /// oocc#293, muldiv_two_cpus. MDTEST (mdtest.c, built with -muldiv) on kit oo2/0.17's machine, revision 7's north
    /// bridge with the multiply and divide unit, CPU 1 on: four threads multiply and divide at 16, 32 and 64 bits,
    /// each on operands of its own, and check every result by additions alone, 216,000 of them; none may be wrong,
    /// and both CPUs must have been seen in MDTEST's code (else the run shows nothing of two CPUs at once). Fails if:
    /// a thread gets another's result, from the other CPU's unit (one copy for both) or from another thread's
    /// operation on its own CPU coming between its stores and its loads (the sequence not under PHP/SEI ... PLP).
    void muldiv_two_cpus()
    {
        Run r;
        size_t f = std::string::npos;
        r.thtest = false;
        const bool ok =
            r.boot(kit17, "MDTEST") && (f = r.line("mdtest: id ", 60)) != std::string::npos &&
            std::sscanf(r.out.c_str() + f, "mdtest: id %u code=0x%x", &r.id, &r.code) == 2 &&
            r.said("mdtest: done\r\n", 600) &&
            (r.out.find("mdtest: 0 wrong of 216000\r\n") != std::string::npos || (r.why = "a wrong result", false)) &&
            r.said("T:/> ") &&
            ((r.seen[0] && r.seen[1]) || (r.why = "CPU 0 seen in MDTEST's code " + std::to_string(r.seen[0]) +
                                                      " times, CPU 1 " + std::to_string(r.seen[1]),
                                          false));
        if (ok)
            std::printf("muldiv_two_cpus: CPU 0 in MDTEST's code at %u looks, CPU 1 at %u\n", r.seen[0], r.seen[1]);
        report("muldiv_two_cpus", ok, r);
    }

    /// oocc#293, muldiv_needs_rev7 (its OODOS half; test/oocc/muldiv/run.sh has it on run816). MDTEST on kit
    /// oo2/0.16's machine, revision 6's north bridge, with no unit: the library's start-up check must say its line and
    /// end the program, back to the shell, before main() says anything. Fails if: a -muldiv program runs on a chipset
    /// without the unit (its results the $FF that nothing answers with), or stops without saying why.
    void muldiv_needs_rev7()
    {
        Run r;
        const bool ok = r.boot(kit16, "MDTEST") && r.said(NEEDS_REV7, 60) && r.said("T:/> ", 10) &&
                        (r.out.find("mdtest:") == std::string::npos || (r.why = "MDTEST's main() ran", false));
        report("muldiv_needs_rev7", ok, r);
    }
} // namespace

int main(int argc, char **argv)
{
    if (argc != 5 && argc != 7)
    {
        std::fprintf(stderr, "usage: oodosthreads KIT CARD VOLUME BOOT.lbl [KIT17 KIT16]\n");
        return 2;
    }
    if (argc == 7)
    {
        kit17 = argv[5];
        kit16 = argv[6];
    }
    kit = argv[1];
    card = read_file(argv[2]);
    vol = read_file(argv[3]);
    labels = argv[4];
    if (card.empty() || vol.empty())
    {
        std::fprintf(stderr, "oodosthreads: no card or no volume\n");
        return 2;
    }
    const std::string why = fat16_add(card, "TESTS   IMG", vol);
    if (!why.empty())
    {
        std::fprintf(stderr, "oodosthreads: TESTS.IMG not added: %s\n", why.c_str());
        return 2;
    }
    call_results_and_errno_are_each_threads();
    malloc_waits_for_the_heap();
    c11_threads_calls();
    timed_waits_far_deadline_succeed();
    stream_reads_are_locked();
    if (!kit17.empty())
    {
        muldiv_two_cpus();
        muldiv_needs_rev7();
    }
    for (unsigned c = 0; c < 2; ++c)
        std::printf("threads: CPU %u in THTEST's code at %u of %u looks, with %zu direct pages\n", c, in_code[c],
                    looks[c], pages[c].size());
    return failures ? 1 : 0;
}
