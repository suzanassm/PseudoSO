#ifndef PSEUDO_SO_ENTRADA_PROCESSOS_HPP
#define PSEUDO_SO_ENTRADA_PROCESSOS_HPP

#include "processo.hpp"
#include <istream>
#include <string>
#include <vector>

// Pedidos de frames maiores que a região são rejeitados pelo despachante.
std::vector<Process> read_processes(std::istream& input);
std::vector<Process> read_processes(const std::string& input_path);

#endif
