#!/usr/bin/env python3
"""
Firmware build script for robot-ace project.
Parses key=value build arguments, translates them into CMake -D flags,
and runs the appropriate CMake configure + build commands.

Usage:
    fw_builder.py rebuild preset=b_g431b_esc1_r0c0 target=app tag=prd bsp=0 opt=1 [verbose=1]
    fw_builder.py build preset=b_g431b_esc1_r0c0 target=app tag=prd bsp=0 opt=1
    fw_builder.py clean preset=b_g431b_esc1_r0c0
    fw_builder.py configure preset=b_g431b_esc1_r0c0
"""

from __future__ import annotations

import os
import re
import shlex
import subprocess
import sys
from dataclasses import dataclass
from pathlib import Path
from time import time

from memory_table import (
    RE_DATA as _RE_MEMORY_DATA,
    SectionRow,
    StackRow,
    parse_used_bytes,
    render as _render_memory,
    render_sections as _render_sections,
    render_stack_usage as _render_stack_usage,
)
from tqdm import tqdm

# Windows consoles can default to a legacy code page (e.g. cp1251) that
# can't encode the box-drawing/block characters used in the memory table;
# force UTF-8 output so that doesn't crash the build.
for _stream in (sys.stdout, sys.stderr):
    try:
        _stream.reconfigure(encoding="utf-8", errors="replace")
    except (AttributeError, ValueError):
        pass

ROOT_DIR = Path(__file__).resolve().parent.parent
BUILD_BASE_DIR = ROOT_DIR / "build"
ARTIFACTS_DIR = ROOT_DIR / "artifacts"


class C:
    RED    = "\033[31m"
    YELLOW = "\033[33m"
    CYAN   = "\033[36m"
    GREEN  = "\033[32m"
    BLUE   = "\033[34m"
    WHITE  = "\033[37m"
    DIM    = "\033[2m"
    BOLD   = "\033[1m"
    RESET  = "\033[0m"


COLOR = sys.stdout.isatty() and os.environ.get("NO_COLOR", "") == ""

# Mapping: build-arg key -> CMake cache variable name that will be
# passed via -D and will appear as a preprocessor macro in C code.
# Values are forwarded verbatim unless a transformer function is applied.
ARG_TO_CMAKE_DEFINE: dict[str, str] = {
    "tag":      "FW_TAG",    # prd / dev
    "bsp":      "FW_BSP",
    "target":   "FW_TARGET",  # app / boot
    "opt":      "FW_OPT",     # 0 = -Og (debug), 1 = -O1
}

_RE_ERROR    = re.compile(r"\berror:", re.IGNORECASE)
_RE_WARNING  = re.compile(r"\bwarning:", re.IGNORECASE)
_RE_NOTE     = re.compile(r"\bnote:", re.IGNORECASE)
_RE_FAILED   = re.compile(r"^FAILED:")
_RE_PROGRESS = re.compile(r"^\[(\s*\d+)/(\s*\d+)\]\s*")

_RE_NOISE = (
    re.compile(r"^Re-checking globbed directories\.\.\.$"),
    re.compile(r"^Scanning .* for CXX dependencies$"),
    re.compile(r"^Generating CXX dyndep file .*$"),
    re.compile(r"^Linking C(?:XX)? static library .*$"),
    re.compile(r"^Cleaning all built files\.\.\.$"),
    re.compile(r"^Cleaning\.\.\. \d+ files\.$"),
)

_RE_LD_REGION = re.compile(
    r"^\s*(\w+)\s*(?:\([^)]*\)\s*)?:\s*ORIGIN\s*=\s*(0x[0-9a-fA-F]+)\s*,\s*"
    r"LENGTH\s*=\s*(0x[0-9a-fA-F]+|\d+)",
    re.IGNORECASE,
)
_RE_MIN_STACK = re.compile(r"_Min_Stack_Size\s*=\s*(0x[0-9a-fA-F]+|\d+)")
_RE_OBJDUMP_SECTION = re.compile(
    r"^\s*\d+\s+(\S+)\s+([0-9a-fA-F]+)\s+([0-9a-fA-F]+)\s+"
    r"([0-9a-fA-F]+)\s+([0-9a-fA-F]+)\s+"
)
_RE_STACK_LOC = re.compile(r"^(.*):(\d+):(\d+):(.+)$")

