REM BUBBLE SORT para BASIC32
RANDOMIZE
LINE INPUT "Quantos numeros (2 a 5000)? "; A$
N = VAL(A$)
IF N < 2 OR N > 5000 THEN
  PRINT "Valor fora da faixa."
  END
END IF

DIM V(N - 1)
FOR I = 0 TO N - 1
  V(I) = RND(1000)
NEXT I

PRINT "Antes:"
GOSUB MOSTRA

T0 = TIMER
ULTIMO = N - 1
DO
  TROCOU = FALSE
  FOR I = 0 TO ULTIMO - 1
    COMPARA = COMPARA + 1
    IF V(I) > V(I + 1) THEN
      AUX = V(I)
      V(I) = V(I + 1)
      V(I + 1) = AUX
      TROCOU = TRUE
      TROCAS = TROCAS + 1
    END IF
  NEXT I
  ULTIMO = ULTIMO - 1
LOOP WHILE TROCOU
T1 = TIMER

PRINT "Depois:"
GOSUB MOSTRA

REM confere o resultado
OK = TRUE
FOR I = 0 TO N - 2
  IF V(I) > V(I + 1) THEN OK = FALSE
NEXT I
IF OK THEN
  PRINT "Ordenacao CORRETA."
ELSE
  PRINT "ERRO na ordenacao!"
END IF
PRINT "Comparacoes: "; COMPARA; "  Trocas: "; TROCAS
PRINT "Tempo: "; T1 - T0; " s"
END

REM mostra no maximo os 20 primeiros
MOSTRA:
  FOR I = 0 TO MIN(N, 20) - 1
    PRINT V(I); " ";
  NEXT I
  IF N > 20 THEN PRINT "...";
  PRINT
  RETURN
