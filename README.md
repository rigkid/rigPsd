# rigPsd

Zero-dependency leaf PSD IO: layered 8-bit RGB and CMYK read and write. Format
model only - pixel/editor sessions (such as **rigPixelPlotter**) adapt
`PsdFile` into their own layer model when this pack is linked.

Supports layer bounds, opacity, visibility, clipping, blend modes, layer groups
(`sectionType`), and user layer masks (channel -2).

Does not model text, smart objects, adjustment layers, 16/32-bit channels,
large PSB (>2 GB), or ABR brushes. Unknown Photoshop tagged blocks are skipped
on read and not preserved on write.

## Use

```cpp
#include "PsdFile.h"

rigkit::psd::PsdFile file;
rigkit::psd::readFile("in.psd", file);
rigkit::psd::writeFile("out.psd", file);
```

## Smoke

```bash
cmake -S tools/ci -B tools/ci/build
cmake --build tools/ci/build --target rigPsd psd_smoke
./tools/ci/build/pack/psd_smoke
```

## License

MIT.

## Style

Follow the [RigKit Style Guide](https://github.com/rigkid/RigKit/blob/main/docs/style.md) (`./tools/format.sh`, `./tools/install-hooks.sh`).

[API/docs](https://rigkid.github.io/rigPsd/)