_GIT_INFO: tuple[str, str] | None = None


def _paint(code: str, text: str) -> str:
    return f"{code}{text}{C.RESET}" if COLOR else text


def colorize_line(line: str) -> str:
    if not COLOR:
        return line
    if _RE_FAILED.match(line):
        return C.BOLD + C.RED + line + C.RESET
    if _RE_ERROR.search(line):
        return C.RED + line + C.RESET
    if _RE_WARNING.search(line):
        return C.YELLOW + line + C.RESET
    if _RE_NOTE.search(line):
        return C.DIM + line + C.RESET
    if _RE_PROGRESS.match(line):
        return C.DIM + line + C.RESET
    return line


def _is_noise(line: str) -> bool:
    stripped = line.strip()
    return any(p.match(stripped) for p in _RE_NOISE)


def parse_args(raw: list[str]) -> tuple[dict[str, str], bool]:
    """Parse key=value arguments and verbose flags."""
    result: dict[str, str] = {}
    verbose = False
    for item in raw:
        if item in ("-v", "--verbose"):
            verbose = True
            continue
        if "=" in item:
            k, v = item.split("=", 1)
            k = k.strip()
            v = v.strip()
            if k in ("verbose", "v"):
                verbose = v.lower() in ("1", "true", "yes", "on")
            else:
                result[k] = v
        else:
            print(_paint(C.YELLOW, f"Warning: ignoring argument without '=': {item!r}"))
    return result, verbose


def get_preset(args: dict[str, str]) -> str:
    preset = args.get("preset")
    if not preset:
        print(_paint(C.RED, "Error: 'preset' argument is required (e.g. preset=b_g431b_esc1_r0c0)"))
        sys.exit(1)
    return preset


def build_cmake_defines(args: dict[str, str]) -> list[str]:
    """Translate build arguments into CMake -DKEY=VALUE flags."""
    defines: list[str] = []
    for arg_key, cmake_var in ARG_TO_CMAKE_DEFINE.items():
        val = args.get(arg_key)
        if val is not None:
            defines.append(f"-D{cmake_var}={val}")
    return defines


@dataclass
class BuildConfig:
    preset: str
    target: str
    tag: str
    bsp: str
    opt: str
    mcu: str
    board: str
    variant: str
    project_name: str
    version: str
    git_hash: str
    git_branch: str

    @property
    def platform(self) -> str:
        return f"{self.board}_{self.variant}"


@dataclass
class _StackEntry:
    function: str
    file: str
    line: int
    frame: int
    kind: str


def _read_cmake_cache(build_dir: Path) -> dict[str, str]:
    cache: dict[str, str] = {}
    path = build_dir / "CMakeCache.txt"
    if not path.exists():
        return cache
    try:
        with path.open(encoding="utf-8", errors="replace") as f:
            for line in f:
                line = line.strip()
                if not line or line.startswith(("#", "//")):
                    continue
                if "=" not in line or ":" not in line:
                    continue
                key = line.split(":", 1)[0]
                cache[key] = line.split("=", 1)[1]
    except OSError:
        pass
    return cache


def _git_info() -> tuple[str, str]:
    global _GIT_INFO
    if _GIT_INFO is not None:
        return _GIT_INFO
    try:
        rev = subprocess.run(
            ["git", "rev-parse", "--short=6", "HEAD"],
            cwd=ROOT_DIR, capture_output=True, text=True, check=False,
        )
        branch = subprocess.run(
            ["git", "rev-parse", "--abbrev-ref", "HEAD"],
            cwd=ROOT_DIR, capture_output=True, text=True, check=False,
        )
        hash_str = rev.stdout.strip() if rev.returncode == 0 else ""
        branch_str = branch.stdout.strip() if branch.returncode == 0 else ""
    except OSError:
        hash_str, branch_str = "", ""
    _GIT_INFO = (hash_str, branch_str)
    return _GIT_INFO


