#pragma once

// Politica pura del encadenado de IAT/thunks PowerPC. Un thunk indirecto
// (lwz desde un slot) solo puede parchearse en su slot; reescribir sus
// instrucciones con WriteJump16 rompe el thunk y el plugin que lo encadena.
struct XboxIatHookPolicy {
    static bool IsIndirectThunk(const void* indirectSlot) {
        return indirectSlot != 0;
    }
    static bool ShouldPatchIndirectSlot(bool isIndirect, bool alreadyPatched) {
        return isIndirect && !alreadyPatched;
    }
    static bool ShouldPatchThunk(bool isIndirect, bool alreadyPatched) {
        return !isIndirect && !alreadyPatched;
    }
};
