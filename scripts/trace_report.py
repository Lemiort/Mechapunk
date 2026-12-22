#!/usr/bin/env python3
"""Generates the traceability report docs/TRACE_REPORT.md of Mechapunk.

The report ties the requirements registry to the code, both ways (the
constitution's Gate 3). It reads every REQ entry and its status from
docs/requirements/*.md, scans sim/, app/, tests/, scripts/ and tools/ for
the bare REQ tags (`// REQ-XXX` in C++, `# REQ-XXX` in scripts), and takes
the recommended order of the open steps from ROADMAP.md. It writes one
Markdown report: the project health summary with its anomalies and gaps,
the open and paused backlog, the coverage per feature file, and the full
requirement to code matrix with file:line links.

Run it from the repository root:
    python scripts/trace_report.py           # regenerate docs/TRACE_REPORT.md
    python scripts/trace_report.py --check   # exit 1 when the report is stale
                                             # (for CI or ctest)

Regenerate the report in the same commit that changes a requirement status
or a REQ tag; never edit the report by hand. The report is deterministic -
the same tree gives the same bytes: no timestamps, every list sorted.
"""

import pathlib
import re
import sys

REPORT = "docs/TRACE_REPORT.md"
REGISTRY = "docs/requirements"
# The directories whose REQ tags count: tests/ is the test side of the chain,
# the other four the implementation side.
SCAN_DIRS = ("sim", "app", "tests", "scripts", "tools")
TEST_DIR = "tests/"
SOURCE_EXTS = (".cpp", ".hpp", ".py", ".ps1", ".sh")
SUMMARY_LIMIT = 150
REF_LIMIT = 5

# One registry entry per line: an implemented rule is
#   - REQ-XXX | the rule | its anchors
# and an open or paused step is
#   #### REQ-XXX (Status): the step's title
RULE_RE = re.compile(r"^- (REQ-\d{3}) \| (.+?) \| (.+)$")
STEP_RE = re.compile(r"^#### (REQ-\d{3}) \((Open|Paused)\): (.+)$")
# A code tag is a bare REQ id in a comment; one comment may list several
# ids separated by spaces or commas (`// REQ-XXX REQ-YYY`).
TAG_RE = re.compile(r"(?://|#)\s*(REQ-\d{3}\b(?:[ \t,]*REQ-\d{3}\b)*)")
REQ_ID_RE = re.compile(r"REQ-\d{3}\b")

# The recommended order of the open steps, from ROADMAP.md "Recommended
# next": U1, then V (V1 V2 V4 V5), then W (W1..W4), then the rest of Y,
# then Z7, and finally the paused P. A step missing from this list sorts
# last, by id, and is named as an anomaly.
RECOMMENDED_ORDER = (
    "REQ-242",
    "REQ-253", "REQ-254", "REQ-256", "REQ-257",
    "REQ-258", "REQ-259", "REQ-260", "REQ-261",
    "REQ-244", "REQ-247", "REQ-251", "REQ-252",
    "REQ-262",
    "REQ-263",
)

# Rules that carry no code tag on purpose; the anomalies callout names them
# apart from the real gaps.
NO_CODE_TAG_EXCEPTIONS = frozenset({"REQ-227"})


def parse_registry(root: pathlib.Path):
    """Reads the feature files into implemented rules and open or paused steps.

    Also collects the entries that break the registry's one-entry-per-line
    format: an id listed twice, or a pipe in the anchors column, which means
    the rule text was split at the wrong pipe.
    """
    rules = {}  # REQ -> (feature file, summary, anchors)
    steps = {}  # REQ -> (feature file, status, title)
    problems = []
    for path in sorted((root / REGISTRY).glob("*.md")):
        for line in path.read_text(encoding="utf-8").splitlines():
            m = RULE_RE.match(line)
            if m:
                rid, anchors = m.group(1), m.group(3)
                if rid in rules or rid in steps:
                    problems.append(f"{rid} is listed twice")
                if "|" in anchors:
                    problems.append(f"{rid}: the anchors column holds a pipe; "
                                    "the rule text was split at the wrong pipe")
                rules[rid] = (path.name, m.group(2), anchors)
                continue
            m = STEP_RE.match(line)
            if m:
                rid = m.group(1)
                if rid in rules or rid in steps:
                    problems.append(f"{rid} is listed twice")
                steps[rid] = (path.name, m.group(2), m.group(3))
    return rules, steps, problems