def _resolve_config(command: str, args: dict[str, str],
                    cache: dict[str, str]) -> BuildConfig:
    preset = get_preset(args)

    def effective(arg_key: str, cache_key: str, default: str) -> str:
        # Plain `build` reuses the cached configure result and ignores flags.
        if command == "build" and cache_key in cache:
            return cache[cache_key] or default
        return args.get(arg_key, cache.get(cache_key, default)) or default

    if command in ("build", "rebuild"):
        target = args.get("target", "app")
    else:
        target = args.get("target", cache.get("FW_TARGET", "app")) or "app"
    tag = effective("tag", "FW_TAG", "prd")
    bsp = effective("bsp", "FW_BSP", "0")
    opt = effective("opt", "FW_OPT", "0")
    mcu = cache.get("FW_MCU", "stm32g431")
    board = cache.get("FW_BOARD", "b_g431b_esc1")
    variant = cache.get("FW_BOARD_VARIANT", "r0c0")
    project_name = cache.get("CMAKE_PROJECT_NAME", "ace")
    version = cache.get("CMAKE_PROJECT_VERSION", "1.0.0")
    git_hash, git_branch = _git_info()

    return BuildConfig(
        preset=preset,
        target=target,
        tag=tag,
        bsp=bsp,
        opt=opt,
        mcu=mcu,
        board=board,
        variant=variant,
        project_name=project_name,
        version=version,
        git_hash=git_hash,
        git_branch=git_branch,
    )


def _manual_commands(cfg: BuildConfig, command: str) -> list[str]:
    exe = Path(sys.executable)
    try:
        exe_str = exe.relative_to(ROOT_DIR).as_posix()
    except ValueError:
        exe_str = str(exe)

    python_parts = [shlex.quote(exe_str), "scripts/fw_builder.py", command]
    if command == "clean":
        python_parts.append(f"preset={cfg.preset}")
    else:
        python_parts += [
            f"preset={cfg.preset}",
            f"target={cfg.target}",
            f"tag={cfg.tag}",
            f"bsp={cfg.bsp}",
            f"opt={cfg.opt}",
        ]
    lines = [" ".join(python_parts)]

    defs = " ".join([
        shlex.quote(f"-DFW_TAG={cfg.tag}"),
        shlex.quote(f"-DFW_BSP={cfg.bsp}"),
        shlex.quote(f"-DFW_TARGET={cfg.target}"),
        shlex.quote(f"-DFW_OPT={cfg.opt}"),
    ])
    if command in ("configure", "build", "rebuild"):
        lines.append(f"cmake --preset {shlex.quote(cfg.preset)} {defs}")
    if command in ("build", "rebuild"):
        try:
            build_rel = (BUILD_BASE_DIR / cfg.preset).relative_to(ROOT_DIR).as_posix()
        except ValueError:
            build_rel = str(BUILD_BASE_DIR / cfg.preset)
        lines.append(f"cmake --build {build_rel} --target {shlex.quote(cfg.target)}")
    return lines


def _print_header(cfg: BuildConfig, command: str) -> None:
    opt_flag = "-O1" if cfg.opt == "1" else "-Og"
    lto = "on" if cfg.opt == "1" else "off"
    git_part = f"git {cfg.git_hash}" if cfg.git_hash else "git unknown"
    if cfg.git_branch:
        git_part += f" ({cfg.git_branch})"
    title = (
        f"▶ {cfg.target} | preset={cfg.preset} | tag={cfg.tag} | "
        f"{opt_flag} | LTO={lto} | {git_part}"
    )
    print(_paint(C.BOLD + C.CYAN, title))
    print()
    print(_paint(C.DIM, "Manual run:"))
    for line in _manual_commands(cfg, command):
        print(f"  {line}")
    print()


def _print_stage(idx: int, total: int, name: str, ok: bool | None = None) -> None:
    label = f"[{idx}/{total}] {name}"
    if ok is None:
        print(label, flush=True)
        return
    mark = "✓" if ok else "✗"
    color = C.GREEN if ok else C.RED
    print(f"{label:<16} {_paint(color + C.BOLD, mark)}", flush=True)


