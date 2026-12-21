#pragma once
// Compatibilidad AnyLink 360 para el nucleo CUsbEnet/NetUsb360 (GPL-2.0).
#pragma warning(disable:4482)
#pragma warning(disable:4172)
#pragma warning(disable:4200)
#pragma warning(disable:4201)
#pragma warning(disable:4214)

#include <xtl.h>
#include "../anylink_time.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include "xkelib/xkelib.h"

#include "Utils/ntstatus.h"
#include "Utils/Utilities.h"

// En VS2010 Xbox 360 UB no existe static_assert de C++11.
#ifndef static_assert
#define static_assert(...)
#endif

#include "Main.h"
#include "Usbd.h"
#include "CNicUser.h"
#include "CNicBase.h"
#include "CUsbEnet.h"
#include "UsbEnet.h"
