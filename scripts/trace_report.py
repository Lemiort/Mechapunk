#!/usr/bin/env python3
"""Generates the traceability report docs/TRACE_REPORT.md of Mechapunk.

The report ties the requirements registry to the code, both ways (the
constitution's Gate 3). It reads every REQ entry and its status from
docs/requirements/*.md, scans sim/, app/, tests/, scripts/, tools/ and
assets/shaders/ (the game's shader files carry tags like any other
source) for the bare REQ tags (`// REQ-XXX` in C++ and shaders,
`# REQ-XXX` in scripts), and takes the recommended order of the open
steps from ROADMAP.md. A registry entry may carry markers: `[retired-save]`
for a save format no longer supported (its migration, fixture and tests
were removed with it), `[historical-proof]` for a one-off run or move
proven once, `[visual]` for a purely visual, UI or rendering rule that only
a look at the screen can check, so no test is expected (it still needs its
code tag), `[measured]` for a limit on speed or coverage that a script
measures on the development PC, outside ctest (it needs its code tag too),
and `[alias: REQ-XXX, ...]` naming the rules an entry landed
as. A rule with no code tag of its own that explicitly references the
implemented rules it landed as is an alias too; both inherit the code and
test sites of their targets instead of showing as false gaps. It writes
one Markdown report: the project health summary with its anomalies and
gaps, the open and paused backlog, the coverage per feature file, and the
full requirement to code matrix with file:line links.

Run it from the repository root:
    python scripts/trace_report.py           # regenerate docs/TRACE_REPORT.md
    python scripts/trace_report.py --check   # exit 1 when the report is stale
                                             # (for CI or ctest)
    python scripts/trace_report.py --check --max-gaps N
                                             # also exit 1 when more than N
                                             # testable rules have no test

Regenerate the report in the same commit that changes a requirement status
or a REQ tag; never edit the report by hand. The report is deterministic -
the same tree gives the same bytes: no timestamps, every list sorted.
"""

import argparse
import pathlib
import re
import sys

REPORT = "docs/TRACE_REPORT.md"
REGISTRY = "docs/requirements"
# The directories whose REQ tags count: tests/ is the test side of the chain,
# the others the implementation side. The game's shaders live in
# assets/shaders/ and carry tags in their comments.
SCAN_DIRS = ("sim", "app", "tests", "scripts", "tools", "assets/shaders")
TEST_DIR = "tests/"
SOURCE_EXTS = (".cpp", ".hpp", ".py", ".ps1", ".sh",
               # Shader sources, however they are named.
               ".glsl", ".frag", ".vert", ".comp", ".fsh", ".vsh", ".gsh")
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
# A marker in the rule text of an entry: [retired-save] or [historical-proof]
# account for a rule apart from genuine gaps, [visual] and [measured] exempt it
# from the test tag only, and [alias: REQ-XXX, ...] names
# the rules the entry landed as, whose code and test sites it inherits.
MARKER_RE = re.compile(r"\[(retired-save|historical-proof|visual|measured|alias:[^\]]*)\]")

# The recommended order of the open steps, from ROADMAP.md "Recommended
# next": U1, then V
# (V1 V2 V4 V5), then W (W1..W7), then the civic
# centre (CC1..CC15), then the rest of Y, then Z7, and finally
# the paused P. A step missing from this list sorts last, by id, and is
# named as an anomaly.
RECOMMENDED_ORDER = (
    "REQ-285", "REQ-286", "REQ-290", "REQ-287", "REQ-288", "REQ-289", "REQ-291",
    "REQ-242",
    "REQ-253", "REQ-254", "REQ-256", "REQ-257",
    "REQ-258", "REQ-259", "REQ-260", "REQ-261", "REQ-293", "REQ-295",
    "REQ-294", "REQ-296",
    "REQ-302", "REQ-303", "REQ-304", "REQ-305", "REQ-306", "REQ-307", "REQ-308",
    "REQ-309", "REQ-310", "REQ-311", "REQ-312", "REQ-313", "REQ-314", "REQ-315",
    "REQ-316",
    "REQ-244", "REQ-247", "REQ-251", "REQ-252",
    "REQ-262",
    "REQ-263",
)

