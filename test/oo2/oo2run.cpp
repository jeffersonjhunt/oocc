/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/**
 * @file oo2run.cpp
 * @brief oocc C2: run an image on the emulated OO-2 as its ROM monitor runs a program (plans/c2-oo2.md), for
 *        tests of oo2-medium.lib: the kit is booted to the monitor's prompt, IMAGE is written at $010000, "10000 C" is
 *        typed, and what the image prints on COM1 is written to stdout, CR LF as LF, until the monitor's prompt is
 *        back (the monitor's own echo, and its line for the address, left out). Exit 0 if it came back within the time given, 1 if not, 2 for a bad kit or image.
 *
 *   oo2run KIT IMAGE [SECONDS [KEYS]]   SECONDS of the machine's time, 10 by default; KEYS typed on COM1 once
 *                                       the image runs, "\r" in them as Return
 */

#include "ooe/test_api.h"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

using namespace ooe::test_api;

int main(int argc, char **argv)
{
    if (argc < 3)
    {
        std::fprintf(stderr, "usage: oo2run KIT IMAGE [SECONDS [KEYS]]\n");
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
        std::fprintf(stderr, "oo2run: the monitor's prompt didn't come back in %d seconds\n", secs);
    return back ? 0 : 1;
}
