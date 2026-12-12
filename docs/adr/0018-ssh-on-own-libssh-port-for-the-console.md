# ADR-0018: Secure the console connection with SSH on an own port of libssh

- Status: Accepted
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

The maintainer's preference going in was SSH. Mutual TLS is being
introduced in the surrounding infrastructure, so it was not to be ruled
out, and a design that can start with one and move to the other was asked
for.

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

The console bridge terminates SSH, using an own port of libssh 0.12 built
on the project's OpenSSL 3.5 `libcrypto`, and keeps the transport behind an
interface narrow enough that mutual TLS can be added or substituted later
without touching the rest of the bridge.

The maintainer took this decision on 12 December 2026 against the
recommendation of the analysis above, which was mutual TLS first.

The port:

- libssh 0.12.2 or the newest patch release of the 0.12 series at the
  time of porting, fetched from upstream and pinned by content hash in the
  same way as the OpenSSL port
  ([ADR-0017](0017-own-port-of-openssl-3-5-for-tls.md),
  [ADR-0008](0008-pin-upstream-by-commit-and-hash.md)). It joins
  `pins.env`, the SBOM and the dependency audit.
- Built as a server on the OpenSSL back end only. Left out: SFTP, SCP,
  GSSAPI, compression, packet capture, PKCS#11, the FIDO2 client code,
  DH group exchange, the libgcrypt and Mbed TLS back ends.
- The port lands as its own pull request with a QEMU scenario that proves
  an SSH login, before any device is attached to it.

The SSH service:

- Public-key authentication only. Passwords, keyboard-interactive,
  host-based and GSSAPI authentication are off, as is the `none` method.
- One `session` channel per connection, attached to one device's terminal
  session. Requests for exec, subsystems, environment variables, port
  forwarding in either direction, agent forwarding and X11 are refused.
- An Ed25519 host key in the image. The operator pins it in
  `known_hosts`. SSH certificates are not used, so the console path needs
  no certificate authority and does not depend on the endpoint's clock.
- A short list of modern algorithms with strict key exchange. The list,
  and whether it includes a post-quantum hybrid, is fixed in M5 against
  what the build provides.
- Limits on unauthenticated connections, authentication attempts and
  handshake time, set in M5.

Authorisation:

- The image lists the operators' public keys and, for each, the devices it
  may reach. The SSH user name selects the device; a key is accepted only
  for a device on its list. Authorisation is by key, never by the name
  alone.
- FIDO2 security keys (`sk-ssh-ed25519@openssh.com`) are the recommended
  operator credential. M5 must show that the server enforces the
  user-presence flag; until then that property is not claimed.
- An operator is removed by removing the key and shipping a new image
  ([ADR-0007](0007-static-single-purpose-images.md)).

Replaceable transport:

- The transport code exposes three things to the rest of the bridge: the
  fingerprint of the authenticated peer key together with the device asked
  for, a byte stream in each direction, and close. No code above that
  interface includes a libssh header.
- Authorisation, the relay to the terminal session and the audit records
  are written against that interface as Genode-free, host-tested logic
  ([coding rules](../coding-rules.md)).
- Mutual TLS is deferred, not rejected. The library for it is already in
  the image. It would be a second transport behind the same interface and
  needs a record of its own.

## Alternatives considered

- **Mutual TLS on the OpenSSL 3.5 port, SSH possibly later.** Recommended
  by the analysis: no new dependency, the same library, CA and code
  pattern as the log forwarder, and a few hundred lines of own transport
  code. Not chosen by the maintainer. What SSH offers in exchange is
  stated in the comparison: `ssh` on every workstation with correct
  terminal handling, FIDO2 keys that need a touch per login, no CA on the
  console path, and no X.509 parsing on the inbound port.
- **Mutual TLS in M5 and SSH in a following milestone.** Not chosen: it
  ends with the same libssh port and both transports to maintain.
- **Reviving Genode's removed `ssh_server`.** Rejected. It is 3,881 lines
  built for a broader purpose (SFTP, passwords, dynamic terminals),
  written against libssh 0.8 and an XML configuration. A purpose-made
  front end is smaller than the adaptation. Its handling of libssh's
  event loop remains useful reference material.
- **OpenSSH `sshd` or Dropbear.** Rejected: both need a Unix process
  environment inside the image, which contradicts
  [ADR-0007](0007-static-single-purpose-images.md), and Genode's own
  OpenSSH package does not claim a working server.
- **wolfSSH.** Rejected: it brings a second cryptographic library.
- **WireGuard in front of `tcp_terminal`.** Rejected as the sole control:
  Genode's port is explicitly not recommended for security-critical use,
  it authenticates a tunnel rather than an operator, and it gives no
  per-device authorisation.

## Consequences

- The operator uses the stock `ssh` client, can hold the key on a FIDO2
  token, and needs no certificate for the console path. The CA remains
  necessary for the log forwarder only.
- Postern now maintains a second ported library, roughly 74,000 to
  112,000 lines, on its most exposed port. Each libssh security release
  has to be taken promptly; the dependency audit is the alarm
  ([CI controls](../ci.md)). libssh's record shows that such releases
  are regular.
- No console session can be served before the port works. M5 grows by
  the port, its build rules and its tests, and the risks of that work are
  open: libssh builds with CMake, its event loop needed patches in
  Genode's former port, and it expects POSIX threads.
- The OpenSSL feature set may have to grow. libssh's OpenSSL back end
  compiles its Diffie-Hellman code unconditionally, and the port switches
  DH off; either the port's features are extended or libssh is patched.
  Every such change goes through the platform record.
- The SSH protocol has more features than the bridge needs. Each one that
  is switched off needs a test that shows it stays off.
- The untraced `Bit_array: invalid clear` error
  ([limitations](../limitations.md), entry 24) should be traced before an
  inbound service relies on the same C library and network path.
- The OpenSSL port builds without assembler code and its portable C code
  is not reviewed for timing behaviour (limitations, entry 15). The host
  key signs on request from unauthenticated peers, so this now matters
  more than it did for a TLS client.
- Memory-safety defects in libssh before authentication remain the main
  residual risk (threat T9). They are contained, not removed, by running
  the bridge as a confined component whose only resources are the one
  inbound port and the terminal sessions of the devices
  ([ADR-0010](0010-default-deny-network-through-nic-router.md)).

## References

- [ADR-0009](0009-first-product-secure-console-server.md),
  [ADR-0010](0010-default-deny-network-through-nic-router.md),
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
  versions 0.12.0 to 0.12.2; libssh 0.12.2 source, `src/CMakeLists.txt`
  (back ends and options) and `src/pki.c` (security-key signatures).
- OpenSSH release notes [9.8](https://www.openssh.com/txt/release-9.8) and
  [10.0](https://www.openssh.com/txt/release-10.0); OpenSSH 10.3p1 source,
  `sshd.c` and `sshd-session.c`.
- OpenSSL project,
  ["OpenSSL 3.5 will be the next long term stable (LTS) release"](https://openssl-library.org/post/2025-02-20-openssl-3.5-lts/),
  20 February 2025.
- wolfSSL, [licensing](https://www.wolfssl.com/license/).
