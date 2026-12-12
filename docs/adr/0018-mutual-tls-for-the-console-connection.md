# ADR-0018: Secure the console connection with mutual TLS behind a replaceable transport

- Status: Proposed
- Date: 2026-12-12
- Deciders: maintainer

## Context

The console bridge (milestone M5) accepts the operator's connection on one
inbound port, which must be mutually authenticated and encrypted
([ADR-0009](0009-first-product-secure-console-server.md)). It is the most
exposed own component: whatever terminates the connection parses bytes from
anyone on the development network before that party is authenticated
(threat T9 in the [threat model](../security/threat-model.md)). The
transport was left open and has to be decided before M5 starts.

The maintainer's preference before this analysis was SSH. Mutual TLS is
being introduced in the surrounding infrastructure, so it was not to be
ruled out, and a design that can start with one and move to the other was
asked for.

### What Genode 26.11 offers

Checked against the pinned release (commit `debb0cc`) and genode-world at
commit `f643fce` (10 December 2026).

- **No SSH server.** The `libssh` port in the main repository was at
  version 0.8.4, a 2018 release. It was removed in September 2026 together
  with its only remaining user, the `ssh_server` component in genode-world
  (the former `ssh_terminal` of Genode 18.11, moved out of the main
  repository in 2021). The 26.11 release notes list `ssh_server` among the
  removed components. It was 3,881 lines, included SFTP and password
  login, and was configured in XML, which Genode 26.11 no longer reads.
- **OpenSSH is a client only.** genode-world carries OpenSSH 10.3p1 as a
  Goa project. The 26.08 release notes say that only `ssh(1)` and
  `ssh-keygen(1)` are expected to work. The server could not be made to
  fit without a Unix environment in any case: since OpenSSH 9.8 `sshd`
  forks and executes a separate `sshd-session` program for every
  connection, since 10.0 a third program, `sshd-auth`, and a session ends
  in a login shell or a forced command under a user account.
- **Plain TCP only for terminals.** `tcp_terminal` offers a terminal
  session on a TCP port with no encryption and no authentication.
- **WireGuard is present but disclaimed.** The port of the Linux WireGuard
  driver carries a warning in its own README: it "has not been exposed to
  a sufficient amount of real-world testing", and its authors "strongly
  recommend not to use it in any security-critical scenarios".
- **TLS.** The release's own OpenSSL is 1.1.1w, renamed `openssl-minimal`
  in 26.11 to mark it as not for use by external components
  ([ADR-0016](0016-openssl-1-1-1w-for-lab-use-only.md)). The project
  replaced it with an own port of OpenSSL 3.5.10
  ([ADR-0017](0017-own-port-of-openssl-3-5-for-tls.md)). That port is
  restricted to TLS 1.3 and already contains the TLS server code. The 3.5
  series is a long-term support release maintained until 8 April 2030.

### What an SSH server would have to be built from

- **libssh 0.12.2** (28 July 2026, LGPL-2.1) is the only maintained SSH
  server library that fits a single-process component and can use the
  OpenSSL `libcrypto` the project already ports (minimum 1.1.1). Its
  source tree is about 112,000 lines; about 74,000 remain without the
  other cryptographic back ends, SFTP, SCP and GSSAPI (own count, an upper
  bound). It is actively maintained and still yields memory-safety fixes
  in core paths: the security release 0.12.1 of July 2026 fixed ten CVEs,
  among them a use-after-free in channel data callbacks, and an
  off-by-one overflow in keyboard-interactive authentication. It builds
  with CMake, so a Genode port means hand-written build rules and a
  hand-written configuration header. The removed Genode port also carried
  four patches, two of them to libssh's event handling.
- **wolfSSH 1.6.0** (GPL-3.0-or-later or commercial) is written for
  embedded single-process use, but needs wolfCrypt, a second cryptographic
  library beside OpenSSL.
- **OpenSSH and Dropbear** assume the Unix process model: a process per
  connection, user accounts, pseudo-terminals and a shell.

### What exists in the repository

The log forwarder ([ADR-0011](0011-syslog-over-tls-to-rsyslog.md)) is a
TLS 1.3 client with a pinned CA and a client certificate. Its TLS code is
303 lines. It disables the certificate validity-time check, because the
endpoint's clock is unauthenticated
([ADR-0012](0012-sntp-from-internal-time-server.md)); trust rests on the
pinned CA alone. A small certificate authority is already a prerequisite
for M4 ([operations](../operations.md)).

### Comparison

