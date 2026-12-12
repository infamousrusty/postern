# Known limitations register

Each entry states what is not assured and when to revisit it.

| # | Limitation | Revisit when |
| --- | --- | --- |
| 1 | The NOVA kernel has no formal proofs. Isolation rests on a small kernel and on testing | A verified kernel becomes a supported Genode platform |
| 2 | NOVA has a fixed-size kernel memory pool, and core's bounded capability space could be misused as a covert storage channel (Genode Foundations 26.05, section 7.8.9) | Each Genode release |
| 3 | Own components are written in C++, not a memory-safe language. Mitigated by the coding rules, strict warnings and static analysis | Genode documents a supported Rust path |
| 4 | Device drivers and the TCP/IP stack are ported C code (Linux 6.18 e1000/e1000e, lwIP 2.1.2). The driver is isolated in its own component with no network identity; lwIP runs inside each component that uses the network, so a flaw in lwIP compromises that component, bounded by the NIC router's policy for it | Each Genode release |
| 5 | The Intel Management Engine on the target hardware cannot be removed and is trusted implicitly | Hardware change |
| 6 | No measured boot. Boot integrity will rest on UEFI Secure Boot with own keys, which is not implemented yet | Phase 3 |
| 7 | Reproducibility is partial. Two clean builds at the same directory path produce identical boot-image contents, but the build path is embedded in the binaries and the `.iso` wrapper carries varying timestamps | Phase 1: add path remapping and fixed ISO timestamps |
| 8 | Genode is pinned to a release tag (26.11). Upstream fixes made after that tag are not included until the pin is moved, and the kernel and boot-loader ports are still fetched from GitHub repositories of a Genode Labs developer, verified by Genode's content hashes | Each Genode release (quarterly) |
| 9 | M1 runs only in QEMU without hardware virtualisation. NOVA warns that the emulated CPU has no invariant TSC, so timing in the test is approximate | M2 on real hardware |
| 10 | In M1 the rogue component's RAM exhaustion ends with it blocked on an unanswered request to init for more quota. That contains it, but init has no policy yet to report or restart such a component | Phase 4: restart and reporting policy |
| 11 | M3 runs only in QEMU. The emulated machine has no IOMMU in the test, so the confinement of the network driver's DMA by Intel VT-d (Genode Foundations 26.05, section 7.8.7) is not exercised. The emulated NIC is an Intel 82540EM handled by the e1000 driver, whereas the M920q's I219-LM uses e1000e from the same driver component | M3 on the M920q (Phase 1) |
| 12 | The NIC router's policy is tested for TCP and UDP to forbidden destinations. The UDP probe has no echo peer in QEMU's user network, so that case rests on the router's drop log alone. ICMP, IPv6 and non-IP frames have no rule and are dropped by design, but are not probed | M4 adds a permitted UDP flow (NTP), which gives a positive control |
| 13 | Components that include libc headers are built without `-Wconversion`, because the FreeBSD headers do not pass it. All other strict warnings remain errors | Review at each Genode release |
| 14 | The network configuration in M3 is static (addresses in the boot image). No DHCP, no DNS | When the deployment network's addressing is confirmed |
