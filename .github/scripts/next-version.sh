#!/usr/bin/env bash
# Prints the next date-based version: yyyy.MM.dd for the first build of the
# day, then yyyy.MM.dd_1, yyyy.MM.dd_2, ... for later builds the same day.
# Every published build (edge or latest) takes a number, read from git tags.
#
# Usage: next-version.sh [yyyy.MM.dd]   (defaults to today, UTC)
# Also prints VERSION_CODE (yyyyMMdd*100 + rev) for Android when
# run with --code.
set -euo pipefail

code=false
if [[ "${1:-}" == "--code" ]]; then code=true; shift; fi
day="${1:-$(date -u +%Y.%m.%d)}"

rev=-1
while read -r tag; do
  [[ -z "$tag" ]] && continue
  if [[ "$tag" == "$day" ]]; then
    n=0
  elif [[ "$tag" =~ ^${day//./\\.}_([0-9]+)$ ]]; then
    n="${BASH_REMATCH[1]}"
  else
    continue
  fi
  (( n > rev )) && rev=$n
done < <(git tag --list "${day}" "${day}_*")

rev=$((rev + 1))
if (( rev == 0 )); then version="$day"; else version="${day}_${rev}"; fi

if $code; then
  echo "$(( 10#${day//./} * 100 + rev ))"
else
  echo "$version"
fi
