# pcrecomp patch

Base commit: `f7aa4db1528c87ef63e4877f619307913e577944` (`sp00nznet/pcrecomp` main).

Apply from a pcrecomp checkout:

```sh
git apply /path/to/wa1-1998-android/patches/pcrecomp-win32hle-wa1.patch
```

The patch touches:

- `runtime/win32hle/gdidc.c`
- `runtime/win32hle/user32.c`
- `runtime/win32hle/winmm.c`

It adds the White Album fixes for:

- DIB palette COLORREF channel order;
- CJK font selection and `GetGlyphOutlineW` outline/bitmap support through FreeType;
- winmm weak audio hooks used by `host/wa1_audio.c`.

The patch is a diff of the working tree used for this port; it is not a general upstream patch.
