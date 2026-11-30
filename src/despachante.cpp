#include "despachante.hpp"
#include <algorithm>
#include <stdexcept>

Dispatcher::Dispatcher(std::vector<Process>& processes, MemoryManager& memory,
                       ResourceManager& resources, std::ostream& output)
    : processes(processes), memory(memory), resources(resources), output(output),
      scheduler(processes) {
    if (memory.reference_string_count() != processes.size()) {
        throw std::runtime_error("É necessária uma string de referência por processo.");
    }
    for (std::size_t i = 0; i < processes.size(); ++i) {
        const Process& p = processes[i];
        const ResourceRequest& r = p.resources;
        if (p.pid < 0 || static_cast<std::size_t>(p.pid) != i || p.state != State::NEW ||
            p.arrival_ms < 0 || p.priority < RT_PRIORITY || p.priority > LOW_USER_PRIORITY ||
            p.base_priority != p.priority || p.cpu_ms <= 0 || p.remaining_ms != p.cpu_ms ||
            p.frames <= 0 || (p.is_realtime() && (r.printer || r.scanner || r.modem || r.sata))) {
            throw std::runtime_error("Tabela de processos inválida para o despachante.");
        }
        arrivals.push_back(p.pid);
    }
    // Ordena só os PIDs: nunca reordena a tabela usada pelos outros módulos.
    std::stable_sort(arrivals.begin(), arrivals.end(), [&](int a, int b) {
        return processes[a].arrival_ms < processes[b].arrival_ms;
    });
}

void Dispatcher::admit_arrivals() {
    while (next_arrival < arrivals.size()) {
        Process& p = processes[arrivals[next_arrival]];
        if (p.arrival_ms > clock_ms) break;
        if (!memory.can_ever_fit(p)) {
            p.state = State::REJECTED;
            output << "P" << p.pid << " REJECTED (pedido de memória excede a região).\n";
        } else if (!scheduler.enqueue_global(p.pid)) {
            // A tabela já foi validada: resta apenas aguardar uma vaga ativa.
            break;
        }
        ++next_arrival;
    }
}

void Dispatcher::admit_waiting() {
    // admit() altera a fila global; a cópia preserva a iteração.
    const std::deque<int> waiting = scheduler.global();
    for (int pid : waiting) {
        Process& p = processes[pid];
        if (!memory.can_allocate(p) || !resources.can_allocate(p)) continue;
        if (!resources.allocate(p)) continue;
        try {
            if (!memory.allocate(p)) {
                resources.release(pid);
                continue;
            }
        } catch (...) {
            resources.release(pid);
            throw;
        }
        scheduler.admit(pid);
    }
}

void Dispatcher::print_process(const Process& p) {
    output << "dispatcher =>\n"
           << "  PID: " << p.pid << "\n  frames: " << p.frames
           << "\n  priority: " << p.priority << "\n  time: " << p.cpu_ms
           << "\n  printers: " << p.resources.printer
           << "\n  scanners: " << p.resources.scanner
           << "\n  modems: " << p.resources.modem
           << "\n  drives: " << p.resources.sata << "\n\n"
           << "process " << p.pid << " =>\nP" << p.pid << " STARTED\n";
}

void Dispatcher::execute_tick(int pid) {
    Process& p = processes[pid];
    if (p.remaining_ms == p.cpu_ms) print_process(p);
    memory.run_tick(p);
    output << "P" << pid << " instruction "
           << p.cpu_ms - p.remaining_ms + 1 << '\n';
    if (scheduler.tick()) {
        memory.release(pid);
        resources.release(pid);
        // Mensagem ilustrativa do enunciado; não envia sinal ao SO hospedeiro.
        output << "P" << pid << " return SIGINT\n\n";
    }
}

void Dispatcher::run() {
    if (started) throw std::logic_error("O despachante já foi executado.");
    started = true;
    while (next_arrival < arrivals.size() || scheduler.has_work()) {
        admit_arrivals();
        admit_waiting();
        const int pid = scheduler.pick_next();
        if (pid != NO_PID) {
            execute_tick(pid);
            ++clock_ms;
        } else if (scheduler.has_work()) {
            throw std::logic_error("Processos aguardam recursos sem possibilidade de progresso.");
        } else if (next_arrival < arrivals.size()) {
            // Intervalo ocioso: salta até a próxima chegada sem espera real.
            clock_ms = processes[arrivals[next_arrival]].arrival_ms;
        }
    }
}

long long Dispatcher::elapsed_ms() const {
    return clock_ms;
}
