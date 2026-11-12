"""Compare two PlatformIO verbose logs after normalising tempfile names, project paths and timings.

Usage: python -I compare_logs.py <logA> <logB> <projA> <projB>
"""
import re
import sys

A, B, PA, PB = sys.argv[1:5]


def load(p, proj):
    out = []
    for l in open(p, encoding="utf-8", errors="replace"):
        l = l.rstrip("\r\n")
        l = l.replace(proj, "<PROJ>").replace(proj.replace("\\", "/"), "<PROJ>")
        l = re.sub(r"tmp[a-z0-9_]{8}\.tmp", "tmpXXXXXXXX.tmp", l)
        l = re.sub(r"Took [0-9.]+ seconds", "Took N seconds", l)
        out.append(l)
    return out


a, b = load(A, PA), load(B, PB)
# compare as multisets of lines too (parallel build may reorder)
sa, sb = sorted(a), sorted(b)
print("lines A=%d B=%d, identical in order: %s, identical as sorted multiset: %s" % (len(a), len(b), a == b, sa == sb))
onlya = [x for x in set(a) - set(b)]
onlyb = [x for x in set(b) - set(a)]
print("distinct lines only in A: %d, only in B: %d" % (len(onlya), len(onlyb)))
for x in onlya[:10]:
    print("  A> " + (x if len(x) < 300 else x[:300] + "..."))
for x in onlyb[:10]:
    print("  B> " + (x if len(x) < 300 else x[:300] + "..."))
