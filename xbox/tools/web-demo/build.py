"""Build the Omega web demo into dist/ (what Render serves).

python build.py [OUT]
Copies the page and writes intros.json from the console write-ups the Xbox
build uses, so both show the same text.
"""
import json
import shutil
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
INTROS = HERE.parents[1] / "port" / "xbmc" / "platform" / "xbox" / "filesystem" / "console-intros.json"


def main():
    out = Path(sys.argv[1]) if len(sys.argv) > 1 else HERE / "dist"
    out.mkdir(parents=True, exist_ok=True)
    for name in ("index.html", "style.css", "app.js"):
        shutil.copy2(HERE / name, out / name)
    intros = json.loads(INTROS.read_text(encoding="utf-8"))
    (out / "intros.json").write_text(json.dumps(intros, ensure_ascii=False), encoding="utf-8")
    print(f"built {out} ({len(intros)} console write-ups)")


if __name__ == "__main__":
    main()
