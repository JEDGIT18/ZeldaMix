#!/usr/bin/env bash
# fmtcheck.sh [TREE]: exit 0 when every file in the C++ scope of TREE
# (default: this repository) is formatted: clang-format --dry-run -Werror is
# clean and prep_comments.py and postwrap.py have nothing to do. Otherwise
# prints what is not and exits 1. Changes nothing. clang-format 22.1.3;
# another one: CLANG_FORMAT.
set -uo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
CF=${CLANG_FORMAT:-"/c/Program Files (x86)/Microsoft Visual Studio/18/BuildTools/VC/Tools/Llvm/x64/bin/clang-format.exe"}
tree=$(cd "${1:-$HERE/../..}" && pwd)
list=$(mktemp)
trap 'rm -f "$list" "$list.err"' EXIT
bash "$HERE/scope.sh" "$tree" "$list" || exit 2
cd "$tree"
rc=0
if ! "$CF" --dry-run -Werror --ferror-limit=1 --files="$list" >/dev/null 2>"$list.err"; then
  echo "fmtcheck: clang-format would change:"
  grep -oE '^[^:]+\.(cpp|hpp|inc|cc|h):[0-9]+' "$list.err" | cut -d: -f1 | sort -u | sed 's/^/  /'
  rc=1
fi
if ! python -I "$HERE/prep_comments.py" . "$list" --dry >/dev/null; then
  echo "fmtcheck: prep_comments.py would move comments (run tools/fmt/fmt.sh)"
  rc=1
fi
if ! python -I "$HERE/postwrap.py" . "$list" --dry >/dev/null; then
  echo "fmtcheck: postwrap.py would wrap comment lines (run tools/fmt/fmt.sh)"
  rc=1
fi
[ $rc -eq 0 ] && echo "fmtcheck: clean ($(wc -l < "$list") files)"
exit $rc
