#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-only
#
# Throwaway servers for the M4 test, all bound to 127.0.0.1, where QEMU's
# user network makes them reachable to the guest as 10.0.2.2:
#
#   init <dir>            create test certificates and start an NTP server
#   rsyslog-start <dir>   rsyslog with TLS 1.3 and client-certificate check
#   rsyslog-stop <dir>
#   impostor-start <dir> <rogue|wrongname>
#                         TLS server with a certificate the endpoint must
#                         refuse: from another CA, or with another name
#   impostor-stop <dir>
#   stop <dir>            stop everything
#
# The NTP server (chronyd) binds UDP port 123 and therefore runs through
# sudo. It serves the host's clock and never adjusts it (-x).
# Certificates and keys made here are test material; never deploy them.
set -euo pipefail

cmd="${1:-}"
dir="${2:-}"
if [ -z "$cmd" ] || [ -z "$dir" ]; then
	sed -n '3,19p' "$0" >&2
	exit 2
fi
mkdir -p "$dir"
dir="$(cd "$dir" && pwd)"

SERVER_NAME=logs.test
CLIENT_NAME=endpoint-01

# stop the process recorded in a PID file, if it is still running
stop_pid() {
	local file="$1" use_sudo="${2:-}"
	[ -f "$file" ] || return 0
	local pid
	pid="$(cat "$file")"
	if [ -n "$pid" ] && $use_sudo kill -0 "$pid" 2>/dev/null; then
		$use_sudo kill "$pid" 2>/dev/null || true
		for _ in $(seq 1 50); do
			$use_sudo kill -0 "$pid" 2>/dev/null || break
			sleep 0.1
		done
	fi
	$use_sudo rm -f "$file"
}

# wait until a TCP port on 127.0.0.1 accepts connections
wait_tcp() {
	local port="$1"
	for _ in $(seq 1 100); do
		if (exec 3<>"/dev/tcp/127.0.0.1/$port") 2>/dev/null; then
			return 0
		fi
		sleep 0.1
	done
	echo "Error: nothing listens on TCP port $port" >&2
	return 1
}

# make_cert <ca-name> <cert-name> <subject-CN>: ECDSA P-256 key and a
# certificate signed by the named CA, with the CN also as DNS name
make_cert() {
	local ca="$1" name="$2" cn="$3"
	openssl ecparam -name prime256v1 -genkey -noout -out "$dir/$name.key" 2>/dev/null
	openssl req -new -key "$dir/$name.key" -subj "/CN=$cn" -out "$dir/$name.csr"
	printf 'subjectAltName=DNS:%s\n' "$cn" >"$dir/$name.ext"
	openssl x509 -req -in "$dir/$name.csr" -CA "$dir/$ca.pem" -CAkey "$dir/$ca.key" \
		-CAcreateserial -days 2 -extfile "$dir/$name.ext" -out "$dir/$name.pem" 2>/dev/null
}

make_ca() {
	local name="$1" cn="$2"
	openssl ecparam -name prime256v1 -genkey -noout -out "$dir/$name.key" 2>/dev/null
	openssl req -x509 -new -key "$dir/$name.key" -subj "/CN=$cn" -days 2 \
		-addext "basicConstraints=critical,CA:TRUE" -out "$dir/$name.pem"
}

make_certs() {
	make_ca ca "M4 test CA"
	make_ca rogue_ca "M4 rogue CA"
	make_cert ca server "$SERVER_NAME"
	make_cert ca client "$CLIENT_NAME"
	make_cert ca wrongname "other.test"
	make_cert rogue_ca rogue "$SERVER_NAME"
}

start_ntp() {
	cat >"$dir/chrony.conf" <<-CONF
		local stratum 2
		allow 127.0.0.1
		bindaddress 127.0.0.1
		port 123
		cmdport 0
		bindcmdaddress /
		pidfile $dir/chronyd.pid
	CONF
	# A private copy of the binary, for the same reason as for rsyslogd below
	cp /usr/sbin/chronyd "$dir/chronyd"
	sudo "$dir/chronyd" -x -u root -f "$dir/chrony.conf"
}

start_rsyslog() {
	# A private copy of the binary, so that the distribution's AppArmor
	# profile for /usr/sbin/rsyslogd does not confine this test instance
	cp /usr/sbin/rsyslogd "$dir/rsyslogd"
	cat >"$dir/rsyslog.conf" <<-CONF
		global(
			workDirectory="$dir"
			DefaultNetstreamDriver="gtls"
			DefaultNetstreamDriverCAFile="$dir/ca.pem"
			DefaultNetstreamDriverCertFile="$dir/server.pem"
			DefaultNetstreamDriverKeyFile="$dir/server.key"
		)
		module(load="imtcp"
			StreamDriver.Name="gtls"
			StreamDriver.Mode="1"
			StreamDriver.AuthMode="x509/name"
			PermittedPeer=["$CLIENT_NAME"]
			gnutlsPriorityString="NORMAL:-VERS-ALL:+VERS-TLS1.3")
		input(type="imtcp" address="127.0.0.1" port="6514")
		template(name="raw" type="string" string="%rawmsg%\n")
		action(type="omfile" file="$dir/received.log" template="raw")
	CONF
	"$dir/rsyslogd" -n -f "$dir/rsyslog.conf" -i "$dir/rsyslogd.pid" \
		>>"$dir/rsyslogd.out" 2>&1 &
	wait_tcp 6514
}

start_impostor() {
	local cert="$1"
	case "$cert" in rogue | wrongname) ;; *)
		echo "Error: unknown impostor" >&2; exit 2
		;;
	esac
	: >"$dir/impostor.received"
	openssl s_server -accept 127.0.0.1:6514 -tls1_3 -quiet \
		-cert "$dir/$cert.pem" -key "$dir/$cert.key" \
		>"$dir/impostor.received" 2>>"$dir/impostor.err" &
	echo $! >"$dir/impostor.pid"
	wait_tcp 6514
}

case "$cmd" in
init)
	# results of an earlier run must not be mistaken for this one's
	rm -f "$dir/received.log" "$dir/impostor.received" "$dir/rsyslogd.out"
	make_certs
	start_ntp
	;;
rsyslog-start) start_rsyslog ;;
rsyslog-stop) stop_pid "$dir/rsyslogd.pid" ;;
impostor-start) start_impostor "${3:-}" ;;
impostor-stop) stop_pid "$dir/impostor.pid" ;;
stop)
	stop_pid "$dir/rsyslogd.pid"
	stop_pid "$dir/impostor.pid"
	stop_pid "$dir/chronyd.pid" sudo
	;;
*)
	echo "Error: unknown command $cmd" >&2
	exit 2
	;;
esac
