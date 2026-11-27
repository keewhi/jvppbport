# Building the PortMaster version

The handheld build is a cross-compile for 64-bit ARM Linux. It links only
against the device's own SDL2 and glibc (2.17 or newer), so it carries no
libraries and runs on most PortMaster devices (TrimUI Brick / Smart Pro,
Anbernic, and others).

## Toolchain (once)

Into a private folder (`BRICK_SDK`, default `~/brick-sdk`), the same
toolchain and TrimUI SDK sysroot as openrct2-pocket uses:

```sh
export BRICK_SDK=$HOME/brick-sdk
mkdir -p $BRICK_SDK && cd $BRICK_SDK
curl -fsSLO https://github.com/prepkg/gcc-toolchain/releases/download/1.0.0-beta/gcc-aarch64-linux-gnu.tar.gz
curl -fsSL -o trimui-sdk.tgz https://github.com/trimui/toolchain_sdk_smartpro/releases/download/20231018/SDK_usr_tg5040_a133p.tgz
sha256sum gcc-aarch64-linux-gnu.tar.gz trimui-sdk.tgz
#   da5113921eaeba7c9e9e7be104c610790a449ee13e98f09a5a7153ebb5dc739e  gcc-aarch64-linux-gnu.tar.gz
#   b6b615d03204e9d9bb1a91c31de0c3402434f6b8fc780743fa88a5f1da6f3c79  trimui-sdk.tgz
mkdir compiler trimui
tar xzf gcc-aarch64-linux-gnu.tar.gz -C compiler
tar xzf trimui-sdk.tgz -C trimui
find compiler/aarch64-linux-gnu/libexec -type f -exec chmod u+x {} +
ROOT=compiler/aarch64-linux-gnu/aarch64-linux-gnu/sysroot
mkdir -p $ROOT/usr/include/SDL2 $ROOT/usr/lib
cp -a trimui/usr/include/SDL2/. $ROOT/usr/include/SDL2/
cp trimui/usr/lib/libSDL2-2.0.so.0.2600.1 $ROOT/usr/lib/
ln -sf libSDL2-2.0.so.0.2600.1 $ROOT/usr/lib/libSDL2.so
```

## Build

```sh
make portmaster -j$(nproc)
```

makes `build-JVPPBPort-portmaster/jvppbport.zip`: `Pokemon Pinball RS.sh`
and the `jvppbport` folder, to unzip into the device's ports folder.

## Testing on a PC

The handheld flavour can be built natively to try the handheld defaults
(fullscreen, 3D view, the VIEW row in Options, L2/R2 flippers):

```sh
make -f JVPPBPort/Makefile PREGEN=1 BUILD=build-hh SDL_CFLAGS="$(sdl2-config --cflags) -DPORT_HANDHELD=1"
```
