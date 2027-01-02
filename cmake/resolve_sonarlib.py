#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Single source of truth for resolving and checking out sonarlib across local dev, CI, and releases.

Resolution precedence:
  1. Explicit ref override (--ref / SONARLIB_REF) or PR body Depends-on:/sonarlib: reference.
  2. Immutable release lockfile (sonarlib.lock, present only on release tags v*).
  3. Branch-paired default: staging -> sonarlib/staging, master/other -> sonarlib/master.

Always resolves to a concrete 40-char commit SHA so CMake FetchContent and CI caches never go stale.
"""

import argparse
import base64
import json
import os
import re
import shutil
import subprocess
import sys
import urllib.error
import urllib.request
from pathlib import Path

DEFAULT_REPO = "https://github.com/team-osp/sonarlib.git"
DEFAULT_SLUG = "team-osp/sonarlib"
SHA_RE = re.compile(r"^[0-9a-f]{40}$")
SEMVER_RE = re.compile(r"^v(\d+)\.(\d+)\.(\d+)(?:-([0-9A-Za-z.-]+))?$")
HTML_COMMENT_RE = re.compile(r"<!--.*?-->", re.DOTALL)


def die(msg: str) -> None:
    print(f"resolve_sonarlib: ERROR: {msg}", file=sys.stderr)
    sys.exit(1)


def repo_url_from_slug(slug: str) -> str:
    slug = slug.strip().removesuffix(".git").strip("/")
    return f"https://github.com/{slug}.git"


def slug_from_repo_url(url: str) -> str:
    m = re.search(r"github\.com[:/]([A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+?)(?:\.git)?/?$", url.strip())
    return m.group(1) if m else DEFAULT_SLUG


def git_auth_args(repo_url: str, token: str) -> list[str]:
    """Attach HTTP auth via transient git config header without writing credentials to disk."""
    if not token or not repo_url.startswith("https://github.com/"):
        return []
    raw = f"x-access-token:{token}".encode("utf-8")
    b64 = base64.b64encode(raw).decode("ascii")
    return ["-c", f"http.https://github.com/.extraheader=AUTHORIZATION: basic {b64}"]


def run_git(args: list[str], cwd: Path | None = None, repo_url: str = "", token: str = "",
            timeout: int = 60, check: bool = True) -> subprocess.CompletedProcess:
    cmd = ["git", *git_auth_args(repo_url, token), *args]
    res = subprocess.run(cmd, cwd=str(cwd) if cwd else None, capture_output=True, text=True, timeout=timeout)
    if check and res.returncode != 0:
        err = res.stderr.strip() or res.stdout.strip()
        raise RuntimeError(f"git {' '.join(args)} failed: {err}")
    return res


def ls_remote(repo_url: str, patterns: list[str], token: str = "") -> list[tuple[str, str]]:
    res = run_git(["ls-remote", repo_url, *patterns], repo_url=repo_url, token=token, timeout=30)
    rows = []
    for line in res.stdout.splitlines():
        parts = line.split()
        if len(parts) >= 2 and SHA_RE.fullmatch(parts[0]):
            rows.append((parts[0], parts[1]))
    return rows


def parse_lockfile(lock_path: Path) -> dict[str, str]:
    data: dict[str, str] = {}
    for raw_line in lock_path.read_text(encoding="utf-8").splitlines():
        line = raw_line.strip()
        if not line or line.startswith("#"):
            continue
        if "=" not in line:
            die(f"malformed line in {lock_path}: {line!r}")
        k, v = line.split("=", 1)
        data[k.strip()] = v.strip()
    repo = data.get("SONARLIB_GIT_REPOSITORY", "")
    commit = data.get("SONARLIB_COMMIT", "")
    if not repo:
        die(f"{lock_path}: SONARLIB_GIT_REPOSITORY is missing")
    if not SHA_RE.fullmatch(commit):
        die(f"{lock_path}: SONARLIB_COMMIT must be a 40-char lowercase hex SHA (got {commit!r})")
    return data


def extract_pr_override(body: str) -> str:
    """Extract a sonarlib: or Depends-on: override from a PR description, ignoring HTML comments."""
    cleaned = HTML_COMMENT_RE.sub("", body or "")
    patterns = [
        # https://github.com/team-osp/sonarlib/pull/42
        (re.compile(r"(?im)^\s*(?:depends-on\s*:\s*)?(?:sonarlib\s*:\s*)?`?https?://github\.com/([A-Za-z0-9_.-]+/sonarlib)/pull/(\d+)/?`?(?:\s|$)"),
         lambda m: f"{m.group(1)}#{m.group(2)}"),
        # https://github.com/team-osp/sonarlib/tree/<ref> or /commit/<sha>
        (re.compile(r"(?im)^\s*(?:depends-on\s*:\s*)?(?:sonarlib\s*:\s*)?`?https?://github\.com/([A-Za-z0-9_.-]+/sonarlib)/(?:tree|commit)/([^\s,;`]+)`?"),
         lambda m: f"{m.group(1)}@{m.group(2).rstrip('/')}"),
        # team-osp/sonarlib#42
        (re.compile(r"(?im)^\s*(?:depends-on\s*:\s*)?(?:sonarlib\s*:\s*)?`?([A-Za-z0-9_.-]+/sonarlib)#(\d+)`?\b"),
         lambda m: f"{m.group(1)}#{m.group(2)}"),
        # alice/sonarlib@feat-branch
        (re.compile(r"(?im)^\s*(?:depends-on\s*:\s*)?(?:sonarlib\s*:\s*)?`?([A-Za-z0-9_.-]+/sonarlib)@([^\s,;`]+)`?"),
         lambda m: f"{m.group(1)}@{m.group(2)}"),
        # sonarlib: #42 / sonarlib#42 / Depends-on: sonarlib#42
        (re.compile(r"(?im)^\s*(?:depends-on\s*:\s*)?sonarlib(?:\s*:\s*|\s*)`?#(\d+)`?\b"),
         lambda m: f"{DEFAULT_SLUG}#{m.group(1)}"),
        # sonarlib: staging / sonarlib@staging / Depends-on: sonarlib: staging
        (re.compile(r"(?im)^\s*(?:depends-on\s*:\s*)?sonarlib\s*[:@]\s*`?([^\s,;`]+)`?"),
         lambda m: m.group(1)),
    ]
    for regex, fmt in patterns:
        for m in regex.finditer(cleaned):
            val = fmt(m).strip().strip("`")
            if val.lower() not in {"none", "n/a", "-", "null", "default"}:
                return val
    return ""


def parse_spec(spec: str, default_repo: str) -> tuple[str, str, str]:
    """Parse a ref spec into (repo_url, git_ref_or_name, pr_number)."""
    spec = spec.strip().strip("`")
    m = re.fullmatch(r"https?://github\.com/([A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+)/pull/(\d+)/?", spec)
    if m:
        return repo_url_from_slug(m.group(1)), f"refs/pull/{m.group(2)}/head", m.group(2)
    m = re.fullmatch(r"https?://github\.com/([A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+)/(?:tree|commit)/(.+?)/?", spec)
    if m:
        return repo_url_from_slug(m.group(1)), m.group(2).strip(), ""
    m = re.fullmatch(r"([A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+)#(\d+)", spec)
    if m:
        return repo_url_from_slug(m.group(1)), f"refs/pull/{m.group(2)}/head", m.group(2)
    m = re.fullmatch(r"#(\d+)", spec)
    if m:
        return default_repo, f"refs/pull/{m.group(1)}/head", m.group(1)
    m = re.fullmatch(r"([A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+)@(.+)", spec)
    if m:
        return repo_url_from_slug(m.group(1)), m.group(2).strip(), ""
    return default_repo, spec, ""


def detect_paired_branch(port_dir: Path, explicit_branch: str) -> str:
    """Determine whether the port checkout tracks sonarlib's staging or master branch."""
    if explicit_branch:
        b = explicit_branch.removeprefix("refs/heads/").strip()
        return "staging" if b == "staging" else "master"

    def git_out(args: list[str]) -> str:
        res = run_git(["-C", str(port_dir), *args], check=False)
        return res.stdout.strip() if res.returncode == 0 else ""

    head_branch = git_out(["rev-parse", "--abbrev-ref", "HEAD"])
    if head_branch == "staging":
        return "staging"
    if head_branch in {"master", "main"}:
        return "master"

    upstream = git_out(["rev-parse", "--abbrev-ref", "--symbolic-full-name", "@{u}"])
    if upstream.endswith("/staging"):
        return "staging"
    if upstream.endswith("/master") or upstream.endswith("/main"):
        return "master"

    # Local feature branch or detached HEAD: if staging exists and differs from master,
    # check whether HEAD descends from staging.
    for staging_ref, master_ref in (("origin/staging", "origin/master"), ("staging", "master")):
        s_sha = git_out(["rev-parse", "--verify", staging_ref])
        m_sha = git_out(["rev-parse", "--verify", master_ref])
        if s_sha and m_sha and s_sha != m_sha:
            is_staging_anc = run_git(
                ["-C", str(port_dir), "merge-base", "--is-ancestor", s_sha, "HEAD"], check=False
            ).returncode == 0
            is_master_ahead = run_git(
                ["-C", str(port_dir), "merge-base", "--is-ancestor", m_sha, s_sha], check=False
            ).returncode != 0
            if is_staging_anc and not is_master_ahead:
                return "staging"
            return "master"

    return "master"


