#include "arquivos.hpp"
#include "despachante.hpp"
#include "entrada_processos.hpp"
#include <exception>
#include <iostream>

int main(int argc, char* argv[]) {
    if (argc != 4) {
        std::cerr << "Uso: " << argv[0] << " processes.txt files.txt string.txt\n";
        return 1;
    }
    try {
        std::vector<Process> processes = read_processes(argv[1]);
        FileSystem files(argv[2]);
        MemoryManager memory(argv[3]);
        ResourceManager resources;
        Dispatcher dispatcher(processes, memory, resources, std::cout);
        dispatcher.run();

        std::cout << "Sistema de arquivos =>\n";
        for (const FileOperationResult& result : files.execute_all(processes)) {
            std::cout << "Operação " << result.number << " => "
                      << (result.success ? "Sucesso" : "Falha") << '\n'
                      << result.message << "\n\n";
        }
        std::cout << "Mapa de ocupação do disco:\n";
        for (char block : files.disk_map()) std::cout << block << ' ';
        std::cout << "\n\nNúmero de Faltas de Páginas por processo:\n";
        for (const Process& process : processes) {
            std::cout << 'P' << process.pid << " = " << memory.page_faults(process.pid)
                      << " faltas de páginas\n";
        }
    } catch (const std::exception& error) {
        std::cerr << "Erro: " << error.what() << '\n';
        return 1;
    }
    return 0;
}
