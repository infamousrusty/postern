# Platform record

Recorded 12 December 2026. Values are enforced by `pins.env` and
`tool/setup.sh`.

| Item | Value |
| --- | --- |
| Framework | Genode OS Framework 26.11, commit `debb0cca6056ded5703cd6896def888bf5a67a21`, from `codeberg.org/genodelabs/genode` |
| Kernel | NOVA (Genode Labs' derivative), port `nova-0bfd3dc375b41cd0d43a311006c0aa3fd1ca0584` |
| Board | `pc` (x86-64) |
| Boot loader | GRUB 2, port `grub2-9839fb3b70c5438757a5146b1bc0e3b242bb1a8f` |
| Network driver | `pc_nic` from Genode's `repos/pc`, built from Linux 6.18.19 driver sources (e1000, e1000e), port `linux-16c684c55e841c9278e9aa1d3288edf8f5078eee` |
| TCP/IP stack | lwIP 2.1.2, port `lwip-d4911a43269263cd9376b6bc3ad98d28b749b0e3` |
| C library | Genode's libc (FreeBSD 12.0.0 sources), port `libc-4ebc50e55e231fdc56d29f68c6226901ba93620c` |
| Entropy source of the driver environment | jitterentropy 3.4.1, port `jitterentropy-6bed43a43605b0006c7298cf4824a8214f36bb07` |
| TLS library | OpenSSL 3.5.10, the project's own port (`repos/endpoint/ports/openssl.port`), port `openssl-613ab8ce6d05912feea0a8a3e90b3888457644fd`, tarball SHA-256 `809c73022dfbda5dc7c6c6908cb838d59cbbace61c02f4e6b5cbf0b3c456ca03`. See [ADR-0017](adr/0017-own-port-of-openssl-3-5-for-tls.md) |
| SSH library | libssh 0.12.2, the project's own port (`repos/endpoint/ports/libssh.port`), port `libssh-c71e1812a83bb99cde5ab8446bc7c70794d55d01`, upstream commit `07430deb9b97b751ec5ea5a7fc307f40bf042e0a` (tag `libssh-0.12.2`), one patch. See [ADR-0019](adr/0019-libssh-port-without-finite-field-diffie-hellman-and-triple-des.md) and [libssh port](libssh-port.md) |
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

## Third-party sources

Every third-party source archive is downloaded by Genode's port tool and
checked against a SHA-256 recorded in the pinned Genode commit, or, for a
source fetched with Git, checked out at a pinned commit. `pins.env`
records the resulting port hashes and `tool/setup.sh` fails if a port's
directory does not carry the pinned name.

| Port | Download source |
| --- | --- |
| nova, grub2 | GitHub repositories of a Genode Labs developer |
| linux | `cdn.kernel.org` |
| libc | `genode.org` |
| lwip, jitterentropy | GitHub release archives |
| openssl (own port) | GitHub release archive of the OpenSSL project |
| libssh (own port) | Git repository of the libssh project on GitLab, at a pinned commit |

A build machine therefore needs outbound HTTPS to `codeberg.org`,
`genode.org`, `github.com`, `gitlab.com` and `cdn.kernel.org`. Nothing is taken from
Genode's binary depot: all components in the boot image are built from
source.

All of these, the Linux driver sources and lwIP in particular, are
third-party C code. They run in their own components and are confined by
init's routing and the NIC router's policy, not trusted to be correct
(limitations register, entry 4).
