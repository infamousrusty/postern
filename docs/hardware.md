# Hardware guide

The first target is the Lenovo ThinkCentre M920q Tiny
([ADR-0004](adr/0004-lenovo-thinkcentre-m920q-target.md)). No unit has been
bought yet and nothing in this repository has run on one. This guide says
what to buy, how to prepare it and what is still unverified.

Statements about the machine come from Lenovo's product specification
reference (PSREF) for the ThinkCentre M920 Tiny and from Intel's processor
data, as collected during hardware selection in December 2026. Check the
PSREF sheet for the exact machine type before paying: configurations vary.

## Buying checklist

| Item | Requirement | Why | Note |
| --- | --- | --- | --- |
| Model | ThinkCentre M920q Tiny | Decision record 0004 | The M920x and M720q are different boards and are not assessed |
| CPU | Intel Core i5-8500T | Supports VT-x and VT-d. VT-d is what confines device drivers | Other CPUs offered in this model are unchecked. Confirm VT-d on Intel's page for any other choice |
| Ethernet | Onboard Intel I219-LM | Driven by the e1000e code in Genode's `pc_nic` | Standard on the model |
| TPM | Discrete TPM 2.0 | Needed later for the boot-integrity assessment | Listed as standard |
| Serial port | RS-232 port fitted | Kernel log during bring-up; later a console-server port | Optional on this model, and many used units lack it. Buy a unit that has it or add Lenovo's serial-port option. The option's part number is not yet confirmed |
| Storage | Any M.2 NVMe or 2.5-inch SATA SSD | Both have Genode drivers. The image runs from memory, so small is enough | Wipe it on arrival |
| Memory | 8 GB | Ample for the image | |
| Wi-Fi and Bluetooth | None, or remove the card | Less attack surface; no driver is in the image | |
| Seller checks | No firmware supervisor password set, no theft-tracking or remote-management enrolment | Either can leave the unit unusable or under someone else's control | Ask before buying |

Also needed for development: a null-modem serial cable or a USB-to-RS-232
adapter for the workstation, a USB stick for the boot image, and a monitor
and keyboard for the firmware setup.

For the console-server function, USB-serial adapters must use a chipset
that Genode's `usb_serial` driver supports: FTDI FT232 or FT245, Prolific
PL2303, WCH CH341 or Silicon Labs CP210x (Genode 26.11,
`repos/dde_linux/src/driver/usb_serial/README`). Standardise on one.

## Preparation on arrival

A second-hand machine has an unknown history. Treat its firmware settings
and its storage as untrusted.

1. Update the UEFI firmware to Lenovo's latest release for the machine
   type, from Lenovo's site, before anything else.
2. Load the firmware's default settings, then apply the settings below.
3. Clear the TPM from the firmware setup.
4. Erase the SSD (NVMe format or ATA secure erase).

| Firmware setting | Value | Reason |
| --- | --- | --- |
| Intel Virtualization Technology (VT-x) | Enabled | Set together with VT-d, as in the hardware selection. Postern runs no virtual machines, so whether it can be switched off is to be checked at milestone M2 |
| Intel VT-d | Enabled | IOMMU confinement of device drivers |
| Boot mode | UEFI only, legacy support (CSM) off | A Genode developer reports that the combined legacy and UEFI mode fails with Genode on Lenovo machines |
| Secure Boot | Off for development | Images are not signed yet. Enrolling own keys is planned; whether this firmware allows it is unverified |
| Intel AMT | Unprovisioned, then disabled | A network-reachable management interface below the operating system |
| Boot order | Internal or USB boot medium only; network boot (PXE) off | Limits what can be started |
| Supervisor password | Set, and recorded in the operator's password manager | Stops casual changes to the settings above |
| Unused devices (Wi-Fi, Bluetooth, audio, unused USB ports where the firmware offers it) | Disabled | Least functionality |
| Wake on LAN | Off | No unattended power-on from the network |

The supervisor password and the boot-order lock are recommendations of this
guide and have not been tried on the machine. The other settings come from
the hardware selection.

### Intel AMT trade-off

Genode's run tool can use AMT to power-cycle a test machine and capture its
serial log over the network (Genode Foundations 26.05, section 5.4), which
would be convenient for hardware tests. AMT is also a remote-management
interface that runs below the operating system and is reachable from the
network the endpoint is meant to be defended against. Postern disables it
and uses the physical serial port. The Intel Management Engine that hosts
AMT cannot be removed; it is entry 5 in the
[limitations register](limitations.md).

## Serial console

NOVA and Genode's core write their log to the first PC serial port (COM1)
at 115200 baud, 8 data bits, no parity, 1 stop bit. Connect the workstation
with a null-modem cable and open the port with any terminal program.

The first serial port belongs to the kernel in development builds: Genode's
`uart` driver leaves it untouched. Operator data for the console server
therefore uses a USB-serial adapter or a second serial port, and release
images are to be built without kernel output.

## What is unverified

| Item | State | Resolved by |
| --- | --- | --- |
| Genode boots on this machine | Expected from the driver list and reports for similar Lenovo machines. Not tested | Milestone M2 |
| `pc_nic` drives the I219-LM | The e1000e driver source covers the controller family. Not tested on this machine | Milestone M2, then M3 on hardware |
| IOMMU confinement of the network driver | Documented for NOVA. Not exercised in QEMU | M3 on hardware |
| Own Secure Boot keys can be enrolled | Unknown | A later phase |
| Serial-port option part number | Unknown | Before buying a unit without the port |
| VT-d on CPUs other than the i5-8500T | Unchecked | Before choosing another CPU |

## Hardware that was ruled out

| Hardware | Reason |
| --- | --- |
| Dell Wyse 3040 (Atom x5-Z8350) | No VT-d, so drivers could not be confined; no serial port; booting Genode on it unproven |
| Boards with Intel I210, I225 or I226 Ethernet | Genode's `pc_nic` has no igb or igc driver |
| Dell OptiPlex 3060 Micro | Plausible alternative; only one community report of Genode running on it |
| Dell Wyse 5070 | Fanless, but Realtek Ethernet and an Atom-class CPU untested with Genode |

## Hardware in CI

Tests on the real machine will need a self-hosted runner. The project's CI
standard requires such a runner to be dedicated, isolated from other
infrastructure, without persistent secrets and never exposed to pull
requests from outside contributors. None exists yet; see
[CI controls](ci.md), "Workflow hardening".

## Sources

- Lenovo PSREF, ThinkCentre M920 Tiny.
- Intel processor specifications for the Core i5-8500T.
- Genode 26.11 source: `repos/pc/src/driver/nic/pc`,
  `repos/dde_linux/src/driver/usb_serial/README`,
  `repos/os/src/driver/uart/README`, `repos/base-nova/src/core/core_log_out.cc`.
- Genode OS Framework Foundations 26.05, sections 5.4 and 7.8.7,
  <https://genode.org/documentation/genode-foundations-26-05.pdf>.
