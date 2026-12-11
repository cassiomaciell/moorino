<p align="center">
  <img src="./.github/logo.webp" alt="Moorino" />
</p>

# Moorino

A fork of [Technorino](https://github.com/2547techno/technorino) with additional features and tweaks:

- Support for FFZ and BetterTTV emote effects
- Text color normalization behind a setting

## Credits

Moorino is built on top of the following projects:

- [Technorino](https://github.com/2547techno/technorino) — which also incorporates features from:
  - [MrAuro/chatterino2](https://github.com/MrAuro/chatterino2)
  - [Mm2PL/dankerino](https://github.com/Mm2PL/dankerino)
- [Chatterino7](https://github.com/SevenTV/chatterino7)
- [Chatterino 2](https://github.com/Chatterino/chatterino2)

## Building

Clone the repository with submodules:

```shell
git clone --recurse-submodules https://github.com/cassiomaciell/moorino.git
```

Platform-specific build guides:

- [Building on Windows](./BUILDING_ON_WINDOWS.md)
- [Building on Windows with vcpkg](./BUILDING_ON_WINDOWS_WITH_VCPKG.md)
- [Building on Linux](./BUILDING_ON_LINUX.md)
- [Building on macOS](./BUILDING_ON_MAC.md)
- [Building on FreeBSD](./BUILDING_ON_FREEBSD.md)

### AVIF Support

When building without a static build of `libavif`, you can define `CHATTERINO_NO_AVIF_PLUGIN` in CMake. If you have `qavif.so` from [kimageformats](https://invent.kde.org/frameworks/kimageformats) installed on your system, it will be picked up to decode AVIF images.
