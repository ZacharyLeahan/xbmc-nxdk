"""Render the Xbox boot artwork for the packaged Omega version."""
import io

from PIL import Image, ImageDraw, ImageFont


def render(root):
    fields = dict(line.split(maxsplit=1) for line in
                  (root / "version.txt").read_text(encoding="utf-8").splitlines()
                  if len(line.split(maxsplit=1)) == 2)
    version = fields["VERSION_CODE"]
    if fields.get("VERSION_TAG"):
        version += " " + fields["VERSION_TAG"]

    # Keep the upstream Omega emblem above a caption inside the 4:3 safe area.
    with Image.open(root / "media/splash.jpg") as upstream:
        art = upstream.convert("RGB").resize((1280, 720), Image.Resampling.LANCZOS)
    image = Image.new("RGB", art.size, (14, 14, 15))
    image.paste(art, (0, -74))
    fade = Image.new("L", (1, 105))
    fade.putdata([round(255 * i / 104) for i in range(105)])
    image.paste((14, 14, 15), (0, 468, 1280, 573), fade.resize((1280, 105)))
    ImageDraw.Draw(image).rectangle((0, 573, 1279, 719), fill=(14, 14, 15))

    draw = ImageDraw.Draw(image)
    face = str(root / "media/Fonts/arial.ttf")
    draw.text((640, 512), "Original Xbox", font=ImageFont.truetype(face, 44),
              anchor="mt", fill="white")
    draw.text((640, 578), f"Omega {version}", font=ImageFont.truetype(face, 28),
              anchor="mt", fill=(203, 211, 218))
    output = io.BytesIO()
    image.save(output, "JPEG", quality=94, subsampling=0)
    return output.getvalue()
