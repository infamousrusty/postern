# Platform record

Recorded 12 December 2026. Values are enforced by `pins.env` and
`tool/setup.sh`.

| Item | Value |
| --- | --- |
| Framework | Genode OS Framework 26.02, commit `24a30a049ae0f79cc52530032802f400ce594d42` |
| Kernel | NOVA (Genode Labs' derivative), port `nova-90aed9f3dbee083855e4ee73f9ad3f9042b56af1` |
| Board | `pc` (x86-64) |
| Boot loader | GRUB 2, port `grub2-eb7172dee270fbd9f1bc862d46725fd1fb21d1ea` |
| Toolchain | Genode toolchain 25.05 for Ubuntu 24.04 (GCC 14.2.0), SHA-256 `6cab8e5f4490399a296a73b01695d5fb055a40f6ac04d61a3f7a7344003eb739` |
| Static analyser | Clang 18 `scan-build`, via Genode's `STATIC_ANALYZE=1` |
| Emulator | QEMU `qemu-system-x86_64` from Ubuntu 24.04 (not pinned by version yet) |
| Compiler warnings | Genode defaults for strict repositories: `-Wextra -Weffc++ -Werror -Wsuggest-override -Wconversion` |

## Interim pin

Genode 26.02 is an interim pin. It is the last release on the archived
GitHub mirror. Genode moved to Codeberg with release 26.05, and the current
release is 26.08. The pin moves forward once `codeberg.org` is reachable
from the build machine. Until then the build does not include upstream fixes
made after February 2026.

## Kernel choice

NOVA is chosen because Genode documents IOMMU confinement of device drivers
for it (Genode Foundations 26.05, section 7.8.7) and it is the kernel Sculpt
OS runs on PCs. Genode's seL4 support is described as experimental (section
2.2) and is not used.
