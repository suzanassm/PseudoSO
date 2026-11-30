#include "arquivos.hpp"
#include "despachante.hpp"
#include "entrada_processos.hpp"
#include <iostream>
#include <sstream>
#include <stdexcept>

void require(bool value, const char* reason) {
    if (!value) throw std::runtime_error(reason);
}

void test_example() {
    auto processes = read_processes("entradas/processes.txt");
    MemoryManager memory("entradas/string.txt");
    ResourceManager resources;
    std::ostringstream output;
    Dispatcher dispatcher(processes, memory, resources, output);
    dispatcher.run();
    require(dispatcher.elapsed_ms() == 10, "Chegadas futuras não foram respeitadas.");
    require(memory.page_faults(0) == 7 && memory.page_faults(1) == 15, "Faltas do exemplo incorretas.");
    require(memory.free_frames(true) == RT_FRAMES, "Frames não foram liberados.");
    for (const Process& p : processes) require(p.state == State::FINISHED, "Processo não terminou.");
    FileSystem files("entradas/file.txt");
    const auto results = files.execute_all(processes);
    require(results.size() == 5 && results[4].success, "Arquivos não aceitaram a tabela final.");
    require(std::string(files.disk_map().begin(), files.disk_map().end()) == "DDDY0ZZZEE",
            "Mapa final incorreto.");
    bool rejected = false;
    try { dispatcher.run(); } catch (const std::logic_error&) { rejected = true; }
    require(rejected, "Despachante executou duas vezes.");
}

void test_resource_lifetime_and_memory_wait() {
    // P0 perde a CPU para P1, mas conserva o scanner. P2 só pode iniciar
    // depois de P0 terminar. P3 cabe em E/S, mas aguarda os frames de P0.
    std::vector<Process> processes = {
        Process(0,0,1,3,10,{false,true,false,false}), Process(1,0,1,2,2),
        Process(2,0,1,1,1,{false,true,false,false}), Process(3,0,1,1,3)};
    std::istringstream strings("1,2,3\n1,2\n1,2\n1,2\n");
    MemoryManager memory(strings);
    ResourceManager resources;
    std::ostringstream output;
    Dispatcher dispatcher(processes, memory, resources, output);
    dispatcher.run();
    const std::string text = output.str();
    require(text.find("P1 STARTED") < text.find("P0 return SIGINT"), "Não houve preempção.");
    require(text.find("P2 STARTED") > text.find("P0 return SIGINT"), "Scanner foi liberado na preempção.");
    require(text.find("P3 STARTED") > text.find("P0 return SIGINT"), "Processo entrou sem memória.");
    require(text.find("P0 STARTED", text.find("P0 STARTED") + 1) == std::string::npos,
            "Retomada foi anunciada como criação.");
    require(dispatcher.elapsed_ms() == 7, "Tempo de CPU incorreto.");
    require(memory.free_frames(false) == USER_FRAMES &&
            resources.owner(Device::SCANNER) == NO_PID, "Recursos não foram liberados.");
}

void test_arrival_order_and_rejection() {
    std::vector<Process> processes = {
        Process(0,8,0,1,1), Process(1,2,0,1,1), Process(2,0,1,1,13)};
    std::istringstream strings("1\n1\n1\n");
    MemoryManager memory(strings);
    ResourceManager resources;
    std::ostringstream output;
    Dispatcher dispatcher(processes, memory, resources, output);
    dispatcher.run();
    require(processes[2].state == State::REJECTED, "Pedido impossível ficou esperando.");
    require(processes[0].pid == 0 && processes[1].pid == 1, "Tabela foi reordenada.");
    require(output.str().find("P1 STARTED") < output.str().find("P0 STARTED"), "Chegadas fora de ordem falharam.");
    require(dispatcher.elapsed_ms() == 9, "Intervalo ocioso incorreto.");
}

