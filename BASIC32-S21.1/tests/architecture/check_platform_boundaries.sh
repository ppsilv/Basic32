#!/bin/sh
# Enforce the BASIC-32 platform boundary for compiler, driver, runtime and VM.
# Platform-specific calls belong only under src/platform/.
set -eu

ROOT=${1:-.}
cd "$ROOT"

CALL_PATTERN='(^|[^[:alnum:]_])(fopen|freopen|fclose|fread|fwrite|fseek|ftell|remove|rename|opendir|readdir|stat|mkdir|rmdir|unlink|isatty|tcgetattr|tcsetattr|select|poll|read|write|clock_gettime|gettimeofday|localtime|gmtime|strftime|rand|srand|malloc|calloc|realloc|free)[[:space:]]*\('
INCLUDE_PATTERN='^[[:space:]]*#[[:space:]]*include[[:space:]]*[<"](unistd\.h|termios\.h|sys/|dirent\.h|windows\.h|conio\.h|io\.h|fcntl\.h|time\.h)[>"]'

FAILED=0
for directory in src/compiler src/vm src/runtime src/driver src/debugger; do
    if [ ! -d "$directory" ]; then
        continue
    fi
    for file in "$directory"/*.c "$directory"/*.h; do
        [ -f "$file" ] || continue
        if grep -En "$CALL_PATTERN" "$file"; then
            echo "ERROR: platform call outside src/platform/: $file" >&2
            FAILED=1
        fi
        if grep -En "$INCLUDE_PATTERN" "$file"; then
            echo "ERROR: platform header outside src/platform/: $file" >&2
            FAILED=1
        fi
    done
done

if [ "$FAILED" -ne 0 ]; then
    exit 1
fi

echo "PASS: platform boundary audit completed."
