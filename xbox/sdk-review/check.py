# SPDX-License-Identifier: MIT
# Copyright (c) 2027 Zach Leahan
"""Check the two SDK review queues offline. Run with Python 3.10+."""
import argparse
import hashlib
import subprocess
import re
import sys
from datetime import date
from pathlib import Path

ROOT = Path(__file__).resolve().parent
STAGES = ("Draft", "Supporting", "Ready", "Submitted", "Merged", "Released", "Adopted", "Closed")
SHA = r"[0-9a-f]{40}"


def require(condition, message):
    if not condition:
        raise ValueError(message)


def validate(path, stage, sdk):
    fields = {}
    for line in path.read_text(encoding="utf-8-sig").splitlines():
        if line.startswith("|"):
            cells = [v.strip() for v in line.strip("|").split("|")]
            require(len(cells) == 2, "expected a two-column field table")
            key, value = cells
            require(key not in fields, f"duplicate field {key}")
            fields[key] = value

    def need(*names):
        for key in names:
            require(fields.get(key, "").lower() not in ("", "-", "todo", "tbd", "unknown", "pending", "n/a"),
                    f"missing {key}")

    def revision(key):
        need(key)
        require(re.fullmatch(SHA, fields[key]), f"{key} needs a full commit SHA")

    need("Owner", "Checked", "Claim", "Credit", "Next")
    date.fromisoformat(fields["Checked"])
    owner = fields["Owner"]
    require(re.fullmatch(r"[\w.-]+/[\w.-]+", owner), "expected owner/repository")
    revision("Base")
    revision("Candidate")
    require(fields["Base"] != fields["Candidate"], "identical revisions")
    if sdk == "NXDK" and owner != "XboxDev/nxdk":
        revision("Parent SDK")
    if stage in ("Supporting", "Submitted") or "PR" in fields:
        require(re.fullmatch(r"https://github.com/" + re.escape(owner) + r"/pull/[1-9]\d*",
                             fields.get("PR", "")), "missing PR or wrong upstream repository")
    if stage == "Closed":
        need("Disposition")
        return
    if stage == "Supporting":
        need("Protocol")
        return
    need("Target", "Protocol", "Pass rule", "Limits")
    require(fields["Target"] in ("host", "xemu", "console"), "invalid target")
    if stage == "Draft":
        return

    need("Before", "After", "Controls", "Evidence", "SHA256", "Tested", "Risk")
    require(fields["Before"] != fields["After"], "explain the observed difference")
    require(fields["Tested"] == fields["Candidate"], "candidate changed since test")
    require(fields["Risk"] in ("host", "portable", "hardware"), "invalid risk")
    if fields["Risk"] == "hardware":
        require(fields["Target"] == "console", "hardware claim needs console evidence")
    if fields["Target"] == "console":
        need("Rig", "Stock XBE", "Patched XBE")
        for key in ("Stock XBE", "Patched XBE"):
            require(re.fullmatch(r"[0-9a-f]{64}", fields[key]), f"invalid {key} hash")
        require(fields["Stock XBE"] != fields["Patched XBE"], "identical XBEs")
    digest = fields["SHA256"]
    require(re.fullmatch(r"[0-9a-f]{64}", digest), "invalid evidence SHA256")
    source = fields["Evidence"]
    if source.startswith("https://"):
        require(re.fullmatch(r"https://[^\s]+/" + SHA + r"/[^\s]+", source), "pin remote evidence by commit")
    else:
        artifact = (path.parent / source).resolve()
        require(artifact.is_relative_to(path.parent.resolve()) and artifact.is_file(), "missing local evidence")
        require(hashlib.sha256(artifact.read_bytes()).hexdigest() == digest, "evidence hash mismatch")
    if stage in ("Merged", "Released", "Adopted"):
        revision("Upstream commit")
    if fields["Risk"] == "portable":
        need("Target coverage")
    if stage == "Released":
        need("Release")
    if stage == "Adopted":
        revision("Omega pin")
        need("Removal", "Retest", "Rollback")


