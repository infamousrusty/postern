# libssh port

The SSH library for the console bridge is the project's own port of
libssh. Why SSH and why an own port is recorded in
[ADR-0018](adr/0018-ssh-on-own-libssh-port-for-the-console.md); how the
port deals with the features the OpenSSL port lacks is recorded in
[ADR-0019](adr/0019-libssh-port-without-finite-field-diffie-hellman-and-triple-des.md).
This document describes the port as built and how to maintain it.

The port exists and is proven by a login test. The console bridge that will
use it is not built yet (milestone M5).

## What is ported

| Item | Value |
| --- | --- |
| Library | libssh 0.12.2, released 28 July 2026, LGPL 2.1 or later |
| Source | `https://gitlab.com/libssh/libssh-mirror.git`, commit `07430deb9b97b751ec5ea5a7fc307f40bf042e0a` (tag `libssh-0.12.2`) |
| Port description | `repos/endpoint/ports/libssh.port`, hash in `repos/endpoint/ports/libssh.hash` and `pins.env` |
| Patches | `repos/endpoint/src/lib/libssh/*.patch`, part of the port hash |
| Build rules | `repos/endpoint/lib/mk/libssh.mk`, static library `libssh` |
| Cryptography | `libcrypto` of the OpenSSL 3.5 port, unchanged |
| Compiled | 60 C files of about 63,000 lines; the release's `src` directory holds about 81,000 |

Nothing is compiled when the port is prepared. The port step creates one
file, `libssh_version.h`, from upstream's template and the version number.

## Build configuration

Upstream configures libssh with CMake, which probes the build machine and
writes `config.h`. Here `config.h` is an empty file and every setting is a
compiler option in `lib/mk/libssh.mk`, in three groups: features, what
Genode's C library provides, and what the OpenSSL port provides.

| Feature | State |
| --- | --- |
| Server (`WITH_SERVER`) | On |
| OpenSSL back end | On; libgcrypt and Mbed TLS back ends not compiled |
| SFTP, SCP | Not compiled |
| GSSAPI | Not compiled |
| Compression (zlib) | Off; only `none` is offered |
| DH group exchange (`WITH_GEX`) | Off |
| Finite-field Diffie-Hellman | Compiled, not usable: the OpenSSL port has no DH (ADR-0019) |
| Triple DES, Blowfish | Off |
| `none` cipher and MAC | Off |
| PKCS#11, FIDO2 client code | Off. Verifying a security-key signature is part of the common code and stays |
| Packet capture, call tracing | Off |
| Running commands from configuration (`WITH_EXEC`) | Off |
| Configuration files | Paths point to `/nonexistent`; a server also switches parsing off |
| Thread-local storage, constructor attributes | Not used; a component calls `ssh_init()` itself |

Hybrid post-quantum key exchange is available without OpenSSL's ML-KEM,
which the OpenSSL port switches off: libssh brings its own code for
`sntrup761x25519-sha512` and `mlkem768x25519-sha256`.

Client-side files that libssh's common code refers to (`client.c`,
`auth.c`, `config.c`, `agent.c`, `knownhosts.c`) are compiled. The linker
drops the functions a component does not reach.

## Patches

| Patch | What it does | Upstream |
| --- | --- | --- |
| `01-build-without-3des.patch` | Lets libssh compile against an OpenSSL without DES. libssh already drops `3des-cbc` from its cipher table in that case; the patch applies the same condition to the two places that still name the cipher. Six added lines | Not submitted. Suitable to offer |

Patches carry libssh's licence. `tool/setup.sh` fails if a patch does not
apply.

## How a component uses it

A component names `libssh` and `libcrypto3` in its `LIBS`. The login test
server, `repos/endpoint/src/app/ssh_login_test`, is the reference:

- It sets every algorithm list itself and switches configuration parsing
  off. libssh's defaults include methods this build cannot serve.
