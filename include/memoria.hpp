#ifndef PSEUDO_SO_MEMORIA_HPP
#define PSEUDO_SO_MEMORIA_HPP

#include "processo.hpp"
#include <cstddef>
#include <istream>
#include <list>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

const int TOTAL_FRAMES = 20;                        // 20 frames de 1 KB
const int RT_FRAMES = 8;                            // frames 0..7: tempo real
const int USER_FRAMES = TOTAL_FRAMES - RT_FRAMES;   // frames 8..19: usuário

// Simula memória virtual com paginação e substituição LRU em escopo local.
// Não modifica a tabela de processos nem escreve no terminal; o despachante
// consulta as faltas de página e imprime os resultados.
//
// Ciclo de uso pelo despachante, para cada processo:
//   chegada   -> can_ever_fit()  (false: marcar REJECTED)
//   admissão  -> can_allocate()  e, se a E/S também estiver livre, allocate()
//   cada ms   -> run_tick()      (antes ou depois de Scheduler::tick())
//   término   -> release()
//   no final  -> page_faults()
class MemoryManager {
public:
    // Lê as strings de referência; a linha i pertence ao processo de PID i.
    // Entrada inválida ou erro de leitura lança std::runtime_error.
    explicit MemoryManager(const std::string& input_path);
    explicit MemoryManager(std::istream& input);

    // A cópia é proibida: a lista do LRU e o mapa de posições guardam
    // iteradores, que numa cópia continuariam apontando para o original.
    MemoryManager(const MemoryManager&) = delete;
    MemoryManager& operator=(const MemoryManager&) = delete;
    MemoryManager(MemoryManager&&) = default;
    MemoryManager& operator=(MemoryManager&&) = default;

    // Permite ao despachante conferir se há uma string por processo.
    std::size_t reference_string_count() const;

    // Indica se o processo caberia com a sua região totalmente livre e se
    // possui string de referência. Se false, nunca poderá ser admitido.
    bool can_ever_fit(const Process& process) const;

    // Indica se há frames livres suficientes agora. Não altera nada.
    bool can_allocate(const Process& process) const;

    // Reserva os frames na região do processo e pré-carrega a primeira
    // página da string, sem contar falta. Retorna false sem alterar nada
    // se can_allocate() for false.
    bool allocate(const Process& process);

    // Devolve os frames à região. As faltas continuam registradas.
    void release(int pid);

    // Referencia as páginas que correspondem a 1 ms de CPU, de modo que a
    // string termine junto com o tempo de CPU do processo, mesmo com
    // preempções. Lança std::logic_error se o processo não tiver memória.
    void run_tick(const Process& process);

    // Faltas de página do processo; 0 se ele nunca foi alocado.
    int page_faults(int pid) const;

    // Consultas usadas nos testes e na depuração.
    int frame_owner(int frame) const;        // NO_PID se o frame estiver livre
    int free_frames(bool realtime) const;

private:
    // Espaço de endereçamento de um processo: sua tabela de páginas e a
    // ordem de uso das páginas carregadas.
    struct AddressSpace {
        std::vector<int> frames;                    // frames reservados
        std::vector<int> empty_frames;              // reservados e vazios
        std::unordered_map<int, int> page_table;    // página -> frame
        std::list<int> lru_order;                   // frente = menos recente
        std::unordered_map<int, std::list<int>::iterator> lru_position;
        std::size_t next_reference = 0;             // próxima da string
    };

    void read_input(std::istream& input);
    std::vector<int> read_reference_string(const std::string& line,
                                           std::size_t line_number) const;
    std::vector<int> find_free_frames(bool realtime, int count) const;
    void reference(int pid, AddressSpace& space, int page);
    void load_page(AddressSpace& space, int page);
    int take_frame_for_load(AddressSpace& space);

    std::vector<std::vector<int>> reference_strings;
    std::vector<int> owners = std::vector<int>(TOTAL_FRAMES, NO_PID);
    std::map<int, AddressSpace> spaces;     // processos com memória alocada
    std::map<int, int> faults;              // mantido após release()
};

#endif
