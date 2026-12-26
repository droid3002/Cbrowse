#!/usr/bin/env python3
"""Create a deterministic ZIP archive from a directory (used for the installer payload)."""
import os
import sys
import zipfile


def main():
    if len(sys.argv) != 3:
        print("usage: make_zip.py <dir> <out.zip>", file=sys.stderr)
        sys.exit(2)
    src, out = sys.argv[1], sys.argv[2]
    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for root, dirs, files in os.walk(src):
            dirs.sort()
            files.sort()
            for name in files:
                full = os.path.join(root, name)
                rel = os.path.relpath(full, src).replace(os.sep, "/")
                # 2026-01-01 00:00:00 fixed timestamp for reproducible output
                zi = zipfile.ZipInfo(rel, date_time=(2026, 1, 1, 0, 0, 0))
                zi.compress_type = zipfile.ZIP_DEFLATED
                zi.external_attr = 0o644 << 16
                with open(full, "rb") as f:
                    data = f.read()
                z.writestr(zi, data, compresslevel=9)
    print("wrote %s (%d bytes)" % (out, os.path.getsize(out)))


if __name__ == "__main__":
    main()
