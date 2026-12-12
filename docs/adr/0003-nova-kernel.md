# ADR-0003: Use the NOVA kernel

- Status: Accepted
- Date: 2026-12-12
- Deciders: maintainer

## Context

Genode runs on several kernels. On 64-bit PCs the candidates are NOVA,
Genode's own `base-hw` kernel and, experimentally, seL4. The product
depends on device drivers ported from Linux, so confining a driver's
direct memory access (DMA) with the IOMMU is a central requirement: without
it, a compromised driver can overwrite any memory.

## Decision

Postern uses the NOVA kernel (Genode Labs' derivative, as packaged in the
pinned Genode release) on the board `pc`.

Reasons:

- Genode documents IOMMU confinement of bus-master DMA for NOVA: the kernel
  subjects each device to a protection domain of its own (Genode Foundations
  26.05, section 7.8.7).
- NOVA is the kernel Sculpt OS runs on PCs, so it is the best-exercised
  kernel on the hardware class Postern targets.

## Alternatives considered

- `base-hw`. It covers 64-bit x86 and is developed by Genode Labs. It was
  not chosen because the reference documents the IOMMU mechanism for NOVA
  only.
- seL4 under Genode. Genode Foundations 26.05, section 2.2, calls this
  support experimental.

## Consequences

- NOVA has no formal proofs (limitations register, entry 1).
- NOVA has a fixed-size kernel memory pool, and core's bounded capability
  space could be misused as a covert storage channel (Genode Foundations
  26.05, section 7.8.9; limitations register, entry 2).
- The kernel and boot-loader ports are fetched from GitHub repositories of a
  Genode Labs developer and verified by content hash (limitations register,
  entry 8).
- IOMMU confinement is a claim about real hardware. It is not exercised in
  QEMU and stays unproven for Postern until the tests run on the target
  (limitations register, entry 11).

## References

- Genode OS Framework Foundations 26.05, sections 2.2, 7.8.7 and 7.8.9.
- [Platform record](../platform-record.md), "Kernel choice".
