#include "fila.hpp"
#include <cassert>
#include <iostream>
#include <vector>

// Insere e admite um processo valido, simulando a acao do despachante
void admit_process(Scheduler& scheduler, int pid){
    bool inserted = scheduler.enqueue_global(pid);
    assert(inserted);
    scheduler.admit(pid);
}

// Executa um quantum e verifica o PID selecionado
// Retorna true se o processo terminou neste tick
bool run_tick(Scheduler& scheduler, int expected_pid){
    int pid = scheduler.pick_next();
    assert(pid == expected_pid);
    return scheduler.tick();
}

// Verifica processos e admissao em cenarios independentes
void test_processes_and_admission(){
    // Inicializacao do PCB
    {
        Process p(0, 2, 1, 5, 4, {true, false, true, false});
        assert(p.pid == 0 && p.arrival_ms == 2);
        assert(p.priority == 1 && p.base_priority == 1);
        assert(p.cpu_ms == 5 && p.remaining_ms == 5 && p.frames == 4);
        assert(p.state == State::NEW && p.wait_ms == 0);
        assert(p.resources.printer && !p.resources.scanner);
        assert(p.resources.modem && !p.resources.sata);
        assert(!p.is_realtime());
        Process rt(1, 0, 0, 1, 1);
        assert(rt.is_realtime());
    }

    // Admissao e transicoes de estado
    {
        std::vector<Process> table = {{0, 0, 1, 3, 2}};
        Scheduler scheduler(table);
        scheduler.admit(0); // Nao admite um processo que ainda nao chegou.
        assert(table[0].state == State::NEW);
        bool inserted = scheduler.enqueue_global(0);
        assert(inserted && table[0].state == State::WAITING);
        assert(scheduler.global().size() == 1 && scheduler.global().front() == 0);
        assert(scheduler.has_work());
        int pid = scheduler.pick_next();
        assert(pid == NO_PID); // WAITING ainda nao pode executar.
        scheduler.admit(0);
        scheduler.admit(0); // Uma segunda admissao nao deve duplicar o PID.
        assert(table[0].state == State::READY && scheduler.global().empty());
        pid = scheduler.pick_next();
        assert(pid == 0 && table[0].state == State::RUNNING);
    }

    // Insercoes duplicadas em todos os estados
    {
        std::vector<Process> table = {{0, 0, 1, 1, 1}};
        Scheduler scheduler(table);
        bool inserted = scheduler.enqueue_global(0);
        assert(inserted);
        inserted = scheduler.enqueue_global(0);
        assert(!inserted && scheduler.global().size() == 1);
        scheduler.admit(0);
        inserted = scheduler.enqueue_global(0);
        assert(!inserted);
        int pid = scheduler.pick_next();
        assert(pid == 0);
        inserted = scheduler.enqueue_global(0);
        assert(!inserted);
        bool finished = scheduler.tick();
        assert(finished);
        inserted = scheduler.enqueue_global(0);
        assert(!inserted && !scheduler.has_work());
    }

    // PID, prioridade e tempo invalidos
    {
        std::vector<Process> table = {{0,0,-1,1,1}, {1,0,4,1,1},
            {2,0,1,0,1}, {3,0,1,-1,1}, {4,0,1,1,1}};
        table[4].base_priority = 2;
        Scheduler scheduler(table);
        for(int pid : {-1, 5, 0, 1, 2, 3, 4}){
            bool inserted = scheduler.enqueue_global(pid);
            assert(!inserted);
        }
        scheduler.admit(-1);
        assert(!scheduler.has_work() && scheduler.global().empty());
        for(const Process& p : table) assert(p.state == State::NEW);
    }

    // Capacidade e reutilizacao de vagas
    {
        std::vector<Process> table;
        for(int pid = 0; pid <= MAX_PROCESS; pid++)
            table.emplace_back(pid, 0, 1, 1, 1);
        Scheduler scheduler(table, 0);
        for(int pid = 0; pid < MAX_PROCESS; pid++){
            bool inserted = scheduler.enqueue_global(pid);
            assert(inserted);
        }
        bool inserted = scheduler.enqueue_global(MAX_PROCESS);
        assert(!inserted);
        // Transferir para READY ou RUNNING nao libera uma vaga ativa.
        scheduler.admit(0);
        inserted = scheduler.enqueue_global(MAX_PROCESS);
        assert(!inserted);
        int pid = scheduler.pick_next();
        assert(pid == 0);
        inserted = scheduler.enqueue_global(MAX_PROCESS);
        assert(!inserted);
        bool finished = scheduler.tick();
        assert(finished);
        inserted = scheduler.enqueue_global(MAX_PROCESS);
        assert(inserted);
    }

    std::cout << "[OK] Processos e admissao (5 cenarios)\n";
}

