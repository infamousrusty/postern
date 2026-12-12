/*
 * SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (C) 2026 RUSTY
 */

#include <tls_link.h>

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>

#include <openssl/err.h>
#include <openssl/pem.h>
#include <openssl/ssl.h>
#include <openssl/x509_vfy.h>

using namespace Log_forwarder;

static constexpr size_t MAX_PEM_BYTES = 65536;
static constexpr size_t MAX_SEND_BYTES = 16384;


/* parse one PEM object from memory with 'read_fn', null on failure */
template<typename T, typename FN> static T *pem_object(Tls_link::Pem const &pem, FN const &read_fn)
{
	if (pem.len == 0 || pem.len > MAX_PEM_BYTES)
		return nullptr;

	BIO *bio = BIO_new_mem_buf(pem.start, (int)pem.len);
	if (!bio)
		return nullptr;

	T *object = read_fn(bio);
	BIO_free(bio);
	return object;
}


/* install the pinned CA as the only trust anchor; time is not checked */
static bool pin_ca(SSL_CTX *ctx, Tls_link::Pem const &pem)
{
	X509 *ca = pem_object<X509>(
		pem, [](BIO *bio) { return PEM_read_bio_X509(bio, nullptr, nullptr, nullptr); });
	if (!ca)
		return false;

	X509_STORE *store = SSL_CTX_get_cert_store(ctx);
	bool const ok = store && X509_STORE_add_cert(store, ca) == 1 &&
	                X509_STORE_set_flags(store, X509_V_FLAG_NO_CHECK_TIME) == 1;
	X509_free(ca);
	return ok;
}


/* load the client certificate and its private key */
static bool load_identity(SSL_CTX *ctx, Tls_link::Config const &config)
{
	Tls_link::Pem const &cert_pem = config.cert;
	Tls_link::Pem const &key_pem = config.key;

	X509 *cert = pem_object<X509>(
		cert_pem, [](BIO *bio) { return PEM_read_bio_X509(bio, nullptr, nullptr, nullptr); });
	EVP_PKEY *key = pem_object<EVP_PKEY>(
		key_pem, [](BIO *bio) { return PEM_read_bio_PrivateKey(bio, nullptr, nullptr, nullptr); });

	bool const ok = cert && key && SSL_CTX_use_certificate(ctx, cert) == 1 &&
	                SSL_CTX_use_PrivateKey(ctx, key) == 1 && SSL_CTX_check_private_key(ctx) == 1;

	if (cert)
		X509_free(cert);
	if (key)
		EVP_PKEY_free(key);
	return ok;
}


bool Tls_link::_init_ctx()
{
	SSL_CTX *ctx = SSL_CTX_new(TLS_client_method());
	if (!ctx)
		return false;

	bool const ok = SSL_CTX_set_min_proto_version(ctx, TLS1_3_VERSION) == 1 &&
	                SSL_CTX_set_max_proto_version(ctx, TLS1_3_VERSION) == 1 &&
	                pin_ca(ctx, _config.ca) && load_identity(ctx, _config);
	if (!ok) {
		SSL_CTX_free(ctx);
		return false;
	}

	SSL_CTX_set_verify(ctx, SSL_VERIFY_PEER, nullptr);
	SSL_CTX_set_session_cache_mode(ctx, SSL_SESS_CACHE_OFF);
	_ctx = ctx;
	return true;
}


Tls_link::Tls_link(Config const &config)
: _config(config)
{
	if (!_init_ctx())
		_fault = Fault::SETUP;
}


void Tls_link::close()
{
	if (_ssl) {
		SSL_free(_ssl);
		_ssl = nullptr;
	}
	if (_fd != -1) {
		(void)::close(_fd); /* nothing can be done if closing fails */
		_fd = -1;
	}
	_state = State::DOWN;
}


void Tls_link::_fail(Fault const fault)
{
	close();
	_fault = fault;
	ERR_clear_error();
}


bool Tls_link::_open_socket()
{
	sockaddr_in dst {};
	dst.sin_family = AF_INET;
	dst.sin_port = htons((uint16_t)_config.port);
	if (inet_pton(AF_INET, _config.ip, &dst.sin_addr) != 1)
		return false;

	_fd = socket(AF_INET, SOCK_STREAM, 0);
	if (_fd == -1)
		return false;

	if (fcntl(_fd, F_SETFL, O_NONBLOCK) == -1)
		return false;

	sockaddr const &sa = reinterpret_cast<sockaddr const &>(dst);
	return ::connect(_fd, &sa, sizeof(dst)) == 0 || errno == EINPROGRESS;
}


