REM BASIC-32 filesystem example

OPEN "build/basic32_text_demo.txt" FOR OUTPUT AS #1
PRINT #1, "BASIC-32 FILESYSTEM"
PRINT #1, "VALUE = "; 12345
CLOSE #1

OPEN "build/basic32_text_demo.txt" FOR INPUT AS #1
WHILE NOT EOF(1)
    LINE INPUT #1, LINE$
    PRINT LINE$
WEND
CLOSE #1

OPEN "build/basic32_binary_demo.dat" FOR BINARY AS #2
PUT #2, 1, -123456
PUT #2, 5, "HELLO"
GET #2, 1, VALUE
GET #2, 5, TEXT$
PRINT VALUE
PRINT TEXT$
CLOSE #2

END
