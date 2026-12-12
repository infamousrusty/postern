# Architecture overview

Postern is a single-purpose network endpoint: one static boot image that
runs a fixed set of isolated components on the Genode OS Framework with the
NOVA kernel. The first product is a secure console server. An operator
connects from a workstation and reaches the serial and USB-serial devices
plugged into the endpoint.

This document describes how the system is put together. Each part is marked
**Built** (merged and tested in QEMU on every change) or **Planned** (designed,
not merged). Nothing has run on the target hardware yet. The reasons behind
the design are in the [decision records](../adr/README.md); what it defends
against is in the [threat model](../security/threat-model.md).

## System context

```mermaid
flowchart LR
    operator["Operator workstation"]
    ntp["Internal NTP server"]
    syslog["rsyslog receiver"]
    subgraph net["Development network"]
        direction TB
        sw(("switch"))
    end
    subgraph postern["Postern endpoint (ThinkCentre M920q)"]
        direction TB
        eth["Ethernet (I219-LM)"]
        img["Static Genode image"]
        ports["Serial port, USB ports"]
        eth --- img --- ports
    end
    dev1["Serial device"]
    dev2["USB-serial device"]

    operator -- "console session over SSH (planned)" --> sw
    sw --- eth
    eth -. "SNTP, UDP 123 (planned)" .-> ntp
    eth -. "syslog over TLS, TCP 6514 (planned)" .-> syslog
    ports --- dev1
    ports --- dev2
```

