#!/bin/sh
# CS8900A in slot 5. No slot 2 emulation and no socket adapter.
set -eu
cd "$(dirname "$0")/../.."
unset BSD65_NETLAB BSD65_CS8900
export UTHERNET=1 DISKII=0 RTC=nsc MOCKINGBOARD=0 BSD65_NATIVE=1
exec sh ./mame-run.sh
