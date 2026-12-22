#pragma once

#include <stddef.h>
#include "../src/launch_ini_editor.h"

enum AnyLinkInstallHackType {
    ANYLINK_HACK_RGH = 0,
    ANYLINK_HACK_ABADAVATAR = 1,
    ANYLINK_HACK_PEERPRESSURE = 2
};

enum AnyLinkInstallSource {
    ANYLINK_SRC_ONLINE = 0,
    ANYLINK_SRC_LOCAL = 1
};

enum AnyLinkInstallDrive {
    ANYLINK_DRIVE_HDD1 = 0,
    ANYLINK_DRIVE_USB0 = 1
};

enum AnyLinkInstallState {
    ANYLINK_INSTALL_IDLE = 0,
    ANYLINK_INSTALL_WORKING = 1,
    ANYLINK_INSTALL_DONE_REBOOT = 2,
    ANYLINK_INSTALL_ERROR = 3
};

struct AnyLinkInstallerOptions {
    int  lang;              // 0..6 (ML_EN..ML_DE)
    int  hackType;          // AnyLinkInstallHackType
    int  sourceMode;        // AnyLinkInstallSource
    int  driveMode;         // AnyLinkInstallDrive
    int  pluginSlot;        // 0 = Auto (first free), 1..5 = plugin1..plugin5
    bool removeConflicts;   // Quitar UsbdSecPatch/HIDDriver/BT360/etc.
    bool installBtFirmware; // Instalar pack de 60 firmwares BT
    bool enableUsbEth;      // Activar USB Ethernet en config.ini
};

struct AnyLinkInstallerEnv {
    LaunchIniSlots slots;
    char           iniPath[260];
    int            detectedHack;
    bool           detectedHackConfident;
    int            totalConflicts;
    bool           oldAnyLinkFound;
    char           oldAnyLinkPath[260];
    bool           hddAvailable;
    bool           usbAvailable;
    bool           localRghFound;
    bool           localXeFound;
    bool           localPpFound;
    bool           localFwFound;
    int            pploaderLineCount;
};

enum AnyLinkStartupUpdState {
    ANYLINK_STARTUP_UPD_IDLE = 0,
    ANYLINK_STARTUP_UPD_CHECKING = 1,
    ANYLINK_STARTUP_UPD_AVAILABLE = 2,
    ANYLINK_STARTUP_UPD_UP_TO_DATE = 3,
    ANYLINK_STARTUP_UPD_OFFLINE = 4
};

struct AnyLinkStartupUpdateInfo {
    unsigned long state;
    bool          dismissed;
    unsigned long remoteVersion;
    char          remoteVersionText[32];
    char          currentVersionText[32];
    char          remoteBuildText[32];
    char          currentBuildText[32];
};

struct AnyLinkInstallerSnapshot {
    unsigned long state;
    unsigned long progress; // 0..100
    int           chosenSlot;
    int           conflictsRemoved;
    unsigned long firmwareCount;
    char          pluginDest[260];
    char          iniDest[260];
    char          stepText[160];
    char          message[320];
};

void AnyLinkInstaller_Init();
bool AnyLinkInstaller_IsBusy();
void AnyLinkInstaller_GetSnapshot(AnyLinkInstallerSnapshot& out);

// Lee config.ini local para cargar idioma guardado aunque el plugin no este
// activo y decide si se debe abrir el asistente de configuracion inicial.
bool AnyLinkInstaller_CheckFirstRunNeeded(bool pluginActive, int* outSavedLang);

// Guarda idioma, marca setup_done=1 y (si usbEthEnabled >= 0) usb_eth_enabled
// directamente en config.ini preservando todas las demas claves.
bool AnyLinkInstaller_SaveConfigPrefs(int lang, bool setupDone, int usbEthEnabled, const char* driveRoot);

// Deteccion inteligente del hack instalado en la consola (solo lectura).
int AnyLinkInstaller_DetectHack(unsigned long activePluginVariant, bool* outHighConfidence);

// Escanea unidades disponibles, slots actuales en launch.ini/pploader.ini,
// conflictos (incl. Blue360), versiones anteriores de AnyLink y archivos locales.
void AnyLinkInstaller_ScanEnvironment(int hackType, int driveMode, unsigned long activePluginVariant, AnyLinkInstallerEnv& out);

// Comprobacion ligera y opcional de actualizacion en GitHub al iniciar.
void AnyLinkInstaller_StartStartupUpdateCheck(bool pluginActive, unsigned long pluginVersion);
void AnyLinkInstaller_GetStartupUpdate(AnyLinkStartupUpdateInfo& out);
void AnyLinkInstaller_DismissStartupUpdate();

// Quita todos los plugins conflictivos (incl. bt360.xex / Blue360, UsbdSecPatch,
// hiddriver, AmpJack xw/xa, NetUSB360) del launch.ini o pploader.ini actual
// haciendo backup .bak y preservando [Paths] Default = Aurora y plugins ajenos.
bool AnyLinkInstaller_CleanConflictsOnly(int hackType, int driveMode,
                                         int* outRemoved, char* outIniPath, size_t iniCap);

// Inicia la instalacion completa en un hilo en segundo plano.
bool AnyLinkInstaller_Start(const AnyLinkInstallerOptions& opts);

// Reinicio limpio de la consola tras completar la instalacion.
void AnyLinkInstaller_RebootConsole();
