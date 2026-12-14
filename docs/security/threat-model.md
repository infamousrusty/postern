# Threat model

Revision of 14 December 2026. Review at every milestone, at every Genode
release and whenever a decision record changes a trust boundary.

This model covers the first Postern product, the secure console server
([ADR-0009](../adr/0009-first-product-secure-console-server.md)). It follows
the system analysis step of NIST SP 800-160 Vol. 1 Rev. 1 (H.6) and uses
STRIDE per trust boundary to find threats.

Read the status column with care. **Tested** means an automated test in
QEMU demonstrates the mitigation on every change. **Built** means it is in
the repository without a dedicated test. **Planned** means designed and not
merged. **Accepted** means the risk stays. No mitigation has been exercised
on the target hardware, and nothing here has had an independent security
review.

## What is protected

| ID | Asset | Property that matters |
| --- | --- | --- |
| A1 | Console sessions to attached equipment | Confidentiality, integrity, and that only authorised operators get one. A console often grants privileged access to the equipment behind it |
| A2 | Keys in the image: the log forwarder's TLS client key, later the console bridge's key | Confidentiality |
| A3 | The boot image and its configuration, which is the access-control policy | Integrity, authenticity |
| A4 | Logs | Integrity, availability, truthful origin and time |
| A5 | The endpoint's availability | Availability |
| A6 | The repository, build pipeline and pinned inputs | Integrity |

The loss list behind these assets is a draft derived from the product
definition. It has not yet been confirmed by the maintainer as complete.

## Adversaries

| ID | Adversary | Capability assumed |
| --- | --- | --- |
| N1 | Attacker on the development network | Can send any frame to the endpoint, observe and alter traffic on the path, and impersonate any network peer that is not cryptographically authenticated |
| N2 | Hostile or compromised attached device | Sends arbitrary bytes on a serial line; presents arbitrary USB descriptors and traffic |
| N3 | Attacker with a compromised operator workstation or stolen operator credential | Acts as that operator |
| N4 | Attacker with physical access to the endpoint | Can attach devices, boot other media, read or replace the boot medium, open the case |
| N5 | Supply-chain attacker | Controls an upstream source, a download host, a CI tool or the maintainer's GitHub account |
| N6 | Attacker who has already compromised one unprivileged component | Runs arbitrary code inside that component's protection domain |

Not modelled as adversaries: the platform vendors (Intel, Lenovo), the
kernel and Genode's core components. They are trusted, and that trust is a
stated limitation.

## Trust boundaries

```mermaid
flowchart TB
    subgraph outside["Untrusted"]
        network["Development network (N1, N3)"]
        devices["Attached serial and USB devices (N2)"]
    end
    subgraph endpoint["Endpoint"]
        subgraph confined["Confined components: not trusted to be correct"]
            nic["pc_nic"]
            usb["usb_host, usb_serial, uart (planned)"]
            apps["Network users: m3_client, sntp_client, log_forwarder; console bridge (planned)"]
        end
        subgraph policy["Policy enforcement"]
            router["nic_router"]
            init["init and its configuration"]
            platform["platform driver"]
        end
        subgraph tcb["Kernel and firmware"]
            nova["NOVA, core"]
            fw["UEFI, GRUB, Intel ME, CPU"]
        end
    end
    network -- "B1" --> nic
    nic -- "B2" --> router
    router -- "B3" --> apps
    devices -- "B4" --> usb
    usb -- "B5" --> apps
    confined -- "B6: sessions" --> init
    confined -- "B7: devices, DMA" --> platform
    policy --> tcb
    build["Repository, CI, pinned inputs (N5)"] -- "B8" --> endpoint
    hands["Physical access (N4)"] -- "B9" --> endpoint
```

| ID | Boundary | What crosses it |
| --- | --- | --- |
| B1 | Network to network driver | Ethernet frames from anyone on the segment |
| B2 | Network driver to NIC router | Frames, from a component assumed compromisable |
| B3 | NIC router to a network user | IP packets the policy lets through, parsed by lwIP inside the user |
| B4 | Attached device to its driver | Serial bytes; USB descriptors and transfers |
| B5 | Device driver to the console bridge | Terminal data in both directions |
| B6 | Any component to init | Session requests |
| B7 | Any driver to the platform driver and the IOMMU | Device access and DMA |
| B8 | Build pipeline to image | Source, tools, configuration, keys |
| B9 | Physical world to hardware | Ports, storage, firmware settings |