// Verifica tempo real em cenarios independentes
void test_realtime(){
    // FIFO por ordem de admissao
    {
        std::vector<Process> table = {{0,0,0,2,1}, {1,0,0,3,1}};
        Scheduler scheduler(table);
        // A ordem FIFO depende da admissao, nao do valor do PID.
        admit_process(scheduler, 1);
        admit_process(scheduler, 0);
        for(int pid : {1,1,1,0,0}) run_tick(scheduler, pid);
        assert(!scheduler.has_work());
    }

    // Prioridade absoluta sobre usuarios
    {
        std::vector<Process> table = {{0,0,1,2,1}, {1,0,0,1,1}};
        Scheduler scheduler(table);
        admit_process(scheduler, 0);
        admit_process(scheduler, 1);
        for(int pid : {1,0,0}) run_tick(scheduler, pid);
        assert(!scheduler.has_work());
    }

    // Ausencia de preempcao com novas chegadas
    {
        std::vector<Process> table = {{0,0,0,3,1}, {1,1,0,1,1}, {2,1,1,1,1}};
        Scheduler scheduler(table);
        admit_process(scheduler, 0);
        bool finished = run_tick(scheduler, 0);
        assert(!finished && table[0].state == State::RUNNING);
        admit_process(scheduler, 1);
        admit_process(scheduler, 2);
        for(int pid : {0,0,1,2}) run_tick(scheduler, pid);
        assert(!scheduler.has_work());
    }

    std::cout << "[OK] Tempo real (3 cenarios)\n";
}

// Verifica escalonamento de usuario em cenarios independentes
void test_user_scheduling(){
    // Ordem das prioridades de usuario
    {
        std::vector<Process> table = {{0,0,3,1,1}, {1,0,2,1,1}, {2,0,1,1,1}};
        Scheduler scheduler(table, 0);
        for(int pid : {0,1,2}) admit_process(scheduler, pid);
        for(int pid : {2,1,0}) run_tick(scheduler, pid);
        assert(!scheduler.has_work());
    }

    // Quantum e chegada de tempo real
    {
        std::vector<Process> table = {{0,0,1,3,1}, {1,1,0,1,1}};
        Scheduler scheduler(table, 0);
        admit_process(scheduler, 0);
        bool finished = run_tick(scheduler, 0);
        assert(!finished && table[0].remaining_ms == 2);
        assert(table[0].state == State::READY);
        // Tempo real que chega apos o quantum recebe a CPU.
        admit_process(scheduler, 1);
        run_tick(scheduler, 1);
        assert(table[0].remaining_ms == 2);
        run_tick(scheduler, 0);
        assert(table[0].remaining_ms == 1);
        finished = run_tick(scheduler, 0);
        assert(finished && table[0].remaining_ms == 0);
    }

    // Realimentacao e preservacao da prioridade original
    {
        std::vector<Process> table = {{0,0,1,4,1}};
        Scheduler scheduler(table, 0);
        admit_process(scheduler, 0);
        for(int priority : {2,3,3}){
            bool finished = run_tick(scheduler, 0);
            assert(!finished && table[0].priority == priority);
            assert(table[0].base_priority == 1 && table[0].state == State::READY);
        }
        bool finished = run_tick(scheduler, 0);
        assert(finished && table[0].state == State::FINISHED);
    }

    // Round Robin combinado com realimentacao
    {
        std::vector<Process> table = {{0,0,1,4,1}, {1,0,2,3,1}};
        Scheduler scheduler(table, 0);
        admit_process(scheduler, 0);
        admit_process(scheduler, 1);
        for(int pid : {0,1,0,1,0,1,0}) run_tick(scheduler, pid);
        assert(!scheduler.has_work());
    }

    std::cout << "[OK] Escalonamento de usuario (4 cenarios)\n";
}

