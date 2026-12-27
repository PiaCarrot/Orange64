"""Locate optional artist sources and local previews outside the build tree."""
import os
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
ARCHIVE = Path(os.environ.get("IW_ARCHIVE") or ROOT.with_name("IslandWalker64-Archive")).expanduser().resolve()


def library(path):
    """Honor explicit archives, while supporting older in-tree workspaces."""
    local = ROOT / path
    archived = ARCHIVE / path
    if archived.exists() or not local.exists() or os.environ.get("IW_ARCHIVE"):
        return archived
    return local


def preview_root():
    """Keep new drafts separate from the published gallery and old exports."""
    if os.environ.get("IW_ARCHIVE") or ARCHIVE.is_dir():
        return ARCHIVE / "build" / "previews"
    return ROOT / "build"


def optional_sdk(path):
    """Prefer a locally installed development tool, then the shared archive."""
    local = ROOT / ".sdk" / path
    return local if local.exists() else ARCHIVE / ".sdk" / path


def use_sdk_packages(folder):
    """Keep project scripts ahead of the optional SDK's Python packages."""
    directory = optional_sdk(folder)
    if directory.is_dir() and str(directory) not in sys.path:
        # The synth distribution also contains its own audition.py.
        tools = str(ROOT / "tools")
        index = sys.path.index(tools) + 1 if tools in sys.path else 1
        sys.path.insert(index, str(directory))
