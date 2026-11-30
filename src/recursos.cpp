#include "recursos.hpp"

ResourceManager::ResourceManager() {
    owners.fill(NO_PID);
}

bool ResourceManager::select_devices(const Process& process,
                                     std::array<bool, 6>& selected) const {
    selected.fill(false);
    if (process.pid < 0 || allocated.count(process.pid) != 0) return false;
    const ResourceRequest& request = process.resources;
    if (process.is_realtime() &&
        (request.scanner || request.printer || request.modem || request.sata)) return false;
    // Categorias: scanner, impressora, modem e SATA; cada pedido usa uma unidade.
    const bool requested[] = {request.scanner, request.printer, request.modem, request.sata};
    const int first[] = {0, 1, 3, 4};
    const int last[] = {1, 3, 4, 6};
    for (int category = 0; category < 4; ++category) {
        if (!requested[category]) continue;
        int device = first[category];
        while (device < last[category] && owners[device] != NO_PID) ++device;
        if (device == last[category]) return false;
        selected[device] = true;
    }
    return true;
}

bool ResourceManager::can_allocate(const Process& process) const {
    std::array<bool, 6> selected;
    return select_devices(process, selected);
}

bool ResourceManager::allocate(const Process& process) {
    std::array<bool, 6> selected;
    if (!select_devices(process, selected)) return false;
    allocated.insert(process.pid);
    for (std::size_t i = 0; i < owners.size(); ++i) {
        if (selected[i]) owners[i] = process.pid;
    }
    return true;
}

void ResourceManager::release(int pid) {
    if (pid < 0) return;
    for (int& current : owners) {
        if (current == pid) current = NO_PID;
    }
    allocated.erase(pid);
}

int ResourceManager::owner(Device device) const {
    return owners.at(static_cast<std::size_t>(device));
}
