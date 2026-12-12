# Genode network endpoint

A single-purpose, statically configured network endpoint built on the
[Genode OS Framework](https://genode.org) with the NOVA kernel. Target
hardware: Lenovo ThinkCentre M920q Tiny (Intel VT-d, I219-LM Ethernet).

The repository name is historical. The project evaluated seL4 Microkit first
and moved to Genode on 12 December 2026.

## Status

| Milestone | State |
| --- | --- |
| M1: isolation demonstrated in QEMU | Passing |
| M2: same image on the M920q | Not started (hardware not yet bought) |
| M3: network on the M920q, default-deny routing | Not started |

## Quick start

Requirements: Ubuntu 24.04 (x86-64) and sudo rights once to unpack the
Genode toolchain into `/usr/local/genode`. Packages:

```sh
sudo apt-get install git curl make expect xorriso qemu-system-x86 \
    clang-tools tcl libfl2 libgmp10 libmpc3 libmpfr6 libexpat1 libzstd1 \
    libxml2-utils
```

```sh
make m1        # fetch pinned inputs, build, run M1 in QEMU, print payload hash
make analyze   # Clang static analyser over own components
make lint      # formatting, lint, workflow audit and secret checks, as in CI
```

`make m1` exits 0 and prints `M1 passed` when the test succeeds.

## What M1 shows

Three components of this project run under Genode's `init` on NOVA:

- `m1_server` offers an `Adder` session and validates every operand.
- `m1_client` is the only component routed to that service. It completes six
  rounds of one valid and one deliberately invalid request.
- `m1_rogue` has no route to the service and a 2 MiB RAM quota. Its session
  request is denied by init, and its attempt to allocate beyond its quota
  leaves it blocked while the client and server carry on.

The scenario and its pass criteria are in
[`repos/endpoint/run/m1.run`](repos/endpoint/run/m1.run). Init's
configuration has no default route: every service a component may use is
listed explicitly.

## Layout

| Path | Content |
| --- | --- |
| `pins.env` | Pinned Genode commit, toolchain checksum, port hashes |
| `repos/endpoint/` | Genode source repository with this project's components and run scripts |
| `tool/` | Setup, test and analysis scripts |
| `tool/ci/` | Pinned, checksum-verified lint and scan tools |
| `docs/` | Platform record, coding rules, known limitations, [CI controls](docs/ci.md), [repository settings](docs/repo-settings.md) |
| `work/` | Created by `make setup`; upstream Genode checkout and build directory (not committed) |

Upstream Genode is referenced by commit and never copied into this
repository.

## Licence

Own code is licensed under the GNU Affero General Public License version 3
(`AGPL-3.0-only`), matching Genode. See [LICENSE](LICENSE).
