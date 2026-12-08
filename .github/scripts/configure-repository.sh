#!/usr/bin/env bash
# Copyright (c) 2026 dirkjink
# Distributed under the terms of the MIT License.
# SPDX-License-Identifier: MIT
#
# Applies the repository settings this project relies on, through the
# GitHub API (gh, logged in with admin rights on the repository). Safe to
# run again: every step sets the state, none adds to it.
#
#   - merging: auto-merge allowed, head branches deleted after the merge;
#   - description and homepage: from vcpkg.json and the Pages URL;
#   - Actions: the default token reads only, and cannot approve PRs;
#   - private vulnerability reporting (SECURITY.md sends reports there);
#   - "newgui", the default branch: branch protection and the ruleset
#     "protect-newgui", with the
#     check "Build" required from GitHub Actions (app 15368), no force push,
#     no deletion, review conversations resolved. Scorecard reads the
#     ruleset, which the default token can see (.github/workflows/scorecard.yml);
#   - GitHub Pages from the Docs workflow, deployable from "newgui" only.
#
# Taken from the template cmake-canonical, for the default branch newgui.
#
# Usage: .github/scripts/configure-repository.sh [<owner>/<repo>]
#        (default: the repository of the current checkout)

set -euo pipefail

repo="${1:-$(gh repo view --json nameWithOwner --jq .nameWithOwner)}"
owner="${repo%%/*}"
name="${repo#*/}"
branch=newgui
api() { gh api -H "Accept: application/vnd.github+json" "$@"; }
echo "configuring $repo"

description=$(jq -r '.description // empty' vcpkg.json)
pages_url="https://${owner,,}.github.io/${name}/"
api -X PATCH "repos/$repo" \
  -F allow_auto_merge=true -F delete_branch_on_merge=true \
  -f description="$description" -f homepage="$pages_url" >/dev/null
echo "  merging, description, homepage: done"

api -X PUT "repos/$repo/actions/permissions/workflow" \
  -f default_workflow_permissions=read -F can_approve_pull_request_reviews=false
echo "  Actions token: read-only"

api -X PUT "repos/$repo/private-vulnerability-reporting" >/dev/null
echo "  private vulnerability reporting: enabled"

api -X PUT "repos/$repo/branches/$branch/protection" --input - >/dev/null <<'JSON'
{
  "required_status_checks": {
    "strict": false,
    "checks": [{ "context": "Build", "app_id": 15368 }]
  },
  "enforce_admins": false,
  "required_pull_request_reviews": null,
  "restrictions": null,
  "allow_force_pushes": false,
  "allow_deletions": false,
  "required_conversation_resolution": true
}
JSON
echo "  branch protection of $branch: done"

ruleset='{
  "name": "protect-'"$branch"'",
  "target": "branch",
  "enforcement": "active",
  "bypass_actors": [{ "actor_id": 5, "actor_type": "RepositoryRole", "bypass_mode": "always" }],
  "conditions": { "ref_name": { "include": ["~DEFAULT_BRANCH"], "exclude": [] } },
  "rules": [
    { "type": "deletion" },
    { "type": "non_fast_forward" },
    { "type": "required_status_checks",
      "parameters": {
        "strict_required_status_checks_policy": false,
        "do_not_enforce_on_create": false,
        "required_status_checks": [{ "context": "Build", "integration_id": 15368 }] } },
    { "type": "pull_request",
      "parameters": {
        "required_approving_review_count": 0,
        "dismiss_stale_reviews_on_push": false,
        "require_code_owner_review": false,
        "require_last_push_approval": false,
        "required_review_thread_resolution": true,
        "allowed_merge_methods": ["merge", "squash", "rebase"] } }
  ]
}'
ruleset_id=$(api "repos/$repo/rulesets" --jq '.[] | select(.name == "protect-'"$branch"'") | .id')
if [ -n "$ruleset_id" ]; then
  api -X PUT "repos/$repo/rulesets/$ruleset_id" --input - <<<"$ruleset" >/dev/null
else
  api -X POST "repos/$repo/rulesets" --input - <<<"$ruleset" >/dev/null
fi
echo "  ruleset protect-$branch: done"

if api "repos/$repo/pages" >/dev/null 2>&1; then
  api -X PUT "repos/$repo/pages" -f build_type=workflow
else
  api -X POST "repos/$repo/pages" -f build_type=workflow >/dev/null
fi
api -X PUT "repos/$repo/environments/github-pages" --input - >/dev/null <<'JSON'
{ "deployment_branch_policy": { "protected_branches": false, "custom_branch_policies": true } }
JSON
if ! api "repos/$repo/environments/github-pages/deployment-branch-policies" \
     --jq '.branch_policies[].name' | grep -qx "$branch"; then
  api -X POST "repos/$repo/environments/github-pages/deployment-branch-policies" \
    -f name="$branch" -f type=branch >/dev/null
fi
echo "  GitHub Pages from the Docs workflow, deployed from $branch only: done ($pages_url)"
