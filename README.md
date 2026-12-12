# Postern

[![CI](https://github.com/infamousrusty/postern/actions/workflows/ci.yml/badge.svg)](https://github.com/infamousrusty/postern/actions/workflows/ci.yml)
[![Quality](https://github.com/infamousrusty/postern/actions/workflows/quality.yml/badge.svg)](https://github.com/infamousrusty/postern/actions/workflows/quality.yml)
[![Security](https://github.com/infamousrusty/postern/actions/workflows/security.yml/badge.svg)](https://github.com/infamousrusty/postern/actions/workflows/security.yml)
[![Docs](https://github.com/infamousrusty/postern/actions/workflows/docs.yml/badge.svg)](https://github.com/infamousrusty/postern/actions/workflows/docs.yml)

A single-purpose, statically configured network endpoint built on the
[Genode OS Framework](https://genode.org) with the NOVA kernel. The first
product is a secure console server: an operator connects from a
workstation and reaches the serial and USB-serial devices plugged into the
endpoint. Target hardware: Lenovo ThinkCentre M920q Tiny (Intel VT-d, I219-LM
Ethernet).

A postern is a small side gate in a fortification: one narrow, guarded way
in.

> **Early development. Not deployable.** Demonstration scenarios run in
> an emulator. The console-server functions are not built, nothing has run
> on the target hardware, there are no releases, and nothing here has had
> an independent security review.

## What it is

- One static boot image per purpose. The image holds the kernel, a fixed
  set of components and one configuration that lists every component, its
  memory budget and every service it may use. Nothing is installed or
  started at run time, and nothing persists across a restart.
- Default deny, twice. A component gets a service only if the configuration
  routes it there, and a packet passes only if the network policy names its
  destination.
- Untrusted drivers. Device drivers and protocol stacks run as ordinary
  components, confined by routing, quotas and, on hardware, the IOMMU.
- Built from pinned source. Upstream Genode is referenced by commit, every
  download is verified by hash, and every component in the image is built
  from source.

## What it is not

- Not formally verified. The project evaluated seL4 with the Microkit
  first and moved to Genode; the repository was called `seL4` until 12
  December 2026. [ADR-0002](docs/adr/0002-genode-instead-of-sel4-microkit.md)
  records why and what was given up.
- Not memory safe by language. Own components are C++ under strict rules
  ([ADR-0005](docs/adr/0005-cpp-under-adapted-power-of-ten.md)).
- Not a general-purpose operating system, and not a distribution of Genode.

The [threat model](docs/security/threat-model.md) states what is defended
and what is not. The [limitations register](docs/limitations.md) lists
every known weakness and when it is revisited.

## Status

| Milestone | State |
| --- | --- |
| M1: isolation demonstrated in QEMU | Passing |
| M2: same image on the M920q | Not started (hardware not yet bought) |
| M3: network driver, default-deny routing, lwIP client | Passing in QEMU; not yet run on the M920q |
| M4: logs over TLS 1.3 to rsyslog, SNTP time, two outbound flows only | Passing in QEMU against test servers; not yet run against the operator's servers |
| M5: console bridge for attached serial and USB-serial devices | Started: SSH library ported, login test passing in QEMU. Bridge not built |

## Quick start

Requirements: Ubuntu 24.04 (x86-64) and sudo rights once to unpack the
Genode toolchain into `/usr/local/genode`. Packages:

```sh
sudo apt-get install git curl wget make expect xorriso qemu-system-x86 \
    clang-tools tcl libfl2 libgmp10 libmpc3 libmpfr6 libexpat1 libzstd1 \
    libxml2-utils flex bison rpcsvc-proto libelf-dev libssl-dev bc \
    g++ openssl rsyslog rsyslog-gnutls chrony openssh-client
```

The second line of packages serves the toolchain; the third is needed to
prepare Genode's C library and to configure the Linux sources the network
driver is built from. The fourth serves `make test`, the test servers of
`make m4` and the client of `make ssh-login`.

```sh
make m1        # fetch pinned inputs, build, run M1 in QEMU, print payload hash
make m3        # the same for M3
make m4        # the same for M4; starts a test rsyslog and, with sudo, a test NTP server
make ssh-login # the same for the SSH login test of the libssh port
make test      # host-side unit tests with sanitisers
make coverage  # coverage of the host-testable logic, with floors
make fuzz      # replay the fuzz corpus, then fuzz for 60 seconds
make analyze   # Clang static analyser over own components
make tidy      # clang-tidy with the flags of the real build
make lint      # formatting, lint, workflow audit and secret checks, as in CI
```

Each scenario target exits 0 and prints a line ending in `passed` (`M1 passed`,
`SSH login passed`) when the test succeeds. The first run downloads about 160 MB of Linux sources and builds
the network driver, which takes several minutes.

## What the scenarios show

- **M1, isolation.** A component with no route to a service is denied the
  session. A component that exhausts its memory budget stalls inside that
  budget while the others carry on. A server rejects out-of-range input.
- **M3, network.** The network driver runs alone with no IP address. A
  client reaches the one destination the router's policy names; probes to
  another port, another address and another protocol are dropped, with a
  live peer behind the forbidden TCP destinations.
- **M4, time and logs.** An own log forwarder sends every component's log
  as RFC 5424 syslog over TLS 1.3 to one receiver, checked against a pinned
  CA, with a client certificate. Impostor receivers are refused and get no
  data; an outage costs a bounded, reported number of lines. Only the log
  flow and the SNTP flow leave the router.
- **SSH login, the library for M5.** The project's own port of libssh
  serves a login from the stock OpenSSH client: public keys only, a
  pinned Ed25519 host key, modern key exchange and ciphers only. Unknown
  keys, commands, subsystems and forwarding are refused. This is a test
  server, not the console bridge.

Pass criteria, evidence and what the tests do not show are in
[docs/testing](docs/testing/README.md).

## Documentation

| Topic | Document |
| --- | --- |
| How the system is put together | [Architecture overview](docs/architecture/README.md) |
| What it defends against | [Threat model](docs/security/threat-model.md), [limitations register](docs/limitations.md) |
| Why it is built this way | [Architecture decision records](docs/adr/README.md) |
| Building and developing | [Build guide](docs/build.md), [coding rules](docs/coding-rules.md) |
| Hardware | [Hardware guide](docs/hardware.md) |
| Tests | [Testing](docs/testing/README.md) |
| Maintenance and deployment planning | [Operations](docs/operations.md) |
| Pinned inputs | [Platform record](docs/platform-record.md) |
| CI and repository controls | [CI controls](docs/ci.md), [repository settings](docs/repo-settings.md) |
| Everything | [Documentation index](docs/README.md) |

## Layout

| Path | Content |
| --- | --- |
| `pins.env` | Pinned Genode commit, toolchain checksum, port hashes |
| `repos/endpoint/` | Genode source repository with this project's components and run scripts |
| `tool/` | Setup, test, analysis, lint and documentation scripts |
| `tool/ci/` | Pinned, checksum-verified lint and scan tools |
| `docs/` | Documentation, starting at [docs/README.md](docs/README.md) |
| `work/` | Created by `make setup`; upstream Genode checkout and build directory (not committed) |

Upstream Genode is referenced by commit and never copied into this
repository.

## Contributing

Changes reach `main` only through pull requests that pass every check. See
[CONTRIBUTING.md](CONTRIBUTING.md). The project has one maintainer; what
that means for review is recorded in
[ADR-0013](docs/adr/0013-pull-requests-only-single-maintainer.md).

## Security

Report vulnerabilities privately as described in [SECURITY.md](SECURITY.md).
Do not open a public issue for a suspected vulnerability.

## Licence

Own code is licensed under the GNU Affero General Public License version 3
(`AGPL-3.0-only`), matching Genode. See [LICENSE](LICENSE) and
[ADR-0006](docs/adr/0006-agpl-3-0-only-for-own-code.md).
