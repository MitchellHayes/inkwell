#!/bin/sh
# dashboard-fetch adds the rows of linux/dashboard-lines.sh, and only those
# it understands. The empty dashboard.conf asks for nothing from the network.
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
W=$(mktemp -d)
trap 'rm -rf "$W"' EXIT HUP INT TERM
fail() { echo "FAIL: $*"; cat "$W/cache"; exit 1; }
export DASHBOARD_CONF="$W/conf" DASHBOARD_CACHE="$W/cache" DASHBOARD_LOCK="$W/lock" DASHBOARD_LINES="$W/lines.sh"
: > "$W/conf"
fetch() { python3 "$ROOT/src/rootfs/usr/local/bin/dashboard-fetch"; }
tab=$(printf '\t')

# No script: no section and no error.
fetch
! grep -q "^srvtitle\|^line\|^error" "$W/cache" || fail "rows without a script"

# Title and lines are kept; a button (it would need a server), a short line
# and other output are not.
cat > "$W/lines.sh" <<'EOF'
printf 'srvtitle\tAI usage\n'
printf 'line\tCodex week\t84%% left\n'
printf 'button\tlock\tLock\n'
printf 'line\tno value\n'
echo hello
printf 'line\tTo do\t2 open\n'
EOF
fetch
[ "$(grep -c "^srvtitle${tab}AI usage$" "$W/cache")" = 1 ] || fail "title"
[ "$(grep -c "^line" "$W/cache")" = 2 ] || fail "line count"
grep -q "^line${tab}Codex week${tab}84% left$" "$W/cache" || fail "first line"
[ "$(grep "^line" "$W/cache" | tail -1)" = "line${tab}To do${tab}2 open" ] || fail "order"
! grep -q "^button\|hello" "$W/cache" || fail "kept a row it should drop"

# A failing script shows its last stderr line and adds none of its rows.
printf 'printf "line\\tA\\tB\\n"; echo first >&2; echo "no token" >&2; exit 3\n' > "$W/lines.sh"
fetch
grep -q "^error${tab}Lines${tab}no token$" "$W/cache" || fail "error row"
! grep -q "^line" "$W/cache" || fail "rows from a failed run"
echo "dashboard: ok"
