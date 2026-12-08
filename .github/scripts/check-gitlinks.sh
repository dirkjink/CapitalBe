#!/usr/bin/env bash
# Copyright (c) 2026 dirkjink
# Distributed under the terms of the MIT License.
# SPDX-License-Identifier: MIT

# Checks that every gitlink (a tree entry of mode 160000, which is all git
# stores for a submodule) has an entry with a URL in .gitmodules, and that
# every entry in .gitmodules has a gitlink. A repository cloned into the work
# tree and committed is a gitlink without an entry: git only warns ("adding
# embedded git repository"), and a clone with --recurse-submodules leaves
# its directory empty and still exits with 0 (docs/THIRD_PARTY.md, rule 1).
# Reads the index only; the submodules need not be checked out.

set -euo pipefail
cd "$(git rev-parse --show-toplevel)"

mapfile -t gitlinks < <(git ls-files --stage | awk '$1 == "160000" { sub(/^[^\t]*\t/, ""); print }')
declare -A entries=()
if [[ -f .gitmodules ]]; then
	while read -r key path; do
		name=${key#submodule.}
		entries[$path]=${name%.path}
	done < <(git config --file .gitmodules --get-regexp '^submodule\..*\.path$' || true)
fi

status=0
declare -A seen=()
for path in "${gitlinks[@]}"; do
	seen[$path]=1
	if [[ -z ${entries[$path]+set} ]]; then
		echo "error: $path is a gitlink without an entry in .gitmodules (an embedded repository?)" >&2
		status=1
	elif ! git config --file .gitmodules "submodule.${entries[$path]}.url" >/dev/null; then
		echo "error: the entry for $path in .gitmodules has no url" >&2
		status=1
	fi
done
for path in "${!entries[@]}"; do
	if [[ -z ${seen[$path]+set} ]]; then
		echo "error: .gitmodules lists $path, but the tree has no gitlink there" >&2
		status=1
	fi
done
if ((status == 0)); then
	echo "${#gitlinks[@]} gitlink(s), all listed in .gitmodules"
fi
exit "$status"
