#include "memoria.hpp"
#include <fstream>
#include <iterator>
#include <sstream>
#include <stdexcept>

namespace {

// Funções de leitura locais. O módulo de arquivos mantém as suas próprias
// em arquivos.cpp; cada módulo interpreta a sua entrada de forma independente.

// Remove espaços, tabulações e quebras de linha (inclusive '\r') das pontas.
std::string trim(const std::string& text) {
    const std::size_t first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return "";
    const std::size_t last = text.find_last_not_of(" \t\r\n");
    return text.substr(first, last - first + 1);
}

// Divide nas vírgulas preservando campos vazios, para que uma vírgula final
// ou dupla seja rejeitada em vez de ignorada.
std::vector<std::string> split_fields(const std::string& line) {
    std::vector<std::string> fields;
    std::size_t start = 0;
    while (true) {
        const std::size_t comma = line.find(',', start);
        const std::size_t end = comma == std::string::npos ? line.size() : comma;
        fields.push_back(trim(line.substr(start, end - start)));
        if (comma == std::string::npos) return fields;
        start = comma + 1;
    }
}

// Converte o campo inteiro; false se sobrar qualquer caractere.
bool parse_integer(const std::string& field, int& value) {
    std::istringstream input(field);
    int parsed;
    if (!(input >> parsed)) return false;
    input >> std::ws;
    if (!input.eof()) return false;
    value = parsed;
    return true;
}

std::runtime_error input_error(std::size_t line_number,
                               const std::string& reason) {
    return std::runtime_error("Entrada de strings de referência, linha " +
                              std::to_string(line_number) + ": " + reason);
}

// Quantidade de frames da região a que o processo tem direito.
int region_size(bool realtime) {
    return realtime ? RT_FRAMES : USER_FRAMES;
}

} // namespace

// ---------------------------------------------------------------------------
// Leitura da entrada
// ---------------------------------------------------------------------------

MemoryManager::MemoryManager(const std::string& input_path) {
    std::ifstream input(input_path);
    if (!input) {
        throw std::runtime_error(
            "Não foi possível abrir a entrada de strings de referência: " + input_path);
    }
    read_input(input);
}

MemoryManager::MemoryManager(std::istream& input) {
    read_input(input);
}

void MemoryManager::read_input(std::istream& input) {
    std::vector<std::string> lines;
    std::string line;
    while (std::getline(input, line)) lines.push_back(line);
    if (input.bad() || !input.eof()) {
        throw input_error(lines.size() + 1, "falha durante a leitura.");
    }

    // Linhas em branco no fim do arquivo são toleradas; no meio, deslocariam
    // a correspondência entre linha e PID, então são rejeitadas.
    while (!lines.empty() && trim(lines.back()).empty()) lines.pop_back();

    for (std::size_t index = 0; index < lines.size(); ++index) {
        reference_strings.push_back(read_reference_string(lines[index], index + 1));
    }
}

std::vector<int> MemoryManager::read_reference_string(
    const std::string& line, std::size_t line_number) const {
    if (trim(line).empty()) {
        throw input_error(line_number, "linha vazia; cada processo precisa de uma string.");
    }
    std::vector<int> pages;
    for (const std::string& field : split_fields(line)) {
        int page;
        if (!parse_integer(field, page)) {
            throw input_error(line_number, "página inválida: '" + field + "'.");
        }
        if (page < 0) {
            throw input_error(line_number, "página negativa: '" + field + "'.");
        }
        pages.push_back(page);
    }
    return pages;
}

std::size_t MemoryManager::reference_string_count() const {
    return reference_strings.size();
}

// ---------------------------------------------------------------------------
// Alocação e liberação
// ---------------------------------------------------------------------------

std::vector<int> MemoryManager::find_free_frames(bool realtime, int count) const {
    // A região é escolhida pelo tipo do processo: tempo real só enxerga os
    // frames 0..7 e usuário só enxerga os frames 8..19.
    const int first = realtime ? 0 : RT_FRAMES;
    const int last = realtime ? RT_FRAMES : TOTAL_FRAMES;

    std::vector<int> found;
    for (int frame = first; frame < last && static_cast<int>(found.size()) < count; ++frame) {
        if (owners[frame] == NO_PID) found.push_back(frame);
    }
    return found;
}