- It registers handlers only for what it allows. libssh answers every
  request without a handler with a failure.
- It sets a time bound on the key exchange (`SSH_OPTIONS_TIMEOUT`). As
  read from the source, libssh sets none of its own for a server session;
  the scenario tests the bound that is set, not the default.
- It does not log libssh's error text for a failed key exchange, because
  that text quotes what the peer sent.
- libssh's interface is C with callbacks, so the component hands out
  function pointers in its callback tables. That is an accepted deviation
  from coding rule 9, limited to those tables
  ([coding rules](coding-rules.md)).
- libssh allocates memory throughout a connection. As with OpenSSL and
  lwIP, that is bounded only by the component's RAM quota.

## What the login test showed

`make ssh-login` runs the scenario described in
[testing](testing/README.md#scenario-ssh-login-the-libssh-port). Beyond
the pass criteria listed there, the work on the port established:

- libssh 0.12.2 needed none of the four patches that Genode's removed port
  of libssh 0.8.4 carried. Listening, accepting and polling work on
  Genode's C library with lwIP as they are.
- The `Bit_array: invalid clear` message of
  [limitations](limitations.md) entry 24 did not appear in any run of this
  scenario, which uses the same C library, lwIP and `libcrypto` as the log
  forwarder but accepts connections instead of opening them.
- libssh does not answer an authentication request whose signature is
  invalid. It drops the request, and the client waits until the server's
  own time bound closes the connection. A server therefore needs that
  bound.

## Audit findings against the pinned version

The first dependency audit of libssh 0.12.2 reported six CVEs, one of
them rated high. All six are fixed in the pinned source: upstream's
changelog lists them under 0.12.1 and 0.12.2, and the fixing commits are
ancestors of the pinned commit. The database records carry no fixed
version, so the scanner matches any libssh. The high finding has an
expiring entry in the exception register ([CI controls](ci.md), EX-4);
the others are reported without gating. A match of this kind is checked
against the Git history before it is excepted, never assumed.

## Moving to a new libssh release

libssh publishes security releases a few times a year. The dependency
audit fails when a critical or high finding is published against the
pinned version ([CI controls](ci.md)); that is the trigger. A new patch
release without such a finding should still be taken within its month.

1. Read the release's entry in upstream's `CHANGELOG`.
2. In `repos/endpoint/ports/libssh.port`, change `VERSION` and
   `REV(libssh)`. Take the commit from the release tag in the upstream
   repository (`git ls-remote --tags`, the line ending in `^{}`). Change
   `LIBSSH_VERSION` in `repos/endpoint/lib/mk/libssh.mk` to match.
3. Compare upstream's `src/CMakeLists.txt` and `config.h.cmake` with the
   previous release (`git diff <old tag> <new tag> -- src/CMakeLists.txt
   config.h.cmake DefineOptions.cmake`). Carry new or removed source files
   and new settings over to `libssh.mk`. A new optional feature stays off
   unless a decision record says otherwise.
4. Run `work/genode/tool/ports/update_hash libssh
   REPOSITORIES=$PWD/repos/endpoint`, copy the new content of
   `repos/endpoint/ports/libssh.hash` into `PORT_LIBSSH` in `pins.env`,
   and run `make setup`. If a patch no longer applies, rework it against
   the new source and repeat.
5. Run `make ssh-login test analyze tidy lint` and `tool/audit.sh`.
6. Update the [platform record](platform-record.md), the table at the top
   of this document and the limitations register, and open a pull request
   that states where each new value comes from.

A patch release with patches that still apply is about an hour of work
including the test runs. A new minor series (0.13) changes the source list
and the options and should be planned as a piece of work of its own. Both
figures are estimates.

## Limits

These are entries 26 to 29 of the [limitations register](limitations.md):
nobody else maintains or reviews this port; the pin rests on a Git commit
name without a signature check; the test server's algorithm list and
limits are provisional; and that a security key signs only when touched is
not claimed.
