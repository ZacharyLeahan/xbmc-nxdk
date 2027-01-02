# SPDX-License-Identifier: MIT
# Copyright (c) 2027 Zach Leahan
"""Mutate disposable copies of sample review records."""
import hashlib
import tempfile
import unittest
from pathlib import Path

from check import ROOT, check, check_changes


class ReviewTests(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name) / ROOT.name
        self.root.mkdir()
        for sdk, status, name in (("NXDK", "Submitted", "nxdk-clock"), ("XODK", "Ready", "xodk-profiler")):
            ledger = self.root.parent / f"{sdk}-UPSTREAM-CANDIDATES.md"
            ledger.write_text(f"## Active proposals\n| 1 | [{status}](sdk-review/{name}.md) | Test | Plan |\n")
            fields = {
                "Checked": "2027-01-02", "Owner": "XboxDev/example", "Base": "0" * 40,
                "Parent SDK": "2" * 40, "Candidate": "f" * 40, "Tested": "f" * 40,
                "Risk": "host", "Target": "host", "Evidence": "example.patch",
                "SHA256": hashlib.sha256(b"example").hexdigest(),
            }
            for key in ("Credit", "Next", "Claim", "Protocol", "Pass rule", "Before", "After", "Controls", "Limits"):
                fields[key] = "example " + key
            if status == "Submitted":
                fields["PR"] = "https://github.com/XboxDev/example/pull/1"
            (self.root / f"{name}.md").write_text("".join(f"| {k} | {v} |\n" for k, v in fields.items()))
        (self.root / "example.patch").write_bytes(b"example")
        self.ledger = self.root.parent / "XODK-UPSTREAM-CANDIDATES.md"
        self.record = self.root / "xodk-profiler.md"
        check(self.root)

    def edit(self, path, old, new):
        text = path.read_text(encoding="utf8")
        self.assertIn(old, text)
        path.write_text(text.replace(old, new, 1), encoding="utf8")

    def reject(self, reason):
        with self.assertRaisesRegex(ValueError, reason):
            check(self.root)

    def test_grouped_queue(self):
        self.edit(self.ledger, "| 1 |", "### Submitted\n\nNo pending PRs.\n\n### Ready for submission\n| 1 |")
        check(self.root)
        self.edit(self.ledger, "Ready for submission", "Under validation")
        self.reject("wrong section")

    def test_unlinked(self):
        self.edit(self.ledger, "[Ready](sdk-review/xodk-profiler.md)", "Explore")
        self.reject("unlinked")

    def test_wrong_owner(self):
        self.edit(self.root / "nxdk-clock.md", "github.com/XboxDev/", "github.com/another/")
        self.reject("wrong upstream")

    def test_changed_patch(self):
        (self.root / "example.patch").write_bytes(b"changed")
        self.reject("hash mismatch")

    def test_stale_result(self):
        self.edit(self.record, "Tested | f", "Tested | a")
        self.reject("changed since test")

    def test_no_control(self):
        self.edit(self.record, "| Before |", "| Old field |")
        self.reject("missing Before")

    def test_no_hardware(self):
        self.edit(self.record, "Risk | host", "Risk | hardware")
        self.reject("console evidence")

    def test_submission_requires_pr(self):
        self.edit(self.ledger, "[Ready]", "[Submitted]")
        self.reject("missing PR")

    def test_merge_requires_commit(self):
        self.edit(self.ledger, "[Ready]", "[Merged]")
        self.reject("missing Upstream commit")

    def test_adoption_requires_retest(self):
        self.edit(self.ledger, "[Ready]", "[Adopted]")
        with self.record.open("a", encoding="utf8") as f:
            f.write("\n| Upstream commit | " + "1" * 40 + " |\n| Omega pin | " + "2" * 40 + " |\n| Removal | removed |\n")
        self.reject("missing Retest")


class ChangeTests(unittest.TestCase):
    def test_each_sdk_requires_its_own_update(self):
        paths = ["xbox/port/tools/nxdk/patches/libcxx.patch", "xbox/XODK-UPSTREAM-CANDIDATES.md"]
        with self.assertRaisesRegex(ValueError, "NXDK pin"):
            check_changes(paths, [])
        check_changes(paths + ["xbox/sdk-review/nxdk-clock.md"], [])

    def test_xodk_revision(self):
        lines = ["-https://github.com/kooscode/xodk/commit/abc"]
        with self.assertRaisesRegex(ValueError, "XODK pin"):
            check_changes(["README.md"], lines)
        check_changes(["README.md", "xbox/XODK-UPSTREAM-CANDIDATES.md"], lines)

    def test_unrelated_changes(self):
        check_changes(["README.md", "xbox/README.md"], ["+instructions"])


if __name__ == "__main__":
    unittest.main()
