#!/bin/sh
set -eu

BASIC32_BIN=${BASIC32:-basic32}
if ! command -v "$BASIC32_BIN" >/dev/null 2>&1; then
    echo "ERRO: nao encontrei '$BASIC32_BIN'. Defina BASIC32=/caminho/para/basic32." >&2
    exit 2
fi

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
TMP="$ROOT/.audit_tmp"
mkdir -p "$TMP"

pass=0
fail=0

check_roundtrip() {
    src=$1
    name=$(basename "$src" .bas)
    direct="$TMP/$name.direct.out"
    via="$TMP/$name.bytecode.out"
    bc="$TMP/$name.b32"

    if "$BASIC32_BIN" "$src" >"$direct" 2>"$TMP/$name.direct.err" \
       && "$BASIC32_BIN" -c -o "$bc" "$src" >"$TMP/$name.compile.out" 2>"$TMP/$name.compile.err" \
       && "$BASIC32_BIN" "$bc" >"$via" 2>"$TMP/$name.bytecode.err" \
       && cmp -s "$direct" "$via"; then
        echo "PASS: roundtrip $name.bas (.bas == .b32)"
        pass=$((pass + 1))
    else
        echo "FAIL: roundtrip $name.bas"
        echo "--- saida direta ---"
        cat "$direct" 2>/dev/null || true
        echo "--- erro direto/compilacao/bytecode ---"
        cat "$TMP/$name.direct.err" "$TMP/$name.compile.err" "$TMP/$name.bytecode.err" 2>/dev/null || true
        echo "--- diferenca ---"
        diff -u "$direct" "$via" 2>/dev/null || true
        fail=$((fail + 1))
    fi
}

check_legacy() {
    bc=$1
    name=$(basename "$bc")
    if "$BASIC32_BIN" "$bc" >"$TMP/$name.out" 2>"$TMP/$name.err"; then
        echo "PASS: bytecode antigo carregado: $name"
        pass=$((pass + 1))
    else
        echo "FAIL: bytecode antigo nao carregou: $name"
        cat "$TMP/$name.err" 2>/dev/null || true
        fail=$((fail + 1))
    fi
}

printf '%s\n' 'BASIC-32 - AUDITORIA DE BYTECODE E REGRESSAO' '============================================'
"$BASIC32_BIN" --version

check_roundtrip "$ROOT/01_DOUBLE_LIMITES_E_PRECISAO.bas"
check_roundtrip "$ROOT/02_FUNCTIONS_SUBS_DOUBLE.bas"
check_roundtrip "$ROOT/03_DATA_RESTORE_DOUBLE.bas"
check_roundtrip "$ROOT/04_FILESYSTEM_APPEND_EOF_BINARY.bas"
check_roundtrip "$ROOT/05_ERROR_HANDLING_RESUME.bas"
check_roundtrip "$ROOT/bin/fibo.bas"
check_roundtrip "$ROOT/bin/mandel.bas"
check_roundtrip "$ROOT/bin/floating_point.bas"

for fixture in "$ROOT"/legacy_bytecode_fixtures/*.b32; do
    [ -f "$fixture" ] || continue
    check_legacy "$fixture"
done

echo '--------------------------------------------'
echo "RESULTADO AUDITORIA: $pass PASSOU | $fail FALHOU"
if [ "$fail" -eq 0 ]; then
    echo 'STATUS: BYTECODE E REGRESSAO OK'
    exit 0
fi
echo 'STATUS: HA FALHAS - ENVIAR A SAIDA COMPLETA'
exit 1
