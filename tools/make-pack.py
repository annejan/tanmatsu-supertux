#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
#
# Makes supertux.zip, the game's data in one file, stored without compression,
# so that the badge reads it in place: the files of SuperTux 0.1.3 as they
# are, with the sounds and the tune of data/ in place of those that have no
# licence (data/README.md). The same input gives the same bytes.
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
ours = pathlib.Path(__file__).resolve().parent.parent / "data"
instead = {p.relative_to(ours).as_posix(): p for folder in ("music", "sounds") for p in (ours / folder).iterdir()}
unknown = set(instead) - {n for n, _ in files}
if unknown:
    sys.exit(f"Not in the release: {sorted(unknown)}")
# The faster SALCON has the same samples. Without it the engine plays the
# normal tune on when the time runs out.
files = [(n, instead.get(n, p)) for n, p in files if n != "music/SALCON-fast.MOD"]
if not (data / "supertux.strf").is_file():
    sys.exit(f"{source} is not the folder of SuperTux 0.1.3")
with zipfile.ZipFile(out, "w", zipfile.ZIP_STORED) as z:
    for name, path in sorted(files):
        z.writestr(zipfile.ZipInfo(name, (2005, 7, 9, 0, 0, 0)), path.read_bytes())
print(f"{out}: {len(files)} files, {len(instead)} of them from data/, {out.stat().st_size} bytes")
