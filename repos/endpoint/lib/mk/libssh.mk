# SPDX-License-Identifier: AGPL-3.0-only
#
# libssh 0.12 as a static library: SSH server on the OpenSSL back end
# (ports/libssh.port, ADR-0018). The source list and the configuration
# below replace upstream's CMake build.
LIBSSH_SRC_DIR := $(call select_from_ports,libssh)/src/lib/libssh

LIBS += libc libcrypto3

# config.h (empty, see the file) comes first
INC_DIR += $(REP_DIR)/src/lib/libssh
INC_DIR += $(LIBSSH_SRC_DIR)/include
INC_DIR += $(LIBSSH_SRC_DIR)/src

# Sources of upstream's src/CMakeLists.txt for WITH_SERVER=ON on libcrypto
# with every other option off, less eight files of the common list that a
# server does not reach: connect.c, connector.c, getpass.c, known_hosts.c,
# legacy.c, pcap.c, scp.c, ttyopts.c. Not compiled either: the libgcrypt
# and Mbed TLS back ends, SFTP, GSSAPI, DH group exchange, the FIDO2 client
# code. Client-side files that the common code refers to (client.c, auth.c,
# config.c, agent.c, knownhosts.c) stay in the list; the linker drops what
# the component does not reach.
SRC_C += \
	agent.c \
	auth.c \
	base64.c \
	bignum.c \
	bind.c \
	bind_config.c \
	buffer.c \
	callbacks.c \
	channels.c \
	client.c \
	config.c \
	config_parser.c \
	crypto_common.c \
	curve25519.c \
	curve25519_crypto.c \
	dh.c \
	dh_crypto.c \
	ecdh.c \
	ecdh_crypto.c \
	error.c \
	external/bcrypt_pbkdf.c \
	external/blowfish.c \
	external/libcrux_mlkem768_sha3.c \
	external/sntrup761.c \
	getrandom_crypto.c \
	gzip.c \
	hybrid_mlkem.c \
	init.c \
	kdf.c \
	kex.c \
	knownhosts.c \
	libcrypto.c \
	log.c \
	match.c \
	md_crypto.c \
	messages.c \
	misc.c \
	mlkem.c \
	mlkem_native.c \
	options.c \
	packet.c \
	packet_cb.c \
	packet_crypt.c \
	pki.c \
	pki_container_openssh.c \
	pki_context.c \
	pki_crypto.c \
	pki_ed25519_common.c \
	poll.c \
	server.c \
	session.c \
	sntrup761.c \
	socket.c \
	string.c \
	threads.c \
	threads/libcrypto.c \
	threads/noop.c \
	threads/pthread.c \
	token.c \
	wrapper.c \
	# end of SRC_C

# --- what upstream's config.h would hold ----------------------------------
LIBSSH_VERSION := 0.12.2
CC_OPT += -DPACKAGE=\"libssh\" -DVERSION=\"$(LIBSSH_VERSION)\"
CC_OPT += -DLIBSSH_STATIC -D_GNU_SOURCE

# no configuration file is ever read: the paths do not exist in the image
CC_OPT += -DGLOBAL_CONF_DIR=\"/nonexistent\"
CC_OPT += -DGLOBAL_BIND_CONFIG=\"/nonexistent/libssh_server_config\"
CC_OPT += -DGLOBAL_CLIENT_CONFIG=\"/nonexistent/ssh_config\"

# features: server on libcrypto, nothing else
CC_OPT += -DWITH_SERVER=1 -DHAVE_LIBCRYPTO=1

# what Genode's C library and the toolchain provide
CC_OPT += $(addprefix -DHAVE_,$(addsuffix =1, \
	ARPA_INET_H SYS_TIME_H TERMIOS_H UNISTD_H STDINT_H PTHREAD_H \
	SNPRINTF VSNPRINTF ISBLANK STRNCPY STRNDUP GETADDRINFO POLL SELECT \
	CLOCK_GETTIME STRTOULL EXPLICIT_BZERO PTHREAD \
	FALLTHROUGH_ATTRIBUTE UNUSED_ATTRIBUTE \
	GCC_VOLATILE_MEMORY_PROTECTION COMPILER__FUNC__ COMPILER__FUNCTION__))

# what the OpenSSL port provides (ports/openssl.port)
CC_OPT += $(addprefix -DHAVE_OPENSSL_,$(addsuffix =1, \
	AES_H ECDH_H EC_H ECDSA_H ECC EVP_CHACHA20 EVP_KDF_CTX))
CC_OPT += -DHAVE_ECC=1

vpath %.c $(LIBSSH_SRC_DIR)/src

# third-party C code: not held to the project's warning level
CC_CXX_WARN_STRICT =
