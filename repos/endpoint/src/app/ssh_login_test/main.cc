/*
 * SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (C) 2026 RUSTY
 */

/*
 * SSH login test server: proves that the project's libssh port can accept
 * an SSH connection on Genode, authenticate the client by public key and
 * carry data on one session channel. It is a test of the port, not the
 * console bridge: after a login it greets the client and echoes what the
 * client sends.
 *
 * What it allows is what the console bridge will allow (ADR-0018):
 * public-key authentication only, against the keys listed in the ROM
 * module 'authorized_keys'; one session channel with a shell request.
 * Everything else is refused by not registering a handler for it, which
 * makes libssh answer with a failure: passwords, keyboard-interactive,
 * exec, subsystems, pseudo-terminals, environment variables, port
 * forwarding, agent and X11 forwarding.
 *
 * Connections are served one after the other. Every wait has a time
 * bound, so a client that stalls delays the next one but cannot block the
 * server.
 *
 * libssh's interface is a C interface built on callbacks. The callback
 * tables below are the one place where this component hands out function
 * pointers (coding rule 9, see docs/libssh-port.md).
 */

#include <base/attached_rom_dataspace.h>
#include <base/log.h>
#include <libc/component.h>
#include <ssh_login/authorized_keys.h>
#include <util/string.h>

#include <libssh/callbacks.h>
#include <libssh/libssh.h>
#include <libssh/server.h>

#include <string.h>
#include <time.h>

namespace Ssh_login_test {

	using namespace Genode;

	using Text = Genode::String<128>;

	struct Keys;
	struct Session;
	struct Main;

	static constexpr unsigned MAX_KEYS = 8;
	static constexpr size_t KEYS_TEXT_MAX = 8192;
	static constexpr size_t HOST_KEY_MAX = 4096;

	/* time bounds of one connection, in seconds */
	static constexpr long KEX_SECONDS = 10;
	static constexpr long AUTH_SECONDS = 20;
	static constexpr long SESSION_SECONDS = 60;

	static constexpr int POLL_MS = 250;
	static constexpr unsigned MAX_AUTH_REQUESTS = 6;

	/*
	 * Provisional algorithm list for the test. The list of the console
	 * bridge is fixed in M5 (ADR-0018). No finite-field Diffie-Hellman:
	 * the OpenSSL port has none.
	 */
	static constexpr char KEX[] = "sntrup761x25519-sha512,sntrup761x25519-sha512@openssh.com,"
								  "curve25519-sha256,curve25519-sha256@libssh.org";
	static constexpr char CIPHERS[] = "chacha20-poly1305@openssh.com,aes256-gcm@openssh.com";
	static constexpr char MACS[] = "hmac-sha2-256-etm@openssh.com,hmac-sha2-512-etm@openssh.com";
	static constexpr char HOST_KEY_ALGORITHMS[] = "ssh-ed25519";
	static constexpr char CLIENT_KEY_ALGORITHMS[] = "ssh-ed25519,sk-ssh-ed25519@openssh.com";

	static long now_seconds()
	{
		timespec ts {};
		if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0)
			return 0;
		return (long)ts.tv_sec;
	}

	/* copy the text of a ROM module into a fixed buffer, false if too long */
	template<size_t N> static bool rom_text(Attached_rom_dataspace const &rom, char (&out)[N])
	{
		size_t const len = strnlen(rom.local_addr<char const>(), rom.size());
		if (len >= N)
			return false;

		copy_cstring(out, rom.local_addr<char const>(), len + 1);
		return true;
	}

	/* SHA-256 fingerprint of a public key in OpenSSH notation */
	static Text fingerprint(ssh_key key)
	{
		unsigned char *hash = nullptr;
		size_t hash_len = 0;

		if (ssh_get_publickey_hash(key, SSH_PUBLICKEY_HASH_SHA256, &hash, &hash_len) != SSH_OK)
			return Text("unknown");

		char *printable = ssh_get_fingerprint_hash(SSH_PUBLICKEY_HASH_SHA256, hash, hash_len);
		Text const result(printable ? Cstring(printable) : Cstring("unknown"));

		ssh_string_free_char(printable);
		ssh_clean_pubkey_hash(&hash);
		return result;
	}
}


/*
 * The authorised public keys, imported once at start
 */
