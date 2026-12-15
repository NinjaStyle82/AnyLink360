#include "manager_https.h"

#include "XboxTLS.h"
#include "update_trust_anchors.h"
#include "inc/bearssl_hash.h"
#include "../src/anylink_ipc.h"

#include <xtl.h>
#include <winsockx.h>
#include <xbox.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdarg.h>

void ManagerLog(const char* fmt, ...);

static char g_tlsLastError[192] = "";

void debug_tls(const char* str) {
    if (!str || !str[0]) return;
    _snprintf(g_tlsLastError, sizeof(g_tlsLastError) - 1, "%s", str);
    g_tlsLastError[sizeof(g_tlsLastError) - 1] = '\0';
    ManagerLog("[TLS] %s", str);
}

void debug_hex(const char* label, const unsigned char* buf, int len) {
    (void)buf;
    (void)len;
    if (label) ManagerLog("[TLS] %s", label);
}

namespace {

static void SetErr(char* err, size_t errCap, const char* fmt, ...) {
    if (!err || errCap == 0u) return;
    va_list ap;
    va_start(ap, fmt);
    _vsnprintf(err, errCap - 1u, fmt, ap);
    va_end(ap);
    err[errCap - 1u] = '\0';
}

static void TrimLeftInPlace(const char*& p) {
    while (*p == ' ' || *p == '\t') ++p;
}

static void TrimRight(char* s) {
    size_t n = s ? strlen(s) : 0u;
    while (n > 0u && (s[n - 1u] == ' ' || s[n - 1u] == '\t' ||
                      s[n - 1u] == '\r' || s[n - 1u] == '\n')) {
        s[--n] = '\0';
    }
}

static bool ParseU64(const char* p, unsigned long long& out) {
    TrimLeftInPlace(p);
    if (!p || *p < '0' || *p > '9') return false;
    unsigned long long v = 0;
    while (*p >= '0' && *p <= '9') {
        const unsigned long long d = static_cast<unsigned long long>(*p - '0');
        if (v > (0xFFFFFFFFFFFFFFFFull - d) / 10ull) return false;
        v = v * 10ull + d;
        ++p;
    }
    out = v;
    return true;
}

static bool HeaderValue(const char* headers, const char* name, char* out, size_t outCap) {
    if (!headers || !name || !out || outCap < 2u) return false;
    const size_t nameLen = strlen(name);
    const char* p = headers;
    const char* eol = strstr(p, "\r\n"); // status line
    if (!eol) return false;
    p = eol + 2;
    while (p && p[0] != '\0' && !(p[0] == '\r' && p[1] == '\n')) {
        eol = strstr(p, "\r\n");
        if (!eol) return false;
        const size_t lineLen = static_cast<size_t>(eol - p);
        if (lineLen > nameLen && _strnicmp(p, name, nameLen) == 0 && p[nameLen] == ':') {
            const char* v = p + nameLen + 1u;
            TrimLeftInPlace(v);
            size_t copyLen = lineLen - static_cast<size_t>(v - p);
            if (copyLen >= outCap) copyLen = outCap - 1u;
            memcpy(out, v, copyLen);
            out[copyLen] = '\0';
            TrimRight(out);
            return true;
        }
        p = eol + 2;
    }
    return false;
}

struct ParsedUrl {
    char host[128];
    char path[3072];
    unsigned short port;
};

static bool ParseHttpsUrl(const char* url, ParsedUrl* out, char* err, size_t errCap) {
    if (!url || !out) return false;
    if (_strnicmp(url, "https://", 8) != 0) {
        SetErr(err, errCap, "URL sin HTTPS");
        return false;
    }
    const char* p = url + 8;
    const char* slash = strchr(p, '/');
    const char* hostEnd = slash ? slash : p + strlen(p);
    const char* colon = NULL;
    for (const char* q = p; q < hostEnd; ++q) {
        if (*q == ':') { colon = q; break; }
    }
    const char* hostRealEnd = colon ? colon : hostEnd;
    const size_t hostLen = static_cast<size_t>(hostRealEnd - p);
    if (hostLen == 0u || hostLen >= sizeof(out->host)) {
        SetErr(err, errCap, "Host invalido");
        return false;
    }
    memcpy(out->host, p, hostLen);
    out->host[hostLen] = '\0';
    unsigned long port = 443u;
    if (colon) {
        const char* portStr = colon + 1;
        if (portStr >= hostEnd || portStr[0] < '0' || portStr[0] > '9') {
            SetErr(err, errCap, "Puerto invalido");
            return false;
        }
        unsigned long pv = 0;
        while (portStr < hostEnd && *portStr >= '0' && *portStr <= '9') {
            pv = pv * 10u + static_cast<unsigned long>(*portStr - '0');
            if (pv > 65535u) break;
            ++portStr;
        }
        if (portStr != hostEnd || pv == 0u || pv > 65535u) {
            SetErr(err, errCap, "Puerto invalido");
            return false;
        }
        port = pv;
    }
    out->port = static_cast<unsigned short>(port);
    if (slash) {
        if (strlen(slash) >= sizeof(out->path)) {
            SetErr(err, errCap, "Ruta HTTP demasiado larga");
            return false;
        }
        memcpy(out->path, slash, strlen(slash) + 1u);
    } else {
        out->path[0] = '/';
        out->path[1] = '\0';
    }
    return true;
}

static bool ResolveHost(const char* host, char* ip, size_t ipCap, char* err, size_t errCap) {
    XNDNS* dns = NULL;
    if (XNetDnsLookup(host, NULL, &dns) != 0 || !dns) {
        SetErr(err, errCap, "DNS fallo para %s", host);
        return false;
    }
    for (int i = 0; i < 100 && dns->iStatus == WSAEINPROGRESS; ++i) {
        Sleep(50);
    }
    bool ok = (dns->iStatus == 0 && dns->cina > 0);
    if (ok) {
        ip[0] = '\0';
        XNetInAddrToString(dns->aina[0], ip, static_cast<int>(ipCap));
        if (ip[0] == '\0') ok = false;
    }
    XNetDnsRelease(dns);
    if (!ok) {
        SetErr(err, errCap, "DNS sin respuesta para %s", host);
        return false;
    }
    return true;
}

static bool AddTrustAnchors(XboxTLSContext* ctx, char* err, size_t errCap) {
    if (!XboxTLS_AddTrustAnchor_EC(ctx,
            SectigoE46_DN, sizeof(SectigoE46_DN),
            SectigoE46_Q, sizeof(SectigoE46_Q),
            XboxTLS_Curve_secp384r1)) {
        SetErr(err, errCap, "No se pudo cargar ancla Sectigo E46");
        return false;
    }
    if (!XboxTLS_AddTrustAnchor_RSA(ctx,
            IsrgRootYR_DN, sizeof(IsrgRootYR_DN),
            IsrgRootYR_N, sizeof(IsrgRootYR_N),
            IsrgRootYR_E, sizeof(IsrgRootYR_E))) {
        SetErr(err, errCap, "No se pudo cargar ancla ISRG Root YR");
        return false;
    }
    if (!XboxTLS_AddTrustAnchor_RSA(ctx,
            IsrgRootX1_DN, sizeof(IsrgRootX1_DN),
            IsrgRootX1_N, sizeof(IsrgRootX1_N),
            IsrgRootX1_E, sizeof(IsrgRootX1_E))) {
        SetErr(err, errCap, "No se pudo cargar ancla ISRG Root X1");
        return false;
    }
    if (!XboxTLS_AddTrustAnchor_EC(ctx,
            GtsRootR4_DN, sizeof(GtsRootR4_DN),
            GtsRootR4_Q, sizeof(GtsRootR4_Q),
            XboxTLS_Curve_secp384r1)) {
        SetErr(err, errCap, "No se pudo cargar ancla GTS Root R4");
        return false;
    }
    if (!XboxTLS_AddTrustAnchor_RSA(ctx,
            DigiCertGlobalRootG2_DN, sizeof(DigiCertGlobalRootG2_DN),
            DigiCertGlobalRootG2_N, sizeof(DigiCertGlobalRootG2_N),
            DigiCertGlobalRootG2_E, sizeof(DigiCertGlobalRootG2_E))) {
        SetErr(err, errCap, "No se pudo cargar ancla DigiCert G2");
        return false;
    }
    if (!XboxTLS_AddTrustAnchor_EC(ctx,
            UserTrustEcc_DN, sizeof(UserTrustEcc_DN),
            UserTrustEcc_Q, sizeof(UserTrustEcc_Q),
            XboxTLS_Curve_secp384r1)) {
        SetErr(err, errCap, "No se pudo cargar ancla USERTrust ECC");
        return false;
    }
    return true;
}

struct BodySink {
    char* mem;
    size_t memCap;
    size_t memLen;
    FILE* file;
    unsigned long long maxBytes;
    unsigned long long total;
    unsigned long long contentLength;
    bool hasContentLength;
    br_sha256_context sha;
    char* shaHex;
    size_t shaHexCap;
    AnyLinkHttpsProgressFn progress;
    void* progressUser;
    char* err;
    size_t errCap;
};

static bool SinkWrite(BodySink& s, const unsigned char* data, size_t len) {
    if (len == 0u) return true;
    if (s.total > s.maxBytes || static_cast<unsigned long long>(len) > s.maxBytes - s.total) {
        SetErr(s.err, s.errCap, "Descarga demasiado grande");
        return false;
    }
    if (s.mem) {
        if (s.memLen + len >= s.memCap) {
            SetErr(s.err, s.errCap, "Manifiesto demasiado grande");
            return false;
        }
        memcpy(s.mem + s.memLen, data, len);
        s.memLen += len;
    }
    if (s.file) {
        if (fwrite(data, 1u, len, s.file) != len) {
            SetErr(s.err, s.errCap, "No se pudo escribir el archivo");
            return false;
        }
    }
    br_sha256_update(&s.sha, data, len);
    s.total += static_cast<unsigned long long>(len);
    if (s.progress) {
        s.progress(s.total, s.hasContentLength ? s.contentLength : 0ull, s.progressUser);
    }
    return true;
}

static bool SinkFinish(BodySink& s) {
    if (s.mem) {
        s.mem[s.memLen] = '\0';
    }
    if (s.shaHex && s.shaHexCap > 0u) {
        unsigned char digest[32];
        br_sha256_out(&s.sha, digest);
        static const char kHex[] = "0123456789abcdef";
        const size_t n = (s.shaHexCap - 1u < 64u) ? s.shaHexCap - 1u : 64u;
        for (size_t i = 0; i < n; ++i) {
            const unsigned char b = digest[i / 2u];
            s.shaHex[i] = (i & 1u) ? kHex[b & 0x0Fu] : kHex[b >> 4];
        }
        s.shaHex[n] = '\0';
    }
    return true;
}

static int FetchOnce(const char* url,
                     char* memBuf, size_t memCap, size_t* outMemLen,
                     FILE* outFile, unsigned long long maxBytes,
                     char* outSha256Hex, size_t outSha256Cap,
                     AnyLinkHttpsProgressFn progress, void* progressUser,
                     char* locationOut, size_t locationCap,
                     char* errorText, size_t errorCap) {
    ParsedUrl u;
    if (!ParseHttpsUrl(url, &u, errorText, errorCap)) return 0;
    char ip[64];
    if (!ResolveHost(u.host, ip, sizeof(ip), errorText, errorCap)) return 0;

    XboxTLSContext ctx;
    memset(&ctx, 0, sizeof(ctx));
    if (!XboxTLS_CreateContext(&ctx, u.host)) {
        SetErr(errorText, errorCap, "No se pudo crear contexto TLS");
        return 0;
    }
    ctx.hashAlgo = XboxTLS_Hash_SHA256;
    g_tlsLastError[0] = '\0';
    if (!AddTrustAnchors(&ctx, errorText, errorCap)) {
        XboxTLS_Free(&ctx);
        return 0;
    }
    if (!XboxTLS_Connect(&ctx, ip, u.host, static_cast<int>(u.port))) {
        if (g_tlsLastError[0]) {
            SetErr(errorText, errorCap, "TLS no pudo conectar a %s: %s",
                   u.host, g_tlsLastError);
        } else {
            SetErr(errorText, errorCap, "TLS no pudo conectar a %s", u.host);
        }
        XboxTLS_Free(&ctx);
        return 0;
    }

    char request[8192];
    const int reqLen = _snprintf(request, sizeof(request) - 1u,
        "GET %s HTTP/1.1\r\n"
        "Host: %s\r\n"
        "User-Agent: AnyLink360-Manager/%s\r\n"
        "Accept: */*\r\n"
        "Connection: close\r\n\r\n",
        u.path, u.host, ANYLINK_RELEASE_VERSION_STR);
    if (reqLen <= 0 || static_cast<size_t>(reqLen) >= sizeof(request)) {
        SetErr(errorText, errorCap, "Peticion HTTP demasiado larga");
        XboxTLS_Free(&ctx);
        return 0;
    }
    if (XboxTLS_Write(&ctx, request, reqLen) != reqLen) {
        SetErr(errorText, errorCap, "TLS no pudo enviar la peticion%s%s",
               g_tlsLastError[0] ? ": " : "", g_tlsLastError);
        XboxTLS_Free(&ctx);
        return 0;
    }

    char header[8192];
    size_t headerLen = 0u;
    char* headerEnd = NULL;
    while (headerLen < sizeof(header) - 1u) {
        const int r = XboxTLS_Read(&ctx, header + headerLen,
                                   static_cast<int>(sizeof(header) - 1u - headerLen));
        if (r < 0) {
            SetErr(errorText, errorCap, "TLS no pudo leer la respuesta%s%s",
                   g_tlsLastError[0] ? ": " : "", g_tlsLastError);
            XboxTLS_Free(&ctx);
            return 0;
        }
        if (r == 0) break;
        headerLen += static_cast<size_t>(r);
        header[headerLen] = '\0';
        headerEnd = strstr(header, "\r\n\r\n");
        if (headerEnd) break;
    }
    if (!headerEnd) {
        SetErr(errorText, errorCap, "Respuesta HTTP sin cabeceras completas");
        XboxTLS_Free(&ctx);
        return 0;
    }

    const char* firstEol = strstr(header, "\r\n");
    int status = 0;
    if (firstEol) {
        const char* sp = strchr(header, ' ');
        if (sp) status = atoi(sp + 1);
    }
    if (status == 0) {
        SetErr(errorText, errorCap, "Respuesta HTTP invalida");
        XboxTLS_Free(&ctx);
        return 0;
    }

    char location[3072];
    location[0] = '\0';
    if (HeaderValue(header, "Location", location, sizeof(location))) {
        // copiado; se usa solo si es redireccion
    }
    char contentLengthText[64];
    contentLengthText[0] = '\0';
    const bool hasContentLength = HeaderValue(header, "Content-Length", contentLengthText,
                                              sizeof(contentLengthText));
    unsigned long long contentLength = 0ull;
    if (hasContentLength && !ParseU64(contentLengthText, contentLength)) {
        SetErr(errorText, errorCap, "Content-Length invalido");
        XboxTLS_Free(&ctx);
        return 0;
    }
    char transferEncoding[64];
    if (HeaderValue(header, "Transfer-Encoding", transferEncoding, sizeof(transferEncoding)) &&
        _strnicmp(transferEncoding, "chunked", 7) == 0) {
        SetErr(errorText, errorCap, "Respuesta chunked no soportada");
        XboxTLS_Free(&ctx);
        return 0;
    }

    if (status == 301 || status == 302 || status == 303 || status == 307 || status == 308) {
        if (location[0] == '\0') {
            SetErr(errorText, errorCap, "Redireccion HTTP sin Location");
            XboxTLS_Free(&ctx);
            return 0;
        }
        if (locationCap == 0u) {
            SetErr(errorText, errorCap, "Redireccion demasiado larga");
            XboxTLS_Free(&ctx);
            return 0;
        }
        if (strlen(location) >= locationCap) {
            SetErr(errorText, errorCap, "Redireccion demasiado larga");
            XboxTLS_Free(&ctx);
            return 0;
        }
        strcpy(locationOut, location);
        XboxTLS_Free(&ctx);
        return 2;
    }
    if (status != 200) {
        SetErr(errorText, errorCap, "HTTP %d", status);
        XboxTLS_Free(&ctx);
        return 0;
    }

    BodySink sink;
    memset(&sink, 0, sizeof(sink));
    sink.mem = memBuf;
    sink.memCap = memCap;
    sink.file = outFile;
    sink.maxBytes = maxBytes;
    sink.contentLength = contentLength;
    sink.hasContentLength = hasContentLength;
    sink.shaHex = outSha256Hex;
    sink.shaHexCap = outSha256Cap;
    sink.progress = progress;
    sink.progressUser = progressUser;
    sink.err = errorText;
    sink.errCap = errorCap;
    br_sha256_init(&sink.sha);

    const size_t bodyOffset = static_cast<size_t>(headerEnd - header) + 4u;
    size_t bodyAvail = headerLen - bodyOffset;
    if (hasContentLength && static_cast<unsigned long long>(bodyAvail) > contentLength) {
        bodyAvail = static_cast<size_t>(contentLength);
    }
    if (bodyAvail > 0u) {
        if (!SinkWrite(sink, reinterpret_cast<const unsigned char*>(header + bodyOffset), bodyAvail)) {
            XboxTLS_Free(&ctx);
            return 0;
        }
    }

    unsigned long long received = static_cast<unsigned long long>(bodyAvail);
    if (!hasContentLength || received < contentLength) {
        unsigned char chunk[4096];
        for (;;) {
            const int r = XboxTLS_Read(&ctx, chunk, sizeof(chunk));
            if (r < 0) {
                SetErr(errorText, errorCap, "TLS corto la descarga%s%s",
                       g_tlsLastError[0] ? ": " : "", g_tlsLastError);
                XboxTLS_Free(&ctx);
                return 0;
            }
            if (r == 0) break;
            size_t take = static_cast<size_t>(r);
            if (hasContentLength) {
                if (received >= contentLength) break;
                const unsigned long long rem = contentLength - received;
                if (static_cast<unsigned long long>(take) > rem) take = static_cast<size_t>(rem);
            }
            if (!SinkWrite(sink, chunk, take)) {
                XboxTLS_Free(&ctx);
                return 0;
            }
            received += static_cast<unsigned long long>(take);
            if (hasContentLength && received >= contentLength) break;
        }
    }
    if (hasContentLength && received < contentLength) {
        SetErr(errorText, errorCap, "Descarga incompleta (%lu/%lu bytes)",
               static_cast<unsigned long>(received),
               static_cast<unsigned long>(contentLength));
        XboxTLS_Free(&ctx);
        return 0;
    }
    if (!SinkFinish(sink)) {
        XboxTLS_Free(&ctx);
        return 0;
    }
    if (outMemLen) *outMemLen = sink.memLen;
    XboxTLS_Free(&ctx);
    return 1;
}

} // namespace

