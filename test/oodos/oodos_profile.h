/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/**
 * @file oodos_profile.h
 * @brief oodosrun's -p (oocc issue 52, doc/guide/profile.md): a program's cycle profile under OODOS 2.x, following the
 *        process that is running.
 *
 * Two parts, both read by util/profile/ooprof.py:
 *
 * - **Where the program is** (find_segments()): OODOS's loader gives each segment of a .816 a run of pages of its own,
 *   owned by the program's ID (the page allocator's table, mem.s's m_runs, read through the card's BOOT.lbl), and
 *   then its command line a page. The table doesn't say which run holds which segment (it is sorted by address, and
 *   first fit may put a later segment in an earlier gap), so each segment is paired with the one run of the
 *   program's that has its pages and holds its bytes (the bytes its relocations change aside), the entry's holding
 *   the PC: the profile gets a `segment` line for each, and ooprof moves the program's symbols there.
 *
 * - **Where the cycles go** (OodosProfiler): ooe-6502's CycleProfiler counts every instruction's cycles (its `I`
 *   lines, `total`, `dma`, `entry`, `irqoff`), and beside it this observer counts the same cycles again, the same way,
 *   to say whose they were. Each instruction's are the program's (the program's process running its own code), OODOS's
 *   on its behalf (that process in any other code: OODOS's calls, its file system, its switches), the interrupts'
 *   (an interrupt's entry, and everything until its RTI, the switch it may make included), another process's, or
 *   idle's (no process: OODOS's idle context); DMA's go with the instruction they were taken from. The program's own
 *   code includes what it runs on its own stack: the block-move stubs that oocc's memcpy, memmove and memset build
 *   there in LARGE (libsrc/string/farmove.inc), which are in none of its segments. The process is
 *   the CPU's PC_CUR (kernel.inc), followed by its writes on the bus. CycleProfiler's calls and interrupts follow
 *   one stack, which OODOS changes at every call, interrupt and switch, so this counts them instead: the program's
 *   calls on its own stacks (its stack, and its kernel stack while OODOS works for it), with the cycles of the
 *   program and of OODOS on its behalf (not interrupts', other processes' or DMA's), kept while other processes run;
 *   and interrupts from their vector to their RTI. Those replace the profiler's `C`, `X` and `interrupt` lines.
 *
 * The profile adds, as version 1 allows: `split PROGRAM OODOS INTERRUPTS OTHER IDLE` (the five add up to `total`),
 * `segment N ADDRESS BYTES FOFF FSIZE` (the .816's segment N, loaded at ADDRESS, its bytes in memory, and where its
 * bytes are in the file and how many: ooprof finds the debug file's segments by them), `stack ADDRESS BYTES` (the
 * program's own stack, in bank 0: ooprof names the code run there as the block-move stubs), `process ID`, and an
 * `N ADDRESS CYCLES` line for each instruction some of whose cycles weren't the program's own (interrupts', other
 * processes', idle's): ooprof's diff leaves those out.
 */
#pragma once

#include "cycle_profiler.h"
#include "decoder.h"
#include "ooe/test_api.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

namespace oodos_profile
{
    // OODOS 2.x's kernel.inc (2.9 to 2.11): the process record's fields, the per-CPU record's and the page allocator's run
    constexpr uint32_t PC_CUR = 2;    ///< the CPU's current process's record (bank 1), 0 idle
    constexpr uint32_t PR_ID = 2;     ///< the record's owner ID
    constexpr uint32_t PR_STACK = 6;  ///< its bank 0 stack's lowest address
    constexpr uint32_t PR_STKSZ = 8;  ///< and its bytes
    constexpr uint32_t PR_KSTK = 52;  ///< its kernel stack's lowest address
    constexpr uint32_t K_KSTK_SIZE = 0x100;
    constexpr uint32_t RUN_SIZE = 8;  ///< m_runs: RUN_START (2), RUN_COUNT (2), RUN_OWNER (1), RUN_FLAGS (1)
    constexpr uint32_t OS_BANK = 0x010000;

    /// A .816 file: its header's entry and segments, and the bytes of each segment its relocations change.
    struct Program
    {
        struct Segment
        {
            uint8_t kind{0}, align{8};
            uint32_t msize{0}, fsize{0}, foff{0};
            std::vector<bool> relocated; ///< by offset in the segment
            uint32_t base{0};            ///< where it was loaded
        };
        std::vector<uint8_t> file;
        std::vector<Segment> segs;
        unsigned eseg{0}, eoff{0};

