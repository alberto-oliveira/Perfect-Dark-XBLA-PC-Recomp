"""Look at a map in the browser, with its real light, and leave notes on it.

  python tools\\maps\\view.py tower                 a map in tools/maps/maps (its .map if there is one, else .py)
  python tools\\maps\\view.py path\\to\\some.map      any map file or script
  python tools\\maps\\view.py felicity              one of the game's own arenas, to compare

The page refreshes by itself when the map's file is saved. Ctrl+C here stops it.

For Claude:
  python tools\\maps\\view.py tower --notes [all]    print the notes (those not yet OK, or all)
  python tools\\maps\\view.py tower --answer 3 "text"
"""
import argparse
import os
import sys
import webbrowser

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from viewer import notes, server  # noqa: E402


def find(name):
    """A map's file from its name; an arena of the game stays a name."""
    if os.path.exists(name):
        return os.path.abspath(name)
    for ext in (".map", ".py"):
        p = os.path.join(HERE, "maps", name + ext)
        if os.path.exists(p):
            return p
    from viewer.stage import find_arena
    if find_arena(name):
        return name
    raise SystemExit(f"no map or arena called {name}")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("map")
    ap.add_argument("--port", type=int, default=8350)
    ap.add_argument("--no-browser", action="store_true", help="don't open the page")
    ap.add_argument("--notes", nargs="?", const="pending", help="print the notes")
    ap.add_argument("--answer", nargs=2, metavar=("NOTE", "TEXT"), help="answer a note")
    a = ap.parse_args()
    source = find(a.map)
    where = notes.folder(source)
    if a.notes:
        found = [n for n in notes.load_all(where) if a.notes == "all" or n["status"] != "ok"]
        print("\n".join(notes.describe(n) for n in found) or "no notes")
        print(f"pictures: {where}")
    elif a.answer:
        print(notes.describe(notes.update(where, a.answer[0], "claude", a.answer[1])))
    else:
        httpd, url = server.serve(source, a.port)
        print(f"{source}\n{url}  (Ctrl+C stops it)", flush=True)
        if not a.no_browser:
            webbrowser.open(url)
        try:
            httpd.serve_forever()
        except KeyboardInterrupt:
            pass


if __name__ == "__main__":
    main()
