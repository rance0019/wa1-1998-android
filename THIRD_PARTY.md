# Third-party notices

This repository contains no game assets and no generated recompiled game code.
The self-written host, Android project, web trial tools and documentation are
licensed under the MIT License in `LICENSE`.

## pcrecomp

The patch `patches/pcrecomp-win32hle-wa1.patch` modifies pcrecomp's `win32hle`
runtime and is a derivative of pcrecomp. pcrecomp is distributed under the MIT
License:

```text
MIT License

Copyright (c) 2026 sp00nz

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

Upstream: <https://github.com/sp00nznet/pcrecomp>. pcrecomp also has other
third-party components listed in its `NOTICE`/`LICENSES/`; this repository does
not contain or patch those components.

## SDL2, SDL2_ttf, FreeType

These are not distributed in this repository. `android_prepare.sh` downloads
the SDL2 and SDL2_ttf source tarballs and builds them; SDL2_ttf vendors
FreeType. Their upstream licenses (SDL2 zlib, SDL2_ttf zlib, FreeType
FTL/GPLv2) apply. See:

- <https://github.com/libsdl-org/SDL/blob/SDL2/LICENSE.txt>
- <https://github.com/libsdl-org/SDL_ttf/blob/SDL2/LICENSE.txt>
- <https://github.com/freetype/freetype/blob/master/docs/FTL.TXT>

The trial page/tools use separately installed software (noVNC, websockify,
x11vnc, FFmpeg, Xvfb); their own licenses apply.

## Gradle and Android tools

The Gradle wrapper and Android SDK/NDK are not committed. They are copied or
installed locally from the user's toolchain and remain under their respective
licenses.

## Launcher icon

The v0.6 launcher icon uses the **snowflake** pictogram from Material Design
Icons / Pictogrammers
(<https://icon-sets.iconify.design/mdi/snowflake/>), rendered white on the
suite's blue background. Material Design Icons is distributed under the
Apache License 2.0. The license text is in `scripts/MDI-LICENSE.txt`.

## Game rights

White Album 1 and its characters, artwork, audio and other game content are the
property of their rights holders. This is an unofficial interoperability /
preservation reference project, not affiliated with or endorsed by the rights
holders. Users must supply their own legally obtained game files. No game
executables, data files, CD audio, save files, screenshots, generated
recompiled code or APKs are included in this repository.