| Criterion | Mutual TLS on the OpenSSL 3.5 port | SSH on an own libssh port | WireGuard with `tcp_terminal` |
| --- | --- | --- | --- |
| Shipped and maintained by Genode | No, own port already decided for M4 | No, removed in 2026 as unmaintained | Yes, with a warning against security-critical use |
| New third-party code in the image | None | libssh, about 74,000 to 112,000 lines, on top of `libcrypto` | None |
| Own code for the transport (estimate) | A few hundred lines, modelled on the forwarder's TLS code | The port (build rules, configuration, patches) plus several hundred lines of server callbacks | Configuration only |
| Code reachable before authentication | TLS 1.3 handshake and X.509 parsing of the client certificate, in OpenSSL | SSH key exchange and packet layer in libssh, primitives in `libcrypto`; no X.509 | One handshake message, in a port its authors do not vouch for |
| Protocol features to switch off | Session tickets, early data | Shell, exec, subsystems, port and agent forwarding, passwords, keyboard-interactive, GSSAPI, compression | None |
| Who is authenticated | The operator's key, per connection | The operator's key, per connection | The workstation's tunnel; any local process can use it |
| Operator's client | `openssl s_client` or `socat` behind a wrapper script | `ssh`, on every workstation | A tunnel set up as root, then a plain TCP client |
| Hardware-held operator key | PKCS#11 token (PIV smart card), workable but awkward | FIDO2 security key (`sk-ssh-ed25519`), simple | Not supported |
| Credentials to manage | CA, server certificate, one client certificate per operator | Host key pinned on the workstation, one public key per operator; no CA | One key pair per side |
| Upstream fixes to track | OpenSSL 3.5, already tracked for M4 | OpenSSL 3.5 and libssh | Genode releases |
| Fit with the existing stack | Same library, same CA, same pattern as the log forwarder | A second protocol stack beside TLS | Leaves the bridge itself unauthenticated |

In all three cases revoking an operator means building a new image
([ADR-0007](0007-static-single-purpose-images.md)), and the relay between
the connection and the device's terminal session is own code.

## Decision

The console bridge terminates TLS 1.3 with mutual authentication, using
the project's OpenSSL 3.5 port, and keeps the transport behind an
interface narrow enough that SSH can be added or substituted later without
touching the rest of the bridge.

Transport:

- TLS 1.3 only, no session tickets, no resumption, no early data, a short
  certificate chain limit. The bridge presents a server certificate whose
  key is in the image.
- The operator presents a client certificate. It must chain to an operator
  CA pinned in the image, **and** the SHA-256 fingerprint of its public
  key must be listed in the bridge's configuration against the device it
  may reach. Authorisation is by key, not by a name in the certificate.
- Certificate validity dates are not checked, for the reason given in
  ADR-0011. An operator is removed by removing the fingerprint and
  shipping a new image.
- The bridge is built on the OpenSSL 3.5 port of ADR-0017, never on
  OpenSSL 1.1.1w.

Replaceable transport:

- The transport code exposes three things to the rest of the bridge: the
  fingerprint of the authenticated peer key, a byte stream in each
  direction, and close. No code above that interface includes a TLS
  header.
- Authorisation, the relay to the terminal session and the audit records
  are written against that interface as Genode-free, host-tested logic
  ([coding rules](../coding-rules.md)).
- The policy is a list of operator keys and the device each may reach.
  That is the shape of an SSH `authorized_keys` file, so the same policy
  serves either transport.

SSH is deferred, not rejected. It is revisited, in a record of its own,
when either Genode ships a maintained SSH server again, or use of the
product shows that the operator-side advantages of SSH are worth owning a
libssh port. It would then be a second transport behind the same
interface.

On the workstation the operator uses stock tools, `openssl s_client` or
`socat`, through a wrapper script that the repository provides and
documents with M5.

## Alternatives considered

- **SSH on an own port of libssh 0.12.** The strongest alternative and the
  maintainer's initial preference. It gives the better operator
  experience: `ssh` is on every workstation, handles the terminal
  correctly, needs no CA, and supports FIDO2 keys that require a touch per
  login, which is the best practical defence against a stolen operator
  credential. It also keeps X.509 parsing off the inbound port. Not chosen
  for the first version because Genode offers nothing to build on: the
  project would add and maintain a second protocol library of roughly
  100,000 lines on its most exposed port, with one maintainer, where the
  TLS library is already carried, pinned and audited. Starting with TLS
  costs SSH nothing: the port would be the same work later as now.
