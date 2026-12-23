"""Locate optional artist sources and local previews outside the build tree."""
import os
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