struct Ssh_login_test::Keys
{
	ssh_key _keys[MAX_KEYS] {};
	unsigned _count = 0;
	bool _valid = false;

	bool _import(Ssh_login::Key_line const &line)
	{
		ssh_keytypes_e const type = ssh_key_type_from_name(line.type);
		if (type != SSH_KEYTYPE_ED25519 && type != SSH_KEYTYPE_SK_ED25519)
			return false;

		if (_count >= MAX_KEYS)
			return false;

		if (ssh_pki_import_pubkey_base64(line.blob, type, &_keys[_count]) != SSH_OK)
			return false;

		log("authorised key ", _count, ": ", line.type, " ", fingerprint(_keys[_count]));
		_count++;
		return true;
	}

	/* an invalid line, an unsupported key type or no key invalidates the list */
	explicit Keys(char const (&text)[KEYS_TEXT_MAX])
	{
		size_t pos = 0;
		Ssh_login::Key_line line {};
		Ssh_login::Line state = Ssh_login::Line::KEY;

		/* one more round than there are slots, to see the end of the list */
		for (unsigned i = 0; i <= MAX_KEYS && state == Ssh_login::Line::KEY; i++) {
			state = Ssh_login::next_key(text, pos, line);
			if (state == Ssh_login::Line::KEY && !_import(line))
				state = Ssh_login::Line::INVALID;
		}
		_valid = state == Ssh_login::Line::END && _count > 0;
	}

	bool valid() const { return _valid; }

	bool authorised(ssh_key offered) const
	{
		bool found = false;
		for (unsigned i = 0; i < _count; i++)
			if (ssh_key_cmp(_keys[i], offered, SSH_KEY_CMP_PUBLIC) == 0)
				found = true;
		return found;
	}
};


/*
 * One SSH connection, from the accepted socket to the disconnect
 */
struct Ssh_login_test::Session
{
	Keys const &_keys;
	ssh_session _session;
	unsigned const _id;

	ssh_channel _channel = nullptr;
	unsigned _auth_requests = 0;
	bool _authenticated = false;
	bool _shell = false;
	bool _finished = false;
	Text _user {};
	Text _key {};

	ssh_server_callbacks_struct _server_cb {};
	ssh_channel_callbacks_struct _channel_cb {};

	static Session &_self(void *userdata) { return *static_cast<Session *>(userdata); }

	int _auth_pubkey(char const *user_ptr, ssh_key key, char const signature_state)
	{
		Ssh_login::User user {};
		copy_cstring(user, user_ptr ? user_ptr : "", sizeof(user));

		if (++_auth_requests > MAX_AUTH_REQUESTS) {
			_finished = true;
			return SSH_AUTH_DENIED;
		}
		if (!Ssh_login::user_name_ok(user)) {
			log("connection ", _id, ": denied, invalid user name");
			return SSH_AUTH_DENIED;
		}
		if (!_keys.authorised(key)) {
			log("connection ", _id, ": denied, unknown key ", fingerprint(key), " for user ",
			    Cstring(user));
			return SSH_AUTH_DENIED;
		}

		/* the client asks whether the key would do: tell it to go ahead and sign */
		if (signature_state == SSH_PUBLICKEY_STATE_NONE)
			return SSH_AUTH_SUCCESS;

		if (signature_state != SSH_PUBLICKEY_STATE_VALID) {
			log("connection ", _id, ": denied, invalid signature");
			return SSH_AUTH_DENIED;
		}

		_authenticated = true;
		_user = Text(Cstring(user));
		_key = fingerprint(key);
		log("connection ", _id, ": login of user ", _user, " with key ", _key);
		return SSH_AUTH_SUCCESS;
	}

	ssh_channel _open_channel()
	{
		if (!_authenticated || _channel) {
			log("connection ", _id, ": refused a further channel");
			return nullptr;
		}
		_channel = ssh_channel_new(_session);
		if (_channel && ssh_set_channel_callbacks(_channel, &_channel_cb) != SSH_OK)
			_finished = true;
		return _channel;
	}

	/* 0 accepts the shell request, 1 refuses it */
	int _shell_request()
	{
		if (_shell)
			return 1;
		_shell = true;

		Text const greeting("postern ssh login test: user ", _user, " key ", _key, "\n");
		if (ssh_channel_write(_channel, greeting.string(), (uint32_t)(greeting.length() - 1)) < 0)
			_finished = true;
		return 0;
	}

