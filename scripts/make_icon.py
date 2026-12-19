#!/usr/bin/env python3
"""Generate the 白色相簿 launcher icon: white snowflake on the suite-wide blue."""

from pathlib import Path
import subprocess
import tempfile

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
RES = ROOT / "android" / "app" / "src" / "main" / "res"
SVG = Path(__file__).resolve().parent / "icon-snowflake.svg"
BACKGROUND = (0, 161, 214, 255)
SIZE = 1024


def render_mark():
    with tempfile.TemporaryDirectory(prefix="wa1-icon-") as tmp:
        png = Path(tmp) / "snowflake.png"
        subprocess.run(
            ["rsvg-convert", "-w", "760", "-h", "760", "-o", str(png), str(SVG)],
            check=True,
        )
        return Image.open(png).convert("RGBA")


def save_resized(image, path, size):
    path.parent.mkdir(parents=True, exist_ok=True)
    image.resize((size, size), Image.Resampling.LANCZOS).save(path)


def main():
    mark = render_mark()
    foreground = Image.new("RGBA", (SIZE, SIZE), (0, 0, 0, 0))
    foreground.alpha_composite(mark, ((SIZE - mark.width) // 2, (SIZE - mark.height) // 2))
    save_resized(foreground, RES / "drawable-nodpi" / "ic_launcher_foreground.png", 512)

    legacy = Image.new("RGBA", (SIZE, SIZE), BACKGROUND)
    legacy.alpha_composite(mark, ((SIZE - mark.width) // 2, (SIZE - mark.height) // 2))
    sizes = {
        "mipmap-mdpi": 48,
        "mipmap-hdpi": 72,
        "mipmap-xhdpi": 96,
        "mipmap-xxhdpi": 144,
        "mipmap-xxxhdpi": 192,
    }
    for folder, size in sizes.items():
        save_resized(legacy, RES / folder / "ic_launcher.png", size)


if __name__ == "__main__":
    main()
