#ifndef PSEUDO_SO_RECURSOS_HPP
#define PSEUDO_SO_RECURSOS_HPP

#include "processo.hpp"
#include <array>
#include <set>

enum class Device { SCANNER, PRINTER_1, PRINTER_2, MODEM, SATA_1, SATA_2 };

// Acesso sequencial pelo despachante; preempção de CPU não libera E/S.
class ResourceManager {
public:
    ResourceManager();
    bool can_allocate(const Process& process) const;
    // Reserva todos os pedidos ou não altera nada. Não admite duplicatas.
    bool allocate(const Process& process);
    void release(int pid);
    int owner(Device device) const;

private:
    bool select_devices(const Process& process, std::array<bool, 6>& selected) const;
    std::array<int, 6> owners;
    std::set<int> allocated;
};

#endif
