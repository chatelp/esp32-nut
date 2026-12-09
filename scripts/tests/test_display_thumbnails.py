"""Unit tests of scripts/display_thumbnails.py.

Run from the project root: python -m unittest discover -s scripts/tests -v
"""
import os
import struct
import sys
import unittest
import zlib

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import display_thumbnails  # noqa: E402


def chunks(png):
    pos = 8
    while pos < len(png):
        length, = struct.unpack(">I", png[pos:pos + 4])
        kind = png[pos + 4:pos + 8]
        yield kind, png[pos + 8:pos + 8 + length]
        pos += 12 + length


class PngTest(unittest.TestCase):
    def test_one_bit_palette_image_of_the_frame(self):
        rows = [bytes([0x80] + [0] * 15)] + [bytes(16)] * 63
        png = display_thumbnails.png_1bit(rows)
        self.assertEqual(png[:8], b"\x89PNG\r\n\x1a\n")
        found = dict(chunks(png))
        width, height, depth, colour = struct.unpack(">IIBB", found[b"IHDR"][:10])
        self.assertEqual((width, height, depth, colour), (128, 64, 1, 3))
        self.assertEqual(len(found[b"PLTE"]), 6)
        raw = zlib.decompress(found[b"IDAT"])
        self.assertEqual(len(raw), 64 * 17)
        self.assertEqual(raw[:2], b"\x00\x80")  # filter none, then the first row

    def test_parse_frames_from_the_renderer_output(self):
        text = "network\n" + "\n".join(["00" * 16] * 64) + "\n"
        frames = display_thumbnails.parse_frames(text)
        self.assertEqual(list(frames), ["network"])
        self.assertEqual(len(frames["network"]), 64)
        self.assertEqual(frames["network"][0], bytes(16))


class CssBlockTest(unittest.TestCase):
    def test_replaces_the_marked_block_only(self):
        css = "a { }\n/* display-thumbs:begin */\nold\n/* display-thumbs:end */\nb { }\n"
        out = display_thumbnails.replace_block(css, ".x { }\n")
        self.assertEqual(out, "a { }\n/* display-thumbs:begin */\n.x { }\n/* display-thumbs:end */\nb { }\n")

    def test_appends_the_block_when_missing(self):
        out = display_thumbnails.replace_block("a { }\n", ".x { }\n")
        self.assertEqual(out, "a { }\n/* display-thumbs:begin */\n.x { }\n/* display-thumbs:end */\n")

    def test_one_rule_per_screen(self):
        rows = [bytes(16)] * 64
        css = display_thumbnails.css_rules({"vu": rows})
        self.assertTrue(css.startswith(".display-thumb-vu { background-image: url(data:image/png;base64,"))
        self.assertTrue(css.endswith("); }\n"))


if __name__ == "__main__":
    unittest.main()
