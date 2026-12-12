# Repository settings

Settings for running this repository in public, as a checklist with exact
values. Paths are GitHub web UI paths under the repository's **Settings**
unless stated. Commands use the GitHub CLI and take the repository from the
current checkout, so they survive a rename.

## What the plan changes

The account is on GitHub Pro and the repository is public. For a public
repository Pro unlocks nothing that Free lacked, so no workflow, scan or
check depends on it. It matters only if the repository is made private
again:

| Feature | Public, any plan | Private on Pro | Private on Free |
| --- | --- | --- | --- |
| Rulesets, protected branches, code owners, required reviewers | Yes | Yes | No |
| Environments with secrets and deployment branch rules | Yes | Yes | No |
| Environment required reviewers and wait timers | Yes | No | No |
| Pages, wikis | Yes | Yes | No |
| Actions minutes on standard runners | Unmetered | 3,000 a month | 2,000 a month |
| CodeQL code scanning, dependency review | Yes | No, needs GitHub Code Security | No |
| Secret scanning, push protection | Yes | No, needs GitHub Secret Protection | No |
| Private vulnerability reporting | Yes | No | No |
| Artifact attestations | Yes | No, needs Enterprise Cloud | No |

GitHub Code Security and Secret Protection are separate paid products and
are not part of Pro. The CodeQL, Scorecard and dependency review jobs
therefore stay conditional on the repository being public and skip
themselves otherwise.

Pro does not change the single-maintainer limits either: GitHub does not let
an author approve their own pull request, so required approvals stay at 0
and code owner review stays off (residual risk R1 in [ci.md](ci.md)).

## 1. General

| Setting | Value | Reason |
| --- | --- | --- |
| Default branch | `main` | |
| Features: Wikis | Off | Unreviewed content outside pull requests |
| Features: Issues | On | Public defect tracking |
| Features: Discussions | Off | Enable only when there is capacity to moderate |
| Features: Projects | Off | Unused |
| Pull requests: Allow merge commits | On | Keeps the reviewed commits intact for audit |
| Pull requests: Allow squash merging | On | For Dependabot and single-purpose changes |
| Pull requests: Allow rebase merging | Off | Rewrites commits, which drops their signatures |
| Always suggest updating pull request branches | On | Required checks run against current `main` |
| Allow auto-merge | Off | Every merge is a deliberate act while there is no second reviewer |
| Automatically delete head branches | On | |
| Releases: Enable release immutability | On | Published release assets and tags cannot be altered |
| Require contributors to sign off on web-based commits | On | |

```sh
gh api -X PATCH "repos/{owner}/{repo}" \
  -F has_wiki=false -F has_projects=false -F has_discussions=false \
  -F allow_merge_commit=true -F allow_squash_merge=true \
  -F allow_rebase_merge=false -F allow_auto_merge=false \
  -F allow_update_branch=true -F delete_branch_on_merge=true \
  -F web_commit_signoff_required=true
```

## 2. Rules: Rulesets

Two rulesets are kept as code in `.github/rulesets/`. Create them once:

```sh
gh api -X POST "repos/{owner}/{repo}/rulesets" --input .github/rulesets/main.json
gh api -X POST "repos/{owner}/{repo}/rulesets" --input .github/rulesets/release-tags.json
```

`main` ruleset, target: default branch, enforcement: active, bypass list:
empty (administrators included).

| Rule | Value |
| --- | --- |
| Restrict deletions | On |
| Block force pushes | On |
| Require a pull request before merging | On |
| Required approvals | 0. GitHub does not let an author approve their own pull request, so 1 would block every merge. Raise to 1 when a second maintainer exists |
| Dismiss stale approvals on new commits | On |
| Require review from Code Owners | Off until a second maintainer exists, for the same reason |
| Require conversation resolution | On |
| Allowed merge methods | Merge, squash |
| Require status checks to pass | On: `build-and-test`, `lint`, `secrets`, `sbom-audit`, `pins`, `Analyze (c-cpp)`, `Analyze (actions)`, `docs`, `docs-impact`, `coverage`, `fuzz` |
| Require branches to be up to date | On |
| Require signed commits | Recommended. Turn on once every contributor and automation signs commits; unsigned commits in a pull request would otherwise block a merge commit |

Add each new required check to `.github/rulesets/main.json` in the pull
request that introduces the job, then update the live ruleset with
`gh api -X PUT "repos/{owner}/{repo}/rulesets/<id>" --input .github/rulesets/main.json`.

`release-tags` ruleset, target: tags matching `v*`: restrict deletions, block
force pushes, restrict updates. A release tag is created once and never moved.

## 3. Actions: General

| Setting | Value |
| --- | --- |
| Actions permissions | Allow *owner*, and select non-*owner*, actions and reusable workflows |
| Allow actions created by GitHub | On |
| Allow Marketplace actions by verified creators | Off |
| Allow specified actions | `ossf/scorecard-action@*`. Nothing else |
| Require actions to be pinned to a full-length commit SHA | On |
| Artifact and log retention | 90 days |
| Fork pull request workflows from outside collaborators | Require approval for all external contributors |
| Workflow permissions | Read repository contents and packages permissions |
| Allow GitHub Actions to create and approve pull requests | Off |

## 4. Advanced Security (Settings: Advanced Security)

| Setting | Value |
| --- | --- |
| Private vulnerability reporting | On |
| Dependency graph | On |
| Dependabot alerts | On |
| Dependabot security updates | On |
| Grouped security updates | On |
| Dependabot version updates | On (configured by `.github/dependabot.yml`) |
| Code scanning: CodeQL | Advanced setup, through the workflow in this repository. Do not also enable default setup |
| Code scanning: protection rules | Block on security severity High or higher, and on errors |
| Secret Protection: secret scanning | On |
| Secret Protection: push protection | On |
| Secret scanning: validity checks, non-provider patterns | On where offered |

Account level (profile **Settings: Code security**): enable push protection
for yourself, so that pushes to any repository are checked.

## 5. Environments

None until a release workflow exists. Then create `release` with:
deployment branches and tags restricted to `v*` tags, required reviewer set
to the maintainer with "Prevent self-review" off (single maintainer), and no
long-lived secrets. Signing uses short-lived OIDC identities.

## 6. Other

| Area | Setting | Value |
| --- | --- | --- |
| Collaborators | Access | Maintainer only. Grant others the lowest role that works |
| Deploy keys, webhooks, GitHub Apps | Installed | None beyond those in use. Review quarterly |
| Pages | | Off |
| Account | Two-factor authentication | On, with a passkey or hardware security key. No SMS |
| Account | Commit signing | SSH or GPG signing key registered; vigilant mode on |
| Account | Personal access tokens | Fine-grained, repository-scoped, with expiry. No classic tokens |

## Before switching to public

1. Confirm `make lint` passes on `main`: the secret scan covers the full
   history.
2. Read the commit history and every issue and pull request once. All of it
   becomes public, including author names and email addresses in commits.
3. Switch visibility, then apply sections 2 and 4 immediately.
