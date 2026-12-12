# Build and development guide

How to build Postern, run its scenarios and work on its components. The
short version is in the [project README](../README.md#quick-start); this
guide explains what the commands do and how to change things safely.

## Host requirements

- Ubuntu 24.04 on x86-64. This is the only host the build is run on, locally
  and in CI. The Genode toolchain archive is built for it.
- The packages listed in the [README](../README.md#quick-start). For the
  lint and formatting checks, also the packages named in
  [CONTRIBUTING](../CONTRIBUTING.md#before-opening-a-pull-request).
- `sudo` rights once: the Genode toolchain unpacks to `/usr/local/genode`.
- Outbound HTTPS on the first run to `codeberg.org`, `genode.org`,
  `github.com`, `gitlab.com` and `cdn.kernel.org` (sources), and to `github.com`,
  `pypi.org` and `registry.npmjs.org` for the lint tools. Later runs work
  offline.
- A few gigabytes of disk under `work/`. The first build of the network
  scenario downloads about 160 MB of Linux sources and takes several
  minutes.

No hardware virtualisation is needed. The scenarios run in QEMU with
software emulation.

## Commands

| Command | What it does |
| --- | --- |
| `make setup` | Fetches and verifies the pinned inputs and creates the build directory. Run implicitly by the targets below |
| `make m1` | Builds and runs the isolation scenario in QEMU |
| `make m3` | Builds and runs the network scenario in QEMU |
| `make m4` | Builds and runs the time and logs scenario in QEMU. Starts a test rsyslog and, through `sudo`, a test chrony on the build host |
| `make ssh-login` | Builds and runs the SSH login scenario in QEMU. Makes throwaway keys under `work/` and connects with the OpenSSH client of the build host |
| `make test` | Builds and runs the host-side unit tests |
| `make coverage` | Measures line and branch coverage of the host-testable logic and checks the floors |
| `make fuzz` | Replays the fuzz corpus, then fuzzes for `FUZZ_SECONDS` (default 60) |
| `make analyze` | Runs the Clang static analyser over own components |
| `make tidy` | Runs clang-tidy over own components with the flags of the real build |
| `make lint` | Runs every formatting, lint, workflow and secret check that CI runs |
| `make format` | Rewrites own sources to satisfy the formatters |
| `make docs` | Regenerates the documentation indexes |
| `make docs-check` | Runs the documentation checks that CI runs |
| `make adr TITLE="..."` | Starts a new decision record |
| `make clean` | Removes the build directory `work/build` |

A scenario target exits 0 and prints a line ending in `passed`, such as
`M1 passed` or `SSH login passed`, on success.
What each scenario proves is described in [testing](testing/README.md).

## What setup does

`tool/setup.sh` is idempotent and creates everything under `work/`, which
is not committed.

1. Clones Genode at the tag named in `pins.env` and stops if the commit
   differs from the pinned hash.
2. Downloads the Genode toolchain, verifies its SHA-256 against `pins.env`
   and unpacks it to `/usr/local/genode` (the one step that needs `sudo`).
3. Prepares the third-party ports with Genode's port tool, which verifies
   each download against a hash recorded in the pinned Genode commit. The
   project's own ports (OpenSSL, libssh) are described in
   `repos/endpoint/ports`; OpenSSL is a tarball verified by SHA-256,
   libssh a Git checkout at a pinned commit. The script then checks that
   each port directory carries the name pinned in `pins.env`.
4. Creates the build directory `work/build` for x86-64 and adds the Genode
   repositories the scenarios need, plus this project's own repository,
   `repos/endpoint/`.

The inputs and their sources are listed in the
[platform record](platform-record.md). The reasoning is in
[ADR-0008](adr/0008-pin-upstream-by-commit-and-hash.md).

Environment variables: `WORK_DIR` moves `work/` elsewhere; `CI_TOOLS_DIR`
moves the lint tools.

To start again from nothing, remove `work/`. The toolchain under
`/usr/local/genode` stays and is reused.

## Repository layout

| Path | Content |
| --- | --- |
| `pins.env` | Pinned Genode commit, toolchain checksum, port hashes |
| `repos/endpoint/` | This project's Genode source repository |
| `repos/endpoint/include/` | Session interfaces shared between own components |
| `repos/endpoint/src/app/<name>/` | One own component each: sources and `target.mk` |
| `repos/endpoint/ports/` | Port descriptions of third-party sources the project pins itself: OpenSSL |
| `repos/endpoint/lib/` | Build descriptions of the libraries built from those ports |
| `repos/endpoint/run/<scenario>.run` | A scenario: what to build, the init configuration, the QEMU arguments and the pass criteria |
| `tool/` | Setup, run, analysis, lint and documentation scripts |
| `tool/ci/` | Pinned, checksum-verified lint and scan tools |
| `docs/` | Documentation; start at [docs/README.md](README.md) |
| `.github/` | Workflows, rulesets as code, CODEOWNERS, Dependabot configuration |
| `work/` | Created by `make setup`. Upstream checkout, build directory, tools. Never committed |

## Working on a component

Own components follow the [coding rules](coding-rules.md) without
exception. The points that most often surprise newcomers to Genode:

- Configuration is written in Genode's HID syntax, not XML. Init in the
  pinned release starts nothing from an XML configuration
  ([platform record](platform-record.md), "Genode release").
- Inside the `install_config` block of a run script, put comments in the
  surrounding Tcl, not in the HID text.
- Errors are values. A fallible Genode call returns a result that must be
  inspected; there are no exceptions to catch.
- A component that runs out of memory quota does not get an error: the
  allocator asks the parent for more and blocks. Size quotas deliberately
  and allocate during construction (coding rule 3).
- The convenience `Connection` types stop the component when a session is
  denied. Code that must handle a denial uses `Env::try_session`, as
  `m1_rogue` does.
- A component that includes C-library headers is built without
  `-Wconversion`, and its `target.mk` must say so (coding rule 10,
  limitations register entry 13).

To add a component:

1. Create `repos/endpoint/src/app/<name>/` with `main.cc` and `target.mk`.
   Both start with the SPDX identifier.
2. Add it to the `build` list and the init configuration of a run script.
   Give it explicit routes for every service it needs, and nothing more.
   There is no default route.
3. Nothing to do for the analysers: they find every component by its
   `target.mk` (`tool/own-targets.sh`).
4. Extend the scenario's pass criteria so that the test fails if the new
   component misbehaves. See [testing](testing/README.md#writing-a-scenario).
5. Update the [architecture overview](architecture/README.md). If the
   component has network, device or key access, write a decision record.
   The documentation impact check in CI will ask for this.

## Running a scenario by hand

`tool/run.sh <scenario>` builds the boot image with Genode's run tool,
starts QEMU without a display and follows the serial log until the run
script's pass or fail pattern appears or its timeout expires. The log is
printed as it arrives.

The build directory is an ordinary Genode build directory. Genode's own
commands work inside it, for example
`make -C work/build run/m1 KERNEL=nova BOARD=pc`.

At the end, `tool/run.sh` prints a payload hash: a SHA-256 over every file
that goes into the boot image. Two clean builds at the same directory path
give the same hash. The limits of that claim are entry 7 of the
[limitations register](limitations.md).

## Changing pinned inputs

A change to `pins.env`, to `tool/ci/tools.env`, to the lock files under
`tool/ci/` or to an action hash is a supply-chain change.

To move the Genode pin:

1. Read the release notes of the new Genode release for changes that affect
   the components in use.
2. Change `GENODE_TAG` and `GENODE_COMMIT` in `pins.env`, taking the commit
   hash from the upstream repository named there. Update the toolchain
   entries if the release requires a new toolchain.
3. Remove `work/` and run `make setup`. It stops at each port whose hash
   changed and names it. The new value is the content of that port's
   `.hash` file in the Genode checkout (`work/genode/repos/*/ports/`).
4. Run `make m1 m3 analyze tidy lint`.
5. Update the [platform record](platform-record.md) and review each entry
   of the [limitations register](limitations.md) marked "each Genode
   release".
6. Open a pull request that states where each new value comes from and how
   it was verified.

To move the OpenSSL pin (the project's own port,
[ADR-0017](adr/0017-own-port-of-openssl-3-5-for-tls.md)):

1. Read the release notes of the new OpenSSL 3.5 patch release.
2. In `repos/endpoint/ports/openssl.port`, change `VERSION` and
   `SHA(openssl)`. Take the SHA-256 from the `.sha256` file published
   beside the tarball on the OpenSSL project's release page and compare it
   with the downloaded file.
3. Run `work/genode/tool/ports/update_hash openssl
   REPOSITORIES=$PWD/repos/endpoint`, copy the new content of
   `repos/endpoint/ports/openssl.hash` into `PORT_OPENSSL` in `pins.env`,
   and run `make setup`.
4. Run `tool/openssl-sources.sh` and review the diff of the source lists
   under `repos/endpoint/lib/mk/`.
5. Run `make m4 test analyze tidy lint` and `tool/audit.sh`.
6. Update the [platform record](platform-record.md) and limitations
   register entry 15, and open a pull request as above.

To move the libssh pin (the project's own port,
[ADR-0019](adr/0019-libssh-port-without-finite-field-diffie-hellman-and-triple-des.md)),
follow the steps in [libssh port](libssh-port.md#moving-to-a-new-libssh-release).

## Troubleshooting

| Symptom | Cause and remedy |
| --- | --- |
| `Genode commit ... does not match pin` | `pins.env` changed after `work/` was created. Remove `work/` and run again |
| `port ... missing; upstream hash differs from pin` | The pinned Genode commit expects another version of that port than `pins.env` records. Reconcile the two |
| A port download fails part way | Genode leaves a `contrib/<port>.incomplete` directory under `work/genode/`. Remove it and run `make setup` again |
| Init starts no component | The configuration is XML, or the HID text does not parse. Genode's `tool/hid` checks the syntax and needs `tclsh` |
| The scenario times out with no failure line | Read the serial log above the timeout. A missing route shows as a line from init naming the service |
| `make analyze` reports findings | The full output is in `work/analyze.log` |