def scan_tags(root: pathlib.Path):
    """Finds every bare REQ tag in the scanned directories."""
    tags = {}  # REQ -> {"impl": [file:line], "test": [file:line]}
    for directory in SCAN_DIRS:
        for path in sorted((root / directory).rglob("*")):
            if not path.is_file() or path.suffix not in SOURCE_EXTS:
                continue
            rel = path.relative_to(root).as_posix()
            side = "test" if rel.startswith(TEST_DIR) else "impl"
            text = path.read_text(encoding="utf-8", errors="replace")
            for number, line in enumerate(text.splitlines(), 1):
                for m in TAG_RE.finditer(line):
                    for rid in REQ_ID_RE.findall(m.group(1)):
                        tags.setdefault(rid, {"impl": [], "test": []})[side].append(
                            f"{rel}:{number}")
    return tags


def md_cell(text: str, limit: int | None = None) -> str:
    """One Markdown table cell: pipes escaped, text capped at limit."""
    if limit is not None and len(text) > limit:
        text = text[:limit].rstrip() + "…"
    return text.replace("|", "\\|")


def refs_cell(refs: list[str]) -> str:
    """The file:line sites of one cell, capped for readability."""
    if not refs:
        return "—"
    cell = ", ".join(f"`{r}`" for r in refs[:REF_LIMIT])
    if len(refs) > REF_LIMIT:
        cell += f" +{len(refs) - REF_LIMIT} more"
    return cell


def wrap_ids(ids: list[str], width: int = 100) -> list[str]:
    """Joins REQ ids into lines of at most width characters."""
    lines: list[str] = []
    current = ""
    for rid in ids:
        if current and len(current) + 2 + len(rid) > width:
            lines.append(current)
            current = rid
        else:
            current = f"{current}, {rid}" if current else rid
    if current:
        lines.append(current)
    return lines


def test_side_rule(anchors: str) -> bool:
    """True when every registry anchor lives under tests/: such a rule is a
    test harness rule and carries no implementation tag by design."""
    parts = [a.strip() for a in anchors.split(",") if a.strip()]
    return bool(parts) and all(a.startswith(TEST_DIR) for a in parts)


def share(part: int, whole: int, fmt: str = ".1%") -> str:
    """part as a share of whole, or n/a when there is nothing to measure."""
    return format(part / whole, fmt) if whole else "n/a"