The endpoint has one network interface. It initiates two flows (time and
logs) and accepts one (the operator's console session). Everything else is
dropped. The attached devices are treated as untrusted.

## Design principles

The design follows ten principles from NIST SP 800-160 Vol. 1 Rev. 1,
Appendix E. Each maps onto a Genode mechanism.

| Principle | How it is realised |
| --- | --- |
| Least privilege (E.16), domain separation (E.12) | Every component is a protection domain with its own capability space. It holds only the sessions that init routes to it |
| Mediated access (E.19) | Sessions are brokered by init according to the image's configuration. Network traffic passes one mediation point, the NIC router |
| Protective defaults (E.22) | Init has no default route and the NIC router has no default rule. What is not listed is denied |
| Least functionality (E.14) | The image holds only the components its one purpose needs. Nothing is installed or started at run time |
| Least persistence (E.15) | The image runs from memory and keeps no writable state. A restart returns the built state |
| Least sharing (E.17) | No shared IP stack: each network user links its own. Logs flow one way to one collector |
| Minimal trusted elements (E.20) | Drivers and protocol stacks are outside the trusted computing base, confined by routing, quotas and (on hardware) the IOMMU |
| Reduced complexity (E.25) | Own components are small and follow the [coding rules](../coding-rules.md) |
| Protective failure (E.23) | A component that exhausts its quota blocks inside its own budget. When the log receiver is away the forwarder drops the oldest lines and counts them; no component blocks (M4) |

## Platform stack

| Layer | Element | Origin | Trusted |
| --- | --- | --- | --- |
| Hardware | Lenovo ThinkCentre M920q, Intel VT-d, Intel Management Engine | Vendor | Yes, implicitly |
| Firmware | UEFI | Vendor | Yes |
| Boot loader | GRUB 2 | Upstream, pinned | Yes |
| Kernel | NOVA | Upstream, pinned | Yes |
| Root of the component tree | Genode `core` and `init`, with the image's init configuration | Upstream, pinned; configuration own | Yes |
| Device access | Platform driver (`pc_platform`), ACPI and PCI discovery | Upstream, pinned | Yes for device assignment |
| Everything else | Drivers, NIC router, protocol stacks, own components | Upstream or own | No: confined |

Exact versions and hashes are in the [platform record](../platform-record.md).
The trusted computing base is discussed in the
[threat model](../security/threat-model.md#trusted-computing-base).

The image is built for board `pc` and runs in QEMU today. On the target it
will boot from USB under UEFI (milestone M2, Planned).

## Component model

A Genode system is a tree of components. Each has a budget of memory and
capabilities assigned by its parent and can obtain a service only by asking
its parent for a session. Init, the parent of all Postern components,
answers according to its configuration: for each component, a list of
`service → provider` routes. Postern's configurations contain no default
route, so the configuration is the complete statement of who may talk to
whom. It lives in the scenario's run script under `repos/endpoint/run/`.

Init prefixes the label of every session request with the name of the
component that made it. A server therefore sees who is asking, and a
component cannot pose as another.

## Components

### Built: isolation scenario (M1)

| Component | Origin | Role | Routed to |
| --- | --- | --- | --- |
| `timer` | Genode | Time source for clients | Platform resources |
| `m1_server` | Own | Offers the `Adder` session and validates every operand | Nothing beyond its environment |
| `m1_client` | Own | Calls the server with valid and invalid requests | `Adder` at `m1_server`, `Timer` |
| `m1_rogue` | Own | Negative test: asks for a session it has no route to, then exhausts its memory quota | Nothing beyond its environment |

### Built: network scenario (M3)

| Component | Origin | Role | Routed to |
| --- | --- | --- | --- |
| `acpi`, `pci_decode`, `drivers_reports` | Genode | Discover devices and hand the description to the platform driver | Each other, as listed in the run script |
| `platform` (`pc_platform`) | Genode | Assigns devices. Policy: `pc_nic` gets devices of class Ethernet only | Device resources |
| `pc_nic` | Genode, Linux e1000 and e1000e driver code | Moves Ethernet frames between the NIC and the router. Has no IP address | `Platform` and `Dma` at `platform`, `Uplink` at `nic_router` |
| `nic_router` | Genode | Holds the network policy. One domain per network user, default deny | `Timer` |
| `m3_client` | Own, with lwIP and the C library | Probes one permitted and three forbidden destinations | `Nic` at `nic_router`, `Timer` |

### Built: time and logs scenario (M4)

The driver chain is the same as in M3. Added or changed:

| Component | Origin | Role | Routed to |
| --- | --- | --- | --- |
| `log_forwarder` | Own, with lwIP, the C library and OpenSSL 3.5 (own port) | Receives the LOG sessions of the components listed below it, sends RFC 5424 lines over TLS 1.3 to one receiver, buffers a bounded number of lines when the receiver is away. Holds the pinned CA, the client certificate and its key | `Nic` at `nic_router` (domain `logs`), `Timer`, ROM `set_rtc` at `time_reports` |
| `sntp_client` | Genode | Asks the time server and reports the time | `Nic` at `nic_router` (domain `time`), `Timer`, `Report` at `time_reports`, LOG at `log_forwarder` |
| `time_reports` (`report_rom`) | Genode | Hands the SNTP client's time report to the forwarder | LOG at the parent |
| `nic_router` | Genode | Two user domains, one permitted flow each | `Timer`, LOG at the parent |
| `acpi`, `pci_decode`, `platform`, `pc_nic` | Genode | As in M3 | As in M3, LOG at `log_forwarder` |
| `m4_chatter` | Own | Test load: numbered lines, warnings, errors, one injection attempt | `Timer`, LOG at `log_forwarder` |
| `m4_probe` (`m3_client` binary) | Own | Probes one permitted and three forbidden destinations from the forwarder's domain | `Nic` at `nic_router` (domain `logs`), `Timer`, LOG at `log_forwarder` |

The timer, the report store and the router log to the kernel's serial
output, not to the forwarder: the forwarder needs all three to start, and
a component that logs to it before it runs would block
([limitations](../limitations.md), entry 20). The TLS library is the
project's own port of OpenSSL 3.5
([ADR-0017](../adr/0017-own-port-of-openssl-3-5-for-tls.md)).

### Built: SSH login scenario (libssh port)

The scenario proves the SSH library before the console bridge is built on
it ([ADR-0018](../adr/0018-ssh-on-own-libssh-port-for-the-console.md),
[libssh port](../libssh-port.md)). The driver chain is the same as in M3.

| Component | Origin | Role | Routed to |
| --- | --- | --- | --- |
| `ssh_login_test` | Own, with lwIP, the C library, libssh 0.12 and `libcrypto` of OpenSSL 3.5 (own ports) | Test server. Accepts SSH connections one after the other, authenticates the client's public key against the keys in the image, opens one session channel, greets and echoes. Holds the host key. Refuses passwords, exec, subsystems and forwarding | `Nic` at `nic_router` (domain `console`), `Timer`, LOG at the parent |
| `nic_router` | Genode | Forwards TCP port 22 of the uplink to the server's domain. That domain has no rule towards the uplink, so the server cannot open a connection | `Timer`, LOG at the parent |
| `acpi`, `pci_decode`, `platform`, `pc_nic` | Genode | As in M3 | As in M3 |

The test server is not the console bridge: no device is attached, the user
name selects nothing, and its limits are test values.

### Planned: console server (M5)

| Component | Origin | Role | Milestone |
| --- | --- | --- | --- |
| `usb_host`, `usb_serial` | Genode, Linux driver code | USB host controller and USB-serial adapters (FTDI, PL2303, CH341, CP210x) | M5 |
| `uart` | Genode | PC serial ports other than the kernel's | M5 |
| Console bridge | Own, with an own port of libssh | Accepts the operator's SSH connection, authenticates the operator's public key and attaches the session to one device's terminal session ([ADR-0018](../adr/0018-ssh-on-own-libssh-port-for-the-console.md)) | M5 |

The planned set may change as it is built. Each addition with network,
device or key access needs a decision record
([ADR-0001](../adr/0001-record-architecture-decisions.md)).

## Network architecture

Built and tested in QEMU (M3):

```mermaid
flowchart LR
    wire(("network")) --- nic["pc_nic<br/>driver only, no IP"]
    nic -- "Uplink session<br/>Ethernet frames" --> router["nic_router<br/>policy: default deny"]
    router -- "Nic session<br/>domain 'downlink'" --> client["m3_client<br/>own lwIP instance"]
```

- The driver is given the Ethernet device by the platform driver and
  nothing else. On hardware its DMA is to be confined by the IOMMU.
- The router places the driver in an uplink domain and each network user
  in a domain of its own. A user's domain lists what it may reach by
  protocol, address and port. In M3 that is one rule: TCP to one address
  and port. The uplink domain forwards nothing inward.
- Addresses are static and part of the image. There is no DHCP and no DNS.

Flows of the console server:

| Direction | Flow | Component | State |
| --- | --- | --- | --- |
| Outbound | UDP 123 to the time server | `sntp_client`, router domain `time` | Built in QEMU (M4) |
| Outbound | TCP 6514 (syslog over TLS) to the log receiver | `log_forwarder`, router domain `logs` | Built in QEMU (M4) |
| Inbound | One TCP port for the operator's console session, SSH | Console bridge | Planned (M5). The SSH library and an inbound port forward are built and tested in QEMU with a test server |

## Data flows

| Data | Path | State |
| --- | --- | --- |
| Component logs | Component → LOG session → kernel serial output | Built (development only) |
| Component logs | Component → LOG session → log forwarder → TLS → rsyslog | Built in QEMU (M4) |
| Time | Time server → `sntp_client` → report → log forwarder → log timestamps | Built in QEMU (M4). Unauthenticated SNTP |
| Console session | Operator → NIC → router → console bridge → terminal session → serial or USB-serial driver → device, and back | Planned (M5) |
| Keys and certificates | Built into the image at build time; never written at run time | Built in QEMU (M4) with test certificates |

## Build and supply chain

Own code lives in `repos/endpoint/`, a Genode source repository. Upstream
Genode is referenced by commit in `pins.env` and never copied in; every
third-party archive is verified by hash; every component in the image is
built from source ([ADR-0008](../adr/0008-pin-upstream-by-commit-and-hash.md)).
The [build guide](../build.md) explains the mechanics and the
[platform record](../platform-record.md) lists the inputs.

## Roadmap

| Step | Content | State |
| --- | --- | --- |
| M1 | Isolation between own components, in QEMU | Built |
| M2 | The same image on the M920q | Planned, hardware not yet bought |
| M3 | Network driver, default-deny routing, one lwIP client | Built in QEMU; not yet on hardware |
| M4 | Time and logs | Built in QEMU against test servers; not yet run against the operator's servers |
| M5 | Console bridge | Planned |
| Later | Signed whole-image updates with rollback protection, own Secure Boot keys, TPM assessment; then fuzzing, fault injection, restart policy and a release build without debug output; then a second product from the same components | Planned |

Known weaknesses of the current state are kept in the
[limitations register](../limitations.md).
