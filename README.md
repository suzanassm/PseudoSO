# PseudoSO

Pseudo-SO de FSO em C++11, usando somente a biblioteca padrão. Requer
compilador C++11 e Make em ambiente UNIX; testes de CLI usam shell POSIX.

## Compilar e executar

```sh
make
./build/dispatcher entradas/processes.txt entradas/file.txt entradas/string.txt
make test
```

A ordem dos argumentos é processos, sistema de arquivos e referências de
páginas. `make test` executa as seis suítes C++ e o teste da CLI; `make test-files`
continua disponível para testar apenas arquivos. `make clean` remove o build.
Erros de entrada são enviados a stderr com código de saída 1.

## Organização

- `include/`: interfaces e estrutura compartilhada `Process`.
- `src/`: processos/filas, memória, arquivos, recursos e despachante.
- `src/main.cpp`: argumentos, leitura inicial, coordenação e resultados finais.
- `testes/`: testes independentes e integração; sem framework de terceiros.
- `entradas/`: os três arquivos do exemplo da especificação.

## Contratos de integração

O vetor de processos preserva PID igual ao índice, a prioridade original em
`base_priority` e os processos finalizados. A ordem das chegadas é tratada por
uma lista separada de PIDs. Não há espera de tempo real: cada tick simula 1 ms,
e períodos ociosos são avançados até a próxima chegada.

A leitura exige oito inteiros, chegada não negativa, prioridade de 0 a 3, CPU e
frames positivos. Linhas vazias finais são toleradas; internas são rejeitadas
para preservar os PIDs. Cada processo precisa de uma linha de referências.
Pedidos positivos de memória que excedem sua região são marcados `REJECTED`
antes de entrar na fila global. O limite de 1000 é de processos ativos, como
no escalonador: chegadas excedentes aguardam uma vaga sem perder o PID.

O campo de impressora/SATA é booleano (0 ou 1), como em `ResourceRequest`:
a unidade física disponível é escolhida pelo gerenciador. São um scanner,
duas impressoras, um modem e dois SATA. Tempo real não pode pedir E/S.
A admissão reserva todos os dispositivos solicitados e os frames do working
set. Se a reserva de memória falhar, a reserva de E/S é desfeita. Os frames
reservados são distintos das páginas carregadas: inicialmente só a primeira
página é pré-carregada, sem falta. O campo `frames` da saída indica a reserva.

O despachante chama `MemoryManager::run_tick()` antes de `Scheduler::tick()`.
A memória distribui as referências restantes pelo tempo de CPU restante.
Preempção mantém memória e dispositivos reservados; ambos são liberados no
término. As faltas de páginas continuam disponíveis após a liberação.

O despachante é o único executor e proprietário das chamadas de alocação:
não há threads concorrentes, portanto consulta e reserva são serializadas no
laço de simulação. A exclusão dos dispositivos é representada pelo PID do dono.
Não se usam mutexes ou semáforos sem concorrência real. Uma futura versão com
threads precisará proteger a operação completa de consulta/reserva, incluindo
a coordenação com memória. A reserva completa de dispositivos evita espera
circular entre processos segurando apenas parte dos pedidos.

`FileSystem` recebe o segundo caminho na inicialização e `execute_all()` é
chamado uma única vez após encerrar o escalonamento, em ordem de entrada.
O main imprime os resultados e o mapa, com `0` nos blocos livres. O módulo
valida existência por PID, não por estado: processos rejeitados continuam na
tabela e seguem essa mesma regra de arquivos. Não há remoção automática dos
arquivos no término nem persistência em disco do hospedeiro entre execuções.

As mensagens `STARTED`, `instruction` e `return SIGINT` são ilustrativas;
nenhum sinal é enviado ao sistema hospedeiro. A criação é anunciada na primeira
execução na CPU, uma vez por processo, mesmo quando há retomadas.

## Exemplo e decisões do enunciado

O exemplo termina com `DDDY0ZZZEE`, e faltas P0 = 7, P1 = 15.
A última operação possui código 0: cria E nos blocos 8 e 9. A saída ilustrativa
do enunciado a descreve como exclusão, uma inconsistência que não é reproduzida.
Arquivos iniciais não têm proprietário usuário; apenas tempo real os exclui.

## Autoria e IA

A contribuição de Arthur compreende leitura dos processos, recursos de E/S,
despachante, integração do main e testes relacionados. Houve assistência do
Codex (OpenAI) no planejamento, implementação e testes. O grupo deve registrar
o uso e as contribuições individuais também no relatório final.
