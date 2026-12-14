# Operations

No Postern endpoint is deployed. Time and log forwarding run in an
emulator against test servers; the console bridge is not built, and no
image has run on hardware. This document therefore has two
parts: the maintenance that the repository needs today, which is real and
recurring, and the operating model for the first deployment, which is a
plan and is marked as such.

## Maintaining the repository

| Task | When | How |
| --- | --- | --- |
| Review Dependabot pull requests (actions, lint-tool lock files) | Weekly, as they arrive | They pass the same checks as any change. Read what changed upstream before merging; a green check is not a review |
| Read the results of the scheduled security scans | Weekly, after the Monday run | [CI controls](ci.md) |
| Fix or record broken external links | When the weekly link check opens its issue | [Documentation guide](documentation.md) |
| Review the Genode pin | At each Genode release: February, May, August, November | "Moving the Genode pin" below |
| Move the OpenSSL pin | At each OpenSSL 3.5 patch release, and at once when the dependency audit reports a critical or high finding against the pinned version | [Build guide](build.md#changing-pinned-inputs). The project maintains this port itself ([ADR-0017](adr/0017-own-port-of-openssl-3-5-for-tls.md)) |
| Review the limitations register | At each Genode release, and at each milestone | Every entry has a "revisit when". Remove what no longer holds; add what was learnt |
| Review the exception register | Monthly, and before any release | [CI controls](ci.md), "Exception register". Expired entries are removed or renewed in a pull request |
| Update the pinned lint and scan binaries | Quarterly, and on a security advisory for one of them | `tool/ci/tools.env`: version and checksum together, checksum from the upstream release page |
| Review repository access, tokens, deploy keys and apps | Quarterly | [Repository settings](repo-settings.md), section 6 |
| Review the threat model | At each milestone, each Genode release and each decision record that moves a trust boundary | [Threat model](security/threat-model.md) |
| Update the target's firmware | When Lenovo publishes a release, once hardware exists | [Hardware guide](hardware.md) |

### Moving the Genode pin

The procedure is in the [build guide](build.md#changing-pinned-inputs).
Operationally:

- Genode releases quarterly. The pin is expected to move within the quarter
  unless a reason not to is recorded in the limitations register.
- Between releases, upstream security fixes do not reach Postern
  (limitations register, entry 8). No vulnerability feed covers Genode's
  components, so the maintainer reads the release notes and the upstream
  issue tracker at each review.
- The third-party ports carry their own histories. At each review, check
  the pinned versions of the Linux driver sources, lwIP and the C library
  against their upstream advisories. OpenSSL has its own row in the table
  above.

### Handling a vulnerability report

The policy, scope and response times are in [SECURITY.md](../SECURITY.md).
In practice:

1. Acknowledge within seven days through GitHub's private advisory.
2. Reproduce. Decide whether the flaw is in own code or composition (fix
   here) or upstream (report upstream, and decide whether to move the pin
   or mitigate by configuration).
3. Prepare the fix privately. GitHub's temporary private fork for an
   advisory does not run Actions, so run `make lint m1 m3 analyze` locally
   before merging.
4. Merge, confirm that the checks pass on `main`, and publish the advisory
   together with the corrected `main`.
5. Add a regression test where the flaw is testable, and an entry in the
   limitations register where it is not fully closed.

### Handling an exposed credential

Revoke and rotate first; clean the history second. See
[SECURITY.md](../SECURITY.md), "Handling exposed credentials". Today the
repository defines no secrets and CI uses none.

## Operating an endpoint (planned)

Everything below is the intended model. It will change as milestones M2
and M5 are built and as M4 is run against the operator's servers, and each
procedure will be replaced by a tested one.

### What the operator must provide

| Item | Needed for | State |
| --- | --- | --- |
| Address of the internal NTP server | Time (M4) | To be supplied |
| Address of the rsyslog receiver, with a TLS listener on TCP 6514 and a server certificate | Logs (M4) | To be set up |
| A small certificate authority that issues the receiver's certificate and one client certificate per endpoint | Logs (M4), console bridge (M5) | To be set up |
| A static IP address, netmask and gateway for each endpoint | Network | To be supplied |
| One supported USB-serial chipset to standardise on | Console server (M5) | To be chosen |

The rsyslog listener configuration that the M4 test runs against, and
what the certificates must contain, are in the
[log forwarder document](log-forwarder.md#what-the-receiving-side-needs).
It has been exercised with a test rsyslog on the build host only.

### Building an image for a device

An image is specific to one device: it holds that device's addresses and,
from M4, its client certificate and key
([ADR-0007](adr/0007-static-single-purpose-images.md)). The repository
holds no secrets, so per-device values must enter the build from outside
it. How they do, and how the resulting image is protected, is an open
design item ([threat model](security/threat-model.md), open item 4).

Until that is designed, treat any image that contains a private key as a
secret: build it on a trusted machine, do not upload it as a CI artefact,
and track which boot medium holds it.

### Installing and starting

Planned for M2: write the image to a USB stick, boot the prepared machine
from it under UEFI, and confirm the pass line on the serial console. The
machine preparation is in the [hardware guide](hardware.md).

### Monitoring

The endpoint has no local management interface and keeps no local log.
What can be observed from outside:

| Signal | Where | Meaning |
| --- | --- | --- |
| Log lines from the components routed to the forwarder | rsyslog receiver | Normal operation. The kernel, init, the timer, the time report store and the NIC router do not log through the forwarder ([limitations](limitations.md), entry 20) |
| A dropped-line count after a gap | rsyslog receiver | The endpoint could not reach the receiver and discarded its oldest lines |
| Lines flagged as unsynchronised time | rsyslog receiver | The endpoint has not had an answer from the NTP server since it started |
| Silence | rsyslog receiver | Endpoint down, network path broken, or log forwarding failed. Alert on it at the receiver: the endpoint cannot report its own absence |
| NIC router drop messages | Kernel serial console only | Something inside the endpoint tried to reach a destination outside its policy. In a correct image this does not happen. The router does not log through the forwarder, so today this signal cannot be seen remotely, and a release image without kernel output would lose it |

### Updating

An update replaces the whole image; there is nothing to patch in place.
Signed images with rollback protection are planned. Until they exist, an
update is a new boot medium written and installed by hand, and nothing
stops an older image from being started.

### Responding to a suspected compromise

1. Disconnect the endpoint from the network and from the attached
   equipment.
2. Revoke its client certificate at the certificate authority.
3. Keep the boot medium for examination; do not reuse it.
4. Restarting clears run-time state, because nothing persists. It does not
   answer how the compromise happened. Review the receiver's logs for the
   period.
5. Treat the consoles of the attached equipment as exposed for the period,
   and rotate their credentials.
6. Rebuild from a reviewed commit with a new certificate, on a new medium.

### Decommissioning

Revoke the endpoint's certificate, erase the boot medium and the SSD, clear
the TPM, and reset the firmware to defaults, including the supervisor
password and any enrolled Secure Boot keys.
