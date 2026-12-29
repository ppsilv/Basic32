REM Regression: single-line IF must not consume following BASIC lines.
A = 1
IF A = 1 THEN PRINT "THEN-1": PRINT "THEN-2" ELSE PRINT "ELSE-1": PRINT "ELSE-2"
PRINT "AFTER INLINE IF"

A = 2
IF A = 1 THEN
    PRINT "ONE"
ELSE
    IF A = 2 THEN
        PRINT "TWO"
    ELSE
        PRINT "OTHER"
    END IF
END IF
END
