# BASIC-32 — especificação da camada de vídeo (etapa 9)

Status: **interface de vídeo, backend ANSI, CLS, LOCATE, COLOR e consulta de dimensões implementados e testados**.

## 1. Regra de portabilidade

A VM não usa códigos ANSI, `printf`, APIs nativas de console ou chamadas do sistema para operações de vídeo. Toda operação passa por `B32_VIDEO`, declarada em `src/platform/video/video.h`.

O módulo `video.c` contém apenas validação e despacho genérico de callbacks. `video_ansi.c` é o backend de referência. Um porte para DOS, Windows, framebuffer ou outro ambiente deverá fornecer outro arquivo backend que implemente os mesmos callbacks; não será necessário alterar lexer, parser, análise semântica, codegen ou VM.

A aplicação hospedeira escolhe o backend explicitamente:

```c
B32_VIDEO video;
B32_VM vm;

b32_video_init_ansi(&video);
vm_init(&vm, &bytecode, &console);
vm_set_video(&vm, &video);
```

Se a aplicação não instalar um backend, uma instrução de vídeo falha com `VM_ERROR_VIDEO`. Isso evita dependência implícita de plataforma dentro da VM.

## 2. Interface pública

`B32_VIDEO` contém callbacks para:

- `clear(context)`: limpar a área de texto;
- `locate(context, row, column)`: posicionar o cursor;
- `set_color(context, foreground, background)`: definir cores;
- `get_size(context, &rows, &columns)`: consultar dimensões.

As coordenadas começam em 1. As cores válidas vão de 0 a 15. `video.c` valida a presença dos callbacks e os parâmetros comuns antes de despachar a operação.

## 3. Comandos BASIC

### CLS

Limpa a tela e, no backend ANSI, posiciona o cursor no canto superior esquerdo.

```basic
CLS
```

### LOCATE

Recebe linha e coluna, nessa ordem, ambas iniciadas em 1.

```basic
LOCATE 10, 20
PRINT "AQUI"
```

Zero ou coordenadas negativas geram `VM_ERROR_INVALID_VIDEO_PARAMETER`. O backend escolhido decide como tratar coordenadas positivas fora da área física; o backend ANSI envia a posição solicitada ao terminal.

### COLOR

Define cor de primeiro plano e fundo:

```basic
COLOR 14, 1
PRINT "Texto amarelo sobre azul"
```

A paleta BASIC-32, inspirada na convenção de BASIC clássico, é:

| Código | Cor |
|---:|---|
| 0 | Preto |
| 1 | Azul |
| 2 | Verde |
| 3 | Ciano |
| 4 | Vermelho |
| 5 | Magenta |
| 6 | Marrom |
| 7 | Cinza claro |
| 8 | Cinza escuro |
| 9 | Azul claro |
| 10 | Verde claro |
| 11 | Ciano claro |
| 12 | Vermelho claro |
| 13 | Magenta claro |
| 14 | Amarelo |
| 15 | Branco brilhante |

Valores fora de 0..15 geram `VM_ERROR_INVALID_VIDEO_PARAMETER`. A camada semântica verifica que ambos os argumentos são INTEGER; a validação de faixa ocorre em runtime.

### SCREENWIDTH() e SCREENHEIGHT()

Funções intrínsecas sem argumentos que retornam INTEGER:

```basic
PRINT SCREENWIDTH()
PRINT SCREENHEIGHT()
```

`SCREENWIDTH()` retorna o número de colunas; `SCREENHEIGHT()` retorna o número de linhas. Se o backend não conseguir consultar dimensões ou reportar dimensões inválidas, a VM gera `VM_ERROR_VIDEO`.

## 4. Backend ANSI de referência

`video_ansi.c` usa sequências de controle ANSI para limpar a tela, posicionar o cursor e alterar cores. A conversão da paleta BASIC-32 para a paleta ANSI é feita dentro do backend, nunca no compilador ou VM.

ANSI não define uma consulta de tamanho de terminal universal, síncrona e independente do modo de entrada. Por isso, o backend de referência usa as variáveis de ambiente `COLUMNS` e `LINES` quando contêm inteiros positivos válidos; na ausência delas usa 80 colunas por 25 linhas. Um backend nativo poderá consultar o tamanho real do terminal e fornecer o resultado por `get_size`.

O backend ANSI requer um terminal que interprete sequências ANSI para que CLS, LOCATE e COLOR tenham efeito visual. Em terminais sem suporte, a aplicação deverá selecionar outro backend.

## 5. Bytecode e VM

Novas instruções:

- `BC_CLEAR_SCREEN`: limpa a área de vídeo;
- `BC_LOCATE`: consome linha e coluna da pilha;
- `BC_SET_COLOR`: consome primeiro plano e fundo da pilha;
- `BC_SCREEN_WIDTH`: consulta colunas e empilha o resultado;
- `BC_SCREEN_HEIGHT`: consulta linhas e empilha o resultado.

A ordem de avaliação das expressões em BASIC é da esquerda para a direita. Portanto `LOCATE row, column` e `COLOR foreground, background` empilham os dois valores nessa ordem; a VM os retira na ordem inversa ao invocar o callback.

## 6. Testes

- `tests/platform/test_video.c`: testa o despacho, validação, callbacks ausentes, dimensões inválidas e backend ANSI.
- `tests/vm/test_vm.c`: testa integração da cadeia completa com backend falso em memória, sem depender de terminal real.

O backend falso permite verificar os valores enviados a cada callback e confirmar que a VM não contém dependências de plataforma.