## Trusted computing base

A flaw or compromise in any of these defeats the isolation everything else
relies on.

| Element | Why it is trusted | What limits the trust |
| --- | --- | --- |
| CPU, chipset, Intel Management Engine | Below every software control. The ME cannot be removed | AMT unprovisioned and disabled; firmware kept current ([hardware guide](../hardware.md)). Limitation 5 |
| UEFI firmware, GRUB | Load the kernel | No verified or measured boot yet. Limitation 6 |
| NOVA kernel, Genode `core` | Enforce address spaces, capabilities, quotas, IOMMU domains | Small code base, no formal proofs. Limitations 1 and 2 |
| `init` and the image's configuration | Decide every session route | Configuration is plain text in the repository, reviewed in pull requests, and has no default route |
| Platform driver, ACPI and PCI discovery | Decide which component gets which device | Policy names device classes per client |
| NIC router and its configuration | Decides every network flow | Policy is plain text with no default rule |
| The build: toolchain, pinned sources, CI | Whatever is built is what runs | Pins, hashes, source builds. [CI controls](../ci.md) |

Device drivers, lwIP, the C library and all own components are outside the
trusted computing base. The design assumes each can be compromised and
bounds what a compromise yields.

## Threats and mitigations

### Network (B1 to B3)

| ID | Threat | Mitigation | Status |
| --- | --- | --- | --- |
| T1 | A crafted frame exploits the Ethernet driver, which is Linux C code | The driver runs in its own component with the Ethernet device and nothing else. It has no IP address and no route to any service but the router's uplink | Tested (M3) for the routing. The driver flaw itself is accepted (limitation 4) |
| T2 | A compromised driver uses DMA to read or overwrite other components' memory | NOVA confines each device's DMA with the IOMMU | Not yet exercised: QEMU runs without an IOMMU (limitation 11). Open until the tests run on hardware |
| T3 | A compromised driver reads, drops, alters or injects frames | It can; it sits on the wire. Confidentiality and integrity of traffic must come from TLS end to end. Denial of service by the driver is accepted | Planned (M4, M5) |
| T4 | A network attacker reaches a service that was not meant to be reachable | NIC router with default deny: a domain reaches only what its rules name, and nothing is forwarded inward without a rule | Tested (M3) for TCP and UDP. ICMP, IPv6 and non-IP frames are dropped by design but not probed (limitation 12) |
| T5 | A crafted packet that the policy admits exploits lwIP inside a network user | Each user links its own lwIP, so the flaw yields that one component, bounded by its router domain and its session routes | Built. Residual risk accepted (limitation 4) |
| T6 | An attacker on the path impersonates the log receiver, or reads or alters logs in transit | TLS 1.3 with the receiver's CA pinned in the image and a client certificate | Tested in QEMU (M4): two impostor receivers are refused and get no data |
| T7 | A vulnerability in the TLS library is exploited by a peer | Outbound only, to one pinned address, behind the router. The library is OpenSSL 3.5 from the project's own port, with a reduced feature set, tracked by the dependency audit ([ADR-0017](../adr/0017-own-port-of-openssl-3-5-for-tls.md)) | Built (M4). Residual risk: the port is maintained by hand, and the library shares the forwarder's address space with the client key (limitations 15, 23) |
| T8 | An attacker on the path forges SNTP answers and sets the clock | The router admits UDP 123 to the one internal server only. No trust decision uses the clock; TLS peers are pinned | Built (M4). Wrong log timestamps remain possible and are accepted ([ADR-0012](../adr/0012-sntp-from-internal-time-server.md)) |
| T9 | An attacker connects to the console bridge without authorisation, or attacks its TLS server and parser before authentication | One inbound port; mutual authentication; the bridge is a small own component. The transport and its library are not chosen yet. OpenSSL 3.5 from the own port is available; using it for an inbound service needs its own decision record | Planned (M5). Open design item |
| T10 | Traffic flood exhausts the endpoint | Per-component memory quotas bound memory. No rate limiting and no CPU budgets are configured | Open |

