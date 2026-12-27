#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
#
# Makes supertux.zip, the game's data in one file: the files of SuperTux
# 0.1.3 as they are, stored without compression, so that the badge reads
# them in place. The same input gives the same bytes.
#   tools/make-pack.py <supertux-0.1.3 folder> <supertux.zip>
import pathlib
import sys
import zipfile

source, out = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2])
data = source / "data"
files = [(p.relative_to(data).as_posix(), p) for p in data.rglob("*") if p.is_file()]
# The makefiles of the source archive are no data.
files = [(n, p) for n, p in files if not pathlib.PurePosixPath(n).name.startswith("Makefile")]
files += [(n, source / n) for n in ("COPYING", "AUTHORS")]
if not (data / "supertux.strf").is_file():
    sys.exit(f"{source} is not the folder of SuperTux 0.1.3")
with zipfile.ZipFile(out, "w", zipfile.ZIP_STORED) as z:
    for name, path in sorted(files):
        z.writestr(zipfile.ZipInfo(name, (2005, 7, 9, 0, 0, 0)), path.read_bytes())
print(f"{out}: {len(files)} files, {out.stat().st_size} bytes")
