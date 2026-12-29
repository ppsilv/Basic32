REM BASIC-32 - console video support

CLS
COLOR 15, 1
LOCATE 2, 10
PRINT "BASIC-32 VIDEO"

COLOR 14, 0
LOCATE 4, 10
PRINT "Terminal columns: "; SCREENWIDTH()
PRINT "Terminal rows:    "; SCREENHEIGHT()

COLOR 7, 0
LOCATE 7, 1
PRINT "Colors use the BASIC 0..15 palette."
END
