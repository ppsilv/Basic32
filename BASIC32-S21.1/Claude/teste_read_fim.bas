REM Pela especificacao, ON ERROR deve capturar READ alem do fim.
ON ERROR GOTO TRATA
EC = 0
DATA 1
READ X
READ X
PRINT "609 "; EC <> 0
END
TRATA:
  EC = ERR
  RESUME NEXT
