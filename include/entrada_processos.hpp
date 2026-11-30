#ifndef PSEUDO_SO_ENTRADA_PROCESSOS_HPP
#define PSEUDO_SO_ENTRADA_PROCESSOS_HPP

#include "processo.hpp"
#include <istream>
#include <string>
#include <vector>

// PID corresponde à linha (a partir de zero). Erros lançam runtime_error
// com o número da linha. Linhas vazias finais são toleradas, internas não.
// Frames positivos que excedam a região serão rejeitados pelo despachante.
std::vector<Process> read_processes(std::istream& input);
std::vector<Process> read_processes(const std::string& input_path);

#endif