def _run_buffered(cmd: list[str], cwd: Path, verbose: bool) -> tuple[int, list[str]]:
    if verbose:
        print(_paint(C.DIM, "Run: " + " ".join(cmd)), flush=True)
    process = subprocess.Popen(
        cmd,
        cwd=cwd,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
        errors="replace",
    )
    lines: list[str] = []
    for raw in process.stdout:
        line = raw.rstrip("\r\n")
        lines.append(line)
        if verbose:
            print(colorize_line(line), flush=True)
    process.wait()
    return process.returncode, lines


def _run_build(cmd: list[str], cwd: Path,
               verbose: bool) -> tuple[int, list[str], int]:
    if verbose:
        print(_paint(C.DIM, "Run: " + " ".join(cmd)), flush=True)
    process = subprocess.Popen(
        cmd,
        cwd=cwd,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
        errors="replace",
    )

    use_bar = (not verbose) and sys.stdout.isatty()
    pbar: tqdm | None = None
    memory_lines: list[str] = []
    warnings = 0
    in_memory_section = False

    for raw in process.stdout:
        line = raw.rstrip("\r\n")

        # Intercept memory-region output for table rendering after build
        if line.lstrip().startswith("Memory region"):
            in_memory_section = True
            continue
        if in_memory_section:
            if _RE_MEMORY_DATA.match(line):
                memory_lines.append(line)
                continue
            if not line.strip():
                continue
            in_memory_section = False

        m = _RE_PROGRESS.match(line)
        if m:
            current = int(m.group(1))
            total = int(m.group(2))
            rest = line[m.end():].strip()
            if verbose:
                print(colorize_line(line), flush=True)
                continue
            if current == 0:
                if rest and not _is_noise(rest):
                    print(colorize_line(rest), flush=True)
                continue
            if use_bar:
                if pbar is None:
                    pbar = tqdm(
                        total=total,
                        bar_format="{l_bar}{bar:60}{r_bar}",
                        colour="cyan",
                        file=sys.stdout,
                        dynamic_ncols=True,
                    )
                    pbar.n = current - 1
                    pbar.refresh()
                elif pbar.total != total:
                    pbar.total = total
                    pbar.refresh()
                if rest.startswith("Building "):
                    path = rest.split()[-1]
                    fname = path.rsplit("/", 1)[-1]
                    pbar.set_postfix_str(fname, refresh=False)
                pbar.update(1)
            continue

        is_warning = bool(_RE_WARNING.search(line))
        if verbose:
            if is_warning:
                warnings += 1
            print(colorize_line(line), flush=True)
            continue
        if not line.strip() or _is_noise(line):
            continue
        if is_warning:
            warnings += 1
        if pbar is not None:
            pbar.write(colorize_line(line))
        else:
            print(colorize_line(line), flush=True)

    rc = process.wait()
    if pbar is not None:
        if rc == 0:
            pbar.n = pbar.total
            pbar.refresh()
        pbar.close()
    return rc, memory_lines, warnings


def _read_linker_regions(ld: Path) -> dict[str, tuple[int, int]] | None:
    """Parse MEMORY block in a linker script, return region name -> (origin, length)."""
    try:
        regions: dict[str, tuple[int, int]] = {}
        with ld.open(encoding="utf-8", errors="replace") as f:
            for line in f:
                m = _RE_LD_REGION.match(line)
                if m:
                    regions[m.group(1)] = (int(m.group(2), 16), int(m.group(3), 0))
        return regions or None
    except OSError:
        return None


def _read_min_stack(ld: Path) -> int | None:
    try:
        text = ld.read_text(encoding="utf-8", errors="replace")
    except OSError:
        return None
    m = _RE_MIN_STACK.search(text)
    if not m:
        return None
    try:
        return int(m.group(1), 0)
    except ValueError:
        return None


def _read_elf_sections(elf: Path) -> list[dict]:
    """Return allocated sections from objdump -h with VMA/LMA/size."""
    try:
        out = subprocess.check_output(
            ["arm-none-eabi-objdump", "-h", str(elf)],
            stderr=subprocess.DEVNULL,
            text=True,
            errors="replace",
        )
    except (OSError, subprocess.CalledProcessError):
        return []

    sections: list[dict] = []
    pending: dict | None = None
    for line in out.splitlines():
        m = _RE_OBJDUMP_SECTION.match(line)
        if m:
            pending = {
                "name": m.group(1),
                "size": int(m.group(2), 16),
                "vma": int(m.group(3), 16),
                "lma": int(m.group(4), 16),
                "load": False,
            }
            continue
        if pending is not None:
            flags = line.strip()
            pending["load"] = "LOAD" in flags
            if "ALLOC" in flags and pending["size"] > 0:
                if not pending["load"]:
                    pending["lma"] = None
                sections.append(pending)
            pending = None
    sections.sort(key=lambda s: s["vma"])
    return sections


