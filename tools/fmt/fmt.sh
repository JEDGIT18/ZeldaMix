#!/usr/bin/env bash
# fmt.sh [TREE]: formats the C++ scope of TREE (default: this repository) in
# place until nothing changes any more (at most 5 rounds):
#   1. prep_comments.py  long trailing comments onto their own lines,
#                        one-line namespaces' comments above them
#   2. clang-format -i   (TREE/.clang-format)
#   3. postwrap.py       wraps protected list / table comment lines
#   4. clang-format -i   until --dry-run -Werror is clean
# All steps change whitespace and comments only (and clang-format's
# InsertBraces adds braces). clang-format 22.1.3; another one: CLANG_FORMAT.
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
CF=${CLANG_FORMAT:-"/c/Program Files (x86)/Microsoft Visual Studio/18/BuildTools/VC/Tools/Llvm/x64/bin/clang-format.exe"}
tree=$(cd "${1:-$HERE/../..}" && pwd)
[ -f "$tree/.clang-format" ] || { echo "fmt.sh: no .clang-format in $tree" >&2; exit 2; }
list=$(mktemp)
trap 'rm -f "$list"' EXIT
bash "$HERE/scope.sh" "$tree" "$list"
cd "$tree"
echo "fmt.sh: $(wc -l < "$list") files"
clang_settle() {
  for pass in 1 2 3 4 5; do
    "$CF" -i --files="$list" >/dev/null
    "$CF" --dry-run -Werror --files="$list" >/dev/null 2>&1 && return 0
  done
  echo "fmt.sh: clang-format NOT stable after 5 passes" >&2
  return 1
}
for round in 1 2 3 4 5; do
  python -I "$HERE/prep_comments.py" . "$list" | sed 's/^/  prep: /'
  clang_settle
  python -I "$HERE/postwrap.py" . "$list" | sed 's/^/  postwrap: /'
  clang_settle
  if python -I "$HERE/prep_comments.py" . "$list" --dry >/dev/null \
     && python -I "$HERE/postwrap.py" . "$list" --dry >/dev/null \
     && "$CF" --dry-run -Werror --files="$list" >/dev/null 2>&1; then
    echo "fmt.sh: stable after $round round(s)"
    exit 0
  fi
done
echo "fmt.sh: NOT stable after 5 rounds" >&2
exit 1