### Attached devices (B4, B5)

| ID | Threat | Mitigation | Status |
| --- | --- | --- | --- |
| T11 | A hostile USB device exploits the USB host controller driver or a class driver through crafted descriptors or transfers | Drivers run in their own components; DMA confined by the IOMMU; only USB-serial adapters of supported chipsets are to be handed to a driver, everything else ignored | Planned (M5) |
| T12 | A USB device presents itself as something else (keyboard, storage, network) | No driver for those classes is in the image, and the USB policy is to name the permitted devices | Planned (M5) |
| T13 | A serial device sends terminal escape sequences or other hostile bytes that attack the operator's terminal emulator | Out of scope for the endpoint, which passes console bytes through unchanged. Operators should use a terminal emulator hardened against untrusted output | Accepted, to be stated in the operator guidance |
| T14 | One operator reaches a device they are not authorised for, or two sessions interfere | The bridge attaches an authenticated operator to one named device's terminal session | Planned (M5). Authorisation model not yet designed |

### Between components (B6, B7)

| ID | Threat | Mitigation | Status |
| --- | --- | --- | --- |
| T15 | A compromised component opens a session to a service it should not use | Init configuration without a default route. A request with no route is denied | Tested (M1): the rogue's request is denied |
| T16 | A compromised component exhausts memory and starves others | Per-component RAM and capability quotas. The component blocks inside its own budget | Tested (M1). Init does not yet report or restart such a component (limitation 10) |
| T17 | A compromised component monopolises CPU time | Nothing configured | Open |
| T18 | A client sends malformed or out-of-range values over a session interface to attack a server | Coding rule 7: every value arriving over a session is validated before use | Tested (M1) for the demonstration interface. The log forwarder's handling of log text, the one real input of this kind so far, is unit-tested and fuzzed on the host. Fuzzing through Genode session interfaces is planned |
| T19 | A compromised component writes misleading log lines or floods the log | Init prefixes each session label with the component's name, so the origin cannot be forged. The forwarder reduces log text to printable ASCII and removes terminal escape sequences, so an embedded forged line arrives as the text of an ordinary line. Flooding can push other components' lines out of the bounded buffer | Tested in QEMU (M4) for origin and forged lines. Flooding is open: there are no per-source limits |
| T20 | Two components collude through a covert channel | Not addressed. NOVA's kernel memory pool and core's capability space are known channels | Accepted (limitation 2) |
| T21 | A component reads another's data through a CPU side channel (speculative execution, shared caches) | Not assessed. Firmware and microcode are kept current | Open |

### Physical access (B9)

| ID | Threat | Mitigation | Status |
| --- | --- | --- | --- |
| T22 | The attacker boots other media or changes firmware settings | Firmware supervisor password, boot order locked, unused boot sources disabled ([hardware guide](../hardware.md)) | Planned (procedure written, hardware not yet bought) |
| T23 | The attacker replaces or modifies the boot image | Nothing verifies the image today. Secure Boot with own keys is planned; whether the firmware accepts own keys is unverified | Open (limitation 6) |
| T24 | The attacker reads keys from the boot medium | Nothing protects them at rest: the forwarder's client key is an unencrypted file in the image. Sealing to the TPM is to be assessed | Open (limitation 17). A stolen or copied boot medium means the endpoint's certificates must be revoked |
| T25 | The attacker uses a management interface below the operating system | Intel AMT unprovisioned and disabled. The Management Engine itself remains | Planned (procedure); residual risk accepted (limitation 5) |
| T26 | Kernel debug output on the first serial port leaks information or gives a foothold | Release images are to be built without kernel serial output | Planned |

### Supply chain and project (B8)

