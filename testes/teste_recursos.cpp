#include "recursos.hpp"
#include <iostream>
#include <stdexcept>

void require(bool value, const char* reason) {
    if (!value) throw std::runtime_error(reason);
}

int main() {
    ResourceManager resources;
    Process a(0, 0, 1, 2, 1, {true, true, true, true});
    Process b(1, 0, 1, 2, 1, {true, false, false, true});
    Process c(2, 0, 1, 2, 1, {true, false, false, true});
    require(resources.can_allocate(a), "Dispositivos deveriam estar livres.");
    require(resources.owner(Device::SCANNER) == NO_PID, "Consulta reservou dispositivo.");
    require(resources.allocate(a) && resources.allocate(b), "Duas unidades deveriam caber.");
    require(!resources.allocate(c), "Terceira impressora/SATA foi aceita.");
    require(resources.owner(Device::PRINTER_1) == 0 &&
            resources.owner(Device::PRINTER_2) == 1, "Proprietários incorretos.");
    require(resources.owner(Device::MODEM) == 0 && resources.owner(Device::SATA_2) == 1,
            "Modem ou SATA com proprietário incorreto.");
    require(!resources.allocate(a), "Reserva duplicada foi aceita.");
    resources.release(0);
    resources.release(0);
    resources.release(-1);
    resources.release(99);
    require(resources.owner(Device::PRINTER_2) == 1, "Liberação afetou outro PID.");
    require(resources.allocate(c), "Unidades liberadas não foram reutilizadas.");
    resources.release(1);
    resources.release(2);

    // Scanner é escolhido antes do modem: a falha tardia não pode retê-lo.
    Process modem(3, 0, 1, 1, 1, {false, false, true, false});
    Process both(4, 0, 1, 1, 1, {false, true, true, false});
    require(resources.allocate(modem), "Reserva de modem falhou.");
    require(!resources.allocate(both), "Reserva parcial deveria falhar.");
    require(resources.owner(Device::SCANNER) == NO_PID, "Falha reteve scanner.");
    Process scanner(5, 0, 1, 1, 1, {false, true, false, false});
    require(resources.allocate(scanner), "Scanner deveria estar livre.");
    require(!resources.allocate(both), "Scanner exclusivo foi compartilhado.");
    resources.release(3);
    resources.release(5);
    require(resources.allocate(both), "Reserva completa não foi reutilizada.");
    resources.release(4);

    Process rt(6, 0, 0, 1, 1, {false, true, false, false});
    require(!resources.allocate(rt), "Tempo real recebeu E/S.");
    rt.resources = {};
    require(resources.allocate(rt), "Tempo real sem pedidos foi recusado.");
    require(!resources.allocate(rt), "Reserva vazia duplicada foi aceita.");
    Process invalid;
    require(!resources.allocate(invalid), "PID negativo foi aceito.");
    std::cout << "[OK] Recursos: capacidade, exclusividade, reserva completa, liberação e tempo real.\n";
}
