#include "memoria.hpp"
#include "fila.hpp"
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

void require(bool condition, const std::string& message) {
    if (!condition) throw std::runtime_error(message);
}

MemoryManager memory_from(const std::string& text) {
    std::istringstream input(text);
    return MemoryManager(input);
}

// executa o processo sozinho até consumir todo o seu tempo de CPU (igual o despachante)
int run_alone(MemoryManager& memory, Process process) {
    require(memory.allocate(process), "Alocação de teste falhou.");
    while (process.remaining_ms > 0) {
        memory.run_tick(process);
        --process.remaining_ms;
    }
    memory.release(process.pid);
    return memory.page_faults(process.pid);
}

void check_input_error(const std::string& text, std::size_t expected_line) {
    bool rejected = false;
    try {
        memory_from(text);
    } catch (const std::runtime_error& error) {
        rejected = true;
        require(std::string(error.what()).find(
                    "linha " + std::to_string(expected_line) + ":") != std::string::npos,
                "O erro não identifica a linha correta: " + std::string(error.what()));
    }
    require(rejected, "Entrada inválida foi aceita: " + text);
}

void test_specification_example() {
    MemoryManager memory("entradas/string.txt");
    require(memory.reference_string_count() == 2, "Quantidade de strings incorreta.");
    require(run_alone(memory, Process(0, 2, 0, 3, 4)) == 7, "P0 deveria ter 7 faltas.");
    require(run_alone(memory, Process(1, 8, 0, 2, 8)) == 15, "P1 deveria ter 15 faltas.");
}

void test_preload_is_not_a_fault() {
    MemoryManager memory = memory_from("5,5,5\n");
    require(run_alone(memory, Process(0, 0, 1, 1, 1)) == 0,
            "A página pré-carregada não deveria gerar falta.");
}

void test_lru_victim() {
    // 2 frames: 1 (pré-carga), 2 falta, 1 acerto, 3 falta e expulsa 2 (a menos recente), 1 acerto, 2 falta
    MemoryManager memory = memory_from("1,2,1,3,1,2\n");
    require(run_alone(memory, Process(0, 0, 1, 1, 2)) == 3,
            "O LRU escolheu a vítima errada.");
}

void test_regions_are_separated() {
    MemoryManager memory = memory_from("1\n1\n1\n1\n");
    require(memory.allocate(Process(0, 0, 0, 1, 8)), "Tempo real deveria ocupar 8 frames.");
    require(memory.allocate(Process(1, 0, 1, 1, 12)), "Usuário deveria ocupar 12 frames.");
    for (int frame = 0; frame < RT_FRAMES; ++frame) {
        require(memory.frame_owner(frame) == 0, "Frame de tempo real com dono errado.");
    }
    for (int frame = RT_FRAMES; frame < TOTAL_FRAMES; ++frame) {
        require(memory.frame_owner(frame) == 1, "Frame de usuário com dono errado.");
    }
    require(!memory.can_allocate(Process(2, 0, 0, 1, 1)),
            "Tempo real invadiu a região de usuário.");
    require(!memory.can_allocate(Process(3, 0, 2, 1, 1)),
            "Usuário invadiu a região de tempo real.");
}

void test_can_ever_fit() {
    MemoryManager memory = memory_from("1\n1\n");
    require(memory.can_ever_fit(Process(0, 0, 1, 1, USER_FRAMES)), "12 frames de usuário cabem.");
    require(!memory.can_ever_fit(Process(0, 0, 1, 1, USER_FRAMES + 1)), "13 frames não cabem.");
    require(memory.can_ever_fit(Process(1, 0, 0, 1, RT_FRAMES)), "8 frames de tempo real cabem.");
    require(!memory.can_ever_fit(Process(1, 0, 0, 1, RT_FRAMES + 1)), "9 frames não cabem.");
    require(!memory.can_ever_fit(Process(0, 0, 1, 1, 0)), "Zero frames é inválido.");
    require(!memory.can_ever_fit(Process(2, 0, 1, 1, 1)), "PID sem string não pode rodar.");
}

