#!/bin/sh
set -eu

BASIC32_BIN=${BASIC32:-basic32}
if ! command -v "$BASIC32_BIN" >/dev/null 2>&1; then
    echo "ERRO: nao encontrei '$BASIC32_BIN'. Defina BASIC32=/caminho/para/basic32." >&2
    exit 2
fi
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
TMP="$ROOT/.release_audit_tmp"
mkdir -p "$TMP"
cd "$ROOT"
pass=0
fail=0

run_positive() {
    file=$1
    expected=$2
    log="$TMP/$file.log"
    if "$BASIC32_BIN" "$ROOT/$file" >"$log" 2>&1 && grep -Fq "$expected" "$log"; then
        echo "PASS: $file"
        pass=$((pass + 1))
    else
        echo "FAIL: $file"
        cat "$log" 2>/dev/null || true
        fail=$((fail + 1))
    fi
}

run_input() {
    file=06_INPUT_DOUBLE_FORMATOS.bas
    log="$TMP/$file.log"
    if printf '3.125, 4.000, -3.125, .5, 2.\n' | "$BASIC32_BIN" "$ROOT/$file" >"$log" 2>&1 \
       && grep -Fq 'STATUS: INPUT DOUBLE FORMATOS OK' "$log"; then
        echo "PASS: $file (positive, negative, .5 and 2.)"
        pass=$((pass + 1))
    else
        echo "FAIL: $file"
        cat "$log" 2>/dev/null || true
        fail=$((fail + 1))
    fi
}

run_rejection() {
    file=$1
    log="$TMP/$file.log"
    if "$BASIC32_BIN" "$ROOT/$file" >"$log" 2>&1; then
        echo "FAIL: compilador aceitou $file (rejeicao era esperada)"
        cat "$log"
        fail=$((fail + 1))
    elif grep -Fq 'semantic error' "$log"; then
        echo "PASS: rejeicao semantica esperada em $file"
        pass=$((pass + 1))
    else
        echo "FAIL: $file terminou com erro diferente do esperado"
        cat "$log"
        fail=$((fail + 1))
    fi
}

printf '%s\n' 'BASIC-32 - BATERIA COMPLEMENTAR DE RELEASE 1.0' '==============================================='
"$BASIC32_BIN" --version

run_positive 01_DOUBLE_LIMITES_E_PRECISAO.bas 'STATUS: DOUBLE PRECISAO OK'
run_positive 02_FUNCTIONS_SUBS_DOUBLE.bas 'STATUS: PROCEDIMENTOS DOUBLE OK'
run_positive 03_DATA_RESTORE_DOUBLE.bas 'STATUS: DATA/RESTORE OK'
run_positive 04_FILESYSTEM_APPEND_EOF_BINARY.bas 'STATUS: FILESYSTEM OK'
run_positive 05_ERROR_HANDLING_RESUME.bas 'STATUS: ERROR HANDLING OK'
run_input
run_rejection 07_REJEICAO_DOUBLE_PARA_INTEGER.bas
run_rejection 08_REJEICAO_MOD_DOUBLE.bas
run_positive 09_OVERFLOW_NEGATIVO_32BIT.bas 'STATUS: INTEGER UNDERFLOW OK'

echo '-----------------------------------------------'
echo "RESULTADO TESTES LOCAIS: $pass PASSOU | $fail FALHOU"

if [ "$fail" -ne 0 ]; then
    echo 'STATUS: HA FALHAS NOS TESTES LOCAIS'
    exit 1
fi

if BASIC32="$BASIC32_BIN" "$ROOT/run_bytecode_audit.sh"; then
    echo 'STATUS: BATERIA COMPLEMENTAR CONCLUIDA'
    exit 0
fi

echo 'STATUS: FALHA NA AUDITORIA DE BYTECODE/REGRESSAO'
exit 1
