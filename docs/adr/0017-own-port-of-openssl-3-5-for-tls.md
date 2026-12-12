# ADR-0017: Own port of OpenSSL 3.5 for TLS

- Status: Accepted
- Date: 2026-12-12
- Deciders: maintainer

## Context

[ADR-0016](0016-openssl-1-1-1w-for-lab-use-only.md) accepted OpenSSL
1.1.1w, the only TLS library in the pinned Genode release 26.11, for lab
networks until it is replaced, and made the replacement the next piece of
work. The maintainer asked for OpenSSL 3.5 at its newest patch release,
pinned.

Facts established while doing it:

- OpenSSL 3.5 is a long-term support series. Its newest release on 12
  December 2026 is 3.5.10, dated 1 December 2026.
- The community repository genode-world packages OpenSSL 3.5.7 for
  Genode's Goa tool. The dependency audit's data lists fixes in 3.5.8,
  3.5.9 and 3.5.10. Goa is a second build tool beside the one this
  repository uses, and it takes Genode's libraries from the binary depot,
  whereas everything in the image is built from source
  ([ADR-0008](0008-pin-upstream-by-commit-and-hash.md)).
- OpenSSL 3.5.10, configured for a generic 64-bit Linux target without
  assembler code and without threads, compiles unchanged against Genode's
  C library with the Genode toolchain. No patch is needed.
- The log forwarder needed no source change. It uses 29 functions of the
  TLS client, the certificate store and PEM loading, all present in 3.5.
- The M4 scenario passes with it: delivery over TLS 1.3 to the test
  rsyslog, refusal of both impostors, reconnection.

## Decision

The repository carries its own port of OpenSSL 3.5, pinned by the
tarball's SHA-256 and by Genode's port hash, and built from source by the
existing build system as two static libraries that only the log forwarder
links.

- Port description: `repos/endpoint/ports/openssl.port`. It downloads the
  release tarball from the OpenSSL project's GitHub releases, checks its
  hash, runs OpenSSL's `Configure` with a fixed feature set and lets
  OpenSSL generate its headers and tables. Nothing is compiled at that
  point.
- Feature set: TLS 1.3 only, X.509, RSA, ECDSA, EdDSA, AES-GCM,
  ChaCha20-Poly1305, SHA-1, SHA-2, SHA-3. Switched off: older protocol
  versions, DTLS, QUIC, compression, engines, loadable modules, the
  configuration file, deprecated interfaces, threads, and the algorithms
  TLS 1.3 with X.509 does not need.
- No assembler code. The C implementations are used, with OpenSSL's
  constant-time AES (`OPENSSL_AES_CONST_TIME`) in place of the table-based
  one.
- The list of compiled files is generated from OpenSSL's own build
  description by `tool/openssl-sources.sh` and committed, so a change in
  what is compiled into the image appears in a diff.
- The 21 exceptions of register entry EX-3 are removed with this change.
  This record supersedes ADR-0016.

## Alternatives considered

- The genode-world package through Goa. Not chosen: behind on patch
  releases, a second build tool, and binary inputs from the depot.
- GnuTLS from genode-world. Not chosen for the same reasons, and the
  forwarder would have to be rewritten against another interface.
- A smaller TLS 1.3 library (for example BearSSL or Mbed TLS). Not chosen
  now: no Genode port in the pinned release, a rewrite of the forwarder's
  TLS code, and BearSSL has no TLS 1.3. Worth revisiting for the console
  bridge, where the library faces unauthenticated inbound connections.
- Waiting for a Genode release with OpenSSL 3. Not chosen: no date is
  known, and the exceptions expire on 31 January 2027.
- Building with OpenSSL's assembler code. Deferred: it needs generated
  assembler files per architecture and CPU feature detection at run time,
  and log lines do not need the speed.

## Consequences

- The project now maintains a port. Each OpenSSL 3.5 patch release must be
  taken up by changing the version and hash in the port description,
  regenerating the source list and rerunning M4. The dependency audit
  fails when a critical or high finding is published against the pinned
  version, which is the trigger.
- The image contains about 730 C files of OpenSSL, far more than the
  forwarder uses, because the provider architecture links every enabled
  algorithm. Reducing the feature set further is possible and not yet
  done.
- The C implementations of the remaining primitives are the ones OpenSSL
  ships for platforms without assembler support. AES is constant-time by
  the option above. The GHASH and elliptic-curve code paths without
  assembler have not been reviewed for timing behaviour
  ([limitations](../limitations.md), entry 15).
- The port's generated headers come from OpenSSL's Perl scripts run on the
  build machine. A different result on another machine would show as a
  build difference; it is not checked separately.
- The untraced `Bit_array: invalid clear` message (limitations entry 24)
  appears with 3.5.10 as it did with 1.1.1w, so it does not come from the
  old library.
- The lab-only restriction of ADR-0016 falls away as far as the TLS
  library is concerned. The other limits of M4 stay: test servers only,
  unauthenticated time, client key in the image.

## References

- OpenSSL 3.5.10 release, <https://github.com/openssl/openssl/releases>,
  with the published SHA-256 of the tarball.
- genode-world, `crypto/openssl3/import`, at
  <https://codeberg.org/genodelabs/genode-world> (commit `f643fce`).
- [Platform record](../platform-record.md), [CI controls](../ci.md),
  [log forwarder](../log-forwarder.md).
