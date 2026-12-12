# Log forwarder and time (M4)

How logs and time work on the endpoint, how to configure them, and what the
receiving side needs. Known gaps are in the
[limitations register](limitations.md), entries 15 to 25.

## Overview

| Part | Component | Origin |
| --- | --- | --- |
| Log collection, formatting, transport | `log_forwarder` | This project |
| Time | `sntp_client` | Genode |
| Network policy | `nic_router` | Genode |

Every other component's LOG session is routed to `log_forwarder` by init.
The forwarder turns each line into an RFC 5424 message and sends it over
TLS 1.3 with RFC 5425 octet-counting framing to one receiver.

`sntp_client` asks one NTP server for the time and publishes it as a
report. The forwarder reads that report and stamps messages with it plus
the time elapsed on the local timer since.

The NIC router gives the forwarder one rule (TCP to the receiver's address
and port) and the SNTP client one rule (UDP to the time server, port 123).
The two components are in separate router domains and cannot reach each
other.

## Message format

```text
<132>1 2026-12-12T18:21:07.412Z endpoint-01 m4_chatter - -
  [timeQuality tzKnown="1" isSynced="1"][meta sequenceId="812" sysUpTime="9120"]
  Warning: chatter: line 810 (warning)
```

(One line on the wire; wrapped here.)

| Field | Content |
| --- | --- |
| PRI | Facility from the configuration (default 16, `local0`); severity 3 for lines starting `Error:`, 4 for `Warning:`, otherwise 6 |
| TIMESTAMP | UTC with milliseconds, or `-` before the first time synchronisation |
| HOSTNAME | From the configuration |
| APP-NAME | The component's name as init knows it, at most 48 characters |
| `timeQuality` | `isSynced="0"` until the first SNTP answer |
| `meta sequenceId` | Counts every line the forwarder accepted, including dropped ones, so the receiver can see gaps |
| `meta sysUpTime` | Hundredths of a second since boot |
| MSG | The log line as printable ASCII |

The component name and the log text come from components that are not
trusted. Before they are stored, terminal escape sequences are removed,
every byte outside printable ASCII becomes `?`, and each line break starts
a new message with the forwarder's own header. A component can therefore
neither forge another component's messages nor inject control characters
into the receiver's log files.

## Behaviour when the receiver is unreachable

- A logging component never waits for the network. Its line goes into a
  fixed-size ring buffer and the call returns.
- When the ring is full the oldest line is overwritten and counted.
- The forwarder retries the connection at a fixed interval. It logs a
  change of the connection state once, not every failed attempt.
- After reconnecting it first sends
  `dropped N log lines (ring buffer full)` and then the buffered lines.

## Trust

- TLS 1.3 only.
- The receiver must present a certificate that chains to the one CA in the
  boot image (`ca.pem`) and that carries the configured `server_name`.
- The endpoint presents its own certificate (`client_cert.pem`,
  `client_key.pem`).
- Certificate validity periods are not checked, on purpose (limitations
  register, entry 16).

## Configuration

```text
+ start log_forwarder | caps: 300 | ram: 64M
  + provides | + service LOG
  + config
  |   hostname:    endpoint-01
  |   dst_ip:      192.0.2.10
  |   dst_port:    6514
  |   server_name: logs.example.net
  |   facility:    16
  |   retry_ms:    2000
  |   ring_lines:  1024
  |   echo:        no
```

| Attribute | Default | Meaning |
| --- | --- | --- |
| `hostname` | `-` | HOSTNAME field |
| `dst_ip` | none | IPv4 address of the receiver |
| `dst_port` | 6514 | TCP port of the receiver |
| `server_name` | none | DNS name the receiver's certificate must carry |
| `facility` | 16 | Syslog facility, 0 to 23 |
| `retry_ms` | 2000 | Pause between connection attempts |
| `ring_lines` | 1024 | Lines kept while the receiver is away, at most 1024 |
| `echo` | no | Also print every line to the forwarder's own log (serial console). For tests |

Moving to another receiver is a change to `dst_ip`, `dst_port`,
`server_name`, the three PEM files and the NIC router rule, followed by a
new image. No code changes.

The complete, working configuration, including the libc and lwIP parts and
the NIC router rules, is
[`repos/endpoint/run/m4.run`](../repos/endpoint/run/m4.run).

## What the receiving side needs

An rsyslog (8.2108 or later for TLS 1.3 through GnuTLS) with a TLS
listener that requires a client certificate. This is the configuration the
M4 test uses, with paths and names to adapt:

```text
global(
    DefaultNetstreamDriver="gtls"
    DefaultNetstreamDriverCAFile="/etc/rsyslog.d/tls/ca.pem"
    DefaultNetstreamDriverCertFile="/etc/rsyslog.d/tls/server.pem"
    DefaultNetstreamDriverKeyFile="/etc/rsyslog.d/tls/server.key"
)
module(load="imtcp"
    StreamDriver.Name="gtls"
    StreamDriver.Mode="1"
    StreamDriver.AuthMode="x509/name"
    PermittedPeer=["endpoint-01"]
    gnutlsPriorityString="NORMAL:-VERS-ALL:+VERS-TLS1.3")
input(type="imtcp" port="6514")
```

Needed from the operator before the endpoint can talk to the real servers:

1. A small CA, kept offline, that issues the rsyslog server certificate
   and one client certificate per endpoint. ECDSA P-256 works (the test
   uses it).
2. The server certificate must carry the name used as `server_name` as a
   DNS subject alternative name.
3. The address of the rsyslog server and of the NTP server.
4. Package `rsyslog-gnutls` on the rsyslog host.

## Test

`make m4` starts a throwaway rsyslog and chrony on the build machine
(`tool/m4-services.sh`; chrony needs sudo for UDP port 123), boots the
scenario in QEMU and checks four phases:

| Phase | Host side | Pass criteria |
| --- | --- | --- |
| A | rsyslog up | Lines from every forwarded component arrive. Time is synchronised. Probes from the forwarder's network domain to another port, another address and to NTP are dropped by the router |
| B | rsyslog stopped | Components keep logging; the ring overflows |
| C | Impostor with a certificate from another CA, then one from the right CA for another name | Both refused, with the reason logged; neither receives a byte of log data |
| D | rsyslog back | Reconnect, drop report, later lines arrive; a gap in the line numbers shows what was dropped; the newest timestamp is within 30 s of the host clock |

The receiver's file is also checked line by line: every line must start
with the endpoint's own header and contain no control character, and the
forged syslog line a test component tries to inject must arrive as plain
message text.

`make test` runs the host-side unit tests of the formatting, sanitising,
ring buffer and calendar code with the address and undefined-behaviour
sanitisers.
