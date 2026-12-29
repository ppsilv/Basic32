#!/bin/sh
# Test install/uninstall using DESTDIR; never modifies the host prefix.
set -eu

STAGE="build/install-stage-$$"
cleanup()
{
    make uninstall DESTDIR="$STAGE" PREFIX=/usr >/dev/null 2>&1 || true
    rm -rf "$STAGE"
}
trap cleanup EXIT HUP INT TERM
rm -rf "$STAGE"

make install DESTDIR="$STAGE" PREFIX=/usr >/dev/null
[ -x "$STAGE/usr/bin/basic32" ] || {
    echo "FAIL: installed executable is missing" >&2
    exit 1
}
[ -f "$STAGE/usr/share/doc/basic32/README.md" ] || {
    echo "FAIL: installed README is missing" >&2
    exit 1
}
[ -f "$STAGE/usr/share/doc/basic32/CONFORMANCE.md" ] || {
    echo "FAIL: installed conformance guide is missing" >&2
    exit 1
}
[ -f "$STAGE/usr/share/man/man1/basic32.1" ] || {
    echo "FAIL: installed man page is missing" >&2
    exit 1
}

output=$("$STAGE/usr/bin/basic32" examples/hello.bas)
[ "$output" = "OLA MUNDO!" ] || {
    echo "FAIL: installed executable did not run the sample" >&2
    exit 1
}

make uninstall DESTDIR="$STAGE" PREFIX=/usr >/dev/null
[ ! -e "$STAGE/usr/bin/basic32" ] || {
    echo "FAIL: uninstall did not remove executable" >&2
    exit 1
}

echo "PASS: install/uninstall staging test completed."
