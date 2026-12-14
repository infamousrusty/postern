# Documentation guide

How Postern's documentation is organised, the rules for changing it, and
the automation that keeps it from drifting. The decision behind the
automation is
[ADR-0015](adr/0015-documentation-kept-current-by-deterministic-checks.md).

## One home per fact

A fact that lives in two files will be wrong in one of them. Each kind of
fact has one home; other documents link to it.

| Fact | Home |
| --- | --- |
| What the project is, its status, how to start | [README](../README.md) |
| Components, routes, data flows, roadmap | [Architecture overview](architecture/README.md) |
| Why a design choice was made | A [decision record](adr/README.md) |
| Threats, trust boundaries, assumptions | [Threat model](security/threat-model.md) |
| What is not assured, and when it is revisited | [Limitations register](limitations.md) |
| Versions, hashes and sources of everything pinned | [Platform record](platform-record.md), enforced by `pins.env` |
| Rules for own code | [Coding rules](coding-rules.md) |
| Build mechanics and development workflow | [Build guide](build.md) |
| Log format, forwarder configuration, what the log receiver needs | [Log forwarder and time](log-forwarder.md) |
| What each test proves | [Testing](testing/README.md) |
| CI jobs, quality gates, exceptions, residual risks of the pipeline | [CI controls](ci.md) |
| GitHub settings | [Repository settings](repo-settings.md) |
| Hardware selection and preparation | [Hardware guide](hardware.md) |
| Maintenance tasks and the operating model | [Operations](operations.md) |
| How to report a vulnerability | [SECURITY.md](../SECURITY.md) |
| How to contribute | [CONTRIBUTING.md](../CONTRIBUTING.md) |

## Writing rules

- Say whether a thing is built, tested or planned. Never describe a plan in
  the present tense.
- Give the evidence: a file, a test, a section of a reference. Mark what is
  unverified as unverified.
- Record a known weakness in the limitations register in the same pull
  request that introduces it.
- Keep private infrastructure details (addresses, host names, account
  names) out of the repository.
- Markdown follows the repository's markdownlint configuration. Diagrams
  are Mermaid code blocks, which GitHub renders.

## Decision records

When one is needed, what it contains and how it changes over time is set
out in [ADR-0001](adr/0001-record-architecture-decisions.md). In short:

```sh
make adr TITLE="Use X for Y"   # creates docs/adr/NNNN-use-x-for-y.md
```

Fill in the sections, set the status, and commit the record together with
the regenerated index. An accepted record is not rewritten; a new record
supersedes it.

## What the automation does

Everything runs from one script, `tool/docs.sh`, locally and in the `Docs`
workflow (`.github/workflows/docs.yml`).

| Check | Runs | Fails when |
| --- | --- | --- |
| Indexes are current (`docs`) | Every pull request and push to `main` | The table in [docs/README.md](README.md) or in [docs/adr/README.md](adr/README.md) differs from what `make docs` generates. A new document or record that is not in its index is caught here |
| Decision records are well formed (`docs`) | Same | A record's file name, number, title line, status, date or required sections are wrong, or numbering has a gap |
| Local links resolve (`docs`) | Same | A relative link in any Markdown file points to a missing file, outside the repository, or to a heading that does not exist |
| Documentation impact (`docs-impact`) | Every pull request | The pull request changes a path listed in `tool/docs-impact.rules` and none of the documents named for it |
| External links (`external-links`) | Weekly, and on request | A linked page answers 404 or 410, or does not answer. Sites that refuse automated requests are listed as unverified and do not fail the run |
| Self-test (`docs`) | Every pull request and push to `main` | The script no longer detects a set of seeded defects. A checker that passes everything is worse than none |

Markdown style is checked separately by markdownlint in the `lint` job.

### After changing documentation

```sh
make docs        # regenerate the two indexes
make docs-check  # what the docs job runs
make lint        # includes markdownlint
```

### Documentation impact rules

Some paths define the system's architecture or policy: the run scripts with
their init configurations, the session interfaces, `pins.env`, the set of
workflows, the rulesets. `tool/docs-impact.rules` lists each with the
documents that describe it. A pull request that changes such a path must
change one of those documents or add a decision record.

When a change truly needs no documentation, a maintainer applies the label
`docs-not-needed` to the pull request and the check passes. Only someone
with triage rights can apply a label, so the waiver is a maintainer's
decision and stays visible on the pull request.

To cover a new sensitive path, add a line to the rules file. The format is
described at its top.

### Weekly link check

When the scheduled run finds a dead link, a separate job opens an issue
titled "Documentation: broken external links", or comments on the open one,
with a link to the run. Fix the link, or replace the source, in a pull
request and close the issue.

### Weekly review

Once a week, outside CI, an AI assistant operated by the maintainer reads
what was merged since its previous review and compares it with the
documentation: the status tables, the component and flow tables in the
architecture overview, the status column of the threat model, the
limitations register, the platform record against `pins.env`, the CI
controls against the workflows, and the commands in the build guide. It
also looks for decisions that were taken without a record.

If it finds drift, it opens one pull request. The description lists each
edit with the commit that caused it, marks anything it could not verify,
and says that the text was machine-drafted. The pull request goes through
the same checks and the same review as any other. If it finds nothing, it
opens nothing.

It does not rewrite accepted decision records; where a decision seems to
be missing it adds a record with the status Proposed. It does not touch
code, workflows or pinned inputs, and it holds no credential stored in
this repository.

## Limits of the automation

- It shows that documentation was touched and is well formed. It cannot
  show that it is true. That remains the author's responsibility, and with
  one maintainer there is no second reader
  ([ADR-0013](adr/0013-pull-requests-only-single-maintainer.md)).
- The impact rules are a list of paths. A change that alters the
  architecture without touching a listed path is not caught.
- A pull request can modify the checking script. Changes under `tool/` are
  security-sensitive for that reason and are listed in CODEOWNERS.
- No workflow writes to the repository, drafts text or calls a language
  model. The weekly review drafts text, outside CI, and its output is only
  a proposal: treat its pull requests with the scepticism due to any
  unreviewed change.

## Permissions of the workflow

| Job | Token permissions | Notes |
| --- | --- | --- |
| `docs`, `docs-impact`, `external-links` | `contents: read` | Checkout credentials are not persisted |
| `report-broken-links` | `issues: write` | Runs only after a failed scheduled link check. Checks out nothing and runs no repository code |

The workflow uses `pull_request`, never `pull_request_target`. The label
names of a pull request reach the script through an environment variable
and are only compared, never executed.
