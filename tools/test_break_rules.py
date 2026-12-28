#!/usr/bin/env python3
"""The rules break_rules.py finds in a line, and the list it keeps between runs."""
import unittest

import break_rules


class Rules(unittest.TestCase):
    def breaks(self, line):
        return list(break_rules.breaks(line, True))

    def test_what_a_line_can_be_broken_into(self):
        self.assertEqual(self.breaks("    markDirty();"), [""])
        self.assertEqual(self.breaks("    if (a && b) return;"),
                         ["", "    if (a) return;"])
        self.assertEqual(self.breaks("    if (n < cap) grow();"),
                         ["", "    if (n <= cap) grow();"])
        for quiet in ("    // markDirty();", "    const int n = 4;", "#include <x>", "}",
                      "static_assert(a < b);", "    for (int i = 0; i < n; ++i)"):
            self.assertEqual(self.breaks(quiet), [], quiet)


class NewLines(unittest.TestCase):
    def test_a_moved_line_or_a_new_comment_is_not_a_new_rule(self):
        diff = "\n".join([
            "--- a/src/a.h", "+++ b/src/a.h",
            "@@ -3,2 +2,0 @@", "-    if (a) go();", "-    stay();",
            "@@ -9 +7 @@", "-    n = 1;   // once", "+    n = 1;",
            "--- /dev/null", "+++ b/src/b.h",
            "@@ -0,0 +1,3 @@", "+if (a) go();", "+if (b) go();", "+if (a) go();",
        ])
        self.assertEqual(break_rules.new_lines(diff), {"src/b.h": {1, 2}})


class Todo(unittest.TestCase):
    def test_the_list_reads_back_what_it_wrote(self):
        still_open = {("src/a.cpp", "p->go();", ""), ("src/a.h", "return a < b;", "return a <= b;")}
        settled = {("src/b.cpp", "if (x || y) return;", "if (x) return;")}
        text = break_rules.write_todo(still_open, settled, "abc123")
        self.assertEqual(break_rules.read_todo(text), (still_open, settled))
        self.assertEqual(break_rules.CHECKED.search(text).group(1), "abc123")
        self.assertEqual(break_rules.read_todo(""), (set(), set()))


if __name__ == "__main__":
    unittest.main()
