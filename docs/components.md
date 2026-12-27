# Where the source came from

The target is [SuperPower 2 on Steam](https://store.steampowered.com/app/282400/),
version **1.5.7**, depot `282401`, manifest `4466812055179612225`. The main
binaries were linked on 21 October 2020. The official modding SDK is in
`Extras/SDK/SDK1.5.7.zip` in the game installation.

## Game and engine

The client and server include changes to match the shipped release.
We keep 7 client and 41 server SDK source files for reference, including
[sp2_train_units.cpp](../src/Server/Source/sp2_train_units.cpp).
The Visual Studio projects omit these files.

| Source | Responsibility | Origin |
| --- | --- | --- |
| [Client](../src/Client/Source) | Game windows, atlas, player input and client events | SDK |
| [Server](../src/Server/Source) | Simulation, economy, diplomacy, warfare and AI | SDK |
| [Ginger](../src/ginger_sdk) | Module loading, GUI, networking, combat and pathfinding | Reconstructed |
| [Graphics](../src/ginger_graphic_dx) | Direct3D 9, meshes, animation, materials and particles | Reconstructed |
| [Sound](../src/ginger_sound_dx) | DirectSound playback, mixing and WAV files | Reconstructed |
| [Firebird adapter](../src/firebird_adapter) | SQL queries and conversion to game database types | Reconstructed |
| [Joshua](../src/joshua) | Win32 startup, mod selection and the main loop | Reconstructed |
| [Video configuration](../src/video_config) | Display enumeration and the MFC settings dialog | Reconstructed |

The multiplayer browser uses Steamworks to find internet games.
The Steam client skips the THQ Online login window. This reconstruction
leaves the login hostname and two hex strings blank.

Some SDK names still refer to GameSpy and RGAPI. The retained callback types
preserve the class layout without linking either legacy service.

## Libraries

The SDK supplied several shared implementations only as static libraries.
The default build compiles their reconstructed sources alongside the modules.

| Original library | Implementation |
| --- | --- |
| `sp2_common_lib.lib` | [Game objects, messages and serialization](../src/sp2_common) |
| `map_engine.lib` | [Map topology, spatial indexes and raster data](../src/map_engine) |
| `hector.lib` | [Strings, files, timers and utility classes](../src/hector) |
| `database.lib` | [Tables, rows, columns and cells](../src/database) |
| `libxml.lib` | [Golem's XML wrapper around Xerces-C](../src/libxml) |

An import library tells the linker which symbols a DLL provides. VC10 builds
these libraries from [Ginger's exports](../src/ginger_sdk/ginger_sdk.def),
the [THQ Online definition](../src/ginger_sdk/thqno_api.def) and the
[Steam, Firebird and Xerces definitions](../src/imports). The external
implementations still come from the [runtime DLLs](build.md#runtime-dlls).

## Evidence for reconstruction

- The Steam SDK's native library objects preserve function names, local
  variables, compiler settings and source boundaries. The debug XML objects
  also expose traversal and error handling hidden by release optimization.
- The [2006 SDK](https://web.archive.org/web/20170506092334id_/http://www.superpower2.co.uk/downloads/sdk.zip)
  has named map, database and utility objects. Its Ginger and Joshua binaries
  and the [2004 demo](https://archive.org/details/Superpower2_201405) provide
  earlier implementations for comparison.
- [HDM](https://bitbucket.org/zhudavi2/sp2-hdm) releases 11.4 and 11.5
  include matching symbols for their own client and server DLLs. They help
  identify linked SDK code.

## Third-party code and notices

SuperPower 2 SDK source © 2003–2004 Laboratoires Golemlabs Inc.
The original notices remain in the source files. Each license below applies
to its listed component.

| Included material | Source and terms |
| --- | --- |
| [DirectShow base classes](../src/Client/BaseClasses) | Eight [Windows 7 sample implementations](https://github.com/microsoft/Windows-classic-samples/tree/ac06e54a15e9a62443e400fffff190fb978ea586/Samples/Win7Samples/multimedia/directshow/baseclasses) with the SDK headers. [Microsoft MIT license](../src/Client/BaseClasses/LICENSE). |
| OpenGL extension headers [glext.h](../src/includes/GFX/glext.h), [glxext.h](../src/includes/GFX/glxext.h) and [wglext.h](../src/includes/GFX/wglext.h) | © 1991–2000 Silicon Graphics, Inc. [SGI Free Software License B 1.1](https://spdx.org/licenses/SGI-B-1.1.html). |
| [WindowsVersion.h](../src/includes/Hector/WindowsVersion.h) | © 2002 Niversoft (Nicolas Hatier). The header includes the license terms. |
| [Static zlib 1.1.4](../vendor/zlib-1.1.4) and [standalone zlib 1.2.7](../vendor/zlib) | Source subsets from [1.1.4](https://github.com/madler/zlib/tree/v1.1.4) and [1.2.7](https://github.com/madler/zlib/tree/v1.2.7). Each includes the zlib license in `zlib.h`. |
| [Xerces-C headers](../src/includes/XML/xercesc) | [Apache Software License 1.1](../src/includes/XML/xercesc/LICENSE.txt). This product includes software developed by the Apache Software Foundation (http://www.apache.org/). |
| [Firebird API headers](../src/includes/Database/ibase.h) | `ibase.h` and `iberror.h` from the SDK. [InterBase Public License 1.0](../src/includes/Database/IPLicense.txt). |
| [Comparison tools](../vendor/reccmp) | Modified [reccmp](https://github.com/isledecomp/reccmp) under the [GNU AGPL](../vendor/reccmp/COPYING). |
