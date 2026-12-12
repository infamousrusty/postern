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

On Ubuntu 24.04 with the packages listed in the README plus `clang-format`, `clang-tidy`, `cppcheck`, `jq`,
`clang-tidy`, `cppcheck`, `jq`, `python3-venv` and `npm`:

```sh
make format    # apply clang-format and shfmt
make lint      # every formatting, lint, workflow and secret check that CI runs
make m1 m3     # build and run the M1 and M3 scenarios in QEMU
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

## Security exceptions

A finding that will not be fixed immediately needs an entry in the exception
register in [docs/ci.md](docs/ci.md) with an owner and an expiry date. Inline
suppressions without a register entry are not accepted.

## Reporting vulnerabilities

See [SECURITY.md](SECURITY.md).
