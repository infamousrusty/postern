/*
 * SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (C) 2026 RUSTY
 */

/*
 * Software stand-in for a FIDO2 security key, for the SSH login scenario
 * only. It is a "security key provider" for the OpenSSH client: a shared
 * library that ssh and ssh-keygen load in place of the code that talks to a
 * USB token (ssh-keygen -w, ssh -o SecurityKeyProvider=...). The interface
 * is described in OpenSSH's PROTOCOL.u2f and sk-api.h, version 0x000a0000.
 *
 * It lets the test log in with a key of type sk-ssh-ed25519@openssh.com
 * without hardware. It signs what a token signs: the hash of the
 * application name, the flags byte it was asked for, a counter and the
 * hash of the data.
 *
 * This is not a security device. The "key handle" it returns is the
 * private key itself. It runs on the build host, is never part of an
 * image, and is plain C because the interface is a C plugin interface
 * whose results the caller releases with free(); the coding rules for
 * components do not apply to it.
 */

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <openssl/evp.h>
#include <openssl/sha.h>

#define SK_VERSION_MAJOR 0x000a0000
#define SK_ED25519 0x01
#define SK_ERR_GENERAL -1
#define SK_ERR_UNSUPPORTED -2

enum { KEY_LEN = 32, SIG_LEN = 64, COUNTER = 1 };

struct sk_enroll_response {
	uint8_t flags;
	uint8_t *public_key;
	size_t public_key_len;
	uint8_t *key_handle;
	size_t key_handle_len;
	uint8_t *signature;
	size_t signature_len;
	uint8_t *attestation_cert;
	size_t attestation_cert_len;
	uint8_t *authdata;
	size_t authdata_len;
};

struct sk_sign_response {
	uint8_t flags;
	uint32_t counter;
	uint8_t *sig_r;
	size_t sig_r_len;
	uint8_t *sig_s;
	size_t sig_s_len;
};

struct sk_option;
struct sk_resident_key;

uint32_t sk_api_version(void);
int sk_enroll(uint32_t alg, const uint8_t *challenge, size_t challenge_len,
              const char *application, uint8_t flags, const char *pin,
              struct sk_option **options, struct sk_enroll_response **response);
int sk_sign(uint32_t alg, const uint8_t *data, size_t data_len, const char *application,
            const uint8_t *key_handle, size_t key_handle_len, uint8_t flags, const char *pin,
            struct sk_option **options, struct sk_sign_response **response);
int sk_load_resident_keys(const char *pin, struct sk_option **options,
                          struct sk_resident_key ***keys, size_t *count);

uint32_t sk_api_version(void)
{
	return SK_VERSION_MAJOR;
}

int sk_enroll(uint32_t alg, const uint8_t *challenge, size_t challenge_len,
              const char *application, uint8_t flags, const char *pin,
              struct sk_option **options, struct sk_enroll_response **response)
{
	(void)challenge;
	(void)challenge_len;
	(void)application;
	(void)pin;
	(void)options;

	if (alg != SK_ED25519 || response == NULL)
		return SK_ERR_UNSUPPORTED;

	struct sk_enroll_response *r = calloc(1, sizeof(*r));
	uint8_t *public_key = calloc(1, KEY_LEN);
	uint8_t *private_key = calloc(1, KEY_LEN);
	size_t public_len = KEY_LEN, private_len = KEY_LEN;
	EVP_PKEY *key = EVP_PKEY_Q_keygen(NULL, NULL, "ED25519");

	if (r == NULL || public_key == NULL || private_key == NULL || key == NULL ||
	    EVP_PKEY_get_raw_public_key(key, public_key, &public_len) != 1 ||
	    EVP_PKEY_get_raw_private_key(key, private_key, &private_len) != 1) {
		EVP_PKEY_free(key);
		free(r);
		free(public_key);
		free(private_key);
		return SK_ERR_GENERAL;
	}
	EVP_PKEY_free(key);

	r->flags = flags;
	r->public_key = public_key;
	r->public_key_len = public_len;
	r->key_handle = private_key;
	r->key_handle_len = private_len;
	*response = r;
	return 0;
}

/* SHA-256(application) || flags || counter || SHA-256(data), as a token signs it */
static void signed_data(uint8_t out[SHA256_DIGEST_LENGTH * 2 + 5], const char *application,
                        uint8_t flags, const uint8_t *data, size_t data_len)
{
	SHA256((const unsigned char *)application, strlen(application), out);
	out[SHA256_DIGEST_LENGTH] = flags;
	out[SHA256_DIGEST_LENGTH + 1] = 0;
	out[SHA256_DIGEST_LENGTH + 2] = 0;
	out[SHA256_DIGEST_LENGTH + 3] = 0;
	out[SHA256_DIGEST_LENGTH + 4] = COUNTER;
	SHA256(data, data_len, &out[SHA256_DIGEST_LENGTH + 5]);
}

int sk_sign(uint32_t alg, const uint8_t *data, size_t data_len, const char *application,
            const uint8_t *key_handle, size_t key_handle_len, uint8_t flags, const char *pin,
            struct sk_option **options, struct sk_sign_response **response)
{
	(void)pin;
	(void)options;

	if (alg != SK_ED25519 || key_handle_len != KEY_LEN || application == NULL ||
	    response == NULL)
		return SK_ERR_UNSUPPORTED;

	uint8_t message[SHA256_DIGEST_LENGTH * 2 + 5];
	signed_data(message, application, flags, data, data_len);

	struct sk_sign_response *r = calloc(1, sizeof(*r));
	uint8_t *signature = calloc(1, SIG_LEN);
	size_t signature_len = SIG_LEN;
	EVP_PKEY *key = EVP_PKEY_new_raw_private_key(EVP_PKEY_ED25519, NULL, key_handle, KEY_LEN);
	EVP_MD_CTX *ctx = EVP_MD_CTX_new();

	int const ok = r != NULL && signature != NULL && key != NULL && ctx != NULL &&
	               EVP_DigestSignInit(ctx, NULL, NULL, NULL, key) == 1 &&
	               EVP_DigestSign(ctx, signature, &signature_len, message, sizeof(message)) == 1;
	EVP_MD_CTX_free(ctx);
	EVP_PKEY_free(key);

	if (!ok) {
		free(r);
		free(signature);
		return SK_ERR_GENERAL;
	}
	r->flags = flags;
	r->counter = COUNTER;
	r->sig_r = signature;
	r->sig_r_len = signature_len;
	*response = r;
	return 0;
}

int sk_load_resident_keys(const char *pin, struct sk_option **options,
                          struct sk_resident_key ***keys, size_t *count)
{
	(void)pin;
	(void)options;
	(void)keys;
	(void)count;
	return SK_ERR_UNSUPPORTED;
}
