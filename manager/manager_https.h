#pragma once

#include <stdio.h>
#include <stddef.h>

// Cliente HTTPS minimo para AnyLink 360 Manager (XboxTLS/BearSSL).
// Soporta TLS 1.2, validacion de cadena contra anclas embebidas, redirecciones
// de GitHub y descarga en memoria o a un archivo con SHA-256 incremental.

typedef void (*AnyLinkHttpsProgressFn)(unsigned long long received,
                                      unsigned long long total,
                                      void* userData);

// Devuelve true solo si la respuesta final es HTTP 200 y el cuerpo se copio
// completo. En caso de error no deja el archivo como valido: el llamador debe
// borrar el archivo temporal.
bool AnyLinkHttpsGet(const char* url,
                     char* memBuf, size_t memCap, size_t* outMemLen,
                     FILE* outFile, unsigned long long maxBytes,
                     char* outSha256Hex, size_t outSha256Cap,
                     AnyLinkHttpsProgressFn progress, void* progressUser,
                     char* errorText, size_t errorCap);
