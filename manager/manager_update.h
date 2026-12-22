#pragma once

#include <stddef.h>

// Estados publicos del actualizador. El Manager los muestra en la pantalla de
// actualizacion; las cadenas de mensaje se generan en manager_update.cpp.
enum AnyLinkUpdateState {
    ANYLINK_UPDATE_IDLE = 0,
    ANYLINK_UPDATE_CHECKING = 1,
    ANYLINK_UPDATE_DOWNLOADING = 2,
    ANYLINK_UPDATE_VERIFYING = 3,
    ANYLINK_UPDATE_INSTALLING = 4,
    ANYLINK_UPDATE_UP_TO_DATE = 5,
    ANYLINK_UPDATE_DONE_REBOOT = 6,
    ANYLINK_UPDATE_READY = 7,
    ANYLINK_UPDATE_ERROR = 8
};

struct AnyLinkUpdatePluginInfo {
    bool active;
    unsigned long version;
    unsigned long variant;
    char path[260];
    char buildId[48];
};

struct AnyLinkUpdateSnapshot {
    unsigned long state;
    unsigned long progress;
    unsigned long currentManagerVersion;
    unsigned long currentPluginVersion;
    unsigned long manifestVersion;
    unsigned long variant;
    bool pluginActive;
    char currentManagerVersionText[32];
    char currentPluginVersionText[32];
    char latestVersionText[32];
    char message[320];
    char pluginPath[260];
    char managerPath[260];
};

void AnyLinkUpdate_Init();
void AnyLinkUpdate_GetSnapshot(AnyLinkUpdateSnapshot& out);
bool AnyLinkUpdate_IsBusy();
bool AnyLinkUpdate_Start(const AnyLinkUpdatePluginInfo& info);
bool AnyLinkUpdate_HasPendingLaunch();
bool AnyLinkUpdate_LaunchPending();
void AnyLinkUpdate_SetManualVariant(unsigned long variant);
unsigned long AnyLinkUpdate_GetManualVariant();
// Ruta del Manager instalado. Util para derivar la carpeta Apps\AnyLink 360
// en el mismo almacenamiento (firmware, configuracion, etc.).
bool AnyLinkUpdate_GetManagerPath(char* out, size_t outCap);

// Se llama al arrancar el Manager. Si hay un Manager descargado esperando,
// reemplaza el XEX instalado (con backup) y relanza la copia canonica.
// Devuelve true si no habia actualizacion pendiente o si ya se relanzo.
bool AnyLinkUpdate_ProcessStagedSelfUpdate(char* message, size_t messageCap);
