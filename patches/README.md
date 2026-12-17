# pcrecomp patch

Base commit: `f7aa4db1528c87ef63e4877f619307913e577944` (`sp00nznet/pcrecomp` main).

Apply from a pcrecomp checkout:

```sh
git apply /path/to/wa1-1998-android/patches/pcrecomp-win32hle-wa1.patch
```

The patch touches:

- `runtime/win32hle/gdidc.c`
- `runtime/win32hle/screen.c`
- `runtime/win32hle/user32.c`
- `runtime/win32hle/win32hle.h`
- `runtime/win32hle/winmm.c`

It adds the White Album fixes for:

- DIB palette COLORREF channel order;
- CJK font selection and `GetGlyphOutlineW` outline/bitmap support through FreeType;
- Android font fallback (`__ANDROID__`: system Noto Sans CJK TTC);
- winmm weak audio hooks used by `host/wa1_audio.c`.
- Android virtual mouse events (`HLE_VIRT_MOVE/CLICK/CENTER`), an Android-only
  software mouse pointer, and a 200 ms hold on virtual button down/up (the game
  polls button state per frame; instant down+up is missed);
- input focus/activation fixes in `user32.c` and diagnostic message trace;
- the optional `WA1_VIRT_TEST` Linux test hook in `screen.c` (F8/F9/F10;
  Android builds do not define it).

The patch is a diff of the working tree used for this port; it is not a general upstream patch.
