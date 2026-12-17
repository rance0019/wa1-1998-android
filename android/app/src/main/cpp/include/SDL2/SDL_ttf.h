/* The upstream CMake target exposes SDL_ttf.h at its source root, while the
 * Linux installation used by the desktop host puts it under SDL2/. */
#include <SDL_ttf.h>
