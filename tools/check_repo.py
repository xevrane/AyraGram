#!/usr/bin/env python3
"""Quick checks that need no build. Run from anywhere: python tools/check_repo.py"""

import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
MAX_BYTES = 20 * 1024 * 1024
problems = []


def git(*args):
    return subprocess.run(
        ["git", "-C", str(ROOT), *args], capture_output=True, check=True
    ).stdout.decode("utf-8")


def tracked():
    """Paths of normal files and of submodules."""
    files, modules = [], []
    for entry in git("ls-files", "-s", "-z").split("\0"):
        if entry:
            info, path = entry.split("\t", 1)
            (modules if info.startswith("160000") else files).append(path)
    return files, modules


def check_files(files):
    private = re.compile(
        r"(^|/)(tdata/|\.env($|\.)|ayradata\.db|ayra_settings\.json|key_datas$)")
    for path in files:
        if private.search(path):
            problems.append(f"{path}: private file, do not commit it")
        full = ROOT / path
        if full.is_file() and full.stat().st_size > MAX_BYTES:
            problems.append(f"{path}: larger than {MAX_BYTES >> 20} MB")


def check_secrets(files):
    rules = {
        "private key": re.compile(rb"-----BEGIN [A-Z ]*PRIVATE KEY-----"),
        "access token": re.compile(
            rb"\b(gh[pousr]_[A-Za-z0-9]{36}|github_pat_[A-Za-z0-9_]{60,})"),
        "Telegram api_hash": re.compile(
            rb"API_HASH[\"']?\s*[=:]\s*[\"']?[0-9a-f]{32}\b"),
    }
    text = {".md", ".txt", ".cmake", ".cpp", ".h", ".py", ".sh", ".bat",
            ".yml", ".yaml", ".json", ".toml", ".ps1"}
    for path in files:
        full = ROOT / path
        if full.suffix.lower() not in text or not full.is_file():
            continue
        data = full.read_bytes()
        for name, rule in rules.items():
            if rule.search(data):
                problems.append(f"{path}: looks like it contains a {name}")


def check_sources():
    """Every file listed in nice_target_sources(Telegram ...) exists."""
    text = (ROOT / "Telegram/CMakeLists.txt").read_text(encoding="utf-8")
    # Listed for store builds only, and not part of this repository.
    store_only = {"platform/win/windows_start_task.cpp",
                  "platform/win/windows_start_task.h"}
    found = 0
    for block in re.findall(
            r"nice_target_sources\(Telegram \$\{src_loc\}(.*?)\n\)", text, re.S):
        for line in block.splitlines():
            name = line.split("#")[0].strip()
            if re.fullmatch(r"[\w./-]+\.(cpp|h|mm|c|style)", name):
                found += 1
                exists = (ROOT / "Telegram/SourceFiles" / name).is_file()
                if not exists and name not in store_only:
                    problems.append(f"Telegram/CMakeLists.txt: missing {name}")
    if found < 1000:
        problems.append("Telegram/CMakeLists.txt: source list was not understood")
    return found


def check_texts():
    path = "Telegram/Resources/langs/lang.strings"
    seen = set()
    for key in re.findall(
            r'^"([^"]+)"\s*=', (ROOT / path).read_text(encoding="utf-8"), re.M):
        if key in seen:
            problems.append(f"{path}: {key} is there twice")
        seen.add(key)
    return len(seen)


def check_submodules(modules):
    listed = set(re.findall(
        r"^\s*path\s*=\s*(\S+)", (ROOT / ".gitmodules").read_text(), re.M))
    for path in sorted(listed ^ set(modules)):
        problems.append(f"{path}: .gitmodules and the submodule do not match")


files, modules = tracked()
check_files(files)
check_secrets(files)
sources = check_sources()
texts = check_texts()
check_submodules(modules)

for problem in problems:
    print("ERROR", problem)
print(f"{len(files)} files, {sources} sources, {texts} texts, "
      f"{len(modules)} submodules, {len(problems)} problems")
sys.exit(1 if problems else 0)
