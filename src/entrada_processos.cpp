#include "entrada_processos.hpp"
#include <fstream>
#include <limits>
#include <sstream>
#include <stdexcept>

namespace {
std::runtime_error input_error(std::size_t line, const std::string& reason) {
    return std::runtime_error("Entrada de processos, linha " +
                              std::to_string(line) + ": " + reason);
}

bool blank(const std::string& line) {
    return line.find_first_not_of(" \t\r\n") == std::string::npos;
}

Process parse_process(const std::string& line, int pid, std::size_t number) {
    std::vector<int> values;
    std::size_t start = 0;
    while (true) {
        const std::size_t comma = line.find(',', start);
        std::istringstream field(line.substr(start, comma == std::string::npos
                                                   ? comma : comma - start));
        int value;
        if (!(field >> value)) throw input_error(number, "inteiro inválido ou campo vazio.");
        field >> std::ws;
        if (!field.eof()) throw input_error(number, "caracteres após o inteiro.");
        values.push_back(value);
        if (comma == std::string::npos) break;
        start = comma + 1;
    }
    if (values.size() != 8) throw input_error(number, "são necessários oito campos.");
    if (values[0] < 0 || values[1] < RT_PRIORITY || values[1] > LOW_USER_PRIORITY ||
        values[2] <= 0 || values[3] <= 0) {
        throw input_error(number, "chegada, prioridade, CPU ou frames inválidos.");
    }
    bool requested = false;
    for (std::size_t i = 4; i < values.size(); ++i) {
        if (values[i] != 0 && values[i] != 1) {
            throw input_error(number, "pedidos de E/S devem ser 0 ou 1.");
        }
        requested = requested || values[i] == 1;
    }
    if (values[1] == RT_PRIORITY && requested) {
        throw input_error(number, "tempo real não pode solicitar E/S.");
    }
    return Process(pid, values[0], values[1], values[2], values[3],
                   {values[4] != 0, values[5] != 0, values[6] != 0, values[7] != 0});
}
} // namespace

std::vector<Process> read_processes(std::istream& input) {
    std::vector<std::string> lines;
    std::string line;
    while (std::getline(input, line)) lines.push_back(line);
    if (input.bad() || !input.eof()) throw input_error(lines.size() + 1, "falha de leitura.");
    while (!lines.empty() && blank(lines.back())) lines.pop_back();
    std::vector<Process> processes;
    for (std::size_t i = 0; i < lines.size(); ++i) {
        if (i > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
            throw input_error(i + 1, "quantidade de processos excede os PIDs disponíveis.");
        }
        processes.push_back(parse_process(lines[i], static_cast<int>(i), i + 1));
    }
    return processes;
}

std::vector<Process> read_processes(const std::string& input_path) {
    std::ifstream input(input_path);
    if (!input) throw std::runtime_error("Não foi possível abrir a entrada de processos: " + input_path);
    return read_processes(input);
}
