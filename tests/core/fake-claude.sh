#!/bin/sh
# platform: host-agnostic
case "$1" in
sleep) sleep 30 ;;
echo-stdin) dd bs=1 count=7 2>/dev/null > "$FAKE_OUT" ;;
pwd) pwd > "$FAKE_OUT" ;;
exit3) exit 3 ;;
esac