        /// @return why it isn't a .816 this reads, or ""
        std::string read(const std::string &path)
        {
            std::ifstream f(path, std::ios::binary);
            file.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
            auto u16 = [&](size_t a) { return uint32_t(file[a] | file[a + 1] << 8); };
            auto u32 = [&](size_t a) { return u16(a) | u16(a + 2) << 16; };
            if (file.size() < 32 || file[0] != 'O' || file[1] != '8' || file[2] != '1' || file[3] != '6')
                return path + " isn't a .816";
            const uint32_t hlen = u16(4), nseg = file[11];
            eseg = file[12];
            eoff = u16(14);
            if (nseg == 0 || hlen + nseg * 16 > file.size() || eseg >= nseg)
                return path + ": its segments aren't there";
            for (uint32_t i = 0; i < nseg; ++i)
            {
                const size_t e = hlen + i * 16;
                Segment s;
                s.kind = file[e];
                s.align = file[e + 2];
                s.msize = u32(e + 4);
                s.fsize = u32(e + 8);
                s.foff = u32(e + 12);
                if (s.msize == 0 || s.msize > 0x10000 || s.fsize > s.msize || s.foff + uint64_t(s.fsize) > file.size())
                    return path + ": a bad segment";
                s.relocated.assign(s.msize, false);
                segs.push_back(s);
            }
            const uint32_t nrel = u32(20), roff = u32(24);
            if (roff + uint64_t(nrel) * 4 > file.size())
                return path + ": its relocations aren't there";
            for (uint32_t r = 0; r < nrel; ++r)
            {
                const size_t e = roff + r * 4;
                const uint32_t off = u16(e), seg = file[e + 2], n = (file[e + 3] >> 6) == 3 ? 3 : 1;
                if (seg >= nseg)
                    return path + ": a bad relocation";
                for (uint32_t k = 0; k < n && off + k < segs[seg].msize; ++k)
                    segs[seg].relocated[off + k] = true;
            }
            return "";
        }
    };

    /// The program `p`, just started (the PC its first instruction, A its ID): each segment's base found from the page
    /// allocator's table (`m_runs` and `m_n` its labels in BOOT.lbl) and its bytes. @return why not, or ""
    inline std::string find_segments(ooe::test_api::Rig &rig, Program &p, uint32_t m_runs, uint32_t m_n, uint8_t id)
    {
        auto peek16 = [&](uint32_t a) { return uint32_t(rig.peek_cpu(a) | rig.peek_cpu(a + 1) << 8); };
        struct Run
        {
            uint32_t start, pages;
            bool taken;
        };
        std::vector<Run> runs; // the program's
        const uint32_t n = peek16(m_n);
        for (uint32_t i = 0; i < n; ++i)
        {
            const uint32_t e = m_runs + i * RUN_SIZE;
            if (rig.peek_cpu(e + 4) == id)
                runs.push_back({peek16(e) << 8, peek16(e + 2), false});
        }
        const auto &g = rig.regs816();
        const uint32_t pc = uint32_t(g.pbr) << 16 | g.pc;
        // The entry's segment first (the PC is in it), then the rest in order
        std::vector<unsigned> order{p.eseg};
        for (unsigned i = 0; i < p.segs.size(); ++i)
            if (i != p.eseg)
                order.push_back(i);
        for (const unsigned i : order)
        {
            Program::Segment &s = p.segs[i];
            const uint32_t pages = (s.msize + 255) / 256;
            int found = -1;
            for (size_t r = 0; r < runs.size(); ++r)
            {
                const Run &run = runs[r];
                if (run.taken || run.pages != pages || (s.align == 16 && (run.start & 0xFFFF)) ||
                    (i == p.eseg && run.start + p.eoff != pc))
                    continue;
                bool same = true;
                for (uint32_t k = 0; k < s.msize && same; ++k)
                    if (!s.relocated[k])
                        same = rig.peek_cpu(run.start + k) == (k < s.fsize ? p.file[s.foff + k] : 0);
                if (!same)
                    continue;
                if (found >= 0)
                    return "segment " + std::to_string(i) + " matches more than one of the program's runs";
                found = int(r);
            }
            if (found < 0)
                return "segment " + std::to_string(i) + " is in none of the program's runs";
            runs[found].taken = true;
            s.base = runs[found].start;
        }
        return "";
    }

