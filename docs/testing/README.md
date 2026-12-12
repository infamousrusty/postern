# Testing

What is tested, how, and what is not. The project's CI standard ends with
the principle this document works from: a successful build does not
establish that software is correct, secure or suitable for release.

Every test here runs locally with one command and in CI on every pull
request. The mapping of tests to CI jobs, the quality gates and the planned
additions are in the [CI controls](../ci.md); this document describes the
tests themselves.

## Test levels

| Level | What it checks | Command | State |
| --- | --- | --- | --- |
| Scenario (integration) | Security properties of a composed system, observed in QEMU | `make m1`, `make m3`, `make m4`, `make ssh-login` | Built |
| Static analysis | Defects in own C++ code | `make analyze`, `make tidy` | Built |
| Source checks | Formatting, lint, complexity limits, coding-rule checks, workflow audit, secrets | `make lint` | Built |
| Documentation checks | Indexes, decision records, links | `make docs-check` | Built |
| Unit tests on the host | Logic that does not depend on Genode: syslog formatting, line sanitising, ring buffer, calendar arithmetic, and the parsing of authorised keys and user names for the SSH login test. Built with the address and undefined-behaviour sanitisers | `make test` | Built for the log forwarder and the SSH login test |
| Coverage | Line and branch coverage of that logic by the unit tests, with floors that fail the check when untested code is added | `make coverage` | Built for the log forwarder and the SSH login test |
| Fuzzing | The same logic under libFuzzer with sanitisers. Each input is checked against properties: sanitised text is printable ASCII, a frame matches its RFC 5425 octet count, calendar conversion round-trips. The committed corpus in `repos/endpoint/test/fuzz/corpus` is the regression set | `make fuzz` | Built for the log forwarder. Session interfaces planned |
| Hardware | The same scenarios on the M920q | | Planned (milestone M2) |

## How a scenario test works

A scenario is a run script under `repos/endpoint/run/`. It names the
components to build, holds the complete init configuration, starts the
image in QEMU and reads the serial log. The verdict comes from the log:

- **Positive evidence.** Every expected line must appear: the component
  under test reporting success, and the enforcing component (init or the
  NIC router) reporting the denial or the drop.
- **Negative evidence.** No line that signals a failure may appear.
- **A timeout.** If the terminating line does not arrive in time, the test
  fails.

Requiring the enforcer's own log line matters. A probe that gets no answer
proves little by itself; a probe that gets no answer while the router logs
the drop, with a live peer behind the forbidden destination, shows that the
policy did the work.

## Scenario M1: isolation

Three own components run under init on NOVA. The script is
[`repos/endpoint/run/m1.run`](../../repos/endpoint/run/m1.run).

- `m1_server` offers an `Adder` session and validates every operand.
- `m1_client` is the only component routed to that service. It completes
  six rounds of one valid and one deliberately invalid request.
- `m1_rogue` has no route to the service and a 2 MiB memory quota. It asks
  for the session anyway and then allocates memory until its quota is
  spent.

| Property | Evidence required in the log |
| --- | --- |
| A routed client can use the service | The client reports that all rounds completed |
| A server rejects out-of-range input | Part of each client round; the client fails the run otherwise |
| A component without a route is denied the session | Init logs that there is no route, and the rogue reports the denial |
| Exhausting a memory quota is contained | The rogue reports that it is allocating beyond its quota; then either init logs its unanswered request for more memory or the rogue reports a refusal; the client still completes |
| Nothing failed | No line containing `NOT denied`, `NOT enforced` or `FAILED` |

## Scenario M3: default-deny network

The network path is three components, each isolated from the others. The
script is [`repos/endpoint/run/m3.run`](../../repos/endpoint/run/m3.run).

- `pc_nic`, Genode's PC network driver, has the Ethernet device only and no
  IP address.
- `nic_router` holds the policy. The client's domain has one rule: TCP to
  one address and port.
- `m3_client`, an own component using lwIP, probes the permitted
  destination and three forbidden ones: another port, another address, and
  UDP.

QEMU's user network runs an echo service behind every probed TCP
destination, including the forbidden ones.

