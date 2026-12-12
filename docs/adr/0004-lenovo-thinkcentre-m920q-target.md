# ADR-0004: Target the Lenovo ThinkCentre M920q Tiny

- Status: Accepted
- Date: 2026-12-12
- Deciders: maintainer

## Context

The hardware first intended for the endpoint was a Dell Wyse 3040 thin
client (Intel Atom x5-Z8350, 2 GB RAM, 8 GB eMMC). It was assessed and
rejected:

- No Intel VT-d. Without an IOMMU, device drivers cannot be confined and
  become part of the trusted computing base.
- No serial port, which the project needs for the kernel log during
  bring-up and as a console-server port.
- Booting Genode on this Atom generation was unproven, and Genode has no PC
  eMMC driver.

Requirements for a replacement: Intel VT-d; an Ethernet controller covered
by Genode's PC network driver; a real serial port; a TPM 2.0 for later
boot-integrity work; low cost and low power.

The network requirement is narrow. Genode's `pc_nic` driver is built from
the Linux drivers e1000, e1000e, r8169 and pcnet32 (verified in the pinned
release 26.11). It does not include igb or igc, which rules out the Intel
I210, I225 and I226 controllers common on small-form-factor boards.

## Decision

The first target is the Lenovo ThinkCentre M920q Tiny, in a configuration
with an Intel Core i5-8500T, the onboard Intel I219-LM Ethernet controller,
the discrete TPM 2.0 and the optional serial port fitted. The buying
checklist and firmware settings are in the [hardware guide](../hardware.md).

Reasons: the I219-LM is driven by e1000e; the i5-8500T supports VT-d; SATA
and NVMe storage have Genode drivers; the model is widely available second
hand.

## Alternatives considered

- Dell Wyse 3040, already owned. Rejected for the reasons above.
- Dell OptiPlex 3060 Micro. Similar class; only one community report of
  Genode running on it was found.
- Dell Wyse 5070. Fanless, but Realtek Ethernet and an Atom-class CPU on
  which Genode was untested.
- Boards with Intel I210, I225 or I226 Ethernet. No Genode driver.

## Consequences

- The Intel Management Engine is present, cannot be removed and is trusted
  implicitly (limitations register, entry 5). Intel AMT must be
  unprovisioned and disabled.
- The serial port is optional on this model. A unit without it does not
  meet the requirement.
- That `pc_nic` drives the I219-LM on this machine rests on the driver
  source, not on a test. It is confirmed at milestone M2.
- Whether the firmware accepts own Secure Boot keys is unverified.
- Other CPUs offered in this model are unchecked for VT-d.
- The hardware is bought second hand, so its history is unknown. The
  hardware guide lists the checks and the firmware reset on arrival.

## References

- [Hardware guide](../hardware.md).
- Lenovo PSREF, ThinkCentre M920 Tiny.
- Genode 26.11 source, `repos/pc/src/driver/nic/pc`.
