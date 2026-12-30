#!/bin/sh
set -e; cd "$(dirname "$0")/../.."
[ -n "${TENBYO_REPORTS:-}" ] || exit 0
mkdir -p "$TENBYO_REPORTS"
for f in "$@"; do
  printf '<testsuite><testcase name="%s" file="%s"/></testsuite>\n' "$f" "$f" > "$TENBYO_REPORTS/$(echo "$f" | tr / -).xml"
done
