/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/**
 * @file oo2run.cpp
 * @brief oocc C2: run an image on the emulated OO-2 as its ROM monitor runs a program (plans/c2-oo2.md), for
 *        tests of oo2-medium.lib: the kit is booted to the monitor's prompt, IMAGE is written at $010000, "10000 C" is
 *        typed, and what the image prints on COM1 is written to stdout, CR LF as LF, until the monitor's prompt is
 *        back (the monitor's own echo, and its line for the address, left out). Exit 0 if it came back within the time given, 1 if not, 2 for a bad kit or image.
 *
 *   oo2run [OPTION...] KIT IMAGE [SECONDS [KEYS]]
 *                                       SECONDS of the machine's time, 10 by default; KEYS typed on COM1 once
 *                                       the image runs, "\r" in them as Return
 *
 * Options, before KIT (oocc#159, for test/oo2/s1.sh's trial, which oodos's own harness ran before):
 *   --zero ADDR:LEN                     LEN bytes of physical memory from ADDR cleared before the image is written
 *   --dump ADDR:LEN:FILE                LEN bytes from ADDR written to FILE once the prompt is back (not if not)
 * ADDR and LEN are numbers as strtoul reads them with base 0 (0x for hex). Each may be given more than once.
 */

#include "ooe/test_api.h"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

using namespace ooe::test_api;

namespace
{
    struct Area
    {
        uint32_t addr, len;
        std::string file;
    };

    /// ADDR:LEN, or ADDR:LEN:FILE with a file: false if it isn't
    bool area_of(const std::string &arg, bool with_file, Area &a)
    {
        const size_t c1 = arg.find(':');
        const size_t c2 = c1 == std::string::npos ? c1 : arg.find(':', c1 + 1);
        if (c1 == std::string::npos || (with_file != (c2 != std::string::npos)))
            return false;
        char *end;
        const std::string as = arg.substr(0, c1), ls = arg.substr(c1 + 1, c2 == std::string::npos ? c2 : c2 - c1 - 1);
        a.addr = uint32_t(std::strtoul(as.c_str(), &end, 0));
        if (as.empty() || *end)
            return false;
        a.len = uint32_t(std::strtoul(ls.c_str(), &end, 0));
        if (ls.empty() || *end || a.len == 0 || a.addr + uint64_t(a.len) > 0x1000000)
            return false;
        if (with_file)
            a.file = arg.substr(c2 + 1);
        return !with_file || !a.file.empty();
    }
} // namespace

int main(int argc, char **argv)
{
    std::vector<Area> zero, dump;
    while (argc > 1 && std::string(argv[1]).rfind("--", 0) == 0)
    {
        const std::string opt = argv[1];
        Area a;
        if (argc < 3 || (opt != "--zero" && opt != "--dump") || !area_of(argv[2], opt == "--dump", a))
        {
            std::fprintf(stderr, "oo2run: bad option %s %s\n", opt.c_str(), argc < 3 ? "" : argv[2]);
            return 2;
        }
        (opt == "--zero" ? zero : dump).push_back(a);
        argv += 2;
        argc -= 2;
    }
    if (argc < 3)
    {
        std::fprintf(stderr, "usage: oo2run [--zero ADDR:LEN]... [--dump ADDR:LEN:FILE]... KIT IMAGE [SECONDS [KEYS]]\n");
        return 2;
    }
    const int secs = argc > 3 ? std::atoi(argv[3]) : 10;
    std::ifstream in(argv[2], std::ios::binary);
    const std::vector<uint8_t> img((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    if (img.empty() || img.size() > 0x30000)
    {
        std::fprintf(stderr, "oo2run: %s: no image, or more than banks 1-3\n", argv[2]);
        return 2;
    }
    Rig rig;
    if (!rig.load_kit(argv[1]) || !rig.wait_for("? for its commands\r\n*", seconds(10)))
    {
        std::fprintf(stderr, "oo2run: the kit didn't boot to the monitor: %s\n", rig.error().c_str());
        return 2;
    }
    rig.take_output();
    for (const Area &a : zero)
        rig.write_physical(a.addr, std::vector<uint8_t>(a.len, 0));
    rig.write_physical(0x010000, img);
    rig.type("10000 C\r");
    if (argc > 4)
    {
        // Once the monitor has its line and the image runs: the keys wait in the ROM's queue for its reads
        rig.run_for(ms(100));
        std::string keys;
        for (const char *k = argv[4]; *k; k++)
            if (k[0] == '\\' && k[1] == 'r')
                keys += '\r', k++;
            else
                keys += *k;
        rig.type(keys);
    }
    std::string out;
    bool back = false;
    for (int t = 0; t < secs * 10 && !back; t++)
    {
        rig.run_for(ms(100));
        out += rig.take_output();
        const auto c = out.find("10000 C");
        back = c != std::string::npos && out.find("\r\n*", c + 7) != std::string::npos;
    }
    // What the image printed: after the command's echo and its line end, and the monitor's own line for the address
    // typed ("010000: 5C", the byte there), up to the prompt's line end
    std::string text;
    const auto c = out.find("10000 C");
    if (c != std::string::npos)
    {
        size_t from = out.find("\r\n", c);
        from = from == std::string::npos ? out.size() : from + 2;
        if (out.compare(from, 8, "010000: ") == 0)
        {
            const size_t e = out.find("\r\n", from);
            from = e == std::string::npos ? out.size() : e + 2;
        }
        const size_t to = back ? out.rfind("\r\n*") : out.size();
        if (to > from)
            text = out.substr(from, to - from);
    }
    std::string lf;
    for (size_t i = 0; i < text.size(); i++)
        if (!(text[i] == '\r' && i + 1 < text.size() && text[i + 1] == '\n'))
            lf += text[i];
    std::fwrite(lf.data(), 1, lf.size(), stdout);
    if (!back)
    {
        std::fprintf(stderr, "oo2run: the monitor's prompt didn't come back in %d seconds\n", secs);
        return 1;
    }
    for (const Area &a : dump)
    {
        const std::vector<uint8_t> bytes = rig.read_physical(a.addr, a.len);
        std::ofstream o(a.file, std::ios::binary);
        o.write(reinterpret_cast<const char *>(bytes.data()), std::streamsize(bytes.size()));
        if (!o)
        {
            std::fprintf(stderr, "oo2run: can't write %s\n", a.file.c_str());
            return 2;
        }
    }
    return 0;
}
