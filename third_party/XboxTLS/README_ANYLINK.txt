XboxTLS / BearSSL in AnyLink 360 Manager
============================================================

Source:
  https://github.com/JakobRangel/XboxTLS
  https://www.bearssl.org/

License:
  XboxTLS is MIT (see LICENSE in this folder).
  BearSSL is MIT (copyright notices are in the SSL sources).

Integration:
  - The Manager uses XboxTLS for TLS 1.2 and BearSSL for SHA-256.
  - Github release hosts currently use Sectigo/USERTrust and ISRG roots.
    The trust anchors are embedded in manager/update_trust_anchors.h.
  - XboxTLS.cpp was patched only to set socket receive/send timeouts.
  - xboxtls_xbox.lib is the prebuilt static library used by
    manual_build_manager.bat and the Visual Studio project.

Rebuild the static library (only needed after changing XboxTLS/BearSSL):
  manual_build_xboxtls.bat

The source list used by that script is manager/xboxtls_sources.rsp.
