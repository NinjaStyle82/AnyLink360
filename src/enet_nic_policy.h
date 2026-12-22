#pragma once

// Politica pura para los puntos auditados de la capa NIC de #59.
struct EnetNicPolicy {
    // XNET_OPT_NODE_ID: la direccion Ethernet es de 6 bytes.
    static const unsigned int kNodeIdOption = 0x2F00u;
    static const unsigned int kNodeIdLength = 6u;

    static bool IsStandardRetailUser(bool validUser, bool standardFilter) {
        return validUser && standardFilter;
    }

    // Escanear g_NicEmac debe atender a TODOS los usuarios retail existentes,
    // no solo al primero; si no, el segundo CNicUser (netiso/WebRTC) queda sin
    // adjuntar y las operaciones de red posteriores pueden caer en el driver
    // nativo o en una ruta no inicializada.
    static bool ShouldContinueExistingUserScan(unsigned int visited, unsigned int limit) {
        return visited < limit;
    }
};