void test_failed_allocation_changes_nothing() {
    MemoryManager memory = memory_from("1\n1\n");
    require(memory.allocate(Process(0, 0, 1, 1, 10)), "Primeira alocação falhou.");
    require(!memory.can_allocate(Process(1, 0, 1, 1, 3)), "Não há 3 frames livres.");
    require(!memory.allocate(Process(1, 0, 1, 1, 3)), "Alocação sem espaço foi aceita.");
    require(memory.free_frames(false) == 2, "A falha alterou a memória.");
    require(!memory.allocate(Process(0, 0, 1, 1, 1)), "Processo alocado duas vezes.");
}

void test_release_keeps_faults() {
    MemoryManager memory = memory_from("1,2,3\n");
    require(run_alone(memory, Process(0, 0, 1, 1, 1)) == 2, "Faltas incorretas.");
    require(memory.free_frames(false) == USER_FRAMES, "release não devolveu os frames.");
    require(memory.page_faults(0) == 2, "release apagou as faltas.");
    require(memory.page_faults(5) == 0, "Processo nunca alocado deveria ter 0 faltas.");
}

void test_local_scope() {
    // as faltas de um processo não podem expulsar páginas de outro
    MemoryManager memory = memory_from("1,2,3,1\n9,9,9,9\n");
    Process a(0, 0, 1, 1, 2);
    Process b(1, 0, 1, 1, 1);
    require(memory.allocate(a) && memory.allocate(b), "Alocação de teste falhou.");
    memory.run_tick(a);
    memory.run_tick(b);
    require(memory.page_faults(0) == 3, "Faltas de A incorretas.");
    require(memory.page_faults(1) == 0, "A expulsou a página de B.");
}

void test_tick_distribution() {
    // P0 do exemplo: 11 referências após a pré-carga em 3 -> 4, 4 e 3
    MemoryManager memory("entradas/string.txt");
    Process process(0, 2, 0, 3, 4);
    require(memory.allocate(process), "Alocação de teste falhou.");
    // ms 1: 2,3,4,1 (3 faltas) | ms 2: 2,5,1,2 (1) | ms 3: 3,4,5 (3)
    const int expected_after_tick[] = {3, 4, 7};    // faltas acumuladas
    for (int tick = 0; tick < 3; ++tick) {
        memory.run_tick(process);
        --process.remaining_ms;
        require(memory.page_faults(0) == expected_after_tick[tick],
                "Distribuição por tick incorreta no ms " + std::to_string(tick + 1));
    }
    memory.run_tick(process);   // nada resta: não pode ler além da string
    require(memory.page_faults(0) == 7, "run_tick leu além do fim da string.");
}

void test_tick_after_scheduler_tick() {
    // mesmo chamado depois de Scheduler::tick() (remaining_ms já
    // decrementado), toda a string é consumida até o fim do processo
    MemoryManager memory("entradas/string.txt");
    Process process(0, 2, 0, 3, 4);
    require(memory.allocate(process), "Alocação de teste falhou.");
    while (process.remaining_ms > 0) {
        --process.remaining_ms;
        memory.run_tick(process);
    }
    require(memory.page_faults(0) == 7, "Ordem de chamada alterou as faltas.");
}