void test_file_operations_after_rejection() {
    // Usuário com 13 frames e tempo real com 9 nunca cabem nas suas regiões.
    std::istringstream process_input(
        "0,1,1,13,0,0,0,0\n0,0,1,9,0,0,0,0\n"
        "0,1,1,1,0,0,0,0\n0,0,1,1,0,0,0,0\n");
    auto processes = read_processes(process_input);
    std::istringstream strings("1\n1\n1\n1\n");
    MemoryManager memory(strings);
    ResourceManager resources;
    std::ostringstream output;
    Dispatcher dispatcher(processes, memory, resources, output);
    dispatcher.run();
    require(processes[0].state == State::REJECTED &&
            processes[1].state == State::REJECTED, "Pedidos impossíveis não foram rejeitados.");
    require(processes[2].state == State::FINISHED &&
            processes[3].state == State::FINISHED, "Processos válidos não finalizaram.");

    // Operações rejeitadas não reservam nomes/blocos nem interrompem o lote.
    std::istringstream file_input(
        "6\n1\nX,4,2\n0,0,A,2\n2,0,A,2\n1,1,X\n2,1,X\n3,1,X\n"
        "1,1,A\n2,1,A\n3,0,B,3\n0,1,B\n2,0,C,1\n");
    FileSystem files(file_input);
    const auto results = files.execute_all(processes);
    const bool expected[] = {false, true, false, false, true, false, true, true, false, true};
    require(results.size() == sizeof(expected) / sizeof(expected[0]),
            "Quantidade de resultados incorreta após rejeição.");
    for (std::size_t i = 0; i < results.size(); ++i) {
        require(results[i].number == i + 1, "A rejeição alterou a ordem das operações.");
        require(results[i].success == expected[i], "Resultado de operação incorreto após rejeição.");
    }
    for (std::size_t i : {0, 2, 5, 8}) {
        require(results[i].message.find("rejeitado") != std::string::npos,
                "Operação recusada não explicou a rejeição do processo.");
    }
    require(std::string(files.disk_map().begin(), files.disk_map().end()) == "BBBC00",
            "Operações rejeitadas ou permissões após término alteraram o disco.");
}

void test_capacity() {
    std::vector<Process> processes;
    std::string strings;
    for (int pid = 0; pid < MAX_PROCESS + 1; ++pid) {
        processes.emplace_back(pid, 0, 1, 1, 1);
        strings += "1\n";
    }
    std::istringstream input(strings);
    MemoryManager memory(input);
    ResourceManager resources;
    std::ostringstream output;
    Dispatcher dispatcher(processes, memory, resources, output);
    dispatcher.run();
    for (const Process& p : processes) require(p.state == State::FINISHED, "Vaga ativa não foi reutilizada.");
    require(dispatcher.elapsed_ms() == MAX_PROCESS + 1, "Tempo incorreto ao exceder capacidade ativa.");
}

void test_invalid_table_and_empty() {
    ResourceManager resources;
    std::ostringstream output;
    std::vector<Process> empty;
    std::istringstream no_strings("");
    MemoryManager memory(no_strings);
    Dispatcher dispatcher(empty, memory, resources, output);
    dispatcher.run();
    require(dispatcher.elapsed_ms() == 0, "Entrada vazia consumiu CPU.");
    std::vector<Process> processes = {Process(0,0,1,1,1)};
    bool rejected = false;
    try { Dispatcher invalid(processes, memory, resources, output); }
    catch (const std::runtime_error&) { rejected = true; }
    require(rejected, "Quantidade de strings incompatível foi aceita.");
    std::istringstream one_string("1");
    MemoryManager one(one_string);
    processes[0].pid = 9;
    rejected = false;
    try { Dispatcher invalid(processes, one, resources, output); }
    catch (const std::runtime_error&) { rejected = true; }
    require(rejected, "PID fora do índice foi aceito.");
}

int main() {
    test_example();
    test_resource_lifetime_and_memory_wait();
    test_arrival_order_and_rejection();
    test_file_operations_after_rejection();
    test_capacity();
    test_invalid_table_and_empty();
    std::cout << "[OK] Despachante: exemplo completo, E/S, memória, chegadas, rejeição e capacidade.\n";
}
