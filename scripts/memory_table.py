#!/usr/bin/env python3
"""Pretty-print linker memory usage, ELF sections and stack usage tables."""

from __future__ import annotations

import re
from dataclasses import dataclass
from typing import Sequence

_RESET = "\033[0m"
_BOLD = "\033[1m"
_DIM = "\033[2m"
_CYAN = "\033[36m"
_GREEN = "\033[32m"
_YELLOW = "\033[33m"
_RED = "\033[31m"

# Matches lines like:  "             RAM:        7360 B        32 KB     22.46%"
RE_DATA = re.compile(r"^\s*(\w+):\s+(\d+)\s+(\w+)\s+(\d+)\s+(\w+)\s+([\d.]+)%")

_BAR_WIDTH = 20
_UNIT_BYTES = {
    "B": 1,
    "KB": 1024,
    "MB": 1024**2,
    "GB": 1024**3,
}

_MAX_FUNCTION_LEN = 38
_MAX_LOCATION_LEN = 32


@dataclass(frozen=True)
class SectionRow:
    name: str
    region: str
    address: int
    size: int
    share_pct: float | None = None


@dataclass(frozen=True)
class StackRow:
    function: str
    location: str
    frame_bytes: int
    kind: str


def parse_used_bytes(raw_lines: Sequence[str]) -> dict[str, int]:
    """Return memory region name -> used bytes from --print-memory-usage lines."""
    result: dict[str, int] = {}
    for line in raw_lines:
        m = RE_DATA.match(line)
        if not m:
            continue
        unit_mult = _UNIT_BYTES.get(m.group(3).upper(), 1)
        result[m.group(1)] = int(m.group(2)) * unit_mult
    return result


def _paint(enabled: bool, code: str, text: str) -> str:
    return f"{code}{text}{_RESET}" if enabled else text


def _pct_color(pct: float) -> str:
    if pct < 60.0:
        return _GREEN
    if pct < 80.0:
        return _YELLOW
    return _RED


def _bar(pct: float) -> str:
    filled = round(pct / 100.0 * _BAR_WIDTH)
    return "█" * filled + "░" * (_BAR_WIDTH - filled)


def _border(widths: Sequence[int], left: str, mid: str, right: str,
            color: bool) -> str:
    inner = mid.join("─" * (w + 2) for w in widths)
    return _paint(color, _BOLD + _CYAN, f"{left}{inner}{right}")


def _titled_border(widths: Sequence[int], title: str, color: bool) -> str:
    total_inner = sum(w + 2 for w in widths) + max(0, len(widths) - 1)
    prefix = f"─ {title} "
    fill = "─" * max(0, total_inner - len(prefix))
    return _paint(color, _BOLD + _CYAN, f"┌{prefix}{fill}┐")


def _join_cells(cells: Sequence[str], widths: Sequence[int],
                aligns: Sequence[str], color: bool,
                styles: Sequence[str | None] | None = None) -> str:
    parts: list[str] = []
    for i, (cell, width, align) in enumerate(zip(cells, widths, aligns)):
        if align == "l":
            padded = f" {cell:<{width}} "
        elif align == "r":
            padded = f" {cell:>{width}} "
        else:
            padded = f" {cell:^{width}} "
        style = styles[i] if styles else None
        if style:
            padded = _paint(color, style, padded)
        parts.append(_paint(color, _CYAN, "│") + padded)
    return "".join(parts) + _paint(color, _CYAN, "│")


def _shorten(text: str, max_len: int) -> str:
    if len(text) <= max_len:
        return text
    return text[: max_len - 1] + "…"