# Rules that carry no code tag on purpose; the anomalies callout names them
# apart from the real gaps.
NO_CODE_TAG_EXCEPTIONS = frozenset({"REQ-227"})


def parse_registry(root: pathlib.Path):
    """Reads the feature files into implemented rules and open or paused steps.

    Also collects the markers of each rule entry ([retired-save],
    [historical-proof], [visual], [measured], [alias: ...]) and the entries that break the
    registry's one-entry-per-line format: an id listed twice, or a pipe in
    the anchors column, which means the rule text was split at the wrong
    pipe.
    """
    rules = {}  # REQ -> (feature file, summary, anchors)
    marks = {}  # REQ -> ({"retired-save", "historical-proof", "visual", "measured"}, [alias targets])
    steps = {}  # REQ -> (feature file, status, title)
    problems = []
    for path in sorted((root / REGISTRY).glob("*.md"), key=pathlib.Path.as_posix):
        for line in path.read_text(encoding="utf-8").splitlines():
            m = RULE_RE.match(line)
            if m:
                rid, summary, anchors = m.group(1), m.group(2), m.group(3)
                if rid in rules or rid in steps:
                    problems.append(f"{rid} is listed twice")
                if "|" in anchors:
                    problems.append(f"{rid}: the anchors column holds a pipe; "
                                    "the rule text was split at the wrong pipe")
                kinds, alias = set(), []
                for marker in MARKER_RE.findall(summary):
                    if marker.startswith("alias:"):
                        for target in REQ_ID_RE.findall(marker):
                            if target not in alias:
                                alias.append(target)
                    else:
                        kinds.add(marker)
                if kinds or alias:
                    marks[rid] = (kinds, alias)
                rules[rid] = (path.name, summary, anchors)
                continue
            m = STEP_RE.match(line)
            if m:
                rid = m.group(1)
                if rid in rules or rid in steps:
                    problems.append(f"{rid} is listed twice")
                steps[rid] = (path.name, m.group(2), m.group(3))
    return rules, steps, problems, marks


def scan_tags(root: pathlib.Path):
    """Finds every bare REQ tag in the scanned directories."""
    tags = {}  # REQ -> {"impl": [file:line], "test": [file:line]}
    for directory in SCAN_DIRS:
        for path in sorted((root / directory).rglob("*"), key=pathlib.Path.as_posix):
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