def resolve_ref_to_sha(repo_url: str, ref: str, token: str = "") -> tuple[str, str]:
    """Resolve a branch, tag, PR ref, or commit SHA on repo_url to (canonical_ref, 40-char sha)."""
    if SHA_RE.fullmatch(ref):
        return ref, ref

    if ref.startswith("refs/"):
        rows = ls_remote(repo_url, [ref, f"{ref}^{{}}"], token=token)
        # Prefer peeled commit SHA for annotated tags.
        peeled = [sha for sha, name in rows if name == f"{ref}^{{}}"]
        exact = [sha for sha, name in rows if name == ref]
        if peeled:
            return ref, peeled[0]
        if exact:
            return ref, exact[0]
        die(f"ref {ref!r} not found in {repo_url}")

    # Ambiguous short name: check heads and tags (peeled first).
    patterns = [f"refs/heads/{ref}", f"refs/tags/{ref}", f"refs/tags/{ref}^{{}}"]
    rows = ls_remote(repo_url, patterns, token=token)
    by_name = {name: sha for sha, name in rows}
    if f"refs/heads/{ref}" in by_name:
        return f"refs/heads/{ref}", by_name[f"refs/heads/{ref}"]
    if f"refs/tags/{ref}^{{}}" in by_name:
        return f"refs/tags/{ref}", by_name[f"refs/tags/{ref}^{{}}"]
    if f"refs/tags/{ref}" in by_name:
        return f"refs/tags/{ref}", by_name[f"refs/tags/{ref}"]

    if re.fullmatch(r"[0-9a-fA-F]{7,39}", ref):
        die(f"could not resolve ref {ref!r} in {repo_url} (short commit SHAs are not supported; use the full 40-char SHA, a branch, tag, or #PR)")
    die(f"could not resolve ref {ref!r} in {repo_url}")
    raise AssertionError("unreachable")


