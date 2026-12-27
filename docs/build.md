# Building the Windows release

Run these commands from the repository root. The build uses Wine by default
to run the 32-bit Microsoft compiler and linker on macOS or Linux.

## Requirements

- Python 3.11 or newer.
- [Wine](https://www.winehq.org/) with 32-bit Windows application support and
  the default `Z:` mapping to the host filesystem. On Apple Silicon the tested
  setup uses Wine 8.0.1 (CrossOverFOSS 23.7.1) through Rosetta.
  Alternatively, supply a Wibo executable as shown [below](#compile).
- The x86 tools, headers and libraries below. Each directory can be a symlink.

| Location | Contents |
| --- | --- |
| `.local/toolchain/vc10/` | Visual C++ 2010 RTM **16.00.30319.01**. Copy `bin`, `include`, `lib` and `atlmfc` from the VC installation. |
| `.local/toolchain/vc10sp1/` | Visual C++ 2010 SP1 **16.00.40219.01** with the corresponding CRT and ATL/MFC files. Only `video_config` uses SP1. |
| `.local/toolchain/winsdk71/` | [Windows SDK 7.1](https://www.microsoft.com/en-us/download/details.aspx?id=8442) with `Bin`, `Include` and x86 `Lib`. Keep `strmiids.lib` and `unicows.lib`. |
| `.local/toolchain/directx-d3dx/` | From [Microsoft.DXSDK.D3DX 9.29.952.7](https://www.nuget.org/packages/Microsoft.DXSDK.D3DX/9.29.952.7), copy `build/native/include/d3dx9*` to `Include/` and `build/native/release/lib/x86/d3dx9.lib` to `Lib/x86/`. |
| `src/SteamSDK/` | [Steamworks SDK 1.50 headers](https://github.com/rlabrecque/SteamworksSDK/tree/8f7821117230016b80c3f78d9e52682e44b858a5). Check that `public/steam/steam_api.h` exists here. |

### Visual C++ files

Use the [2010 RTM distribution](https://web.archive.org/web/20131017165527id_/http://download.microsoft.com/download/4/0/E/40EFE5F6-C7A5-48F7-8402-F3497FABF888/X16-42555VS2010ProTrial1.iso)
for the main toolchain. The RTM resource converter also needs the x86
`MSVCR100_CLR0400.dll` from [.NET Framework 4](https://www.microsoft.com/en-us/download/details.aspx?id=17718)
in `vc10/bin/`. For SP1, the [compiler update](https://www.microsoft.com/en-us/download/details.aspx?id=4422)
supplies the compiler, linker and CRT. The [SP1 DVD](https://archive.org/details/mu_visual_studio_2010_sp1_x86_dvd_651704_202310)
contains `VC10sp1-KB983509-x86.msp` with `ammintrin.h` and the ATL/MFC updates.

Keep `msvcr100.dll`, `msvcp100.dll`, `mspdb100.dll` and `mspdbcore.dll` with
each compiler. The linker uses VC10's in-process PDB writer under Wine.

## Compile

By default the build runs `wine` from `PATH` with a project-local prefix in
`.local/wine/`. Set `WINE` to an alternate executable or `WINEPREFIX` to an
existing prefix. Initialize a new prefix once before starting parallel builds.

```sh
python3 build.py doctor
WINEPREFIX="$PWD/.local/wine" wineboot -i
python3 build.py build
```

To use Wibo, set `WIBO` to its executable and skip `wineboot`.

```sh
WIBO=/path/to/wibo python3 build.py build
```

| Command | What it builds |
| --- | --- |
| `python3 build.py build gameplay` | Client and server |
| `python3 build.py build recovery` | The other six modules |
| `python3 build.py build ginger_sdk` | One module, using any name from the [coverage table](../README.md#coverage) |
| `python3 build.py build zlib` | Optional standalone zlib 1.2.7 DLL in `build/third_party/zlib/` |

The default build is incremental. Use `--rebuild` after replacing the
toolchain, `--jobs N` to limit parallel compilation or `--verbose` to trace
individual steps. Each output has a compiler or linker log beside it.

The default build creates [import libraries](components.md#libraries) locally.
To use the original SDK libraries instead, extract `SDK1.5.7/lib/`
from `Extras/SDK/SDK1.5.7.zip` to `src/lib/` and run
`python3 build.py build gameplay --sdk-archives`. This profile writes to
`build/release/`.

## Run on Windows

Copy these files into a separate [Steam 1.5.7 installation](https://store.steampowered.com/app/282400/)
and launch `joshua.exe` from its root directory.

| Output under `build/` | Destination in the test installation |
| --- | --- |
| `recovery/joshua/joshua.exe` | `joshua.exe` |
| `recovery/ginger_sdk/ginger_sdk_recovery.dll` | `ginger_sdk.dll` |
| `recovery/ginger_graphic_dx/GingerGraphicDX.dll` | `modules/GingerGraphicDX.dll` |
| `recovery/ginger_sound_dx/GingerSoundDX.dll` | `modules/GingerSoundDX.dll` |
| `recovery/firebird_adapter/firebird.dll` | `modules/firebird.dll` |
| `source/Client/client.dll` | `MODS/SP2/client.dll` |
| `source/Server/Server.dll` | `MODS/SP2/Server.dll` |
| `recovery/video_config/video_config.exe` | `video_config.exe` |

### Runtime DLLs

Use x86 versions even on 64-bit Windows. The game already includes most of
these files. The table gives replacement sources where available.

| File | Source |
| --- | --- |
| `xerces-c_2_1_0.dll` | [Apache Xerces-C 2.1.0 Win32](https://archive.apache.org/dist/xml/xerces-c/Xerces-C_2_1_0/xerces-c2_1_0-win32.zip) → `xerces-c2_1_0-win32/bin/xerces-c_2_1_0.dll` |
| `fbclient.dll`, `ib_util.dll` | [Firebird Embedded 1.5.1.4481](https://sourceforge.net/projects/firebird/files/OldFiles/firebird-win32/Firebird-1.5.1.4481_embed_win32_pdb.zip/download) → rename `fbembed.dll` to `fbclient.dll`. Keep `ib_util.dll` as supplied and retain the game's `firebird.conf` and `firebird.msg`. |
| `steam_api.dll`, `thqno_api.dll` | Use the game's copies next to `joshua.exe`. The [Steamworks SDK](https://partner.steamgames.com/doc/sdk) also contains `redistributable_bin/steam_api.dll`. |
| `d3dx9_43.dll` | Install [DirectX End-User Runtimes, June 2010](https://www.microsoft.com/en-us/download/details.aspx?id=8109). |
| `msvcr100.dll`, `msvcp100.dll` | Install [Visual C++ 2010 SP1 Redistributable](https://www.microsoft.com/en-us/download/details.aspx?id=26999) using `vcredist_x86.exe`. |

The three DLLs from the Apache and Firebird archives match the shipped
copies byte for byte. Keep the game's `gds32.dll`, `unicows.dll`, `msvcr71.dll`
and `msvcp71.dll`. The rebuilt `modules/firebird.dll` is Golem's database
adapter, separate from the embedded database engine in `fbclient.dll`.
