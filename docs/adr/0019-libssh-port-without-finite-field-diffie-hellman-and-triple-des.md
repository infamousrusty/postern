# ADR-0019: libssh port without finite-field Diffie-Hellman and Triple DES

- Status: Accepted
- Date: 2026-12-12
- Deciders: maintainer

## Context

[ADR-0018](0018-ssh-on-own-libssh-port-for-the-console.md) decided that the
console bridge terminates SSH on an own port of libssh 0.12, built on the
project's OpenSSL 3.5 `libcrypto`
([ADR-0017](0017-own-port-of-openssl-3-5-for-tls.md)). It left one point
open: libssh's OpenSSL back end compiles its Diffie-Hellman code
unconditionally, while the OpenSSL port is configured with `no-dh`. Either
the OpenSSL feature set grows or libssh is changed.

Facts established while porting libssh 0.12.2:

- libssh's Diffie-Hellman file (`src/dh_crypto.c`) compiles and links
  against the `no-dh` OpenSSL without change. With OpenSSL 3 it uses only
  the generic key interface (`EVP_PKEY`), which exists whether or not an
  algorithm is built. What `no-dh` removes is the implementation: a request
  for a `DH` key fails at run time.
- The one thing that does not compile is Triple DES. The OpenSSL port is
  configured with `no-des`, so `EVP_des_ede3_cbc()` is not declared.
  libssh already leaves `3des-cbc` out of its cipher table when it is told
  that OpenSSL has no DES header, but two other places name the cipher
  regardless.
- Building OpenSSL with DH would add 16 source files, about 5,000 lines,
  to `libcrypto`. It would also change the log forwarder: OpenSSL's default
  TLS group list ends in `ffdhe2048:ffdhe3072`, which a build with DH
  offers in every handshake.
- libssh offers, without finite-field Diffie-Hellman, the key exchange
  methods `curve25519-sha256`, `sntrup761x25519-sha512`,
  `mlkem768x25519-sha256` and the NIST-curve methods. The stock OpenSSH
  client of Ubuntu 24.04 (9.6) prefers `sntrup761x25519-sha512` and
  supports `curve25519-sha256`. No supported client needs finite-field
  Diffie-Hellman or Triple DES.
- libssh builds with CMake. A Genode port needs the source list and the
  configuration header written out by hand, as the removed Genode port of
  libssh 0.8.4 did. That port's four patches (two for the event loop, two
  for SFTP) were not needed for 0.12.2.
- The libssh project's server at `libssh.org` publishes signed release
  tarballs. Its Git repository is developed on GitLab
  (`gitlab.com/libssh/libssh-mirror`), where the release tags live.

## Decision

The OpenSSL port stays as it is, without Diffie-Hellman and without DES.
libssh is built with one patch that lets it compile without Triple DES, and
finite-field Diffie-Hellman is switched off by never offering it.

- Port description: `repos/endpoint/ports/libssh.port`. It fetches libssh
  from the project's GitLab repository at the commit of the release tag
  `libssh-0.12.2` and applies the patches under
  `repos/endpoint/src/lib/libssh`. The commit hash is the content pin; the
  port hash in `pins.env` covers the port description and the patches.
- Build rules: `repos/endpoint/lib/mk/libssh.mk`, a static library. The
  source list is upstream's for a server on `libcrypto` with every optional
  feature off, less eight files a server does not reach. The settings that
  upstream's CMake would probe are fixed compiler options in the same
  file.
- Patch `01-build-without-3des.patch`: the two remaining mentions of
  `3des-cbc` follow the condition libssh already uses for its cipher
  table. Six added lines, no change for a build that has DES.
- Finite-field Diffie-Hellman: no patch. A server sets its key exchange
  list explicitly and leaves the `diffie-hellman-*` methods out. If one
  were negotiated all the same, the key generation would fail in OpenSSL
  and the handshake with it. Group exchange (`WITH_GEX`) is not compiled.
- The SSH login scenario checks that the server offers neither and that a
  client asking for either is turned away.

The details of the port, and how to move it to a new release, are in
[libssh port](../libssh-port.md).

## Alternatives considered

- **Build OpenSSL with DH.** Not chosen: about 5,000 more lines in the
  library that faces the network, an algorithm nobody needs, and a change
  to what the log forwarder offers in TLS unless its group list is then
  restricted as well.
- **Patch libssh to remove its Diffie-Hellman code.** Not chosen: the code
  is woven into the common key exchange path (`dh.c` computes the session
  identifier for every method), so the patch would be large and would
  have to be redone at each release. The code that stays is unreachable
  without the OpenSSL implementation.
- **Patch libssh's default key exchange list.** Not chosen: a patch to
  carry for a default the server never uses. Revisit if a component ever
  relies on libssh's defaults.
- **Build OpenSSL with DES instead of patching libssh.** Not chosen: it
  adds a legacy cipher to the TLS library to save a six-line patch.
- **Fetch the signed release tarball from `libssh.org`.** Not chosen for
  now: the commit hash pins the same content, and the tarball's signature
  would have to be verified by hand at each update either way. The cost is
  that the pin rests on Git's SHA-1 object names and on GitLab serving the
  repository. Revisit if the port tool gains signature checks.

## Consequences

- The port carries one patch, which must be applied again at each libssh
  release, and a hand-written source list and configuration that must be
  compared with upstream's `src/CMakeLists.txt` and `config.h.cmake` at
  each release. `tool/setup.sh` fails if the patch no longer applies.
- libssh's Diffie-Hellman source is compiled although it cannot work. It
  is dead code, not removed code. The linker drops what the component does
  not reach.
- A component that forgets to set the key exchange list would advertise
  `diffie-hellman-*` methods that then fail. The login scenario guards the
  test server against this; the console bridge needs the same check.
- The OpenSSL port's feature list and source lists do not change, so the
  log forwarder is unaffected.
- A build machine now also needs outbound HTTPS to `gitlab.com`.
- libssh is under the LGPL 2.1 or later and is linked statically into a
  component under the AGPL 3.0. The LGPL permits use under the GPL, and
  with it this combination; the complete corresponding source is this
  repository and its pinned inputs. Patches to libssh carry libssh's
  licence so that they can be offered upstream.

## References

- [ADR-0008](0008-pin-upstream-by-commit-and-hash.md),
  [ADR-0017](0017-own-port-of-openssl-3-5-for-tls.md),
  [ADR-0018](0018-ssh-on-own-libssh-port-for-the-console.md).
- libssh 0.12.2 source at commit
  [`07430de`](https://gitlab.com/libssh/libssh-mirror/-/tree/07430deb9b97b751ec5ea5a7fc307f40bf042e0a):
  `src/CMakeLists.txt`, `config.h.cmake`, `src/dh_crypto.c`,
  `src/libcrypto.c`, `src/kex.c`.
- OpenSSL 3.5.10 source: `ssl/t1_lib.c` (default group list), and the
  source lists of a configuration with and without `no-dh`, compared with
  `tool/openssl-sources.sh`.
- [libssh port](../libssh-port.md), [platform record](../platform-record.md),
  [testing](../testing/README.md).
