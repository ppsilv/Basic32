REM BUBBLE SORT DE PALAVRAS para BASIC32
MAXP = 200
DIM P$(199)

PRINT "Digite uma palavra por linha. Linha vazia termina."
PRINT "(se a primeira ja for vazia, uso uma lista de exemplo)"
N = 0
DO WHILE N < MAXP
  LINE INPUT "> "; A$
  A$ = TRIM$(A$)
  IF LEN(A$) = 0 THEN EXIT DO
  P$(N) = A$
  N = N + 1
LOOP

IF N = 0 THEN
  DO
    READ A$
    IF A$ = "" THEN EXIT DO
    P$(N) = A$
    N = N + 1
  LOOP
END IF

PRINT
PRINT "Antes:"
GOSUB MOSTRA

ULTIMO = N - 1
DO
  TROCOU = FALSE
  FOR I = 0 TO ULTIMO - 1
    REM UCASE$ faz maiusculas e minusculas valerem o mesmo
    IF UCASE$(P$(I)) > UCASE$(P$(I + 1)) THEN
      AUX$ = P$(I)
      P$(I) = P$(I + 1)
      P$(I + 1) = AUX$
      TROCOU = TRUE
      TROCAS = TROCAS + 1
    END IF
  NEXT I
  ULTIMO = ULTIMO - 1
LOOP WHILE TROCOU

PRINT
PRINT "Depois:"
GOSUB MOSTRA
PRINT
PRINT "Palavras: "; N; "  Trocas: "; TROCAS
END

REM mostra em linhas de ate 78 colunas
MOSTRA:
  L$ = ""
  FOR I = 0 TO N - 1
    IF LEN(L$) + LEN(P$(I)) > 77 THEN
      PRINT L$
      L$ = ""
    END IF
    L$ = L$ + P$(I) + " "
  NEXT I
  PRINT L$
  RETURN

DATA "manga", "Abacaxi", "uva", "banana", "Caju", "abacate", "pera"
DATA "kiwi", "Goiaba", "laranja", "figo", "banana", "amora", "caqui", ""