def resolve_aliases(rules: dict, marks: dict, tags: dict):
    """The delegation of each implemented rule, and the sites it inherits.

    A rule is an alias when it carries an `[alias: ...]` marker naming the
    rules it landed as, or - when it has no code tag of its own - when its
    rule text explicitly references implemented rules that all carry code
    tags. References to open or paused steps are forward references, not
    delegations, and an unknown id names nothing; a retired, historical or
    test-side rule never aliases on its own. An alias inherits the code and
    test sites of its targets, so a rule that landed in adjusted form does
    not show as a false implementation gap. The decision repeats to a
    fixpoint, so a chain of aliases (A landed as B, B landed as C) resolves
    through the whole chain; a cycle never decides, so the loop always ends.
    """
    aliases = {}  # REQ -> [target REQs]
    problems = []
    decided = {}

    def grow(rid: str, targets: list) -> bool:
        """Append the targets' sites to rid's lists; True if any landed new."""
        site = tags.setdefault(rid, {"impl": [], "test": []})
        grew = False
        for target in targets:
            for side in ("impl", "test"):
                for ref in tags.get(target, {}).get(side, []):
                    if ref not in site[side]:
                        site[side].append(ref)
                        grew = True
        return grew

    changed = True
    while changed:  # decisions and sites only ever grow; both are bounded
        changed = False
        for rid in sorted(rules):
            if rid in decided:
                # A target may inherit more after this rule was decided (an
                # explicit chain landing in the other order), so keep flowing.
                if grow(rid, decided[rid]):
                    changed = True
                continue
            kinds, explicit = marks.get(rid, (frozenset(), ()))
            if kinds & {"retired-save", "historical-proof"}:
                continue
            own_impl = bool(tags.get(rid, {}).get("impl"))
            if explicit:
                targets = []
                for target in explicit:
                    if target not in rules:
                        problems.append(f"{rid}: the alias names {target}, "
                                        "which the registry does not list as "
                                        "an implemented rule")
                    elif target not in targets:
                        targets.append(target)
                if targets:
                    decided[rid] = targets
                    grow(rid, targets)
                    changed = True
            elif not own_impl and not test_side_rule(rules[rid][2]):
                targets = []
                for ref in REQ_ID_RE.findall(rules[rid][1]):
                    if ref != rid and ref in rules and ref not in targets:
                        targets.append(ref)
                if targets and all(tags.get(t, {}).get("impl") for t in targets):
                    decided[rid] = targets
                    grow(rid, targets)
                    changed = True
    # Only now, with every inheritance settled, can a target be judged: one
    # that carries no code tag - inherited or its own - leaves its alias
    # inheriting nothing, which is worth a problem line.
    for rid in sorted(decided):
        for target in decided[rid]:
            if not tags.get(target, {}).get("impl"):
                problems.append(f"{rid}: the alias target {target} "
                                "carries no code tag of its own")
    for rid in sorted(decided):
        aliases[rid] = decided[rid]
    return aliases, problems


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


def is_covered(rid: str, rules: dict, tags: dict) -> bool:
    """True when a rule has both a code tag and a test tag, or is a test-side
    rule (every anchor under tests/), which carries no implementation tag by
    design and is covered by its tests alone."""
    site = tags.get(rid, {"impl": [], "test": []})
    return ((bool(site["impl"]) and bool(site["test"]))
            or test_side_rule(rules[rid][2]))


def id_list(lines: list[str], label: str, ids: list[str]) -> None:
    """One anomaly bullet with its wrapped id list, or 'none'."""
    if ids:
        lines.append(f"- {label} ({len(ids)}):")
        lines += [f"  {part}" for part in wrap_ids(ids)]
    else:
        lines.append(f"- {label} (0): none")


def share(part: int, whole: int, fmt: str = ".1%") -> str:
    """part as a share of whole, or n/a when there is nothing to measure."""
    return format(part / whole, fmt) if whole else "n/a"