| Property | Evidence required in the log |
| --- | --- |
| The permitted flow works | The client reports a reply from the permitted destination |
| Another port on the permitted address is unreachable | The client reports no reply, although an echo service listens there |
| Another address is unreachable | As above |
| Another protocol is unreachable | The client reports no reply to UDP |
| The router enforced it | The router logs a dropped packet in the client's domain |
| Nothing failed | No line containing `FAILED` |

## Scenario M4: time and logs

The log forwarder, the SNTP client and the network policy for both. The
script is [`repos/endpoint/run/m4.run`](../../repos/endpoint/run/m4.run).
Unlike M1 and M3 it needs services on the build host, which
`tool/m4-services.sh` starts and stops: an rsyslog with a TLS listener, a
chrony time server (through `sudo`, for UDP port 123) and a throwaway CA
with server, client and impostor certificates generated for each run.

- `log_forwarder`, an own component, takes the LOG sessions of the
  drivers, the SNTP client and the test components and sends each line as
  RFC 5424 syslog over TLS 1.3. Its design is in the
  [log forwarder document](../log-forwarder.md).
- `sntp_client`, from Genode, asks the time server and reports the time.
- `nic_router` has one domain per network user: the forwarder may reach
  TCP 6514 on the receiver, the SNTP client UDP 123 on the time server.
- `m4_chatter`, an own test component, logs a numbered line every 100 ms,
  with warnings, errors and one attempt to inject a forged syslog line.
- `m4_probe`, the M3 client under another name, sits in the forwarder's
  domain and probes the permitted flow and three forbidden ones.

The run has four phases: receiver up, receiver stopped, two impostors in
its place (one with a certificate from another CA, one with a certificate
from the right CA for another name), receiver back. The verdict comes from
the serial log and from the file the receiver wrote.

| Property | Evidence required |
| --- | --- |
| Lines arrive in the agreed format | Every line in the receiver's file matches the RFC 5424 header pattern, and lines from each expected component are present |
| Time is set from the network | Lines before synchronisation carry no timestamp and are marked unsynchronised; lines after it are marked synchronised and carry a time within 30 s of the host's |
| Severity is carried | Warnings and errors of the test component arrive with the matching severity |
| A component cannot forge a line | A message with terminal escape codes and an embedded forged syslog line arrives with the escapes removed and the forgery as the text of an ordinary line under the sender's own name and severity |
| An impostor is refused and learns nothing | The forwarder reports a rejected server certificate for each impostor, by CA for the first and by name for the second, and neither receives any application data |
| Loss of the receiver is contained | The test component keeps logging throughout; after reconnection the forwarder reports how many lines were dropped, and the receiver's file has a matching gap |
| Only the two flows leave | The probe reaches the receiver's port; another port, another address and the time server's port from the forwarder's domain get no reply, and the router logs a drop in that domain |
| Nothing failed | No line containing `FAILED` |

## Scenario SSH login: the libssh port

Proof that the project's port of libssh works as an SSH server on Genode
with the OpenSSL port. It is not the console bridge: there is no serial
device behind it. The script is
[`repos/endpoint/run/ssh_login.run`](../../repos/endpoint/run/ssh_login.run);
the port is described in the [libssh port document](../libssh-port.md).

`tool/ssh_login-services.sh` prepares the host side for each run: an
Ed25519 host key, an authorised operator key, a key that is not
authorised, a key of the security-key type held by a software stand-in for
a FIDO2 token, and a `known_hosts` file that pins the host key. The client
is the OpenSSH client of the build host, started with a fixed set of
options: public-key authentication only, no agent, no configuration file,
strict host-key checking.

- `ssh_login_test`, an own test component, listens on TCP port 22. It
  accepts public-key authentication only, grants one session channel and
  answers a shell request with a greeting that names the user and the
  key's fingerprint, then echoes input.
- `nic_router` forwards TCP port 22 from the uplink to the server's domain
  and nothing else. QEMU forwards a port on the build host's loopback
  address to it (2222 unless `SSH_LOGIN_PORT` is set).

The verdict comes from the client's verbose output and exit status and
from the serial log.