def build_report(root: pathlib.Path) -> str:
    rules, steps, problems = parse_registry(root)
    tags = scan_tags(root)
    known = set(rules) | set(steps)
    orphans = sorted(set(tags) - known)
    implemented = sorted(rules)
    open_steps = sorted(r for r, s in steps.items() if s[1] == "Open")
    paused_steps = sorted(r for r, s in steps.items() if s[1] == "Paused")
    untagged = [r for r in implemented if not tags.get(r, {}).get("impl")]
    no_test = [r for r in implemented if not tags.get(r, {}).get("test")]
    harness = {r for r in untagged if test_side_rule(rules[r][2])}
    gaps = [r for r in untagged if r not in harness]
    exceptions = sorted(NO_CODE_TAG_EXCEPTIONS & set(gaps))
    order = {rid: i for i, rid in enumerate(RECOMMENDED_ORDER)}
    unlisted = sorted(r for r in steps if r not in order)

    lines = [
        "# Mechapunk traceability report",
        "",
        "Generated by `python scripts/trace_report.py`; do not edit by hand.",
        "The same tree gives the same report: no timestamps, every list sorted.",
        "",
        "## 1. Project health",
        "",
        f"- REQs in the registry: {len(known)} "
        f"({len(implemented)} implemented rules, {len(open_steps)} open, "
        f"{len(paused_steps)} paused)",
        f"- Code coverage: {len(implemented) - len(untagged)} of {len(implemented)} "
        f"implemented rules ({share(len(implemented) - len(untagged), len(implemented))}) "
        "carry an implementation tag",
        f"- Test coverage: {len(implemented) - len(no_test)} of {len(implemented)} "
        f"implemented rules ({share(len(implemented) - len(no_test), len(implemented))}) "
        "carry a test tag",
        "",
        "### Anomalies",
        "",
        f"- Implemented rules with no implementation tag ({len(gaps)}):",
    ]
    lines += [f"  {part}" for part in wrap_ids(gaps)]
    if exceptions:
        lines.append(f"- Known exception: {', '.join(exceptions)} carries no code "
                     "tag on purpose")
    lines.append(f"- Test-side rules, every anchor under tests/, no implementation "
                 f"tag expected ({len(harness)}):")
    lines += [f"  {part}" for part in wrap_ids(sorted(harness))]
    lines.append(f"- Implemented rules with no test tag ({len(no_test)}):")
    lines += [f"  {part}" for part in wrap_ids(no_test)]
    lines += [
        f"- Code tags for REQs the registry does not know ({len(orphans)}): "
        + (", ".join(orphans) if orphans else "none"),
        f"- Open or paused steps missing from the ROADMAP recommended order "
        f"({len(unlisted)}): " + (", ".join(unlisted) if unlisted else "none"),
        f"- Registry entries breaking the one-entry-per-line format "
        f"({len(problems)}): " + ("; ".join(problems) if problems else "none"),
        "",
    ]
    lines += [
        "## 2. Open and paused work",
        "",
        'In the order ROADMAP.md recommends ("Recommended next"):',
        "",
        "| REQ | Feature file | Status | Step |",
        "| --- | --- | --- | --- |",
    ]
    backlog = sorted(steps, key=lambda r: (order.get(r, len(order)), r))
    for rid in backlog:
        feature, status, title = steps[rid]
        lines.append(f"| {rid} | {feature} | {status} | {md_cell(title)} |")
    lines += [
        "",
        "## 3. Coverage by feature",
        "",
        "| Feature file | Implemented | Open/Paused | Code tagged | Test tagged | Covered |",
        "| --- | ---: | ---: | ---: | ---: | --- |",
    ]
    files = sorted({v[0] for v in rules.values()} | {v[0] for v in steps.values()})
    totals = [0, 0, 0, 0, 0]
    for name in files:
        file_rules = [r for r in implemented if rules[r][0] == name]
        file_steps = [r for r in sorted(steps) if steps[r][0] == name]
        code = sum(1 for r in file_rules if tags.get(r, {}).get("impl"))
        test = sum(1 for r in file_rules if tags.get(r, {}).get("test"))
        both = sum(1 for r in file_rules
                   if tags.get(r, {}).get("impl") and tags.get(r, {}).get("test"))
        covered = f"{both}/{len(file_rules)}"
        if file_rules:
            covered += f" ({both / len(file_rules):.0%})"
        lines.append(f"| {name} | {len(file_rules)} | {len(file_steps)} | "
                     f"{code} | {test} | {covered} |")
        totals[0] += len(file_rules)
        totals[1] += len(file_steps)
        totals[2] += code
        totals[3] += test
        totals[4] += both
    lines.append(f"| **All files** | {totals[0]} | {totals[1]} | {totals[2]} | "
                 f"{totals[3]} | {totals[4]}/{totals[0]} "
                 f"({share(totals[4], totals[0], '.0%')}) |")
    lines.append("")
    lines += [
        "## 4. Traceability matrix",
        "",
        "Every REQ of the registry, grouped by feature file. Code and Tests list "
        f"the `file:line` sites of the bare REQ tags (at most {REF_LIMIT} each, "
        "the rest hidden); a rule with no site is a gap listed in section 1. "
        "Open and paused steps carry no code by definition.",
        "",
    ]
    for name in files:
        lines += [
            f"### {name}",
            "",
            "| REQ | Status | Rule | Code | Tests |",
            "| --- | --- | --- | --- | --- |",
        ]
        for rid in [r for r in implemented if rules[r][0] == name]:
            _, summary, _ = rules[rid]
            site = tags.get(rid, {"impl": [], "test": []})
            lines.append(f"| {rid} | Implemented | {md_cell(summary, SUMMARY_LIMIT)} | "
                         f"{refs_cell(site['impl'])} | {refs_cell(site['test'])} |")
        for rid in [r for r in sorted(steps) if steps[r][0] == name]:
            _, status, title = steps[rid]
            lines.append(f"| {rid} | {status} | {md_cell(title, SUMMARY_LIMIT)} | — | — |")
        lines.append("")
    return "\n".join(lines).rstrip("\n") + "\n"


def main() -> int:
    root = pathlib.Path(__file__).resolve().parent.parent
    report = build_report(root)
    path = root / REPORT
    if "--check" in sys.argv:
        # Compare content, not raw bytes: a checkout with CRLF endings
        # (core.autocrlf) is still the same report.
        current = path.read_bytes() if path.exists() else b""
        if current.replace(b"\r\n", b"\n") != report.encode("utf-8"):
            print(f"{REPORT} is stale: run python scripts/trace_report.py",
                  file=sys.stderr)
            return 1
        print(f"{REPORT} is up to date")
        return 0
    path.write_text(report, encoding="utf-8", newline="\n")
    print(f"wrote {REPORT}")
    return 0


if __name__ == "__main__":
    sys.exit(main())