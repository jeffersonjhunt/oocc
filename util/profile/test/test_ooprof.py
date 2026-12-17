# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
"""util/profile's tests: python3 -I util/profile/test/test_ooprof.py

The saved run is t.c (beside this file), compiled with `cc65 -g -O`, assembled with `ca65 -g` and linked for run816
with ld65's --dbgfile, -Ln and -m (t.dbg, t.lbl, t.map; the tree's own paths made relative), its profile t.prof
written by ooe-6502's CycleProfiler (ooe-6502 issue 33) on a run816 built against it, and its output t.out. The
tests copy it to a scratch folder to change a file.
"""

import contextlib
import io
import json
import os
import shutil
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.dont_write_bytecode = True  # nothing left in the tree
sys.path.insert(0, os.path.dirname(HERE))
import ooprof  # noqa: E402

RUN = os.path.join(HERE, "t")
FILES = ("t.c", "t.s", "t.dbg", "t.lbl", "t.map", "t.prof", "t.out")


def call(*argv):
    """ooprof's main(argv): its exit status, standard output and standard error."""
    out, err = io.StringIO(), io.StringIO()
    with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
        status = ooprof.main(list(argv))
    return status, out.getvalue(), err.getvalue()


def profile_lines(path):
    with open(path) as f:
        return f.read().split("\n")


class Scratch:
    """The saved run copied to a scratch folder, as `name`.*."""

    def __init__(self, name="t"):
        self.dir = tempfile.mkdtemp(prefix="ooprof_")
        self.stem = os.path.join(self.dir, name)
        for f in FILES:
            shutil.copy(os.path.join(HERE, f), os.path.join(self.dir, name + f[1:]))
        # The .dbg names its sources by their names at the link: t.c and t.s, found beside it.
        if name != "t":
            for f in ("t.c", "t.s"):
                shutil.copy(os.path.join(HERE, f), os.path.join(self.dir, f))

    def edit(self, ext, change):
        path = self.stem + ext
        lines = profile_lines(path)
        with open(path, "w") as f:
            f.write("\n".join(change(lines)))

    def close(self):
        shutil.rmtree(self.dir, ignore_errors=True)


def header(lines, kind):
    return int(next(l for l in lines if l.startswith(kind + " ")).split()[1])


class Report(unittest.TestCase):
    def test_the_functions_add_up_to_the_profile_s_total_exactly(self):
        status, out, _ = call("report", RUN, "--all", "--json")
        self.assertEqual(status, 0)
        r = json.loads(out)
        self.assertEqual(r["kind"], "report")
        self.assertEqual(r["version"], ooprof.JSON_VERSION)
        lines = profile_lines(RUN + ".prof")
        total = header(lines, "total")
        own = sum(int(l.split()[4]) for l in lines if l.startswith("I "))
        self.assertEqual(r["total"], total)
        self.assertEqual(r["functions_shown"], r["functions_all"])
        self.assertEqual(sum(f["cycles"] for f in r["functions"]), own)
        self.assertEqual(sum(f["cycles"] for f in r["functions"]) + r["entry"] + r["dma"], total)

    def test_the_text_report_s_total_line_is_the_profile_s(self):
        status, out, _ = call("report", RUN)
        self.assertEqual(status, 0)
        total = header(profile_lines(RUN + ".prof"), "total")
        self.assertIn("{:,}".format(total) + " 100.0%  the total", out)
        self.assertIn("t.c:11  s += triple (i);", out)  # a C line, with its text
        self.assertIn("jsl f:_triple", out)            # and its generated assembly

    def test_a_runtime_helper_with_no_symbol_is_its_own_not_the_label_before_it(self):
        # rt816.s's udiv32, the divide n816_udiv32 and n816_umod32 share, has no exported name and follows
        # n816_mul32: it is listed as code with no symbol, and n816_mul32 has only its own bytes and cycles.
        status, out, _ = call("report", RUN, "--all", "--json")
        f = {x["name"]: x for x in json.loads(out)["functions"]}
        helper = f["(no symbol) $020F68 in rt816.o"]
        self.assertFalse(helper["symbol"])
        self.assertEqual(helper["calls"], 2)
        self.assertEqual(f["n816_mul32"]["bytes"], 0x020F68 - 0x020F3C)
        mul32 = sum(int(l.split()[4]) for l in profile_lines(RUN + ".prof")
                    if l.startswith("I ") and 0x020F3C <= int(l.split()[1], 16) < 0x020F68)
        self.assertEqual(f["n816_mul32"]["cycles"], mul32)

    def test_code_with_no_symbol_is_listed_as_such_and_nothing_is_dropped(self):
        s = Scratch()
        try:
            def add(lines):  # 100 cycles at an address no file knows
                total = header(lines, "total")
                lines = [("total %d" % (total + 100)) if l.startswith("total ") else l for l in lines]
                return lines[:-1] + ["I 7F1234 EA 50 100", ""]
            s.edit(".prof", add)
            status, out, _ = call("report", s.stem, "--all", "--json")
            self.assertEqual(status, 0)
            r = json.loads(out)
            f = {x["name"]: x for x in r["functions"]}
            self.assertEqual(f["(no symbol) bank $7F"]["cycles"], 100)
            self.assertEqual(sum(x["cycles"] for x in r["functions"]) + r["entry"] + r["dma"], r["total"])
        finally:
            s.close()

    def test_a_profile_that_doesn_t_add_up_is_refused(self):
        s = Scratch()
        try:
            s.edit(".prof", lambda lines: [("total %d" % (header(lines, "total") + 1)) if l.startswith("total ")
                                           else l for l in lines])
            status, _, err = call("report", s.stem)
            self.assertEqual(status, 1)
            self.assertIn("don't add up", err)
        finally:
            s.close()

    def test_another_profile_version_is_refused(self):
        s = Scratch()
        try:
            s.edit(".prof", lambda lines: ["ooe-profile 2"] + lines[1:])
            status, _, err = call("report", s.stem)
            self.assertEqual(status, 1)
            self.assertIn("version 2", err)
        finally:
            s.close()


