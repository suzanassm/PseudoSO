#ifndef PSEUDO_SO_DESPACHANTE_HPP
#define PSEUDO_SO_DESPACHANTE_HPP

#include "fila.hpp"
#include "memoria.hpp"
#include "recursos.hpp"
#include <cstddef>
#include <ostream>
#include <vector>

// Preserva PID == índice e processos finalizados na tabela compartilhada.
class Dispatcher {
public:
    Dispatcher(std::vector<Process>& processes, MemoryManager& memory,
               ResourceManager& resources, std::ostream& output);
    void run(); // Uma execução por instância.
    long long elapsed_ms() const;

private:
    void admit_arrivals();
    void admit_waiting();
    void execute_tick(int pid);
    void print_process(const Process& process);

    std::vector<Process>& processes;
    MemoryManager& memory;
    ResourceManager& resources;
    std::ostream& output;
    Scheduler scheduler;
    std::vector<int> arrivals;
    std::size_t next_arrival = 0;
    long long clock_ms = 0;
    bool started = false;
};

#endif
