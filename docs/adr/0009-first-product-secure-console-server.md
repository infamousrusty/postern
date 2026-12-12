# ADR-0009: Make the first product a secure console server

- Status: Accepted
- Date: 2026-12-12
- Deciders: maintainer

## Context

The platform decisions were taken before the first product was defined. The
maintainer's requirement for it: a hardened device that joins a development
network, keeps synchronised time, sends its logs to the existing logging
infrastructure, and serves as a secure input device for RS-232 and USB
equipment. "Secure input device" was clarified to mean remote access to the
attached equipment, not capture of local input.

## Decision

The first Postern product is a secure console server. An operator connects
from a workstation over the network and is attached to the console of one
serial or USB-serial device plugged into the endpoint.

Functions and the milestones that deliver them:

- Time from an internal NTP server, logs to rsyslog over TLS (M4,
  [ADR-0012](0012-sntp-from-internal-time-server.md),
  [ADR-0011](0011-syslog-over-tls-to-rsyslog.md)).
- The console bridge: one inbound port, mutually authenticated and
  encrypted, attaching the operator to one device's terminal session (M5).

Genode components reused: `sntp_client`, the `uart` driver, `usb_host`
with `usb_serial` (FTDI FT232/FT245, Prolific PL2303, CH341, CP210x) and the
NIC router. Own components are needed where Genode offers only an
unencrypted path: the log forwarder and the console bridge.

## Alternatives considered

- A network-only endpoint with no device function, as the earliest plan
  proposed. Simpler, but it does not do the job the maintainer needs.
- Local input capture (keyboard and mouse forwarding). Considered as a
  reading of "secure input device" and set aside when the requirement was
  clarified.

## Consequences

- The product accepts inbound connections. That is a larger attack surface
  than an outbound-only endpoint and makes the console bridge the most
  exposed own component.
- Consoles of attached equipment often grant privileged access to that
  equipment. Confidentiality and integrity of console sessions, and
  authorisation per device, are the product's primary security objectives
  ([threat model](../security/threat-model.md)).
- Attached devices are untrusted inputs: a hostile USB device faces the USB
  host driver, and bytes from a serial device reach the operator's
  terminal.
- The first serial port is the kernel's debug output during development, so
  operator data needs a USB serial adapter or a second port, and release
  images must turn kernel output off.
- TLS is needed on Genode, where the only TLS library in the pinned release
  is an end-of-life OpenSSL
  ([ADR-0011](0011-syslog-over-tls-to-rsyslog.md)). The transport for the
  console bridge is not yet decided and needs a record of its own before
  M5.

## References

- [Architecture overview](../architecture/README.md).
- Genode 26.11 source: `repos/dde_linux/src/driver/usb_serial/README`,
  `repos/os/src/driver/uart/README`.