bool AnyLinkHttpsGet(const char* url,
                     char* memBuf, size_t memCap, size_t* outMemLen,
                     FILE* outFile, unsigned long long maxBytes,
                     char* outSha256Hex, size_t outSha256Cap,
                     AnyLinkHttpsProgressFn progress, void* progressUser,
                     char* errorText, size_t errorCap) {
    if (!url) {
        SetErr(errorText, errorCap, "URL vacia");
        return false;
    }
    if (!memBuf && !outFile) {
        SetErr(errorText, errorCap, "Destino de descarga invalido");
        return false;
    }
    if (memBuf && memCap == 0u) {
        SetErr(errorText, errorCap, "Buffer de memoria invalido");
        return false;
    }
    if (outSha256Hex && outSha256Cap > 0u) outSha256Hex[0] = '\0';

    char current[3072];
    if (strlen(url) >= sizeof(current)) {
        SetErr(errorText, errorCap, "URL demasiado larga");
        return false;
    }
    strcpy(current, url);

    for (int hop = 0; hop <= 6; ++hop) {
        char location[3072];
        location[0] = '\0';
        const int r = FetchOnce(current, memBuf, memCap, outMemLen, outFile, maxBytes,
                                outSha256Hex, outSha256Cap, progress, progressUser,
                                location, sizeof(location), errorText, errorCap);
        if (r == 1) return true;
        if (r == 0) return false;

        if (hop == 6) {
            SetErr(errorText, errorCap, "Demasiadas redirecciones");
            return false;
        }
        if (_strnicmp(location, "https://", 8) == 0) {
            if (strlen(location) >= sizeof(current)) {
                SetErr(errorText, errorCap, "URL redirigida demasiado larga");
                return false;
            }
            strcpy(current, location);
        } else if (location[0] == '/') {
            ParsedUrl u;
            char tmpErr[128];
            if (!ParseHttpsUrl(current, &u, tmpErr, sizeof(tmpErr))) {
                SetErr(errorText, errorCap, "No se pudo resolver redireccion");
                return false;
            }
            const int n = _snprintf(current, sizeof(current) - 1u, "https://%s%s", u.host, location);
            if (n <= 0 || static_cast<size_t>(n) >= sizeof(current)) {
                SetErr(errorText, errorCap, "URL redirigida demasiado larga");
                return false;
            }
        } else {
            SetErr(errorText, errorCap, "Redireccion no HTTPS");
            return false;
        }
    }
    SetErr(errorText, errorCap, "Demasiadas redirecciones");
    return false;
}
