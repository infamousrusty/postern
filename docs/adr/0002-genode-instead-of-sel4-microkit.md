# ADR-0002: Build on the Genode OS Framework instead of seL4 Microkit

- Status: Accepted
- Date: 2026-12-12
- Deciders: maintainer

## Context

The project began as a specification for a custom operating system on seL4
with the Microkit, attracted by seL4's formal proofs. The repository was
called `seL4` until 12 December 2026. Before any code was written, the
specification was checked against the upstream state of December 2026 (seL4
17.0.0, Microkit 2.4.0, sDDF 0.7.0) and against the intended
hardware, an Intel x86-64 machine.

Findings for x86-64:

- Drivers. The seL4 Device Driver Framework offered a PC serial driver,
  HPET/TSC timers, virtio network and block devices and an experimental NVMe
  driver. It had no driver for a physical Ethernet controller, for AHCI or
  for USB. The product needs Ethernet and USB serial adapters, so every
  driver it depends on would have been own work.
- Proofs. On x86-64 the seL4 proofs cover functional correctness of the
  non-MCS kernel configuration. The Microkit builds on the MCS configuration,
  for which no x86-64 verification was scheduled. A Microkit system on this
  hardware would therefore not run the verified configuration, and the
  proofs do not extend to drivers, boot or the IOMMU in any case.

The Genode OS Framework offers what the product needs without new drivers:
PC drivers ported from Linux in isolated components (Ethernet, USB host, USB
serial), a NIC router, TCP/IP stacks, and an `init` component whose
configuration declares every session route. It has quarterly releases and
maintained reference books.

## Decision

Postern is built on the Genode OS Framework. The project contributes its own
components and the composition (init configuration, routing, network
policy); it does not maintain an operating system of its own. seL4 with the
Microkit is not used.

## Alternatives considered

- seL4 Microkit on the x86-64 target, writing the missing drivers. Not
  feasible for one maintainer, and the result would still not run the
  verified kernel configuration.
- seL4 Microkit on an ARM board that sDDF supports (i.MX8M class). Keeps a
  verified-kernel story on ARM but changes the hardware class and still has
  no USB support, which the console-server function needs.
- Genode with the seL4 kernel underneath. Genode describes its seL4 support
  as experimental ([ADR-0003](0003-nova-kernel.md)).

## Consequences

- No formal proofs. Isolation rests on a small kernel, a component
  architecture and testing ([limitations register](../limitations.md),
  entries 1 and 2). This is the main thing given up.
- Own components are written in C++, because Genode documents no supported
  Rust path ([ADR-0005](0005-cpp-under-adapted-power-of-ten.md)).
- Genode is licensed under the AGPLv3, which constrains the licence of own
  code ([ADR-0006](0006-agpl-3-0-only-for-own-code.md)).
- The project depends on Genode Labs' release cadence and on drivers ported
  from Linux, which are third-party C code contained by isolation rather
  than trusted.
- The decision is revisited if a verified kernel becomes a supported Genode
  platform, or if the seL4 ecosystem gains the x86-64 drivers listed above.

## References

- Genode OS Framework Foundations 26.05, sections 2.2 and 3.
- seL4, Microkit and sDDF release notes as of December 2026.
- [Platform record](../platform-record.md).
