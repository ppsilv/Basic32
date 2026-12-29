REM BASIC-32 - tratamento de erros

ON ERROR GOTO TRATA_ERRO

PRINT "Tentando divisao..."
A = 10
B = 0
C = A / B
PRINT "Resultado = "; C
PRINT "Esta linha so aparece se a divisao funcionar."
END

TRATA_ERRO:
    PRINT "Codigo do erro: "; ERR
    PRINT "Descricao: "; ERR$
    PRINT "Continuando depois da instrucao que falhou."
    RESUME NEXT
