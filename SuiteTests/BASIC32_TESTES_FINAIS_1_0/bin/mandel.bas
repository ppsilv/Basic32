10 REM MANDELBROT USANDO APENAS INTEIROS (ESCALA 100)
20 W = 78 : H = 24 : M = 24
30 FOR Y = 0 TO H - 1
40   C = -120 + (Y * 240) / H
50   FOR X = 0 TO W - 1
60     D = -210 + (X * 300) / W
70     A = 0 : B = 0 : I = 0
80     E = (A * A) / 100
90     F = (B * B) / 100
100    IF E + F > 400 THEN GOTO 150
110    IF I >= M THEN GOTO 150
120    B = (2 * A * B) / 100 + C
130    A = E - F + D
140    I = I + 1 : GOTO 80
150    IF I = M THEN PRINT " "; : GOTO 170
160    PRINT CHR$(33 + (I - (I / 10) * 10));
170  NEXT X
180  PRINT
190 NEXT Y
200 END
