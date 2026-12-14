# Contributing

## Ground rules

- Every change reaches `main` through a pull request. Nothing is pushed to
  `main` directly.
- A pull request is merged only when every required check passes and every
  review conversation is resolved. A build that compiles is not enough.
- Own code follows [docs/coding-rules.md](docs/coding-rules.md).
- Own code is licensed `AGPL-3.0-only`. Every source file starts with an SPDX
  identifier.
- Third-party code is never copied into this repository. It is referenced by
  commit or content hash in `pins.env`.

## Before opening a pull request

On Ubuntu 24.04 with the packages listed in the README plus `clang-format`,
`clang-tidy`, `cppcheck`, `jq`, `python3-venv` and `npm`, and for coverage
and fuzzing `clang`, `llvm` and `libclang-rt-18-dev`:

```sh
make format    # apply clang-format and shfmt
make lint      # every formatting, lint, workflow and secret check that CI runs
make m1 m3 m4  # build and run the scenarios in QEMU; m4 needs sudo for its test time server
make test      # host-side unit tests with sanitisers
make coverage  # coverage of the host-testable logic, must stay above the floors
make fuzz      # replay the fuzz corpus, then fuzz for 60 seconds
make analyze   # Clang static analyser, must report no bugs
make tidy      # clang-tidy with the flags of the real build
```

`make lint` downloads pinned, checksum-verified tools into `work/ci-tools` on
first use. CI calls the same script, so a clean local run predicts a clean CI
run.

## Changing pinned inputs

A change to `pins.env`, `tool/ci/tools.env`, the lock files under `tool/ci/`
or an action SHA under `.github/workflows/` is a supply-chain change. State in
the pull request where the new value comes from and how it was verified.
Actions are pinned to full commit SHAs with the version in a trailing comment.

## Documentation and decisions

Documentation is part of the change, not a follow-up.

- A change that alters architecture, policy, a pinned input or the trust
  model updates the documents that describe it, in the same pull request.
  CI checks this for the paths listed in `tool/docs-impact.rules`.
- A decision of that kind is recorded as an ADR: `make adr TITLE="..."`.
  [ADR-0001](docs/adr/0001-record-architecture-decisions.md) says when one
  is required.
- After adding or renaming a document or a record, run `make docs` and
  commit the regenerated indexes. `make docs-check` runs what CI runs.

The rules and the automation are described in the
[documentation guide](docs/documentation.md).

## Security exceptions

A finding that will not be fixed immediately needs an entry in the exception
register in [docs/ci.md](docs/ci.md) with an owner and an expiry date. Inline
suppressions without a register entry are not accepted.

## Reporting vulnerabilities

See [SECURITY.md](SECURITY.md).