    /// Whose an instruction's cycles are: the `split` line's order.
    enum Whose : unsigned
    {
        PROGRAM,
        OODOS,
        INTERRUPTS,
        OTHER,
        IDLE,
        WHOSE
    };

    class OodosProfiler : public ooe::emu::MachineObserver
    {
    public:
        /// The program's process: its record (bank 1, PC_CUR's value) and ID, the per-CPU record's PC_CUR (`k_cur`,
        /// k_cpu + PC_CUR), and its segments as find_segments() found them.
        OodosProfiler(ooe::test_api::Rig &rig, uint32_t k_cur, uint16_t record, uint8_t id, const Program &p)
            : rig_(rig), k_cur_(k_cur), record_(record), id_(id)
        {
            for (const auto &s : p.segs)
                segs_.push_back(s);
            auto peek16 = [&](uint32_t a) { return uint32_t(rig.peek_cpu(a) | rig.peek_cpu(a + 1) << 8); };
            const uint32_t r = OS_BANK | record;
            stack_lo_ = peek16(r + PR_STACK);
            stack_hi_ = stack_lo_ + peek16(r + PR_STKSZ);
            kstack_lo_ = peek16(r + PR_KSTK);
        }

        void attach(const ooe::emu::Decoder &bus, const std::string &cpu, ReadCpu read) override
        {
            profiler_.attach(bus, cpu, read);
            bus_ = &bus;
            read_ = std::move(read);
            fresh_ = true;
            cur_ = uint16_t(rig_.peek_cpu(k_cur_) | rig_.peek_cpu(k_cur_ + 1) << 8);
            target_entry_ = true;
            whose_ = INTERRUPTS;
            ring_n_ = 0;
        }

        void detach() override
        {
            if (!bus_)
                return;
            catch_up();
            profiler_.detach();
            bus_ = nullptr;
            read_ = nullptr;
        }

        void on_cycle(const ooe::emu::BusCycle &c) override
        {
            const uint32_t address = uint32_t(c.bank) << 16 | c.addr;
            if (c.write && !c.dma && !c.master && (address == k_cur_ || address == k_cur_ + 1))
                cur_ = address == k_cur_ ? uint16_t((cur_ & 0xFF00) | c.data) : uint16_t((cur_ & 0xFF) | c.data << 8);
            profiler_.on_cycle(c);
            if (c.dma || c.master || !bus_)
                return;
            // The profiler's own count of the cycle (cycle_profiler.cpp's on_cycle), to say whose it is
            const uint64_t stolen_now = bus_->stolen_cycles();
            const unsigned waits = bus_->wait_states(), stolen = bus_->stolen();
            uint64_t delta = 0, taken = 0;
            if (fresh_)
            {
                delta = 1u + waits;
                taken = stolen;
                fresh_ = false;
            }
            else
            {
                delta = c.cycle - last_cycle_;
                taken = stolen_now - last_stolen_;
            }
            last_cycle_ = c.cycle;
            last_stolen_ = stolen_now;
            total_ += delta;
            split_[whose_] += taken; // DMA's: the instruction's they were taken from
            const uint64_t own = delta >= taken ? delta - taken : 0;
            const uint64_t access = std::min<uint64_t>(own, 1u + waits - std::min(waits, stolen));
            charge(own - access);
            if (c.sync)
                begin_instruction(address, c.data);
            else if (c.vector_pull && !vectoring_)
                begin_vector(address);
            vectoring_ = c.vector_pull;
            charge(access);
            ring_[ring_n_ % RING] = {uint32_t(access), c.write, c.data};
            ++ring_n_;
        }

