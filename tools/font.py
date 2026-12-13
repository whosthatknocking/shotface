"""Generate the checked-in, flash-resident alpha atlas. See docs/validation.md."""
import hashlib
from pathlib import Path
import struct
import freetype

source = Path(".local/barlow.ttf")
if hashlib.sha256(source.read_bytes()).hexdigest() != "bd299f4bc5b44d30be8d42e9bad3a5df7d66af1cd55d0ed72a8b8916360a1424":
    raise SystemExit("Expected Barlow Semi Condensed SemiBold from google/fonts")
face = freetype.Face(str(source))
sizes = (21, 26, 36, 82, 112, 160)
data = bytearray(len(sizes) * 128 * 4)
for index, size in enumerate(sizes):
    face.set_pixel_sizes(0, size)
    for ch in range(32, 127):
        if size > 36 and chr(ch) not in "0123456789-:.":
            continue
        face.load_char("°" if ch == ord("@") else chr(ch), freetype.FT_LOAD_RENDER)
        glyph = face.glyph
        bitmap = glyph.bitmap
        assert bitmap.pitch == bitmap.width
        struct.pack_into("<I", data, (index * 128 + ch) * 4, len(data))
        data.extend(struct.pack("<BBbbB", bitmap.width, bitmap.rows, glyph.bitmap_left,
                                glyph.bitmap_top, glyph.advance.x >> 6))
        data.extend(bitmap.buffer)
Path("firmware/font.bin").write_bytes(data)
