#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Unit tests for cmake/resolve_sonarlib.py PR override parsing and ref specs."""

import importlib.util
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parent.parent
SPEC = importlib.util.spec_from_file_location("resolve_sonarlib", ROOT / "cmake" / "resolve_sonarlib.py")
MOD = importlib.util.module_from_spec(SPEC)
assert SPEC is not None and SPEC.loader is not None
SPEC.loader.exec_module(MOD)


class ResolveSonarlibTest(unittest.TestCase):
    def test_pr_template_default_is_noop(self):
        template = (ROOT / ".github" / "PULL_REQUEST_TEMPLATE.md").read_text(encoding="utf-8")
        self.assertEqual(MOD.extract_pr_override(template), "")

    def test_pr_override_formats(self):
        sha = "cf3a200c115a80ff35ae0f7be0b191199794dbe7"
        cases = [
            ("sonarlib: staging", "staging"),
            ("sonarlib: `staging`", "staging"),
            ("sonarlib@staging", "staging"),
            ("Depends-on: sonarlib: staging", "staging"),
            ("sonarlib: #17", "team-osp/sonarlib#17"),
            ("sonarlib#17", "team-osp/sonarlib#17"),
            ("Depends-on: team-osp/sonarlib#17", "team-osp/sonarlib#17"),
            ("sonarlib: alice/sonarlib@feat/foo", "alice/sonarlib@feat/foo"),
            (f"sonarlib: {sha}", sha),
            ("sonarlib: https://github.com/team-osp/sonarlib/pull/17", "team-osp/sonarlib#17"),
            ("https://github.com/team-osp/sonarlib/pull/17", "team-osp/sonarlib#17"),
            ("sonarlib: https://github.com/team-osp/sonarlib/tree/staging", "team-osp/sonarlib@staging"),
            ("sonarlib: https://github.com/team-osp/sonarlib/tree/feat/native-file-dialogs/",
             "team-osp/sonarlib@feat/native-file-dialogs"),
            (f"https://github.com/team-osp/sonarlib/commit/{sha}", f"team-osp/sonarlib@{sha}"),
            ("sonarlib: default\nhttps://github.com/team-osp/sonarlib/pull/17", "team-osp/sonarlib#17"),
            ("sonarlib: default\nsonarlib: staging", "staging"),
        ]
        for body, expected in cases:
            with self.subTest(body=body):
                self.assertEqual(MOD.extract_pr_override(body), expected)

    def test_ignores_html_comments_and_prose(self):
        cases = [
            "<!-- sonarlib: staging -->\n## Summary\n",
            "sonarlib changes are not needed here",
            "sonarlib is already on staging",
            "This PR mentions sonarlib: staging in the middle of a sentence.",
            "sonarlib: none",
            "sonarlib: default",
        ]
        for body in cases:
            with self.subTest(body=body):
                self.assertEqual(MOD.extract_pr_override(body), "")

    def test_parse_spec_urls_and_refs(self):
        sha = "cf3a200c115a80ff35ae0f7be0b191199794dbe7"
        default = MOD.DEFAULT_REPO
        self.assertEqual(
            MOD.parse_spec("https://github.com/team-osp/sonarlib/pull/17", default),
            ("https://github.com/team-osp/sonarlib.git", "refs/pull/17/head", "17"),
        )
        self.assertEqual(
            MOD.parse_spec("https://github.com/team-osp/sonarlib/tree/feat/native-file-dialogs/", default),
            ("https://github.com/team-osp/sonarlib.git", "feat/native-file-dialogs", ""),
        )
        self.assertEqual(
            MOD.parse_spec(f"https://github.com/team-osp/sonarlib/commit/{sha}", default),
            ("https://github.com/team-osp/sonarlib.git", sha, ""),
        )
        self.assertEqual(
            MOD.parse_spec("#17", default),
            (default, "refs/pull/17/head", "17"),
        )
        self.assertEqual(
            MOD.parse_spec("`staging`", default),
            (default, "staging", ""),
        )


if __name__ == "__main__":
    unittest.main()