        /// The profile, to `path`. @return why not, or ""
        std::string write(const std::string &path)
        {
            if (bus_)
                catch_up();
            uint64_t sum = 0;
            for (const uint64_t s : split_)
                sum += s;
            if (sum != profiler_.total() || total_ != profiler_.total())
                return "the split (" + std::to_string(sum) + ") isn't the profiler's total (" +
                       std::to_string(profiler_.total()) + ")";
            std::ostringstream text;
            profiler_.write(text);
            std::ofstream out(path, std::ios::binary);
            std::istringstream in(text.str());
            std::string line;
            bool added = false;
            char b[96];
            // The calls and interrupts open at the end, counted as far as they ran
            auto calls = calls_;
            for (const Frame &f : frames_)
                if (f.counted && f.callee != PENDING)
                    calls[key(f.site, f.callee)].cycles += level_ - f.start;
            auto ints = ints_;
            for (const IFrame &f : iframes_)
                if (f.handler != PENDING)
                    ints[key(f.vector, f.handler)].cycles += ilevel_[f.depth] - f.start;
            uint64_t in_ints = 0;
            for (const auto &e : ints)
                in_ints += e.second.cycles;
            while (std::getline(in, line))
            {
                if (line.compare(0, 2, "C ") == 0 || line.compare(0, 2, "X ") == 0)
                    continue; // (one stack's: this observer's below)
                if (line.compare(0, 10, "interrupt ") == 0)
                {
                    out << "interrupt " << in_ints << '\n';
                    continue;
                }
                if (!added && line.compare(0, 2, "I ") == 0)
                {
                    out << "split " << split_[PROGRAM] << ' ' << split_[OODOS] << ' ' << split_[INTERRUPTS] << ' '
                        << split_[OTHER] << ' ' << split_[IDLE] << '\n';
                    out << "process " << unsigned(id_) << '\n';
                    for (size_t i = 0; i < segs_.size(); ++i)
                    {
                        std::snprintf(b, sizeof b, "segment %zu %06X %u %u %u\n", i, unsigned(segs_[i].base),
                                      unsigned(segs_[i].msize), unsigned(segs_[i].foff), unsigned(segs_[i].fsize));
                        out << b;
                    }
                    std::snprintf(b, sizeof b, "stack %06X %u\n", unsigned(stack_lo_), unsigned(stack_hi_ - stack_lo_));
                    out << b;
                    added = true;
                }
                out << line << '\n';
            }
            for (const auto *edges : {&calls, &ints})
            {
                const std::map<uint64_t, Edge> sorted(edges->begin(), edges->end());
                for (const auto &e : sorted)
                {
                    std::snprintf(b, sizeof b, "%s %06X %06X %llu %llu\n", edges == &calls ? "C" : "X",
                                  unsigned(e.first >> 32), unsigned(e.first & 0xFFFFFFFF),
                                  (unsigned long long)e.second.count, (unsigned long long)e.second.cycles);
                    out << b;
                }
            }
            for (const auto &n : std::map<uint32_t, uint64_t>(notown_.begin(), notown_.end()))
            {
                std::snprintf(b, sizeof b, "N %06X %llu\n", unsigned(n.first), (unsigned long long)n.second);
                out << b;
            }
            out.close();
            return out ? "" : "can't write " + path;
        }

        uint64_t total() const { return profiler_.total(); }
        const uint64_t *split() const { return split_; }

    private:
        static constexpr uint32_t PENDING = 0xFFFFFFFF;
        static constexpr size_t RING = 16;
        static constexpr size_t BEFORE_PUSHES = 2; ///< an interrupt's cycles before its pushes (as the profiler's)
        struct Edge
        {
            uint64_t count{0}, cycles{0};
        };
        struct Frame ///< a call of the program's process
        {
            uint32_t site{0}, callee{PENDING};
            uint16_t s{0};
            int stack{0}; ///< which of its stacks (stack_of())
            uint64_t start{0};
            bool counted{false};
        };
        struct IFrame ///< an interrupt, to its RTI
        {
            uint32_t vector{0}, handler{PENDING};
            unsigned depth{0};
            uint64_t start{0};
        };
        static uint64_t key(uint32_t a, uint32_t b) { return uint64_t(a) << 32 | b; }

        /// The program's code: its segments, and its own stack (bank 0), where its block moves run their stubs
        bool in_program(uint32_t a) const
        {
            for (const auto &s : segs_)
                if (a >= s.base && a < s.base + s.msize)
                    return true;
            return a < 0x10000 && stack_of(uint16_t(a)) == 0;
        }
        /// The program's stack S is on: 0 its own, 1 its kernel stack, 2 neither (a switch's moment)
        int stack_of(uint16_t s) const
        {
            if (s >= stack_lo_ && s < stack_hi_)
                return 0;
            if (s >= kstack_lo_ && s < kstack_lo_ + K_KSTK_SIZE)
                return 1;
            return 2;
        }