def build_report(root: pathlib.Path) -> tuple[str, int]:
    """The report, and how many testable rules have no test tag."""
    rules, steps, problems, marks = parse_registry(root)
    tags = scan_tags(root)
    aliases, alias_problems = resolve_aliases(rules, marks, tags)
    known = set(rules) | set(steps)
    orphans = sorted(set(tags) - known)
    implemented = sorted(rules)
    open_steps = sorted(r for r, s in steps.items() if s[1] == "Open")
    paused_steps = sorted(r for r, s in steps.items() if s[1] == "Paused")
    retired = sorted(r for r in implemented
                     if "retired-save" in marks.get(r, (frozenset(), ()))[0])
    historical = sorted(r for r in implemented
                        if "historical-proof" in marks.get(r, (frozenset(), ()))[0])
    # The retired and historical rules are accounted for by their markers,
    # and the declared exceptions carry no code tag on purpose: none of them
    # is a genuine gap, and none of the retired ones expects a test.
    accounted = set(retired) | set(historical)
    # A visual rule is exempt from the test tag, never from the code tag. One
    # that does carry a test tag is testable after all: it counts as tested,
    # and its marker is named as an anomaly.
    marked_visual = [r for r in implemented
                     if "visual" in marks.get(r, (frozenset(), ()))[0]]
    visual = [r for r in marked_visual if not tags.get(r, {}).get("test")]
    visual_tested = [r for r in marked_visual if tags.get(r, {}).get("test")]
    # A measured rule is exempt the same way: a script checks it, not ctest.
    marked_measured = [r for r in implemented
                       if "measured" in marks.get(r, (frozenset(), ()))[0]]
    measured = [r for r in marked_measured if not tags.get(r, {}).get("test")]
    measured_tested = [r for r in marked_measured if tags.get(r, {}).get("test")]
    untested = set(visual) | set(measured)
    testable = [r for r in implemented if r not in accounted and r not in untested]
    untagged = [r for r in implemented if not tags.get(r, {}).get("impl")]
    no_test = [r for r in testable if not tags.get(r, {}).get("test")]
    harness = {r for r in untagged if test_side_rule(rules[r][2])}
    gaps = [r for r in untagged
            if r not in harness and r not in accounted
            and r not in NO_CODE_TAG_EXCEPTIONS]
    exceptions = sorted(NO_CODE_TAG_EXCEPTIONS & set(untagged))
    # The rules a code tag is expected of.
    coded = [r for r in implemented
             if r not in accounted and r not in harness and r not in exceptions]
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
        f"- Code coverage: {len(coded) - len(gaps)} of {len(coded)} "
        f"rules with code of their own ({share(len(coded) - len(gaps), len(coded))}) "
        "carry an implementation tag",
        f"- Test coverage: {len(testable) - len(no_test)} of {len(testable)} "
        f"testable rules ({share(len(testable) - len(no_test), len(testable))}) "
        f"carry a test tag; {len(no_test)} are genuine test gaps",
        f"- No test expected: {len(visual)} visual rules, checked by eye, "
        f"{len(measured)} measured rules, checked by a script, and "
        f"{len(accounted)} retired-save or historical-proof rules",
        "",
        "### Anomalies",
        "",
    ]
    id_list(lines, "Implemented rules with no implementation tag", gaps)
    if exceptions:
        lines.append(f"- Known exception: {', '.join(exceptions)} carries no code "
                     "tag on purpose")
    id_list(lines, "Test-side rules, every anchor under tests/, no "
                   "implementation tag expected", sorted(harness))
    id_list(lines, "Retired-save rules, save formats no longer supported, "
                   "their migrations, fixtures and tests removed with them",
            retired)
    id_list(lines, "Historical-proof rules, one-off runs and moves proven "
                   "once, no standing code expected", historical)
    if aliases:
        lines.append(f"- Alias rules, inheriting the code and test tags of the "
                     f"rules they landed as ({len(aliases)}):")
        for rid in sorted(aliases):
            lines.append(f"  {rid} inherits from {', '.join(aliases[rid])}")
    id_list(lines, "Visual rules, checked by eye on the screen, no test tag "
                   "expected", visual)
    id_list(lines, "Visual rules that carry a test tag, so the marker is wrong",
            visual_tested)
    id_list(lines, "Measured rules, checked by a script on the development PC, "
                   "no test tag expected", measured)
    id_list(lines, "Measured rules that carry a test tag, so the marker is wrong",
            measured_tested)
    id_list(lines, "Testable rules with no test tag, the genuine test gaps",
            no_test)
    lines += [
        f"- Code tags for REQs the registry does not know ({len(orphans)}): "
        + (", ".join(orphans) if orphans else "none"),
        f"- Open or paused steps missing from the ROADMAP recommended order "
        f"({len(unlisted)}): " + (", ".join(unlisted) if unlisted else "none"),
        f"- Registry entries breaking the one-entry-per-line format "
        f"({len(problems)}): " + ("; ".join(problems) if problems else "none"),
        f"- Alias markers naming something the registry does not list "
        f"({len(alias_problems)}): "
        + ("; ".join(alias_problems) if alias_problems else "none"),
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
        "Covered counts a rule with both a code tag and a test tag, plus the "
        "test-side rules, which carry no code tag by design. The retired-save "
        "and historical-proof rules of section 1 carry no tags by design "
        "either, so they count as uncovered here. Visual and measured rules "
        "expect no test, so they have a column together and are left out of "
        "Covered.",
        "",
        "| Feature file | Implemented | Open/Paused | Code tagged | Test tagged | Visual or measured | Covered |",
        "| --- | ---: | ---: | ---: | ---: | ---: | --- |",
    ]
    files = sorted({v[0] for v in rules.values()} | {v[0] for v in steps.values()})
    totals = [0, 0, 0, 0, 0, 0]
    for name in files:
        file_rules = [r for r in implemented if rules[r][0] == name]
        file_steps = [r for r in sorted(steps) if steps[r][0] == name]
        code = sum(1 for r in file_rules if tags.get(r, {}).get("impl"))
        test = sum(1 for r in file_rules if tags.get(r, {}).get("test"))
        seen = sum(1 for r in file_rules if r in untested)
        expected = len(file_rules) - seen
        both = sum(1 for r in file_rules
                   if r not in untested and is_covered(r, rules, tags))
        covered = f"{both}/{expected}"
        if expected:
            covered += f" ({both / expected:.0%})"
        lines.append(f"| {name} | {len(file_rules)} | {len(file_steps)} | "
                     f"{code} | {test} | {seen} | {covered} |")
        totals[0] += len(file_rules)
        totals[1] += len(file_steps)
        totals[2] += code
        totals[3] += test
        totals[4] += both
        totals[5] += seen
    lines.append(f"| **All files** | {totals[0]} | {totals[1]} | {totals[2]} | "
                 f"{totals[3]} | {totals[5]} | {totals[4]}/{totals[0] - totals[5]} "
                 f"({share(totals[4], totals[0] - totals[5], '.0%')}) |")
    lines.append("")
    lines += [
        "## 4. Traceability matrix",
        "",
        "Every REQ of the registry, grouped by feature file. Code and Tests list "
        f"the `file:line` sites of the bare REQ tags (at most {REF_LIMIT} each, "
        "the rest hidden); an alias rule (section 1) lists the sites of the "
        "rules it inherits from; `visual` under Tests marks a rule checked by "
        "eye and `measured` one checked by a script; a rule with no site is a gap listed in section 1. Open and paused steps carry no code by definition.",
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
            tests = ("visual" if rid in visual else "measured" if rid in measured
                     else refs_cell(site["test"]))
            lines.append(f"| {rid} | Implemented | {md_cell(summary, SUMMARY_LIMIT)} | "
                         f"{refs_cell(site['impl'])} | {tests} |")
        for rid in [r for r in sorted(steps) if steps[r][0] == name]:
            _, status, title = steps[rid]
            lines.append(f"| {rid} | {status} | {md_cell(title, SUMMARY_LIMIT)} | — | — |")
        lines.append("")
    return "\n".join(lines).rstrip("\n") + "\n", len(no_test)


def main() -> int:
    parser = argparse.ArgumentParser(description="The traceability report.")
    parser.add_argument("--check", action="store_true",
                        help="only check that the report is current")
    parser.add_argument("--max-gaps", type=int, metavar="N",
                        help="fail when more than N testable rules have no test")
    args = parser.parse_args()
    root = pathlib.Path(__file__).resolve().parent.parent
    report, test_gaps = build_report(root)
    if args.max_gaps is not None and test_gaps > args.max_gaps:
        print(f"{test_gaps} testable rules have no test tag, at most "
              f"{args.max_gaps} may: add the missing test, or a marker when "
              "no test can check the rule", file=sys.stderr)
        return 1
    path = root / REPORT
    if args.check:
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