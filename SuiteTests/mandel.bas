REM MANDELBROT em modo texto para BASIC32 (usa DOUBLE)
DIM CR AS DOUBLE
DIM CI AS DOUBLE
DIM ZR AS DOUBLE
DIM ZI AS DOUBLE
DIM T AS DOUBLE
DIM XMIN AS DOUBLE
DIM XMAX AS DOUBLE
DIM YMIN AS DOUBLE
DIM YMAX AS DOUBLE

REM regiao desenhada: mude estes valores para dar zoom
XMIN = -2.1 : XMAX = 0.7
YMIN = -1.2 : YMAX = 1.2

REM tamanho da tela e maximo de iteracoes
W = 78 : H = 28 : M = 100

C$ = " .:-=+*#%@"

FOR Y = 0 TO H - 1
  CI = YMAX - (YMAX - YMIN) * Y / (H - 1)
  L$ = ""
  FOR X = 0 TO W - 1
    CR = XMIN + (XMAX - XMIN) * X / (W - 1)
    ZR = 0.0 : ZI = 0.0 : N = 0
    DO WHILE N < M AND ZR * ZR + ZI * ZI <= 4.0
      T = ZR * ZR - ZI * ZI + CR
      ZI = 2.0 * ZR * ZI + CI
      ZR = T
      N = N + 1
    LOOP
    IF N = M THEN
      L$ = L$ + "@"
    ELSE
      L$ = L$ + MID$(C$, MIN(N, 9) + 1, 1)
    END IF
  NEXT X
  PRINT L$
NEXT Y
END
