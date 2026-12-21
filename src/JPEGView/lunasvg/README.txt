LunaSVG + PlutoVG - SVG rendering library with text support
==========================================================

Upstream: https://github.com/sammycage/lunasvg (v3.5.0 / commit 470e78e2953dcf0d4b46322d64eed6ca84156fec)
Bundled:  https://github.com/sammycage/plutovg (v1.3.3, from the lunasvg repository)

LunaSVG is distributed under the MIT license (see LICENSE).
PlutoVG is distributed under the MIT license (see plutovg/LICENSE); its
TrueType rasterizer is derived from FreeType (see plutovg/source/FTL.TXT).

Local changes compared to upstream:
- Added glyph-level font fallback so text whose requested font lacks a glyph
  (for example CJK text with Arial/sans-serif or symbol/emoji glyphs) is
  rendered with a fallback system font instead of .notdef boxes.
  * plutovg: new plutovg_font_face_has_glyph() query.
  * lunasvg: Font keeps a fallback chain (Microsoft YaHei, Microsoft JhengHei,
    SimSun, NSimSun, SimHei, Segoe UI Symbol, Segoe UI Emoji, Arial), text
    measurement and drawing pick the first face that contains each glyph.

System fonts are enumerated from C:/Windows/Fonts on first use.
