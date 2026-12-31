REM A TRILHA - jogo curto no estilo Oregon Trail, para testar o BASIC32
REM Testa: INPUT, LINE INPUT, DATA/READ/RESTORE, strings, ON ERROR, RND

DIM PNOME$(5)
DIM PKM(5)
DIM PPRECO(5)

ON ERROR GOTO TRATA
RANDOMIZE

PRINT "=== A TRILHA ==="
INPUT "Seu nome: "; NOME$
NOME$ = TRIM$(NOME$)
IF LEN(NOME$) = 0 THEN NOME$ = "Viajante"
NOME$ = UCASE$(LEFT$(NOME$, 1)) + MID$(NOME$, 2)

NOVO:
  RESTORE CIDADES
  FOR I = 0 TO 5
    READ PNOME$(I), PKM(I), PPRECO(I)
  NEXT I
  KM = 0 : DIA = 1 : COMIDA = 100 : DINHEIRO = 120 : SAUDE = 100
  PROX = 1 : AQUI = 0
  PRINT
  PRINT NOME$; ", chegue a "; PNOME$(5); " ("; PKM(5); " km) em 30 dias."

DO
  PRINT
  PRINT STRING$(60, "-")
  PRINT "Dia "; DIA; "  Km "; KM; "  Comida "; COMIDA; "  $"; DINHEIRO; "  Saude "; SAUDE
  PRINT "Proxima parada: "; PNOME$(PROX); " a "; PKM(PROX) - KM; " km"
  IF AQUI >= 0 THEN PRINT "Voce esta em "; PNOME$(AQUI); ". Comida: $"; PPRECO(AQUI); " cada 10"
  PRINT "1-Seguir  2-Cacar  3-Descansar  4-Comprar  5-Desistir"
  GOSUB PERGUNTA
  GASTOU = TRUE
  SELECT CASE V
    CASE 1
      GOSUB SEGUIR
    CASE 2
      GOSUB CACAR
    CASE 3
      SAUDE = MIN(100, SAUDE + 20)
      PRINT "Voce descansou."
    CASE 4
      GASTOU = FALSE
      GOSUB COMPRAR
    CASE 5
      PRINT NOME$; " desistiu."
      EXIT DO
    CASE ELSE
      GASTOU = FALSE
      PRINT "Escolha de 1 a 5."
  END SELECT
  IF GASTOU THEN
    DIA = DIA + 1
    COMIDA = COMIDA - 8
    IF COMIDA < 0 THEN
      COMIDA = 0 : SAUDE = SAUDE - 25
      PRINT "Voce esta passando fome!"
    END IF
  END IF
  IF KM >= PKM(5) THEN
    PRINT "PARABENS, "; NOME$; "! Chegou em "; PNOME$(5); " no dia "; DIA; "."
    EXIT DO
  END IF
  IF SAUDE <= 0 THEN
    PRINT NOME$; " nao resistiu a viagem."
    EXIT DO
  END IF
  IF DIA > 30 THEN
    PRINT "O prazo acabou no km "; KM; "."
    EXIT DO
  END IF
LOOP

PRINT
LINE INPUT "Jogar de novo (S/N)? "; R$
IF UCASE$(LEFT$(TRIM$(R$), 1)) = "S" THEN GOTO NOVO
PRINT "Ate a proxima!"
END

PERGUNTA:
  V = -1
  LINE INPUT "> "; A$
  V = VAL(A$)
  RETURN

SEGUIR:
  ANDOU = 50 + RND(41)
  KM = KM + ANDOU
  AQUI = -1
  PRINT "Voce andou "; ANDOU; " km."
  IF KM >= PKM(PROX) THEN
    KM = PKM(PROX) : AQUI = PROX
    PRINT "Chegou a "; PNOME$(PROX); "."
    IF PROX < 5 THEN PROX = PROX + 1
    RETURN
  END IF
  ON RND(8) + 1 GOSUB CHUVA, LADRAO, ACHADO, DOENCA
  RETURN

CHUVA:
  PRINT "Chuva forte estragou parte da comida."
  COMIDA = MAX(0, COMIDA - 10)
  RETURN
LADRAO:
  PERDA = MIN(DINHEIRO, 10 + RND(21))
  DINHEIRO = DINHEIRO - PERDA
  PRINT "Ladroes levaram $"; PERDA; "."
  RETURN
ACHADO:
  PRINT "Voce achou frutas no caminho: +12 de comida."
  COMIDA = COMIDA + 12
  RETURN
DOENCA:
  PRINT "Voce ficou doente."
  SAUDE = SAUDE - 15
  RETURN

CACAR:
  SORTE = RND(100)
  IF SORTE < 60 THEN
    CACA = 15 + RND(26)
    COMIDA = COMIDA + CACA
    PRINT "Boa caca: +"; CACA; " de comida."
  ELSE
    PRINT "Nao achou nada."
  END IF
  RETURN

COMPRAR:
  IF AQUI < 0 THEN
    PRINT "So da para comprar numa parada."
    RETURN
  END IF
  PRINT "Quantos pacotes de 10?"
  GOSUB PERGUNTA
  IF V <= 0 THEN RETURN
  IF V > DINHEIRO / PPRECO(AQUI) THEN
    PRINT "Dinheiro insuficiente."
    RETURN
  END IF
  DINHEIRO = DINHEIRO - V * PPRECO(AQUI)
  COMIDA = COMIDA + V * 10
  PRINT "Comprado."
  RETURN

TRATA:
  PRINT "Entrada invalida. ("; ERR$; ")"
  RESUME NEXT

CIDADES:
DATA "Vila Velha", 0, 4
DATA "Porto Seco", 180, 5
DATA "Rio Bravo", 380, 6
DATA "Serra Alta", 560, 8
DATA "Campo Novo", 780, 9
DATA "Vale Verde", 1000, 10