	/* echo; returns the number of bytes taken */
	int _data(void *data, uint32_t const len)
	{
		if (!_shell || ssh_channel_write(_channel, data, len) < 0)
			_finished = true;
		return (int)len;
	}

	void _eof()
	{
		if (_shell && ssh_channel_request_send_exit_status(_channel, 0) == SSH_OK &&
		    ssh_channel_send_eof(_channel) == SSH_OK)
			(void)ssh_channel_close(_channel);
		_finished = true;
	}

	static int _auth_pubkey_cb(ssh_session, char const *user, ssh_key_struct *key, char state,
	                           void *userdata)
	{
		return _self(userdata)._auth_pubkey(user, key, state);
	}

	static ssh_channel _open_channel_cb(ssh_session, void *userdata)
	{
		return _self(userdata)._open_channel();
	}

	static int _shell_request_cb(ssh_session, ssh_channel, void *userdata)
	{
		return _self(userdata)._shell_request();
	}

	static int _data_cb(ssh_session, ssh_channel, void *data, uint32_t len, int, void *userdata)
	{
		return _self(userdata)._data(data, len);
	}

	static void _eof_cb(ssh_session, ssh_channel, void *userdata) { _self(userdata)._eof(); }

	static void _close_cb(ssh_session, ssh_channel, void *userdata)
	{
		_self(userdata)._finished = true;
	}

	Session(Keys const &keys, ssh_session session, unsigned const id)
	: _keys(keys),
	  _session(session),
	  _id(id)
	{
		_server_cb.size = sizeof(_server_cb);
		_server_cb.userdata = this;
		_server_cb.auth_pubkey_function = _auth_pubkey_cb;
		_server_cb.channel_open_request_session_function = _open_channel_cb;

		_channel_cb.size = sizeof(_channel_cb);
		_channel_cb.userdata = this;
		_channel_cb.channel_shell_request_function = _shell_request_cb;
		_channel_cb.channel_data_function = _data_cb;
		_channel_cb.channel_eof_function = _eof_cb;
		_channel_cb.channel_close_function = _close_cb;
	}

	Session(Session const &) = delete;
	Session &operator=(Session const &) = delete;

	/* run the event loop until the session is over or 'seconds' have passed */
	template<typename FN> void _poll(ssh_event event, long const seconds, FN const &done_fn)
	{
		long const deadline = now_seconds() + seconds;
		unsigned const max_polls = (unsigned)(seconds * 1000 / POLL_MS) * 64;

		for (unsigned i = 0; i < max_polls && !_finished && !done_fn(); i++) {
			if (ssh_event_dopoll(event, POLL_MS) == SSH_ERROR || now_seconds() >= deadline)
				_finished = true;
		}
		if (!done_fn())
			_finished = true;
	}

	void _serve_authenticated(ssh_event event)
	{
		_poll(event, AUTH_SECONDS, [&] { return _authenticated; });
		if (!_authenticated) {
			log("connection ", _id, ": closed without a login");
			return;
		}
		_finished = false;
		_poll(event, SESSION_SECONDS, [&] { return false; });
		log("connection ", _id, ": closed");
	}

	void serve()
	{
		long kex_seconds = KEX_SECONDS;

		if (ssh_options_set(_session, SSH_OPTIONS_TIMEOUT, &kex_seconds) != SSH_OK ||
		    ssh_set_server_callbacks(_session, &_server_cb) != SSH_OK) {
			error("connection ", _id, ": cannot configure the session");
			return;
		}
		ssh_set_auth_methods(_session, SSH_AUTH_METHOD_PUBLICKEY);

		/* libssh's error text quotes what the peer sent, so it is not logged */
		if (ssh_handle_key_exchange(_session) != SSH_OK) {
			log("connection ", _id, ": key exchange failed");
			return;
		}

		ssh_event event = ssh_event_new();
		if (!event) {
			error("connection ", _id, ": no event context");
			return;
		}
		if (ssh_event_add_session(event, _session) == SSH_OK) {
			_serve_authenticated(event);
			(void)ssh_event_remove_session(event, _session);
		}
		ssh_event_free(event);
	}
};