class Size(unittest.TestCase):
    def test_bytes_by_function_and_line_with_no_run(self):
        s = Scratch()
        try:
            os.remove(s.stem + ".prof")
            status, out, _ = call("size", s.stem, "--all", "--json")
            self.assertEqual(status, 0)
            r = json.loads(out)
            self.assertEqual(r["kind"], "size")
            self.assertEqual(r["version"], ooprof.JSON_VERSION)
            f = {x["name"]: x for x in r["functions"]}
            self.assertEqual(f["triple"]["bytes"], 12)  # its scope's size in t.dbg
            self.assertEqual(f["triple"]["file"], "t.c")
            self.assertTrue(any(x["file"] == "t.c" and x["line"] == 11 for x in r["lines"]))
        finally:
            s.close()


class Diff(unittest.TestCase):
    def setUp(self):
        self.a, self.b = Scratch("a"), Scratch("b")

    def tearDown(self):
        self.a.close()
        self.b.close()

    def faster(self, lines):  # b: triple's first instruction 50 cycles cheaper
        out = []
        for l in lines:
            f = l.split()
            if l.startswith("total "):
                l = "total %d" % (int(f[1]) - 50)
            elif f[:2] == ["I", "010070"]:
                l = "I 010070 %s %s %d" % (f[2], f[3], int(f[4]) - 50)
            out.append(l)
        return out

    def test_the_same_output_compares_cycles_and_bytes(self):
        self.b.edit(".prof", self.faster)
        status, out, _ = call("diff", self.a.stem, self.b.stem, "--json")
        self.assertEqual(status, 0)
        r = json.loads(out)
        self.assertEqual(r["version"], ooprof.JSON_VERSION)
        self.assertTrue(r["same_output"])
        self.assertEqual(r["cycles_change"], -50)
        self.assertEqual(r["image_change"], 0)
        f = {x["name"]: x for x in r["functions"]}
        self.assertEqual(f["triple"]["cycles_change"], -50)
        self.assertEqual(r["functions_changed"], 1)

    def waited(self, lines):  # b: 300 cycles more of run816's host waits, in triple's first instruction
        out = []
        for l in lines:
            f = l.split()
            if l.startswith("total "):
                l = "total %d" % (int(f[1]) + 300)
            elif l.startswith("irqoff "):
                l += "\nhostwait 300 1"
            elif f[:2] == ["I", "010070"]:
                l = "I 010070 %s %s %d" % (f[2], f[3], int(f[4]) + 300)
            out.append(l)
        return out + ["W 010070 300"]

    def test_the_host_waits_are_left_out(self):
        self.b.edit(".prof", self.waited)
        status, out, _ = call("report", self.b.stem, "--json", "--all")
        self.assertEqual(status, 0)
        r = json.loads(out)
        self.assertEqual(r["hostwait"], {"cycles": 300, "requests": 1})
        self.assertEqual(r["instructions"] + r["entry"] + r["dma"], r["total"])
        status, out, _ = call("diff", self.a.stem, self.b.stem, "--json")
        self.assertEqual(status, 0)
        r = json.loads(out)
        self.assertEqual((r["cycles_change"], r["functions_changed"]), (0, 0))
        self.assertEqual((r["hostwait_a"], r["hostwait_b"]), (0, 300))

    def test_different_output_is_an_error_whatever_the_cycles_say(self):
        self.b.edit(".prof", self.faster)
        with open(self.b.stem + ".out", "w") as f:
            f.write("6\n")
        status, _, err = call("diff", self.a.stem, self.b.stem)
        self.assertEqual(status, 2)
        self.assertIn("the outputs differ", err)

    def test_a_run_with_no_output_can_t_be_compared(self):
        os.remove(self.b.stem + ".out")
        status, _, err = call("diff", self.a.stem, self.b.stem)
        self.assertEqual(status, 1)
        self.assertIn("no output", err)


class HotSequences(unittest.TestCase):
    def test_sequences_are_ranked_by_their_cycles(self):
        status, out, _ = call("hot-sequences", RUN, "--json", "--all")
        self.assertEqual(status, 0)
        r = json.loads(out)
        self.assertEqual(r["version"], ooprof.JSON_VERSION)
        seqs = r["sequences"]
        self.assertTrue(seqs)
        self.assertTrue(all(2 <= x["length"] <= 6 for x in seqs))
        self.assertEqual([x["cycles"] for x in seqs], sorted((x["cycles"] for x in seqs), reverse=True))
        # triple's whole body ran 50 times as one straight line
        body = ["pha", "ldy #$0003", "sty r0", "jsl f:n816_mul16", "ply", "rtl"]
        top = next(x for x in seqs if x["instructions"] == body)
        self.assertEqual(top["executions"], 50)


if __name__ == "__main__":
    unittest.main(verbosity=2)
