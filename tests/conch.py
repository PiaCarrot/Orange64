"""Capture both shell locations and pickup poses on the console renderer."""
from pathlib import Path
import sys
import n64
from record import save_picture

dest=Path(sys.argv[1])
dest.mkdir(exist_ok=True,parents=True)
n64.start('Conch.z64')
try:
    for shot in range(10):
        for k in range(180 if not shot else 42):
            frame=n64.advance({7} if shot and k<12 else set())
        save_picture(dest/(str(shot)+'.png'),frame)
finally:
    n64.finish()
