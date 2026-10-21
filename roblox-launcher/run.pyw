# Double-click to start HyperStrap without a console window (needs Python 3.10+).
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

from hyperstrap.__main__ import main

main()
