#include "entrada_processos.hpp"
#include <iostream>
#include <sstream>
#include <stdexcept>

void require(bool value, const char* reason) {
    if (!value) throw std::runtime_error(reason);
}

int main() {
    std::istringstream input(" 8, 2, 3, 4, 1, 0, 1, 1 \r\n2,0,2,8,0,0,0,0\r\n\n");
    const auto processes = read_processes(input);
    require(processes.size() == 2, "Quantidade incorreta.");
    require(processes[0].pid == 0 && processes[1].pid == 1, "PIDs não seguem a entrada.");
    require(processes[0].arrival_ms == 8 && processes[0].base_priority == 2 &&
            processes[0].remaining_ms == 3 && processes[0].frames == 4,
            "PCB foi inicializado incorretamente.");
    require(processes[0].resources.printer && !processes[0].resources.scanner &&
            processes[0].resources.modem && processes[0].resources.sata, "Pedidos incorretos.");
    require(read_processes("entradas/processes.txt").size() == 2, "Exemplo não foi lido.");
    std::istringstream empty("");
    require(read_processes(empty).empty(), "Entrada vazia criou processo.");
    std::istringstream no_newline("0,1,1,13,0,0,0,0");
    require(read_processes(no_newline)[0].frames == 13, "Pedido impossível deve chegar à rejeição.");

    const char* invalid[] = {
        "0,1,1,1,0,0,0", "0,1,1,1,0,0,0,0,0", "0,1,1,1,0,0,0,0,",
        "0,1,1,1,0,,0,0", "0,1,1x,1,0,0,0,0", "0,1,1 2,1,0,0,0,0",
        "-1,1,1,1,0,0,0,0", "0,4,1,1,0,0,0,0", "0,-1,1,1,0,0,0,0",
        "0,1,0,1,0,0,0,0", "0,1,-1,1,0,0,0,0", "0,1,1,0,0,0,0,0",
        "0,1,1,1,2,0,0,0", "0,1,1,1,0,0,-1,0", "0,0,1,1,0,1,0,0",
        "999999999999999999,1,1,1,0,0,0,0", "\n0,1,1,1,0,0,0,0"
    };
    for (const char* line : invalid) {
        std::istringstream bad(line);
        bool rejected = false;
        try { read_processes(bad); }
        catch (const std::runtime_error& error) {
            rejected = std::string(error.what()).find("linha 1:") != std::string::npos;
        }
        require(rejected, "Entrada inválida não foi rejeitada com linha.");
    }
    std::istringstream bad_line("0,1,1,1,0,0,0,0\n\n0,1,1,1,0,0,0,0");
    bool rejected = false;
    try { read_processes(bad_line); }
    catch (const std::runtime_error& error) {
        rejected = std::string(error.what()).find("linha 2:") != std::string::npos;
    }
    require(rejected, "Linha interna vazia deslocou PIDs.");
    std::istringstream broken("0,1,1,1,0,0,0,0");
    broken.setstate(std::ios::badbit);
    rejected = false;
    try { read_processes(broken); } catch (const std::runtime_error&) { rejected = true; }
    require(rejected, "Falha de leitura foi ignorada.");
    rejected = false;
    try { read_processes("entradas/__inexistente__.txt"); }
    catch (const std::runtime_error&) { rejected = true; }
    require(rejected, "Arquivo inexistente foi aceito.");
    std::cout << "[OK] Leitura de processos: PCB, campos, limites, linhas e erros de E/S.\n";
}