def find_tag_for_sha(repo_url: str, sha: str, token: str = "") -> str:
    """Return the highest semver v* tag pointing to sha, if any (best-effort provenance)."""
    try:
        rows = ls_remote(repo_url, ["refs/tags/v*"], token=token)
    except Exception:
        return ""
    peeled_map: dict[str, str] = {}
    direct_map: dict[str, str] = {}
    for obj_sha, name in rows:
        if name.endswith("^{}"):
            peeled_map[name[len("refs/tags/"):-3]] = obj_sha
        elif name.startswith("refs/tags/"):
            direct_map[name[len("refs/tags/"):]] = obj_sha
    matches = []
    for tag, obj_sha in direct_map.items():
        commit_sha = peeled_map.get(tag, obj_sha)
        if commit_sha == sha:
            m = SEMVER_RE.match(tag)
            key = (int(m.group(1)), int(m.group(2)), int(m.group(3)), 0 if m.group(4) else 1, m.group(4) or "") if m else (-1, -1, -1, 0, tag)
            matches.append((key, tag))
    if not matches:
        return ""
    matches.sort(key=lambda item: item[0])
    return matches[-1][1]


def check_pr_merged(repo_slug: str, pr_number: str, token: str = "") -> str:
    """Best-effort check whether a GitHub PR is merged: returns 'true', 'false', or 'unknown'."""
    if not pr_number:
        return ""
    url = f"https://api.github.com/repos/{repo_slug}/pulls/{pr_number}"
    req = urllib.request.Request(url, headers={
        "Accept": "application/vnd.github+json",
        "User-Agent": "preburst-resolve-sonarlib",
    })
    auth_token = token or os.environ.get("GITHUB_TOKEN", "")
    if auth_token:
        req.add_header("Authorization", f"Bearer {auth_token}")
    try:
        with urllib.request.urlopen(req, timeout=10) as resp:
            payload = json.loads(resp.read().decode("utf-8"))
        if payload.get("merged"):
            return "true"
        return "false"
    except (urllib.error.URLError, TimeoutError, json.JSONDecodeError, OSError):
        return "unknown"


