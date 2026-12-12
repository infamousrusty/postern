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
| Scenario (integration) | Security properties of a composed system, observed in QEMU | `make m1`, `make m3` | Built |
| Static analysis | Defects in own C++ code | `make analyze`, `make tidy` | Built |
| Source checks | Formatting, lint, complexity limits, coding-rule checks, workflow audit, secrets | `make lint` | Built |
| Documentation checks | Indexes, decision records, links | `make docs-check` | Built |
| Unit tests on the host | Logic that does not depend on Genode | | Planned |
| Fuzzing | Parsers and session interfaces | | Planned |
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
- There are no unit tests, no fuzzing and no coverage measurement yet
  ([CI controls](../ci.md), pipeline stages 08 and 12).

## Planned scenarios

| Scenario | Pass criteria, as designed |
| --- | --- |
| M2: hardware | The M1 image boots from USB under UEFI with VT-d on, and the serial log shows the same pass result |
| M3 on hardware | The M3 result on the M920q, with the network driver's DMA confined by the IOMMU |
| M4: time and logs | A test rsyslog instance receives timestamped lines from every component over TLS; a connection to a receiver with the wrong certificate is refused; with the receiver down the system keeps running and reports the number of dropped lines on reconnect; traffic to any other address or port is dropped |
| M5: console bridge | An operator connects over an authenticated, encrypted channel and gets a two-way session with one attached serial device; the router admits that one inbound port and nothing else |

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
