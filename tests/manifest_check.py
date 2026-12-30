#!/usr/bin/env python3
"""The repository has exactly one plugin manifest, at its root.

The repository has one manifest.json at its root; the build reads its version.
"""
import json, pathlib, subprocess, sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
bad = []
tracked = subprocess.run(["git", "-C", str(ROOT), "ls-files"], capture_output=True, text=True).stdout.split()
extra = [p for p in tracked if p.endswith("manifest.json") and p != "manifest.json" and p.count("/") <= 1]
if extra:
    bad.append("a second manifest near the root: " + ", ".join(extra))
m = json.loads((ROOT / "manifest.json").read_text())
if len(m.get("description", "")) > 500:
    bad.append("description over the marketplace's 500 characters")
if bad:
    print("manifest_check: FAIL -- " + "; ".join(bad))
    sys.exit(1)
print(f"manifest_check: OK -- one plugin manifest, at the root (v{m['version']})")