def _build_section_rows(sections: list[dict],
                        regions: dict[str, tuple[int, int]] | None,
                        used_by_region: dict[str, int]) -> list[SectionRow]:
    def find_region(addr: int | None) -> str | None:
        if addr is None or not regions:
            return None
        for name, (origin, length) in regions.items():
            if origin <= addr < origin + length:
                return name
        return None

    rows: list[SectionRow] = []
    for sec in sections:
        vma_region = find_region(sec["vma"])
        lma_region = find_region(sec["lma"]) if sec.get("lma") is not None else None
        if vma_region and lma_region and vma_region != lma_region:
            region_label = f"{vma_region} ← {lma_region}"
        else:
            region_label = vma_region or "—"
        used = used_by_region.get(vma_region) if vma_region else None
        share = (sec["size"] / used * 100.0) if used else None
        rows.append(SectionRow(
            name=sec["name"],
            region=region_label,
            address=sec["vma"],
            size=sec["size"],
            share_pct=share,
        ))
    return rows


def _function_key(func: str) -> str:
    """Reduce a .su / nm function string to its qualified name."""
    head = func.split("(", 1)[0].strip()
    tokens = head.split()
    return tokens[-1] if tokens else head


def _read_elf_symbol_keys(elf: Path) -> set[str] | None:
    try:
        out = subprocess.check_output(
            ["arm-none-eabi-nm", "-C", "--defined-only", str(elf)],
            stderr=subprocess.DEVNULL,
            text=True,
            errors="replace",
        )
    except (OSError, subprocess.CalledProcessError):
        return None
    keys: set[str] = set()
    for line in out.splitlines():
        parts = line.split(None, 2)
        if len(parts) < 3:
            continue
        key = _function_key(parts[2].strip())
        if key:
            keys.add(key)
    return keys or None


def _read_stack_usage(build_dir: Path,
                      elf: Path | None) -> list[_StackEntry]:
    # .su files are not cleaned by ninja and may be stale (another target or
    # removed sources), so keep only functions present in the final ELF.
    symbols = _read_elf_symbol_keys(elf) if elf and elf.exists() else None
    entries: dict[tuple[str, int, str], _StackEntry] = {}
    for su_path in sorted(build_dir.rglob("*.su")):
        obj_path = Path(str(su_path)[:-3] + ".obj")
        if not obj_path.exists():
            continue
        try:
            text = su_path.read_text(encoding="utf-8", errors="replace")
        except OSError:
            continue
        for line in text.splitlines():
            parts = line.split("\t")
            if len(parts) < 3:
                continue
            m = _RE_STACK_LOC.match(parts[0])
            if not m:
                continue
            try:
                frame = int(parts[1])
                line_no = int(m.group(2))
            except ValueError:
                continue
            file_name = m.group(1)
            func = m.group(4)
            if symbols is not None and _function_key(func) not in symbols:
                continue
            kind = parts[2].strip() or "static"
            key = (file_name, line_no, func)
            prev = entries.get(key)
            if prev is None or frame > prev.frame:
                entries[key] = _StackEntry(func, file_name, line_no, frame, kind)
            elif frame == prev.frame and "dynamic" in kind and "dynamic" not in prev.kind:
                entries[key] = _StackEntry(func, file_name, line_no, frame, kind)
    return sorted(entries.values(), key=lambda e: (-e.frame, e.function))