        void charge(uint64_t n)
        {
            if (!n)
                return;
            pending_ += n;
            split_[whose_] += n;
            ilevel_[depth_] += n;
            if (target_entry_)
                return;
            if (whose_ == PROGRAM || whose_ == OODOS)
                level_ += n;
            else
                notown_[pc_] += n;
        }
        /// `n` of the current instruction's cycles back (an interrupt's entry takes them)
        void uncharge(uint64_t n)
        {
            pending_ -= n;
            split_[whose_] -= n;
            ilevel_[depth_] -= n;
            if (target_entry_)
                return;
            if (whose_ == PROGRAM || whose_ == OODOS)
                level_ -= n;
            else if ((notown_[pc_] -= n) == 0)
                notown_.erase(pc_);
        }

        void catch_up()
        {
            if (fresh_ || !read_)
                return;
            const uint64_t cycles = read_().cycles, stolen_now = bus_->stolen_cycles();
            if (cycles < last_cycle_)
                return;
            const uint64_t delta = cycles - last_cycle_, taken = stolen_now - last_stolen_;
            last_cycle_ = cycles;
            last_stolen_ = stolen_now;
            total_ += delta;
            split_[whose_] += taken;
            charge(delta >= taken ? delta - taken : 0);
        }

        void begin_instruction(uint32_t address, uint8_t opcode)
        {
            const CpuState st = read_ ? read_() : CpuState{};
            if (rti_ && depth_ > 0) // an interrupt ends at its RTI, on whatever stack (a switch's)
            {
                const IFrame f = iframes_.back();
                iframes_.pop_back();
                if (f.handler != PENDING)
                    ints_[key(f.vector, f.handler)].cycles += ilevel_[f.depth] - f.start;
                --depth_;
            }
            if (!iframes_.empty() && iframes_.back().handler == PENDING)
            {
                iframes_.back().handler = address;
                ++ints_[key(iframes_.back().vector, address)].count;
            }
            whose_ = depth_ ? INTERRUPTS
                     : cur_ == 0 ? IDLE
                     : cur_ != record_ ? OTHER
                     : in_program(address) ? PROGRAM
                                           : OODOS;
            if (whose_ == PROGRAM || whose_ == OODOS)
                calls(address, opcode, st.s);
            target_entry_ = false;
            pc_ = address;
            pending_ = 0;
            ring_n_ = 0;
            rti_ = opcode == 0x40;
            soft_vector_ = opcode == 0x00 || opcode == 0x02;
        }

        /// The program's calls: its returns by S on the stack the call was made on, a call made, a callee found. The
        /// callee is the next instruction its process runs, unless an interrupt took the CPU first (oocc#278): then it
        /// is the one at the address the interrupt pushed, whatever OODOS runs for the process before it (a switch
        /// back to it, on neither of its stacks).
        void calls(uint32_t address, uint8_t opcode, uint16_t s)
        {
            const int stack = stack_of(s);
            for (;;)
            {
                size_t i = frames_.size();
                while (i > 0 && frames_[i - 1].stack != stack)
                    --i;
                if (i == 0 || frames_[i - 1].s >= s)
                    break;
                while (frames_.size() >= i) // it returned: it, and any left above it, end
                    close_top();
            }
            if (call_pending_ && (call_to_ == PENDING || address == call_to_))
            {
                call_pending_ = false;
                call_to_ = PENDING;
                if (s < call_s_)
                {
                    Frame f;
                    f.site = call_site_;
                    f.s = s;
                    f.stack = stack;
                    f.start = level_;
                    frames_.push_back(f);
                }
            }
            if (!frames_.empty() && frames_.back().callee == PENDING)
            {
                Frame &f = frames_.back();
                f.callee = address;
                ++calls_[key(f.site, address)].count;
                unsigned &open = active_[address];
                f.counted = open == 0; // a recursion's cycles are its outermost call's
                ++open;
            }
            if (opcode == 0x20 || opcode == 0x22 || opcode == 0xFC || opcode == 0x00 || opcode == 0x02)
            {
                call_pending_ = true;
                call_site_ = address;
                call_s_ = s;
            }
        }

