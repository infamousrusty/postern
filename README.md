# Postern

A single-purpose, statically configured network endpoint built on the
[Genode OS Framework](https://genode.org) with the NOVA kernel. Target
hardware: Lenovo ThinkCentre M920q Tiny (Intel VT-d, I219-LM Ethernet).

The repository was called `seL4` until 12 December 2026: the project
evaluated seL4 Microkit first and then moved to Genode.

## Status

| Milestone | State |
| --- | --- |
| M1: isolation demonstrated in QEMU | Passing |
| M2: same image on the M920q | Not started (hardware not yet bought) |
| M3: network driver, default-deny routing, lwIP client | Passing in QEMU; not yet run on the M920q |
| M4: logs over TLS 1.3 to rsyslog, SNTP time, two outbound flows only | Passing in QEMU against test servers; not yet run against the operator's servers |

## Quick start

Requirements: Ubuntu 24.04 (x86-64) and sudo rights once to unpack the
Genode toolchain into `/usr/local/genode`. Packages:

```sh
sudo apt-get install git curl wget make expect xorriso qemu-system-x86 \
    clang-tools tcl libfl2 libgmp10 libmpc3 libmpfr6 libexpat1 libzstd1 \
    libxml2-utils flex bison rpcsvc-proto libelf-dev libssl-dev bc \
    g++ openssl rsyslog rsyslog-gnutls chrony
```

The second line of packages serves the toolchain; the third is needed to
prepare Genode's C library and to configure the Linux sources the network
driver is built from. The fourth serves `make test` and the test servers of
`make m4`.

```sh
make m1        # fetch pinned inputs, build, run M1 in QEMU, print payload hash
make m3        # the same for M3
make m4        # the same for M4; starts a test rsyslog and, with sudo, a test NTP server
make test      # host-side unit tests with sanitisers
make analyze   # Clang static analyser over own components
make tidy      # clang-tidy with the flags of the real build
make lint      # formatting, lint, workflow audit and secret checks, as in CI
```

Each test target exits 0 and prints `M1 passed`, `M3 passed` or `M4 passed` when the test
succeeds. The first run downloads about 160 MB of Linux sources and builds
the network driver, which takes several minutes.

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

## What M3 shows

The network path consists of three parts, each in its own component:

- `pc_nic`, Genode's PC network driver built from Linux driver sources. It
  has access to the Ethernet device only, through the platform driver, and
  passes frames to the NIC router. It has no IP address.
- `nic_router`, Genode's NIC router, which holds the network policy. The
  client's domain has one rule: TCP to one address and port. Everything
  else from the client is dropped, and nothing can be initiated towards it.
- `m3_client`, a component of this project that uses lwIP. It probes the
  allowed destination and three forbidden ones (another port, another
  address, UDP) and checks each outcome.

An echo service listens behind every probed TCP destination, so a probe
without a reply shows a drop by the router rather than a missing peer. The
scenario and its pass criteria are in
[`repos/endpoint/run/m3.run`](repos/endpoint/run/m3.run). As in M1, init's
configuration has no default route.

## What M4 shows

`log_forwarder`, a component of this project, receives the log output of
the other components and sends it as RFC 5424 syslog over TLS 1.3 to one
receiver, authenticating it against a pinned CA and presenting a client
certificate. Genode's `sntp_client` supplies the time. The NIC router
allows exactly two outbound flows: the forwarder to the log receiver and
the SNTP client to the time server.

The test stops the receiver, puts two impostors in its place and brings it
back, and checks that components keep running, that the impostors are
refused and get no data, and that the number of lines lost during the
outage is reported. Design, configuration and the receiver-side rsyslog
setup are in [`docs/log-forwarder.md`](docs/log-forwarder.md).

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