// Verifica aging e encerramento em cenarios independentes
void test_aging_and_completion(){
    // Aging de 5 ms e limite de prioridade
    {
        std::vector<Process> table = {{0,0,0,12,1}, {1,0,3,2,1}};
        Scheduler scheduler(table);
        admit_process(scheduler, 0);
        admit_process(scheduler, 1);
        for(int ms = 1; ms <= 12; ms++){
            run_tick(scheduler, 0);
            int expected_priority = ms < 5 ? 3 : (ms < 10 ? 2 : 1);
            assert(table[1].priority == expected_priority);
            assert(table[1].wait_ms == (ms < 10 ? ms % 5 : 0));
            assert(table[1].remaining_ms == 2 && table[1].state == State::READY);
        }
        run_tick(scheduler, 1);
        run_tick(scheduler, 1);
        assert(!scheduler.has_work());
    }

    // Promocao unica por tick
    {
        std::vector<Process> table = {{0,0,0,3,1}, {1,0,3,1,1}};
        Scheduler scheduler(table, 1);
        admit_process(scheduler, 0);
        admit_process(scheduler, 1);
        // Com limite de 1 ms, uma iteracao incorreta poderia promover duas vezes
        for(int priority : {2,1,1}){
            run_tick(scheduler, 0);
            assert(table[1].priority == priority && table[1].wait_ms == 0);
        }
        run_tick(scheduler, 1);
        assert(!scheduler.has_work());
    }

    // Aging desabilitado (zero e negativo)
    {
        for(int limit : {0,-1}){
            std::vector<Process> table = {{0,0,0,12,1}, {1,0,3,1,1}};
            Scheduler scheduler(table, limit);
            admit_process(scheduler, 0);
            admit_process(scheduler, 1);
            for(int ms = 0; ms < 12; ms++){
                run_tick(scheduler, 0);
                assert(table[1].priority == 3 && table[1].wait_ms == 0);
            }
            run_tick(scheduler, 1);
            assert(!scheduler.has_work());
        }
    }

    // CPU ociosa, termino e processos NEW
    {
        std::vector<Process> table = {{0,0,1,1,1}, {1,10,1,1,1}};
        Scheduler scheduler(table);
        assert(!scheduler.has_work()); // NEW nao conta como trabalho admitido.
        int pid = scheduler.pick_next();
        assert(pid == NO_PID);
        bool finished = scheduler.tick();
        assert(!finished);
        admit_process(scheduler, 0);
        finished = run_tick(scheduler, 0);
        assert(finished && table[0].state == State::FINISHED);
        assert(table[0].remaining_ms == 0 && table[1].state == State::NEW);
        assert(!scheduler.has_work());
        pid = scheduler.pick_next();
        assert(pid == NO_PID);
        finished = scheduler.tick();
        assert(!finished);
    }

    std::cout << "[OK] Aging e encerramento (4 cenarios)\n";
}

int main(){
    test_processes_and_admission();
    test_realtime();
    test_user_scheduling();
    test_aging_and_completion();

    std::cout << "\nTodos os 4 grupos passaram (16 cenarios)!\n";
    return 0;
}