| ID | Threat | Mitigation | Status |
| --- | --- | --- | --- |
| T27 | An upstream source or download is tampered with | Genode pinned by commit; toolchain and every port archive verified by SHA-256; all components built from source | Built. Residual risks R2 and R3 in the [CI controls](../ci.md); limitation 8 |
| T28 | A CI tool or action is compromised | Only GitHub-authored actions, pinned by commit; tools verified by checksum or hash-locked; read-only tokens; no secrets | Built ([ADR-0014](../adr/0014-ci-tools-by-checksum-github-actions-only.md)) |
| T29 | A malicious or mistaken change is merged | Pull requests only, required checks, no bypass | Built. No independent review with one maintainer: accepted as residual risk R1 ([ADR-0013](../adr/0013-pull-requests-only-single-maintainer.md)) |
| T30 | The maintainer's account is taken over | Two-factor authentication with a hardware-backed factor, signed commits, fine-grained tokens ([repository settings](../repo-settings.md)) | Depends on account settings outside the repository |
| T31 | A secret is committed | Gitleaks over the full history in CI; GitHub secret scanning and push protection as set out in the [repository settings](../repo-settings.md). A leaked credential is revoked and rotated ([security policy](../../SECURITY.md)) | Built |
| T32 | A deployed endpoint is rolled back to an older, vulnerable image | Signed updates with rollback protection are planned | Open |
| T33 | A build cannot be reproduced, so a tampered image cannot be told from a genuine one | Payload hash is stable for clean builds at the same path | Partial (limitation 7). The M4 image holds certificates generated per run, so its hash differs between runs (limitation 25) |

## Assumptions

- The development network is not trusted for confidentiality or integrity,
  but the internal NTP server and the rsyslog receiver are operated by the
  maintainer and are not hostile.
- The endpoint is installed where casual physical access is unlikely. The
  model above shows that determined physical access is not defended
  against today.
- Operators' workstations are managed. A compromised workstation with a
  valid credential is indistinguishable from the operator.
- The pinned Genode release and its ports are free of deliberate
  backdoors. The pins make the choice explicit; they do not audit it.

## Out of scope

- Attacks on the attached equipment that do not pass through the endpoint.
- The security of the rsyslog receiver, the NTP server and the certificate
  authority.
- The operator's terminal emulator (see T13).
- Hardware implants and attacks by the platform vendors.
- Emissions and other physical side channels.
- Availability under a sustained network flood (see T10).

## What Postern does and does not claim today

Claimed, with a test behind it: in QEMU, a component without a route cannot
obtain a session; a component that exhausts its memory does not disturb
others; a server rejects out-of-range input; a network user reaches only
the one destination its router domain permits; the log forwarder sends
nothing to a receiver whose certificate does not chain to the pinned CA or
does not carry the configured name; a receiver outage costs a bounded,
reported number of log lines and stops no component; a forged log line
embedded in a component's output reaches the receiver as ordinary text
under that component's own name. The log and time claims rest on test
servers and certificates made for each run.

Not claimed: anything about behaviour on real hardware; IOMMU confinement;
boot integrity; protection of keys at rest; resistance to denial of
service; trustworthy time; complete log delivery (limitations 19 and 20);
absence of vulnerabilities in the kernel, the drivers, lwIP or OpenSSL;
memory safety of own code beyond what the coding rules and analysers
catch.

The full list of known weaknesses, each with the point at which it is
revisited, is the [limitations register](../limitations.md).

## Open items

1. Confirm the loss list and the assets with the maintainer.
2. Choose the transport and TLS library for the console bridge (T9). The
   own port of OpenSSL 3.5 exists; its timing behaviour without assembler
   code and its feature set need review first (limitation 15).
3. Design operator authentication and per-device authorisation (T14).
4. Decide how per-device keys enter a build and how they are protected at
   rest (T24).
5. Decide whether CPU budgets and rate limits are needed (T10, T17).
6. Exercise T2 on hardware as soon as it is available.

## References

- NIST SP 800-160 Vol. 1 Rev. 1, "Engineering Trustworthy Secure Systems",
  <https://csrc.nist.gov/pubs/sp/800/160/v1/r1/final>.
- Genode OS Framework Foundations 26.05, sections 3 and 7.8,
  <https://genode.org/documentation/genode-foundations-26-05.pdf>.
- [Architecture overview](../architecture/README.md),
  [limitations register](../limitations.md), [CI controls](../ci.md).
