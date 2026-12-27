"""Private, automatically cleaned scratch space on the checkout's drive."""
import os
from pathlib import Path
from tempfile import TemporaryDirectory


ROOT = Path(__file__).resolve().parents[1]
_TEMP_VARS = ("TMPDIR", "TMP", "TEMP")


def scratch(prefix, *, root=ROOT):
    """Return a TemporaryDirectory. Never fall back to the system temp drive."""
    if not prefix or any(c in prefix for c in "/\\:"):
        raise ValueError("Expected a scratch directory name prefix")
    base = Path(root).resolve()/"build"/"qa-temp"
    # A linked build directory or junction can silently put a large bake
    # back on the system drive. Check before creating anything underneath.
    if base.resolve() != base:
        raise OSError(f"Refusing linked scratch directory {base}")
    base.mkdir(parents=True, exist_ok=True)
    return TemporaryDirectory(prefix=prefix, dir=base)


def scratch_env(work):
    """Point child compilers and helpers at this job without changing the parent."""
    env = os.environ.copy()
    env.update(dict.fromkeys(_TEMP_VARS, str(Path(work).resolve())))
    if os.name == "posix" and env.get("WSL_DISTRO_NAME"):
        # Some bakers launch Windows Python for NumPy. WSLENV's /p
        # translates a mounted project path to its native Windows path.
        keep = [item for item in env.get("WSLENV", "").split(":")
                if item and item.partition("/")[0].upper() not in _TEMP_VARS]
        env["WSLENV"] = ":".join(keep + [key+"/p" for key in _TEMP_VARS])
    return env