struct Ssh_login_test::Main
{
	Libc::Env &_env;

	Attached_rom_dataspace _config_rom { _env, "config" };
	Attached_rom_dataspace _host_key_rom { _env, "host_key" };
	Attached_rom_dataspace _keys_rom { _env, "authorized_keys" };

	Node const _config { _config_rom.node() };

	unsigned const _port { _config.attribute_value("port", 22u) };
	unsigned const _max_connections { _config.attribute_value("max_connections", 64u) };

	char _host_key[HOST_KEY_MAX] {};
	char _keys_text[KEYS_TEXT_MAX] {};

	static bool _set(ssh_bind bind, ssh_bind_options_e const option, void const *value)
	{
		return ssh_bind_options_set(bind, option, value) == SSH_OK;
	}

	/* address, port and host key; no configuration file is read */
	bool _configure_listener(ssh_bind bind)
	{
		bool const process_config = false;
		unsigned const port = _port;

		return _set(bind, SSH_BIND_OPTIONS_PROCESS_CONFIG, &process_config) &&
		       _set(bind, SSH_BIND_OPTIONS_BINDADDR, "0.0.0.0") &&
		       _set(bind, SSH_BIND_OPTIONS_BINDPORT, &port) &&
		       _set(bind, SSH_BIND_OPTIONS_IMPORT_KEY_STR, _host_key);
	}

	/* the fixed algorithm lists in place of libssh's defaults */
	static bool _configure_algorithms(ssh_bind bind)
	{
		return _set(bind, SSH_BIND_OPTIONS_KEY_EXCHANGE, KEX) &&
		       _set(bind, SSH_BIND_OPTIONS_CIPHERS_C_S, CIPHERS) &&
		       _set(bind, SSH_BIND_OPTIONS_CIPHERS_S_C, CIPHERS) &&
		       _set(bind, SSH_BIND_OPTIONS_HMAC_C_S, MACS) &&
		       _set(bind, SSH_BIND_OPTIONS_HMAC_S_C, MACS) &&
		       _set(bind, SSH_BIND_OPTIONS_HOSTKEY_ALGORITHMS, HOST_KEY_ALGORITHMS) &&
		       _set(bind, SSH_BIND_OPTIONS_PUBKEY_ACCEPTED_KEY_TYPES, CLIENT_KEY_ALGORITHMS);
	}

	/* accept and serve one connection after the other, a bounded number */
	void _accept_loop(ssh_bind bind, Keys const &keys)
	{
		for (unsigned id = 1; id <= _max_connections; id++) {
			ssh_session session = ssh_new();
			if (!session) {
				error("out of memory for a session");
				return;
			}
			if (ssh_bind_accept(bind, session) == SSH_OK) {
				Session connection(keys, session, id);
				connection.serve();
				ssh_disconnect(session);
			} else {
				error("accept failed: ", Cstring(ssh_get_error(bind)));
			}
			ssh_free(session);
		}
		log("connection budget of ", _max_connections, " used up, no further connections");
	}

	/* the ROM modules are text of bounded length and libssh starts */
	bool _inputs_ok()
	{
		if (_port == 0 || _port > 65535 || !rom_text(_host_key_rom, _host_key) ||
		    !rom_text(_keys_rom, _keys_text)) {
			error("invalid configuration, host key or key list");
			return false;
		}
		if (ssh_init() != SSH_OK) {
			error("libssh initialisation failed");
			return false;
		}
		return true;
	}

	void _run()
	{
		if (!_inputs_ok())
			return;

		Keys const keys(_keys_text);
		ssh_bind bind = ssh_bind_new();

		if (!keys.valid() || !bind || !_configure_listener(bind) || !_configure_algorithms(bind)) {
			error("invalid key list or server settings");
			return;
		}
		if (ssh_bind_listen(bind) != SSH_OK) {
			error("cannot listen: ", Cstring(ssh_get_error(bind)));
			return;
		}
		log("listening on port ", _port, " with libssh ", Cstring(ssh_version(0)));
		_accept_loop(bind, keys);
	}

	Main(Libc::Env &env)
	: _env(env)
	{
		Libc::with_libc([&] { _run(); });
	}
};


void Libc::Component::construct(Libc::Env &env)
{
	static Ssh_login_test::Main main(env); // NOLINT(misc-const-correctness)
}
