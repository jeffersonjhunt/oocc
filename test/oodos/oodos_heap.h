/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/**
 * @file oodos_heap.h
 * @brief oodosrun's -m (oocc issue 61): the most of the page allocator's memory a program held from MEM_ALLOC, read
 *        from outside, so that the run is the same measured or not.
 *
 * OODOS gives a program's MEM_ALLOC a run of pages owned by its ID and marked MF_PROG (memgrp.s), in the page
 * allocator's table (mem.s's m_runs, m_n runs, sorted by start: oodos_profile.h's RUN_ layout). What the program holds
 * from MEM_ALLOC is the sum of those runs' pages, as MEM_INFO's bpages counts it (mem.s's mem_held). HeapMeter watches
 * the bus: a write to the table or its count marks it changed, and at the next opcode fetched from the program's own
 * code (its segments: its runs without MF_PROG as it starts) the table is read (Decoder::peek_long, which no cycle
 * sees) and the program's runs summed. Only mem.s changes the table, and it never calls a program's code, so by then
 * the table is whole again; between two of the program's calls its runs can't change. It only reads: the machine runs
 * the same cycles with it as without.
 *
 * Another observer (oodosrun's -p profiler) may be given: it gets every call first, as if it were on its own.
 */
#pragma once

#include "decoder.h"
#include "oodos_profile.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace oodos_heap
{
    constexpr uint8_t MF_PROG = 0x04;  ///< kernel.inc: the run is the memory group's (MEM_ALLOC's)
    constexpr uint32_t RUN_START = 0;  ///< kernel.inc: the run's first page,
    constexpr uint32_t RUN_COUNT = 2;  ///<   its pages,
    constexpr uint32_t RUN_OWNER = 4;  ///<   its owner,
    constexpr uint32_t RUN_FLAGS = 5;  ///<   and the MF_ flags it was allocated with

    class HeapMeter : public ooe::emu::MachineObserver
    {
    public:
        /// The program with ID `id`; `m_n` and `m_runs` the labels of the table's count and its first run, `m_end`
        /// the first address after the table (BOOT.lbl's next label above m_runs); `inner` another observer, or null.
        HeapMeter(uint32_t m_n, uint32_t m_runs, uint32_t m_end, uint8_t id, ooe::emu::MachineObserver *inner)
            : m_n_(m_n), m_runs_(m_runs), m_end_(m_end), id_(id), inner_(inner)
        {
        }

        void attach(const ooe::emu::Decoder &bus, const std::string &cpu, ReadCpu read) override
        {
            if (inner_)
                inner_->attach(bus, cpu, read);
            bus_ = &bus;
            code_.clear();
            each_run([&](uint32_t start, uint32_t pages, bool prog) {
                if (!prog)
                    code_.push_back({start << 8, (start + pages) << 8});
            });
            measure(); // what the program held as it started
        }

        void detach() override
        {
            if (inner_)
                inner_->detach();
            if (bus_ && changed_)
                measure();
            bus_ = nullptr;
        }

        void on_cycle(const ooe::emu::BusCycle &c) override
        {
            if (inner_)
                inner_->on_cycle(c);
            if (c.dma || c.master || !bus_)
                return;
            const uint32_t a = uint32_t(c.bank) << 16 | c.addr;
            if (c.write)
            {
                if (a >= m_n_ && a < m_end_)
                    changed_ = true;
            }
            else if (changed_ && c.sync && own(a))
                measure();
        }

        unsigned pages() const { return pages_; }   ///< the most pages held at once
        unsigned blocks() const { return blocks_; } ///< the most blocks (runs) held at once

    private:
        /// Whether an address is in the program's segments
        bool own(uint32_t a) const
        {
            for (const auto &r : code_)
                if (a >= r.first && a < r.second)
                    return true;
            return false;
        }

        /// `f(start page, pages, MF_PROG)` for each of the program's runs in the table
        template <class F> void each_run(F f) const
        {
            auto peek16 = [&](uint32_t a) { return uint32_t(bus_->peek_long(a) | bus_->peek_long(a + 1) << 8); };
            const uint32_t n = peek16(m_n_);
            for (uint32_t i = 0; i < n && m_runs_ + (i + 1) * oodos_profile::RUN_SIZE <= m_end_; ++i)
            {
                const uint32_t e = m_runs_ + i * oodos_profile::RUN_SIZE;
                if (bus_->peek_long(e + RUN_OWNER) == id_)
                    f(peek16(e + RUN_START), peek16(e + RUN_COUNT), (bus_->peek_long(e + RUN_FLAGS) & MF_PROG) != 0);
            }
        }

        void measure()
        {
            changed_ = false;
            unsigned pages = 0, blocks = 0;
            each_run([&](uint32_t, uint32_t n, bool prog) {
                if (prog)
                    pages += n, ++blocks;
            });
            pages_ = std::max(pages, pages_);
            blocks_ = std::max(blocks, blocks_);
        }

        uint32_t m_n_, m_runs_, m_end_;
        uint8_t id_;
        ooe::emu::MachineObserver *inner_;
        const ooe::emu::Decoder *bus_{nullptr};
        std::vector<std::pair<uint32_t, uint32_t>> code_; ///< the program's segments' runs: [start, end) addresses
        bool changed_{false};
        unsigned pages_{0}, blocks_{0};
    };
} // namespace oodos_heap
