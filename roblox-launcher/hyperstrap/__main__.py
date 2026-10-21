"""Entry point.

  hyperstrap                      -> main window
  hyperstrap "roblox-player:1+…"  -> launched by the browser: prepare and start the game
"""
import logging
import sys

from . import paths


def main(argv=None) -> None:
    argv = sys.argv[1:] if argv is None else argv
    paths.ensure_dirs()
    logging.basicConfig(filename=paths.LOGS / "hyperstrap.log", level=logging.INFO,
                        format="%(asctime)s %(levelname)s %(message)s", encoding="utf-8")

    from . import gui
    uri = next((a for a in argv if a.lower().startswith(("roblox:", "roblox-player:"))), "")
    if uri:
        gui.LaunchWindow(uri).mainloop()
    else:
        gui.App().mainloop()


if __name__ == "__main__":
    main()
