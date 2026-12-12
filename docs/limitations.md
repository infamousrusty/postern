# Known limitations register

Each entry states what is not assured and when to revisit it.

| # | Limitation | Revisit when |
| --- | --- | --- |
| 1 | The NOVA kernel has no formal proofs. Isolation rests on a small kernel and on testing | A verified kernel becomes a supported Genode platform |
| 2 | NOVA has a fixed-size kernel memory pool, and core's bounded capability space could be misused as a covert storage channel (Genode Foundations 26.05, section 7.8.9) | Each Genode release |
| 3 | Own components are written in C++, not a memory-safe language. Mitigated by the coding rules, strict warnings and static analysis | Genode documents a supported Rust path |
| 4 | Device drivers and the TCP/IP stack are ported C code (Linux, lwIP). They are isolated in their own components, not trusted to be correct | M3 |
| 5 | The Intel Management Engine on the target hardware cannot be removed and is trusted implicitly | Hardware change |
| 6 | No measured boot. Boot integrity will rest on UEFI Secure Boot with own keys, which is not implemented yet | Phase 3 |
| 7 | Reproducibility is partial. Two clean builds at the same directory path produce identical boot-image contents, but the build path is embedded in the binaries and the `.iso` wrapper carries varying timestamps | Phase 1: add path remapping and fixed ISO timestamps |
| 8 | Genode is pinned to a release tag (26.11). Upstream fixes made after that tag are not included until the pin is moved, and the kernel and boot-loader ports are still fetched from GitHub repositories of a Genode Labs developer, verified by Genode's content hashes | Each Genode release (quarterly) |
| 9 | M1 runs only in QEMU without hardware virtualisation. NOVA warns that the emulated CPU has no invariant TSC, so timing in the test is approximate | M2 on real hardware |
| 10 | In M1 the rogue component's RAM exhaustion ends with it blocked on an unanswered request to init for more quota. That contains it, but init has no policy yet to report or restart such a component | Phase 4: restart and reporting policy |