        void close_top()
        {
            const Frame f = frames_.back();
            frames_.pop_back();
            if (f.callee == PENDING)
                return;
            if (f.counted)
                calls_[key(f.site, f.callee)].cycles += level_ - f.start;
            const auto it = active_.find(f.callee);
            if (it != active_.end() && --it->second == 0)
                active_.erase(it);
        }

        void begin_vector(uint32_t address)
        {
            if (!target_entry_ && soft_vector_)
            {
                soft_vector_ = false; // a BRK's or COP's own
                return;
            }
            if ((address & 0xFFFF) == 0xFFFC)
                return; // a reset: oodosrun never makes one while it profiles
            // A call made, its callee not yet run: the callee is where this interrupt returns, the address it pushed
            // (PBR, PCH, PCL, then P; no PBR in emulation), not what OODOS runs for the process until then (oocc#278)
            size_t pushes = 0;
            while (pushes < std::min(ring_n_, RING) && ring_[(ring_n_ - 1 - pushes) % RING].write)
                ++pushes;
            auto pushed = [&](size_t i) { return uint32_t(ring_[(ring_n_ - 1 - i) % RING].data); };
            if (call_pending_ && call_to_ == PENDING && pushes >= 3)
                call_to_ = (pushes >= 4 ? pushed(3) << 16 : 0) | pushed(2) << 8 | pushed(1);
            // The entry's cycles before this one (its pushes and the two before them), from the instruction's
            const size_t seen = std::min(ring_n_, RING);
            const size_t k = std::min(seen, pushes + BEFORE_PUSHES);
            uint64_t moved = 0;
            for (size_t i = 0; i < k; ++i)
                moved += ring_[(ring_n_ - 1 - i) % RING].cycles;
            moved = std::min(moved, pending_);
            uncharge(moved);
            ring_n_ = 0;
            ++depth_;
            if (ilevel_.size() <= depth_)
                ilevel_.resize(depth_ + 1, 0);
            iframes_.push_back({address, PENDING, depth_, ilevel_[depth_]});
            target_entry_ = true;
            whose_ = INTERRUPTS;
            pending_ = 0;
            charge(moved);
        }

        ooe::test_api::Rig &rig_;
        const uint32_t k_cur_;
        const uint16_t record_;
        const uint8_t id_;
        std::vector<Program::Segment> segs_;
        uint32_t stack_lo_{0}, stack_hi_{0}, kstack_lo_{0};

        ooe::emu::CycleProfiler profiler_;
        const ooe::emu::Decoder *bus_{nullptr};
        ReadCpu read_;
        bool fresh_{true};
        uint64_t last_cycle_{0}, last_stolen_{0}, total_{0};
        uint16_t cur_{0}; ///< PC_CUR, as its writes left it
        uint64_t split_[WHOSE]{};

        bool target_entry_{true}; ///< an interrupt's entry, not an instruction
        Whose whose_{INTERRUPTS}; ///< the current instruction's (or entry's)
        uint32_t pc_{0};
        uint64_t pending_{0}; ///< its cycles so far
        bool rti_{false}, soft_vector_{false}, vectoring_{false};
        struct Cycle
        {
            uint32_t cycles{0};
            bool write{false};
            uint8_t data{0}; ///< a write's, for an interrupt's pushes
        };
        Cycle ring_[RING]{};
        size_t ring_n_{0};

        unsigned depth_{0};
        std::vector<uint64_t> ilevel_{0}; ///< cycles at each interrupt depth
        std::vector<IFrame> iframes_;
        std::unordered_map<uint64_t, Edge> ints_;

        uint64_t level_{0}; ///< the program's process's own cycles (its code's and OODOS's for it)
        std::vector<Frame> frames_;
        std::unordered_map<uint64_t, Edge> calls_;
        std::unordered_map<uint32_t, unsigned> active_;
        bool call_pending_{false};
        uint32_t call_site_{0};
        uint16_t call_s_{0};
        uint32_t call_to_{PENDING}; ///< the pending call's callee, if an interrupt came first: the address it pushed

        std::unordered_map<uint32_t, uint64_t> notown_; ///< the N lines
    };
} // namespace oodos_profile
