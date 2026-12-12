# Platform record

Recorded 12 December 2026. Values are enforced by `pins.env` and
`tool/setup.sh`.

| Item | Value |
| --- | --- |
| Framework | Genode OS Framework 26.11, commit `debb0cca6056ded5703cd6896def888bf5a67a21`, from `codeberg.org/genodelabs/genode` |
| Kernel | NOVA (Genode Labs' derivative), port `nova-0bfd3dc375b41cd0d43a311006c0aa3fd1ca0584` |
| Board | `pc` (x86-64) |
| Boot loader | GRUB 2, port `grub2-9839fb3b70c5438757a5146b1bc0e3b242bb1a8f` |
| Toolchain | Genode toolchain 25.05 for Ubuntu 24.04 (GCC 14.2.0), still the version release 26.11 requires, from Codeberg releases, SHA-256 `6cab8e5f4490399a296a73b01695d5fb055a40f6ac04d61a3f7a7344003eb739` |
| Static analyser | Clang 18 `scan-build`, via Genode's `STATIC_ANALYZE=1` |
| Emulator | QEMU `qemu-system-x86_64` from Ubuntu 24.04 (not pinned by version yet) |
| Compiler warnings | Genode defaults for strict repositories: `-Wextra -Weffc++ -Werror -Wsuggest-override -Wconversion` |

## Genode release

Genode 26.11 (November 2026) is the current release, fetched from Codeberg,
the project's home since release 26.05. It replaced the interim pin on 26.02
from the archived GitHub mirror on 12 December 2026. M1 and the static
analysis pass on it without changes to the component sources.

One change was needed. Genode replaced XML by its own HID syntax for
configuration in 26.02 and announced XML support only until 26.08 (release
notes 26.02). Init in 26.11 did not start any component from the XML
configuration, so the init configuration in `repos/endpoint/run/m1.run` is
now written in HID. Its content is unchanged. Genode's run tool calls
`tool/hid` to check that syntax, which needs `tclsh` (package `tcl`), now a
build dependency.

The pin is reviewed at each quarterly Genode release.

## Kernel choice

NOVA is chosen because Genode documents IOMMU confinement of device drivers
for it (Genode Foundations 26.05, section 7.8.7) and it is the kernel Sculpt
OS runs on PCs. Genode's seL4 support is described as experimental (section
2.2) and is not used.