bool MemoryManager::can_ever_fit(const Process& process) const {
    const bool has_string = process.pid >= 0 &&
        static_cast<std::size_t>(process.pid) < reference_strings.size();
    return has_string && process.frames > 0 &&
           process.frames <= region_size(process.is_realtime());
}

bool MemoryManager::can_allocate(const Process& process) const {
    if (!can_ever_fit(process) || spaces.count(process.pid) != 0) return false;
    const std::vector<int> frames = find_free_frames(process.is_realtime(), process.frames);
    return static_cast<int>(frames.size()) == process.frames;
}

bool MemoryManager::allocate(const Process& process) {
    if (!can_allocate(process)) return false;

    AddressSpace& space = spaces[process.pid];
    space.frames = find_free_frames(process.is_realtime(), process.frames);
    for (int frame : space.frames) owners[frame] = process.pid;
    // Consumidos do fim para o começo, preenchendo em ordem crescente.
    space.empty_frames.assign(space.frames.rbegin(), space.frames.rend());
    faults[process.pid] = 0;

    // Pré-carga de uma página: a primeira referência já está na memória.
    const std::vector<int>& pages = reference_strings[process.pid];
    if (!pages.empty()) {
        load_page(space, pages.front());
        space.next_reference = 1;
    }
    return true;
}

void MemoryManager::release(int pid) {
    const auto space = spaces.find(pid);
    if (space == spaces.end()) return;
    for (int frame : space->second.frames) owners[frame] = NO_PID;
    spaces.erase(space);
}

// ---------------------------------------------------------------------------
// Execução e substituição LRU local
// ---------------------------------------------------------------------------

void MemoryManager::run_tick(const Process& process) {
    const auto found = spaces.find(process.pid);
    if (found == spaces.end()) {
        throw std::logic_error("O processo " + std::to_string(process.pid) +
                               " não possui memória alocada.");
    }
    AddressSpace& space = found->second;
    const std::vector<int>& pages = reference_strings[process.pid];

    // Divide as referências restantes pelo tempo restante, arredondando para
    // cima. Assim a string termina no último ms do processo, mesmo que ele
    // seja preemptado. O mínimo de 1 ms cobre a chamada após
    // Scheduler::tick(), quando remaining_ms já pode ter chegado a zero.
    const std::size_t remaining_pages = pages.size() - space.next_reference;
    const std::size_t remaining_ms = process.remaining_ms > 0
        ? static_cast<std::size_t>(process.remaining_ms) : 1;
    const std::size_t count = (remaining_pages + remaining_ms - 1) / remaining_ms;

    for (std::size_t i = 0; i < count; ++i) {
        reference(process.pid, space, pages[space.next_reference]);
        ++space.next_reference;
    }
}

void MemoryManager::reference(int pid, AddressSpace& space, int page) {
    const auto position = space.lru_position.find(page);
    if (position != space.lru_position.end()) {
        // Acerto: a página passa a ser a mais recente, em O(1).
        space.lru_order.splice(space.lru_order.end(), space.lru_order, position->second);
        return;
    }
    ++faults[pid];
    load_page(space, page);
}

void MemoryManager::load_page(AddressSpace& space, int page) {
    const int frame = take_frame_for_load(space);
    space.page_table[page] = frame;
    space.lru_order.push_back(page);
    space.lru_position[page] = std::prev(space.lru_order.end());
}

int MemoryManager::take_frame_for_load(AddressSpace& space) {
    if (!space.empty_frames.empty()) {
        const int frame = space.empty_frames.back();
        space.empty_frames.pop_back();
        return frame;
    }
    // Escopo local: a vítima é a página menos recente do próprio processo.
    const int victim = space.lru_order.front();
    space.lru_order.pop_front();
    space.lru_position.erase(victim);
    const int frame = space.page_table[victim];
    space.page_table.erase(victim);
    return frame;
}

// ---------------------------------------------------------------------------
// Consultas
// ---------------------------------------------------------------------------

int MemoryManager::page_faults(int pid) const {
    const auto found = faults.find(pid);
    return found == faults.end() ? 0 : found->second;
}

int MemoryManager::frame_owner(int frame) const {
    return owners.at(static_cast<std::size_t>(frame));
}

int MemoryManager::free_frames(bool realtime) const {
    return static_cast<int>(find_free_frames(realtime, TOTAL_FRAMES).size());
}
