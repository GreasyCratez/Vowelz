"""Compiles tests/probe.cpp (or the file named) to build/<name>.exe."""
import os
import subprocess
import sys
from pathlib import Path

root = Path(__file__).resolve().parents[1]
sdk = root.parents[1]
sys.path.insert(0, str(sdk / "tools"))
from build import find_zig  # noqa: E402

src = sys.argv[1] if len(sys.argv) > 1 else "tests/probe.cpp"
out = root / "build" / (Path(src).stem + (".exe" if os.name == "nt" else ""))
out.parent.mkdir(exist_ok=True)
sys.exit(subprocess.run(find_zig() + ["c++", "-std=c++17", "-O2", "-Wall", "-Wextra", "-I" + str(sdk / "framework"),
                                      "-o", str(out), str(root / src)] + sys.argv[2:]).returncode)
