#!/bin/sh
#
# With authenticationRequired=true the Content Server API (method=) is open only to logged-in
# members of the grid-admin group: a logged-in user of another group gets 403.
#
# Starts smartmetd with the test configuration and authentication on (the test Redis must be
# running, see "make test"), logs in through /grid-console/api/login and calls method=.

set -u

cd "$(dirname "$0")" || exit 1

PORT="${API_GROUP_TEST_PORT:-$((20000 + $$ % 10000))}"
TMP=$(mktemp -d tmp/apigroup.XXXXXX) || exit 1
TMP="$(pwd)/$TMP"
PID=

cleanup()
{
  if [ -n "$PID" ]; then kill "$PID" 2>/dev/null; wait "$PID" 2>/dev/null; fi
  rm -rf "$TMP"
}
trap cleanup EXIT

sha1() { printf '%s' "$1" | sha1sum | cut -d' ' -f1; }

cat > "$TMP/users.csv" <<EOF
1;admin;sha1:$(sha1 admin:secret1);Administrator;grid-admin
2;viewer;sha1:$(sha1 viewer:secret2);Viewer;grid-user
EOF
cat > "$TMP/groups.csv" <<EOF
grid-admin;grid-content-view,grid-content-add,grid-content-delete,grid-content-modify
grid-user;grid-content-view
EOF

sed -e "s|authenticationRequired = false;|authenticationRequired = true;\n  usersFile = \"$TMP/users.csv\";\n  groupsFile = \"$TMP/groups.csv\";|" \
    -e "s|%(DIR)/../../ui|$(pwd)/../ui|" \
    -e 's|@include "|@include "'"$(pwd)"'/cnf/|' \
    cnf/grid-admin.conf > "$TMP/grid-admin.conf"
sed -e "s|^port = .*|port = $PORT;|" \
    -e "s|\"grid-admin.conf\"|\"$TMP/grid-admin.conf\"|" \
    -e "s|\"../../grid-admin.so\"|\"$(pwd)/../grid-admin.so\"|" \
    -e "s|\"grid/engine/grid-engine.conf\"|\"$(pwd)/cnf/grid/engine/grid-engine.conf\"|" \
    cnf/reactor.conf > "$TMP/reactor.conf"

timeout 300 smartmetd --configfile "$TMP/reactor.conf" > "$TMP/server.log" 2>&1 &
PID=$!

URL="http://127.0.0.1:$PORT"
i=0
until curl -s -o /dev/null "$URL/grid-admin"; do
  i=$((i + 1))
  if [ $i -ge 120 ] || ! kill -0 "$PID" 2>/dev/null; then
    echo "FAIL: smartmetd did not start"
    tail -20 "$TMP/server.log"
    exit 1
  fi
  sleep 1
done

# Logs in as $1 with password $2 using the cookie jar $3
login()
{
  key=$(curl -s -b "$3" -c "$3" "$URL/grid-console/api/login" | sed -e 's/.*"key" *: *"\([^"]*\)".*/\1/')
  h=$(sha1 "$1:$2")
  curl -s -o /dev/null -w '%{http_code}' -b "$3" -c "$3" -H 'X-Grid-Console: 1' \
       --data-binary "$1:$(sha1 "$h$h$h$key")" "$URL/grid-console/api/login"
}

method_status()
{
  curl -s -o /dev/null -w '%{http_code}' -b "$1" "$URL/grid-admin?method=getProducerInfoCount&sessionId=0"
}

ok=true
check()
{
  if [ "$2" = "$3" ]; then echo "$1 ... OK"; else echo "$1 ... FAIL (status $2, expected $3)"; ok=false; fi
}

check "method= without login" "$(method_status "$TMP/none")" 403
check "login as viewer" "$(login viewer secret2 "$TMP/viewer")" 200
check "method= as a logged-in user outside the grid-admin group" "$(method_status "$TMP/viewer")" 403
check "login as admin" "$(login admin secret1 "$TMP/admin")" 200
check "method= as a grid-admin group member" "$(method_status "$TMP/admin")" 200

$ok
