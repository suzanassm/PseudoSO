# PseudoSO

Implementação de um PseudoSO multiprogramado para a disciplina
de Fundamentos de Sistemas Operacionais (FSO). O sistema simula:

- **Gerência de processos:** fila de tempo real (FIFO, sem preempção) e três filas
  de usuário com realimentação, quantum de 1 ms e aging.
- **Gerência de memória:** paginação com 20 frames de 1 KB (8 reservados para tempo
  real e 12 para usuário) e substituição LRU em escopo local.
- **Gerência de E/S:** 1 scanner, 2 impressoras, 1 modem e 2 discos SATA, com uso
  exclusivo e sem preempção.
- **Sistema de arquivos:** alocação contígua com first-fit, criação e remoção de
  arquivos com controle de permissões.

## Requisitos

- Compilador C++ com suporte a **C++11** (`g++` 4.8.1 ou mais recente, ou `clang++` 3.3
  ou mais recente).
- `make`.

Nenhuma biblioteca externa é usada: o código depende apenas da biblioteca padrão
do C++.

## Padrão da linguagem

O código segue o padrão **ISO C++11**, compilado com:

```
-std=c++11 -Wall -Wextra -Wpedantic -O2
```

Essas opções já estão definidas no `Makefile`.

## Como compilar

Na pasta raiz do projeto (a que contém `Makefile`, `src/` e `include/`):

```bash
make
```

O executável é gerado em `build/dispatcher`.

Para apagar todos os arquivos gerados pela compilação:

```bash
make clean
```

## Como executar

O programa recebe os três arquivos de entrada, nesta ordem:

```bash
./build/dispatcher <processos.txt> <arquivos.txt> <strings.txt>
```

Exemplo com as entradas da especificação, que acompanham o projeto:

```bash
./build/dispatcher entradas/processes.txt entradas/file.txt entradas/string.txt
```

Se algum arquivo não existir ou tiver formato inválido, o programa exibe uma
mensagem com o arquivo e a linha do problema e termina com código de saída 1.

## Como rodar os testes

```bash
make test
```

O comando compila o projeto e executa os testes de cada módulo (escalonador,
memória, sistema de arquivos, recursos, leitura de processos e despachante) e um
teste do executável com o exemplo da especificação. Se tudo estiver correto,
nenhuma linha `[FALHA]` aparece e o comando termina sem erro.

Os testes precisam ser executados a partir da pasta raiz, porque usam os
arquivos da pasta `entradas/`.

## Formato dos arquivos de entrada

### 1. Processos (`processes.txt`)

Uma linha por processo. A linha *i* (contando a partir de 0) define o processo
de PID *i*:

```
<chegada>, <prioridade>, <tempo de CPU>, <frames>, <impressora>, <scanner>, <modem>, <disco SATA>
```

| Campo | Valores aceitos |
|---|---|
| chegada | instante de chegada em ms (≥ 0) |
| prioridade | `0` = tempo real; `1`, `2` ou `3` = usuário (1 é a maior) |
| tempo de CPU | duração em ms (> 0) |
| frames | tamanho máximo do conjunto de trabalho (> 0) |
| impressora, scanner, modem, disco SATA | `0` = não solicita; `1` = solicita |

Processos de tempo real não podem solicitar recursos de E/S.

### 2. Sistema de arquivos (`file.txt`)

```
<quantidade de blocos do disco>
<quantidade n de segmentos ocupados>
<arquivo>, <primeiro bloco>, <quantidade de blocos>     (n linhas)
<PID>, 0, <arquivo>, <quantidade de blocos>              (criar arquivo)
<PID>, 1, <arquivo>                                      (deletar arquivo)
```

Os nomes de arquivo são uma única letra (A–Z ou a–z).

### 3. Strings de referência (`string.txt`)

Uma linha por processo, na mesma ordem do arquivo de processos, com as páginas
referenciadas separadas por vírgula:

```
1,2,3,4,1,2,5,1,2,3,4,5
```

O arquivo deve ter exatamente uma linha para cada processo.

## Saída

Para cada processo, o despachante exibe o bloco `dispatcher =>` (PID, frames,
prioridade, tempo, impressoras, scanners, modems e drives) e as instruções
executadas. Ao final, mostra o resultado de cada operação do sistema de
arquivos, o mapa de ocupação do disco (`0` indica bloco livre) e o número de
faltas de página de cada processo. Trecho da saída do exemplo:

```
Mapa de ocupação do disco:
D D D Y 0 Z Z Z E E

Número de Faltas de Páginas por processo:
P0 = 7 faltas de páginas
P1 = 15 faltas de páginas
```

## Estrutura do projeto

```
include/  e  src/
  processo        PCB (Process Control Block) compartilhado por todos os módulos
  fila            escalonador: fila global, tempo real e filas de usuário
  memoria         paginação com LRU local
  recursos        alocação dos dispositivos de E/S
  arquivos        sistema de arquivos com alocação contígua (first-fit)
  entrada_processos  leitura do arquivo de processos
  despachante     laço principal: chegadas, admissão e execução
  main.cpp        ponto de entrada; imprime os resultados finais
testes/           testes de cada módulo e do executável
entradas/         arquivos de entrada do exemplo da especificação
```

## Principais decisões de implementação

- **Simulação em tempo discreto:** um laço único avança o relógio de 1 em 1 ms.
  Cada iteração executa uma instrução do processo escolhido pelo escalonador.
- **Admissão:** um processo só sai da fila global quando há, ao mesmo tempo,
  frames livres na sua região de memória e todos os recursos de E/S que pediu.
  Os recursos são reservados de uma vez e mantidos até o fim do processo, o que
  evita deadlock.
- **Rejeição:** um processo que pede mais frames do que a sua região possui (8 para
  tempo real, 12 para usuário) é rejeitado na chegada, pois nunca poderia executar.
- **Realimentação e aging:** um processo de usuário que esgota o quantum desce um
  nível (até o nível 3); um processo que espera 5 ms nas filas 2 ou 3 sobe um nível.
- **Memória:** os frames do processo são reservados na admissão. A primeira página
  da string é pré-carregada sem contar falta, e as referências são distribuídas ao
  longo do tempo de CPU do processo.
- **Sistema de arquivos:** as operações são executadas depois que todos os
  processos terminam, na ordem do arquivo. Arquivos já gravados no disco no início
  não pertencem a nenhum processo, então só processos de tempo real podem
  deletá-los.
