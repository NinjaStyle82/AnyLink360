/* SPDX-License-Identifier: GPL-2.0-or-later */
/*
 * RSA public-key operation for the original Xbox One (1537) GIP v1
 * handshake.  This is the pure-C equivalent of xone's
 * gip_auth_encrypt_rsa("pkcs1pad(rsa)") call.  The 2048-bit modulus is small
 * enough that a simple square-and-multiply modulo implementation is fine for
 * the single handshake (17 modular multiplications for exponent 65537).
 */
#pragma once

#include "compat.h"

#define GIP_RSA_KEY_DER_LEN 270
#define GIP_RSA_MOD_LEN 256
#define GIP_RSA_PMS_LEN 48
#define GIP_RSA_PS_LEN 205
#define GIP_RSA_LIMBS 64

struct gip_rsa_pub {
	u32 n[GIP_RSA_LIMBS];
	u32 e;
};

static void gip_rsa_from_be(u32 out[GIP_RSA_LIMBS], const u8 in[GIP_RSA_MOD_LEN])
{
	for (int i = 0; i < GIP_RSA_LIMBS; i++) {
		const u8 *p = in + (GIP_RSA_LIMBS - 1 - i) * 4;
		out[i] = (u32)p[0] << 24 | (u32)p[1] << 16 |
			 (u32)p[2] << 8 | (u32)p[3];
	}
}

static void gip_rsa_to_be(u8 out[GIP_RSA_MOD_LEN], const u32 in[GIP_RSA_LIMBS])
{
	for (int i = 0; i < GIP_RSA_LIMBS; i++) {
		u8 *p = out + (GIP_RSA_LIMBS - 1 - i) * 4;
		u32 v = in[i];
		p[0] = (u8)(v >> 24);
		p[1] = (u8)(v >> 16);
		p[2] = (u8)(v >> 8);
		p[3] = (u8)v;
	}
}

static int gip_rsa_cmp(const u32 a[GIP_RSA_LIMBS], const u32 b[GIP_RSA_LIMBS])
{
	for (int i = GIP_RSA_LIMBS - 1; i >= 0; i--) {
		if (a[i] > b[i]) return 1;
		if (a[i] < b[i]) return -1;
	}
	return 0;
}

static u32 gip_rsa_sub_raw(u32 out[GIP_RSA_LIMBS],
			   const u32 a[GIP_RSA_LIMBS], const u32 b[GIP_RSA_LIMBS])
{
	u64 borrow = 0;
	for (int i = 0; i < GIP_RSA_LIMBS; i++) {
		u64 d = (u64)a[i] - (u64)b[i] - borrow;
		out[i] = (u32)d;
		borrow = (d >> 63) & 1u;
	}
	return (u32)borrow;
}

static void gip_rsa_addmod(u32 out[GIP_RSA_LIMBS],
			   const u32 a[GIP_RSA_LIMBS], const u32 b[GIP_RSA_LIMBS],
			   const u32 mod[GIP_RSA_LIMBS])
{
	u64 carry = 0;
	for (int i = 0; i < GIP_RSA_LIMBS; i++) {
		u64 s = (u64)a[i] + (u64)b[i] + carry;
		out[i] = (u32)s;
		carry = s >> 32;
	}
	if (carry || gip_rsa_cmp(out, mod) >= 0)
		gip_rsa_sub_raw(out, out, mod);
}

static void gip_rsa_mulmod(u32 out[GIP_RSA_LIMBS],
			   const u32 a[GIP_RSA_LIMBS], const u32 b[GIP_RSA_LIMBS],
			   const u32 mod[GIP_RSA_LIMBS])
{
	u32 res[GIP_RSA_LIMBS] = {0};
	u32 x[GIP_RSA_LIMBS];
	memcpy(x, a, sizeof(x));
	for (int i = 0; i < GIP_RSA_LIMBS; i++) {
		u32 w = b[i];
		for (int bit = 0; bit < 32; bit++) {
			if (w & 1u)
				gip_rsa_addmod(res, res, x, mod);
			gip_rsa_addmod(x, x, x, mod);
			w >>= 1;
		}
	}
	memcpy(out, res, sizeof(res));
}

