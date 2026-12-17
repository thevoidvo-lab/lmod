#!/usr/bin/env python3
"""Patch the SONAME of a prebuilt libminsa.so.

LeviLauncher's .levipack validation (FileHandler.isValidZipModPackage) accepts
exactly ONE *.so entry per package, so the bundled Minsa runtime cannot ship
under its original name. Renaming the file alone is not enough: liblmod.so's
DT_NEEDED references the library's SONAME ("libminsa.so"), and the dynamic
linker resolves DT_NEEDED by file name. Rewriting the SONAME string to
"libminsa" (same byte length, NUL padded, in-place in .dynstr) makes the
linker look for a file named "libminsa" instead - a name that passes the
package validation while still being found via RPATH $ORIGIN.
"""
import sys

OLD = b"libminsa.so\x00"
NEW = b"libminsa\x00\x00\x00\x00"  # same length, NUL padded


def main() -> int:
    if len(sys.argv) != 3:
        print(f"usage: {sys.argv[0]} <input> <output>", file=sys.stderr)
        return 2
    src, dst = sys.argv[1], sys.argv[2]
    with open(src, "rb") as f:
        data = f.read()
    count = data.count(OLD)
    if count == 0:
        print(f"error: soname string {OLD!r} not found in {src}", file=sys.stderr)
        return 1
    data = data.replace(OLD, NEW)
    with open(dst, "wb") as f:
        f.write(data)
    print(f"patched {count} soname occurrence(s): {src} -> {dst}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