def render(raw_lines: list[str], origins: dict[str, str] | None = None,
           color: bool = True) -> None:
    """Parse raw memory-region lines and print a formatted table.

    If *origins* is provided (region_name -> hex_address string), an Origin
    column is inserted between Region and Used.
    """
    entries: list[tuple] = []
    for line in raw_lines:
        m = RE_DATA.match(line)
        if m:
            entries.append((
                m.group(1),         # region name
                int(m.group(2)),    # used size
                m.group(3),         # used unit
                int(m.group(4)),    # total size
                m.group(5),         # total unit
                float(m.group(6)),  # percent
            ))
    if not entries:
        return

    orig_strs = [origins.get(e[0], "—") for e in entries] if origins else None
    used_strs = [f"{e[1]} {e[2]}" for e in entries]
    total_strs = [f"{e[3]} {e[4]}" for e in entries]
    pct_strs = [f"{e[5]:.1f}%" for e in entries]

    w_r = max(len("Region"), *(len(e[0]) for e in entries))
    w_o = max(len("Origin"), *(len(s) for s in orig_strs)) if orig_strs else 0
    w_u = max(len("Used"), *(len(s) for s in used_strs))
    w_t = max(len("Total"), *(len(s) for s in total_strs))
    w_p = max(len("Usage"), *(len(s) for s in pct_strs))
    iw_bp = _BAR_WIDTH + 1 + w_p

    widths = [w_r] + ([w_o] if orig_strs else []) + [w_u, w_t, iw_bp]

    print(_titled_border(widths, "Memory regions", color))
    header_cells = ["Region"] + (["Origin"] if orig_strs else []) + \
        ["Used", "Total", f"{'Usage':^{iw_bp}}"]
    header_aligns = ["l"] + (["r"] if orig_strs else []) + ["r", "r", "c"]
    header_styles = [_BOLD + _CYAN] * len(widths)
    print(_join_cells(header_cells, widths, header_aligns, color, header_styles))
    print(_border(widths, "├", "┼", "┤", color))

    for i, (region, _, _, _, _, pct) in enumerate(entries):
        row = [region]
        if orig_strs:
            row.append(orig_strs[i])
        row += [used_strs[i], total_strs[i], f"{_bar(pct)} {pct_strs[i]}"]
        styles: list[str | None] = [_BOLD]
        if orig_strs:
            styles.append(None)
        styles += [None, None, _pct_color(pct)]
        print(_join_cells(row, widths, header_aligns, color, styles))

    print(_border(widths, "└", "┴", "┘", color))
    print()


def render_sections(rows: Sequence[SectionRow], color: bool = True) -> None:
    """Print allocated ELF sections with region placement, address and size."""
    if not rows:
        return

    headers = ["Section", "Region", "Address", "Size", "Share"]
    aligns = ["l", "l", "l", "r", "r"]
    cells_rows = [
        [
            row.name,
            row.region,
            f"0x{row.address:08X}",
            f"{row.size} B",
            f"{row.share_pct:.1f}%" if row.share_pct is not None else "—",
        ]
        for row in rows
    ]
    widths = [
        max(len(headers[i]), *(len(cells[i]) for cells in cells_rows))
        for i in range(len(headers))
    ]

    print(_titled_border(widths, "Sections", color))
    print(_join_cells(headers, widths, aligns, color,
                      [_BOLD + _CYAN] * len(headers)))
    print(_border(widths, "├", "┼", "┤", color))
    for cells in cells_rows:
        print(_join_cells(cells, widths, aligns, color))
    print(_border(widths, "└", "┴", "┘", color))
    print()


def render_stack_usage(rows: Sequence[StackRow], total_count: int,
                       dynamic: Sequence[StackRow],
                       reserved_stack: int | None,
                       color: bool = True, title: str = "Stack usage") -> None:
    """Print the largest stack frames and dynamic-stack warnings."""
    if not rows:
        return

    headers = ["Function", "Location", "Frame", "Kind"]
    aligns = ["l", "l", "r", "l"]
    cells_rows = [
        [
            _shorten(row.function, _MAX_FUNCTION_LEN),
            _shorten(row.location, _MAX_LOCATION_LEN),
            f"{row.frame_bytes} B",
            row.kind,
        ]
        for row in rows
    ]
    widths = [
        max(len(headers[i]), *(len(cells[i]) for cells in cells_rows))
        for i in range(len(headers))
    ]

    print(_titled_border(widths, title, color))
    print(_join_cells(headers, widths, aligns, color,
                      [_BOLD + _CYAN] * len(headers)))
    print(_border(widths, "├", "┼", "┤", color))
    for row, cells in zip(rows, cells_rows):
        styles = [None, None, None, None]
        if row.kind.startswith("dynamic"):
            styles[3] = _BOLD + _YELLOW
        print(_join_cells(cells, widths, aligns, color, styles))
    print(_border(widths, "└", "┴", "┘", color))

    footer = [f"functions: {total_count}"]
    if reserved_stack is not None:
        footer.append(f"main stack reserve: {reserved_stack} B")
    print("  " + _paint(color, _DIM, " · ".join(footer)))
    for row in dynamic:
        print("  " + _paint(
            color, _YELLOW,
            f"⚠ dynamic stack: {row.function} ({row.frame_bytes} B)",
        ))
    print()