static bool gip_rsa_parse_der(const u8 *der, size_t der_len, struct gip_rsa_pub *pub)
{
	/* RSAPublicKey ::= SEQUENCE { INTEGER n, INTEGER e }, 2048-bit key. */
	if (!der || !pub || der_len < GIP_RSA_KEY_DER_LEN) return false;
	if (der[0] != 0x30u || der[1] != 0x82u || der[2] != 0x01u || der[3] != 0x0au)
		return false;
	if (der[4] != 0x02u || der[5] != 0x82u || der[6] != 0x01u || der[7] != 0x01u)
		return false;
	if (der[8] != 0x00u) return false; /* positive 2048-bit modulus */
	if (der[265] != 0x02u || der[266] != 0x03u) return false;
	gip_rsa_from_be(pub->n, der + 9);
	pub->e = (u32)der[267] << 16 | (u32)der[268] << 8 | der[269];
	return pub->e != 0u && (pub->n[GIP_RSA_LIMBS - 1] & 0x80000000u) != 0u;
}

/*
 * Locate a valid 270-byte DER RSAPublicKey inside a controller X.509
 * certificate blob, skipping any decoy 30 82 01 0a sequence that does not
 * parse as a 2048-bit RSAPublicKey.
 */
static const u8 *gip_rsa_find_pubkey_in_cert(const u8 *cert, size_t cert_len)
{
	if (!cert || cert_len < GIP_RSA_KEY_DER_LEN) return NULL;
	for (size_t i = 0; i + GIP_RSA_KEY_DER_LEN <= cert_len; i++) {
		struct gip_rsa_pub pub;
		if (cert[i] != 0x30u) continue;
		if (gip_rsa_parse_der(cert + i, cert_len - i, &pub))
			return cert + i;
	}
	return NULL;
}

static void gip_rsa_powmod(u32 out[GIP_RSA_LIMBS],
			   const u32 base[GIP_RSA_LIMBS], u32 exp,
			   const u32 mod[GIP_RSA_LIMBS])
{
	u32 res[GIP_RSA_LIMBS] = {0};
	u32 x[GIP_RSA_LIMBS];
	res[0] = 1u;
	memcpy(x, base, sizeof(x));
	while (exp) {
		if (exp & 1u)
			gip_rsa_mulmod(res, res, x, mod);
		exp >>= 1;
		if (exp)
			gip_rsa_mulmod(x, x, x, mod);
	}
	memcpy(out, res, sizeof(res));
}

/*
 * Encrypt a 48-byte premaster secret with PKCS#1 v1.5 encryption using the
 * 270-byte DER RSAPublicKey extracted from the controller certificate.
 * ps must be GIP_RSA_PS_LEN non-zero bytes.  out is 256 bytes.
 */
static bool gip_rsa_pkcs1_encrypt(const u8 der[GIP_RSA_KEY_DER_LEN],
				  const u8 pms[GIP_RSA_PMS_LEN],
				  const u8 ps[GIP_RSA_PS_LEN],
				  u8 out[GIP_RSA_MOD_LEN])
{
	struct gip_rsa_pub pub;
	u8 em[GIP_RSA_MOD_LEN];
	u32 base[GIP_RSA_LIMBS], result[GIP_RSA_LIMBS];
	if (!der || !pms || !ps || !out) return false;
	if (!gip_rsa_parse_der(der, GIP_RSA_KEY_DER_LEN, &pub)) return false;
	for (int i = 0; i < GIP_RSA_PS_LEN; i++)
		if (ps[i] == 0u) return false;
	em[0] = 0x00u;
	em[1] = 0x02u;
	memcpy(em + 2, ps, GIP_RSA_PS_LEN);
	em[2 + GIP_RSA_PS_LEN] = 0x00u;
	memcpy(em + 3 + GIP_RSA_PS_LEN, pms, GIP_RSA_PMS_LEN);
	gip_rsa_from_be(base, em);
	while (gip_rsa_cmp(base, pub.n) >= 0)
		gip_rsa_sub_raw(base, base, pub.n);
	gip_rsa_powmod(result, base, pub.e, pub.n);
	gip_rsa_to_be(out, result);
	return true;
}
