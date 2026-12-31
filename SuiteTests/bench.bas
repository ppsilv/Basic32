REM BENCH.BAS - benchmark simples para o BASIC32
REM Mede a VM: laco vazio, GOTO, inteiros, DOUBLE, array, chamada e string.
REM Nao e o Whetstone/Dhrystone oficial: os numeros so valem para o BASIC32.
REM A coluna "conf" deve ser igual em qualquer maquina, com o mesmo fator.

DIM D AS DOUBLE
DIM V(99)

FUNCTION SOMA1(X)
  SOMA1 = X + 1
END FUNCTION

LINE INPUT "Fator (1 = rapido; 10 = PC): "; A$
F = MAX(1, VAL(A$))
N = F * 1000000
PRINT "Voltas por teste: "; N
PRINT

REM 1 - laco FOR vazio (serve de base para os outros)
NOME$ = "FOR vazio  " : GOSUB INICIO
FOR I = 1 TO N
NEXT I
C = I : GOSUB FIM

REM 2 - laco com IF e GOTO
NOME$ = "IF + GOTO  " : GOSUB INICIO
I = 0
VOLTA:
  I = I + 1
  IF I < N THEN GOTO VOLTA
C = I : GOSUB FIM

REM 3 - expressoes inteiras
NOME$ = "Inteiros   " : GOSUB INICIO
C = 0
FOR I = 1 TO N
  C = (C + (I MOD 1000) * 3 - I / 7 MOD 11) MOD 100003
NEXT I
GOSUB FIM

REM 4 - expressoes DOUBLE
NOME$ = "DOUBLE     " : GOSUB INICIO
D = 0.0
FOR I = 1 TO N
  D = D * 0.5 + 1.25
NEXT I
C = 0
IF D > 2.4999 AND D < 2.5001 THEN C = 1
GOSUB FIM

REM 5 - leitura e escrita em array
NOME$ = "Array      " : GOSUB INICIO
FOR I = 1 TO N
  J = I MOD 100
  V(J) = V(J) + 1
NEXT I
C = V(0) : GOSUB FIM
FOR I = 0 TO 99
  V(I) = 0
NEXT I

REM 6 - chamada de FUNCTION
NOME$ = "FUNCTION   " : GOSUB INICIO
C = 0
FOR I = 1 TO N
  C = SOMA1(C)
NEXT I
GOSUB FIM

REM 7 - GOSUB / RETURN
NOME$ = "GOSUB      " : GOSUB INICIO
C = 0
FOR I = 1 TO N
  GOSUB INCR
NEXT I
GOSUB FIM

REM 8 - strings (cria e corta textos)
NOME$ = "Strings    " : GOSUB INICIO
C = 0
FOR I = 1 TO N
  S$ = LEFT$("ABCDEFGH", I MOD 8 + 1) + "X"
  C = C + LEN(S$)
NEXT I
GOSUB FIM

PRINT
PRINT "Total: "; TOTAL; " s"
END

INCR:
  C = C + 1
  RETURN

INICIO:
  PRINT NOME$;
  T0 = TIMER
  RETURN

FIM:
  S = TIMER - T0
  IF S < 0 THEN S = S + 86400
  TOTAL = TOTAL + S
  PRINT S; " s   conf="; C
  RETURN
