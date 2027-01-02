"""What a run of the packaged game asked for and did not find, though it is on this PC: each line is something the owner plays without.
Plain Python:  python Tools/Package/check_missing.py Saved/Logs/pkg_NAME.log ...     (1 Jan 2027: the lake's water, the lamps' glow, the oil
smoke and the colours of the bomb's wires were missing from every packaged game, and no picture check had caught it)."""
import os, re, sys

CONTENT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Content")
bad = {}
for log in sys.argv[1:]:
    for l in open(log, encoding="utf-8", errors="replace"):
        m = re.search(r"SkipPackage: (/Game/\S+)", l)
        if m and os.path.exists(os.path.join(CONTENT, *m.group(1)[6:].split("/")) + ".uasset"):
            bad.setdefault(m.group(1), set()).add(os.path.basename(log))
for k, v in sorted(bad.items()): print("MISSING", k, "(%s)" % ", ".join(sorted(v)))
print("PACKAGE CONTENT %s" % ("FAIL: %d missing" % len(bad) if bad else "PASS"))
sys.exit(1 if bad else 0)