def _print_stack_usage(build_dir: Path, ld_path: Path, elf_path: Path,
                       verbose: bool) -> None:
    entries = _read_stack_usage(build_dir, elf_path)
    if not entries:
        return
    top_n = 20 if verbose else 5
    top = entries[:top_n]

    def location(e: _StackEntry) -> str:
        if verbose:
            return f"{e.file}:{e.line}"
        return f"{Path(e.file).name}:{e.line}"

    rows = [StackRow(e.function, location(e), e.frame, e.kind) for e in top]
    dynamic = [
        StackRow(e.function, location(e), e.frame, e.kind)
        for e in entries if e.kind.startswith("dynamic")
    ]
    reserved = _read_min_stack(ld_path)
    title = "Stack usage" if not rows else f"Stack usage (top {len(rows)})"
    _render_stack_usage(rows, len(entries), dynamic, reserved,
                        color=COLOR, title=title)


def _target_flat_path(cfg: BuildConfig, ext: str) -> Path:
    prefix = "fw" if cfg.target == "app" else "boot"
    return BUILD_BASE_DIR / f"{prefix}_{cfg.mcu}.{ext}"


def _rel_path(path: Path) -> str:
    try:
        return path.relative_to(ROOT_DIR).as_posix()
    except ValueError:
        return str(path)


def _print_artifacts(cfg: BuildConfig, verbose: bool) -> None:
    lines: list[str] = []
    for ext in ("bin", "hex", "elf"):
        path = _target_flat_path(cfg, ext)
        if not path.exists():
            continue
        size = f"  {path.stat().st_size} B" if ext == "bin" else ""
        lines.append(f"  {_rel_path(path)}{size}")

    stem = (
        f"{cfg.version}.{cfg.project_name}.{cfg.target}.{cfg.tag}."
        f"{cfg.platform}.{cfg.bsp}.{cfg.git_hash}"
    )
    artifact_bin = ARTIFACTS_DIR / f"{stem}.bin"
    if not artifact_bin.exists():
        candidates = sorted(ARTIFACTS_DIR.glob(
            f"*.{cfg.target}.{cfg.tag}.{cfg.platform}.{cfg.bsp}.*.bin"
        ))
        if candidates:
            artifact_bin = candidates[-1]
    if verbose:
        if artifact_bin.exists():
            base_stem = artifact_bin.name[:-len(".bin")]
            for ext in ("bin", "hex", "elf"):
                path = ARTIFACTS_DIR / f"{base_stem}.{ext}"
                if path.exists():
                    lines.append(f"  {_rel_path(path)}  {path.stat().st_size} B")
    elif artifact_bin.exists():
        lines.append(f"  {_rel_path(artifact_bin)}")

    if lines:
        print(_paint(C.BOLD, "Artifacts:"))
        for line in lines:
            print(line)


def _do_configure(args: dict[str, str], verbose: bool,
                  stage: tuple[int, int] | None = None) -> int:
    preset = get_preset(args)
    cmd = ["cmake", "--preset", preset] + build_cmake_defines(args)
    rc, lines = _run_buffered(cmd, ROOT_DIR, verbose)
    if stage:
        _print_stage(*stage, "Configure", ok=(rc == 0))
    if not verbose:
        if rc != 0:
            for line in lines:
                print(colorize_line(line))
        else:
            for line in lines:
                if line and not line.startswith("-- "):
                    print(colorize_line(line))
    return rc


def cmd_configure(args: dict[str, str], verbose: bool) -> int:
    return _do_configure(args, verbose, (1, 1))


def cmd_build(args: dict[str, str], verbose: bool,
              stage: tuple[int, int] | None = None) -> int:
    preset = get_preset(args)
    build_dir = BUILD_BASE_DIR / preset
    target_name = args.get("target", "app")

    if not (build_dir / "CMakeCache.txt").exists():
        if verbose:
            print(_paint(C.DIM, "CMakeCache.txt not found — running configure first"))
        rc = _do_configure(args, verbose, stage=None)
        if rc != 0:
            return rc

    cmd = ["cmake", "--build", str(build_dir), "--target", target_name]
    if stage:
        _print_stage(*stage, "Build")
    rc, memory_lines, warnings = _run_build(cmd, ROOT_DIR, verbose)
    if rc != 0:
        return rc

    cache = _read_cmake_cache(build_dir)
    cfg = _resolve_config("build", args, cache)
    ld_path = BUILD_BASE_DIR / f"{cfg.platform}_{cfg.target}_linker_script.ld"
    regions = _read_linker_regions(ld_path)
    origins = (
        {name: f"0x{origin:08X}" for name, (origin, _len) in regions.items()}
        if regions else None
    )

    if memory_lines:
        _render_memory(memory_lines, origins=origins, color=COLOR)
        elf_path = _target_flat_path(cfg, "elf")
        sections = _read_elf_sections(elf_path) if elf_path.exists() else []
        if sections:
            used_by_region = parse_used_bytes(memory_lines)
            rows = _build_section_rows(sections, regions, used_by_region)
            if rows:
                _render_sections(rows, color=COLOR)
        _print_stack_usage(build_dir, ld_path, elf_path, verbose)

    if warnings:
        print(_paint(C.BOLD + C.YELLOW, f"⚠ Warnings: {warnings}"))
        print()
    _print_artifacts(cfg, verbose)
    return 0