def cmd_resolve(args: argparse.Namespace) -> int:
    port_dir = Path(args.port_dir).resolve()
    lock_path = port_dir / "sonarlib.lock"
    token = os.environ.get(args.token_env, "") if args.token_env else ""
    default_repo = args.default_repo or DEFAULT_REPO

    explicit_ref = (args.ref or os.environ.get("SONARLIB_REF", "")).strip()
    pr_body = args.pr_body or ""
    if not pr_body and args.pr_body_file:
        p = Path(args.pr_body_file)
        if p.is_file():
            pr_body = p.read_text(encoding="utf-8", errors="replace")

    if args.require_lock:
        if not lock_path.is_file():
            die(
                f"{lock_path.name} is missing on this release tag. "
                "Cut releases with './preburst release <vX.Y.Z> --push' or the Release workflow dispatch."
            )
        lock = parse_lockfile(lock_path)
        repo = lock["SONARLIB_GIT_REPOSITORY"]
        sha = lock["SONARLIB_COMMIT"]
        tag = lock.get("SONARLIB_TAG", "")
        result = {
            "repo": repo,
            "repo_slug": slug_from_repo_url(repo),
            "ref": sha,
            "sha": sha,
            "short_sha": sha[:12],
            "tag": tag,
            "source": "lock",
            "pr_number": "",
            "pr_merged": "",
        }
        emit_result(result, args.format)
        return 0

    pr_override = "" if explicit_ref else extract_pr_override(pr_body)
    chosen_spec = explicit_ref or pr_override
    source = "override" if explicit_ref else ("pr-depends-on" if pr_override else "")

    if chosen_spec:
        repo, ref_name, pr_number = parse_spec(chosen_spec, default_repo)
        canonical_ref, sha = resolve_ref_to_sha(repo, ref_name, token=token)
        tag = ref_name if canonical_ref.startswith("refs/tags/") else ""
        pr_merged = check_pr_merged(slug_from_repo_url(repo), pr_number, token=token) if pr_number else ""
    elif lock_path.is_file():
        lock = parse_lockfile(lock_path)
        repo = lock["SONARLIB_GIT_REPOSITORY"]
        canonical_ref = lock["SONARLIB_COMMIT"]
        sha = lock["SONARLIB_COMMIT"]
        tag = lock.get("SONARLIB_TAG", "")
        source = "lock"
        pr_number = ""
        pr_merged = ""
    else:
        branch = detect_paired_branch(port_dir, args.branch or "")
        repo = default_repo
        pr_number = ""
        pr_merged = ""
        tag = ""
        try:
            canonical_ref, sha = resolve_ref_to_sha(repo, f"refs/heads/{branch}", token=token)
            source = f"branch-paired ({branch})"
        except RuntimeError as exc:
            # Offline local fallback: keep the already-fetched checkout if present.
            fallback = Path(args.fallback_checkout) if args.fallback_checkout else None
            if fallback and (fallback / ".git").exists():
                res = run_git(["-C", str(fallback), "rev-parse", "HEAD"], check=False)
                cached_sha = res.stdout.strip() if res.returncode == 0 else ""
                if SHA_RE.fullmatch(cached_sha):
                    print(
                        f"resolve_sonarlib: offline ({exc}); keeping cached checkout @ {cached_sha[:12]}",
                        file=sys.stderr,
                    )
                    canonical_ref = cached_sha
                    sha = cached_sha
                    source = "offline-cache"
                else:
                    die(str(exc))
            else:
                die(str(exc))

    if args.detect_tag and not tag:
        tag = find_tag_for_sha(repo, sha, token=token)

    result = {
        "repo": repo,
        "repo_slug": slug_from_repo_url(repo),
        "ref": canonical_ref,
        "sha": sha,
        "short_sha": sha[:12],
        "tag": tag,
        "source": source,
        "pr_number": pr_number,
        "pr_merged": pr_merged,
    }
    emit_result(result, args.format)
    return 0