- **Reviving Genode's removed `ssh_server`.** Rejected. It is 3,881 lines
  built for a broader purpose (SFTP, passwords, dynamic terminals),
  written against an older libssh and an XML configuration. A purpose-made
  front end would be smaller than the adaptation.
- **OpenSSH `sshd` or Dropbear.** Rejected: both need a Unix process
  environment inside the image, which contradicts
  [ADR-0007](0007-static-single-purpose-images.md), and Genode's own
  OpenSSH package does not claim a working server.
- **wolfSSH.** Rejected: it brings a second cryptographic library.
- **WireGuard in front of `tcp_terminal`.** The least own code, but
  rejected as the sole control: Genode's port is explicitly not
  recommended for security-critical use, it authenticates a tunnel rather
  than an operator, and it gives no per-device authorisation. It could
  later wrap the TLS service as a second layer; that is not decided here.
- **Supporting TLS and SSH from the start.** Rejected: twice the exposed
  code before the first console session has been served.

## Consequences

- No new dependency. One cryptographic library, one CA and one credential
  pattern cover logs and console sessions.
- The operator's client is less convenient than `ssh`. Raw terminal mode,
  the escape character and the certificate options have to be wrapped in a
  script, and a hardware-held key needs a PKCS#11 token rather than a
  FIDO2 key. This is the main cost of the decision.
- OpenSSL's TLS server and X.509 parser face the development network
  before authentication. The project now has to take OpenSSL 3.5 patch
  releases promptly, not merely before an exception expires; the
  dependency audit remains the alarm ([CI controls](../ci.md)).
- The port builds without assembler code, and its portable C code is not
  reviewed for timing behaviour
  ([limitations](../limitations.md), entry 15). For a client that mattered
  little. A server signs with a long-term key on request, so the key type
  for the bridge must be chosen with that in mind in M5.
- The untraced `Bit_array: invalid clear` error (limitations, entry 24)
  should be traced before an inbound service relies on the same C library
  and network path.
- The port has post-quantum key exchange switched off. Whether console
  sessions need protection against later decryption of recorded traffic
  is an open item for M5; OpenSSL 3.5 can provide a hybrid group if the
  feature set is extended.
- Certificate expiry has no effect on the endpoint. The fingerprint list
  in the image is the revocation mechanism, which makes every operator
  change an image build.
- If SSH is added later, the libssh port, its upstream tracking and a
  second set of protocol tests arrive with it. The interface above keeps
  that addition from reaching authorisation, relay and audit code.

## References

- [ADR-0009](0009-first-product-secure-console-server.md),
  [ADR-0011](0011-syslog-over-tls-to-rsyslog.md),
  [ADR-0016](0016-openssl-1-1-1w-for-lab-use-only.md),
  [ADR-0017](0017-own-port-of-openssl-3-5-for-tls.md);
  [threat model](../security/threat-model.md), threats T9 and T14.
- Genode release notes [26.08](https://genode.org/documentation/release-notes/26.08)
  (OpenSSH client port, OpenSSL 3.5.7 in genode-world) and
  [26.11](https://genode.org/documentation/release-notes/26.11)
  (removed components, the `-minimal` suffix).
- Genode issue [5962](https://codeberg.org/genodelabs/genode/issues/5962)
  and genode-world commit
  [`0876614`](https://codeberg.org/genodelabs/genode-world/commit/0876614598a7edf4faa58f09694ce45a2c156d1a),
  removal of libssh and `ssh_server`.
- genode-world,
  [`network/openssh`](https://codeberg.org/genodelabs/genode-world/src/commit/f643fce7f15200dd70b4cf03981c724af59847cc/network/openssh).
- Genode 26.11 source:
  [`repos/dde_linux/src/app/wireguard/README`](https://codeberg.org/genodelabs/genode/src/tag/26.11/repos/dde_linux/src/app/wireguard/README),
  `repos/gems/src/server/tcp_terminal/README`.
- libssh [CHANGELOG](https://gitlab.com/libssh/libssh-mirror/-/blob/stable-0.12/CHANGELOG),
  versions 0.12.0 to 0.12.2.
- OpenSSH release notes [9.8](https://www.openssh.com/txt/release-9.8) and
  [10.0](https://www.openssh.com/txt/release-10.0); OpenSSH 10.3p1 source,
  `sshd.c` and `sshd-session.c`.
- OpenSSL project,
  ["OpenSSL 3.5 will be the next long term stable (LTS) release"](https://openssl-library.org/post/2025-02-20-openssl-3.5-lts/),
  20 February 2025.
- wolfSSL, [licensing](https://www.wolfssl.com/license/).