def cmd_clean(args: dict[str, str], verbose: bool,
              stage: tuple[int, int] | None = None) -> int:
    preset = get_preset(args)
    build_dir = BUILD_BASE_DIR / preset

    if not (build_dir / "CMakeCache.txt").exists():
        if verbose:
            print(_paint(C.YELLOW, f"Warning: nothing to clean: {build_dir} has no CMakeCache.txt"))
        if stage:
            _print_stage(*stage, "Clean", ok=True)
        return 0

    cmd = ["cmake", "--build", str(build_dir), "--target", "clean"]
    rc, lines = _run_buffered(cmd, ROOT_DIR, verbose)
    if stage:
        _print_stage(*stage, "Clean", ok=(rc == 0))
    if not verbose and rc != 0:
        for line in lines:
            print(colorize_line(line))

    for pattern in ("*.elf", "*.hex", "*.bin", "*.map"):
        for f in sorted(BUILD_BASE_DIR.glob(pattern)):
            f.unlink()
            if verbose:
                print(_paint(C.DIM, f"Removed: {f}"))
    for pattern in ("*.elf", "*.hex", "*.bin"):
        for f in sorted(ARTIFACTS_DIR.glob(pattern)):
            f.unlink()
            if verbose:
                print(_paint(C.DIM, f"Removed: {f}"))
    return rc


def cmd_rebuild(args: dict[str, str], verbose: bool) -> int:
    rc = _do_configure(args, verbose, (1, 3))
    if rc != 0:
        return rc
    rc = cmd_clean(args, verbose, (2, 3))
    if rc != 0:
        return rc
    return cmd_build(args, verbose, (3, 3))


def main() -> int:
    if len(sys.argv) < 2:
        print(_paint(C.RED, "Usage: fw_builder.py <command> [key=value ...]"))
        print(_paint(C.RED, "Commands: configure | build | clean | rebuild"))
        return 1

    command = sys.argv[1]
    if command not in ("configure", "build", "clean", "rebuild"):
        print(_paint(C.RED, f"Unknown command: {command!r}. Use: configure | build | clean | rebuild"))
        return 1

    args, verbose = parse_args(sys.argv[2:])
    preset = get_preset(args)

    if command == "clean":
        print(_paint(C.BOLD + C.CYAN, f"▶ clean | preset={preset}"))
        print()
    else:
        cache = _read_cmake_cache(BUILD_BASE_DIR / preset)
        cfg = _resolve_config(command, args, cache)
        _print_header(cfg, command)

    start = time()
    match command:
        case "configure":
            ret = cmd_configure(args, verbose)
        case "build":
            ret = cmd_build(args, verbose, (1, 1))
        case "clean":
            ret = cmd_clean(args, verbose, (1, 1))
        case "rebuild":
            ret = cmd_rebuild(args, verbose)
        case _:
            ret = 1

    elapsed = time() - start
    label = "Build" if command in ("build", "rebuild") else command.capitalize()
    if ret != 0:
        print(_paint(C.BOLD + C.RED, f"\n❌ {label} failed ({elapsed:.1f}s)"))
    else:
        print(_paint(C.BOLD + C.GREEN, f"\n✅ {label} succeeded in {elapsed:.1f}s"))
    return ret


if __name__ == "__main__":
    sys.exit(main())