void test_scheduler_integration() {
    // dois processos de usuário com preempção a cada 1 ms
    const std::string strings = "1,2,3,1,4,2,5,1\n7,8,7,9,8,6,7\n";
    MemoryManager alone = memory_from(strings);
    const int faults_a = run_alone(alone, Process(0, 0, 1, 4, 2));
    const int faults_b = run_alone(alone, Process(1, 0, 1, 3, 2));

    std::vector<Process> processes = {Process(0, 0, 1, 4, 2), Process(1, 0, 1, 3, 2)};
    MemoryManager memory = memory_from(strings);
    Scheduler scheduler(processes);
    for (Process& process : processes) {
        require(memory.can_allocate(process), "Memória deveria estar livre.");
        require(scheduler.enqueue_global(process.pid), "Fila global recusou o processo.");
        memory.allocate(process);
        scheduler.admit(process.pid);
    }
    int switches = 0;
    int previous = NO_PID;
    while (scheduler.has_work()) {
        const int pid = scheduler.pick_next();
        if (pid != previous) ++switches;
        previous = pid;
        memory.run_tick(processes[pid]);
        if (scheduler.tick()) memory.release(pid);
    }
    require(switches > 2, "O teste deveria intercalar os processos.");
    require(memory.page_faults(0) == faults_a, "Intercalação alterou as faltas de P0.");
    require(memory.page_faults(1) == faults_b, "Intercalação alterou as faltas de P1.");
    require(memory.free_frames(false) == USER_FRAMES, "Frames não foram devolvidos.");
}

void test_run_tick_without_memory() {
    MemoryManager memory = memory_from("1\n");
    bool rejected = false;
    try {
        memory.run_tick(Process(0, 0, 1, 1, 1));
    } catch (const std::logic_error&) {
        rejected = true;
    }
    require(rejected, "run_tick aceitou processo sem memória.");
}

void test_whitespace_crlf_and_final_newline() {
    MemoryManager memory = memory_from(" 1 , 2,3 \r\n4,5\r\n\n\n");
    require(memory.reference_string_count() == 2, "Linhas finais vazias contaram como strings.");
    MemoryManager no_newline = memory_from("1,2\n3,4");
    require(no_newline.reference_string_count() == 2, "Última linha sem quebra foi perdida.");
}

void test_malformed_input() {
    check_input_error("1,2\n\n3,4\n", 2);       // linha vazia no meio
    check_input_error("1,a,3\n", 1);            // não numérico
    check_input_error("1,2\n3,-1\n", 2);        // página negativa
    check_input_error("1,2,\n", 1);             // vírgula final
    check_input_error("1,,2\n", 1);             // campo vazio
    check_input_error("1 2\n", 1);              // separador errado
}

void test_input_io_errors() {
    bool rejected = false;
    try {
        MemoryManager memory("entradas/nao_existe.txt");
    } catch (const std::runtime_error& error) {
        rejected = std::string(error.what()).find("Não foi possível abrir") != std::string::npos;
    }
    require(rejected, "Arquivo inexistente não foi reportado.");
}

} // namespace

int main() {
    struct TestCase {
        const char* name;
        void (*run)();
    };
    const TestCase tests[] = {
        {"exemplo da especificação (7 e 15 faltas)", test_specification_example},
        {"pré-carga não conta como falta", test_preload_is_not_a_fault},
        {"vítima do LRU", test_lru_victim},
        {"regiões de 8 e 12 frames separadas", test_regions_are_separated},
        {"processo que nunca cabe", test_can_ever_fit},
        {"falha de alocação não altera a memória", test_failed_allocation_changes_nothing},
        {"release preserva as faltas", test_release_keeps_faults},
        {"LRU em escopo local", test_local_scope},
        {"distribuição das referências por ms", test_tick_distribution},
        {"run_tick após Scheduler::tick", test_tick_after_scheduler_tick},
        {"integração com o escalonador e preempção", test_scheduler_integration},
        {"run_tick sem memória alocada", test_run_tick_without_memory},
        {"espaços, CRLF e última linha sem quebra", test_whitespace_crlf_and_final_newline},
        {"entradas malformadas", test_malformed_input},
        {"erro de abertura", test_input_io_errors}
    };

    int failures = 0;
    for (const TestCase& test : tests) {
        try {
            test.run();
            std::cout << "[OK] " << test.name << '\n';
        } catch (const std::exception& error) {
            ++failures;
            std::cerr << "[FALHA] " << test.name << ": " << error.what() << '\n';
        }
    }
    const std::size_t total = sizeof(tests) / sizeof(tests[0]);
    std::cout << total - failures << '/' << total << " testes aprovados.\n";
    return failures == 0 ? 0 : 1;
}
