#include "Utilities.h"
#include "../../xbox_hooks.h"

namespace Utilities {
FARPROC ResolveFunction(PCHAR ModuleName, DWORD Ordinal) {
    if (!ModuleName) return NULL;
    return reinterpret_cast<FARPROC>(ResolveModuleExport(ModuleName, Ordinal));
}
}