def emit_result(result: dict[str, str], fmt: str) -> None:
    if fmt == "json":
        print(json.dumps(result, indent=2))
    elif fmt == "cmake":
        for k, v in result.items():
            print(f"{k.upper()}={v}")
    elif fmt == "github-output":
        for k, v in result.items():
            print(f"sonarlib_{k}={v}")
    else:
        die(f"unknown format {fmt!r}")


def cmd_checkout(args: argparse.Namespace) -> int:
    dest = Path(args.dest).resolve()
    repo = args.repo
    ref = args.ref
    expected_sha = args.sha
    token = os.environ.get(args.token_env, "") if args.token_env else ""

    if not SHA_RE.fullmatch(expected_sha):
        die(f"--sha must be a 40-char lowercase hex SHA (got {expected_sha!r})")

    # Fast path: destination already checked out at the exact commit.
    if (dest / ".git").exists():
        res = run_git(["-C", str(dest), "rev-parse", "HEAD"], check=False)
        if res.returncode == 0 and res.stdout.strip() == expected_sha:
            print(f"resolve_sonarlib: {dest.as_posix()} already at {expected_sha[:12]}", file=sys.stderr)
            print(dest.as_posix())
            return 0
        shutil.rmtree(dest)

    dest.parent.mkdir(parents=True, exist_ok=True)
    dest.mkdir(parents=True, exist_ok=True)
    run_git(["init", "-q"], cwd=dest)
    run_git(["config", "core.autocrlf", "false"], cwd=dest)
    run_git(["config", "core.eol", "lf"], cwd=dest)

    # Fetch by concrete ref (supports refs/pull/N/head, branches, tags) or directly by SHA.
    fetch_targets = [expected_sha]
    if ref and ref != expected_sha:
        fetch_targets = [ref, expected_sha]

    fetched = False
    last_err = ""
    for target in fetch_targets:
        res = run_git(
            ["fetch", "--depth", "1", "--no-tags", repo, target],
            cwd=dest, repo_url=repo, token=token, timeout=180, check=False,
        )
        if res.returncode == 0:
            fetched = True
            break
        last_err = res.stderr.strip() or res.stdout.strip()

    if not fetched:
        die(f"failed to fetch {ref or expected_sha} from {repo}: {last_err}")

    run_git(["checkout", "-q", "--detach", "FETCH_HEAD"], cwd=dest)
    actual_sha = run_git(["rev-parse", "HEAD"], cwd=dest).stdout.strip()
    if actual_sha != expected_sha:
        die(f"checked out SHA ({actual_sha}) does not match expected SHA ({expected_sha}) for {repo} {ref}")

    print(f"resolve_sonarlib: checked out {slug_from_repo_url(repo)} @ {actual_sha[:12]} ({ref})", file=sys.stderr)
    print(dest.as_posix())
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description="Resolve and check out sonarlib deterministically.")
    sub = parser.add_subparsers(dest="command", required=True)

    p_res = sub.add_parser("resolve", help="Resolve sonarlib repo, ref, and exact 40-char commit SHA.")
    p_res.add_argument("--port-dir", default=".")
    p_res.add_argument("--default-repo", default=DEFAULT_REPO)
    p_res.add_argument("--ref", default="", help="Explicit ref override (branch, tag, SHA, #PR, owner/repo@ref).")
    p_res.add_argument("--pr-body", default="")
    p_res.add_argument("--pr-body-file", default="")
    p_res.add_argument("--branch", default="", help="Port branch context (e.g. staging or master).")
    p_res.add_argument("--require-lock", action="store_true", help="Fail if sonarlib.lock is missing or invalid.")
    p_res.add_argument("--detect-tag", action="store_true", help="Look up matching v* tag for the resolved SHA.")
    p_res.add_argument("--fallback-checkout", default="", help="Existing local checkout to keep when offline.")
    p_res.add_argument("--token-env", default="", help="Env var holding optional GitHub auth token.")
    p_res.add_argument("--format", choices=("json", "cmake", "github-output"), default="json")
    p_res.set_defaults(func=cmd_resolve)

    p_co = sub.add_parser("checkout", help="Shallow-checkout a resolved sonarlib commit and verify its SHA.")
    p_co.add_argument("--repo", required=True)
    p_co.add_argument("--ref", default="")
    p_co.add_argument("--sha", required=True)
    p_co.add_argument("--dest", required=True)
    p_co.add_argument("--token-env", default="")
    p_co.set_defaults(func=cmd_checkout)

    args = parser.parse_args()
    return args.func(args)


if __name__ == "__main__":
    sys.exit(main())