void Tls_link::connect(uint64_t const now_ms)
{
	if (_state != State::DOWN || !_ctx)
		return;

	_verify_err = 0;

	if (!_open_socket()) {
		_fail(Fault::UNREACHABLE);
		return;
	}
	_deadline = now_ms + ATTEMPT_TIMEOUT_MS;
	_state = State::CONNECTING;
}


/* bind a new TLS session to the connected socket and name the peer */
bool Tls_link::_attach_tls()
{
	_ssl = SSL_new(_ctx);
	if (!_ssl)
		return false;

	return SSL_set_fd(_ssl, _fd) == 1 && SSL_set1_host(_ssl, _config.server_name) == 1 &&
	       SSL_set_tlsext_host_name(_ssl, _config.server_name) == 1;
}


void Tls_link::_poll_connect()
{
	fd_set fds;
	FD_ZERO(&fds);
	FD_SET(_fd, &fds);
	timeval no_wait { .tv_sec = 0, .tv_usec = 0 };

	int const ready = select(_fd + 1, nullptr, &fds, nullptr, &no_wait);
	if (ready == 0)
		return; /* still connecting */

	int status = -1;
	socklen_t len = sizeof(status);
	if (ready != 1 || getsockopt(_fd, SOL_SOCKET, SO_ERROR, &status, &len) == -1 || status != 0) {
		_fail(Fault::UNREACHABLE);
		return;
	}

	if (!_attach_tls()) {
		_fail(Fault::TLS);
		return;
	}
	_state = State::HANDSHAKE;
}


void Tls_link::_poll_handshake()
{
	int const ret = SSL_connect(_ssl);
	if (ret == 1) {
		_state = State::READY;
		_fault = Fault::NONE;
		return;
	}

	int const err = SSL_get_error(_ssl, ret);
	if (err == SSL_ERROR_WANT_READ || err == SSL_ERROR_WANT_WRITE)
		return;

	_verify_err = SSL_get_verify_result(_ssl);
	_fail(_verify_err != X509_V_OK ? Fault::UNTRUSTED : Fault::TLS);
}


/* notice a peer that closed or reset the connection, discard its data */
void Tls_link::_poll_peer()
{
	char sink[64];
	int const ret = SSL_read(_ssl, sink, sizeof(sink));
	if (ret > 0)
		return;

	int const err = SSL_get_error(_ssl, ret);
	if (err != SSL_ERROR_WANT_READ && err != SSL_ERROR_WANT_WRITE)
		_fail(Fault::CLOSED);
}


void Tls_link::poll(uint64_t const now_ms)
{
	switch (_state) {
	case State::DOWN:
		return;
	case State::CONNECTING:
		_poll_connect();
		break;
	case State::HANDSHAKE:
		_poll_handshake();
		break;
	case State::READY:
		_poll_peer();
		return;
	}

	bool const pending = _state == State::CONNECTING || _state == State::HANDSHAKE;
	if (pending && now_ms > _deadline)
		_fail(Fault::TIMEOUT);
}


Tls_link::Send Tls_link::send(char const *data, size_t const len)
{
	if (_state != State::READY || len == 0 || len > MAX_SEND_BYTES)
		return Send::FAILED;

	int const ret = SSL_write(_ssl, data, (int)len);
	if (ret == (int)len)
		return Send::DONE;

	int const err = SSL_get_error(_ssl, ret);
	if (err == SSL_ERROR_WANT_READ || err == SSL_ERROR_WANT_WRITE)
		return Send::AGAIN;

	_fail(Fault::CLOSED);
	return Send::FAILED;
}


char const *Tls_link::fault_name(Fault const fault)
{
	switch (fault) {
	case Fault::NONE:
		return "none";
	case Fault::SETUP:
		return "invalid certificate or key configuration";
	case Fault::UNREACHABLE:
		return "receiver unreachable";
	case Fault::TIMEOUT:
		return "connection attempt timed out";
	case Fault::TLS:
		return "TLS handshake failed";
	case Fault::UNTRUSTED:
		return "server certificate rejected";
	case Fault::CLOSED:
		return "connection closed by receiver";
	}
	return "unknown";
}


char const *Tls_link::verify_error() const
{
	return X509_verify_cert_error_string(_verify_err);
}
