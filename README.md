# rigPsd

Leaf PSD IO: 8-bit RGB layered read and write. Format model only - mapping onto
`CPixelLayer` lives in **rigPixelPlotter**. `setup()` registers `.psd` on
`pixel::PixelFormatRegistry` (`psd::registerPixelFormats`).

Does not model text, smart objects, adjustment layers, or ABR. Unknown Photoshop
tagged blocks are skipped on read and not preserved on write.

## Use

```cpp
#include "PsdFile.h"

rigkit::psd::PsdFile file;
rigkit::psd::readFile("in.psd", file);
rigkit::psd::writeFile("out.psd", file);
```

Pixel hosts call `PixelDoc::importFile` / `exportFile` (`.psd`) when this pack
is linked and registered.

## Style

Format first-party `src/` and `examples/` with clang-format before commit (never `third_party/`).

```bash
./tools/format.sh
./tools/install-hooks.sh    # once per clone - pre-commit formats staged C/C++
```

Hooks only look for `clang-format` on PATH and warn, without formatting, when it is missing. Put it on PATH:

- **Windows:** install [LLVM](https://github.com/llvm/llvm-project/releases) (enable "Add LLVM to the system PATH"), or `winget install LLVM.LLVM`, then open a new shell. Confirm: `clang-format --version`.
- **macOS:** `brew install clang-format`
- **Linux:** `sudo apt install clang-format`

From a RigKit host checkout, `./tools/install-hooks.sh` wires every pack repo. Full policy: [RigKit packs Style](https://github.com/rigkid/RigKit/blob/main/packs/README.md#style).

[API/docs](https://rigkid.github.io/rigPsd/)
