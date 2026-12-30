#!/bin/sh
# Private working disk. Do not mix the socket relay and Ethernet profiles.
set -eu
cd "$(dirname "$0")/../.."
unset BSD65_NETLAB
export BSD65_CS8900=1 UTHERNET=1 DISKII=0 RTC=nsc MOCKINGBOARD=0
exec sh ./mame-run.sh