def check(root=ROOT):
    seen = set()
    count = 0
    for sdk in ("NXDK", "XODK"):
        ledger = root.parent / f"{sdk}-UPSTREAM-CANDIDATES.md"
        lines = ledger.read_text(encoding="utf-8-sig").splitlines()
        start = lines.index("## Active proposals")
        rows = 0
        group = None
        sections = {"### Submitted": {"Submitted"}, "### Tracking adoption": {"Merged", "Released", "Adopted", "Closed"},
                    "### Ready for submission": {"Ready"}, "### Under validation": {"Draft", "Supporting"},
                    "### Research backlog": {"Explore"}}
        empty_submission = False
        for line in lines[start + 1:]:
            if line in sections:
                group = sections[line]
                continue
            if line == "No pending PRs." and group == {"Submitted"}:
                empty_submission = True
                continue
            if line.startswith("#"):
                break
            if not line.strip() or line.startswith(("| Priority |", "| ---")):
                continue
            cells = [v.strip() for v in line.strip("|").split("|")]
            require(len(cells) == 4 and cells[0].isdigit(), f"{sdk} needs four columns including review: {line[:65]}")
            rows += 1
            review = cells[1]
            if group:
                require(any(review == stage or review.startswith(f"[{stage}](") for stage in group),
                        f"{sdk} wrong section for {review}")
                require(not (empty_submission and group == {"Submitted"}), "remove empty submission notice")
            if review == "Explore":
                continue
            link = re.fullmatch(r"\[([A-Za-z]+)\]\(sdk-review/(" + sdk.lower() + r"-[a-z0-9-]+\.md)\)", review)
            require(link and link[1] in STAGES, f"{sdk} invalid review link or stage: {review}")
            path = root / link[2]
            require(path.is_file(), f"record missing: {path.name}")
            require(path not in seen, f"duplicate record {path.name}")
            seen.add(path)
            try:
                validate(path, link[1], sdk)
            except ValueError as error:
                raise ValueError(f"{path.name}: {error}") from error
        require(rows, f"{sdk} has no proposals")
        count += rows
    missing = set(root.glob("nxdk-*.md")) | set(root.glob("xodk-*.md"))
    require(not missing - seen, f"unlinked records: {sorted(p.name for p in missing - seen)}")
    return f"Checked {count} proposals, {len(seen)} linked records"


def check_changes(paths, pin_diff):
    for sdk, repo in (("NXDK", "XboxDev/nxdk"), ("XODK", "kooscode/xodk")):
        affected = any(f"github.com/{repo}/commit/" in line for line in pin_diff)
        if sdk == "NXDK":
            affected |= any(line[1:].startswith("REVISION =") for line in pin_diff)
            affected |= any(p.startswith("xbox/port/tools/nxdk/patches/") and p.endswith(".patch") for p in paths)
        else:
            affected |= any(p.startswith("xbox/port/lib/xodk-") or p in {
                "xbox/port/cmake/XodkTransmit.cmake", "xbox/port/cmake/XodkLan.cmake"
            } for p in paths)
        if affected:
            require(f"xbox/{sdk}-UPSTREAM-CANDIDATES.md" in paths or
                    any(p.startswith(f"xbox/sdk-review/{sdk.lower()}-") and p.endswith(".md") for p in paths),
                    f"{sdk} pin or overlay changed. Update the ledger or its review record.")


def compare(base):
    def diff(*args):
        return subprocess.check_output(["git", "diff", "--no-renames", *args], cwd=ROOT.parents[1],
                                       encoding="utf8", errors="replace").splitlines()

    paths = diff("--name-only", base, "--")
    lines = diff("-U0", base, "--", "README.md", "xbox/port/scripts/bootstrap-nxdk.py")
    check_changes(paths, [line for line in lines if line.startswith(("+", "-"))])


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--base", help="compare SDK pins and overlay changes to this git revision")
    args = parser.parse_args()
    try:
        if args.base:
            compare(args.base)
        print(check())
    except (ValueError, OSError) as error:
        sys.exit(str(error))