| Property | Evidence required |
| --- | --- |
| A login works end to end | The client authenticates with the authorised key, and the greeting carries the user name and that key's fingerprint. Shown with the default hybrid post-quantum key exchange and ChaCha20-Poly1305, with Curve25519 alone, and with AES-256-GCM |
| The server is who it should be | The client accepts the host key only because it matches the pinned one; host-key checking is strict |
| Only public keys are accepted | The server offers `publickey` as the only authentication method |
| An unknown key is refused | A client with a key that is not in the list gets no session, and the server logs the denial with the key's fingerprint |
| A bad user name is refused | A user name outside the permitted characters gets no session |
| Nothing but a shell session is granted | After a login, a command (`exec`), a subsystem (`sftp`) and TCP forwarding are each refused |
| Weak methods are absent | The client cannot negotiate any of three finite-field Diffie-Hellman methods or `3des-cbc`: the server does not offer them |
| A key of the security-key type can log in | A login with an `sk-ssh-ed25519` key succeeds |
| A silent peer cannot hold the server | A TCP connection that sends nothing is closed by the server after its key-exchange time bound, and the next login succeeds |
| Nothing failed | No line containing `FAILED` |

## What these tests do not show

Each gap has an entry in the [limitations register](../limitations.md).

- The tests run in QEMU with software emulation. Timing is approximate
  (entry 9) and nothing is known about the target hardware.
- QEMU provides no IOMMU in these runs, so DMA confinement of the network
  driver is not exercised (entry 11). The emulated network card uses the
  e1000 driver, the target's uses e1000e.
- The UDP probe has no echo peer, so that case rests on the router's log
  alone. ICMP, IPv6 and non-IP frames are not probed (entry 12).
- The memory-exhaustion case ends with the rogue blocked. Nothing reports
  or restarts it (entry 10).
- M4 runs against test servers on the build host with certificates made
  for the run. Nothing is known yet about the operator's rsyslog and time
  server (entry 25). The time source is unauthenticated (entry 18) and
  certificate validity periods are not checked (entry 16).
- The tests exercise the TLS library through one handshake shape: TLS 1.3
  with ECDSA certificates against rsyslog and OpenSSL's test server. They
  say nothing about its resistance to malformed input or timing attacks
  (entry 15).
- The SSH login scenario tests one server against one client version
  with keys made for the run. It serves one connection at a time and
  says nothing about concurrent or hostile load, about malformed SSH
  packets, or about timing (entries 26 and 28). The security key is a
  software stand-in; what a hardware token adds is not shown (entry 29).
- Unit tests, coverage and fuzzing reach the pure logic of the log
  forwarder and of the SSH login test only. Component glue, session handling and the TLS link have no coverage
  figure and are not fuzzed ([CI controls](../ci.md), residual risk R10).

## Planned scenarios

| Scenario | Pass criteria, as designed |
| --- | --- |
| M2: hardware | The M1 image boots from USB under UEFI with VT-d on, and the serial log shows the same pass result |
| M3 on hardware | The M3 result on the M920q, with the network driver's DMA confined by the IOMMU |
| M4 against the operator's servers | The M4 result with the operator's rsyslog, CA and time server in place of the test services |
| M5: console bridge | Builds on the SSH login scenario. An operator connects over an authenticated, encrypted channel and gets a two-way session with one attached serial device; the router admits that one inbound port and nothing else |

## Writing a scenario

- State the property under test in the script's header comment, in words a
  reviewer can check against the pass criteria.
- Write the init configuration without a default route. List every route.
- For every "must not happen", arrange for the forbidden thing to be
  possible if the control were absent (a live peer, a real service), and
  require the enforcer's log line.
- Have own components print a line containing `FAILED` on any unexpected
  outcome, and make the script reject that word.
- Bound every wait with a timeout.
- Add the scenario to the Makefile and to the CI job that runs scenarios,
  and describe it in this document.

## Reproducibility

Each scenario run prints a payload hash over all files in the boot image.
It is the same for two clean builds at the same path. It is recorded in the
CI log and can be compared between runs; nothing compares it automatically
yet.

## Evidence

Test output is kept in the CI logs for the repository's retention period.
See [CI controls](../ci.md), "Evidence and retention".
