/*
 * SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (C) 2026 RUSTY
 */

/*
 * One outbound TLS 1.3 connection, driven by polling. No call blocks.
 *
 * Trust: the server must present a certificate that chains to the single
 * pinned CA and carries the configured server name. The certificate's
 * validity period is deliberately not checked, because the endpoint's clock
 * comes from unauthenticated SNTP and must not be able to switch logging
 * off or to revive an expired certificate (docs/limitations.md). The
 * client authenticates with its own certificate and key.
 *
 * All methods must be called from within Libc::with_libc.
 */

#ifndef _LOG_FORWARDER__TLS_LINK_H_
#define _LOG_FORWARDER__TLS_LINK_H_

#include <stddef.h>
#include <stdint.h>

struct ssl_ctx_st;
struct ssl_st;

namespace Log_forwarder {
	class Tls_link;
}


class Log_forwarder::Tls_link
{
public:
	struct Pem
	{
		char const *start;
		size_t len;
	};

	struct Config
	{
		char const *ip; /* dotted-quad address of the receiver */
		unsigned port;
		char const *server_name; /* name expected in the certificate */
		Pem ca, cert, key;
	};

	enum class State { DOWN, CONNECTING, HANDSHAKE, READY };

	enum class Send { DONE, AGAIN, FAILED };

	/* why the last connection attempt or connection ended */
	enum class Fault { NONE, SETUP, UNREACHABLE, TIMEOUT, TLS, UNTRUSTED, CLOSED };

private:
	static constexpr uint64_t ATTEMPT_TIMEOUT_MS = 10 * 1000;

	Config const _config;

	ssl_ctx_st *_ctx = nullptr;
	ssl_st *_ssl = nullptr;
	int _fd = -1;

	State _state = State::DOWN;
	Fault _fault = Fault::NONE;
	uint64_t _deadline = 0;
	long _verify_err = 0;

	bool _init_ctx();
	bool _open_socket();
	bool _attach_tls();
	void _poll_connect();
	void _poll_handshake();
	void _poll_peer();
	void _fail(Fault);

public:
	Tls_link(Config const &);

	Tls_link(Tls_link const &) = delete;
	Tls_link &operator=(Tls_link const &) = delete;

	/* true if the TLS context was set up from the configured PEM data */
	bool usable() const { return _ctx != nullptr; }

	/* start a connection attempt; only acts in state DOWN */
	void connect(uint64_t now_ms);

	/* advance the connection; call periodically */
	void poll(uint64_t now_ms);

	/* send 'len' bytes; repeat with the same arguments after AGAIN */
	Send send(char const *data, size_t len);

	void close();

	State state() const { return _state; }
	Fault fault() const { return _fault; }

	static char const *fault_name(Fault);

	/* text for the certificate verification result of the last attempt */
	char const *verify_error() const;
};

#endif /* _LOG_FORWARDER__TLS_LINK_H_ */
